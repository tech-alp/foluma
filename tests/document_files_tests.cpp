#include "document_export.hpp"
#include "document_files.hpp"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextDocumentWriter>
#include <QtTest>
#include <foluma/markdown.hpp>
#include <foluma/render.hpp>

using namespace foluma;

namespace
{
bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::NewOnly) && file.write(bytes) == bytes.size();
}
QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}
} // namespace

class DocumentFilesTests : public QObject
{
    Q_OBJECT
private slots:
    void attachmentRoundTrip()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir(dir.path()).mkdir("assets"));
        const auto document = dir.filePath("plan.md");
        const auto file = dir.filePath(QString::fromUtf8("assets/Örnek [final] (1).txt"));
        QVERIFY(writeFile(document, "# Plan\n"));
        QVERIFY(writeFile(file, "hello"));
        const auto markdown = files::attachmentMarkdown(document, QUrl::fromLocalFile(file));
        QVERIFY(!markdown.isEmpty());
        const auto info = files::inspectAttachment(document, markdown);
        QVERIFY(info);
        QCOMPARE(info.name, QString::fromUtf8("Örnek [final] (1).txt"));
        QCOMPARE(info.mimeType, QStringLiteral("text/plain"));
        QCOMPARE(info.bytes, 5);
        QCOMPARE(info.absolutePath, file);
        QCOMPARE(readFile(document), QByteArray("# Plan\n"));
        QCOMPARE(readFile(file), QByteArray("hello"));

        const auto state = MarkdownCodec(Registry{})
                               .parse((markdown + "\n\n[Plain](assets/file.txt)\n\n"
                                                  "Link [inside](assets/a.txt \"foluma-attachment\").\n")
                                          .toStdString());
        QCOMPARE(state.blocks.at(0).type, std::string("attachment"));
        QCOMPARE(state.blocks.at(1).type, std::string("paragraph"));
        QCOMPARE(state.blocks.at(2).type, std::string("paragraph"));
        QVERIFY(!attachmentTarget("[ordinary](assets/file.txt)"));
        QVERIFY(!attachmentTarget("Inline [marked](assets/file.txt \"foluma-attachment\")"));
        QVERIFY(!attachmentTarget("`[marked](assets/file.txt \"foluma-attachment\")`"));
    }
    void rejectUnsafeAttachments()
    {
        QTemporaryDir dir, outside;
        QVERIFY(dir.isValid() && outside.isValid());
        const auto document = dir.filePath("plan.md");
        const auto external = outside.filePath("outside.txt");
        const auto internal = dir.filePath("file.txt");
        QVERIFY(writeFile(document, "# Plan"));
        QVERIFY(writeFile(external, "outside"));
        QVERIFY(writeFile(internal, "inside"));
        QVERIFY(QFile::link(external, dir.filePath("outside-link.txt")));
        QVERIFY(QFile::link(internal, dir.filePath("inside-link.txt")));
        QVERIFY(QFile::link(outside.path(), dir.filePath("linked-directory")));
        QVERIFY(files::attachmentMarkdown(document, QUrl::fromLocalFile(external)).isEmpty());
        QVERIFY(files::attachmentMarkdown(document, QUrl::fromLocalFile(dir.filePath("inside-link.txt"))).isEmpty());
        QVERIFY(files::attachmentMarkdown(QString(), QUrl::fromLocalFile(internal)).isEmpty());
        const QStringList unsafe{
            "../file.txt", "%2e%2e/file.txt",   "file:///etc/passwd",  "https://example.invalid/a",
            "/file.txt",   "file.txt#fragment", "file.txt?q=yes",      "file.txt%00",
            "a%5cb.txt",   "outside-link.txt",  "inside-link.txt",     "linked-directory/outside.txt",
            "missing.txt", "linked-directory",  "file.txt/../file.txt"};
        for (const auto &target : unsafe) {
            const auto markdown = QStringLiteral("[file](%1 \"foluma-attachment\")").arg(target);
            QVERIFY2(!files::inspectAttachment(document, markdown), qPrintable(target));
        }
        QCOMPARE(readFile(external), QByteArray("outside"));
        QCOMPARE(readFile(internal), QByteArray("inside"));
    }
    void writesRealPdfAndNeverOverwrites()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString markdown = QStringLiteral("# Türkçe çalışma\n\n"
                                          "[Qt](https://doc.qt.io/) and [local](file:///tmp/private.txt).\n\n"
                                          "| Value | Result |\n| --- | --- |\n| 42 | ready |\n\n"
                                          "```cpp\nif (a < b) { run(); }\n```\n\n"
                                          "![image alt](https://example.invalid/image.png)\n\n");
        for (int i = 0; i < 100; ++i) {
            markdown +=
                QStringLiteral("Paragraph %1: Lorem ipsum dolor sit amet, consectetur adipiscing elit.\n\n").arg(i);
        }
        markdown += "End of the document.\n";
        const auto destination = dir.filePath("export.pdf");
        const auto error = files::exportPdf(markdown, destination);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        const auto original = readFile(destination);
        QVERIFY(original.startsWith("%PDF-"));
        QVERIFY(original.trimmed().endsWith("%%EOF"));
        QVERIFY(original.count("/Type /Page") > 2); // page tree + multiple pages
        QVERIFY(!files::exportPdf("Different data", destination).isEmpty());
        QCOMPARE(readFile(destination), original);
        QVERIFY(!files::exportPdf("Wrong suffix", dir.filePath("not-a-pdf.txt")).isEmpty());
        QVERIFY(!QFile::exists(dir.filePath("not-a-pdf.txt")));
        QVERIFY(writeFile(dir.filePath("missing.pdf"), "temporary"));
        QVERIFY(QFile::link(dir.filePath("missing.pdf"), dir.filePath("dangling.pdf")));
        QVERIFY(QFile::remove(dir.filePath("missing.pdf")));
        QVERIFY(!files::exportPdf("No overwrite", dir.filePath("dangling.pdf")).isEmpty());
        QVERIFY(QFileInfo(dir.filePath("dangling.pdf")).isSymLink());
        QVERIFY(!QFile::exists(dir.filePath("missing.pdf")));
    }
    void registryAndRealFormats()
    {
        using namespace files;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto formats = exportFormats();
        QVERIFY(exportFormat("pdf") == ExportFormat::Pdf);
        QVERIFY(exportFormat("html") == ExportFormat::Html);
        QVERIFY(exportFormat("markdown") == ExportFormat::Markdown);
        QVERIFY(!exportFormat("epub"));
        QCOMPARE(exportFormat("odt").has_value(), QTextDocumentWriter::supportedDocumentFormats().contains("ODF"));
        QCOMPARE(formats.size(), exportFormat("odt") ? 4 : 3);
        const QByteArray source = "# Türkçe\r\n\r\n| Col | Value |\r\n| --- | --- |\r\n| ş | 42 |\r\n\r\n"
                                  "[Qt](https://doc.qt.io/qt-6/) [local](file:///tmp/private.txt) "
                                  "[bad](javascript:alert%281%29)\r\n\r\n"
                                  "![alt](https://example.invalid/img.png)\r\n\r\n<script>alert('no')</script>\r\n\r\n"
                                  "```cpp\r\nif (a < b) { run(); }\r\n```\r\n";
        const auto text = QString::fromUtf8(source);
        const auto md = dir.filePath("snapshot.md");
        auto result = exportDocument(text, ExportFormat::Markdown, md);
        QVERIFY2(result, qPrintable(result.error));
        QCOMPARE(result.bytes, source.size());
        QCOMPARE(readFile(md), source);
        const auto htmlPath = dir.filePath("report.html");
        result = exportDocument(text, ExportFormat::Html, htmlPath);
        QVERIFY2(result, qPrintable(result.error));
        const auto html = readFile(htmlPath);
        QVERIFY(html.startsWith("<!doctype html>"));
        QVERIFY(html.contains("utf-8"));
        QVERIFY(html.contains("default-src 'none'"));
        QVERIFY(html.contains("Türkçe"));
        QVERIFY(html.contains("<table>"));
        QVERIFY(html.contains("if (a &lt; b)"));
        QVERIFY(html.contains("href="));
        QVERIFY(html.contains("https://doc.qt.io/qt-6/"));
        QVERIFY(!html.contains("file:///tmp/private.txt"));
        QVERIFY(!html.contains("javascript:"));
        QVERIFY(!html.contains("<script>"));
        QVERIFY(!html.contains("<img"));
        QVERIFY(!html.contains("example.invalid"));
        QVERIFY(!exportDocument("replace", ExportFormat::Html, htmlPath));
        QCOMPARE(readFile(htmlPath), html);
        const auto pdfPath = dir.filePath("letter.pdf");
        result = exportDocument(text, ExportFormat::Pdf, pdfPath, {ExportPageSize::Letter, 8});
        QVERIFY2(result, qPrintable(result.error));
        const auto pdf = readFile(pdfPath);
        QVERIFY(pdf.startsWith("%PDF-"));
        QVERIFY(pdf.contains("612.000000 792.000000") ||
                pdf.contains("612 792")); // US Letter page dimensions in points.
        QVERIFY(!exportDocument(text, ExportFormat::Html, dir.filePath("settings.html"), {ExportPageSize::Letter, 8}));
        QVERIFY(!QFile::exists(dir.filePath("settings.html")));
        QVERIFY(!exportDocument(text, ExportFormat::Pdf, dir.filePath("invalid.pdf"), {ExportPageSize::A4, 2}));
        QVERIFY(!exportDocument(text, ExportFormat::Markdown, dir.filePath("bad.txt")));
        if (exportFormat("odt")) {
            const auto odt = dir.filePath("report.odt");
            result = exportDocument(text, ExportFormat::OpenDocument, odt);
            QVERIFY2(result, qPrintable(result.error));
            QVERIFY(readFile(odt).startsWith(QByteArray("PK\x03\x04", 4)));
            QVERIFY(!exportDocument("replace", ExportFormat::OpenDocument, odt));
        }
    }
    void genericCli()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto source = dir.filePath("original.md");
        const QByteArray original = "# Türkçe\r\n\r\nExact source.\r\n";
        QVERIFY(writeFile(source, original));
        QProcess process;
        process.start(QStringLiteral(FOLUMA_CLI), {"export", "formats"});
        QVERIFY(process.waitForFinished(20000));
        QCOMPARE(process.exitCode(), 0);
        const auto catalog = QJsonDocument::fromJson(process.readAllStandardOutput());
        QVERIFY(catalog.isObject());
        const auto formats = catalog.object().value("formats").toArray();
        QCOMPARE(formats.size(), files::exportFormats().size());
        const auto md = dir.filePath("copy.md");
        process.start(QStringLiteral(FOLUMA_CLI), {"export", "markdown", source, md});
        QVERIFY(process.waitForFinished(20000));
        QCOMPARE(process.exitCode(), 0);
        QCOMPARE(readFile(md), original);
        QCOMPARE(readFile(source), original);
        const auto pdf = dir.filePath("letter.pdf");
        process.start(QStringLiteral(FOLUMA_CLI),
                      {"export", "pdf", source, pdf, "--paper", "letter", "--margins", "24"});
        QVERIFY(process.waitForFinished(20000));
        QVERIFY2(process.exitCode() == 0, process.readAllStandardError().constData());
        QVERIFY(readFile(pdf).contains("612.000000 792.000000") || readFile(pdf).contains("612 792"));
        process.start(QStringLiteral(FOLUMA_CLI), {"export", "html", source, pdf});
        QVERIFY(process.waitForFinished(20000));
        QVERIFY(process.exitCode() != 0);
    }
    void actualCli()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto document = dir.filePath("plan.md");
        const auto asset = dir.filePath("file.txt");
        QVERIFY(writeFile(document, "# Hello\n\nReal text.\n"));
        QVERIFY(writeFile(asset, "asset"));
        QProcess process;
        process.start(QStringLiteral(FOLUMA_CLI), {"attachment", document, asset});
        QVERIFY(process.waitForFinished(20000));
        QCOMPARE(process.exitCode(), 0);
        QVERIFY(process.readAllStandardOutput().contains("foluma-attachment"));
        const auto pdf = dir.filePath("export.pdf");
        process.start(QStringLiteral(FOLUMA_CLI), {"pdf", document, pdf});
        QVERIFY(process.waitForFinished(20000));
        QVERIFY2(process.exitCode() == 0, process.readAllStandardError().constData());
        QVERIFY(readFile(pdf).startsWith("%PDF-"));
        QCOMPARE(readFile(document), QByteArray("# Hello\n\nReal text.\n"));
        process.start(QStringLiteral(FOLUMA_CLI), {"pdf", document, pdf});
        QVERIFY(process.waitForFinished(20000));
        QVERIFY(process.exitCode() != 0);
    }
};
QTEST_MAIN(DocumentFilesTests)
#include "document_files_tests.moc"
