#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
#include <foluma/block_document.hpp>
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>

using namespace foluma;
using namespace foluma::desktop;
namespace
{
const QByteArray nativeSource = R"({
 "format":"foluma.blocks", "version":1, "id":"release-prep",
 "blocks":[
   {"id":"brief","type":"foluma-milestone","properties":{"title":"Define the launch brief","done":true}},
   {"id":"review","type":"foluma-milestone","properties":{"title":"Review the first cut","done":false,"vendor":{"large":9007199254740993,"keep":[1,2,3]}}},
   {"id":"publish","type":"foluma-milestone","properties":{"title":"Approve the final release","done":false}},
   {"id":"future","type":"vendor.metadata","properties":{"label":"Partner metadata","active":false}},
   {"id":"oldGraph","type":"foluma-storyboard","properties":{"nodes":[],"edges":[]}}
 ]
})";

bool write(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size() && file.flush();
}
QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}
const BlockDocument &nativeModel(ViewerController &host)
{
    return dynamic_cast<const BlockDocument &>(*host.model()->session()->state().model);
}
QQuickItem *named(QQuickItem *item, const QString &name)
{
    if (!item) {
        return nullptr;
    }
    if (item->objectName() == name) {
        return item;
    }
    for (auto *child : item->childItems()) {
        if (auto *found = named(child, name)) {
            return found;
        }
    }
    return nullptr;
}
bool click(QQuickWindow *window, QQuickItem *item)
{
    if (!item || !item->isVisible() || !item->isEnabled()) {
        return false;
    }
    (void) window->grabWindow();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      item->mapToScene(item->boundingRect().center()).toPoint());
    return true;
}
} // namespace

