#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <storyboard_model.hpp>
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>

using namespace foluma;

namespace
{
const auto fixture = QStringLiteral(FOLUMA_STORYBOARD_FIXTURE);

QQuickItem *named(QQuickItem *item, const QString &name)
{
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

struct Desktop
{
    QTemporaryDir folder;
    desktop::ViewerController controller;
    QStringList warnings;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;

    bool open(bool mixed = false)
    {
        const auto source = QFileInfo(fixture).absoluteDir();
        for (const auto &file : source.entryList({"*.md", "*.qml", "*.jpg"}, QDir::Files)) {
            if (!QFile::copy(source.filePath(file), folder.filePath(file))) {
                return false;
            }
        }
        if (mixed) {
            QFile document(folder.filePath(QFileInfo(fixture).fileName()));
            if (!document.open(QIODevice::ReadWrite)) {
                return false;
            }
            const auto original = document.readAll();
            if (!document.resize(0) || !document.seek(0) ||
                document.write("A normal Markdown paragraph.\n\n" + original) < 0) {
                return false;
            }
        }
        if (!controller.openPath(folder.filePath(QFileInfo(fixture).fileName())) ||
            !desktop::configureViewerEngine(engine)) {
            return false;
        }
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [this](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings.append(error.toString());
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&controller)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        if (!window) {
            return false;
        }
        window->resize(1536, 1024);
        window->setProperty("darkTheme", false);
        window->setProperty("showConversation", false);
        window->setProperty("showNavigation", true);
        window->setProperty("language", "en");
        window->requestActivate();
        return QTest::qWaitForWindowExposed(window);
    }
    QQuickItem *item(const QString &objectName) const { return named(window->contentItem(), objectName); }
    storyboard::StoryboardModel *model() const
    {
        const auto *body = item("qraftStoryboard");
        return body ? body->property("storyboard").value<storyboard::StoryboardModel *>() : nullptr;
    }
    bool displayedFrame() const
    {
        // A document revision can recreate both Qt Quick layouts and Qanava's ports.
        // Drive the next mouse event from the rendered frame, not provisional coordinates.
        QTest::qWait(100);
        return !window->grabWindow().isNull();
    }
    bool click(const QString &objectName, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        if (!displayedFrame()) {
            return false;
        }
        const auto *target = item(objectName);
        if (!target || !target->isVisible() || !target->isEnabled()) {
            return false;
        }
        const auto point = target->mapToScene(target->boundingRect().center());
        if (!window->contentItem()->contains(point)) {
            return false;
        }
        QTest::mouseClick(window, Qt::LeftButton, modifiers, point.toPoint());
        return true;
    }
    bool drag(const QString &sourceName, const QString &targetName)
    {
        if (!displayedFrame()) {
            return false;
        }
        const auto *source = item(sourceName);
        const auto *target = item(targetName);
        if (!source || !target || !source->isVisible() || !target->isVisible()) {
            return false;
        }
        const auto from = source->mapToScene(source->boundingRect().center()).toPoint();
        const auto to = target->mapToScene(target->boundingRect().center()).toPoint();
        if (!window->contentItem()->contains(from) || !window->contentItem()->contains(to)) {
            return false;
        }
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
        for (int step = 1; step <= 10; ++step) {
            QTest::mouseMove(window, from + (to - from) * step / 10);
        }
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to);
        return true;
    }

    bool dragTimeline(const QString &sourceName, const QString &targetName, bool before, bool captureMarker = false)
    {
        if (!displayedFrame()) {
            return false;
        }
        const auto *source = item(sourceName);
        const auto *target = item(targetName);
        if (!source || !target || !source->isVisible() || !target->isVisible()) {
            return false;
        }
        const auto from = source->mapToScene({source->width() * 0.35, source->height() / 2}).toPoint();
        const auto to = target->mapToScene({target->width() * (before ? 0.12 : 0.8), target->height() / 2}).toPoint();
        if (!window->contentItem()->contains(from) || !window->contentItem()->contains(to)) {
            return false;
        }
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
        for (int step = 1; step <= 12; ++step) {
            QTest::mouseMove(window, from + (to - from) * step / 12, 10);
        }
        QTest::qWait(100);
        const auto *marker = item("storyTimelineInsertion");
        const bool marked = marker && marker->isVisible();
        if (!marked) {
            qInfo() << "Timeline drop marker did not appear" << sourceName << targetName << from << to;
            capture("debug-drag.png");
        }
        const bool captured = !captureMarker || capture("Foluma-Storyboard-Insertion.png");
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to);
        return marked && captured;
    }

