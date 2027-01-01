#include "local_store.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTemporaryFile>
#include <stdexcept>

namespace foluma::desktop
{
namespace
{
[[noreturn]] void fail(const QString &reason)
{
    throw std::runtime_error(reason.toStdString());
}
QByteArray hash(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
} // namespace
Loaded LocalStore::load(const QString &path, qint64 maximumBytes)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(file.errorString());
    }
    if (maximumBytes >= 0 && file.size() > maximumBytes) {
        fail("File exceeds the supported size");
    }
    const auto bytes = maximumBytes >= 0 ? file.read(maximumBytes + 1) : file.readAll();
    if (maximumBytes >= 0 && (bytes.size() > maximumBytes || !file.atEnd())) {
        fail("File exceeds the supported size");
    }
    if (file.error() != QFileDevice::NoError) {
        fail(file.errorString());
    }
    return {bytes, hash(bytes)};
}
QByteArray LocalStore::save(const QString &path, const QByteArray &bytes, const QByteArray &expectedToken,
                            qint64 maximumBytes)
{
    if (maximumBytes >= 0 && bytes.size() > maximumBytes) {
        fail("File exceeds the supported size");
    }
    // Hash comparison closes timestamp-only blind spots, not the final check/write race.
    if (QFileInfo::exists(path)) {
        auto current = load(path, maximumBytes);
        if (expectedToken.isEmpty() || current.token != expectedToken) {
            fail("File changed outside Foluma; reload or save to a new path");
        }
        if (current.source == bytes) {
            return current.token;
        }
    }
    else if (!expectedToken.isEmpty()) {
        fail("File was removed outside Foluma");
    }
    if (expectedToken.isEmpty()) {
        QTemporaryFile file(path + QStringLiteral(".XXXXXX"));
        // Qt temporary rename is atomic and refuses an existing destination.
        if (!file.open() || file.write(bytes) != bytes.size() || !file.flush() || !file.rename(path)) {
            fail(file.errorString());
        }
        file.setAutoRemove(false);
        return hash(bytes);
    }
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        fail(file.errorString());
    }
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        fail(file.errorString());
    }
    if (!file.commit()) {
        fail(file.errorString());
    }
    return hash(bytes);
}
} // namespace foluma::desktop
