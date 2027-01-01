#include "test_helpers.hpp"
#include <QDir>
#include <QGuiApplication>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
#include <kanban_move.hpp>
#include <local_store.hpp>
#ifndef FOLUMA_UI_MODULE
#define FOLUMA_UI_MODULE "Foluma.PlanTabs"
#endif
using namespace foluma;
using namespace foluma::quick;
using namespace foluma::desktop;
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
struct Board
{
    std::shared_ptr<Session> session;
    PlanListModel model;
    QStringList warnings;
    QQmlApplicationEngine engine;
    QQuickWindow window;
    QQuickItem *root = nullptr;
    bool pressed = false;
    explicit Board(const std::string &source = fixture()) :
        session(std::make_shared<Session>(planCodec(), source)), model(session)
    {
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [this](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings << error.toString();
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
        window.resize(1100, 720);
        window.setColor(QGuiApplication::palette().color(QPalette::Window));
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        window.show();
        root->setProperty("activeTab", 1);
        QTest::qWait(80);
    }
    ~Board()
    {
        if (pressed) {
            QTest::keyClick(&window, Qt::Key_Escape);
            release({1, 1});
        }
        if (root) {
            root->setParentItem(nullptr);
        }
    }
    QQuickItem *item(const QString &name) { return named(root, name); }
    // The live card of a task. The list keeps removed cards in a pool, under the same name, visible but never drawn.
    QQuickItem *card(const QString &id)
    {
        auto *source = root->property("sourceModel").value<PlanListModel *>();
        if (!source) {
            return nullptr;
        }
        const auto status = source->task(id)["status"].toString();
        auto *list = item("kanban-list-" + status);
        QQuickItem *slot = nullptr;
        if (list) {
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, slot),
                                      Q_ARG(int, source->statusIndexOfTask(id, status)));
        }
        return slot && slot->property("taskId").toString() == id ? slot : nullptr;
    }
    QPoint center(const QString &name)
    {
        const auto i = item(name);
        return i ? i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint() : QPoint(-1, -1);
    }
    bool start(const QString &id)
    {
        QQuickItem *handle = nullptr;
        if (!QTest::qWaitFor(
                [&] {
                    handle = named(card(id), "kanban-title-" + id);
                    return handle && handle->isVisible() && handle->isEnabled() && handle->width() > 0 &&
                           handle->height() > 0;
                },
                1000)) {
            return false;
        }
        const auto point = handle->mapToScene(QPointF(handle->width() / 2, handle->height() / 2)).toPoint();
        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, point);
        pressed = true;
        QTest::mouseMove(&window,
                         point + QPoint((point.x() > window.width() / 2 ? -1 : 1) *
                                            (QGuiApplication::styleHints()->startDragDistance() + 8),
                                        0),
                         20);
        QTest::qWait(20);
        return true;
    }
    void moveTo(const QPoint &point)
    {
        QTest::mouseMove(&window, point, 20);
        QTest::qWait(20);
    }
    void release(const QPoint &point)
    {
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, point);
        pressed = false;
    }
    bool dragging()
    {
        auto layer = item("kanbanDrag");
        return layer && layer->property("dragging").toBool();
    }
    void capture(const QString &stem)
    {
        QDir().mkpath("test-artifacts");
        window.grabWindow().save("test-artifacts/" + stem + "-" + QString(FOLUMA_UI_MODULE).replace('.', '-') + ".png");
    }
};
class KanbanTests : public QObject
{
    Q_OBJECT
    static QString markdownOutsideMetadata(QString source)
    {
        const auto begin = source.indexOf('\n', source.indexOf("```foluma")) + 1;
        const auto end = source.indexOf("```", begin);
        source.remove(begin, end - begin);
        return source;
    }
private slots:
    void statusColorsFollowTheEmbeddedHostPalette_data()
    {
        QTest::addColumn<bool>("dark");
        QTest::newRow("light") << false;
        QTest::newRow("dark") << true;
    }

