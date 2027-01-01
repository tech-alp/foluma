#include "document_files.hpp"
#include "project_paths.hpp"

#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>
#include <foluma/render.hpp>

namespace foluma::files
{
namespace
{
constexpr qint64 maxFileBytes = 64 * 1024 * 1024;

QString projectRoot(const QString &documentPath)
{
    const QFileInfo document(documentPath);
    if (documentPath.isEmpty() || !document.isFile() || project::isLink(document) ||
        (document.suffix().compare("md", Qt::CaseInsensitive) != 0 &&
         document.suffix().compare("markdown", Qt::CaseInsensitive) != 0)) {
        return {};
    }
    return document.absoluteDir().canonicalPath();
}

Attachment resolve(const QString &root, const QString &relative)
{
    QHash<QString, project::Path> paths;
    if (root.isEmpty() || !project::reservePath(relative, paths)) {
        return {};
    }
    const auto path = project::ordinaryFile(root, relative);
    const QFileInfo file(path);
    if (path.isEmpty() || file.size() > maxFileBytes || !file.isReadable()) {
        return {};
    }
    return {.relativePath = relative,
            .absolutePath = path,
            .name = file.fileName(),
            .mimeType = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension).name(),
            .bytes = file.size()};
}

QString escapeLabel(const QString &name)
{
    QString label;
    for (const auto ch : name) {
        if (QStringView(u"\\[]*_`~&").contains(ch)) {
            label += u'\\';
        }
        label += ch;
    }
    return label;
}

} // namespace

Attachment inspectAttachment(const QString &documentPath, const QString &markdown)
{
    const auto target = attachmentTarget(markdown.toUtf8().toStdString());
    if (!target) {
        return {};
    }
    const auto url = QUrl::fromEncoded(QByteArray::fromStdString(*target), QUrl::StrictMode);
    if (!url.isValid() || !url.isRelative() || !url.authority().isEmpty() || url.hasQuery() || url.hasFragment()) {
        return {};
    }
    return resolve(projectRoot(documentPath), url.path(QUrl::FullyDecoded));
}

QString attachmentMarkdown(const QString &documentPath, const QUrl &selected)
{
    if (!selected.isLocalFile() || !selected.authority().isEmpty() || selected.hasQuery() || selected.hasFragment()) {
        return {};
    }
    const auto root = projectRoot(documentPath);
    const auto path = selected.toLocalFile();
    if (root.isEmpty()) {
        return {};
    }
    const auto lexicalRoot = QFileInfo(documentPath).absolutePath();
    const auto prefix = path.startsWith(root + '/') ? root : lexicalRoot;
    if (!path.startsWith(prefix + '/')) {
        return {};
    }
    const auto attachment = resolve(root, path.mid(prefix.size() + 1));
    if (!attachment) {
        return {};
    }
    QUrl url;
    url.setPath(attachment.relativePath);
    const auto target = url.toEncoded().replace("(", "%28").replace(")", "%29");
    const auto markdown =
        QStringLiteral("[%1](%2 \"foluma-attachment\")").arg(escapeLabel(attachment.name), QString::fromUtf8(target));
    return inspectAttachment(documentPath, markdown) ? markdown : QString{};
}

} // namespace foluma::files
