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
};
class PlanMapUiTests : public QObject
{
    Q_OBJECT
private slots:
    void mapSharesItsSelectionWithTheOtherTabs()
    {
        MapUi ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        QCOMPARE(ui.model.graph()["total"].toInt(), 6);
        QCOMPARE(ui.model.graph()["completed"].toInt(), 2);
        QCOMPARE(ui.model.graph()["edges"].toList().size(), 6);
        QCOMPARE(ui.model.graph()["stages"].toList().size(), 4);
        auto map = ui.item("planViewMap");
        QVERIFY(map && map->isVisible());
        QTRY_COMPARE(map->property("selectedId").toString(), "drag");
        ui.click("planNext_keyboard");
        QTRY_COMPARE(ui.root->property("selectedId").toString(), "keyboard");
        // An empty selection belongs to the map alone.
        ui.item("planNext_keyboard")->forceActiveFocus();
        QTest::keyClick(&ui.window, Qt::Key_Escape);
        QTRY_VERIFY(map->property("selectedId").toString().isEmpty());
        QCOMPARE(ui.root->property("selectedId").toString(), "keyboard");
        ui.click("planNext_drag");
        QTRY_VERIFY(ui.item("planNextGoTo")->isVisible());
        ui.click("planNextGoTo");
        QTRY_COMPARE(ui.root->property("activeTab").toInt(), 0);
        QCOMPARE(ui.root->property("selectedId").toString(), "drag");
        QCOMPARE(ui.model.revision(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void subtaskStatusUndoRedoAndSaveReopen()
    {
        MapUi ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        QVERIFY(ui.model.setSubtask("drag", "scroll", true, 0));
        QVERIFY(ui.model.task("drag")["subtasks"].toList()[2].toMap()["done"].toBool());
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY(ui.model.undo());
        QVERIFY(!ui.model.task("drag")["subtasks"].toList()[2].toMap()["done"].toBool());
        QVERIFY(ui.model.redo());
        ui.click("planNextAction");
        QTRY_COMPARE(ui.model.task("drag")["status"].toString(), "done");
        QCOMPARE(ui.model.graph()["completed"].toInt(), 3);
        QCOMPARE(ui.model.revision(), 4);
        ui.model.setNoteDraft("drag", "A new note");
        QVERIFY(ui.model.hasDrafts());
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
    void oldDocumentModelReplacementAndFourTabs()
    {
        MapUi ui;
        QVERIFY(ui.root);
        PlanListModel old(std::make_shared<Session>(planCodec(), fixture()));
        ui.root->setProperty("sourceModel", QVariant::fromValue(&old));
        QTRY_COMPARE(ui.root->property("selectedId").toString(), "a");
        QCOMPARE(old.graph()["edges"].toList().size(), 0);
        QTRY_VERIFY(ui.item("planNext_a"));
        QVERIFY(!ui.item("planNext_drag"));
        for (int tab = 0; tab < 4; ++tab) {
            ui.root->setProperty("activeTab", tab);
            QTest::qWait(20);
        }
        QCOMPARE(ui.root->property("sourceTab").toInt(), 3);
        ui.root->setProperty("activeTab", 2);
        PlanListModel invalid(std::make_shared<Session>(planCodec(), "# Ordinary Markdown\n"));
        ui.root->setProperty("sourceModel", QVariant::fromValue(&invalid));
        QTRY_VERIFY(!ui.item("planNext_a"));
        QCOMPARE(invalid.graph()["total"].toInt(), 0);
        QVERIFY(!ui.item("planNextAction")->isVisible());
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
