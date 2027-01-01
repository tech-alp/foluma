#include "project_archive.hpp"
#include "project_paths.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTimeZone>
#include <algorithm>
#include <array>
#include <cstdio>
#include <quazip.h>
#include <quazipfile.h>
#include <quazipnewinfo.h>

namespace foluma::archive
{
namespace
{
using project::isLink;
using project::newDestination;
using project::ordinaryFile;
using project::Path;
using project::reservePath;

constexpr int maxEntries = 256;
constexpr qint64 maxFileBytes = 64 * 1024 * 1024;
constexpr qint64 maxTotalBytes = 256 * 1024 * 1024;
constexpr qint64 maxArchiveBytes = maxTotalBytes + 2 * 1024 * 1024;

bool isMarkdown(const QString &name)
{
    return name.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive);
}

Result failed(const QString &reason)
{
    return {.error = reason};
}

bool copyExactly(QIODevice &source, QIODevice &destination, qint64 bytes)
{
    std::array<char, 64 * 1024> buffer;
    while (bytes > 0) {
        const auto read = source.read(buffer.data(), std::min<qint64>(bytes, buffer.size()));
        if (read <= 0 || destination.write(buffer.data(), read) != read) {
            return false;
        }
        bytes -= read;
    }
    return source.read(buffer.data(), 1) == 0;
}

bool publishDirectory(const QString &stage, const QString &destination)
{
#if defined(Q_OS_MACOS)
    // Unlike POSIX rename(), an exclusive rename cannot replace a directory created while we were writing.
    return ::renamex_np(QFile::encodeName(stage).constData(), QFile::encodeName(destination).constData(),
                        RENAME_EXCL) == 0;
#else
    // Sibling directory rename; Qt rejects an existing target and does not copy a directory on failure.
    return QDir().rename(stage, destination);
#endif
}
} // namespace

Result pack(const QString &root, const QString &document, const QStringList &assets, const QString &destination)
{
    const QFileInfo sourceRoot(root);
    if (!sourceRoot.isDir() || isLink(sourceRoot)) {
        return failed(QStringLiteral("The project root must be an existing directory."));
    }
    const QString canonicalRoot = sourceRoot.canonicalFilePath();
    if (canonicalRoot.isEmpty()) {
        return failed(QStringLiteral("Could not resolve the project root."));
    }
    const auto target = newDestination(destination);
    if (target.isEmpty()) {
        return failed(QStringLiteral("The archive needs a new filename in an existing directory."));
    }
    if (!isMarkdown(document) || assets.size() >= maxEntries) {
        return failed(QStringLiteral("Select one .md document and at most 255 assets."));
    }
    auto names = assets;
    names.append(document);
    names.sort(Qt::CaseSensitive);
    QHash<QString, Path> seen;
    for (const auto &name : names) {
        if (!reservePath(name, seen) || (name != document && isMarkdown(name))) {
            return failed(QStringLiteral("Invalid or duplicate project path, or more than one Markdown document."));
        }
    }

    QTemporaryFile temporary(QFileInfo(target).dir().filePath(QStringLiteral(".foluma-archive-XXXXXX")));
    if (!temporary.open()) {
        return failed(temporary.errorString());
    }
    QuaZip zip(&temporary);
    zip.setAutoClose(false);
    zip.setFileNameCodec("UTF-8");
    zip.setUtf8Enabled(true);
    if (!zip.open(QuaZip::mdCreate)) {
        return failed(QStringLiteral("Could not start the project ZIP."));
    }

    qint64 total = 0;
    for (const auto &name : names) {
        const auto path = ordinaryFile(canonicalRoot, name);
        QFile source(path);
        if (path.isEmpty() || !source.open(QIODevice::ReadOnly)) {
            return failed(QStringLiteral("Only existing, non-linked project files can be included: %1").arg(name));
        }
        const auto size = source.size();
        if (size < 0 || size > maxFileBytes || size > maxTotalBytes - total) {
            return failed(QStringLiteral("A project file exceeds the archive limits: %1").arg(name));
        }
        total += size;
        QuaZipNewInfo info(name);
        // The container preserves bytes/paths, not source metadata, and is repeatable within one QuaZip build.
        info.dateTime = QDateTime(QDate(1980, 1, 1), QTime(0, 0), QTimeZone::UTC);
        info.externalAttr = 0100644U << 16;
        QuaZipFile entry(&zip);
        if (!entry.open(QIODevice::WriteOnly, info) || !copyExactly(source, entry, size)) {
            return failed(QStringLiteral("Could not archive file: %1").arg(name));
        }
        entry.close();
        if (entry.getZipError() != 0) {
            return failed(QStringLiteral("Could not finish archiving: %1").arg(name));
        }
    }
    zip.close();
    if (zip.getZipError() != 0 || !temporary.flush() || !temporary.rename(target)) {
        return failed(QStringLiteral("Could not publish the archive; no existing file was replaced."));
    }
    temporary.setAutoRemove(false);
    return {.document = document};
}

