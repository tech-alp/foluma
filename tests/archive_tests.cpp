#include "project_archive.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
#include <quazip.h>
#include <quazipfile.h>
#include <quazipnewinfo.h>

namespace
{
bool write(const QString &path, const QByteArray &content)
{
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).absolutePath()) && file.open(QIODevice::WriteOnly) &&
           file.write(content) == content.size() && file.flush();
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

bool testZip(const QString &file, const QStringList &names, quint32 mode = 0100644U,
             const QByteArray &bytes = "# Plan\n", int repeats = 1)
{
    QuaZip zip(file);
    zip.setUtf8Enabled(true);
    zip.setFileNameCodec("UTF-8");
    if (!zip.open(QuaZip::mdCreate)) {
        return false;
    }
    for (qsizetype i = 0; i < names.size(); ++i) {
        QuaZipNewInfo info(names.at(i));
        info.externalAttr = (i == 0 ? 0100644U : mode) << 16;
        QuaZipFile entry(&zip);
        const int method = repeats == 1 ? 0 : Z_DEFLATED;
        if (!entry.open(QIODevice::WriteOnly, info, nullptr, 0, method)) {
            return false;
        }
        for (int copy = 0; copy < repeats; ++copy) {
            if (entry.write(bytes) != bytes.size()) {
                return false;
            }
        }
        entry.close();
        if (entry.getZipError() != 0) {
            return false;
        }
    }
    zip.close();
    return zip.getZipError() == 0;
}

bool hasNoStagingDirectories(const QTemporaryDir &folder)
{
    return QDir(folder.path()).entryList({QStringLiteral(".foluma-*")}, QDir::AllEntries | QDir::Hidden).isEmpty();
}
} // namespace

class ProjectArchiveTests : public QObject
{
    Q_OBJECT

private slots:
    void cliRoundTripIsByteIdentical()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const auto root = folder.filePath("Original");
        const auto document = QStringLiteral("Ödeme Planı.md");
        const auto asset = QStringLiteral("assets/şema.bin");
        const auto emptyAsset = QStringLiteral("assets/empty");
        const auto archive = folder.filePath("share.zip");
        const auto target = folder.filePath("Restored");
        const QByteArray markdown = "\xef\xbb\xbf# Ödeme Planı\r\n\r\n![şema](assets/şema.bin)\r\n";
        const QByteArray binary = QByteArray::fromHex("004f00ffbb120a");
        QVERIFY(write(QDir(root).filePath(document), markdown));
        QVERIFY(write(QDir(root).filePath(asset), binary));
        QVERIFY(write(QDir(root).filePath(emptyAsset), {}));
        QVERIFY(write(QDir(root).filePath("not-selected.txt"), "Not shared"));
        auto cli = [](const QStringList &args) {
            QProcess process;
            process.start(QStringLiteral(FOLUMA_CLI), args);
            if (!process.waitForFinished() || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
                return QJsonObject{{"error", QString::fromUtf8(process.readAllStandardError())}};
            }
            const auto json = QJsonDocument::fromJson(process.readAllStandardOutput());
            if (!json.isObject()) {
                return QJsonObject{{"error", "The CLI did not return a JSON object."}};
            }
            return json.object();
        };
        const auto packed = cli({"archive", "pack", root, document, archive, emptyAsset, asset});
        QVERIFY2(!packed.contains("error"), qPrintable(packed["error"].toString()));
        // macOS passes decomposed Unicode in argv. Compare the spelling canonically,
        // but verify the original Markdown/asset bytes separately.
        QCOMPARE(packed["document"].toString().normalized(QString::NormalizationForm_C), document);
        const auto second = folder.filePath("again.zip");
        const auto repacked = cli({"archive", "pack", root, document, second, asset, emptyAsset});
        QVERIFY2(!repacked.contains("error"), qPrintable(repacked["error"].toString()));
        QVERIFY(!read(archive).isEmpty());
        QCOMPARE(read(archive), read(second));

