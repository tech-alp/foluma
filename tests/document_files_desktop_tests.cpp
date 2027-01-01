#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>

using namespace foluma::desktop;
namespace
{
QQuickItem *named(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name) {
        return root;
    }
    for (auto child : root->childItems()) {
        if (auto found = named(child, name)) {
            return found;
        }
    }
    return nullptr;
}
bool write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::NewOnly) && file.write(bytes) == bytes.size();
}
// This child never touches a real user document or destination. It simulates an interrupted
// renderer (including its partial temporary output) and a completed worker awaiting publication.
int syntheticVisualWorker(const QString &requestPath)
{
    QFile request(requestPath);
    if (!request.open(QIODevice::ReadOnly)) {
        return 2;
    }
    const auto parsed = QJsonDocument::fromJson(request.readAll());
    if (!parsed.isObject()) {
        return 2;
    }
    const auto data = parsed.object();
    const auto target = data.value("destination").toString();
    const auto mode = data.value("source").toString();
    const auto folder = QFileInfo(target).dir();
    if (!write(folder.filePath(".foluma-visual-partial"), "private synthetic output")) {
        return 3;
    }
    if (mode.contains("failure")) {
        return 4;
    }
    if (mode.contains("late-conflict")) {
        if (!write(target, "%PDF-" + QByteArray(128, 'x') + "%%EOF\n")) {
            return 5;
        }
        for (int i = 0; i < 500 && !folder.exists("go"); ++i) {
            QThread::msleep(10);
        }
        if (!folder.exists("go")) {
            return 6;
        }
        std::fputs("{\"ok\":true,\"pages\":1}\n", stdout);
        return 0;
    }
    QThread::sleep(20);
    return 7;
}
} // namespace
class UrlCapture : public QObject
{
    Q_OBJECT
public:
    QUrl opened;
public slots:
    void capture(const QUrl &url) { opened = url; }
};
class DocumentFilesDesktopTests : public QObject
{
    Q_OBJECT
private slots:
    void actualCardAndPdf()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("plan.md");
        QVERIFY(QDir(dir.path()).mkdir("assets"));
        const auto attachment = dir.filePath("assets/design-notes.txt");
        QVERIFY(write(
            path,
            "# Release review\n\nDesign handoff and local assets.\n\n[Ordinary link](assets/design-notes.txt)\n"));
        QVERIFY(write(attachment, "Sample file data\n"));
        ViewerController host;
        QVERIFY(host.openPath(path));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        window->resize(1100, 750);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *blocks = host.model()->blocks();
        const auto markdown = host.attachmentMarkdown(QUrl::fromLocalFile(attachment));
        QVERIFY(!markdown.isEmpty());
        const auto id = blocks->insertAfter(blocks->idAt(1), markdown, host.model()->revision());
        QVERIFY(!id.isEmpty());
        QCOMPARE(blocks->block(id).value("blockType").toString(), QStringLiteral("attachment"));
        const auto cardName = "attachmentCard_" + id;
        QTRY_VERIFY(named(window->contentItem(), cardName));
        QTRY_VERIFY(named(window->contentItem(), cardName)->property("available").toBool());
        auto *card = named(window->contentItem(), cardName);
        QCOMPARE(card->property("info").toMap().value("name").toString(), QStringLiteral("design-notes.txt"));
        auto *button = named(window->contentItem(), "revealAttachment_" + id);
        QVERIFY(button);
        UrlCapture capture;
        QDesktopServices::setUrlHandler("file", &capture, "capture");
        const auto position = button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, position);
        QDesktopServices::unsetUrlHandler("file");
        QTRY_COMPARE(capture.opened, QUrl::fromLocalFile(QFileInfo(attachment).absolutePath()));
        QCOMPARE(host.pendingLink(), QUrl{});
        QVERIFY(host.model()->dirty());

        const auto pdf = dir.filePath("review.pdf");
        QVERIFY(host.exportPdf(QUrl::fromLocalFile(pdf)));
        QFile actual(pdf);
        QVERIFY(actual.open(QIODevice::ReadOnly));
        QVERIFY(actual.read(5) == "%PDF-");
        QVERIFY(host.model()->dirty()); // Export must not save or clear the document.
        QVERIFY(!host.exportPdf(QUrl::fromLocalFile(pdf)));
        host.clearError();
        QVERIFY(host.model()->undo());
        QTRY_VERIFY(!named(window->contentItem(), cardName));
        QVERIFY(QFileInfo::exists(attachment));
        QVERIFY(host.model()->redo());
        QTRY_VERIFY(named(window->contentItem(), cardName));
        const auto screenshot = qEnvironmentVariable("FOLUMA_ATTACHMENT_SCREENSHOT");
        if (!screenshot.isEmpty()) {
            QTest::qWait(150);
            QVERIFY(window->grabWindow().save(screenshot));
        }
    }
    void actualExportDialog()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("plan.md");
        const QByteArray original =
            "# Türkçe çalışma\n\nRelease review.\n\n| Alan | Durum |\n| --- | --- |\n| PDF | Hazır |\n";
        QVERIFY(write(path, original));
        ViewerController host;
        QVERIFY(host.openPath(path));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        window->resize(1200, 760);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const auto click = [&](const QString &name) {
            // Match the native displayed geometry before sending the next event.
            QTest::qWait(100);
            if (window->grabWindow().isNull()) {
                return false;
            }
            auto *item = named(window->contentItem(), name);
            if (!item || !item->isVisible() || item->width() <= 0 || item->height() <= 0) {
                return false;
            }
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
            return true;
        };
        auto *popup = window->findChild<QObject *>("documentExportDialog");
        auto *picker = window->findChild<QObject *>("exportDestination");
        QVERIFY(popup && picker);
        QVERIFY(click("openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "exportAction"));
        QVERIFY(click("exportAction"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QTRY_VERIFY(named(window->contentItem(), "exportFormat_pdf"));
        QCOMPARE(popup->property("formats").toList().size(), host.exportFormats().size());
        QCOMPARE(picker->property("defaultSuffix").toString(), QStringLiteral("pdf"));
        auto *layoutMode = named(window->contentItem(), "exportLayoutMode");
        QVERIFY(layoutMode && layoutMode->setProperty("currentIndex", 1));
        auto *paper = named(window->contentItem(), "exportPaperSize");
        auto *margins = named(window->contentItem(), "exportMargins");
        QVERIFY(paper && margins && paper->isVisible() && margins->isVisible());
        const auto screenshot = qEnvironmentVariable("FOLUMA_EXPORT_SCREENSHOT");
        if (!screenshot.isEmpty()) {
            QTest::qWait(150);
            QVERIFY(window->grabWindow().save(screenshot));
        }
        QVERIFY(paper->setProperty("currentIndex", 1));
        QVERIFY(margins->setProperty("currentIndex", 0));
        const auto pdf = dir.filePath("letter.pdf");
        QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(pdf)));
        QVERIFY(QMetaObject::invokeMethod(picker, "accepted"));
        QTRY_VERIFY(QFileInfo::exists(pdf));
        QTRY_VERIFY(!popup->property("opened").toBool());
        QFile actual(pdf);
        QVERIFY(actual.open(QIODevice::ReadOnly));
        const auto pdfBytes = actual.readAll();
        QVERIFY(pdfBytes.contains("612.000000 792.000000") || pdfBytes.contains("612 792"));
        QVERIFY(!host.model()->dirty());

        QVERIFY(QMetaObject::invokeMethod(popup, "begin"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QTRY_VERIFY(named(window->contentItem(), "exportFormat_html"));
        QVERIFY(click("exportFormat_html"));
        QTRY_COMPARE(picker->property("defaultSuffix").toString(), QStringLiteral("html"));
        QVERIFY(layoutMode->setProperty("currentIndex", 1));
        QTRY_VERIFY(!paper->isVisible());
        const auto html = dir.filePath("report.html");
        QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(html)));
        QVERIFY(QMetaObject::invokeMethod(picker, "accepted"));
        QTRY_VERIFY(QFileInfo::exists(html));
        QTRY_VERIFY(!popup->property("opened").toBool());

        QVERIFY(QMetaObject::invokeMethod(popup, "begin"));
        QTRY_VERIFY(popup->property("opened").toBool());
        if (named(window->contentItem(), "exportFormat_odt")) {
            QVERIFY(click("exportFormat_odt"));
            QTRY_COMPARE(picker->property("defaultSuffix").toString(), QStringLiteral("odt"));
            const auto odt = dir.filePath("report.odt");
            QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(odt)));
            QVERIFY(QMetaObject::invokeMethod(picker, "accepted"));
            QTRY_VERIFY(QFileInfo::exists(odt));
            QTRY_VERIFY(!popup->property("opened").toBool());
            QFile editable(odt);
            QVERIFY(editable.open(QIODevice::ReadOnly));
            QVERIFY(editable.read(4) == QByteArray("PK\x03\x04", 4));
            QVERIFY(QMetaObject::invokeMethod(popup, "begin"));
            QTRY_VERIFY(popup->property("opened").toBool());
        }
        auto *blocks = host.model()->blocks();
        QVERIFY(!blocks->insertAfter(blocks->idAt(1), "New committed text.", host.model()->revision()).isEmpty());
        QVERIFY(!popup->property("currentSnapshot").toBool());
        const auto stale = dir.filePath("stale.pdf");
        QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(stale)));
        QVERIFY(QMetaObject::invokeMethod(picker, "accepted"));
        QVERIFY(!QFileInfo::exists(stale));
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        QTRY_VERIFY(!popup->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(popup, "begin"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QTRY_VERIFY(named(window->contentItem(), "exportFormat_markdown"));
        QVERIFY(click("exportFormat_markdown"));
        QTRY_COMPARE(picker->property("defaultSuffix").toString(), QStringLiteral("md"));
        const auto md = dir.filePath("working-copy.md");
        QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(md)));
        QVERIFY(QMetaObject::invokeMethod(picker, "accepted"));
        QTRY_VERIFY(QFileInfo::exists(md));
        QFile snapshot(md), source(path);
        QVERIFY(snapshot.open(QIODevice::ReadOnly) && source.open(QIODevice::ReadOnly));
        QCOMPARE(snapshot.readAll(), host.model()->source().toUtf8());
        QCOMPARE(source.readAll(), original);
        QVERIFY(host.model()->dirty());
    }
    void interruptedVisualExportCleansPrivateStage_data()
    {
        QTest::addColumn<QString>("mode");
        for (const auto *mode : {"timeout", "kill", "failure", "late-conflict", "destroy", "failed-start"}) {
            QTest::newRow(mode) << QString::fromLatin1(mode);
        }
    }
    void interruptedVisualExportCleansPrivateStage()
    {
        QFETCH(QString, mode);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto source = "# Fixture " + mode.toUtf8() + "\n";
        const auto path = dir.filePath("source.md");
        const auto destination = dir.filePath("result.pdf");
        QVERIFY(write(path, source));
        QVERIFY(write(dir.filePath("neighbor.txt"), "neighbor"));
        auto host = std::make_unique<ViewerController>();
        QVERIFY(host->openPath(path));
        const auto revision = host->model()->revision();
        host->setVisualExportExecutable(mode == "failed-start" ? dir.filePath("missing-executable")
                                                               : QCoreApplication::applicationFilePath());
        host->setVisualExportTimeout(mode == "timeout" ? std::chrono::seconds(2) : std::chrono::seconds(10));
        QSignalSpy finished(host.get(), &ViewerController::visualExportFinished);
        QVERIFY(host->startVisualExport("pdf", QUrl::fromLocalFile(destination), "a4", 16, {}));
        const auto stages = [&] {
            return QDir(dir.path()).entryList({".foluma-visual-*"}, QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot);
        };
        if (mode != "failure" && mode != "failed-start") {
            QTRY_COMPARE_WITH_TIMEOUT(stages().size(), 1, 1000);
            const auto stage = dir.filePath(stages().first());
#ifdef Q_OS_UNIX
            const auto permissions = QFileInfo(stage).permissions();
            QVERIFY(!(permissions & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
                                     QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther)));
#endif
            QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(QDir(stage).filePath(".foluma-visual-partial")), 1500);
            QVERIFY(!QFileInfo::exists(destination));
            if (mode == "late-conflict") {
                QTRY_VERIFY(QFileInfo::exists(QDir(stage).filePath("result.pdf")));
                QVERIFY(write(destination, "existing destination"));
                QVERIFY(write(QDir(stage).filePath("go"), "publish"));
            }
            else if (mode == "kill") {
                auto *worker = host->findChild<QProcess *>();
                QVERIFY(worker);
                worker->kill();
            }
            else if (mode == "destroy") {
                host.reset();
            }
        }
        if (host) {
            QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
            QVERIFY(!finished.first().first().toBool());
            QVERIFY(!host->visualExportBusy());
            QCOMPARE(host->model()->revision(), revision);
        }
        QTRY_VERIFY(stages().isEmpty());
        QFile original(path);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), source);
        QFile neighbor(dir.filePath("neighbor.txt"));
        QVERIFY(neighbor.open(QIODevice::ReadOnly));
        QCOMPARE(neighbor.readAll(), QByteArray("neighbor"));
        if (mode == "late-conflict") {
            QFile existing(destination);
            QVERIFY(existing.open(QIODevice::ReadOnly));
            QCOMPARE(existing.readAll(), QByteArray("existing destination"));
        }
        else {
            QVERIFY(!QFileInfo::exists(destination));
        }
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), mode == "late-conflict" ? 3 : 2);
    }
    void actualVisualExport_data()
    {
        QTest::addColumn<bool>("dark");
        QTest::newRow("light") << false;
        QTest::newRow("dark") << true;
    }
    void actualVisualExport()
    {
        QFETCH(bool, dark);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray source = R"md(# Foluma · Visual document

```foluma
{"schemaVersion":1,"documentId":"visual-demo","blockId":"main","type":"foluma.plan","title":"Visual demo","tasks":[{"id":"a","status":"todo","note":"","reviewed":false},{"id":"b","status":"doing","note":"","reviewed":false},{"id":"c","status":"done","note":"","reviewed":true}]}
```

Editor typography, native cards and tables.

| Module | Status |
| --- | --- |
| Visual export | Ready |
| Theme tokens | Verified |

```cpp
if (ready) {
    exportVisual();
}
```

{{kanban source="main"}}
{{/kanban}}

## Design
<!-- foluma-task:a -->

Prepare visual tokens.

## Native renderer
<!-- foluma-task:b -->

Draw the actual document.

## Quality check
<!-- foluma-task:c -->

Verified output.

```text
)md";
        for (int line = 0; line < 100; ++line) {
            source +=
                QStringLiteral("Long block row %1 — preserve every line.\n").arg(line, 3, 10, QChar('0')).toUtf8();
        }
        source += "```\n\n## End of document\n\nFINAL VISUAL MARKER\n";
        const auto path = dir.filePath("visual.md");
        QVERIFY(write(path, source));
        ViewerController host;
        host.setVisualExportExecutable(QStringLiteral(FOLUMA_VISUAL_EXECUTABLE));
        QVERIFY(host.openPath(path));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        window->resize(1360, 1000);
        QVERIFY(window->setProperty("darkTheme", dark));
        QVERIFY(window->setProperty("textWidth", 640));
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *document = named(window->contentItem(), "desktopDocument");
        auto *view = named(window->contentItem(), "documentScroll");
        QVERIFY(document && view);
        auto *blocks = host.model()->blocks();
        QVERIFY(!blocks->insertAfter(blocks->idAt(1), "Unsaved committed editor text.", host.model()->revision())
                     .isEmpty());
        QVERIFY(host.model()->dirty());
        const auto revision = host.model()->revision();
        QTest::qWait(200);
        const auto beforeY = view->property("contentY").toReal();
        const auto appearanceWidth = document->width();
        const auto evidence = qEnvironmentVariable("FOLUMA_VISUAL_QA");
        const QString stem = dark ? "Dark" : "Light";
        const auto outputFolder = evidence.isEmpty() ? dir.path() : evidence;
        if (!evidence.isEmpty()) {
            // Actual live editor content, cropped to the same column geometry as the isolated renderer.
            const auto frame = window->grabWindow();
            const auto scale = qreal(frame.width()) / window->width();
            const auto left = (std::max) (0, int(std::floor(view->property("contentInset").toReal() - 8)));
            const auto right =
                (std::min) (int(std::floor(view->width())),
                            int(std::ceil(view->width() - view->property("trailingInset").toReal() + 8)));
            const auto scene = view->mapToScene(QPointF(0, 0));
            const QRect area(qRound((scene.x() + left) * scale), qRound(scene.y() * scale),
                             qRound((right - left) * scale), qRound((view->height() - 55) * scale));
            QVERIFY(frame.rect().contains(area));
            QVERIFY(frame.copy(area).save(QDir(outputFolder).filePath("Editor-" + stem + ".png")));
        }
        const auto click = [&](const QString &name) {
            // Match the native displayed geometry before sending the next event.
            QTest::qWait(100);
            if (window->grabWindow().isNull()) {
                return false;
            }
            auto *item = named(window->contentItem(), name);
            if (!item || !item->isVisible() || item->width() <= 0 || item->height() <= 0) {
                return false;
            }
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
            return true;
        };
        auto *popup = window->findChild<QObject *>("documentExportDialog");
        auto *picker = window->findChild<QObject *>("exportDestination");
        QVERIFY(popup && picker);
        QVERIFY(click("openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "exportAction"));
        QVERIFY(click("exportAction"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QVERIFY(popup->property("visualMode").toBool());
        const auto pdf = QDir(outputFolder).filePath("Foluma-Visual-" + stem + ".pdf");
        QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(pdf)));
        QVERIFY(QMetaObject::invokeMethod(picker, "accepted"));
        QTRY_VERIFY_WITH_TIMEOUT(!host.visualExportBusy(), 90000);
        QVERIFY2(QFileInfo(pdf).size() > 10000, qPrintable(host.error()));
        QVERIFY(QDir(outputFolder).entryList({".foluma-visual-*"}, QDir::Dirs | QDir::Hidden).isEmpty());
        QFile actual(pdf);
        QVERIFY(actual.open(QIODevice::ReadOnly));
        const auto bytes = actual.readAll();
        QVERIFY(bytes.startsWith("%PDF-"));
        QVERIFY(bytes.count("/Type /Page") > 3);
        // Same destination must fail before launching a worker, without replacing the completed output.
        QVERIFY(!host.startVisualExport("pdf", QUrl::fromLocalFile(pdf), "a4", 16, {}));
        QVERIFY(!host.visualExportBusy());
        QVERIFY(actual.seek(0));
        QCOMPARE(actual.readAll(), bytes);
        QTRY_VERIFY(!popup->property("opened").toBool());
        QCOMPARE(host.model()->revision(), revision);
        QCOMPARE(view->property("contentY").toReal(), beforeY);
        QCOMPARE(document->width(), appearanceWidth);
        QVERIFY(host.model()->dirty());
        QFile sourceFile(path);
        QVERIFY(sourceFile.open(QIODevice::ReadOnly));
        QCOMPARE(sourceFile.readAll(), source);
        if (!dark) {
            QVERIFY(QMetaObject::invokeMethod(popup, "begin"));
            QTRY_VERIFY(popup->property("opened").toBool());
            QVERIFY(click("exportFormat_html"));
            QTRY_VERIFY(popup->property("visualMode").toBool());
            const auto html = QDir(outputFolder).filePath("Foluma-Visual.html");
            QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(html)));
            QVERIFY(QMetaObject::invokeMethod(picker, "accepted"));
            QTRY_VERIFY_WITH_TIMEOUT(!host.visualExportBusy(), 90000);
            QVERIFY2(QFileInfo(html).size() > 10000, qPrintable(host.error()));
            QFile page(html);
            QVERIFY(page.open(QIODevice::ReadOnly));
            const auto raster = page.readAll();
            QVERIFY(raster.count("data:image/png;base64,") >= 3);
            QVERIFY(!raster.contains("<script"));
            QVERIFY(raster.contains("default-src 'none'"));
            QCOMPARE(host.model()->revision(), revision);
            QCOMPARE(view->property("contentY").toReal(), beforeY);
        }
    }
};
int main(int argc, char **argv)
{
    if (argc == 3 && QByteArray(argv[1]) == "--visual-export-worker") {
        QCoreApplication app(argc, argv);
        return syntheticVisualWorker(QString::fromLocal8Bit(argv[2]));
    }
    QGuiApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    const QTemporaryDir settings;
    if (!settings.isValid()) {
        return 1;
    }
    QCoreApplication::setOrganizationName("FolumaDocumentFilesTests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, settings.path());
    DocumentFilesDesktopTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "document_files_desktop_tests.moc"