Result unpack(const QString &input, const QString &destination)
{
    const QFileInfo sourceInfo(input);
    const auto target = newDestination(destination);
    if (target.isEmpty()) {
        return failed(QStringLiteral("Choose a new extraction folder under an existing directory."));
    }
    QFile source(input);
    if (!sourceInfo.isFile() || isLink(sourceInfo) || !source.open(QIODevice::ReadOnly) ||
        source.size() > maxArchiveBytes) {
        return failed(QStringLiteral("Choose a regular project ZIP within the archive size limit."));
    }
    QuaZip zip(&source);
    zip.setFileNameCodec("UTF-8");
    if (!zip.open(QuaZip::mdUnzip)) {
        return failed(QStringLiteral("Could not open the project ZIP."));
    }
    const int count = zip.getEntriesCount();
    if (count < 1 || count > maxEntries) {
        return failed(QStringLiteral("The project ZIP must contain 1 to 256 files."));
    }

    QTemporaryDir stage(QFileInfo(target).dir().filePath(QStringLiteral(".foluma-import-XXXXXX")));
    if (!stage.isValid()) {
        return failed(stage.errorString());
    }
    QHash<QString, Path> paths;
    qint64 total = 0;
    QString document;
    for (int i = 0; i < count; ++i) {
        QuaZipFileInfo64 info;
        if (!(i == 0 ? zip.goToFirstFile() : zip.goToNextFile()) || !zip.getCurrentFileInfo(&info)) {
            return failed(QStringLiteral("The project ZIP entry list is corrupt."));
        }
        const auto type = (info.externalAttr >> 16) & 0170000U;
        if ((type != 0 && type != 0100000U) || (info.externalAttr & 0x10U) || info.isEncrypted() ||
            (info.method != 0 && info.method != 8) || info.diskNumberStart != 0 || !reservePath(info.name, paths)) {
            return failed(QStringLiteral("The ZIP contains an unsupported, unsafe or duplicate entry."));
        }
        if (info.uncompressedSize > maxFileBytes || info.uncompressedSize > quint64(maxTotalBytes - total)) {
            return failed(QStringLiteral("An entry exceeds the archive size limits."));
        }
        total += qint64(info.uncompressedSize);
        if (isMarkdown(info.name)) {
            if (!document.isEmpty()) {
                return failed(QStringLiteral("Expected exactly one Markdown document in the project ZIP."));
            }
            document = info.name;
        }

        const auto path = stage.filePath(info.name);
        QFile output(path);
        QuaZipFile entry(&zip);
        if (!QDir().mkpath(QFileInfo(path).absolutePath()) || !entry.open(QIODevice::ReadOnly) ||
            !output.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
            !copyExactly(entry, output, qint64(info.uncompressedSize)) || !output.flush()) {
            return failed(QStringLiteral("Could not extract a complete project file."));
        }
        entry.close();
        if (entry.getZipError() != 0) {
            return failed(QStringLiteral("A project file failed its ZIP integrity check."));
        }
    }
    if (zip.goToNextFile() || zip.getZipError() != 0 || document.isEmpty()) {
        return failed(QStringLiteral("The project ZIP has an invalid entry list or no Markdown document."));
    }
    zip.close();
    if (zip.getZipError() != 0 || !publishDirectory(stage.path(), target)) {
        return failed(QStringLiteral("Could not publish the extraction folder; no existing folder was replaced."));
    }
    stage.setAutoRemove(false);
    return {.document = document};
}
} // namespace foluma::archive