    QStringList placementIds() const
    {
        QStringList ids;
        for (const auto &value : model()->placements()) {
            ids.append(value.toMap().value("id").toString());
        }
        return ids;
    }

    bool capture(const QString &filename) const
    {
        const auto directory = qEnvironmentVariable("FOLUMA_STORYBOARD_QA");
        return directory.isEmpty() || window->grabWindow().save(QDir(directory).filePath(filename));
    }
};
} // namespace

class StoryboardDesktopTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("FolumaStoryboardTest");
        QStandardPaths::setTestModeEnabled(true);
    }

    void editsPortsAndPersistsInTheActualHost()
    {
        Desktop ui;
        QVERIFY2(ui.open(), qPrintable(ui.warnings.join('\n')));
        QTRY_VERIFY(ui.model());
        QTRY_COMPARE(ui.item("storyGraph")->property("visibleEdges").toInt(), 5);
        QCOMPARE(ui.model()->frames(), 240);
        const auto original = ui.controller.model()->document()->source();

        QVERIFY(ui.click("storyNode-transition"));
        auto *duration = ui.item("storyDuration");
        QVERIFY(duration && duration->isVisible());
        duration->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Up);
        QTRY_COMPARE(ui.model()->frames(), 239);
        QVERIFY(ui.controller.model()->document()->undo());
        QTRY_COMPARE(ui.model()->frames(), 240);
        QCOMPARE(ui.controller.model()->document()->source(), original);

        // Undo recreates the QML delegates. Wait for a real layout/frame before
        // reading button coordinates; otherwise a not-yet-laid-out input at the
        // top of the inspector can direct the synthetic click to Remove node.
        QTRY_COMPARE(ui.item("storyGraph")->property("visibleEdges").toInt(), 5);
        QTRY_VERIFY(
            ui.item("storyDisconnect-b") && ui.item("storyDuration") &&
            ui.item("storyDisconnect-b")->mapToScene(ui.item("storyDisconnect-b")->boundingRect().center()).y() >
                ui.item("storyDuration")->mapToScene(ui.item("storyDuration")->boundingRect().center()).y());
        QVERIFY(!ui.window->grabWindow().isNull());
        QCOMPARE(ui.model()->nodes().size(), 6);
        QCOMPARE(ui.model()->edges().size(), 5);
        QVERIFY(ui.click("storyDisconnect-b"));
        QTRY_COMPARE(ui.model()->edges().size(), 4);
        QCOMPARE(ui.model()->nodes().size(), 6);
        QTRY_COMPARE(ui.item("storyGraph")->property("visibleEdges").toInt(), 4);
        QCOMPARE(ui.model()->frames(), 0);
        QVERIFY(ui.capture("Foluma-Qraft-Storyboard-Ports.png"));
        QVERIFY(ui.click("storyPort-sequence-video"));
        QTRY_VERIFY(ui.item("storyGraph")->property("sourcePort").value<QObject *>());
        QVERIFY(ui.click("storyPort-transition-b"));
        QTRY_VERIFY(ui.model()->notice().contains("incompatible"));
        QCOMPARE(ui.model()->edges().size(), 4);
        QVERIFY(ui.drag("storyPort-logo-video", "storyPort-transition-b"));
        QTRY_COMPARE(ui.item("storyGraph")->property("visibleEdges").toInt(), 5);
        QCOMPARE(ui.model()->frames(), 186);

        QVERIFY(ui.click("storyTimelineTab"));
        QTRY_VERIFY(ui.item("storyTimeline")->isVisible());
        QVERIFY(ui.controller.save());
        QVERIFY(ui.controller.reload());
        QTRY_VERIFY(ui.model() && ui.model()->frames() == 186);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void timelineDragAndDropPersistsAndRenders()
    {
        Desktop ui;
        QVERIFY2(ui.open(), qPrintable(ui.warnings.join('\n')));
        QTRY_VERIFY(ui.model());
        QVERIFY(ui.click("storyTimelineTab"));
        QTRY_VERIFY(ui.item("storyPlacement-0"));
        QCOMPARE(ui.placementIds(), QStringList({"transition", "logo"}));
        QTest::qWait(100);
        const auto original = ui.controller.model()->document()->source();
        QVERIFY(ui.dragTimeline("storyPlacement-1", "storyPlacement-0", true));
        QTRY_COMPARE(ui.placementIds(), QStringList({"logo", "transition"}));
        QCOMPARE(ui.model()->frames(), 240);
        QVERIFY(ui.controller.model()->document()->undo());
        QTRY_COMPARE(ui.placementIds(), QStringList({"transition", "logo"}));
        QCOMPARE(ui.controller.model()->document()->source(), original);
        QTest::qWait(100); // settle the rebuilt card geometry
        QVERIFY(ui.dragTimeline("storyPlacement-1", "storyPlacement-0", true));
        QTRY_COMPARE(ui.placementIds(), QStringList({"logo", "transition"}));

        const auto generation = ui.model()->generation();
        QVERIFY(ui.dragTimeline("storyCatalog-opening", "storyPlacement-0", true, true));
        QTRY_COMPARE(ui.placementIds(), QStringList({"opening", "logo", "transition"}));
        QCOMPARE(ui.model()->frames(), 330);
        QCOMPARE(ui.model()->sceneCatalog().size(), 3);
        QVERIFY(!ui.model()->insertScene("opening", 0, generation)); // stale drag
        QCOMPARE(ui.model()->frames(), 330);
        QTest::qWait(100);

        QVERIFY(ui.click("storyPlacement-0"));
        QVERIFY(ui.click("storyPlacement-2", Qt::MetaModifier));
        QTRY_COMPARE(ui.item("storyTimeline")->property("selection").value<QJSValue>().toVariant().toList().size(), 2);
        QVERIFY(ui.capture("Foluma-Storyboard-MultiSelection.png"));
        QVERIFY(ui.dragTimeline("storyPlacement-0", "storyPlacement-1", false));
        QTRY_COMPARE(ui.placementIds(), QStringList({"logo", "opening", "transition"}));
        QVERIFY(ui.controller.save());
        QVERIFY(ui.controller.reload());
        QTRY_COMPARE(ui.placementIds(), QStringList({"logo", "opening", "transition"}));
        QCOMPARE(ui.model()->frames(), 330);
        QVERIFY(ui.click("storyTimelineTab"));
        QTRY_VERIFY(ui.item("storyTimeline")->isVisible());

        if (ui.model()->canRender() && QGuiApplication::platformName() != QStringLiteral("offscreen")) {
            ui.model()->renderPreview();
            QTRY_VERIFY_WITH_TIMEOUT(!ui.model()->busy(), 90000);
            QVERIFY2(ui.model()->previewCurrent(), qPrintable(ui.model()->notice()));
            const auto directory = qEnvironmentVariable("FOLUMA_STORYBOARD_QA");
            const auto path = directory.isEmpty() ? ui.folder.filePath("Timeline.mp4")
                                                  : QDir(directory).filePath("Foluma-Storyboard-Timeline.mp4");
            QVERIFY(QFile::copy(ui.model()->preview().toLocalFile(), path));
            QVERIFY(ui.click("storyPlay"));
            QTest::qWait(350);
            QVERIFY(ui.capture("Foluma-Storyboard-Timeline.png"));
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void workspaceModesKeepOneEditorAndHistory()
    {
        Desktop ui;
        QVERIFY2(ui.open(), qPrintable(ui.warnings.join('\n')));
        QTRY_VERIFY(ui.model());
        const auto *model = ui.model();
        const auto *editor = ui.item("qraftStoryboard");
        QTRY_VERIFY(ui.item("storyboardWorkspace")->isVisible());
        QVERIFY(!ui.item("documentScroll")->isVisible());
        QVERIFY(!ui.item("editorToolbar")->isVisible());
        QTRY_COMPARE(ui.item("storyGraph")->property("visibleEdges").toInt(), 5);
        QTRY_VERIFY(ui.item("storyPreviewViewport")->width() >= 800);
        QTRY_VERIFY(ui.item("storyGraphPanel")->height() >= 410);
        QVERIFY(ui.item("storyInspectorDock")->width() >= 300);

        QVERIFY(ui.click("storyNavScene-logo"));
        QTRY_COMPARE(ui.item("storyGraph")->property("selectedId").toString(), "logo");
        const auto before = ui.controller.model()->document()->source();
        const auto revision = ui.controller.model()->document()->revision();
        QVERIFY(ui.click("storyTimelineTab"));
        QTRY_VERIFY(ui.item("storyTimeline")->isVisible());
        QVERIFY(ui.click("storyDocumentTab"));
        QTRY_VERIFY(ui.item("documentScroll")->isVisible());
        QTRY_VERIFY(!ui.item("storyboardWorkspace")->isVisible());
        QTRY_VERIFY(ui.item("qraftStoryboard") && ui.item("qraftStoryboard")->isVisible());
        QCOMPARE(ui.model(), model);
        QCOMPARE(ui.item("qraftStoryboard"), editor);
        QCOMPARE(ui.item("storyGraph")->property("selectedId").toString(), "logo");
        QCOMPARE(ui.controller.model()->document()->revision(), revision);
        QCOMPARE(ui.controller.model()->document()->source(), before);
        QVERIFY(ui.click("storyGraphTab"));
        QTRY_VERIFY(ui.item("storyboardWorkspace")->isVisible());
        QCOMPARE(ui.model(), model);
        QCOMPARE(ui.item("qraftStoryboard"), editor);
        QCOMPARE(ui.item("storyGraph")->property("selectedId").toString(), "logo");
        QVERIFY(ui.model()->setFrames("logo", 61));
        QTRY_COMPARE(ui.model()->frames(), 241);
        QVERIFY(ui.controller.model()->document()->undo());
        QTRY_COMPARE(ui.model()->frames(), 240);
        QCOMPARE(ui.controller.model()->document()->source(), before);

        if (ui.model()->canRender() && QGuiApplication::platformName() != QStringLiteral("offscreen")) {
            ui.model()->renderPreview();
            QTRY_VERIFY_WITH_TIMEOUT(!ui.model()->busy(), 90000);
            QVERIFY2(ui.model()->previewCurrent(), qPrintable(ui.model()->notice()));
            const auto preview = ui.model()->preview();
            QVERIFY(ui.click("storyDocumentTab"));
            QTRY_VERIFY(ui.item("documentScroll")->isVisible());
            QCOMPARE(ui.model()->preview(), preview);
            QVERIFY(ui.click("storyGraphTab"));
            QTRY_VERIFY(ui.item("storyboardWorkspace")->isVisible());
            QCOMPARE(ui.model()->preview(), preview);
            QCOMPARE(ui.model(), model);
            QVERIFY(ui.click("storyNode-transition"));
            QVERIFY(ui.click("storyPlay"));
            QTRY_VERIFY(ui.item("storyPreview")->property("frame").toInt() >= 5);
            QVERIFY(ui.capture("Foluma-Workspace-Playing-Light.png"));
            ui.window->setProperty("darkTheme", true);
            QTest::qWait(250);
            QVERIFY(ui.capture("Foluma-Workspace-Playing-Dark.png"));
            ui.window->setProperty("darkTheme", false);
        }

        ui.window->resize(1024, 780);
        QTRY_VERIFY(ui.item("storyboardWorkspace")->isVisible());
        QTRY_VERIFY(ui.item("storyGraphPanel")->width() > 400);
        QTest::qWait(150);
        QVERIFY(ui.capture("Foluma-Workspace-Narrow.png"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void mixedDocumentsKeepEmbeddedStoryboards()
    {
        Desktop ui;
        QVERIFY(ui.open(true));
        QTRY_VERIFY(ui.model());
        QVERIFY(ui.item("documentScroll")->isVisible());
        QVERIFY(!ui.item("storyboardWorkspace")->isVisible());
        QVERIFY(!ui.item("storyboardWorkspaceHeader")->isVisible());
        QTRY_COMPARE(ui.model()->frames(), 240);
        const auto original = ui.controller.model()->document()->source();
        QVERIFY(ui.model()->setFrames("logo", 61));
        QTRY_COMPARE(ui.model()->frames(), 241);
        QVERIFY(ui.controller.model()->document()->undo());
        QTRY_COMPARE(ui.model()->frames(), 240);
        QCOMPARE(ui.controller.model()->document()->source(), original);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void guidedAddSceneAndRender()
    {
        Desktop ui;
        QVERIFY(ui.open());
        QTRY_VERIFY(ui.model());
        QTRY_COMPARE(ui.item("storyGraph")->property("visibleEdges").toInt(), 5);
        QTest::qWait(250); // wait for the local poster textures to load
        QVERIFY(ui.capture("Foluma-Storyboard-Graph.png"));
        QVERIFY(!ui.item("storyPlay")->isEnabled());
        QVERIFY(ui.click("storyAddNode"));
        QTRY_VERIFY(ui.item("storyAddScene") && ui.item("storyAddScene")->isVisible());
        QVERIFY(ui.capture("Foluma-Storyboard-AddMenu.png"));
        QVERIFY(ui.click("storyAddScene"));
        auto *dialog = ui.item("qraftStoryboard")->property("sourceDialog").value<QObject *>();
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("visible").toBool());
        const auto source = ui.folder.filePath("NewScene.qml");
        QVERIFY(QFile::copy(ui.folder.filePath("Logo.qml"), source));
        // Verify the real platform dialog opens and cancels without adding a scene.
        // A native Cocoa file panel cannot be populated with QTest mouse events.
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(ui.model()->sceneCatalog().size(), 3);
        // Supply the fixture as a deterministic accepted result at the QML dialog boundary.
        const auto selected = QUrl::fromLocalFile(source);
        QVERIFY(dialog->setProperty("selectedFile", selected));
        QCOMPARE(dialog->property("selectedFile").toUrl(), selected);
        QVERIFY(QMetaObject::invokeMethod(dialog, "accepted"));
        QTRY_COMPARE(ui.model()->sceneCatalog().size(), 4);
        const auto id = ui.item("storyGraph")->property("selectedId").toString();
        QVERIFY(id != "transition" && !id.isEmpty());
        QTRY_VERIFY(ui.item("storyAddToTimeline")->isVisible());
        QTest::qWait(200);
        QVERIFY(ui.capture("Foluma-Storyboard-SourceInspector.png"));

        const auto candidate = ui.model()->inputChoices("transition", "a");
        QVERIFY(std::ranges::none_of(candidate,
                                     [](const QVariant &value) { return value.toMap().value("id") == "sequence"; }));
        const auto edges = ui.model()->edges();
        QVERIFY(!ui.model()->setInput("transition", "a", "sequence"));
        QCOMPARE(ui.model()->edges(), edges);
        QVERIFY(ui.click("storyAddToTimeline"));
        QTRY_COMPARE(ui.model()->frames(), 330);
        QTRY_COMPARE(ui.placementIds().last(), id);
        QTRY_VERIFY(ui.item("storyTimeline")->isVisible());
        if (ui.model()->canRender() && QGuiApplication::platformName() != QStringLiteral("offscreen")) {
            QVERIFY(ui.click("storyRenderPoster"));
            auto *trust = ui.item("qraftStoryboard")->property("renderConfirmation").value<QObject *>();
            QVERIFY(trust);
            QTRY_VERIFY(trust->property("visible").toBool());
            QVERIFY(!ui.model()->busy()); // no QML was executed without consent
            QVERIFY(ui.capture("Foluma-Storyboard-RenderConfirmation.png"));
            QVERIFY(ui.click("storyConfirmRender"));
            QTRY_VERIFY_WITH_TIMEOUT(ui.model()->busy() || ui.model()->previewCurrent(), 5000);
            QTRY_VERIFY_WITH_TIMEOUT(!ui.model()->busy(), 90000);
            QVERIFY2(ui.model()->previewCurrent(), qPrintable(ui.model()->notice()));
            QVERIFY(ui.click("storyPlay"));
            QTRY_VERIFY(ui.item("storyPreview")->property("playing").toBool());
            QTRY_VERIFY(ui.item("storyPreview")->property("frame").toInt() >= 5);
            QVERIFY(ui.capture("Foluma-Storyboard-NewScene-Playing.png"));
            ui.window->setProperty("darkTheme", true);
            QTest::qWait(200);
            QVERIFY(ui.capture("Foluma-Storyboard-Dark.png"));
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void rendersTheEditedGraphOnNativeQraft()
    {
        if (qEnvironmentVariable("FOLUMA_QRAFT_EXECUTABLE").isEmpty() ||
            QGuiApplication::platformName() == QStringLiteral("offscreen")) {
            QSKIP("Requires the configured native Qraft SDK and a GPU-backed desktop session.");
        }
        Desktop ui;
        QVERIFY(ui.open());
        QTRY_VERIFY(ui.model() && ui.model()->canRender());
        QTRY_COMPARE(ui.item("storyGraph")->property("visibleEdges").toInt(), 5);
        QVERIFY(ui.capture("Foluma-Qraft-Storyboard-Light.png"));

        ui.model()->renderPreview();
        QTRY_VERIFY_WITH_TIMEOUT(!ui.model()->busy(), 90000);
        QVERIFY2(ui.model()->previewCurrent(), qPrintable(ui.model()->notice()));
        QVERIFY(QFileInfo(ui.model()->preview().toLocalFile()).size() > 10000);
        QVERIFY(ui.click("storyPlay"));
        QTest::qWait(800);
        QVERIFY(ui.capture("Foluma-Qraft-Storyboard-Playing.png"));
        QVERIFY(ui.click("storyPlay"));
        ui.window->setProperty("darkTheme", true);
        QTest::qWait(200);
        QVERIFY(ui.capture("Foluma-Qraft-Storyboard-Dark.png"));
        ui.window->setProperty("darkTheme", false);

        QVERIFY(ui.click("storyNode-transition"));
        auto *d = ui.item("storyDuration");
        QVERIFY(d);
        d->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Up);
        QTRY_COMPARE(ui.model()->frames(), 239);
        QVERIFY(!ui.model()->previewCurrent());
        const auto directory = qEnvironmentVariable("FOLUMA_STORYBOARD_QA");
        const auto path = directory.isEmpty() ? ui.folder.filePath("Edited.mp4")
                                              : QDir(directory).filePath("Foluma-Qraft-Storyboard.mp4");
        ui.model()->renderFile(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(!ui.model()->busy(), 90000);
        QVERIFY2(QFileInfo(path).size() > 10000, qPrintable(ui.model()->notice()));
        ui.model()->renderFile(QUrl::fromLocalFile(path));
        QVERIFY(!ui.model()->busy());
        const auto cancelledPath = ui.folder.filePath("Cancelled.mp4");
        ui.model()->renderFile(QUrl::fromLocalFile(cancelledPath));
        QVERIFY(ui.model()->busy());
        ui.model()->cancelRender();
        QTRY_VERIFY_WITH_TIMEOUT(!ui.model()->busy(), 10000);
        QVERIFY(!QFile::exists(cancelledPath));
        QVERIFY(QDir(ui.folder.path()).entryList({".foluma-render-*"}, QDir::Dirs | QDir::Hidden).isEmpty());
        const auto probe = QStandardPaths::findExecutable("ffprobe");
        if (!probe.isEmpty()) {
            QProcess metadata;
            metadata.start(probe, {"-v", "error", "-count_frames", "-select_streams", "v:0", "-show_entries",
                                   "stream=width,height,nb_read_frames,r_frame_rate", "-of", "json", path});
            QVERIFY(metadata.waitForFinished(30000));
            QCOMPARE(metadata.exitCode(), 0);
            const auto info = QJsonDocument::fromJson(metadata.readAllStandardOutput());
            QVERIFY(info.isObject());
            const auto streams = info.object().value("streams").toArray();
            QCOMPARE(streams.size(), 1);
            const auto stream = streams.first().toObject();
            QCOMPARE(stream.value("nb_read_frames").toString(), "239");
            QCOMPARE(stream.value("r_frame_rate").toString(), "30/1");
            QCOMPARE(stream.value("width").toInt(), 960);
            QCOMPARE(stream.value("height").toInt(), 540);
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }
};

QTEST_MAIN(StoryboardDesktopTests)
#include "storyboard_desktop_tests.moc"
