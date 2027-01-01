#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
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
};
int main(int argc, char **argv)
{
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
