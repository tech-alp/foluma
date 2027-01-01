#include "document_export.hpp"
#include "document_files.hpp"
#include "project_paths.hpp"

#include <QCoreApplication>
#include <QFileInfo>
#include <QFontDatabase>
#include <QPageLayout>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QTextDocument>
#include <QTextDocumentWriter>
#include <foluma/render.hpp>

namespace foluma::files
{
namespace
{
constexpr qsizetype maxMarkdownBytes = 2 * 1024 * 1024;

QString description(const char *text)
{
    return QCoreApplication::translate("DocumentExport", text);
}

bool httpLink(const QUrl &url)
{
    return url.isValid() && !url.isRelative() && (url.scheme() == "https" || url.scheme() == "http") &&
           !url.host().isEmpty() && url.userInfo().isEmpty();
}

// Same safe cmark projection for all rendered formats; raw HTML and image sources never execute or load.
QString safeBody(const QByteArray &source)
{
    const auto rendered = renderMarkdown(source.toStdString());
    const auto projection = QString::fromStdString(rendered.html);
    QString html;
    html.reserve(projection.size());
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
    html.replace("<table width=\"100%\" cellpadding=\"10\" cellspacing=\"0\"><tr><td><pre><code>", "<pre><code>");
    html.replace("</code></pre></td></tr></table>", "</code></pre>");
    html.replace("<li>☑ <p>", "<li><p>☑ ");
    html.replace("<li>☐ <p>", "<li><p>☐ ");
    return html;
}

QString staticNote()
{
    return QCoreApplication::translate("DocumentExport",
                                       "Static Markdown export. Interactive blocks are shown as source; "
                                       "images are represented by their alt text. Linked files are not embedded.");
}

void configureRichDocument(QTextDocument &document, const QString &body)
{
    auto font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSize(11);
    document.setDefaultFont(font);
    document.setDefaultStyleSheet(QStringLiteral("pre, code { font-family: '%1'; white-space: pre-wrap; } "
                                                 "table { border: 1px solid #bbbbbb; } td, th { padding: 4px; }")
                                      .arg(QFontDatabase::systemFont(QFontDatabase::FixedFont).family()));
    document.setHtml(
        QStringLiteral("<p style=\"font-size:9pt;color:#595959\">%1</p>").arg(staticNote().toHtmlEscaped()) + body);
}

QByteArray staticHtml(const QString &title, const QString &body)
{
    return (QStringLiteral(
                "<!doctype html>\n<html><head><meta charset=\"utf-8\">\n"
                "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
                "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; style-src 'unsafe-inline'; "
                "base-uri 'none'; form-action 'none'\">\n"
                "<title>%1</title><style>\n"
                "body{font:16px/1.6 system-ui,sans-serif;color:#202124;background:#fff;max-width:760px;margin:48px "
                "auto;padding:0 24px}"
                "h1,h2,h3,h4,h5,h6{line-height:1.25}a{color:#245a9c}pre{padding:16px;background:#f4f5f6;border-radius:"
                "6px;overflow:auto}"
                "code{font-family:ui-monospace,monospace}table{border-collapse:collapse;width:100%;table-layout:fixed}"
                "td,th{border:1px solid #d5d8da;padding:8px "
                "12px;overflow-wrap:anywhere}th{background:#f4f5f6;text-align:left}"
                "blockquote{border-left:3px solid "
                "#d5d8da;margin-left:0;padding-left:16px}aside{font-size:13px;color:#64686c}"
                "@media print{body{margin:0;max-width:none;padding:0}pre{white-space:pre-wrap}aside{color:#444}}"
                "</style></head><body><aside>%2</aside><main>%3</main></body></html>\n")
                .arg(title.toHtmlEscaped(), staticNote().toHtmlEscaped(), body))
        .toUtf8();
}

QString writePdf(QTemporaryFile &file, const QString &title, const QString &body, const ExportOptions &options)
{
    QTextDocument document;
    configureRichDocument(document, body);
    {
        QPdfWriter writer(&file);
        writer.setTitle(title);
        writer.setResolution(96);
        const auto size = options.pageSize == ExportPageSize::Letter ? QPageSize::Letter : QPageSize::A4;
        const auto margin = options.marginMillimeters;
        if (!writer.setPageLayout(QPageLayout(QPageSize(size), QPageLayout::Portrait,
                                              QMarginsF(margin, margin, margin, margin), QPageLayout::Millimeter))) {
            return QStringLiteral("Could not apply the PDF page settings.");
        }
        // A paginated document uses the selected printable area rather than QTextDocument::print's extra margins.
        document.setDocumentMargin(0);
        document.setPageSize(QSizeF(writer.pageLayout().paintRectPixels(writer.resolution()).size()));
        document.print(&writer);
    }
    if (!file.flush() || file.error() != QFileDevice::NoError || file.size() < 256 || !file.seek(0) ||
        file.read(5) != "%PDF-" || !file.seek(file.size() - 6) || !file.read(6).trimmed().endsWith("%%EOF")) {
        return QStringLiteral("Could not finish a valid PDF.");
    }
    return {};
}

QString writeOdt(QTemporaryFile &file, const QString &body)
{
    QTextDocument document;
    configureRichDocument(document, body);
    {
        QTextDocumentWriter writer(&file, "odf");
        if (!writer.write(&document)) {
            return QStringLiteral("Could not write the OpenDocument file.");
        }
    }
    // QTextDocumentWriter closes its device. Reopen the same staging file for validation and publication.
    if ((!file.isOpen() && !file.open()) || !file.flush() || file.error() != QFileDevice::NoError ||
        file.size() < 256 || !file.seek(0) || file.read(4) != QByteArray("PK\x03\x04", 4)) {
        return QStringLiteral("Could not finish a valid OpenDocument file.");
    }
    return {};
}
} // namespace

QList<ExportDescriptor> exportFormats()
{
    QList<ExportDescriptor> formats{
        {ExportFormat::Pdf, "pdf", "PDF", "pdf",
         description(QT_TRANSLATE_NOOP(
             "DocumentExport", "Printable static document with page settings. Interactive blocks remain source.")),
         true, true},
        {ExportFormat::Html, "html", "HTML", "html",
         description(QT_TRANSLATE_NOOP("DocumentExport",
                                       "Responsive static web page. Works offline; images appear as alt text.")),
         false, true},
    };
    if (QTextDocumentWriter::supportedDocumentFormats().contains("ODF")) {
        formats.append({ExportFormat::OpenDocument, "odt", "OpenDocument (ODT)", "odt",
                        description(QT_TRANSLATE_NOOP("DocumentExport",
                                                      "Editable static document for compatible word processors."))});
    }
    formats.append({ExportFormat::Markdown, "markdown", "Markdown", "md",
                    description(QT_TRANSLATE_NOOP("DocumentExport",
                                                  "Exact Markdown snapshot, including interactive source blocks."))});
    return formats;
}

std::optional<ExportFormat> exportFormat(const QString &id)
{
    for (const auto &descriptor : exportFormats()) {
        if (descriptor.id == id) {
            return descriptor.format;
        }
    }
    return std::nullopt;
}

ExportResult exportDocument(const QString &markdown, ExportFormat format, const QString &destination,
                            const ExportOptions &options)
{
    QString suffix;
    for (const auto &descriptor : exportFormats()) {
        if (descriptor.format == format) {
            suffix = descriptor.suffix;
            break;
        }
    }
    if (suffix.isEmpty()) {
        return {.error = QStringLiteral("This export format is not available.")};
    }
    const auto source = markdown.toUtf8();
    if (!markdown.isValidUtf16() || markdown.contains(QChar::Null) || source.size() > maxMarkdownBytes) {
        return {.error = QStringLiteral("Export supports up to 2 MiB of valid Markdown.")};
    }
    if (options.pageSize != ExportPageSize::A4 && options.pageSize != ExportPageSize::Letter) {
        return {.error = QStringLiteral("Unknown paper size.")};
    }
    if (options.marginMillimeters != 8 && options.marginMillimeters != 16 && options.marginMillimeters != 24) {
        return {.error = QStringLiteral("Choose 8, 16 or 24 mm margins.")};
    }
    if (format != ExportFormat::Pdf && (options.pageSize != ExportPageSize::A4 || options.marginMillimeters != 16)) {
        return {.error = QStringLiteral("Page settings apply only to PDF.")};
    }
    const auto target = project::newDestination(destination);
    if (target.isEmpty() || QFileInfo(target).suffix().compare(suffix, Qt::CaseInsensitive) != 0) {
        return {.error = QStringLiteral("Choose a new .%1 filename in an existing directory.").arg(suffix)};
    }
    QTemporaryFile temporary(QFileInfo(target).dir().filePath(".foluma-export-XXXXXX"));
    if (!temporary.open()) {
        return {.error = temporary.errorString()};
    }
    QString error;
    const auto title = QFileInfo(target).completeBaseName();
    if (format == ExportFormat::Markdown || format == ExportFormat::Html) {
        const auto bytes = format == ExportFormat::Markdown ? source : staticHtml(title, safeBody(source));
        if (temporary.write(bytes) != bytes.size()) {
            error = QStringLiteral("Could not write the complete export data.");
        }
    }
    else if (format == ExportFormat::Pdf) {
        error = writePdf(temporary, title, safeBody(source), options);
    }
    else if (format == ExportFormat::OpenDocument) {
        error = writeOdt(temporary, safeBody(source));
    }
    if (!error.isEmpty()) {
        return {.error = error};
    }
    const auto bytes = temporary.size();
    if (!temporary.flush() || temporary.error() != QFileDevice::NoError || !temporary.rename(target)) {
        return {.error = QStringLiteral("Could not publish the export; no existing file was replaced.")};
    }
    temporary.setAutoRemove(false);
    return {.bytes = bytes};
}

QString exportPdf(const QString &markdown, const QString &destination)
{
    return exportDocument(markdown, ExportFormat::Pdf, destination).error;
}
} // namespace foluma::files