    void statusColorsFollowTheEmbeddedHostPalette()
    {
        QFETCH(bool, dark);
        const auto window = QColor(dark ? "#222222" : "#eeeeee");
        const auto base = QColor(dark ? "#181818" : "#ffffff");
        const auto alternate = QColor(dark ? "#2b2b2b" : "#f4f4f4");
        const auto foreground = QColor(dark ? "#ededed" : "#222222");
        const auto accent = QColor(dark ? "#ce8be1" : "#ad3173");
        Board ui(replaced(fixture(), "\"id\":\"a\",\"status\":\"todo\"", "\"id\":\"a\",\"status\":\"done\""));
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        auto *board = ui.item("kanbanView");
        QVERIFY(board);
        QVERIFY(QQmlProperty::write(board, "palette.window", window));
        QVERIFY(QQmlProperty::write(board, "palette.base", base));
        QVERIFY(QQmlProperty::write(board, "palette.alternateBase", alternate));
        QVERIFY(QQmlProperty::write(board, "palette.text", foreground));
        QVERIFY(QQmlProperty::write(board, "palette.highlight", QColor("#487db3")));
        const auto *theme = board->property("theme").value<QObject *>();
        QVERIFY(theme);
        const auto before = theme->property("statusSuccessContainer").value<QColor>();
        // A custom board accent can differ from the host's selection colour.
        QVERIFY(board->setProperty("accent", accent));
        QTRY_VERIFY(theme->property("statusSuccessContainer").value<QColor>() != before);

        const auto luminance = [](const QColor &color) {
            const auto linear = [](double channel) {
                return channel <= 0.04045 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
        };
        const auto contrast = [&](const QColor &a, const QColor &b) {
            const auto la = luminance(a);
            const auto lb = luminance(b);
            return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
        };

        QCOMPARE(theme->property("statusSuccess").value<QColor>(), accent);
        for (const auto complete : {true, false}) {
            const auto task = complete ? QStringLiteral("a") : QStringLiteral("b");
            const auto state = complete ? QStringLiteral("done") : QStringLiteral("doing");
            const auto *icon = ui.item("kanbanColumnStatus-" + state);
            const auto *toggle = named(ui.card(task), "kanban-done-" + task);
            QVERIFY(icon && toggle);
            const auto *background = toggle->property("background").value<QObject *>();
            QVERIFY(background);
            const auto surface = background->property("color").value<QColor>();
            QCOMPARE(icon->property("color").value<QColor>(), foreground);
            QCOMPARE(toggle->property("ink").value<QColor>(), foreground);
            QVERIFY(contrast(icon->property("color").value<QColor>(), window) >= 4.5);
            QVERIFY(contrast(toggle->property("ink").value<QColor>(), surface) >= 4.5);
            if (complete) {
                QVERIFY(surface != base);
                QCOMPARE(surface, theme->property("statusSuccessContainer").value<QColor>());
            }
            else {
                QCOMPARE(surface, alternate);
            }
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void doubleClickEditsTitleInPlaceAndReadOnlyBlocksEditing()
    {
        Board ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        const auto before = ui.model.source();
        const auto original = ui.model.task("a");
        const auto doubleClick = [&] {
            const auto point = ui.center("kanban-title-a");
            QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, point);
            QTest::mouseDClick(&ui.window, Qt::LeftButton, Qt::NoModifier, point);
        };
        const auto editor = [&] { return ui.item("kanban-title-editor-a"); };
        QTRY_VERIFY(ui.item("kanban-title-a"));
        auto *card = ui.item("kanban-card-a");
        QVERIFY(card);
        const auto originalBounds = card->mapRectToScene(card->boundingRect());
        doubleClick();
        QTRY_VERIFY(editor() && editor()->hasActiveFocus());
        QCOMPARE(card->mapRectToScene(card->boundingRect()), originalBounds);
        const auto *label = ui.item("kanban-title-a")->property("titleLabel").value<QQuickItem *>();
        QVERIFY(label);
        QCOMPARE(editor()->mapToScene(QPointF{}), label->mapToScene(QPointF{}));
        QCOMPARE(editor()->width(), label->width());
        QVERIFY(!editor()->property("background").isValid());
        QVERIFY(editor()->property("text").toString().startsWith(original["title"].toString() + u'\n'));
        editor()->setProperty("text", "Cancelled");
        QTest::keyClick(&ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!editor()->isVisible());
        QCOMPARE(ui.model.source(), before);
        doubleClick();
        QTRY_VERIFY(editor()->hasActiveFocus());
        auto draft = editor()->property("text").toString();
        draft.replace(0, original["title"].toString().size(), QStringLiteral("Başlık güncellendi"));
        editor()->setProperty("text", draft);
        QTest::keyClick(&ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.model.task("a")["title"].toString(), QStringLiteral("Başlık güncellendi"));
        auto expected = original;
        expected["title"] = QStringLiteral("Başlık güncellendi");
        QCOMPARE(ui.model.task("a"), expected);
        auto expectedSource = before;
        expectedSource.replace("## " + original["title"].toString() + '\n', QStringLiteral("## Başlık güncellendi\n"));
        QCOMPARE(ui.model.source(), expectedSource);
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.source(), before);
        QVERIFY(!ui.model.canUndo());
        QTRY_VERIFY(ui.item("kanban-title-a"));
        auto *board = ui.item("kanbanDrag")->parentItem();
        QVERIFY(board->setProperty("readOnly", true));
        doubleClick();
        QTRY_VERIFY(!editor() || !editor()->isVisible());
        QCOMPARE(ui.model.source(), before);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void inlineMarkdownKeepsTaskIdentityAndCommitsOnce()
    {
        Board ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\\n")));
        const auto before = ui.model.source();
        const auto original = ui.model.task("a");
        QTRY_VERIFY(ui.item("kanban-title-a"));
        const auto point = ui.center("kanban-title-a");
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, point);
        QTest::mouseDClick(&ui.window, Qt::LeftButton, Qt::NoModifier, point);
        const auto editor = [&] { return ui.item("kanban-title-editor-a"); };
        QTRY_VERIFY(editor() && editor()->hasActiveFocus());
        auto *card = ui.item("kanban-card-a");
        QVERIFY(card);
        const auto beforeTyping = card->height();
        auto content = editor()->property("text").toString();
        QTest::keyClick(&ui.window, Qt::Key_End);
        editor()->setProperty("cursorPosition", content.size());
        QTest::keyClick(&ui.window, Qt::Key_Enter, Qt::ShiftModifier);
        QTRY_VERIFY(card->height() > beforeTyping);
        editor()->setProperty("text", QStringLiteral("Yeni başlık"));
        editor()->setProperty("cursorPosition", editor()->property("text").toString().size());
        QTest::keyClick(&ui.window, Qt::Key_Return, Qt::ShiftModifier);
        QVERIFY(editor()->hasActiveFocus());
        QCOMPARE(editor()->property("text").toString(), QStringLiteral("Yeni başlık\n"));
        QCOMPARE(ui.model.source(), before);
        editor()->setProperty("text", QStringLiteral("Yeni başlık\n    kod\n\n**Kalın**\n\n- [ ] Kontrol et"));
        QTest::keyClick(&ui.window, Qt::Key_Return);
        QTRY_VERIFY(!editor()->isVisible());
        auto expected = original;
        expected["title"] = QStringLiteral("Yeni başlık");
        expected["description"] = QStringLiteral("\n    kod\n\n**Kalın**\n\n- [ ] Kontrol et\n\n");
        QCOMPARE(ui.model.task("a"), expected);
        QTRY_VERIFY(ui.item("kanban-description-a"));
        const auto rendered = ui.item("kanban-description-a")->property("text").toString();
        QVERIFY(rendered.contains("<pre>"));
        QVERIFY(rendered.contains("<strong>Kalın</strong>"));
        QVERIFY(rendered.contains(QStringLiteral("☐")));
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.source(), before);
        QVERIFY(!ui.model.canUndo());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\\n")));
    }
    void previewKeepsCardSizeAndCancellationRestoresFocus()
    {
        Board ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        auto card = ui.item("kanban-card-a");
        auto handle = ui.item("drag-handle-a");
        auto layer = ui.item("kanbanDrag");
        QVERIFY(card && handle && layer);
        const QSizeF size(card->width(), card->height());
        QSignalSpy announced(layer, SIGNAL(announced(QString)));
        QVERIFY(announced.isValid());
        QVERIFY(ui.start("a"));
        QTRY_VERIFY(ui.dragging());
        auto ghost = ui.item("dragGhost");
        QVERIFY(ghost);
        QCOMPARE(ghost->width(), size.width());
        QCOMPARE(ghost->height(), size.height());
        QVERIFY(card->opacity() < 0.5);
        QVERIFY(!announced.isEmpty());
        ui.moveTo(ui.center("drop-done"));
        auto placeholder = ui.item("drop-placeholder-done");
        QVERIFY(placeholder);
        QTRY_VERIFY(placeholder->isVisible());
        QCOMPARE(placeholder->height(), size.height());
        ui.capture("kanban-ui-held");
        QTest::keyClick(&ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.dragging());
        QTRY_VERIFY(handle->hasActiveFocus());
        QCOMPARE(card->opacity(), 1.0);
        QVERIFY(!placeholder->isVisible());
        QVERIFY(layer->property("announcement").toString().contains("cancelled"));
        ui.release(ui.center("drop-done"));
        QCOMPARE(ui.model.revision(), 0);
        QVERIFY(!ui.model.canUndo());
        ui.capture("kanban-ui-cancelled");
        QTest::keyClick(&ui.window, Qt::Key_Space);
        QTRY_VERIFY(ui.item("kanban-status-a")->hasActiveFocus());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void pointerSelectsExactSlotAndDropRestoresTargetFocus()
    {
        Board ui;
        QVERIFY(ui.root);
        QCOMPARE(ui.model.statusIndexOfTask("a", "doing"), 0);
        QCOMPARE(ui.model.statusIndexOfTask("b", "todo"), 1);
        QCOMPARE(ui.model.statusIndexOfTask("missing", "todo"), -1);
        QVERIFY(ui.start("a"));
        auto *firstTargetCard = ui.item("kanban-card-b");
        QVERIFY(firstTargetCard);
        const auto before = firstTargetCard->mapToScene(QPointF(firstTargetCard->width() / 2, 8)).toPoint();
        ui.moveTo(before);
        auto list = ui.item("kanban-list-doing");
        QVERIFY(list);
        QTRY_VERIFY(list->property("showPlaceholder").toBool());
        QCOMPARE(list->property("placeholderIndex").toInt(), 0);
        QCOMPARE(ui.model.revision(), 0);
        ui.capture("kanban-ui-populated-target");
        ui.release(before);
        QTRY_COMPARE(ui.model.task("a")["status"].toString(), "doing");
        QTRY_VERIFY(named(list, "drag-handle-a"));
        QTRY_VERIFY(named(list, "drag-handle-a")->hasActiveFocus());
        QCOMPARE(named(list, "drag-handle-a")->opacity(), 0.0);
        QCOMPARE(named(list, "kanban-status-a")->opacity(), 0.0);
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY(!list->property("showPlaceholder").toBool());
        QVERIFY(ui.item("kanbanDrag")->property("announcement").toString().contains("In progress"));
        QTest::qWait(200);
        ui.capture("kanban-ui-moved");
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.task("a")["status"].toString(), "todo");
        QVERIFY(!ui.model.canUndo());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void stationaryPointerScrollsAtEdgeAndEscapeStopsScrolling()
    {
        QString text = QString::fromStdString(fixture());
        QStringList tasks;
        QString headings;
        for (int i = 0; i < 45; ++i) {
            tasks << QString("{\"id\":\"scroll%1\",\"status\":\"done\",\"note\":\"\",\"reviewed\":false}").arg(i);
            headings += QString("\n## Uzun listedeki görev %1\n<!-- foluma-task:scroll%1 -->\n\nAçıklama.\n").arg(i);
        }
        text.replace("\"tasks\":[", "\"tasks\":[" + tasks.join(',') + ',');
        text += headings;
        Board ui(text.toStdString());
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        auto list = ui.item("kanban-list-done");
        QVERIFY(list);
        QTRY_COMPARE(list->property("count").toInt(), 45);
        QVERIFY(list->property("contentHeight").toReal() > list->height());
        QVERIFY(ui.start("a"));
        const auto edge = list->mapToScene(QPointF(list->width() / 2, list->height() - 8)).toPoint();
        ui.moveTo(edge);
        QTRY_VERIFY(list->property("showPlaceholder").toBool());
        const auto before = list->property("contentY").toReal();
        QTRY_VERIFY(list->property("contentY").toReal() > before + 30);
        QVERIFY(list->property("edgeScrollVelocity").toReal() > 0);
        QCOMPARE(ui.model.revision(), 0);
        ui.capture("kanban-ui-edge-scroll");
        QTest::keyClick(&ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.dragging());
        QTRY_COMPARE(list->property("edgeScrollVelocity").toReal(), 0.0);
        const auto stopped = list->property("contentY").toReal();
        QTest::qWait(120);
        QCOMPARE(list->property("contentY").toReal(), stopped);
        ui.release(edge);
        QCOMPARE(ui.model.revision(), 0);
        QVERIFY(!ui.model.dirty());
        QVERIFY(ui.start("a"));
        ui.moveTo(edge);
        const auto resumed = list->property("contentY").toReal();
        QTRY_VERIFY(list->property("contentY").toReal() > resumed + 30);
        ui.release(edge);
        QTRY_COMPARE(ui.model.task("a")["status"].toString(), "done");
        QTRY_VERIFY(named(list, "drag-handle-a"));
        QTRY_VERIFY(named(list, "drag-handle-a")->hasActiveFocus());
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY(ui.model.statusIndexOfTask("a", "done") > 0);
        QTest::qWait(200);
        ui.capture("kanban-ui-edge-drop");
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.task("a")["status"].toString(), "todo");
        QVERIFY(!ui.model.canUndo());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void cardSurfaceCanMoveWithoutTheHandle()
    {
        Board ui;
        QVERIFY(ui.root);
        auto *card = ui.item("kanban-card-a");
        QVERIFY(card);
        const auto point = card->mapToScene(QPointF(35, 25)).toPoint();
        QTest::mousePress(&ui.window, Qt::LeftButton, Qt::NoModifier, point);
        ui.pressed = true;
        ui.moveTo(point + QPoint(QGuiApplication::styleHints()->startDragDistance() + 10, 0));
        QTRY_VERIFY(ui.dragging());
        const auto target = ui.center("drop-done");
        ui.moveTo(target);
        ui.release(target);
        QTRY_COMPARE(ui.model.task("a")["status"].toString(), "done");
    }
    void boardToolbarExposesIconActionsInOrder()
    {
        Board ui;
        QVERIFY(ui.root);
        const auto add = ui.item("kanbanAddTask");
        const auto settings = ui.item("kanbanBoardSettings");
        QVERIFY(add && add->isVisible());
        QVERIFY(settings && settings->isVisible());
        QCOMPARE(add->property("text").toString(), QString());
        QCOMPARE(settings->property("text").toString(), QString());
        QVERIFY(ui.center("kanbanAddTask").x() < ui.center("kanbanBoardSettings").x());
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, ui.center("kanbanAddTask"));
        QTRY_VERIFY(named(ui.window.contentItem(), "kanbanAddMenuDone"));
        const auto done = named(ui.window.contentItem(), "kanbanAddMenuDone");
        QTRY_VERIFY(done->isVisible());
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier,
                          done->mapToScene(done->boundingRect().center()).toPoint());
        QTRY_VERIFY(ui.window.activeFocusItem());
        QTRY_COMPARE(ui.window.activeFocusItem()->objectName(), QStringLiteral("kanbanNewTaskTitle"));
        QTest::keyClick(&ui.window, Qt::Key_T);
        QTest::keyClick(&ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.model.done()->rowCount(), 1);
        if (qEnvironmentVariableIsSet("FOLUMA_CAPTURE_KANBAN_TOOLBAR")) {
            ui.capture("notes-kanban-toolbar");
        }
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, ui.center("kanbanBoardSettings"));
        QTRY_COMPARE(ui.window.activeFocusItem()->objectName(), QStringLiteral("kanbanToggleProgress"));
        QTest::keyClick(&ui.window, Qt::Key_Tab);
        QTRY_COMPARE(ui.window.activeFocusItem()->objectName(), QStringLiteral("kanbanToggleColumnBorder"));
        QTest::keyClick(&ui.window, Qt::Key_Space);
        const auto board = ui.item("kanbanView");
        QVERIFY(board);
        QTRY_VERIFY(board->property("showColumnBorder").toBool());
    }
    void addTaskPreservesExistingDescriptionAndUndo()
    {
        Board ui;
        QVERIFY(ui.root);
        const auto original = ui.model.source();
        const auto previousDescription = ui.model.task("b")["description"];
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, ui.center("kanbanAdd-todo"));
        QTRY_VERIFY(ui.window.activeFocusItem());
        QTRY_COMPARE(ui.window.activeFocusItem()->objectName(), QStringLiteral("kanbanNewTaskTitle"));
        for (const auto key : {Qt::Key_T, Qt::Key_E, Qt::Key_S, Qt::Key_T}) {
            QTest::keyClick(&ui.window, key);
        }
        QTest::keyClick(&ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.model.rowCount(), 3);
        QCOMPARE(ui.model.todo()->rowCount(), 2);
        const auto id = ui.model.idAt(2);
        QCOMPARE(ui.model.task(id)["title"].toString(), QStringLiteral("test"));
        QCOMPARE(ui.model.task("b")["description"], previousDescription);
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.source(), original);
        QCOMPARE(ui.model.rowCount(), 2);
        QVERIFY(ui.model.redo());
        QCOMPARE(ui.model.rowCount(), 3);
    }
    void cardCheckboxCompletesAndHoverDeleteRemovesTask()
    {
        Board ui;
        QVERIFY(ui.root);
        const auto original = ui.model.source();
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, ui.center("kanban-done-b"));
        QTRY_COMPARE(ui.model.task("b")["status"].toString(), "done");
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.source(), original);

        const auto deleteButton = [&ui] { return named(ui.card("b"), "kanban-delete-b"); };
        QTest::mouseMove(&ui.window, QPoint(1, 1));
        QTRY_VERIFY(deleteButton() && deleteButton()->width() > 0 && !deleteButton()->isEnabled());
        const auto target = [&] {
            const auto *button = deleteButton();
            return button->mapToScene(button->boundingRect().center()).toPoint();
        };
        QTest::mouseMove(&ui.window, target());
        QTRY_VERIFY(deleteButton() && deleteButton()->isEnabled());
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, target());
        QTRY_COMPARE(ui.model.rowCount(), 1);
        QVERIFY(ui.model.task("b").isEmpty());
        QVERIFY(!ui.model.source().contains("foluma-task:b "));
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.source(), original);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void sameColumnPlacementAndColumnFooterAreUndoable()
    {
        Board ui;
        QVERIFY(ui.root);
        const auto original = ui.model.source();
        QVERIFY(ui.model.addTask("New task", "todo", 0));
        const auto lastId = ui.model.idAt(2);
        QVERIFY(!lastId.isEmpty());
        auto *move = ui.item("kanbanDrag")->property("controller").value<KanbanMove *>();
        QVERIFY(move);
        const auto token = move->begin(lastId);
        QVERIFY(token > 0);
        QVERIFY(move->finishAt(token, "todo", "a"));
        QTRY_COMPARE(ui.model.statusIndexOfTask(lastId, "todo"), 0);
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.statusIndexOfTask(lastId, "todo"), 1);
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.source(), original);
        QTest::mouseClick(&ui.window, Qt::LeftButton, Qt::NoModifier, ui.center("kanbanAdd-done"));
        QTRY_VERIFY(ui.window.activeFocusItem());
        QTRY_COMPARE(ui.window.activeFocusItem()->objectName(), QStringLiteral("kanbanNewTaskTitle"));
        QTest::keyClick(&ui.window, Qt::Key_X);
        QTest::keyClick(&ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.model.done()->rowCount(), 1);
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.source(), original);
    }
    void realDragIntoEmptyColumnHasFeedbackAndOneUndo()
    {
        Board ui;
        QVERIFY2(ui.root, qPrintable(ui.warnings.join("\n")));
        QCOMPARE(ui.model.done()->rowCount(), 0);
        const auto original = ui.model.source();
        const auto titleWidth = ui.item("kanban-title-a")->width();
        QVERIFY(ui.start("a"));
        QVERIFY(ui.dragging());
        auto ghost = ui.item("dragGhost");
        QVERIFY(ghost);
        QVERIFY(ghost->isVisible());
        QCOMPARE(ui.model.source(), original);
        const auto target = ui.center("drop-done");
        ui.moveTo(target);
        auto drop = ui.item("drop-done");
        QVERIFY(drop);
        QTRY_VERIFY(drop->property("containsDrag").toBool());
        auto marker = ui.item("drop-placeholder-done");
        QVERIFY(marker);
        QTRY_VERIFY(marker->isVisible());
        QCOMPARE(marker->property("color").value<QColor>().alpha(), 0);
        // The held card wraps its title exactly like the card it stands for.
        QCOMPARE(ui.item("dragGhostTitle")->width(), titleWidth);
        QCOMPARE(ui.model.revision(), 0);
        QVERIFY(ghost->x() >= 0);
        QVERIFY(ghost->y() >= 0);
        QVERIFY(ghost->x() + ghost->width() <= ghost->parentItem()->width());
        QVERIFY(ghost->y() + ghost->height() <= ghost->parentItem()->height());
        ui.capture("kanban-held");
        ui.release(target);
        QTRY_COMPARE(ui.model.task("a")["status"].toString(), "done");
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY(!ui.dragging());
        QVERIFY(!ghost->isVisible());
        QCOMPARE(markdownOutsideMetadata(ui.model.source()), markdownOutsideMetadata(original));
        QCOMPARE(ui.model.idAt(0), "a");
        QCOMPARE(ui.model.idAt(1), "b");
        QTest::qWait(200);
        ui.capture("kanban-moved");
        QVERIFY(ui.model.undo());
        QCOMPARE(ui.model.task("a")["status"].toString(), "todo");
        QVERIFY(!ui.model.canUndo());
        QVERIFY(ui.model.redo());
        QCOMPARE(ui.model.task("a")["status"].toString(), "done");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void sequentialSameColumnOutsideAndEscapeGestures()
    {
        Board ui;
        QVERIFY(ui.root);
        for (const auto &status : {QStringLiteral("doing"), QStringLiteral("done")}) {
            QVERIFY(ui.start("a"));
            QVERIFY(ui.dragging());
            const auto target = ui.center("drop-" + status);
            ui.moveTo(target);
            ui.release(target);
            QTRY_COMPARE(ui.model.task("a")["status"].toString(), status);
            QTest::qWait(80);
        }
        QCOMPARE(ui.model.revision(), 2);
        const auto moved = ui.model.source();
        QVERIFY(ui.start("a"));
        const auto same = ui.center("drop-done");
        ui.moveTo(same);
        ui.release(same);
        QTest::qWait(30);
        QCOMPARE(ui.model.revision(), 2);
        QVERIFY(ui.start("a"));
        ui.moveTo({1, 1});
        ui.release({1, 1});
        QTest::qWait(30);
        QCOMPARE(ui.model.source(), moved);
        QVERIFY(!ui.dragging());
        QVERIFY(ui.start("a"));
        const auto target = ui.center("drop-todo");
        ui.moveTo(target);
        QTest::keyClick(&ui.window, Qt::Key_Escape);
        QVERIFY(!ui.dragging());
        ui.release(target);
        QTest::qWait(30);
        QCOMPARE(ui.model.source(), moved);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void revisionViewAndDocumentChangesCancelHeldGesture()
    {
        Board ui;
        QVERIFY(ui.root);
        QVERIFY(ui.start("a"));
        const auto target = ui.center("drop-done");
        ui.moveTo(target);
        QVERIFY(ui.model.setReviewed("b", false, 0));
        QVERIFY(!ui.dragging());
        ui.release(target);
        QTest::qWait(20);
        QCOMPARE(ui.model.task("a")["status"].toString(), "todo");
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY(ui.start("a"));
        ui.moveTo(target);
        ui.root->setProperty("activeTab", 0);
        QVERIFY(!ui.dragging());
        ui.release(target);
        ui.root->setProperty("activeTab", 1);
        QTest::qWait(30);
        PlanListModel replacement(std::make_shared<Session>(planCodec(), fixture()));
        QVERIFY(ui.start("a"));
        ui.moveTo(target);
        ui.root->setProperty("sourceModel", QVariant::fromValue(&replacement));
        QVERIFY(!ui.dragging());
        ui.release(target);
        QTest::qWait(30);
        QCOMPARE(replacement.revision(), 0);
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY(ui.start("a"));
        ui.moveTo(target);
        PlanListModel invalid(std::make_shared<Session>(planCodec(), "# Read only\n"));
        ui.root->setProperty("sourceModel", QVariant::fromValue(&invalid));
        QVERIFY(!ui.dragging());
        ui.release(target);
        QTest::qWait(30);
        QVERIFY(!ui.item("drop-done")->isEnabled());
        QCOMPARE(invalid.revision(), 0);
        ui.root->setProperty("sourceModel", QVariant::fromValue(&ui.model));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void acceptedDropStillAppliesWhenTheSameDocumentChangesTabs()
    {
        Board ui;
        QVERIFY(ui.root);
        auto layer = ui.item("kanbanDrag");
        QVERIFY(layer);
        auto move = layer->property("controller").value<KanbanMove *>();
        QVERIFY(move);
        const auto token = move->begin("a");
        QVERIFY(token > 0);
        QVERIFY(move->finish(token, "done"));
        QVERIFY(move->pending());
        ui.root->setProperty("activeTab", 0);
        QCOMPARE(ui.model.revision(), 0);
        QTRY_COMPARE(ui.model.task("a")["status"].toString(), "done");
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY(!move->pending());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void keyboardStatusControlRemainsUsable()
    {
        Board ui;
        QVERIFY(ui.root);
        auto combo = ui.item("kanban-status-a");
        QVERIFY(combo);
        auto *handle = ui.item("drag-handle-a");
        QVERIFY(handle);
        handle->forceActiveFocus(Qt::MouseFocusReason);
        QTRY_COMPARE(handle->opacity(), 0.0);
        QCOMPARE(combo->opacity(), 0.0);
        auto *title = ui.item("kanban-title-a");
        QVERIFY(title);
        title->forceActiveFocus(Qt::MouseFocusReason);
        handle->forceActiveFocus(Qt::TabFocusReason);
        QTRY_COMPARE(handle->opacity(), 1.0);
        QTest::keyClick(&ui.window, Qt::Key_Space);
        QTRY_VERIFY(combo->hasActiveFocus());
        QCOMPARE(combo->opacity(), 1.0);
        QTest::keyClick(&ui.window, Qt::Key_Down);
        QTRY_COMPARE(ui.model.task("a")["status"].toString(), "doing");
        QCOMPARE(ui.model.revision(), 1);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void dragGhostTitleIsLiteralText()
    {
        const QString title = "<img src=\"file:///foluma-no-such-image.png\">";
        Board ui(replaced(fixture(), "İlk iş", title.toStdString()));
        QVERIFY(ui.root);
        QVERIFY(ui.start("a"));
        auto label = ui.item("dragGhostTitle");
        QVERIFY(label);
        QCOMPARE(label->property("text").toString(), title);
        QCOMPARE(label->property("textFormat").toInt(), 0);
        QTest::keyClick(&ui.window, Qt::Key_Escape);
        ui.release({1, 1});
        QCOMPARE(ui.model.revision(), 0);
    }
    void acceptedMoveIsDeferredSingleCommandWithUndoSaveAndSourcePreservation_data()
    {
        QTest::addColumn<bool>("crlf");
        QTest::newRow("LF") << false;
        QTest::newRow("CRLF") << true;
    }
    void acceptedMoveIsDeferredSingleCommandWithUndoSaveAndSourcePreservation()
    {
        QFETCH(bool, crlf);
        const auto original = crlf ? QString::fromStdString(fixture()).replace("\n", "\r\n").toStdString() : fixture();
        auto session = std::make_shared<Session>(planCodec(), original);
        PlanListModel model(session);
        KanbanMove move;
        move.setSourceModel(&model);
        const auto token = move.begin("a");
        QVERIFY(token > 0);
        QVERIFY(move.active());
        QVERIFY(move.canDrop(token, "done"));
        QCOMPARE(session->state().source, original);
        QCOMPARE(session->revision(), 0);
        QVERIFY(move.finish(token, "done"));
        QVERIFY(!move.active());
        QVERIFY(move.pending());
        QVERIFY(!move.begin("b"));
        QCOMPARE(model.task("a")["status"].toString(), "todo");
        QTRY_COMPARE(model.task("a")["status"].toString(), "done");
        QVERIFY(!move.pending());
        QCOMPARE(session->revision(), 1);
        QCOMPARE(model.idAt(0), "a");
        QCOMPARE(model.idAt(1), "b");
        QCOMPARE(markdownOutsideMetadata(model.source()), markdownOutsideMetadata(QString::fromStdString(original)));
        const auto moved = session->state().source;
        QVERIFY(model.undo());
        QCOMPARE(session->state().source, original);
        QVERIFY(!model.canUndo());
        QVERIFY(model.redo());
        QCOMPARE(session->state().source, moved);
        QTemporaryDir dir;
        const auto path = dir.filePath("moved.md");
        const auto snapshot = session->snapshot();
        LocalStore::save(path, QByteArray::fromStdString(snapshot.source), {});
        session->markSaved(snapshot);
        QVERIFY(!model.dirty());
        const auto loaded = LocalStore::load(path);
        Session reopened(planCodec(), loaded.source.toStdString());
        QCOMPARE(plan(reopened.state()).tasks[0].status, "done");
        QCOMPARE(reopened.state().source, moved);
    }
    void sameColumnInvalidTargetAndCancelAreNoOps()
    {
        auto session = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(session);
        KanbanMove move;
        move.setSourceModel(&model);
        QVERIFY(!move.begin("missing"));
        const auto token = move.begin("a");
        QVERIFY(token > 0);
        QVERIFY(!move.canDrop(token, "blocked"));
        QVERIFY(!move.canDrop(token + 1, "done"));
        QVERIFY(move.finish(token, "todo"));
        QVERIFY(!move.active());
        QVERIFY(!move.pending());
        auto next = move.begin("a");
        QVERIFY(next > 0);
        move.cancel(next, "cancel");
        QVERIFY(!move.finish(next, "done"));
        next = move.begin("a");
        QVERIFY(!move.finish(next, "blocked"));
        QCoreApplication::processEvents();
        QCOMPARE(session->revision(), 0);
        QCOMPARE(session->state().source, fixture());
        QVERIFY(!model.canUndo());
        QVERIFY(!model.dirty());
    }
    void changedRevisionCancelsBothActiveAndPendingMove()
    {
        auto session = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(session);
        KanbanMove move;
        move.setSourceModel(&model);
        auto token = move.begin("a");
        QVERIFY(model.setReviewed("b", false, 0));
        QVERIFY(!move.active());
        QVERIFY(!move.finish(token, "done"));
        token = move.begin("a");
        QVERIFY(move.finish(token, "done"));
        QVERIFY(model.setReviewed("b", true, 1));
        QCoreApplication::processEvents();
        QCOMPARE(model.task("a")["status"].toString(), "todo");
        QCOMPARE(model.revision(), 2);
        QVERIFY(!move.pending());
    }
    void replacementDestructionAndOldTokensCannotAffectAnotherDocument()
    {
        auto session = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel first(session), second(std::make_shared<Session>(planCodec(), fixture()));
        KanbanMove move;
        move.setSourceModel(&first);
        const auto old = move.begin("a");
        QVERIFY(move.finish(old, "done"));
        move.setSourceModel(&second);
        QCoreApplication::processEvents();
        QCOMPARE(second.revision(), 0);
        QCOMPARE(first.revision(), 0);
        const auto next = move.begin("b");
        QVERIFY(next > 0);
        move.cancel(old, "old token");
        QVERIFY(move.active());
        move.cancel(next, "cancel");
        auto temporary = std::make_unique<PlanListModel>(std::make_shared<Session>(planCodec(), fixture()));
        move.setSourceModel(temporary.get());
        const auto token = move.begin("a");
        QVERIFY(move.finish(token, "done"));
        temporary.reset();
        QCoreApplication::processEvents();
        QVERIFY(!move.sourceModel());
        QVERIFY(!move.active());
        QVERIFY(!move.pending());
        move.setSourceModel(&first);
        auto transient = std::make_unique<KanbanMove>();
        transient->setSourceModel(&first);
        QVERIFY(transient->finish(transient->begin("a"), "done"));
        transient.reset();
        QCoreApplication::processEvents();
        QCOMPARE(first.revision(), 0);
    }
    void controllerCanBeDestroyedByTheAppliedModelNotification()
    {
        PlanListModel model(std::make_shared<Session>(planCodec(), fixture()));
        auto move = std::make_unique<KanbanMove>();
        move->setSourceModel(&model);
        connect(&model, &PlanListModel::sessionChanged, this, [&] { move.reset(); });
        QVERIFY(move->finish(move->begin("a"), "done"));
        QCoreApplication::processEvents();
        QVERIFY(!move);
        QCOMPARE(model.task("a")["status"].toString(), "done");
        QCOMPARE(model.revision(), 1);
    }
    void readOnlyAndInvalidDocumentsRejectMoves()
    {
        for (const auto &source : {std::string("# Ordinary Markdown\n"),
                                   replaced(fixture(), "\"schemaVersion\":1", "\"schemaVersion\":2")}) {
            PlanListModel model(std::make_shared<Session>(planCodec(), source));
            KanbanMove move;
            move.setSourceModel(&model);
            QVERIFY(!model.editable());
            QVERIFY(!move.begin("a"));
            QVERIFY(!move.canDrop(move.token(), "done"));
            QCOMPARE(model.source(), QString::fromStdString(source));
        }
    }
    void noteDraftsAndSequentialMovesKeepExistingCommandSemantics()
    {
        auto session = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(session);
        KanbanMove move;
        move.setSourceModel(&model);
        model.setNoteDraft("a", "draft 🧪");
        QVERIFY(move.finish(move.begin("a"), "doing"));
        QTRY_COMPARE(model.revision(), 1);
        QCOMPARE(model.task("a")["draftNote"].toString(), "draft 🧪");
        QVERIFY(model.hasDrafts());
        QVERIFY(move.finish(move.begin("a"), "done"));
        QTRY_COMPARE(model.revision(), 2);
        QCOMPARE(model.task("a")["draftNote"].toString(), "draft 🧪");
        QVERIFY(model.applyNote("a", 2));
        QCOMPARE(model.revision(), 3);
        QVERIFY(model.undo());
        QCOMPARE(model.task("a")["status"].toString(), "done");
        QVERIFY(model.undo());
        QCOMPARE(model.task("a")["status"].toString(), "doing");
        QVERIFY(model.undo());
        QCOMPARE(model.task("a")["status"].toString(), "todo");
        QVERIFY(!model.canUndo());
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    KanbanTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "kanban_tests.moc"