        const auto unpacked = cli({"archive", "unpack", archive, target});
        QVERIFY2(!unpacked.contains("error"), qPrintable(unpacked["error"].toString()));
        QCOMPARE(unpacked["document"].toString(), packed["document"].toString());
        QCOMPARE(read(QDir(target).filePath(document)), markdown);
        QCOMPARE(read(QDir(target).filePath(asset)), binary);
        QVERIFY(QFileInfo(QDir(target).filePath(emptyAsset)).isFile());
        QVERIFY(!QFileInfo::exists(QDir(target).filePath("not-selected.txt")));
        QCOMPARE(read(QDir(root).filePath(document)), markdown);
        QVERIFY(hasNoStagingDirectories(folder));
    }

    void rejectsUnsafeMembers_data()
    {
        QTest::addColumn<QStringList>("names");
        QTest::addColumn<quint32>("mode");
        QTest::newRow("relative-parent") << QStringList{"plan.md", "../outside.txt"} << 0100644U;
        QTest::newRow("windows-separator") << QStringList{"plan.md", "..\\outside.txt"} << 0100644U;
        QTest::newRow("rooted") << QStringList{"plan.md", "/outside.txt"} << 0100644U;
        QTest::newRow("duplicate") << QStringList{"plan.md", "assets/a", "assets/a"} << 0100644U;
        QTest::newRow("case-alias") << QStringList{"plan.md", "Assets/a", "assets/b"} << 0100644U;
        QTest::newRow("unicode-alias") << QStringList{"plan.md", QStringLiteral("ş/a"), QStringLiteral("s\u0327/b")}
                                       << 0100644U;
        QTest::newRow("file-directory-collision") << QStringList{"plan.md", "assets", "assets/a"} << 0100644U;
        QTest::newRow("symbolic-link") << QStringList{"plan.md", "assets/link"} << 0120777U;
        QTest::newRow("device-name") << QStringList{"plan.md", "con.txt"} << 0100644U;
        QTest::newRow("two-documents") << QStringList{"plan.md", "notes.md"} << 0100644U;
    }

    void rejectsUnsafeMembers()
    {
        QFETCH(QStringList, names);
        QFETCH(quint32, mode);
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const auto input = folder.filePath("invalid.zip");
        const auto target = folder.filePath("target");
        QVERIFY(testZip(input, names, mode));
        QVERIFY(!foluma::archive::unpack(input, target));
        QVERIFY(!QFileInfo::exists(target));
        QVERIFY(!QFileInfo::exists(folder.filePath("outside.txt")));
        QVERIFY(hasNoStagingDirectories(folder));
    }

    void sizeAndIntegrityFailClosed()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const auto zip = folder.filePath("input.zip");
        const auto target = folder.filePath("target");
        QVERIFY(testZip(zip, {"plan.md", "big.bin"}, 0100644U, QByteArray(64 * 1024, 'a'), 1025));
        QVERIFY(!foluma::archive::unpack(zip, target));
        QVERIFY(!QFileInfo::exists(target));
        QVERIFY(hasNoStagingDirectories(folder));

        const auto corrupt = folder.filePath("corrupt.zip");
        QVERIFY(testZip(corrupt, {"plan.md"}, 0100644U, "Preserve these bytes"));
        auto bytes = read(corrupt);
        auto index = bytes.indexOf("Preserve these bytes");
        QVERIFY(index >= 0);
        bytes[index] = 'X'; // Change a stored byte without updating its recorded CRC.
        QVERIFY(write(corrupt, bytes));
        QVERIFY(!foluma::archive::unpack(corrupt, target));
        QVERIFY(!QFileInfo::exists(target));
        QVERIFY(hasNoStagingDirectories(folder));
    }

    void existingPathsAndLinkedInputRemainUntouched()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const auto root = folder.filePath("project");
        const auto zip = folder.filePath("project.zip");
        const auto occupied = folder.filePath("existing");
        QVERIFY(write(QDir(root).filePath("plan.md"), "# Plan\n"));
        QVERIFY(write(QDir(occupied).filePath("keep.txt"), "Do not replace"));
        QVERIFY(foluma::archive::pack(root, "plan.md", {}, zip));
        const auto savedZip = read(zip);
        QVERIFY(!foluma::archive::pack(root, "plan.md", {}, zip));
        QCOMPARE(read(zip), savedZip);
        QVERIFY(!foluma::archive::unpack(zip, occupied));
        QCOMPARE(read(QDir(occupied).filePath("keep.txt")), QByteArray("Do not replace"));

#ifdef Q_OS_UNIX
        const auto linked = QDir(root).filePath("linked");
        QVERIFY(QFile::link(occupied, linked));
        const auto rejected = folder.filePath("rejected.zip");
        QVERIFY(!foluma::archive::pack(root, "plan.md", {"linked/keep.txt"}, rejected));
        QVERIFY(!QFileInfo::exists(rejected));
#endif
        QVERIFY(hasNoStagingDirectories(folder));
    }
};

QTEST_GUILESS_MAIN(ProjectArchiveTests)
#include "archive_tests.moc"
