#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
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

    bool open()
    {
        const auto source = QFileInfo(fixture).absoluteDir();
        for (const auto &file : source.entryList({"*.md", "*.qml", "*.jpg"}, QDir::Files)) {
            if (!QFile::copy(source.filePath(file), folder.filePath(file))) {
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
        window->requestActivate();
        return QTest::qWaitForWindowExposed(window);
    }
    QQuickItem *item(const QString &objectName) const { return named(window->contentItem(), objectName); }
    storyboard::StoryboardModel *model() const
    {
        const auto *body = item("qraftStoryboard");
        return body ? body->property("storyboard").value<storyboard::StoryboardModel *>() : nullptr;
    }
    bool click(const QString &objectName)
    {
        const auto *target = item(objectName);
        if (!target || !target->isVisible() || !target->isEnabled()) {
            return false;
        }
        const auto point = target->mapToScene(target->boundingRect().center());
        if (!window->contentItem()->contains(point)) {
            return false;
        }
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point.toPoint());
        return true;
    }
    bool drag(const QString &sourceName, const QString &targetName)
    {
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

        QVERIFY(ui.click("storyDisconnect-b"));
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