class NativeDesktopTests : public QObject
{
    Q_OBJECT
private slots:
    void nativeClipboardImportCannotWriteFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("native.foluma.json");
        QVERIFY(write(path, nativeSource));
        ViewerController host;
        QVERIFY(host.openPath(path));
        const auto revision = host.model()->revision();
        if (QGuiApplication::platformName() == "offscreen") {
            // Only seed the private offscreen clipboard, never the user's real Cocoa clipboard.
            QImage image(20, 20, QImage::Format_RGB32);
            image.fill(Qt::red);
            QGuiApplication::clipboard()->setImage(image);
            QVERIFY(host.hasClipboardImage());
        }
        QVERIFY(host.importClipboardImage().isEmpty());
        QVERIFY(!host.error().isEmpty());
        QVERIFY(!QFileInfo::exists(dir.filePath("images")));
        QCOMPARE(host.model()->revision(), revision);
        QCOMPARE(read(path), nativeSource);
    }
    void rejectsUnrelatedOrMalformedJsonWithoutReplacingActiveDocument()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray markdown = "# Existing note\r\n\r\nKeep  spacing.  \r\n";
        const auto md = dir.filePath("note.md");
        QVERIFY(write(md, markdown));
        ViewerController host;
        QVERIFY(host.openPath(md));
        auto *initial = host.model();
        const auto count = host.openPlans().size();
        const auto plainJson = dir.filePath("unrelated.json");
        QVERIFY(write(plainJson, nativeSource)); // Even a correct envelope needs an explicit native extension.
        QVERIFY(!host.openPath(plainJson));
        QCOMPARE(host.model(), initial);

        for (
            const auto &source :
            {QByteArray("{\"name\":\"Not Foluma\"}"),
             QByteArray(R"({"format":"foluma.blocks","version":2,"id":"demo","blocks":[]})"),
             QByteArray(
                 R"({"format":"foluma.blocks","version":1,"id":"demo","blocks":[{"id":"x","type":"vendor.card","properties":{}},{"id":"x","type":"vendor.card","properties":{}}]})"),
             QByteArray(
                 R"({"format":"foluma.blocks","version":1,"id":"demo","blocks":[{"id":"x","type":"foluma-milestone","properties":{"title":"Check","done":"yes"}}]})"),
             QByteArray(R"({"format":"foluma.blocks","version":1,"id":"demo","blocks":[],"blocks":[]})"),
             QByteArray(JsonBlockCodec::MaxSourceBytes + 1, 'x')}) {
            const auto bad = dir.filePath("invalid.foluma.json");
            QVERIFY(write(bad, source));
            QVERIFY2(!host.openPath(bad), qPrintable(host.error()));
            QCOMPARE(host.model(), initial);
            QCOMPARE(host.openPlans().size(), count);
            QCOMPARE(host.model()->source().toUtf8(), markdown);
            QVERIFY(!host.model()->dirty());
        }
        QVERIFY(host.save());
        QCOMPARE(read(md), markdown);
    }

    void nativeSaveUndoSaveAsAndExternalConflict()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto original = dir.filePath("release.foluma.json");
        QVERIFY(write(original, nativeSource));
        ViewerController host;
        QVERIFY2(host.openPath(original), qPrintable(host.error()));
        QVERIFY(host.model()->document()->blockNative());
        QCOMPARE(host.openPlans().last().toMap().value("heading").toString(), "release");
        QCOMPARE(host.model()->document()->documentType(), "foluma.blocks");
        QCOMPARE(host.model()->blocks()->rowCount(), 5);
        QVERIFY(!host.model()->dirty());
        QVERIFY(host.save());
        QCOMPARE(read(original), nativeSource); // No formatting or conversion on an untouched source.

        auto *model = host.model();
        const auto oldRevision = model->revision();
        QVERIFY(model->blocks()->setBlockProperty("review", "done", QJsonValue(true), oldRevision));
        QVERIFY(model->dirty());
        QVERIFY(!model->blocks()->setBlockProperty("review", "title", QJsonValue("stale"), oldRevision));
        QCOMPARE(nativeModel(host).blocks[1].properties.at("vendor").at("large").get<std::uint64_t>(),
                 9007199254740993ULL);
        QVERIFY(model->undo());
        QCOMPARE(model->source().toUtf8(), nativeSource);
        QVERIFY(!model->dirty());
        QVERIFY(model->redo());
        QVERIFY(model->dirty());

        const auto md = dir.filePath("wrong.md");
        const auto generic = dir.filePath("wrong.json");
        QVERIFY(!host.saveAs(QUrl::fromLocalFile(md)));
        QVERIFY(!host.saveAs(QUrl::fromLocalFile(generic)));
        QVERIFY(!QFile::exists(md) && !QFile::exists(generic));
        const auto copy = dir.filePath("copy.foluma.json");
        QVERIFY(host.saveAs(QUrl::fromLocalFile(copy)));
        QCOMPARE(read(original), nativeSource);
        QVERIFY(!host.model()->dirty());
        const auto saved = read(copy);
        ViewerController reopened;
        QVERIFY(reopened.openPath(copy));
        QVERIFY(nativeModel(reopened).blocks[1].properties.at("done").get<bool>());
        QCOMPARE(nativeModel(reopened).blocks[1].properties.at("vendor").at("large").get<std::uint64_t>(),
                 9007199254740993ULL);
        QCOMPARE(nativeModel(reopened).blocks[4].type, "foluma-storyboard");

        QVERIFY(host.model()->blocks()->setBlockProperty("review", "title", QJsonValue("Review the final cut"),
                                                         host.model()->revision()));
        const auto local = host.model()->source();
        QVERIFY(write(copy, QByteArray("malformed external JSON")));
        QVERIFY(!host.save());
        QVERIFY(host.model()->dirty());
        QCOMPARE(read(copy), QByteArray("malformed external JSON"));
        QVERIFY(!host.reload(false));
        QVERIFY(!host.reload(true));
        QCOMPARE(host.model()->source(), local);
        QVERIFY(host.model()->dirty());
        QVERIFY(write(copy, saved));
        QVERIFY(host.reload(true));
        QVERIFY(!host.model()->dirty());
        QCOMPARE(host.model()->source().toUtf8(), saved);
        QVERIFY(!host.model()->canUndo());

        // The same bounded store protects against a modified oversized native file.
        QVERIFY(
            host.model()->blocks()->setBlockProperty("review", "done", QJsonValue(false), host.model()->revision()));
        const QByteArray tooLarge(JsonBlockCodec::MaxSourceBytes + 1, 'x');
        QVERIFY(write(copy, tooLarge));
        QVERIFY(!host.save());
        QCOMPARE(read(copy), tooLarge);
        QVERIFY(!host.reload(true));
        QVERIFY(host.model()->dirty());
    }

    void templateAndMarkdownStaySeparate()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ViewerController host;
        QVERIFY(host.newFromTemplate("native-milestones"));
        QVERIFY(host.model()->document()->blockNative());
        QVERIFY(host.path().isEmpty());
        QVERIFY(host.model()->dirty());
        QCOMPARE(host.model()->blocks()->rowCount(), 3);
        const auto native = dir.filePath("new.foluma.json");
        QVERIFY(host.saveAs(QUrl::fromLocalFile(native)));
        QVERIFY(!host.model()->dirty());
        const QByteArray savedNative = read(native);
        const QByteArray markdown = "# Notes\r\n\r\nUnchanged  text.  \r\n\r\n";
        const auto md = dir.filePath("notes.md");
        QVERIFY(write(md, markdown));
        QVERIFY(host.openPath(md));
        QVERIFY(!host.model()->document()->blockNative());
        QCOMPARE(host.model()->source().toUtf8(), markdown);
        // No implicit Markdown -> native serialization.
        QVERIFY(!host.saveAs(QUrl::fromLocalFile(dir.filePath("not-converted.foluma.json"))));
        const auto copy = dir.filePath("notes-copy.md");
        QVERIFY(host.saveAs(QUrl::fromLocalFile(copy)));
        QCOMPARE(read(copy), markdown);
        auto *model = host.model();
        const auto id = model->blocks()->idAt(1);
        QVERIFY(model->blocks()->setContent(id, "Changed Markdown", model->revision()));
        QVERIFY(model->undo());
        QCOMPARE(model->source().toUtf8(), markdown);
        QVERIFY(model->redo());
        QVERIFY(write(copy, "External Markdown\r\n"));
        QVERIFY(!host.save());
        QVERIFY(!host.reload(false));
        QVERIFY(host.reload(true));
        QCOMPARE(host.model()->source().toUtf8(), QByteArray("External Markdown\r\n"));
        QCOMPARE(read(native), savedNative);
        QVERIFY(host.selectPlan(0));
        QVERIFY(host.model()->document()->blockNative());
        QCOMPARE(host.model()->source().toUtf8(), savedNative);
    }

    void actualDesktopEditsTypedCardAndShowsUnsupportedBlocks()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("Launch checklist.foluma.json");
        QVERIFY(write(path, nativeSource));
        ViewerController host;
        QVERIFY(host.openPath(path));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&warnings](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings.append(error.toString());
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY2(window, qPrintable(warnings.join("\n")));
        window->resize(1280, 900);
        window->setProperty("darkTheme", false);
        window->setProperty("showConversation", true);
        window->setProperty("showNavigation", true);
        window->setProperty("language", "en");
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *root = window->contentItem();
        QTRY_VERIFY(named(root, "nativeDocumentMode") && named(root, "nativeDocumentMode")->isVisible());
        QTRY_VERIFY(named(root, "unsupportedNativeBlock_future"));
        QTRY_VERIFY(named(root, "unsupportedNativeBlock_oldGraph"));
        QVERIFY(
            named(root, "unsupportedNativeBlock_oldGraph")->property("text").toString().contains("foluma-storyboard"));
        QVERIFY(!named(root, "storyboardWorkspaceHeader")->isVisible());
        QVERIFY(!named(root, "editorToolbar")->isVisible());
        QVERIFY(!named(root, "conversationPanel")->isVisible());
        const auto *saveDialog = window->findChild<QObject *>("saveDialog");
        const auto *openDialog = window->findChild<QObject *>("openDialog");
        QVERIFY(saveDialog && openDialog);
        QCOMPARE(saveDialog->property("defaultSuffix").toString(), "foluma.json");
        QVERIFY(openDialog->property("nameFilters").toStringList().join(" ").contains("*.foluma.json"));
        QVERIFY(host.exportFormats().isEmpty());
        QVERIFY(!host.exportDocument("pdf", QUrl::fromLocalFile(dir.filePath("not-exported.pdf")), "a4", 16));
        QVERIFY(!QFile::exists(dir.filePath("not-exported.pdf")));
        const auto revisionBeforeTools = host.model()->revision();
        const auto sourceBeforeTools = host.model()->source();
        if (host.spellingAvailable()) {
            QVERIFY(!host.checkSpelling("en_US").value("error").toString().isEmpty());
            QVERIFY(!host.applySpellingSuggestion(host.model()->document(), revisionBeforeTools, "en_US", "first", 0,
                                                  "wrong", "right"));
        }
        if (host.archiveAvailable()) {
            const auto zip = dir.filePath("not-packaged.zip");
            QVERIFY(!host.packProject(host.model()->document(), revisionBeforeTools, host.archiveDocumentPath(), {},
                                      QUrl::fromLocalFile(zip)));
            QVERIFY(!QFile::exists(zip));
        }
        QCOMPARE(host.model()->revision(), revisionBeforeTools);
        QCOMPARE(host.model()->source(), sourceBeforeTools);
        host.clearError();

        auto *review = named(root, "block_review");
        QVERIFY(review);
        const auto revision = host.model()->revision();
        QVERIFY(click(window, named(review, "milestoneToggle")));
        QTRY_VERIFY(nativeModel(host).blocks[1].properties.at("done").get<bool>());
        QVERIFY(host.model()->dirty());
        QVERIFY(host.model()->revision() > revision);

        // Actual native QML property edit, revision-bound and explicitly applied.
        QVERIFY(click(window, named(review, "milestoneRename")));
        QTRY_VERIFY(named(root, "milestoneTitleField"));
        auto *field = named(root, "milestoneTitleField");
        field->setProperty("text", "Review the final cut");
        QVERIFY(click(window, named(root, "milestoneApplyTitle")));
        QTRY_COMPARE(QString::fromStdString(nativeModel(host).blocks[1].properties.at("title").get<std::string>()),
                     "Review the final cut");
        QVERIFY(host.model()->undo());
        QCOMPARE(QString::fromStdString(nativeModel(host).blocks[1].properties.at("title").get<std::string>()),
                 "Review the first cut");
        QVERIFY(host.model()->redo());
        QTRY_COMPARE(named(review, "milestoneTitle")->property("text").toString(), "Review the final cut");
        QVERIFY(host.save());
        QVERIFY(!host.model()->dirty());
        if (const auto screenshot = qEnvironmentVariable("FOLUMA_NATIVE_DOCUMENT_SCREENSHOT"); !screenshot.isEmpty()) {
            QTest::qWait(350);
            QVERIFY(window->grabWindow().save(screenshot));
        }
        ViewerController reopened;
        QVERIFY(reopened.openPath(path));
        QVERIFY(nativeModel(reopened).blocks[1].properties.at("done").get<bool>());
        QCOMPARE(QString::fromStdString(nativeModel(reopened).blocks[1].properties.at("title").get<std::string>()),
                 "Review the final cut");

        // Switch both formats within the same real window, not two independent fabricated layouts.
        const auto md = dir.filePath("Notes.md");
        const QByteArray markdown = "# Notes\r\n\r\nKeep this text.  \r\n";
        QVERIFY(write(md, markdown));
        QVERIFY(host.openPath(md));
        QTRY_VERIFY(!named(root, "nativeDocumentMode")->isVisible());
        QTRY_VERIFY(named(root, "editorToolbar")->isVisible());
        QTRY_VERIFY(named(root, "conversationPanel")->isVisible());
        QCOMPARE(saveDialog->property("defaultSuffix").toString(), "md");
        QCOMPARE(host.model()->source().toUtf8(), markdown);
        QVERIFY(host.selectPlan(0));
        QTRY_VERIFY(named(root, "nativeDocumentMode")->isVisible());
        QTRY_VERIFY(!named(root, "conversationPanel")->isVisible());
        QTRY_VERIFY(named(root, "unsupportedNativeBlock_oldGraph"));
        QCOMPARE(saveDialog->property("defaultSuffix").toString(), "foluma.json");
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
    }
};

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QTemporaryDir settings;
    qputenv("XDG_CONFIG_HOME", settings.path().toUtf8());
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("FolumaNativeDocumentTest");
    QCoreApplication::setApplicationName("FolumaNativeDocumentTest");
    NativeDesktopTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "native_desktop_tests.moc"
