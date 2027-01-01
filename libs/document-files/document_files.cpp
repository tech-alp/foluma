#include "document_files.hpp"
#include "project_paths.hpp"

#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QMimeDatabase>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QTextDocument>
#include <foluma/render.hpp>

namespace foluma::files
{
namespace
{
constexpr qint64 maxFileBytes = 64 * 1024 * 1024;
constexpr qsizetype maxMarkdownBytes = 2 * 1024 * 1024;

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

bool httpLink(const QUrl &url)
{
    return url.isValid() && !url.isRelative() && (url.scheme() == "https" || url.scheme() == "http") &&
           !url.host().isEmpty() && url.userInfo().isEmpty();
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

QString exportPdf(const QString &markdown, const QString &destination)
{
    const auto source = markdown.toUtf8();
    if (!markdown.isValidUtf16() || markdown.contains(QChar::Null) || source.size() > maxMarkdownBytes) {
        return QStringLiteral("PDF export supports up to 2 MiB of valid Markdown.");
    }
    const auto target = project::newDestination(destination);
    if (target.isEmpty() || QFileInfo(target).suffix().compare("pdf", Qt::CaseInsensitive) != 0) {
        return QStringLiteral("Choose a new .pdf filename in an existing directory.");
    }
    const auto rendered = renderMarkdown(source.toStdString());
    const auto projection = QString::fromStdString(rendered.html);
    QString html;
    html.reserve(projection.size());
    // Only user-visible HTTP(S) links may carry a PDF link annotation. All other links remain text.
    static const QRegularExpression linkToken(R"rx(href="foluma-link:(\d+)")rx");
    auto matches = linkToken.globalMatch(projection);
    qsizetype position = 0;
    while (matches.hasNext()) {
        const auto match = matches.next();
        html += QStringView(projection).mid(position, match.capturedStart() - position);
        const auto index = match.capturedView(1).toULongLong();
        if (index < rendered.linkTargets.size()) {
            const auto url =
                QUrl::fromEncoded(QByteArray::fromStdString(rendered.linkTargets.at(index)), QUrl::StrictMode);
            if (httpLink(url)) {
                html += QStringLiteral("href=\"%1\"").arg(QString::fromUtf8(url.toEncoded()).toHtmlEscaped());
            }
        }
        position = match.capturedEnd();
    }
    html += QStringView(projection).mid(position);
    // The editor's single-cell code box is a screen affordance, not a page layout.
    html.replace("<table width=\"100%\" cellpadding=\"10\" cellspacing=\"0\"><tr><td><pre><code>", "<pre><code>");
    html.replace("</code></pre></td></tr></table>", "</code></pre>");
    // QTextDocument breaks the checkbox and the task paragraph into separate lines otherwise.
    html.replace("<li>☑ <p>", "<li><p>☑ ");
    html.replace("<li>☐ <p>", "<li><p>☐ ");
    const auto note = QStringLiteral("<p style=\"font-size:9pt;color:#595959\">"
                                     "Static Markdown export. Interactive blocks are shown as source; "
                                     "images are represented by their alt text. Linked files are not embedded.</p>");
    QTextDocument document;
    auto font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSize(11);
    document.setDefaultFont(font);
    document.setDefaultStyleSheet(QStringLiteral("pre, code { font-family: '%1'; white-space: pre-wrap; } "
                                                 "table { border: 1px solid #bbbbbb; } td, th { padding: 4px; }")
                                      .arg(QFontDatabase::systemFont(QFontDatabase::FixedFont).family()));
    document.setHtml(note + html);
    QTemporaryFile temporary(QFileInfo(target).dir().filePath(".foluma-pdf-XXXXXX"));
    if (!temporary.open()) {
        return temporary.errorString();
    }
    {
        QPdfWriter writer(&temporary);
        writer.setTitle(QFileInfo(target).completeBaseName());
        writer.setResolution(96);
        writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(16, 16, 16, 16),
                                         QPageLayout::Millimeter));
        document.print(&writer);
    }
    if (!temporary.flush() || temporary.error() != QFileDevice::NoError || temporary.size() < 256 ||
        !temporary.seek(0) || temporary.read(5) != "%PDF-" || !temporary.seek(temporary.size() - 6) ||
        !temporary.read(6).trimmed().endsWith("%%EOF") || !temporary.rename(target)) {
        return QStringLiteral("Could not publish the PDF; no existing file was replaced.");
    }
    temporary.setAutoRemove(false);
    return {};
}
} // namespace foluma::files
