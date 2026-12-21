#include "test_helpers.hpp"
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>
#ifdef FOLUMA_WITH_QANAVA
#include <plan_qanava.hpp>
#include <qanNodeItem.h>
#endif
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTemporaryDir>
#include <QtTest/qtestwheel.h>
#include <QtTest>

using namespace foluma::desktop;
static QQuickItem *named(QQuickItem *root, const QString &name)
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
static QByteArray sample()
{
    QFile file(QStringLiteral(FOLUMA_FIXTURES "/plan-map-demo.md"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}
struct AppUi
{
    QTemporaryDir dir;
    ViewerController host;
    QStringList warnings;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QQuickItem *planView = nullptr;
    QString component;
    explicit AppUi(const QString &type, const QByteArray &source = sample(), QSize size = {1586, 992}) : component(type)
    {
        QFile file(dir.filePath("plan.md"));
        if (!file.open(QIODevice::WriteOnly)) {
            return;
        }
        file.write(source);
        file.close();
        if (!host.openPath(file.fileName()) || !configureViewerEngine(engine)) {
            return;
        }
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [this](const QList<QQmlError> &errors) {
            for (const auto &e : errors) {
                warnings << e.toString();
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.TestHost", component);
        if (engine.rootObjects().isEmpty()) {
            return;
        }
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (!window) {
            return;
        }
        window->resize(size);
        planView = named(window->contentItem(), "planView");
        if (!planView) {
            return;
        }
        planView->setProperty("activeTab", 2);
        planView->setProperty("selectedId", "drag");
        window->show();
        window->requestActivate();
        if (!QTest::qWaitForWindowExposed(window)) {
            warnings << "Window was not exposed";
        }
        if (QGuiApplication::platformName() == "cocoa" && !QTest::qWaitForWindowActive(window)) {
            warnings << "Native window was not active";
        }
        QTest::qWait(180);
    }
    QQuickItem *item(const QString &name) { return window ? named(window->contentItem(), name) : nullptr; }
    void click(const QString &name)
    {
        if (!window) {
            return;
        }
        // Flush pending layout before calculating native pointer coordinates.
        (void) window->grabWindow();
        auto target = item(name);
        if (!target) {
            return;
        }
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint());
        QTest::qWait(40);
    }
    bool capture(const QString &name)
    {
        qInfo() << "capture" << component << name << window->size() << "DPR" << window->devicePixelRatio()
                << "graphics API" << window->rendererInterface()->graphicsApi();
        QDir().mkpath("test-artifacts");
        return window->grabWindow().save("test-artifacts/plan-map-app-" + name + "-" + component + ".png");
    }
    ~AppUi()
    {
        if (window) {
            window->setProperty("allowClose", true);
            window->close();
        }
    }
};
class PlanMapAppTests : public QObject
{
    Q_OBJECT
private slots:
#ifdef FOLUMA_WITH_QANAVA
    void qanavaConnectionDraftDoesNotCrossDocuments_data() { fullWindowReferenceAndNarrow_data(); }
    void qanavaConnectionDraftDoesNotCrossDocuments()
    {
        QFETCH(QString, component);
        AppUi ui(component);
        QVERIFY(ui.window);
        auto graph = qobject_cast<foluma::quick::PlanQanavaGraph *>(ui.item("qanavaGraph"));
        QVERIFY(graph);
        const auto sessionA = ui.host.model()->session();
        const auto sourceA = sessionA->state().source;
        ui.click("map-port-out-drag");
        ui.click("map-port-in-drag");
        QCOMPARE(graph->property("connectionFrom").toString(), "drag");
        QVERIFY(!graph->property("connectionError").toString().isEmpty());
        auto documentB = sample();
        documentB.replace("plan-map-example", "plan-map-document-b");
        QFile fileB(ui.dir.filePath("plan-b.md"));
        QVERIFY(fileB.open(QIODevice::WriteOnly));
        QCOMPARE(fileB.write(documentB), qint64(documentB.size()));
        fileB.close();
        QVERIFY(ui.host.openPath(fileB.fileName()));
        ui.planView->setProperty("activeTab", 2);
        ui.planView->setProperty("selectedId", "drag");
        QTRY_VERIFY(graph->sourceModel() == ui.host.model());
        const auto sourceB = ui.host.model()->source();
        ui.click("map-port-in-keyboard");
        // A's unfinished gesture must never become a command against B's same IDs.
        QCOMPARE(ui.host.model()->revision(), 0);
        QCOMPARE(ui.host.model()->source(), sourceB);
        QCOMPARE(sessionA->state().source, sourceA);
        QCOMPARE(graph->property("connectionFrom").toString(), "");
        QCOMPARE(graph->property("connectionError").toString(), "");
        QVERIFY(!ui.item("map-port-in-keyboard")->isEnabled());
        ui.click("map-port-out-drag");
        ui.click("map-port-in-keyboard");
        QTRY_COMPARE(ui.host.model()->revision(), 1);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void qanavaKeyboardUsesMovedCardPositions_data() { fullWindowReferenceAndNarrow_data(); }
    void qanavaKeyboardUsesMovedCardPositions()
    {
        QFETCH(QString, component);
        AppUi ui(component);
        QVERIFY(ui.window);
        auto graph = qobject_cast<foluma::quick::PlanQanavaGraph *>(ui.item("qanavaGraph"));
        auto viewport = ui.item("mapViewport");
        QVERIFY(graph && viewport);
        const auto documentGraph = ui.host.model()->graph();
        auto drag = qobject_cast<qan::Node *>(graph->nodeForTask("drag"));
        auto keyboard = qobject_cast<qan::Node *>(graph->nodeForTask("keyboard"));
        QVERIFY(drag && keyboard);
        viewport->setProperty("autoFit", false);
        // Exercise the same adapter commit used on release, reversing the visual neighbours.
        QVERIFY(graph->moveTask("keyboard", 0, keyboard->getItem()->y()));
        QVERIFY(graph->moveTask("drag", 340, drag->getItem()->y()));
        QVERIFY(keyboard->getItem()->x() + 284 < drag->getItem()->x());
        ui.planView->setProperty("selectedId", "drag");
        ui.item("map-task-drag")->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Left);
        QTRY_COMPARE(ui.planView->property("selectedId").toString(), "keyboard");
        QVERIFY(ui.item("map-task-keyboard")->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Right);
        QTRY_COMPARE(ui.planView->property("selectedId").toString(), "drag");
        QCOMPARE(ui.host.model()->graph(), documentGraph);
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void qanavaBoundaryDropKeepsCanvasOrigin_data()
    {
        QTest::addColumn<QString>("component");
        QTest::addColumn<QSize>("size");
        QTest::newRow("basic-wide") << QString("Main") << QSize(1586, 992);
    }
    void qanavaBoundaryDropKeepsCanvasOrigin()
    {
        QFETCH(QString, component);
        QFETCH(QSize, size);
        AppUi ui(component, sample(), size);
        QVERIFY(ui.window);
        auto graph = qobject_cast<foluma::quick::PlanQanavaGraph *>(ui.item("qanavaGraph"));
        auto viewport = ui.item("mapViewport"), card = ui.item("map-task-keyboard");
        auto stationary = ui.item("map-task-markdown");
        QVERIFY(graph && viewport && card && stationary);
        const auto widthBefore = graph->presentation()["width"].toReal();
        const auto beforeGesture = stationary->mapToScene({0, 0});
        const auto point = card->mapToScene({80, 35}).toPoint();
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, point);
        for (int i = 1; i <= 12; ++i) {
            QTest::mouseMove(ui.window, point + QPoint(i * 10, 0), 15);
        }
        QTRY_VERIFY(!viewport->property("autoFit").toBool());
        const auto beforeRelease = stationary->mapToScene({0, 0});
        const auto scrollBefore = ui.item("mapScroll")->property("contentX").toReal();
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, point + QPoint(120, 0));
        QTRY_VERIFY(graph->presentation()["width"].toReal() > widthBefore);
        QTest::qWait(60);
        const auto afterRelease = stationary->mapToScene({0, 0});
        qInfo() << "boundary drop" << component << size << "width" << widthBefore << graph->presentation()["width"]
                << "gesture delta" << afterRelease - beforeGesture << "release delta" << afterRelease - beforeRelease;
        // A precise adapter release commit also reproduces the reviewed 688 -> 730 boundary expansion.
        const auto beforeCommit = stationary->mapToScene({0, 0});
        auto keyboard = qobject_cast<qan::Node *>(graph->nodeForTask("keyboard"));
        QVERIFY(keyboard);
        QVERIFY(graph->moveTask("keyboard", 422, keyboard->getItem()->y()));
        QTest::qWait(30);
        const auto afterCommit = stationary->mapToScene({0, 0});
        qInfo() << "boundary commit" << component << size << graph->presentation()["width"] << "delta"
                << afterCommit - beforeCommit;
        QVERIFY2(QLineF(beforeCommit, afterCommit).length() < 0.5, "A boundary commit must not recenter the canvas");
        QVERIFY2(QLineF(beforeGesture, afterRelease).length() < 0.5, "A drag/drop must not shift stationary cards");
        QCOMPARE(ui.item("mapScroll")->property("contentX").toReal(), scrollBefore);
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY(!ui.host.pendingChanges());
        QVERIFY(ui.capture("qanava-boundary-drop"));
        // Explicit fit still recalculates an overview after manual movement.
        ui.click("mapFit");
        QVERIFY(viewport->property("autoFit").toBool());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void qanavaProjectionPortsDragUndoSaveAndFallback_data() { fullWindowReferenceAndNarrow_data(); }
    void qanavaProjectionPortsDragUndoSaveAndFallback()
    {
        QFETCH(QString, component);
        AppUi ui(component);
        QVERIFY2(ui.window, qPrintable(ui.warnings.join("\n")));
        auto graph = qobject_cast<foluma::quick::PlanQanavaGraph *>(ui.item("qanavaGraph"));
        QVERIFY(graph);
        QTRY_VERIFY(graph->nodeForTask("drag"));
        QCOMPARE(graph->presentation()["nodes"].toList().size(), 6);
        QVERIFY(!graph->getConnectorEnabled());
        QVERIFY(!graph->getConnectorCreateDefaultEdge());
        auto from = qobject_cast<qan::Node *>(graph->nodeForTask("drag"));
        auto to = qobject_cast<qan::Node *>(graph->nodeForTask("keyboard"));
        QVERIFY(from && to);
        QVERIFY(!graph->insertEdge(from, to));
        QCOMPARE(graph->presentation()["edges"].toList().size(), 6);
        auto card = ui.item("map-task-drag");
        QVERIFY(card);
        const auto initial = from->getItem()->position();
        const auto point = card->mapToScene({80, 35}).toPoint();
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, point);
        for (int i = 1; i <= 6; ++i) {
            QTest::mouseMove(ui.window, point + QPoint(i * 8, i * 3), 20);
        }
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, point + QPoint(48, 18));
        QTRY_VERIFY(from->getItem()->position() != initial);
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY(!ui.host.pendingChanges());
        const auto moved = from->getItem()->position();
        QVERIFY(!graph->moveTask("missing", 1, 2));
        QVERIFY(!graph->moveTask("drag", -1, 2));
        QVERIFY(!graph->moveTask("drag", qQNaN(), 2));
        ui.click("map-port-out-drag");
        QCOMPARE(graph->property("connectionFrom").toString(), "drag");
        ui.click("map-port-in-keyboard");
        QTRY_COMPARE(ui.host.model()->revision(), 1);
        QTRY_COMPARE(graph->presentation()["edges"].toList().size(), 7);
        QVERIFY(ui.host.model()->task("keyboard")["predecessors"].toList().size() == 2);
        QCOMPARE(from->getItem()->position(), moved);
        // Invalid self-edge is reported and has no document or graph side effects.
        ui.click("map-port-out-drag");
        ui.click("map-port-in-drag");
        QCOMPARE(ui.host.model()->revision(), 1);
        QVERIFY(!graph->property("connectionError").toString().isEmpty());
        QVERIFY(ui.host.model()->undo());
        QTRY_COMPARE(graph->presentation()["edges"].toList().size(), 6);
        QVERIFY(ui.host.model()->redo());
        QTRY_COMPARE(graph->presentation()["edges"].toList().size(), 7);
        ui.click("mapSave");
        QTRY_VERIFY(!ui.host.pendingChanges());
        const auto path = ui.dir.filePath("plan.md");
        const auto stored = LocalStore::load(path).source;
        foluma::Session reopened(foluma::planCodec(), stored.toStdString());
        QVERIFY(reopened.editable());
        QCOMPARE(foluma::plan(reopened.state()).tasks[3].dependsOn.size(), std::size_t(2));
        ui.planView->setProperty("selectedId", "keyboard");
        ui.click("map-disconnect-before-drag");
        QTRY_COMPARE(graph->presentation()["edges"].toList().size(), 6);
        graph->setProperty("connectionFrom", "");
        QVERIFY(ui.capture("qanava-dragged"));
        auto viewport = ui.item("mapViewport");
        QVERIFY(viewport);
        viewport->setProperty("qanavaEnabled", false);
        QTRY_VERIFY(!ui.item("qanavaGraph"));
        QTRY_VERIFY(ui.item("map-task-drag"));
        QVERIFY(ui.capture("shapes-fallback"));
        viewport->setProperty("qanavaEnabled", true);
        QTRY_VERIFY(ui.item("qanavaGraph"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
#endif
    void fullWindowReferenceAndNarrow_data()
    {
        QTest::addColumn<QString>("component");
        QTest::newRow("basic") << QString("Main");
    }
    void fullWindowReferenceAndNarrow()
    {
        QFETCH(QString, component);
        AppUi ui(component);
        QVERIFY2(ui.window && ui.planView, qPrintable(ui.warnings.join("\n")));
        QVERIFY(ui.window->property("mapMode").toBool());
        auto viewport = ui.item("mapViewport"), details = ui.item("mapDetails");
        QVERIFY(viewport && details && ui.item("mapSave"));
        QCOMPARE(viewport->mapToScene({0, 0}).x(), 240.0);
        QCOMPARE(details->width(), 415.0);
        QCOMPARE(details->mapToScene({0, 0}).x(), 1171.0);
        auto first = ui.item("map-task-markdown");
        QVERIFY(first);
        QVERIFY(first->mapToScene({0, 0}).y() >= 148 && first->mapToScene({0, 0}).y() <= 153);
        const auto clip = ui.item("mapScroll");
        QVERIFY(clip);
        auto sceneRect = [](QQuickItem *item) { return item->mapRectToScene(item->boundingRect()); };
        auto assertNoOcclusion = [&] {
            for (const auto &node : ui.host.model()->graph()["nodes"].toList()) {
                auto card = ui.item("map-task-" + node.toMap()["id"].toString());
                QVERIFY(card);
                const auto visible = sceneRect(card).intersected(sceneRect(clip));
                for (const auto &overlayName : {"mapLegend", "mapMinimap", "mapZoomTools", "mapStagePicker"}) {
                    auto overlay = ui.item(overlayName);
                    QVERIFY(overlay);
                    if (overlay->isVisible()) {
                        QVERIFY2(!visible.intersects(sceneRect(overlay)), overlayName);
                    }
                }
            }
        };
        for (const auto &node : ui.host.model()->graph()["nodes"].toList()) {
            auto card = ui.item("map-task-" + node.toMap()["id"].toString());
            QVERIFY(card);
            QVERIFY(sceneRect(clip).adjusted(-0.5, -0.5, 0.5, 0.5).contains(sceneRect(card)));
            auto title = ui.item("map-title-" + node.toMap()["id"].toString());
            QVERIFY(title);
            QCOMPARE(title->mapToItem(card, {0, 0}).x(), 76.0);
        }
        assertNoOcclusion();
        ui.item("map-task-drag")->forceActiveFocus(Qt::MouseFocusReason);
        QVERIFY(ui.capture("reference"));
        ui.window->resize(1100, 820);
        QTRY_VERIFY(ui.item("mapStagePicker")->isVisible());
        QTRY_COMPARE(details->width(), 415.0);
        QTRY_VERIFY(viewport->width() >= 650);
        assertNoOcclusion();
        QVERIFY(!ui.item("mapMinimap")->isVisible());
        QVERIFY(viewport->property("zoom").toReal() >= 0.8);
        QVERIFY(ui.capture("medium"));
        ui.window->resize(900, 760);
        QTest::qWait(100);
        QVERIFY(ui.item("mapStagePicker")->isVisible());
        QTRY_COMPARE(details->width(), 320.0);
        QVERIFY(viewport->width() >= 560);
        QVERIFY(ui.capture("narrow"));
        QVERIFY(ui.item("mapSave")->mapToScene({0, 0}).x() >= 0);
        QVERIFY(ui.item("mapSave")->mapToScene({ui.item("mapSave")->width(), 0}).x() <= ui.window->width());
        ui.window->resize(800, 700);
        QTest::qWait(100);
        QTRY_VERIFY(!details->isVisible());
        QTRY_VERIFY(viewport->width() >= 700);
        assertNoOcclusion();
        QVERIFY(!ui.item("mapMinimap")->isVisible());
        QVERIFY(viewport->property("zoom").toReal() >= 0.8);
        auto selected = ui.item("map-task-drag");
        QVERIFY(selected);
        QTRY_VERIFY(sceneRect(clip).adjusted(-0.5, -0.5, 0.5, 0.5).contains(sceneRect(selected)));
        QVERIFY(ui.capture("compact"));
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY(!ui.host.pendingChanges());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void compactStartsAtFirstCardAndFocusRevealsSelection_data() { fullWindowReferenceAndNarrow_data(); }
    void compactStartsAtFirstCardAndFocusRevealsSelection()
    {
        QFETCH(QString, component);
        AppUi ui(component, sample(), {800, 700});
        QVERIFY2(ui.window, qPrintable(ui.warnings.join("\n")));
        auto clip = ui.item("mapScroll"), viewport = ui.item("mapViewport"), details = ui.item("mapDetails");
        QVERIFY(clip && viewport && details);
        auto inside = [&](const QString &id) {
            auto card = ui.item("map-task-" + id);
            return card && clip->mapRectToScene(clip->boundingRect())
                               .adjusted(-0.5, -0.5, 0.5, 0.5)
                               .contains(card->mapRectToScene(card->boundingRect()));
        };
        QTRY_VERIFY(!details->isVisible());
        QTRY_COMPARE(viewport->property("zoom").toReal(), 0.8);
        QTRY_COMPARE(viewport->property("viewY").toReal(), 0.0);
        QTRY_VERIFY(inside("markdown") && inside("drag") && inside("keyboard"));
        QVERIFY(!ui.item("mapHorizontalScrollBar")->isVisible());
        QVERIFY(ui.item("mapVerticalScrollBar")->isVisible());
        QVERIFY(ui.capture("compact-initial"));
        ui.planView->setProperty("selectedId", "handoff");
        ui.click("mapFocusSelected");
        QTRY_VERIFY(inside("handoff"));
        QVERIFY(viewport->property("viewY").toReal() > 0);
        QVERIFY(ui.item("map-task-handoff")->hasActiveFocus());
        QVERIFY(ui.capture("compact-focused"));
        auto toggle = ui.item("mapDetailsToggle");
        QVERIFY(toggle && toggle->isVisible());
        toggle->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Space);
        QTRY_VERIFY(details->isVisible());
        QTRY_COMPARE(details->width(), 260.0);
        QTRY_VERIFY(inside("handoff"));
        QVERIFY(ui.item("mapStatus")->isVisible() && ui.item("mapStatus")->isEnabled());
        QVERIFY(ui.capture("compact-details"));
        toggle->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Space);
        QTRY_VERIFY(!details->isVisible());
        QTRY_VERIFY(inside("handoff"));
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY(!ui.host.pendingChanges());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void compactCompletionIsReachableByScrolling_data()
    {
        QTest::addColumn<QString>("component");
        QTest::addColumn<QString>("taskId");
        for (const auto &task : {QString("handoff"), QString("drag")}) {
            QTest::newRow(qPrintable("basic-" + task)) << QString("Main") << task;
        }
    }
    void compactCompletionIsReachableByScrolling()
    {
        QFETCH(QString, component);
        QFETCH(QString, taskId);
        AppUi ui(component, sample(), {800, 700});
        QVERIFY2(ui.window, qPrintable(ui.warnings.join("\n")));
        ui.planView->setProperty("selectedId", taskId);
        ui.click("mapDetailsToggle");
        auto details = ui.item("mapDetails"), complete = ui.item("mapComplete");
        QVERIFY(details && complete);
        QTRY_VERIFY(details->isVisible());
        QTRY_COMPARE(details->width(), 260.0);
        QVERIFY(!ui.window->grabWindow().isNull());
        QCOMPARE(ui.planView->property("selectedId").toString(), taskId);
        auto flick = details->property("contentItem").value<QQuickItem *>();
        QVERIFY(flick);
        QVERIFY(flick->metaObject()->indexOfProperty("contentY") >= 0);
        QTRY_VERIFY(flick->width() > 0 && flick->height() > 0);
        auto fullyVisible = [&] {
            const auto visible = flick->mapRectToScene(flick->boundingRect())
                                     .intersected(details->mapRectToScene(details->boundingRect()));
            return visible.adjusted(-0.5, -0.5, 0.5, 0.5).contains(complete->mapRectToScene(complete->boundingRect()));
        };
        const auto before = flick->property("contentY").toReal();
        const bool neededScroll = !fullyVisible();
        const auto pos = details->mapToScene(QPointF(details->width() / 2, details->height() / 2));
        QTest::mouseMove(ui.window, pos.toPoint());
        int wheelSteps = 0;
        for (; wheelSteps < 12 && !fullyVisible(); ++wheelSteps) {
            QTest::wheelEvent(ui.window, pos, QPoint(0, -120));
            QTest::qWait(30);
        }
        QTRY_VERIFY(!flick->property("moving").toBool());
        qInfo() << "completion geometry" << component << taskId << "contentY" << flick->property("contentY")
                << "contentHeight" << flick->property("contentHeight") << "height" << flick->height() << "button"
                << complete->mapRectToScene(complete->boundingRect()) << "clip"
                << flick->mapRectToScene(flick->boundingRect());
        QTRY_VERIFY(fullyVisible());
        if (neededScroll) {
            QVERIFY(flick->property("contentY").toReal() > before);
        }
        qInfo() << "compact completion" << component << taskId << "needed scroll" << neededScroll << "wheel steps"
                << wheelSteps << "contentY" << flick->property("contentY");
        QVERIFY(ui.capture("compact-complete-" + taskId));
        QCOMPARE(ui.planView->property("selectedId").toString(), taskId);
        const auto clickPoint = complete->mapToScene(QPointF(complete->width() / 2, complete->height() / 2)).toPoint();
        QTest::mouseMove(ui.window, clickPoint);
        QTest::qWait(50);
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, clickPoint);
        qInfo() << "completion pressed" << complete->property("pressed") << "enabled" << complete->isEnabled()
                << "point" << clickPoint;
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, clickPoint);
        QTRY_COMPARE(ui.host.model()->task(taskId)["status"].toString(), "done");
        QCOMPARE(ui.host.model()->revision(), 1);
        QCOMPARE(ui.host.model()->graph()["completed"].toInt(), 3);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void longCardTextStaysInsideAndDetailsRemainReadable_data() { fullWindowReferenceAndNarrow_data(); }
    void longCardTextStaysInsideAndDetailsRemainReadable()
    {
        QFETCH(QString, component);
        auto source = sample();
        source.replace("## Sürükle & bırak\n",
                       "## Sürükle & bırak — çok uzun görev başlığı ile kesilme ve hizalama kontrolü\n");
        source.replace("Kartı sütunlar arasında taşı.",
                       "Kartı sütunlar arasında taşı. Uzun açıklamanın kart sınırları içinde kalması ve seçili görev "
                       "detayında tam okunabilmesi gerekir.");
        AppUi ui(component, source);
        QVERIFY2(ui.window, qPrintable(ui.warnings.join("\n")));
        auto card = ui.item("map-task-drag"), title = ui.item("map-title-drag"),
             description = ui.item("map-description-drag");
        QVERIFY(card && title && description);
        QCOMPARE(title->mapToItem(card, {0, 0}).x(), 76.0);
        QTRY_VERIFY(title->property("truncated").toBool());
        QTRY_VERIFY(description->property("truncated").toBool());
        QVERIFY(card->boundingRect().contains(title->mapRectToItem(card, title->boundingRect())));
        QVERIFY(card->boundingRect().contains(description->mapRectToItem(card, description->boundingRect())));
        QVERIFY(ui.host.model()->task("drag")["title"].toString().contains("kesilme ve hizalama"));
        ui.window->resize(800, 700);
        QTRY_VERIFY(ui.item("mapStagePicker")->isVisible());
        QTRY_COMPARE(ui.item("mapViewport")->property("zoom").toReal(), 0.8);
        auto clip = ui.item("mapScroll");
        QVERIFY(clip);
        QTRY_VERIFY(clip->mapRectToScene(clip->boundingRect())
                        .adjusted(-0.5, -0.5, 0.5, 0.5)
                        .contains(card->mapRectToScene(card->boundingRect())));
        ui.click("mapDetailsToggle");
        QTRY_VERIFY(ui.item("mapDetails")->isVisible());
        QCOMPARE(ui.item("mapNote")->property("font").value<QFont>().pixelSize(), 14);
        QVERIFY(ui.capture("long-text"));
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void statusUndoRedoSubtaskSaveOpenAndConflict_data() { fullWindowReferenceAndNarrow_data(); }
    void statusUndoRedoSubtaskSaveOpenAndConflict()
    {
        QFETCH(QString, component);
        AppUi ui(component);
        QVERIFY2(ui.window && ui.planView, qPrintable(ui.warnings.join("\n")));
        auto status = ui.item("mapStatus");
        QVERIFY(status);
        status->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Down);
        QTRY_COMPARE(ui.host.model()->task("drag")["status"].toString(), "done");
        QCOMPARE(ui.host.model()->graph()["completed"].toInt(), 3);
        ui.click("mapUndo");
        QTRY_COMPARE(ui.host.model()->task("drag")["status"].toString(), "doing");
        QCOMPARE(ui.host.model()->graph()["completed"].toInt(), 2);
        ui.click("mapRedo");
        QTRY_COMPARE(ui.host.model()->task("drag")["status"].toString(), "done");
        ui.click("map-subtask-scroll");
        QTRY_VERIFY(ui.host.model()->task("drag")["subtasks"].toList()[2].toMap()["done"].toBool());
        auto note = ui.item("mapNote");
        QVERIFY(note);
        note->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClick(ui.window, Qt::Key_N);
        QTRY_VERIFY(ui.host.model()->hasDrafts());
        auto expectedNote = ui.host.model()->task("drag")["draftNote"].toString();
        ui.click("mapSave");
        QTRY_VERIFY(!ui.host.pendingChanges());
        auto saved = LocalStore::load(ui.host.path()).source;
        QVERIFY(saved.contains("Kenar kaydırma"));
        QCOMPARE(ui.host.model()->task("drag")["note"].toString(), expectedNote);
        const auto path = ui.host.path();
        auto open = ui.window->findChild<QObject *>("openDialog");
        QVERIFY(open);
        open->setProperty("currentFolder", QUrl::fromLocalFile(ui.dir.path()));
        ui.click("mapOpen");
        QTRY_VERIFY(open->property("visible").toBool());
        open->setProperty("currentFolder", QUrl::fromLocalFile(ui.dir.path()));
        open->setProperty("selectedFile", QUrl::fromLocalFile(path));
        QTest::qWait(100);
        QQuickItem *fileItem = nullptr;
        QTRY_VERIFY([&] {
            for (auto w : QGuiApplication::allWindows()) {
                if (auto quick = qobject_cast<QQuickWindow *>(w)) {
                    if (auto found = named(quick->contentItem(), "fileDialogDelegate0")) {
                        fileItem = found;
                        return true;
                    }
                }
            }
            return false;
        }());
        QCOMPARE(fileItem->property("fileName").toString(), "plan.md");
        const auto point = fileItem->mapToScene(QPointF(fileItem->width() / 2, fileItem->height() / 2)).toPoint();
        auto *modelBeforeReopen = ui.host.model();
        const auto revisionBeforeReopen = modelBeforeReopen->revision();
        QTest::mouseDClick(fileItem->window(), Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(!open->property("visible").toBool());
        QCOMPARE(ui.host.model(), modelBeforeReopen);
        QCOMPARE(ui.host.model()->revision(), revisionBeforeReopen);
        QVERIFY(ui.host.reload());
        QCOMPARE(ui.host.model()->revision(), 0);
        QCOMPARE(ui.host.model()->task("drag")["status"].toString(), "done");
        QCOMPARE(ui.host.model()->task("drag")["note"].toString(), expectedNote);
        QVERIFY(ui.host.model()->task("drag")["subtasks"].toList()[2].toMap()["done"].toBool());
        ui.planView->setProperty("activeTab", 2);
        ui.planView->setProperty("selectedId", "drag");
        QVERIFY(ui.host.model()->setStatus("drag", "todo", 0));
        const auto memory = ui.host.model()->source();
        QFile external(path);
        QVERIFY(external.open(QIODevice::Append));
        external.write("\nexternal edit\n");
        external.close();
        const auto outside = LocalStore::load(path).source;
        ui.click("mapSave");
        QTRY_VERIFY(!ui.host.error().isEmpty());
        QCOMPARE(LocalStore::load(path).source, outside);
        QCOMPARE(ui.host.model()->source(), memory);
        QVERIFY(ui.host.pendingChanges());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
};
int main(int argc, char **argv)
{
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QQuickStyle::setStyle("Basic");
    QGuiApplication app(argc, argv);
    PlanMapAppTests test;
    return QTest::qExec(&test, argc, argv);
}
#include "plan_map_app_tests.moc"
