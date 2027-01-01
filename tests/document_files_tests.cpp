#include "document_files.hpp"
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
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
