#include "test_helpers.hpp"
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include <local_store.hpp>
#include <plan_model.hpp>
#ifndef FOLUMA_UI_MODULE
#define FOLUMA_UI_MODULE "Foluma.PlanTabs"
#endif
using namespace foluma;
using namespace foluma::quick;
using namespace foluma::desktop;
static std::string demo()
{
    std::ifstream f(std::string(FOLUMA_FIXTURES) + "/plan-map-demo.md", std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static QQuickItem *named(QQuickItem *root, const QString &name)
{
    if (!root) {
        return nullptr;
    }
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
struct MapUi
{
    std::shared_ptr<Session> session = std::make_shared<Session>(planCodec(), demo());
    PlanListModel model{session};
    QStringList warnings;
    QQmlApplicationEngine engine;
    QQuickWindow window;
    QQuickItem *root = nullptr;
    MapUi()
    {
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &errors) {
            for (const auto &e : errors) {
                warnings << e.toString();
            }
        });
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        if (engine.rootObjects().isEmpty()) {
            return;
        }
        root = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        if (!root) {
            return;
        }
        window.resize(1586, 992);
        window.setColor(Qt::white);
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        root->setProperty("activeTab", 2);
        root->setProperty("selectedId", "drag");
        window.show();
        QTest::qWait(120);
    }
    ~MapUi()
    {
        if (root) {
            root->setParentItem(nullptr);
        }
    }
    QQuickItem *item(const QString &name) { return named(root, name); }
    void click(const QString &name)
    {
        const auto i = item(name);
        if (!i) {
            return;
        }
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier,
                          i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint());
        QTest::qWait(30);
    }
    void capture(const QString &name)
    {
        QDir().mkpath("test-artifacts");
        window.grabWindow().save("test-artifacts/" + name + "-" + QString(FOLUMA_UI_MODULE).replace('.', '-') + ".png");
    }
};
class PlanMapUiTests : public QObject
{
    Q_OBJECT
private slots:
    void referenceLayoutSelectionKeyboardAndStages()
    {
        MapUi ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        QCOMPARE(ui.model.graph()["total"].toInt(), 6);
        QCOMPARE(ui.model.graph()["completed"].toInt(), 2);
        QCOMPARE(ui.model.graph()["edges"].toList().size(), 6);
        QCOMPARE(ui.model.graph()["stages"].toList().size(), 4);
        auto map = ui.item("planMapView"), viewport = ui.item("mapViewport"), details = ui.item("mapDetails");
        QVERIFY(map && viewport && details);
        QVERIFY(map->isVisible());
        QVERIFY(viewport->width() > 700);
        QVERIFY(details->width() >= 390);
        auto drag = ui.item("map-task-drag");
        QVERIFY(drag);
        drag->forceActiveFocus();
        QTest::keyClick(&ui.window, Qt::Key_Right);
        QTRY_COMPARE(ui.root->property("selectedId").toString(), "keyboard");
        QTest::keyClick(&ui.window, Qt::Key_Down);
        QTRY_COMPARE(ui.root->property("selectedId").toString(), "tests");
        ui.click("map-stage-interaction");
        QTRY_COMPARE(ui.root->property("selectedId").toString(), "drag");
        ui.click("map-link-before-card");
        QTRY_COMPARE(ui.root->property("selectedId").toString(), "card");
        ui.root->setProperty("selectedId", "drag");
        ui.click("mapFit");
        ui.item("map-task-drag")->forceActiveFocus();
        QTest::qWait(100);
        ui.capture("plan-map-reference");
        QCOMPARE(ui.model.revision(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void subtaskStatusUndoRedoAndSaveReopen()
    {
        MapUi ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        QVERIFY(ui.item("map-subtask-scroll"));
        ui.click("map-subtask-scroll");
        QTRY_VERIFY(ui.model.task("drag")["subtasks"].toList()[2].toMap()["done"].toBool());
        QCOMPARE(ui.model.revision(), 1);
        QTRY_VERIFY(ui.item("map-subtask-scroll")->hasActiveFocus());
        QVERIFY(ui.model.undo());
        QVERIFY(!ui.model.task("drag")["subtasks"].toList()[2].toMap()["done"].toBool());
        QVERIFY(ui.model.redo());
        auto status = ui.item("mapStatus");
        QVERIFY(status);
        status->forceActiveFocus();
        QTest::keyClick(&ui.window, Qt::Key_Down);
        QTRY_COMPARE(ui.model.task("drag")["status"].toString(), "done");
        QCOMPARE(ui.model.graph()["completed"].toInt(), 3);
        QCOMPARE(ui.model.revision(), 4);
        auto note = ui.item("mapNote");
        QVERIFY(note);
        note->forceActiveFocus();
        QTest::keyClick(&ui.window, Qt::Key_N);
        QTRY_VERIFY(ui.model.hasDrafts());
        QVERIFY(ui.model.applyAllNotes());
        QTemporaryDir dir;
        const auto path = dir.filePath("plan.md");
        const auto snapshot = ui.session->snapshot();
        LocalStore::save(path, QByteArray::fromStdString(snapshot.source), {});
        ui.session->markSaved(snapshot);
        QVERIFY(!ui.model.dirty());
        const auto loaded = LocalStore::load(path);
        Session reopened(planCodec(), loaded.source.toStdString());
        QVERIFY(reopened.editable());
        QCOMPARE(plan(reopened.state()).tasks.size(), std::size_t(6));
        QVERIFY(plan(reopened.state()).tasks[2].subtasks[2].done);
        QCOMPARE(plan(reopened.state()).tasks[2].status, "done");
        QCOMPARE(plan(reopened.state()).stages.size(), std::size_t(4));
        auto focus = ui.item("focusView");
        QVERIFY(focus);
        QCOMPARE(focus->property("currentTask").toMap()["status"].toString(), "done");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void panZoomFitAndMinimap()
    {
        MapUi ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        auto viewport = ui.item("mapViewport");
        QVERIFY(viewport);
        const auto initial = viewport->property("zoom").toReal();
        ui.click("mapZoomIn");
        ui.click("mapZoomIn");
        QVERIFY(viewport->property("zoom").toReal() > initial);
        const auto before = viewport->property("viewY").toReal();
        const auto start = viewport->mapToScene(QPointF(30, viewport->height() / 2)).toPoint();
        QTest::mousePress(&ui.window, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(&ui.window, start - QPoint(0, 22), 20);
        QTest::mouseMove(&ui.window, start - QPoint(0, 100), 20);
        QTest::mouseRelease(&ui.window, Qt::LeftButton, Qt::NoModifier, start - QPoint(0, 100));
        QTRY_VERIFY(viewport->property("viewY").toReal() > before + 20);
        auto mini = ui.item("mapMinimap");
        QVERIFY(mini);
        const auto top = mini->mapToScene(QPointF(mini->width() / 2, 12)).toPoint();
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, top);
        QTRY_VERIFY(viewport->property("viewY").toReal() < before);
        ui.capture("plan-map-zoom");
        ui.click("mapFit");
        QTRY_VERIFY(viewport->property("zoom").toReal() <= 1);
        QCOMPARE(viewport->property("viewY").toReal(), 0.0);
        QCOMPARE(ui.model.revision(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void oldDocumentModelReplacementAndFourTabs()
    {
        MapUi ui;
        QVERIFY(ui.root);
        PlanListModel old(std::make_shared<Session>(planCodec(), fixture()));
        ui.root->setProperty("sourceModel", QVariant::fromValue(&old));
        QTRY_COMPARE(ui.root->property("selectedId").toString(), "a");
        QCOMPARE(old.graph()["edges"].toList().size(), 0);
        QTRY_VERIFY(ui.item("map-task-a"));
        QVERIFY(!ui.item("map-task-drag"));
        for (int tab = 0; tab < 4; ++tab) {
            ui.root->setProperty("activeTab", tab);
            QTest::qWait(20);
        }
        QCOMPARE(ui.root->property("sourceTab").toInt(), 3);
        ui.root->setProperty("activeTab", 2);
        PlanListModel invalid(std::make_shared<Session>(planCodec(), "# Ordinary Markdown\n"));
        ui.root->setProperty("sourceModel", QVariant::fromValue(&invalid));
        QTRY_VERIFY(!ui.item("map-task-a"));
        QCOMPARE(invalid.graph()["total"].toInt(), 0);
        QVERIFY(!ui.item("mapComplete")->isEnabled());
        QCOMPARE(ui.model.revision(), 0);
        QCOMPARE(old.revision(), 0);
        ui.root->setProperty("sourceModel", QVariant::fromValue(&ui.model));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    PlanMapUiTests test;
    return QTest::qExec(&test, argc, argv);
}
#include "plan_map_ui_tests.moc"
