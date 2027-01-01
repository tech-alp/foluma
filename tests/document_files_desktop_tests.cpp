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
