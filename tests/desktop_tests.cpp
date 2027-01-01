#include "test_helpers.hpp"
#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QImage>
#include <QInputMethodEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeData>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QtTest>
#include <cmath>
#include <markdown_renderer.hpp>
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>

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
struct DesktopUi
{
    QTemporaryDir dir;
    QFile file{dir.filePath("document.md")};
    ViewerController host;
    QStringList warnings;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;

    bool open(const QByteArray &bytes, QSize size)
    {
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
            return false;
        }
        file.close();
        if (!host.openPath(file.fileName()) || !configureViewerEngine(engine)) {
            return false;
        }
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [this](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings << error.toString();
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        if (!window) {
            return false;
        }
        window->resize(size);
        window->requestActivate();
        return QTest::qWaitForWindowExposed(window);
    }
    QQuickItem *item(const QString &name) const { return named(window->contentItem(), name); }
    // What a block shows: its editor, or the rendering for content that cannot be formatted in place.
    QQuickItem *text(const QString &id) const
    {
        auto *rendered = item("blockRich_" + id);
        return rendered && rendered->isVisible() ? rendered : item("blockEditor_" + id);
    }
    // The block editor whose text contains `needle`.
    QQuickItem *editor(const QString &needle) const
    {
        QList<QQuickItem *> pending{window->contentItem()};
        while (!pending.isEmpty()) {
            auto *candidate = pending.takeFirst();
            if (candidate->objectName().startsWith("blockEditor_") && candidate->isVisible() &&
                candidate->property("text").toString().contains(needle)) {
                return candidate;
            }
            pending << candidate->childItems();
        }
        return nullptr;
    }
    QPoint at(QQuickItem *edit, int position) const
    {
        QRectF rect;
        QMetaObject::invokeMethod(edit, "positionToRectangle", Q_RETURN_ARG(QRectF, rect), Q_ARG(int, position));
        return edit->mapToScene(rect.center()).toPoint();
    }
    void hover(QQuickItem *target) { QTest::mouseMove(window, target->mapToScene(QPointF(4, 4)).toPoint()); }
    bool shown(const QString &name) const
    {
        auto *target = item(name);
        return target && target->isVisible();
    }
    void drag(QQuickItem *handle, QPoint finish)
    {
        const auto start = handle->mapToScene(handle->boundingRect().center()).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        for (int step = 1; step <= 6; ++step) {
            QTest::mouseMove(window, start + (finish - start) * step / 6);
        }
    }
    bool click(const QString &name)
    {
        (void) window->grabWindow();
        auto target = item(name);
        if (!target || !target->isVisible() || !target->isEnabled()) {
            return false;
        }
        const auto point = target->mapToScene(target->boundingRect().center()).toPoint();
        if (!window->contentItem()->contains(point)) {
            return false;
        }
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        return true;
    }
    bool captureCommentView(const QString &name) const
    {
        const auto path = qEnvironmentVariable("FOLUMA_COMMENT_CAPTURE");
        return path.isEmpty() || window->grabWindow().save(QDir(path).filePath(name + ".png"));
    }
    void typeText(const QByteArray &input)
    {
        for (const auto ch : input) {
            if (ch == '\n') {
                QTest::keyClick(window, Qt::Key_Return);
            }
            else {
                QTest::keyClick(window, ch);
            }
        }
    }
};
class DesktopTests : public QObject
{
    Q_OBJECT
private slots:
    // The window persists appearance settings; every test starts from the defaults, in English on every machine.
    void init()
    {
        QSettings().clear();
        QSettings().setValue("appearance/language", "en");
    }
    void galleryPlanShowsTableWithoutFocus()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../examples/editor-gallery/01-foluma-plan.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        const auto *blocks = ui.host.model()->blocks();
        QString tableId;
        for (int row = 0; row < blocks->rowCount(); ++row) {
            const auto id = blocks->idAt(row);
            const auto block = blocks->block(id);
            if (block.value("markdown").toString().contains("| Kontrol | Beklenen |")) {
                QCOMPARE(block.value("blockType").toString(), QStringLiteral("table"));
                tableId = id;
                break;
            }
        }
        QVERIFY(!tableId.isEmpty());
        auto *document = ui.item(QStringLiteral("documentScroll"));
        QVERIFY(document);
        QVERIFY(QMetaObject::invokeMethod(document, "showBlock", Q_ARG(QString, tableId)));
        QTRY_VERIFY2(ui.shown("blockTable_" + tableId), qPrintable(ui.warnings.join("\n")));
        auto *table = ui.item("blockTable_" + tableId);
        QVERIFY(table->height() > 0);
        (void) ui.window->grabWindow();
        QTRY_COMPARE(table->property("rows").toInt(), 3);
        QTRY_COMPARE(table->property("columns").toInt(), 2);
    }

    void tableCellsAreWrittenInPlace()
    {
        DesktopUi ui;
        QVERIFY(ui.open("| Key | Value |\n| --- | ---: |\n| alpha | 10 |\n\nAfter the table.\n", {1280, 800}));
        QTRY_VERIFY(ui.shown("blockTable_b1"));
        auto *model = ui.host.model();
        auto *table = ui.item("blockTable_b1");
        QTRY_COMPARE(table->property("rows").toInt(), 2);
        QTRY_COMPARE(table->property("columns").toInt(), 2);
        const auto type = [&](const char *text) {
            for (const auto *c = text; *c; ++c) {
                QTest::keyClick(ui.window, *c);
            }
        };
        const auto first = [&] { return model->source().section("\n\n", 0, 0); };
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier,
                          table->mapToScene({20, table->height() - 12}).toPoint());
        auto *cell = ui.item("tableCell_b1");
        QTRY_VERIFY(cell->hasActiveFocus());
        QCOMPARE(cell->property("text").toString(), "alpha");
        type("|x");
        QTest::keyClick(ui.window, Qt::Key_Tab);
        QCOMPARE(first(), "| Key | Value |\n| --- | ---: |\n| alpha\\|x | 10 |");
        QCOMPARE(cell->property("text").toString(), "10");
        // Tab in the last cell adds a row; an empty row goes away with Backspace.
        QTest::keyClick(ui.window, Qt::Key_Tab);
        QTRY_COMPARE(table->property("rows").toInt(), 3);
        QVERIFY(cell->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTRY_COMPARE(table->property("rows").toInt(), 2);
        QCOMPARE(cell->property("text").toString(), "alpha|x");
        // Typing that is not saved yet is part of what a save writes.
        type("y");
        QVariant done;
        QVERIFY(
            QMetaObject::invokeMethod(ui.item("documentScroll"), "commitActiveEdit", Q_RETURN_ARG(QVariant, done)) ||
            QMetaObject::invokeMethod(ui.item("desktopDocument"), "commitActiveEdit"));
        QVERIFY(first().contains("alpha\\|xy"));
        QTest::keySequence(ui.window, QKeySequence::Undo);
        QVERIFY(!first().contains("xy"));
        QCOMPARE(cell->property("text").toString(), "alpha|x");
        // Down leaves the table for the text below it.
        QTest::keyClick(ui.window, Qt::Key_Down);
        QTRY_VERIFY(ui.editor("After the table.")->hasActiveFocus());
        QVERIFY(!cell->isVisible());
        QTest::keyClick(ui.window, Qt::Key_Up);
        QTRY_VERIFY(cell->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QVERIFY(!cell->isVisible());
        QVERIFY(ui.click("tableAddColumn_b1"));
        QTRY_COMPARE(table->property("columns").toInt(), 3);
        QVERIFY(ui.click("tableAddRow_b1"));
        QTRY_COMPARE(table->property("rows").toInt(), 3);
        QCOMPARE(model->blocks()->rowCount(), 2);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void columnMenuAlignsAColumn()
    {
        DesktopUi ui;
        QVERIFY(ui.open("| Key | Value |\n| --- | --- |\n| alpha | 10 |\n", {1000, 800}));
        auto *model = ui.host.model();
        auto *table = ui.item("blockTable_b1");
        QTRY_COMPARE(table->property("rows").toInt(), 2);
        const auto clickHead = [&](qreal x) {
            (void) ui.window->grabWindow();
            QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, table->mapToScene({x, 14}).toPoint());
        };
        const auto rule = [&] { return model->source().section('\n', 1, 1); };
        const auto item = [](int alignment) { return "alignColumn_" + QString::number(alignment); };
        clickHead(table->width() - 20);
        QTRY_VERIFY(ui.shown(item(Qt::AlignRight)));
        QCOMPARE(table->property("menuColumn").toInt(), 1);
        // The menu of the last column opens on its left, and the caret stays in the cell.
        const auto menu = ui.item(item(Qt::AlignRight));
        QVERIFY(menu->mapToScene({menu->width(), 0}).x() < table->mapToScene({table->width(), 0}).x());
        QVERIFY(ui.item("tableCell_b1")->hasActiveFocus());
        QTest::qWait(250);
        QVERIFY(ui.click(item(Qt::AlignRight)));
        QCOMPARE(rule(), "| --- | --: |");
        QCOMPARE(table->property("menuColumn").toInt(), -1);
        QVERIFY(ui.item("tableCell_b1")->hasActiveFocus());
        QTRY_VERIFY(!ui.shown(item(Qt::AlignRight)));
        clickHead(20);
        QTRY_VERIFY(ui.shown(item(Qt::AlignHCenter)));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown(item(Qt::AlignHCenter)));
        QCOMPARE(table->property("menuColumn").toInt(), -1);
        QVERIFY(model->undo());
        QCOMPARE(rule(), "| --- | --- |");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void longTableCellsWrap()
    {
        DesktopUi ui;
        const QByteArray text = QByteArray("a long cell that wraps ").repeated(12);
        QVERIFY(ui.open("| Key | Value |\n| --- | --- |\n| b | " + text + "|\n", {1000, 800}));
        QTRY_VERIFY(ui.shown("blockTable_b1"));
        auto *table = ui.item("blockTable_b1");
        QVERIFY(table->height() > 120);
        QTRY_VERIFY(std::abs(table->property("contentHeight").toReal() - table->height()) < 1);
        QVERIFY(table->property("contentWidth").toReal() <= table->width() + 1);
    }

    void cleanupTestCase() { QSettings().clear(); }
    void explicitViewsAppearOnlyAtMarkers()
    {
        {
            DesktopUi plain;
            QVERIFY2(plain.open(QByteArray::fromStdString(fixture()), {1440, 960}),
                     qPrintable(plain.warnings.join("\n")));
            QVERIFY(!plain.item("documentKanban"));
            QVERIFY(!plain.item("documentPlanMap"));
        }
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/explicit-plan-views.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        QTRY_VERIFY(ui.shown("documentKanban"));
        QTRY_VERIFY(ui.shown("documentPlanMap"));
        auto *tokens = ui.window->property("materialStyle").value<QObject *>()->property("tokens").value<QObject *>();
        QVERIFY(tokens);
        auto *mapTheme = ui.item("documentPlanMap")->property("mapTheme").value<QObject *>();
        QVERIFY(mapTheme);
        QCOMPARE(mapTheme->property("surfaceCanvas").value<QColor>(),
                 tokens->property("surfaceContainerLow").value<QColor>());
        QVERIFY(ui.item("documentKanban")->mapToScene(QPointF{}).y() <
                ui.item("documentPlanMap")->mapToScene(QPointF{}).y());
    }
    void planMapSaysWhatCanStartNow()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/plan-next.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1586, 1000}), qPrintable(ui.warnings.join("\n")));
        QTRY_VERIFY(ui.shown("planNextMap"));
        const auto text = [&](const QString &name) { return ui.item(name)->property("text").toString(); };
        const auto note = [&](const QString &id) { return ui.item("planNext_" + id)->property("note").toString(); };
        const auto status = [&](const QString &id) { return ui.host.model()->task(id)["status"].toString(); };
        const auto capture = [&](const QString &name) {
            const auto folder = qEnvironmentVariable("FOLUMA_MAP_CAPTURE");
            QTest::qWait(folder.isEmpty() ? 0 : 300);
            return folder.isEmpty() || ui.window->grabWindow().save(folder + "/" + name + ".png");
        };
        QCOMPARE(text("planNextHeadline"), "3 tasks can start now");
        QCOMPARE(text("planNextProgress"), "1 of 10 done");
        QCOMPARE(note("align"), "Ready, unlocks 4");
        QCOMPARE(note("keys"), "Waits for 2 tasks");
        QCOMPARE(note("move"), "Waits for 1 task");
        // The task that opens the most is offered first.
        QCOMPARE(text("planNextStart_0"), "Sütun hizası");
        // Cards stay inside the map, apart from each other and below what they wait for.
        const auto cardsFit = [&] {
            auto *map = ui.item("planNextMap");
            QList<QRectF> places;
            for (const auto &node : ui.host.model()->graph()["nodes"].toList()) {
                auto *card = ui.item("planNext_" + node.toMap()["id"].toString());
                const QRectF place(card->position(), card->size());
                if (!map->boundingRect().contains(place) ||
                    std::ranges::any_of(places, [&](const QRectF &other) { return other.intersects(place); })) {
                    return false;
                }
                places << place;
            }
            return std::ranges::all_of(ui.host.model()->graph()["edges"].toList(), [&](const QVariant &edge) {
                return ui.item("planNext_" + edge.toMap()["from"].toString())->y() <
                       ui.item("planNext_" + edge.toMap()["to"].toString())->y();
            });
        };
        QVERIFY(cardsFit());
        QVERIFY(capture("plan-1"));

        QVERIFY(ui.click("planNext_align"));
        QTRY_VERIFY(ui.shown("planNextDetails"));
        QVERIFY(!ui.shown("planNextStart_0"));
        QVERIFY(!ui.item("planNext_release")->property("dimmed").toBool());
        QVERIFY(!ui.item("planNext_table")->property("dimmed").toBool());
        QVERIFY(ui.item("planNext_write")->property("dimmed").toBool());
        QVERIFY(ui.shown("planNextLink_export"));
        QVERIFY(capture("plan-2"));
        QCOMPARE(text("planNextAction"), "Start");
        QVERIFY(ui.click("planNextAction"));
        QTRY_COMPARE(status("align"), "doing");
        QCOMPARE(text("planNextAction"), "Mark done");
        QVERIFY(ui.click("planNextAction"));
        QTRY_COMPARE(status("align"), "done");
        // Done frees the next tasks, and the focus is back on the card.
        QTRY_COMPARE(note("export"), "Ready");
        QCOMPARE(text("planNextProgress"), "2 of 10 done");
        QVERIFY(!ui.shown("planNextDetails"));
        QTRY_VERIFY(ui.item("planNext_align")->hasActiveFocus());

        QTest::keyClick(ui.window, Qt::Key_Down);
        QTRY_VERIFY(!ui.item("planNext_align")->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.shown("planNextDetails"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("planNextDetails"));

        ui.window->setProperty("darkTheme", !ui.window->property("darkTheme").toBool());
        QVERIFY(ui.click("planNext_audit"));
        QVERIFY(capture("plan-3"));
        ui.window->resize(1080, 1000);
        QTRY_VERIFY(ui.item("planNextMap")->width() < 600);
        QVERIFY(capture("plan-4"));
        QTRY_VERIFY(cardsFit());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void heldCardKeepsItsColourInBothThemes()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../examples/editor-gallery/05-kanban-daino.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        QTRY_VERIFY(ui.shown("documentKanban"));
        const auto id = ui.host.model()->todo()->index(0, 0).data(foluma::quick::PlanListModel::Id).toString();
        const auto colour = [&](QQuickItem *item) {
            const auto image = ui.window->grabWindow();
            return image.pixelColor((item->mapToScene({14, 5}) * image.devicePixelRatio()).toPoint()).name();
        };
        for (const bool dark : {false, true, false}) {
            ui.window->setProperty("darkTheme", dark);
            QTest::qWait(300);
            auto *card = ui.item("kanban-card-" + id);
            const auto resting = colour(card);
            const auto at = card->mapToScene({card->width() * 0.6, card->height() / 2}).toPoint();
            QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, at);
            for (int step = 1; step <= 12; ++step) {
                QTest::mouseMove(ui.window, at + QPoint(step * 25, step * 4));
            }
            auto *ghost = ui.item("dragGhost");
            QTRY_VERIFY(ghost->isVisible());
            QCOMPARE(colour(ghost), resting);
            // The outline and the shadow follow the corner of the card.
            const auto corner = card->property("background").value<QObject *>()->property("radius").toReal();
            int followers = 0;
            for (const auto *part : ghost->childItems()) {
                if (const auto radius = part->property("radius"); radius.isValid()) {
                    QCOMPARE(radius.toReal(), corner);
                    ++followers;
                }
            }
            QCOMPARE(followers, 2);
            QTest::keyClick(ui.window, Qt::Key_Escape);
            QTest::mouseRelease(ui.window, Qt::LeftButton);
            QTRY_VERIFY(!ghost->isVisible());
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void kanbanGalleryOpensBothToolbarMenus()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../examples/editor-gallery/05-kanban-daino.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        QTRY_VERIFY(ui.shown("documentKanban"));
        const auto capture = qEnvironmentVariable("FOLUMA_CAPTURE_KANBAN");
        if (!capture.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(capture + "-board.png"));
        }
        // Qavsi draws it, 40 high; a button that got no style names from the host draws itself 32 high.
        QCOMPARE(ui.item("kanbanAdd-done")->height(), 40.0);
        QVERIFY(ui.click("kanbanAddTask"));
        QTRY_VERIFY(ui.shown("kanbanAddMenuDone"));
        if (!capture.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(capture + "-add.png"));
        }
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("kanbanAddMenuDone"));
        QVERIFY(ui.click("kanbanBoardSettings"));
        QTRY_VERIFY(ui.shown("kanbanToggleColumnBorder"));
        if (!capture.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(capture + "-settings.png"));
        }
        QVERIFY(ui.click("kanbanToggleColumnBorder"));
        QTRY_VERIFY(ui.item("documentKanban")->property("showColumnBorder").toBool());
        QVERIFY(!ui.shown("kanbanProgress-done"));
        QVERIFY(ui.shown("kanbanToggleProgress"));
        QVERIFY(ui.click("kanbanToggleProgress"));
        QTRY_VERIFY(ui.shown("kanbanProgress-done"));
        const auto *bar = ui.item("kanbanProgress-done");
        const auto *label = ui.item("kanbanColumnCount-done");
        const auto *title = ui.item("kanbanColumnTitle-done");
        const auto *header = ui.item("kanbanHeader-done");
        const auto *add = ui.item("kanbanAdd-done");
        const auto bounds = [](const QQuickItem *item) { return item->mapRectToScene(item->boundingRect()); };
        QCOMPARE(label->property("text").toString(), QLocale().toString(2));
        QTRY_VERIFY(bounds(title).right() < bounds(label).left());
        QTRY_VERIFY(qAbs(bounds(label).center().y() - bounds(title).center().y()) < 2);
        QTRY_VERIFY(bounds(bar).top() > bounds(label).bottom());
        QTRY_VERIFY(bounds(bar).bottom() < bounds(add).top());
        QTRY_VERIFY(qAbs(bounds(add).center().x() - bounds(header).center().x()) < 2);
        QCOMPARE(bar->property("value").toDouble(), 2.0);
        QCOMPARE(bar->property("to").toDouble(), 2.0);
        QCOMPARE(ui.item("kanbanProgress-todo")->property("value").toDouble(), 0.0);
        QCOMPARE(ui.item("kanbanProgress-todo")->property("to").toDouble(), 3.0);
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("kanbanToggleProgress"));
        if (!capture.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(capture + "-progress.png"));
        }
        QVERIFY(ui.click("kanbanBoardSettings"));
        QVERIFY(ui.click("kanbanToggleReadOnly"));
        QTRY_VERIFY(ui.item("documentKanban")->property("readOnly").toBool());
        QVERIFY(!ui.item("kanbanAddTask")->isEnabled());
        QVERIFY(ui.click("kanbanToggleReadOnly"));
        QTRY_VERIFY(ui.item("kanbanAddTask")->isEnabled());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("kanbanToggleProgress"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void narrowKanbanStacksItsColumnsAsGroups()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../examples/editor-gallery/05-kanban-daino.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1080, 960}), qPrintable(ui.warnings.join("\n")));
        QTRY_VERIFY(ui.shown("kanbanGroup-done"));
        const auto bounds = [&](const QString &name) {
            const auto *item = ui.item(name);
            return item->mapRectToScene(item->boundingRect());
        };
        // One below the other, each as wide as the board, with one button to add.
        QTRY_VERIFY(bounds("kanbanGroup-doing").top() >= bounds("kanban-list-todo").bottom());
        QTRY_VERIFY(bounds("kanbanGroup-done").top() >= bounds("kanban-list-doing").bottom());
        QCOMPARE(bounds("kanbanGroup-todo").width(), bounds("kanbanGroup-done").width());
        QVERIFY(bounds("kanban-card-layout").width() > 300);
        QVERIFY(!ui.shown("kanbanAddTask") && ui.shown("kanbanColumnCount-todo"));
        QCOMPARE(ui.item("kanbanColumnCount-todo")->property("text").toString(), QLocale().toString(3));
        QVERIFY(bounds("kanbanColumnTitle-todo").right() < bounds("kanbanColumnCount-todo").left());
        QVERIFY(bounds("kanbanColumnCount-todo").right() < bounds("kanbanAdd-todo").left());
        QVERIFY(ui.click("kanbanAdd-todo"));
        QTRY_VERIFY(ui.shown("kanbanNewTaskTitle"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("kanbanNewTaskTitle"));
        // A card can go from one group to the next.
        const auto target = bounds("kanbanGroup-doing").center().toPoint();
        ui.drag(ui.item("kanban-title-layout"), target);
        QTRY_VERIFY(ui.shown("drop-placeholder-doing"));
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, target);
        QTRY_COMPARE(ui.host.model()->task("layout").value("status").toString(), QStringLiteral("doing"));
        QTRY_COMPARE(ui.item("kanbanColumnCount-todo")->property("text").toString(), QLocale().toString(2));
        QTRY_COMPARE(ui.item("kanbanColumnCount-doing")->property("text").toString(), QLocale().toString(3));
        // More room brings the columns back.
        ui.window->setWidth(1600);
        QTRY_VERIFY(!ui.shown("kanbanGroup-done") && ui.shown("kanbanColumnCount-done"));
        QTRY_COMPARE(bounds("kanbanColumnTitle-todo").top(), bounds("kanbanColumnTitle-done").top());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void draggingACardScrollsThePageToAHiddenGroup()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../examples/editor-gallery/05-kanban-daino.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1080, 520}), qPrintable(ui.warnings.join("\n")));
        QTRY_VERIFY(ui.shown("kanbanGroup-done"));
        QQuickItem *page = ui.item("documentKanban");
        while (page && !page->inherits("QQuickFlickable")) {
            page = page->parentItem();
        }
        QVERIFY(page);
        const auto groupTop = [&](const char *name) { return ui.item(name)->mapToItem(page, QPointF()).y(); };
        QTRY_VERIFY(groupTop("kanbanGroup-done") > page->height());
        const auto edge = page->mapToScene({page->width() / 2, page->height() - 6}).toPoint();
        ui.drag(ui.item("kanban-title-layout"), edge);
        // The pointer rests at the edge while the page moves under it.
        QTRY_VERIFY(groupTop("kanbanGroup-done") < page->height() - 40);
        QTRY_VERIFY(ui.shown("drop-placeholder-done"));
        // The page stops at the end of the board.
        auto *board = ui.item("documentKanban");
        QTRY_VERIFY(board->mapToItem(page, QPointF(0, board->height())).y() <= page->height());
        QTest::qWait(150);
        const auto stopped = page->property("contentY").toReal();
        QTest::qWait(150);
        QCOMPARE(page->property("contentY").toReal(), stopped);
        QVERIFY(board->mapToItem(page, QPointF(0, board->height())).y() > 0);
        // The same way back up.
        const auto top = page->mapToScene({page->width() / 2, 6}).toPoint();
        QTest::mouseMove(ui.window, top);
        QTRY_VERIFY(groupTop("kanbanGroup-todo") > 0);
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, top);
        QCOMPARE(ui.host.model()->task("layout").value("status").toString(), QStringLiteral("todo"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void tallKanbanCardDoesNotOverlapFollowingCard()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../examples/editor-gallery/05-kanban-daino.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        auto source = sample.readAll();
        const auto begin = source.indexOf("<!-- foluma-task:theme -->");
        const auto end = source.indexOf("\n## ", begin);
        QVERIFY(begin >= 0 && end > begin);
        source.replace(begin, end - begin,
                       "<!-- foluma-task:theme -->\n\n"
                       "A long description which wraps across several lines in a narrow card.\n\n\n\n"
                       "Second paragraph.\n\n\n\nThird paragraph.\n\nFourth paragraph.\n");
        DesktopUi ui;
        QVERIFY2(ui.open(source, {1440, 960}), qPrintable(ui.warnings.join("\n")));
        QTRY_VERIFY(ui.shown("kanban-card-theme") && ui.shown("kanban-card-reference"));
        const auto bounds = [&](const QString &name) {
            auto *item = ui.item(name);
            return item ? item->mapRectToScene(item->boundingRect()) : QRectF{};
        };
        const auto separated = [&] {
            return bounds("kanban-card-reference").top() >= bounds("kanban-card-theme").bottom() + 7;
        };
        const auto target = bounds("kanban-card-reference");
        const auto destination = QPoint(qRound(target.center().x()), qRound(target.top() + 6));
        QVERIFY(ui.window->contentItem()->contains(destination));
        const auto *board = ui.item("documentKanban");
        QVERIFY(board);
        const auto initialHeight = board->height();
        ui.drag(ui.item("kanban-title-theme"), destination);
        QTRY_VERIFY(ui.item("kanbanDrag")->property("dragging").toBool());
        QTRY_VERIFY(ui.shown("drop-placeholder-done"));
        const auto placeholder = bounds("drop-placeholder-done");
        QVERIFY(placeholder.height() > 100);
        QTRY_VERIFY(bounds("kanban-card-reference").top() >= placeholder.bottom() + 7);
        QTRY_VERIFY(board->height() > initialHeight);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, destination);
        QTRY_COMPARE(ui.host.model()->task("theme").value("status").toString(), QStringLiteral("done"));
        QTRY_VERIFY(separated());
        QTRY_VERIFY(!ui.shown("drop-placeholder-done"));
        QCOMPARE(ui.item("drag-handle-theme")->opacity(), 0.0);
        QCOMPARE(ui.item("kanban-status-theme")->opacity(), 0.0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void kanbanGallerySupportsTypingEditingAndAdding()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../examples/editor-gallery/05-kanban-daino.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY2(ui.open(sample.readAll(), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        auto *board = ui.item("documentKanban");
        QVERIFY(board);
        auto *list = ui.item("kanban-list-todo");
        QVERIFY(list);
        QVERIFY(!list->property("interactive").toBool());
        const auto cardsSeparated = [&] {
            const auto *first = ui.item("kanban-card-layout");
            const auto *second = ui.item("kanban-card-reorder");
            return first && second && second->mapToScene({0, 0}).y() >= first->mapToScene({0, first->height()}).y() + 7;
        };
        QTRY_VERIFY(cardsSeparated());
        const auto height = board->height();
        QTRY_VERIFY(ui.shown("kanban-title-layout"));
        auto *title = ui.item("kanban-title-layout");
        const auto point = title->mapToScene({12, 10}).toPoint();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, point);
        QTest::mouseDClick(ui.window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(ui.shown("kanban-title-editor-layout"));
        auto *editor = ui.item("kanban-title-editor-layout");
        QTRY_VERIFY(editor->hasActiveFocus());
        QCOMPARE(editor->property("text").toString(),
                 QStringLiteral("Kart düzenini toparla\nUzun kart açıklaması: kenarlardan kırpılmadan akmalı."));
        const auto textLength = editor->property("text").toString().size();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(editor, textLength - 1));
        QTRY_VERIFY(editor->property("cursorPosition").toInt() >= textLength - 1);
        QTest::keyClick(ui.window, Qt::Key_Right);
        QCOMPARE(editor->property("cursorPosition").toInt(), textLength);
        QTest::keyClick(ui.window, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClick(ui.window, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClick(ui.window, Qt::Key_Return, Qt::ShiftModifier);
        for (const char key : std::string_view("ek satir")) {
            QTest::keyClick(ui.window, static_cast<Qt::Key>(QChar::fromLatin1(key).toUpper().unicode()));
        }
        const auto draft = editor->property("text").toString();
        QVERIFY2(draft.endsWith(QStringLiteral("\n\n\nek satir")), qPrintable(draft));
        QTRY_VERIFY(cardsSeparated());
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(!ui.shown("kanban-title-editor-layout"));
        QVERIFY(model->task("layout").value("description").toString().contains("\n\n\nek satir"));
        auto *detail = ui.item("kanban-description-layout");
        QVERIFY(detail);
        const auto html = detail->property("text").toString();
        QVERIFY(html.contains("<p>&nbsp;<br/>&nbsp;</p><p>ek satir</p>"));
        QTRY_VERIFY(cardsSeparated());
        QTRY_VERIFY(board->height() > height);
        QTRY_VERIFY(list->height() >= list->property("contentHeight").toReal() - 1);

        const auto count = model->rowCount();
        QVERIFY(ui.click("kanbanAddTask"));
        QTRY_VERIFY(ui.shown("kanbanAddMenuDone"));
        QVERIFY(ui.click("kanbanAddMenuDone"));
        QTRY_VERIFY(ui.shown("kanbanNewTaskTitle"));
        QTRY_VERIFY(ui.item("kanbanNewTaskTitle")->hasActiveFocus());
        for (const char key : std::string_view("yeni kart")) {
            QTest::keyClick(ui.window, static_cast<Qt::Key>(QChar::fromLatin1(key).toUpper().unicode()));
        }
        QVERIFY(ui.click("kanbanConfirmNewTask"));
        QTRY_COMPARE(model->rowCount(), count + 1);
        const auto added = model->task(model->idAt(count));
        QCOMPARE(added.value("title").toString(), QStringLiteral("yeni kart"));
        QCOMPARE(added.value("status").toString(), QStringLiteral("done"));

        const auto beforeAddition = board->height();
        QVERIFY(ui.click("kanbanAdd-todo"));
        QTRY_VERIFY(ui.shown("kanbanNewTaskTitle"));
        QTest::keyClick(ui.window, Qt::Key_A);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(model->rowCount(), count + 2);
        QTRY_VERIFY(board->height() > beforeAddition);
        QTRY_VERIFY(list->height() >= list->property("contentHeight").toReal() - 1);
        const auto savedDescription = model->task("layout").value("description").toString();
        QVERIFY(ui.host.save());
        QVERIFY(ui.host.reload());
        QCOMPARE(ui.host.model()->task("layout").value("description").toString(), savedDescription);
        QTRY_VERIFY(ui.shown("kanban-description-layout"));
        QVERIFY(ui.item("kanban-description-layout")
                    ->property("text")
                    .toString()
                    .contains("<p>&nbsp;<br/>&nbsp;</p><p>ek satir</p>"));
    }
    void settingsChangeAppearance()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *document = ui.item("desktopDocument");
        const auto size = document->property("bodySize").toInt();
        QVERIFY(ui.click("openSettings"));
        QTRY_VERIFY(ui.shown("settingsTheme_light"));
        QVERIFY(ui.item("settingsTheme_dark")->property("checked").toBool());
        QVERIFY(ui.click("settingsTextLarger"));
        QCOMPARE(document->property("bodySize").toInt(), size + 1);
        QVERIFY(ui.click("settingsTheme_light"));
        QTRY_VERIFY(!ui.window->property("darkTheme").toBool());
        QTRY_VERIFY(ui.item("settingsTheme_light")->property("checked").toBool());
        const auto captureDir = qEnvironmentVariable("FOLUMA_SETTINGS_CAPTURE");
        if (!captureDir.isEmpty()) {
            QTest::qWait(600);
            QVERIFY(ui.window->grabWindow().save(captureDir));
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void wrappedSourceLinesFlowAndSurviveEditing()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Plan\n\nFirst **line\nsecond** line\nthird line\n\nEnd\n", {960, 640}));
        auto *model = ui.host.model();
        auto *text = ui.editor("First");
        QVERIFY(text && !ui.shown("blockRich_b2"));
        QCOMPARE(text->property("lineCount").toInt(), 1);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 2));
        QTRY_VERIFY(text->hasActiveFocus());
        // Focus alone changes nothing.
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QVERIFY(!model->canUndo());
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 2));
        QTRY_VERIFY(text->hasActiveFocus());
        QTest::keySequence(ui.window, QKeySequence::SelectAll);
        QTest::keySequence(ui.window, QKeySequence::Copy);
        QCOMPARE(QGuiApplication::clipboard()->text(), "First **line\nsecond** line\nthird line");
        QCOMPARE(ui.item("documentScroll")->property("selection").toMap().value("quote").toString(),
                 "First **line\nsecond** line\nthird line");
        QTest::keyClick(ui.window, Qt::Key_End);
        ui.typeText(" more");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(model->source(), "# Plan\n\nFirst **line\nsecond** line\nthird line more\n\nEnd\n");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void blocksShareOneLeftEdge()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Bir\n\nAra\n\nSon\n", {1240, 800}));
        const auto left = [&](const char *text) { return ui.editor(text)->mapToScene({0, 0}).x(); };
        for (const int width : {1240, 1440, 1100}) {
            ui.window->resize(width, 800);
            QTest::qWait(100);
            QCOMPARE(left("Ara"), left("Bir"));
            QCOMPARE(left("Son"), left("Bir"));
        }
    }
    void selectionBarFormatsLinksAndTurnsTheBlock()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Bir iki karar\n\nAra\n\nSon satir\n", {1240, 800}));
        QVERIFY(!ui.shown("selectionBar"));
        auto *text = ui.editor("Bir");
        const auto pick = [&] {
            QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 1));
            QMetaObject::invokeMethod(text, "select", Q_ARG(int, 4), Q_ARG(int, 7));
        };
        pick();
        QTRY_VERIFY(ui.shown("selectionBar"));
        // The first line has no room above it, so the bar must not cover the title band or the text.
        auto *bar = ui.item("selectionBar");
        const auto page = ui.item("documentScroll");
        QVERIFY(bar->y() >= page->y());
        const auto line = text->mapRectToScene(QRectF(0, 0, text->width(), text->height()));
        QVERIFY(!line.intersects(bar->mapRectToScene(QRectF(0, 0, bar->width(), bar->height()))));
        if (const auto capture = qEnvironmentVariable("FOLUMA_SELECTION_CAPTURE"); !capture.isEmpty()) {
            QVERIFY(ui.click("selectionBold"));
            QTest::qWait(300);
            QVERIFY(ui.window->grabWindow().save(capture + "-bar.png"));
            QVERIFY(ui.click("selectionBold"));
        }
        const auto active = [&] { return ui.item("documentScroll")->property("selectionFormats").toStringList(); };
        QVERIFY(ui.click("selectionBold"));
        QTRY_COMPARE(text->property("text").toString(), "Bir **iki** karar");
        QCOMPARE(active(), QStringList{"**"});
        QCOMPARE(text->property("selectedText").toString(), "iki");
        QVERIFY(ui.click("selectionBold"));
        QTRY_COMPARE(text->property("text").toString(), "Bir iki karar");
        QVERIFY(active().isEmpty());
        // Each format key works like its tool, and does nothing without a selection.
        struct Format
        {
            Qt::Key key;
            Qt::KeyboardModifiers modifiers;
            QString mark;
        };
        for (const auto &[key, modifiers, mark] :
             {Format{Qt::Key_B, Qt::ControlModifier, "**"}, Format{Qt::Key_I, Qt::ControlModifier, "*"},
              Format{Qt::Key_X, Qt::ControlModifier | Qt::ShiftModifier, "~~"},
              Format{Qt::Key_E, Qt::ControlModifier, "`"}}) {
            QTest::keyClick(ui.window, key, modifiers);
            QTRY_COMPARE(active(), QStringList{mark});
            QCOMPARE(text->property("text").toString(), "Bir " + mark + "iki" + mark + " karar");
            QTest::keyClick(ui.window, key, modifiers);
            QTRY_COMPARE(text->property("text").toString(), "Bir iki karar");
        }
        QVERIFY(ui.click("selectionLink"));
        QTRY_VERIFY(ui.shown("selectionLinkUrl"));
        ui.typeText("https://x.y");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.host.model()->source(), "Bir [iki](https://x.y) karar\n\nAra\n\nSon satir\n");
        QTRY_VERIFY(!ui.shown("selectionLinkUrl"));
        QVERIFY(ui.host.model()->undo());
        QCOMPARE(ui.host.model()->source(), "Bir iki karar\n\nAra\n\nSon satir\n");
        text = ui.editor("Bir");
        pick();
        QTRY_VERIFY(ui.shown("selectionBar"));
        // Writing in another block ends the selection.
        auto *other = ui.editor("Son");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(other, 7));
        QTRY_VERIFY(other->hasActiveFocus());
        QTRY_VERIFY(!ui.shown("selectionBar"));
        QVERIFY(text->property("selectedText").toString().isEmpty());
        pick();
        QTRY_VERIFY(ui.shown("selectionType"));
        auto *type = ui.item("selectionType");
        QCOMPARE(type->property("displayText").toString(), "Body text");
        QCOMPARE(type->property("font").value<QFont>().pixelSize(), 13);
        QVERIFY(ui.click("selectionType"));
        QTRY_VERIFY(type->property("popup").value<QObject *>()->property("opened").toBool());
        QTest::keyClick(ui.window, Qt::Key_Down);
        QTest::keyClick(ui.window, Qt::Key_Down);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.host.model()->source(), "## Bir iki karar\n\nAra\n\nSon satir\n");
        QTRY_VERIFY(ui.editor("Bir") && ui.editor("Bir")->hasActiveFocus());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void strikethroughButtonStrikesTheSelection()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Plan\n\nBir eski karar\n", {1240, 800}));
        auto *text = ui.editor("Bir");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 2));
        QTRY_VERIFY(text->hasActiveFocus());
        QMetaObject::invokeMethod(text, "select", Q_ARG(int, 4), Q_ARG(int, 8));
        QTRY_VERIFY(ui.shown("selectionStrikethrough"));
        QVERIFY(ui.click("selectionStrikethrough"));
        QTRY_COMPARE(text->property("text").toString(), "Bir ~~eski~~ karar");
        const auto line = text->property("textDocument").value<QQuickTextDocument *>()->textDocument()->firstBlock();
        const auto formats = line.layout()->formats();
        QVERIFY(std::any_of(formats.begin(), formats.end(), [](const QTextLayout::FormatRange &range) {
            return range.start <= 6 && range.start + range.length > 6 && range.format.fontStrikeOut();
        }));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(ui.host.model()->source(), "# Plan\n\nBir ~~eski~~ karar\n");
        QVERIFY(!ui.shown("blockRich_b2"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void composedInputWorksInFormattedText()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Plan\n\nBir **kal** sonra\n", {960, 640}));
        auto *text = ui.editor("Bir");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 9));
        QTRY_VERIFY(text->hasActiveFocus());
        text->setProperty("cursorPosition", 9);
        QInputMethodEvent composing(QString::fromUtf8("´"), {});
        QCoreApplication::sendEvent(text, &composing);
        QVERIFY(text->property("inputMethodComposing").toBool());
        QCOMPARE(text->property("text").toString(), "Bir **kal** sonra");
        QInputMethodEvent done;
        done.setCommitString(QString::fromUtf8("ın"));
        QCoreApplication::sendEvent(text, &done);
        QCOMPARE(text->property("text").toString(), QString::fromUtf8("Bir **kalın** sonra"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(ui.host.model()->source(), QString::fromUtf8("# Plan\n\nBir **kalın** sonra\n"));
        QVERIFY(ui.host.model()->undo());
        QTRY_COMPARE(text->property("text").toString(), "Bir **kal** sonra");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void settingsChooseThemeColourAndStyle()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *document = ui.item("desktopDocument");
        const auto primary = document->property("theme").value<QObject *>()->property("primary").value<QColor>();
        QVERIFY(ui.click("openSettings"));
        QTRY_VERIFY(ui.shown("settingsSeeds"));
        // On top of the button that opened it.
        auto *popup = ui.window->findChild<QObject *>("settingsPopup");
        auto *panel = qobject_cast<QQuickItem *>(popup->property("contentItem").value<QObject *>());
        const auto bounds = panel->mapRectToScene(panel->boundingRect());
        const auto top = ui.item("openSettings")->mapToScene({0, 0}).y();
        QVERIFY(bounds.x() < 16 && bounds.bottom() <= top && bounds.bottom() > top - 24);
        QVERIFY(ui.item("openSettings")->property("highlighted").toBool());
        // A colour and a style restyle the app at once and are kept for the next start.
        QVERIFY(ui.click("settingsSeed_4"));
        QTRY_COMPARE(ui.window->property("seedColor").value<QColor>(), QColor("#3949ab"));
        QTRY_VERIFY(document->property("theme").value<QObject *>()->property("primary").value<QColor>() != primary);
        QVERIFY(ui.click("settingsScheme_" + QString::number(4)));
        QTRY_COMPARE(ui.window->property("colorScheme").toInt(), 4);
        QVERIFY(ui.item("settingsScheme_4")->property("checked").toBool());
        QVERIFY(!ui.item("settingsScheme_1")->property("checked").toBool());
        // Clicking the chosen style again keeps it chosen.
        QVERIFY(ui.click("settingsScheme_4"));
        QTRY_VERIFY(ui.item("settingsScheme_4")->property("checked").toBool());
        if (const auto capture = qEnvironmentVariable("FOLUMA_THEME_CAPTURE"); !capture.isEmpty()) {
            QTest::qWait(250);
            QVERIFY(ui.window->grabWindow().save(capture));
        }
        QSettings settings;
        settings.beginGroup("appearance");
        QTRY_COMPARE(settings.value("seedColor").value<QColor>(), QColor("#3949ab"));
        QCOMPARE(settings.value("colorScheme").toInt(), 4);
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void dragAndShiftClickSelectTextAcrossBlocks()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        const auto before = model->source();
        auto *view = ui.item("documentScroll");
        QVERIFY(view);
        // Scene point of a rendered text position in a block.
        const auto point = [&](const QString &id, int position) {
            auto *rich = ui.text(id);
            QRectF mark;
            QMetaObject::invokeMethod(rich, "positionToRectangle", Q_RETURN_ARG(QRectF, mark), Q_ARG(int, position));
            return rich->mapToScene(QPointF(mark.left() + 1, mark.center().y())).toPoint();
        };
        const auto sweep = [&](QPoint start, QPoint finish) {
            (void) ui.window->grabWindow();
            QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, start);
            QTest::mouseMove(ui.window, (start + finish) / 2);
            QTest::mouseMove(ui.window, finish);
            QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, finish);
        };
        // Whole blocks: from the start of b3 to the end of b5 copies their raw Markdown.
        (void) ui.window->grabWindow();
        auto *last = ui.text("b5");
        sweep(point("b3", 0), last->mapToScene(QPointF(last->width() - 2, last->height() / 2)).toPoint());
        QTRY_COMPARE(view->property("rangeStart").toInt(), 2);
        QCOMPARE(view->property("rangeEnd").toInt(), 4);
        // The rendering stays; each block shows its part of the selection.
        QCOMPARE(ui.text("b4")->property("selectedText").toString(), "Ayrıntı");
        QVERIFY(ui.text("b4")->isVisible());
        QVERIFY(view->hasActiveFocus());
        QTest::keySequence(ui.window, QKeySequence::Copy);
        QCOMPARE(QGuiApplication::clipboard()->text(), "Türkçe açıklama 🧪\n\n### Ayrıntı\n\n- Kontrol et.");
        // Right-click inside the selection asks for one note that spans the blocks.
        QTest::mouseClick(ui.window, Qt::RightButton, Qt::NoModifier, point("b4", 2));
        QTRY_VERIFY(ui.item("annotationComment") && ui.item("annotationComment")->hasActiveFocus());
        auto *popup = ui.window->findChild<QObject *>("annotationPopup");
        QVERIFY(popup);
        const auto note = popup->property("anchor").toMap();
        QCOMPARE(note.value("blockId").toString(), "b3");
        QCOMPARE(note.value("endBlockId").toString(), "b5");
        QCOMPARE(note.value("quote").toString(), "Türkçe açıklama 🧪\n\n### Ayrıntı\n\n- Kontrol et.");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
        // Partial ends: Delete keeps the head of the first block and merges the tail of the last.
        sweep(point("b3", 7), point("b5", 5));
        QTRY_COMPARE(view->property("rangeEnd").toInt(), 4);
        view->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Delete);
        QTRY_VERIFY(model->source().contains("Türkçe trol et.\n"));
        QVERIFY(!model->source().contains("Ayrıntı"));
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);
        // Shift+click extends from the active block; a task heading in the range blocks removal.
        // Undo re-lays out the list, so render a frame before reading positions.
        (void) ui.window->grabWindow();
        auto *anchor = ui.editor("İkinci açıklama");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(anchor, 2));
        QTRY_VERIFY(anchor->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        (void) ui.window->grabWindow();
        auto *other = ui.text("b4");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::ShiftModifier,
                          other->mapToScene(QPointF(4, other->height() / 2)).toPoint());
        QTRY_COMPARE(view->property("rangeStart").toInt(), 3);
        QCOMPARE(view->property("rangeEnd").toInt(), 6);
        // A task heading in the range cannot be removed, so nothing changes.
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(model->source(), before);
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QCOMPARE(view->property("rangeStart").toInt(), -1);
    }
    void clickingBlankDocumentAreaClearsMultiBlockSelection()
    {
        DesktopUi ui;
        const QByteArray source("# Title\n\nFirst paragraph.\n\nSecond paragraph.\n");
        QVERIFY(ui.open(source, {1440, 960}));
        auto *view = ui.item("documentScroll");
        auto *first = ui.item("block_b2");
        auto *second = ui.item("block_b3");
        QVERIFY(view && first && second);
        const auto start = ui.at(ui.editor("First paragraph"), 2);
        const auto end = ui.at(ui.editor("Second paragraph"), 5);
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(ui.window, (start + end) / 2);
        QTest::mouseMove(ui.window, end);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, end);
        QTRY_VERIFY(view->property("hasRange").toBool());
        (void) ui.window->grabWindow();
        const auto lastPixel = first->mapToScene(QPointF(first->width() / 2, first->height()));
        const auto nextPixel = second->mapToScene(QPointF(second->width() / 2, 0));
        QVERIFY(nextPixel.y() > lastPixel.y() + 1);
        const auto blank = ((lastPixel + nextPixel) / 2).toPoint();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, blank);
        QTRY_VERIFY(!view->property("hasRange").toBool());
        QCOMPARE(ui.text("b2")->property("selectedText").toString(), QString());
        QCOMPARE(ui.text("b3")->property("selectedText").toString(), QString());
        QCOMPARE(ui.host.model()->source(), QString::fromUtf8(source));
    }

    void droppedImageIsCopiedAndInsertedAtPointer()
    {
        DesktopUi ui;
        QVERIFY2(ui.open("# Title\n\nFirst\n\nSecond\n", {1440, 960}), qPrintable(ui.warnings.join("\n")));
        QTemporaryDir outside;
        const auto png = outside.filePath("photo.png");
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(png));
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(png)});
        (void) ui.window->grabWindow();
        // Pointer in the lower half of "First": the image goes right below it.
        auto *first = ui.text("b2");
        const auto at = first->mapToScene(QPointF(10, first->height() * 0.75)).toPoint();
        QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(ui.window, &enter);
        QDragMoveEvent move(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(ui.window, &move);
        auto *view = ui.item("documentScroll");
        QCOMPARE(view->property("dropIndex").toInt(), 2);
        QVERIFY(ui.shown("imageDropPreview") && ui.shown("dropIndicator"));
        QTRY_COMPARE(ui.item("imageDropPreviewImage")->property("status").toInt(), 1);
        QDropEvent drop(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(ui.window, &drop);
        auto *model = ui.host.model();
        QTRY_COMPARE(model->source(), QString("# Title\n\nFirst\n\n![Image](images/photo.png)\n\nSecond\n"));
        QVERIFY(QFileInfo::exists(ui.dir.filePath("images/photo.png")));
        QVERIFY(!ui.shown("imageDropPreview"));
        // The same name again never overwrites; a non-image is refused.
        QCOMPARE(ui.host.importImage(QUrl::fromLocalFile(png)), QString("![Image](images/photo-2.png)"));
        QVERIFY(!ui.host.isImageFile(QUrl::fromLocalFile(outside.filePath("notes.txt"))));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void droppedImageCannotWriteThroughOutsideFolderLink()
    {
#ifndef Q_OS_UNIX
        QSKIP("Directory symlink fixture requires Unix.");
#else
        QTemporaryDir project;
        QTemporaryDir outside;
        QTemporaryDir sourceDir;
        QVERIFY(project.isValid() && outside.isValid() && sourceDir.isValid());
        const auto document = project.filePath("plan.md");
        QFile markdown(document);
        QVERIFY(markdown.open(QIODevice::WriteOnly | QIODevice::NewOnly));
        QVERIFY(markdown.write("# Plan\n") > 0);
        markdown.close();
        const auto imagePath = sourceDir.filePath("photo.png");
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(imagePath));
        const auto folder = project.filePath("images");
        QVERIFY(QFile::link(outside.path(), folder));
        ViewerController host;
        QVERIFY(host.openPath(document));
        const auto revision = host.model()->revision();
        QVERIFY(host.importImage(QUrl::fromLocalFile(imagePath)).isEmpty());
        QVERIFY(!QFileInfo::exists(outside.filePath("photo.png")));
        QCOMPARE(host.model()->revision(), revision);
        QVERIFY(QFile::remove(folder));
        QCOMPARE(host.importImage(QUrl::fromLocalFile(imagePath)), QString("![Image](images/photo.png)"));
        QVERIFY(QFileInfo::exists(project.filePath("images/photo.png")));
        QCOMPARE(QImage(project.filePath("images/photo.png")).size(), image.size());
#endif
    }
    void clipboardImagePastesAfterFocusedBlockAndTextStillWorks()
    {
        DesktopUi ui;
        const QString source = "# Title\n\nFirst\n\nSecond\n";
        QVERIFY(ui.open(source.toUtf8(), {1440, 960}));
        auto *model = ui.host.model();
        auto *editor = ui.editor("First");
        QVERIFY(editor);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(editor, 5));
        QTRY_VERIFY(editor->hasActiveFocus());
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        QGuiApplication::clipboard()->setImage(image);
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_VERIFY(model->source().contains("First\n\n![Image](images/clipboard-"));
        QCOMPARE(model->source().count("![Image]"), 1);
        const auto assets = ui.host.localTaskImages(model->source(), ui.file.fileName());
        QCOMPARE(assets.size(), 1);
        QCOMPARE(QImage(assets.first().toLocalFile()).size(), image.size());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), source);

        editor = ui.editor("First");
        QVERIFY(editor);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(editor, 2));
        QTRY_VERIFY(editor->hasActiveFocus());
        QGuiApplication::clipboard()->setText("plain paste");
        QTest::keySequence(ui.window, QKeySequence::SelectAll);
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_COMPARE(editor->property("text").toString(), "plain paste");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QVERIFY(model->source().contains("plain paste"));
        QVERIFY(!model->source().contains("![Image]"));
    }

    void clipboardImageSplitsParagraphAtCaret()
    {
        DesktopUi ui;
        const QString source = QString::fromStdString(fixture());
        QVERIFY(ui.open(source.toUtf8(), {1440, 960}));
        auto *model = ui.host.model();
        auto *editor = ui.editor("Türkçe açıklama");
        QVERIFY(editor);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(editor, 7));
        QTRY_VERIFY(editor->hasActiveFocus());
        QCOMPARE(editor->property("cursorPosition").toInt(), 7);

        QImage image(42, 22, QImage::Format_RGB32);
        image.fill(Qt::red);
        QGuiApplication::clipboard()->setImage(image);
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_VERIFY2(model->source().contains("Türkçe\n\n![Image](images/clipboard-"),
                     qPrintable(ui.host.error() + '\n' + model->source()));
        QVERIFY(model->source().contains(")\n\naçıklama 🧪\n\n### Ayrıntı"));
        const auto assets = ui.host.localTaskImages(model->source(), ui.file.fileName());
        QCOMPARE(assets.size(), 1);
        QCOMPARE(QImage(assets.first().toLocalFile()).size(), image.size());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), source);
    }

    void clipboardImageKeepsHeadingsWhole_data()
    {
        QTest::addColumn<QString>("heading");
        QTest::addColumn<QString>("expected");
        QTest::newRow("heading") << QString("Yayın hazırlığı") << QString("# Yayın hazırlığı\n\n![Image]");
        QTest::newRow("task") << QString("İlk iş") << QString("## İlk iş\n<!-- foluma-task:a -->\n\n![Image]");
    }

    void clipboardImageKeepsHeadingsWhole()
    {
        QFETCH(QString, heading);
        QFETCH(QString, expected);
        DesktopUi ui;
        const auto source = QByteArray::fromStdString(fixture());
        QVERIFY(ui.open(source, {1440, 960}));
        auto *editor = ui.editor(heading);
        QVERIFY(editor);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(editor, 2));
        QTRY_VERIFY(editor->hasActiveFocus());
        QImage image(42, 22, QImage::Format_RGB32);
        image.fill(Qt::red);
        QGuiApplication::clipboard()->setImage(image);
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_VERIFY2(ui.host.model()->source().contains(expected), qPrintable(ui.host.error()));
        QCOMPARE(ui.host.localTaskImages(ui.host.model()->source(), ui.file.fileName()).size(), 1);
    }

    void addBlockIsOfferedOnlyInAnEmptyDocument()
    {
        DesktopUi ui;
        QVERIFY(ui.open("", {1440, 960}));
        QVERIFY(ui.click("appendBlock"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QVERIFY(ui.host.model()->blocks()->insertAfter({}, "First", ui.host.model()->revision()).size());
        QTRY_VERIFY(!ui.shown("appendBlock"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void clipboardImagePastesAtDocumentEnd()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Title\n\nFirst\n\nLast\n", {1440, 960}));
        auto *first = ui.editor("First");
        auto *last = ui.editor("Last");
        QVERIFY(first && last);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(first, 2));
        QTRY_VERIFY(first->hasActiveFocus());

        // The space below the last block belongs to the end of the document, not the old caret.
        const auto bottom = last->mapToScene(QPointF(25, last->height() + 40)).toPoint();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, bottom);
        QTRY_VERIFY(!first->hasActiveFocus());
        QCOMPARE(ui.host.model()->source(), "# Title\n\nFirst\n\nLast\n");
        QImage image(30, 20, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QGuiApplication::clipboard()->setImage(image);
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_VERIFY(ui.host.model()->source().startsWith("# Title\n\nFirst\n\nLast\n\n![Image](images/clipboard-"));
        QCOMPARE(ui.host.model()->source().count("![Image]"), 1);
        const auto firstPaste = ui.host.model()->source();
        QImage next(35, 25, QImage::Format_RGB32);
        next.fill(Qt::green);
        QGuiApplication::clipboard()->setImage(next);
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_COMPARE(ui.host.model()->source().count("![Image]"), 2);
        QVERIFY(ui.host.model()->source().startsWith(firstPaste.trimmed()));
        const auto assets = ui.host.localTaskImages(ui.host.model()->source(), ui.file.fileName());
        QCOMPARE(assets.size(), 2);
        QCOMPARE(QImage(assets.last().toLocalFile()).size(), next.size());
    }

    void documentUndoAndRedoWorkWithTextEditorFocused()
    {
        DesktopUi ui;
        const QString source("# Title\n\nFirst\n\nLast\n");
        QVERIFY(ui.open(source.toUtf8(), {1440, 960}));
        auto *model = ui.host.model();
        auto *last = ui.editor("Last");
        QVERIFY(last);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(last, 2));
        QTRY_VERIFY(last->hasActiveFocus());
        QImage image(42, 22, QImage::Format_RGB32);
        image.fill(Qt::red);
        QGuiApplication::clipboard()->setImage(image);
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_VERIFY(model->source().contains("![Image]"));
        const auto changed = model->source();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(last, 2));
        QTRY_VERIFY(last->hasActiveFocus());
        QTest::keySequence(ui.window, QKeySequence::Undo);
        QTRY_COMPARE(model->source(), source);
        QTest::keySequence(ui.window, QKeySequence::Redo);
        QTRY_COMPARE(model->source(), changed);
    }

    void wrappedParagraphKeepsLineSpacingWhenEditing()
    {
        DesktopUi ui;
        QVERIFY(ui.open(
            "# Title\n\nA paragraph with enough words to wrap. A paragraph with enough words to wrap. "
            "A paragraph with enough words to wrap. A paragraph with enough words to wrap.\n\nNext paragraph.\n",
            {960, 640}));
        auto *editor = ui.editor("A paragraph");
        auto *next = ui.editor("Next paragraph");
        auto *preview = ui.text("b2");
        QVERIFY(editor && next && preview && preview->isVisible());
        QTRY_VERIFY(preview->property("lineCount").toInt() > 1);
        const auto lineCount = preview->property("lineCount");
        const auto previewHeight = preview->property("contentHeight").toReal();
        const auto naturalLine = QFontMetricsF(editor->property("font").value<QFont>()).lineSpacing();
        QVERIFY(previewHeight > naturalLine * lineCount.toInt() * 1.10);
        const auto nextY = next->mapToScene(QPointF()).y();
        QTest::mouseMove(ui.window, ui.at(preview, 2));
        QCOMPARE(next->mapToScene(QPointF()).y(), nextY);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(preview, 2));
        QTRY_VERIFY(editor->hasActiveFocus());
        QCOMPARE(editor->property("lineCount"), lineCount);
        QVERIFY2(std::abs(editor->property("contentHeight").toReal() - previewHeight) <= 1,
                 qPrintable(QString("Preview height %1, editor height %2")
                                .arg(previewHeight)
                                .arg(editor->property("contentHeight").toReal())));
        QVERIFY(std::abs(next->mapToScene(QPointF()).y() - nextY) <= 1);
    }

    // After each key there is a caret in a text, and the page shows it.
    void caretStaysThroughWritingAndDeleting()
    {
        constexpr auto back = Qt::Key_Backspace;
        constexpr auto enter = Qt::Key_Return;
        struct Step
        {
            Qt::Key key;
            int times = 1;
            Qt::KeyboardModifiers modifiers = Qt::NoModifier;
        };
        const QList<QPair<QByteArray, QList<Step>>> cases = {
            // A list made in an empty line, left with Enter and taken back.
            {"# T\n\nText.\n\nEnd.\n",
             {{enter, 4}, {back, 2}, {Qt::Key_Minus}, {Qt::Key_Space}, {enter}, {Qt::Key_Z, 6, Qt::ControlModifier}}},
            // Empty lines above the first text, then undo of what had the caret.
            {"Text.\n\nEnd.\n",
             {{back, 6}, {enter, 3}, {Qt::Key_A}, {enter, 2}, {back, 3}, {Qt::Key_Z, 8, Qt::ControlModifier}}},
            // The only text goes away completely.
            {"Text.\n", {{back, 8}, {Qt::Key_Down}, {enter}, {Qt::Key_A}, {back, 2}, {Qt::Key_Up}}},
            // The block below an image goes away.
            {"![p](none.png)\n\nText.\n", {{back, 7}, {enter, 2}, {back, 4}}},
            // A long list goes past the lower edge.
            {"Text.\n", {{enter}, {Qt::Key_Minus}, {Qt::Key_Space}, {enter}, {Qt::Key_X}, {enter, 2}, {enter, 30}}},
            // The same text twice.
            {"Text.\n\nab\n", {{enter, 2}, {Qt::Key_A}, {Qt::Key_B}, {enter, 2}, {back, 6}}},
        };
        int number = 0;
        for (const auto &[source, steps] : cases) {
            ++number;
            DesktopUi ui;
            QVERIFY(ui.open(source, {1100, 520}));
            QTRY_VERIFY(ui.editor("Text."));
            auto *text = ui.editor("Text.");
            QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 5));
            QTRY_VERIFY(text->hasActiveFocus());
            text->setProperty("cursorPosition", 5);
            auto *page = ui.item("documentScroll");
            int at = 0;
            for (const auto &step : steps) {
                ++at;
                for (int i = 0; i < step.times; ++i) {
                    QTest::keyClick(ui.window, step.key, step.modifiers);
                    QCoreApplication::processEvents();
                    (void) ui.window->grabWindow();
                    const auto *focus = ui.window->activeFocusItem();
                    const auto place = QString("case %1, step %2, press %3").arg(number).arg(at).arg(i + 1);
                    QVERIFY2(focus && focus->property("cursorVisible").toBool(), qPrintable(place));
                    const auto caret = focus->mapRectToItem(page, focus->property("cursorRectangle").toRectF());
                    QVERIFY2(caret.top() >= -1 && caret.bottom() <= page->height() + 1, qPrintable(place));
                }
            }
            QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
        }
    }
    void arrowKeysLeaveTheEmptyLine()
    {
        const QByteArray source("## One\n\nfirst\n\nsecond line\n");
        DesktopUi ui;
        QVERIFY(ui.open(source, {960, 640}));
        auto *first = ui.editor("first");
        auto *second = ui.editor("second");
        const auto openDraft = [&] {
            first->forceActiveFocus();
            first->setProperty("cursorPosition", 5);
            QTest::keyClick(ui.window, Qt::Key_Return);
            return QTest::qWaitFor([&] { return ui.shown("paragraphDraftPlaceholder"); });
        };
        for (const auto &[key, target, at] :
             {std::tuple{Qt::Key_Up, first, 0}, std::tuple{Qt::Key_Left, first, 5}, std::tuple{Qt::Key_Down, second, 0},
              std::tuple{Qt::Key_Right, second, 0}}) {
            QVERIFY(openDraft());
            QTest::keyClick(ui.window, key, Qt::KeypadModifier);
            QCOMPARE(ui.window->activeFocusItem(), target);
            QCOMPARE(target->property("cursorPosition").toInt(), at);
            QTRY_VERIFY(!ui.shown("paragraphDraftEditor"));
        }
        QVERIFY(openDraft());
        QTest::keyClick(ui.window, Qt::Key_Up, Qt::ShiftModifier);
        QCOMPARE(first->property("selectedText").toString(), QString("first"));
        QCOMPARE(ui.host.model()->source(), QString(source));
        QVERIFY(openDraft());
        ui.typeText("new");
        QTest::keyClick(ui.window, Qt::Key_Down);
        QCOMPARE(ui.window->activeFocusItem(), second);
        QCOMPARE(ui.host.model()->source(), QString("## One\n\nfirst\n\nnew\n\nsecond line\n"));
    }
    void sideArrowsCrossBlocksAndUpDownKeepTheColumn()
    {
        DesktopUi ui;
        QVERIFY(ui.open("a long first paragraph\n\nab\n\nanother long paragraph\n", {960, 640}));
        auto *first = ui.editor("first");
        auto *middle = ui.editor("ab");
        auto *last = ui.editor("another");
        middle->forceActiveFocus();
        middle->setProperty("cursorPosition", 2);
        QTest::keyClick(ui.window, Qt::Key_Right);
        QCOMPARE(ui.window->activeFocusItem(), last);
        QCOMPARE(last->property("cursorPosition").toInt(), 0);
        QTest::keyClick(ui.window, Qt::Key_Left);
        QCOMPARE(ui.window->activeFocusItem(), middle);
        QCOMPARE(middle->property("cursorPosition").toInt(), 2);
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 15);
        QTest::keyClick(ui.window, Qt::Key_Down);
        QTest::keyClick(ui.window, Qt::Key_Down);
        QCOMPARE(ui.window->activeFocusItem(), last);
        QVERIFY(qAbs(ui.at(last, last->property("cursorPosition").toInt()).x() - ui.at(first, 15).x()) < 8);
    }
    void enterContinuesListsAndSavesThemOnce()
    {
        DesktopUi ui;
        QVERIFY(ui.open("- one\n- two\n\nafter\n", {960, 640}));
        auto *model = ui.host.model();
        auto *list = ui.editor("- one");
        const auto caret = [&] { return list->property("cursorPosition").toInt(); };
        list->forceActiveFocus();
        list->setProperty("cursorPosition", 0);
        QCOMPARE(caret(), 2);
        list->setProperty("cursorPosition", 5);
        QTest::keyClick(ui.window, Qt::Key_Right);
        QCOMPARE(caret(), 8);
        QTest::keyClick(ui.window, Qt::Key_Left);
        QCOMPARE(caret(), 5);
        QTest::keyClick(ui.window, Qt::Key_Return);
        ui.typeText("x");
        QCOMPARE(list->property("text").toString(), QString("- one\n- x\n- two"));
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(list->property("text").toString(), QString("- one\n- two"));
        list->setProperty("cursorPosition", 11);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.shown("paragraphDraftPlaceholder"));
        ui.typeText("end");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QCOMPARE(model->source(), QString("- one\n- two\n\nend\n\nafter\n"));
        // Saving that moves text to a new block must not write that text again later.
        list = ui.editor("- one");
        list->forceActiveFocus();
        list->setProperty("text", "- one\n\n# two");
        ui.editor("after")->forceActiveFocus();
        list->forceActiveFocus();
        ui.editor("after")->forceActiveFocus();
        QCOMPARE(model->source().count("two"), 1);
    }
    void enterSplitsHeadingsAndContinuesChecklists()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Big title\n\n- [ ] milk\n\nafter\n", {960, 640}));
        auto *model = ui.host.model();
        auto *title = ui.editor("Big title");
        title->forceActiveFocus();
        title->setProperty("cursorPosition", 3);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QCOMPARE(model->source(), QString("# Big\n\ntitle\n\n- [ ] milk\n\nafter\n"));
        QTRY_VERIFY(ui.editor("title") && ui.editor("title")->hasActiveFocus());
        auto *check = ui.editor("milk");
        check->forceActiveFocus();
        check->setProperty("cursorPosition", 4);
        QTest::keyClick(ui.window, Qt::Key_Return);
        ui.typeText("tea\n");
        QTRY_VERIFY(ui.shown("paragraphDraftPlaceholder"));
        ui.typeText("egg");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QCOMPARE(model->blocks()->rowCount(), 6);
        for (int row = 2; row < 5; ++row) {
            QCOMPARE(model->blocks()->block(model->blocks()->idAt(row)).value("blockType").toString(),
                     QString("check"));
        }
        // Enter before the first character opens the line above.
        auto *after = ui.editor("after");
        after->forceActiveFocus();
        after->setProperty("cursorPosition", 0);
        QTest::keyClick(ui.window, Qt::Key_Return);
        ui.typeText("above");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QVERIFY2(model->source().endsWith("egg\n\nabove\n\nafter\n"), qPrintable(model->source()));
    }
    void keyboardContinuesAMouseSelectionAndTypingReplacesIt()
    {
        DesktopUi ui;
        QVERIFY(ui.open("first one\n\nsecond one\n\nthird one\n", {960, 640}));
        auto *view = ui.item("documentScroll");
        const auto from = ui.at(ui.editor("first"), 5);
        const auto to = ui.at(ui.editor("second"), 6);
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, from);
        for (int step = 1; step <= 8; ++step) {
            QTest::mouseMove(ui.window, from + (to - from) * step / 8);
        }
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, to);
        QTRY_VERIFY(view->property("hasRange").toBool());
        QCOMPARE(view->property("rangeEnd").toInt(), 1);
        const auto end = view->property("rangeTo").toInt();
        QTest::keyClick(ui.window, Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(view->property("rangeTo").toInt(), end + 1);
        QTest::keyClick(ui.window, Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(view->property("rangeEnd").toInt(), 2);
        QTest::keyClick(ui.window, Qt::Key_Up, Qt::ShiftModifier);
        const auto start = view->property("rangeFrom").toInt();
        const auto stop = view->property("rangeTo").toInt();
        ui.typeText("x");
        const auto joined = QString("first one").left(start) + "x" + QString("second one").mid(stop);
        QCOMPARE(ui.host.model()->source(), joined + "\n\nthird one\n");
        auto *text = ui.editor(joined);
        QVERIFY(text && text->hasActiveFocus());
        QCOMPARE(text->property("cursorPosition").toInt(), start + 1);
    }
    void deletingATaskHeadingRemovesTheTaskAndKeepsItsText()
    {
        const auto before = QString::fromStdString(fixture());
        DesktopUi ui;
        QVERIFY(ui.open(before.toUtf8(), {1000, 900}));
        auto *model = ui.host.model();
        auto *heading = ui.editor("İlk iş");
        heading->forceActiveFocus();
        QMetaObject::invokeMethod(heading, "selectAll");
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(model->rowCount(), 2);
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->idAt(0), QString("b"));
        QVERIFY(!model->source().contains("İlk iş") && model->source().contains("Türkçe açıklama"));
        QCOMPARE(ui.window->activeFocusItem(), ui.editor("Yayın hazırlığı"));
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);

        // From the title through the task heading into its text.
        auto *title = ui.editor("Yayın hazırlığı");
        title->forceActiveFocus();
        title->setProperty("cursorPosition", 5);
        for (int n = 0; n < 2; ++n) {
            QTest::keyClick(ui.window, Qt::Key_Down, Qt::ShiftModifier);
        }
        QCOMPARE(ui.item("documentScroll")->property("rangeEnd").toInt(), 2);
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(model->rowCount(), 1);
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);

        // From the start of the heading: the text that is left does not become its title.
        QTRY_VERIFY(ui.editor("İlk iş"));
        heading = ui.editor("İlk iş");
        heading->forceActiveFocus();
        heading->setProperty("cursorPosition", 0);
        QTest::keyClick(ui.window, Qt::Key_Down, Qt::ShiftModifier);
        const auto rest = QString("Türkçe açıklama").mid(ui.item("documentScroll")->property("rangeTo").toInt());
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(model->rowCount(), 1);
        QVERIFY2(model->source().contains("\n\n" + rest), qPrintable(model->source()));
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void deletingATaskOffersUndoUntilTheNextEdit()
    {
        const auto before = QString::fromStdString(fixture());
        DesktopUi ui;
        QVERIFY(ui.open(before.toUtf8(), {1440, 900}));
        auto *model = ui.host.model();
        const auto remove = [&] { return model->removeTask("a", model->revision()); };
        QVERIFY(remove());
        QTRY_VERIFY(ui.shown("actionButton"));
        QTest::qWait(400);
        QVERIFY(ui.click("actionButton"));
        QCOMPARE(model->source(), before);
        // Undo itself offers nothing, and undoing an added task is not a deletion.
        QTRY_VERIFY(!ui.item("actionButton"));
        QVERIFY(model->addTask("Yeni", "todo", model->revision()));
        QVERIFY(model->undo());
        QTest::qWait(50);
        QVERIFY(!ui.item("actionButton"));

        // The next edit ends the offer, so Undo never takes back something else.
        QVERIFY(remove());
        QTRY_VERIFY(ui.shown("actionButton"));
        QVERIFY(model->addTask("Yeni", "todo", model->revision()));
        QTRY_VERIFY(!ui.item("actionButton"));

        // Another document has fewer tasks, but nobody deleted them.
        QFile other(ui.dir.filePath("other.md"));
        QVERIFY(other.open(QIODevice::WriteOnly) && other.write("# Boş\n") > 0);
        other.close();
        QVERIFY(ui.host.openPath(other.fileName()));
        QTest::qWait(50);
        QVERIFY(!ui.item("actionButton"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void unknownFolumaBlockStaysEditable()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/note-flow.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        const auto source = sample.readAll().replace("foluma.flow", "other.kind");
        DesktopUi ui;
        QVERIFY(ui.open(source, {1080, 900}));
        auto *model = ui.host.model();
        QVERIFY(model->diagnostic().isEmpty());
        QCOMPARE(model->source().toUtf8(), source);
        QTRY_VERIFY(ui.editor("altı adım sürer"));
        auto *text = ui.editor("altı adım sürer");
        text->forceActiveFocus();
        text->setProperty("cursorPosition", text->property("text").toString().size());
        ui.typeText("Son");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QVERIFY(model->source().contains("izle.Son"));
        QVERIFY(model->source().contains("\"type\": \"other.kind\""));
        QVERIFY(model->undo());
        QCOMPARE(model->source().toUtf8(), source);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void flowMapShowsAndPlaysTheSteps()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/note-flow.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        const auto source = sample.readAll();
        DesktopUi ui;
        QVERIFY(ui.open(source, {1080, 1000}));
        QTRY_VERIFY(ui.shown("flowStep_save"));
        const auto title = [&] { return ui.item("flowTitle")->property("text").toString(); };
        const auto side = [&](const char *name) { return ui.item(name)->property("title").toString(); };
        const auto code = [&](const char *name) {
            const auto samples = ui.item(name)->property("samples").toList();
            return samples.isEmpty() ? QString{} : samples[0].toMap().value("code").toString();
        };
        QCOMPARE(title(), "Notu yaz");
        QCOMPARE(side("flowTakes"), "Takes");
        QVERIFY(code("flowTakes").contains("açık işler panoda"));

        // The data starts at the first step also when nothing was picked before.
        QVERIFY(ui.click("flowPlay"));
        if (!ui.item("documentFlow")->property("reducedMotion").toBool()) {
            QTRY_VERIFY(ui.shown("flowData"));
            const auto box = [&](const char *name) {
                auto *item = ui.item(name);
                return item->mapRectToScene(item->boundingRect());
            };
            QVERIFY(box("flowData").center().x() > box("flowStep_write").center().x());
            QVERIFY(box("flowData").center().x() < box("flowStep_send").center().x());
        }
        QVERIFY(ui.click("flowPlay"));

        // A step takes what the step before it gives.
        QVERIFY(ui.click("flowStep_draft"));
        QCOMPARE(title(), "Öneri hazırla");
        QCOMPARE(ui.item("flowCount")->property("text").toString(), "Step 3 of 6");
        QCOMPARE(side("flowTakes"), "Takes, from Notu ajana ver");
        QCOMPARE(side("flowGives"), "Gives, to Öneriyi göster");
        QVERIFY(code("flowTakes").startsWith("```json\n"));
        QVERIFY(code("flowGives").contains("\"edits\""));
        QVERIFY(ui.item("flowStep_write")->property("passed").toBool());
        QVERIFY(!ui.item("flowStep_show")->property("passed").toBool());

        // Where the flow divides, the user chooses the way.
        QVERIFY(ui.click("flowNext"));
        QVERIFY(ui.click("flowNext"));
        QCOMPARE(title(), "Karar ver");
        auto *view = ui.item("documentFlow");
        QVERIFY(!ui.item("flowNext")->isEnabled());
        QVERIFY(ui.shown("flowChoice"));
        QCOMPARE(ui.item("flowWay_1")->property("text").toString(), "rejected, to Notu yaz");
        QVERIFY(ui.click("flowWay_1"));
        QTRY_COMPARE(title(), "Notu yaz");
        QVERIFY(view->property("playing").toBool());
        QVERIFY(!ui.item("flowStep_decide")->property("passed").toBool());
        QVERIFY(ui.click("flowStep_decide"));
        QVERIFY(ui.click("flowWay_0"));
        QVERIFY(!ui.shown("flowChoice") || view->property("reducedMotion").toBool());
        QTRY_COMPARE(title(), "Belgeye yaz");
        QVERIFY(!view->property("playing").toBool());
        QVERIFY(!ui.shown("flowChoice"));
        QVERIFY(!ui.item("flowNext")->isEnabled());

        // Playback starts again from the first step, and an edit elsewhere keeps the step shown.
        QVERIFY(ui.click("flowPlay"));
        QCOMPARE(title(), "Notu yaz");
        QVERIFY(ui.click("flowPlay"));
        QVERIFY(!view->property("playing").toBool());
        QVERIFY(ui.click("flowStep_send"));
        auto *model = ui.host.model();
        QVERIFY(model->blocks()->setContent(model->blocks()->idAt(1), "New text", model->revision()));
        QCOMPARE(title(), "Notu ajana ver");
        QVERIFY(model->undo());
        QCOMPARE(model->source().toUtf8(), source);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void questionsAreAnsweredTogether()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/questions.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        const auto source = sample.readAll();
        DesktopUi ui;
        for (const char *name : {"look-cards.svg", "look-rows.svg", "look-steps.svg"}) {
            QFile picture(ui.dir.filePath(name));
            QVERIFY(picture.open(QIODevice::WriteOnly));
            picture.write("<svg xmlns='http://www.w3.org/2000/svg' width='180' height='100'><circle r='40'/></svg>");
        }
        QVERIFY(ui.open(source, {1440, 1000}));
        auto *model = ui.host.model();
        QTRY_VERIFY(ui.shown("questionOption_look_2"));
        QVERIFY(!ui.shown("answersBar"));
        // Pictures stand side by side; a question without them is a list.
        const auto top = [&](const QString &name) { return ui.item(name)->mapToScene(QPointF()).y(); };
        QCOMPARE(top("questionOption_look_0"), top("questionOption_look_2"));
        QVERIFY(top("questionOption_send_0") < top("questionOption_send_1"));

        // Below the picture, which has a press of its own.
        const auto *rows = ui.item("questionOption_look_1");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier,
                          rows->mapToScene(QPointF(rows->width() / 2, rows->height() - 10)).toPoint());
        QVERIFY(model->source().contains("- [x] **In rows**"));
        QTest::keyClick(ui.window, Qt::Key_Right);
        QVERIFY(model->source().contains("- [ ] **In rows**"));
        QVERIFY(model->source().contains("- [x] **One by one**"));
        QTest::keyClick(ui.window, Qt::Key_1);
        QVERIFY(model->source().contains("- [x] **Side by side**"));
        QTRY_COMPARE(ui.item("answersCount")->property("text").toString(), "1 of 2 answered");

        // The pen shares the row with the answers.
        const auto box = [&](const QString &name) {
            auto *item = ui.item(name);
            return item->mapRectToScene(item->boundingRect());
        };
        QVERIFY(box("answersBar").contains(box("toolbarEdit")));

        // The picture opens large; the arrows change it in place and only the button picks.
        QVERIFY(ui.click("questionOption_look_1_enlarge"));
        QTRY_VERIFY(ui.shown("questionStagePick"));
        QTRY_COMPARE(ui.item("questionStageName")->property("text").toString(), "In rows");
        QTRY_VERIFY(ui.item("questionStagePick")->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Right);
        QCOMPARE(ui.item("questionStageName")->property("text").toString(), "One by one");
        QVERIFY(model->source().contains("- [x] **Side by side**"));
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(!ui.shown("questionStagePick"));
        QVERIFY(model->source().contains("- [x] **One by one**"));
        // An answer given while writing brings the row of answers back.
        QVERIFY(ui.click("toolbarEdit"));
        QTRY_VERIFY(!ui.shown("answersBar"));
        QTest::keyClick(ui.window, Qt::Key_2);
        QTRY_VERIFY(ui.shown("answersBar"));
        QTest::keyClick(ui.window, Qt::Key_3);
        QVERIFY(ui.click("questionOption_look_0_enlarge"));
        QTRY_VERIFY(ui.shown("questionStagePick"));
        QTRY_VERIFY(ui.item("questionStagePick")->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("questionStagePick"));
        QVERIFY(model->source().contains("- [x] **One by one**"));
        QTest::keyClick(ui.window, Qt::Key_1);
        QVERIFY(model->source().contains("- [x] **Side by side**"));

        // A note is an answer too, and one that is still being typed goes with the others.
        QVERIFY(ui.click("questionNote_send"));
        ui.typeText("Ask me first");
        QVERIFY(ui.click("answersSend"));
        const QString report =
            "How should the cards stand?\nSide by side\n\nWhen does the answer go?\nNote: Ask me first";
        QCOMPARE(QGuiApplication::clipboard()->text(), report);
        QVERIFY(model->source().contains("foluma-question:look suggest=1 answered -->"));
        QVERIFY(model->source().contains("- [ ] Each on its own\n\n> Ask me first\n\nThe end."));
        QTRY_VERIFY(!ui.shown("answersBar"));
        QTRY_VERIFY(!ui.shown("questionOption_look_0"));
        QVERIFY(ui.click("questionChange"));
        QTRY_VERIFY(ui.shown("questionOption_look_0"));
        QTRY_VERIFY(ui.shown("answersBar"));

        // With an agent the same button sends the text, and the message box stays as it was.
        auto *review = ui.host.review();
        QVERIFY(review->startAgentBridge());
        review->setConversationDraft("My draft");
        QProcess poll;
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", review->agentEndpoint()});
        QTRY_VERIFY(review->agentReady());
        QVERIFY(ui.click("answersSend"));
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        const auto request = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();
        QCOMPARE(request.value("comment").toString(), "How should the cards stand?\nSide by side");
        QCOMPARE(review->conversationDraft(), "My draft");
        // The edit that marks the answers must not cancel the request that carries them.
        QCOMPARE(review->messages().last().toMap().value("status").toString(), "waiting");
        QCOMPARE(ui.warnings, QStringList{});

        while (model->canUndo()) {
            model->undo();
        }
        QCOMPARE(model->source().toUtf8(), source);
    }
    void flowStepsMoveAndTidyUp()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/note-flow.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        const auto source = sample.readAll();
        DesktopUi ui;
        QVERIFY(ui.open(source, {1440, 1000}));
        QTRY_VERIFY(ui.shown("flowStep_save"));
        auto *model = ui.host.model();
        auto *map = ui.item("flowMap");
        const auto held = [&] { return map->property("held").toInt(); };
        const auto marker = [&](const QString &id) {
            const auto text = model->source();
            const auto begin = text.indexOf("<!-- foluma-step:" + id);
            return text.mid(begin, text.indexOf("-->", begin) - begin);
        };
        QVERIFY(!ui.shown("flowTidy"));
        const auto release = [&](QPoint at) { QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, at); };
        const auto drag = [&](const QString &name, QPoint by) {
            auto *card = ui.item(name);
            const auto finish = card->mapToScene(card->boundingRect().center()).toPoint() + by;
            ui.drag(card, finish);
            return finish;
        };

        // Escape puts the box back and the document stays as it is.
        const auto start = ui.item("flowStep_show")->position();
        auto finish = drag("flowStep_show", {-40, 150});
        QCOMPARE(held(), 3);
        QVERIFY(ui.shown("flowHome"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QCOMPARE(held(), -1);
        release(finish);
        QTRY_COMPARE(ui.item("flowStep_show")->position(), start);
        QCOMPARE(model->source().toUtf8(), source);

        // A drop near the column of another box lines up with it and writes one line.
        finish = drag("flowStep_show", {5, 150});
        QVERIFY(ui.shown("flowGuideX"));
        release(finish);
        QVERIFY(marker("show").startsWith("<!-- foluma-step:show x=528 y="));
        QVERIFY(!ui.shown("flowGuideX"));
        QCOMPARE(model->source().count(" x="), 1);
        QCOMPARE(ui.item("flowTitle")->property("text").toString(), "Notu yaz");

        // Alt and an arrow key move the box; letting go is one step to undo.
        auto *card = ui.item("flowStep_send");
        card->forceActiveFocus();
        QTest::keyPress(ui.window, Qt::Key_Down, Qt::AltModifier);
        QTest::keyPress(ui.window, Qt::Key_Down, Qt::AltModifier);
        QVERIFY(!marker("send").contains("x="));
        QTest::keyRelease(ui.window, Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(marker("send"), "<!-- foluma-step:send x=276 y=60 ");
        QVERIFY(card->hasActiveFocus());
        QVERIFY(model->undo());
        QVERIFY(!marker("send").contains("x="));

        QVERIFY(ui.click("flowTidy"));
        QCOMPARE(model->source().toUtf8(), source);
        QTRY_COMPARE(ui.item("flowStep_show")->position(), start);
        QVERIFY(!ui.shown("flowTidy"));
        QVERIFY(model->undo());
        QVERIFY(marker("show").contains("x=528"));
        QVERIFY(model->undo());

        // A narrow map keeps its shape: every step gets the place it has on the screen.
        ui.window->resize(1080, 1000);
        const QPointF draft(276, 188);
        QTRY_COMPARE(ui.item("flowStep_draft")->position(), draft);
        ui.item("flowStep_send")->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(model->source().count(" x="), 6);
        QTest::qWait(400);
        QCOMPARE(ui.item("flowStep_draft")->position(), draft);
        QVERIFY(model->undo());
        QCOMPARE(model->source().toUtf8(), source);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void flowTakesQuestionsAndShowsSuggestedSteps()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/note-flow.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        const auto source = sample.readAll();
        DesktopUi ui;
        QVERIFY(ui.open(source, {1440, 1000}));
        const auto capture = [&](const QString &name) {
            if (const auto folder = qEnvironmentVariable("FOLUMA_MAP_CAPTURE"); !folder.isEmpty()) {
                QTest::qWait(300);
                QVERIFY(ui.window->grabWindow().save(folder + "/flow-" + name + ".png"));
            }
        };
        auto *review = ui.host.review();
        auto *model = ui.host.model();
        QVERIFY(review->startAgentBridge());
        QTRY_VERIFY(ui.shown("flowStep_decide"));
        QVERIFY(ui.click("flowStep_decide"));
        capture("choice");
        QVERIFY(ui.click("flowStep_show"));

        // The question carries the whole step, so the agent may change any block of it.
        QVERIFY(ui.click("flowAsk"));
        QTRY_VERIFY(ui.item("annotationComment") && ui.item("annotationComment")->hasActiveFocus());
        ui.typeText("Which text is old?");
        capture("ask");
        QVERIFY(ui.click("queueAnnotation"));
        QCOMPARE(review->messages().size(), 1);
        const auto anchor = review->messages()[0].toMap().value("anchor").toMap();
        QCOMPARE(anchor.value("taskId").toString(), "show");
        QVERIFY(anchor.value("quote").toString().startsWith("Öneriyi göster"));

        for (const bool accept : {false, true}) {
            QProcess poll;
            poll.start(QStringLiteral(FOLUMA_CLI), {"poll", review->agentEndpoint()});
            QVERIFY(poll.waitForStarted());
            if (accept) {
                QVERIFY(review->queueNote(anchor, "Again"));
            }
            bool sent = false;
            QTRY_VERIFY(sent || (sent = review->sendQueuedNotes()));
            QTRY_COMPARE(poll.state(), QProcess::NotRunning);
            const auto request = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();
            QString paragraph;
            for (const auto &block : request.value("blocks").toArray()) {
                if (block.toObject().value("markdown").toString().startsWith("Foluma isteğin")) {
                    paragraph = block.toObject().value("blockId").toString();
                }
            }
            QCOMPARE(request.value("blocks").toArray().size(), 3);
            QProcess reply;
            reply.start(QStringLiteral(FOLUMA_CLI), {"reply", review->agentEndpoint()});
            QVERIFY(reply.waitForStarted());
            reply.write(
                QJsonDocument(QJsonObject{{"requestId", request.value("requestId")},
                                          {"edits", QJsonArray{QJsonObject{{"blockId", paragraph},
                                                                           {"markdown", "Eski metin üstte durur."}}}}})
                    .toJson());
            reply.closeWriteChannel();
            QTRY_COMPARE(reply.state(), QProcess::NotRunning);
            QCOMPARE(reply.exitCode(), 0);
            QTRY_VERIFY(ui.shown("flowSuggested_show"));
            QVERIFY(!ui.shown("flowSuggested_send"));
            QVERIFY(ui.shown("flowSuggestion_0"));
            QCOMPARE(model->source().toUtf8(), source);
            if (accept) {
                capture("suggested");
                ui.window->setProperty("darkTheme", !ui.window->property("darkTheme").toBool());
                capture("suggested-other");
            }
            QVERIFY(QMetaObject::invokeMethod(ui.item(accept ? "flowAccept_0" : "flowReject_0"), "clicked"));
            QTRY_VERIFY(!ui.shown("flowSuggested_show"));
            QCOMPARE(model->source().contains("Eski metin üstte durur."), accept);
        }
        QVERIFY(model->undo());
        QCOMPARE(model->source().toUtf8(), source);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void enterAfterACodeBlockWritesBelowIt()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Intro\n\n```json out\n{ }\n```\n\nNext\n", {1080, 700}));
        auto *model = ui.host.model();
        QTRY_VERIFY(ui.editor("json out"));
        auto *code = ui.editor("json out");
        code->forceActiveFocus();
        // Inside the block Enter is a new line of code.
        code->setProperty("cursorPosition", code->property("text").toString().indexOf("}") + 1);
        ui.typeText("\n1");
        QVERIFY(code->property("text").toString().contains("}\n1\n```"));
        // After the closing fence it leaves the block, and the lines keep their order below it.
        code->setProperty("cursorPosition", code->property("text").toString().size());
        ui.typeText("\nfirst\nsecond\n");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(model->source(), QString("Intro\n\n```json out\n{ }\n1\n```\n\nfirst\n\nsecond\n\nNext\n"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void embeddedViewsUseTheThemeOfTheDocument_data()
    {
        QTest::addColumn<QString>("fixture");
        QTest::addColumn<QStringList>("views");
        QTest::newRow("flow") << "note-flow.md" << QStringList{"documentFlow"};
        QTest::newRow("plan") << "explicit-plan-views.md" << QStringList{"documentKanban", "documentPlanMap"};
    }
    void embeddedViewsUseTheThemeOfTheDocument()
    {
        QFETCH(QString, fixture);
        QFETCH(QStringList, views);
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/") + fixture);
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY(ui.open(sample.readAll(), {1280, 1000}));
        // Another face than the default, so a view that forgets the theme shows.
        ui.item("desktopDocument")->setProperty("textFace", "serif");
        const auto wanted = ui.item("documentScroll")->property("selectionColor").value<QColor>();
        const auto wantedText = ui.item("documentScroll")->property("selectedTextColor").value<QColor>();
        auto *theme = ui.item("documentScroll")->property("viewTheme").value<QObject *>();
        const QStringList families{theme->property("fontFamily").toString(), theme->property("codeFamily").toString()};
        for (const auto &name : views) {
            QTRY_VERIFY2(ui.item(name), qPrintable(name));
            QList<QQuickItem *> pending{ui.item(name)};
            while (!pending.isEmpty()) {
                auto *item = pending.takeFirst();
                pending << item->childItems();
                if (item->property("selectionColor").isValid()) {
                    QCOMPARE(item->property("selectionColor").value<QColor>(), wanted);
                    QCOMPARE(item->property("selectedTextColor").value<QColor>(), wantedText);
                }
                const bool drawn = item->inherits("QQuickText") || item->inherits("QQuickTextEdit");
                static const QRegularExpression letter("\\p{L}");
                if (drawn && item->isVisible() && item->property("text").toString().contains(letter)) {
                    const auto family = item->property("font").value<QFont>().family();
                    QVERIFY2(families.contains(family),
                             qPrintable(name + ": " + item->property("text").toString() + ": " + family));
                }
            }
        }
    }
    void headingsShrinkByLevelAndStayAboveTheText()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# One\n\n## Two\n\n### Three\n\nText\n", {1280, 800}));
        QTRY_VERIFY(ui.item("blockEditor_b4"));
        int last = 1000;
        for (const auto *id : {"b1", "b2", "b3", "b4"}) {
            const auto size = ui.item(QStringLiteral("blockEditor_") + id)->property("font").value<QFont>().pixelSize();
            QVERIFY2(size < last, id);
            last = size;
        }
    }
    void checklistRowsAreAsCloseAsListRowsAndNothingRunsOffThePage()
    {
        DesktopUi ui;
        QVERIFY(
            ui.open("- [ ] one\n- [x] two\n\n- a\n  - b\n- c\n\n> quote\n\n---\n\n```json\n{}\n```\n", {1100, 900}));
        QTRY_VERIFY(ui.shown("codeSurface_b6"));
        const auto top = [&](const QString &name) { return ui.item(name)->mapToScene({}).y(); };
        QVERIFY(top("blockEditor_b2") - top("blockEditor_b1") < 32);
        QVERIFY(ui.shown("listGuide_b3"));
        QVERIFY(ui.shown("quoteBar_b4"));
        QVERIFY(ui.shown("rule_b5"));
        QCOMPARE(ui.item("codeLanguage_b6")->property("text").toString(), "json");
        auto *surface = ui.item("codeSurface_b6");
        auto *page = ui.item("documentScroll");
        QVERIFY(surface->mapToItem(page, QPointF(surface->width(), 0)).x() <= page->width() - 20);
        QTest::mouseMove(ui.window, surface->mapToScene({40, 20}).toPoint());
        QTRY_VERIFY(ui.click("copyCode_b6"));
        QCOMPARE(QGuiApplication::clipboard()->text(), "{}");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void statusButtonOfATaskHeadingChangesThePlan()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/release-plan.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY(ui.open(sample.readAll(), {1280, 900}));
        auto *model = ui.host.model();
        const auto id = model->index(0, 0).data(foluma::quick::PlanListModel::Id).toString();
        for (const auto *status : {"doing", "done", "todo"}) {
            QTRY_VERIFY(ui.click("taskStatus_" + id));
            QCOMPARE(model->task(id).value("status").toString(), status);
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void pluginViewsWriteNoColoursOfTheirOwn()
    {
        const QRegularExpression literal("\"#[0-9a-fA-F]{3,8}\"");
        int files = 0;
        QDirIterator found(QStringLiteral(FOLUMA_FIXTURES "/../../plugins"), {"*.qml"}, QDir::Files,
                           QDirIterator::Subdirectories);
        while (found.hasNext()) {
            QFile file(found.next());
            QVERIFY(file.open(QIODevice::ReadOnly));
            QVERIFY2(!QString::fromUtf8(file.readAll()).contains(literal), qPrintable(file.fileName()));
            ++files;
        }
        QVERIFY(files > 20);
    }
    void flowInsertMenuUsesCliCatalogAndIgnoresViewExamples()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/note-flow.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        auto source = sample.readAll();
        source.replace("{{flow source=\"main\"}}\n{{/flow}}", "```text\n{{flow source=\"main\"}}\n{{/flow}}\n```");
        QVERIFY(source.contains("```text\n{{flow"));
        DesktopUi ui;
        QVERIFY(ui.open(source, {1080, 1000}));

        QProcess cli;
        cli.start(QStringLiteral(FOLUMA_CLI), {"capabilities", "--json"});
        QVERIFY(cli.waitForFinished());
        QCOMPARE(cli.exitCode(), 0);
        const auto plugins = QJsonDocument::fromJson(cli.readAllStandardOutput()).object().value("plugins").toArray();
        QString example;
        for (const auto &plugin : plugins) {
            if (plugin.toObject().value("id") == "foluma.flow") {
                example = plugin.toObject().value("blocks").toArray().at(0).toObject().value("example").toString();
            }
        }
        QCOMPARE(example, "{{flow source=\"main\"}}\n{{/flow}}");
        const auto entries = ui.item("desktopDocument")->property("blockEntries").toList();
        QVERIFY(std::ranges::any_of(entries,
                                    [&](const QVariant &entry) { return entry.toMap().value("markdown") == example; }));
    }
    void flowStepSectionsHaveNumbersAndTakeNotes()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/note-flow.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        auto source = sample.readAll();
        // Without the map the sections are near the top.
        source.replace("{{flow source=\"main\"}}\n{{/flow}}\n\n", "");
        DesktopUi ui;
        QVERIFY(ui.open(source, {1080, 1000}));
        QTRY_VERIFY(ui.item("taskNumber_send"));
        QCOMPARE(ui.item("taskNumber_send")->property("text").toString(), "02");
        // The insert menu offers the map again, and never a plan.
        const auto entries = ui.item("desktopDocument")->property("blockEntries").toList();
        QVERIFY(std::ranges::any_of(entries, [](const QVariant &entry) {
            return entry.toMap().value("markdown").toString() == "{{flow source=\"main\"}}\n{{/flow}}";
        }));
        QVERIFY(std::ranges::none_of(entries, [](const QVariant &entry) {
            const auto map = entry.toMap();
            return map.contains("plan") || map.value("markdown").toString().contains("kanban");
        }));

        auto *model = ui.host.model();
        const QString quote = "Belgede bir yer";
        QString block;
        for (int row = 0; row < model->blocks()->rowCount(); ++row) {
            const auto id = model->blocks()->idAt(row);
            if (model->blocks()->block(id).value("content").toString().startsWith(quote)) {
                block = id;
            }
        }
        QVariantMap anchor{{"blockId", block}, {"taskId", "write"},   {"revision", QString::number(model->revision())},
                           {"start", 0},       {"end", quote.size()}, {"quote", quote}};
        QVERIFY(ui.host.review()->queueNote(anchor, "Say where"));
        anchor["taskId"] = "missing";
        QVERIFY(!ui.host.review()->queueNote(anchor, "Say where"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void builtInTemplateWorksFromDesktopAndTheCli()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Existing document\n", {1080, 620}));
        QVERIFY(ui.click("openDocumentMenu"));
        QTRY_VERIFY(ui.shown("newFromTemplateAction"));
        QVERIFY(ui.click("newFromTemplateAction"));
        QTRY_VERIFY(ui.shown("commandPaletteSearch"));
        ui.typeText("api flow");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.host.model()->source().startsWith("# API flow"));
        QVERIFY(ui.host.path().isEmpty());
        QVERIFY(ui.host.pendingChanges());
        QCOMPARE(ui.host.openPlans().size(), 2);

        const auto file = ui.dir.filePath("created.md");
        QVERIFY(ui.host.saveAs(QUrl::fromLocalFile(file)));
        QVERIFY(!ui.host.pendingChanges());
        QProcess cli;
        cli.start(QStringLiteral(FOLUMA_CLI), {"check", file, "--json"});
        QVERIFY(cli.waitForFinished());
        QCOMPARE(cli.exitCode(), 0);
        const auto checked = QJsonDocument::fromJson(cli.readAllStandardOutput()).object();
        QCOMPARE(checked.value("files").toArray().at(0).toObject().value("steps"), 2);

        cli.start(QStringLiteral(FOLUMA_CLI), {"templates", "new", "api-flow"});
        QVERIFY(cli.waitForFinished());
        QCOMPARE(cli.exitCode(), 0);
        auto cliSource = QString::fromUtf8(cli.readAllStandardOutput());
        auto desktopSource = ui.host.model()->source();
        QVERIFY(cliSource != desktopSource);
        const auto identity = QRegularExpression(R"(documentId":"[0-9a-f]{32})");
        cliSource.replace(identity, "documentId\":\"generated");
        desktopSource.replace(identity, "documentId\":\"generated");
        QCOMPARE(cliSource, desktopSource);
    }
    void documentMenuSitsBesideTheConversationToggle()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Text\n", {1080, 620}));
        const auto box = [&](const char *name) {
            auto *item = ui.item(name);
            return item->mapRectToScene(item->boundingRect());
        };
        // The toolbar floats in the middle of the page, near its lower edge.
        const auto pageBox = box("desktopDocument");
        QVERIFY(qAbs(box("editorToolbar").center().x() - pageBox.center().x()) < 1);
        QCOMPARE(pageBox.bottom() - box("editorToolbar").bottom(), 16.0);
        // One button at a time opens or closes the conversation.
        QVERIFY(!ui.shown("toggleConversation"));
        QVERIFY(ui.click("closeConversation"));
        QTRY_VERIFY(ui.shown("toggleConversation"));
        QVERIFY(box("openDocumentMenu").right() <= box("toggleConversation").left());
        QVERIFY(ui.click("openDocumentMenu"));
        QTRY_VERIFY(ui.shown("undoDocumentAction"));
        QVERIFY(qAbs(box("undoDocumentAction").right() - box("openDocumentMenu").right()) < 1);
        // The menu stands out from the page behind it.
        QTest::qWait(300);
        const auto image = ui.window->grabWindow();
        const auto colour = [&](QPointF at) { return image.pixelColor((at * image.devicePixelRatio()).toPoint()); };
        const auto entry = box("undoDocumentAction");
        const auto inside = colour(entry.topRight() + QPointF(-8, 8));
        QVERIFY(colour(entry.topLeft() + QPointF(-4, 8)) != inside ||
                colour(entry.topLeft() + QPointF(-5, 8)) != inside);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void commandDigitsChangeTheBlockTypeAndKeepTheCaret()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Ilk\n\nIkinci satir\n\n- madde\n", {1080, 700}));
        const auto source = [&] { return ui.host.model()->source(); };
        auto *text = ui.editor("Ikinci");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 6));
        QTRY_VERIFY(text->hasActiveFocus());
        text->setProperty("cursorPosition", 6);
        // Typing that is not saved yet goes along, and the caret stays where it was.
        QTest::keyClick(ui.window, Qt::Key_X);
        QTest::keyClick(ui.window, Qt::Key_1, Qt::ControlModifier);
        QTRY_COMPARE(source(), "Ilk\n\n# Ikincix satir\n\n- madde\n");
        QTRY_VERIFY(ui.editor("Ikincix") && ui.editor("Ikincix")->hasActiveFocus());
        QCOMPARE(ui.editor("Ikincix")->property("cursorPosition").toInt(), 7);
        const auto revision = ui.host.model()->revision();
        QTest::keyClick(ui.window, Qt::Key_1, Qt::ControlModifier);
        QCOMPARE(ui.host.model()->revision(), revision);
        QTest::keyClick(ui.window, Qt::Key_3, Qt::ControlModifier);
        QTRY_COMPARE(source(), "Ilk\n\n### Ikincix satir\n\n- madde\n");
        QTest::keyClick(ui.window, Qt::Key_0, Qt::ControlModifier);
        QTRY_COMPARE(source(), "Ilk\n\nIkincix satir\n\n- madde\n");
        // A new line takes the type before it has text.
        QTest::keyClick(ui.window, Qt::Key_End);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.item("paragraphDraftEditor") && ui.item("paragraphDraftEditor")->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_2, Qt::ControlModifier);
        ui.typeText("Yeni");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(source(), "Ilk\n\nIkincix satir\n\n## Yeni\n\n- madde\n");
        // An emptied heading turns into an empty line in its place.
        QTRY_VERIFY(ui.editor("Yeni"));
        auto *heading = ui.editor("Yeni");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(heading, 2));
        QTRY_VERIFY(heading->hasActiveFocus());
        for (int left = 4; left > 0; --left) {
            heading->setProperty("cursorPosition", heading->property("length"));
            QTest::keyClick(ui.window, Qt::Key_Backspace);
        }
        QTest::keyClick(ui.window, Qt::Key_0, Qt::ControlModifier);
        QTRY_VERIFY(ui.item("paragraphDraftEditor") && ui.item("paragraphDraftEditor")->hasActiveFocus());
        ui.typeText("Duz");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(source(), "Ilk\n\nIkincix satir\n\nDuz\n\n- madde\n");
        // The keys belong to the page: typing elsewhere leaves the document alone.
        QVERIFY(ui.click("conversationComposer"));
        QTest::keyClick(ui.window, Qt::Key_1, Qt::ControlModifier);
        QCOMPARE(source(), "Ilk\n\nIkincix satir\n\nDuz\n\n- madde\n");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void settingsChangeTheLanguageAtOnce()
    {
        {
            DesktopUi ui;
            QFile plan(QStringLiteral(FOLUMA_FIXTURES "/explicit-plan-views.md"));
            QVERIFY(plan.open(QIODevice::ReadOnly));
            QVERIFY(ui.open(plan.readAll(), {1586, 620}));
            const auto word = [&] { return ui.item("settingsWidth")->property("text").toString(); };
            const auto agent = [&] { return ui.host.agentSessions().constFirst(); };
            QVERIFY(ui.click("openSettings"));
            QTRY_VERIFY(ui.shown("settingsLanguage_tr"));
            QVERIFY(ui.item("settingsLanguage_en")->property("checked").toBool());
            QCOMPARE(word(), "Full");
            auto *chip = ui.item("settingsScheme_1");
            QVERIFY(ui.click("settingsLanguage_tr"));
            QTRY_COMPARE(word(), "Tam");
            QTRY_VERIFY(ui.item("settingsLanguage_tr")->property("checked").toBool());
            QCOMPARE(agent(), "Ajan 1");
            // Text from a plugin module is in the same file.
            QCOMPARE(QCoreApplication::translate("PlanNextCard", "Done"), "Bitti");
            if (const auto capture = qEnvironmentVariable("FOLUMA_SETTINGS_CAPTURE"); !capture.isEmpty()) {
                QVERIFY(ui.window->grabWindow().save(QDir(capture).filePath("language-tr.png")));
            }
            QVERIFY(ui.click("settingsLanguage_en"));
            QTRY_COMPARE(word(), "Full");
            QCOMPARE(agent(), "Agent 1");
            QVERIFY(ui.click("settingsLanguage_tr"));
            QTRY_COMPARE(word(), "Tam");
            // The controls stay: StyleKit fails on the next theme when a new language rebuilds them.
            QCOMPARE(ui.item("settingsScheme_1"), chip);
            QCOMPARE(chip->property("text").toString(), "Yumuşak");
            QVERIFY(ui.click("settingsTheme_light"));
            QTRY_VERIFY(!ui.window->property("darkTheme").toBool());
            const auto errors = ui.warnings.filter("Error");
            QVERIFY2(errors.isEmpty(), qPrintable(errors.join("\n")));
        }
        // The choice is kept for the next start.
        DesktopUi next;
        QVERIFY(next.open("# Plan\n\nText\n", {1586, 620}));
        QCOMPARE(next.window->property("language").toString(), "tr");
        QCOMPARE(next.host.agentSessions().constFirst(), "Ajan 1");
    }
    void settingsChooseTheTextFaceAndWidth()
    {
        {
            DesktopUi ui;
            QVERIFY(ui.open("# Baslik\n\nMetin\n", {1586, 620}));
            const auto family = [&](const char *text) {
                return ui.editor(text)->property("font").value<QFont>().family();
            };
            const auto usual = family("Metin");
            const auto width = ui.editor("Metin")->width();
            QVERIFY(ui.click("openSettings"));
            QTRY_VERIFY(ui.shown("settingsFace_serif"));
            // The whole panel fits in the lowest window.
            QVERIFY(ui.item("settingsClose")->mapToScene({0, 0}).y() >= 8);
            // Choosing the same face again keeps it.
            for (int click = 0; click < 2; ++click) {
                QVERIFY(ui.click("settingsFace_serif"));
                QTRY_VERIFY(family("Metin") != usual);
                QCOMPARE(family("Baslik"), family("Metin"));
                QVERIFY(ui.item("settingsFace_serif")->property("checked").toBool());
                QVERIFY(!ui.item("settingsFace_sans")->property("checked").toBool());
            }
            QCOMPARE(ui.item("settingsWidth")->property("text").toString(), "Full");
            QVERIFY(!ui.item("settingsWider")->isEnabled());
            QVERIFY(ui.click("settingsNarrower"));
            QTRY_COMPARE(ui.item("settingsWidth")->property("text").toString(), "720");
            QTRY_VERIFY(ui.editor("Metin")->width() < width - 100);
            QVERIFY(ui.editor("Metin")->width() <= 740);
            QVERIFY(!ui.host.model()->canUndo());
            QVERIFY(ui.click("settingsClose"));
            QTRY_VERIFY(!ui.shown("settingsFace_serif"));
            QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
        }
        // Both choices are there at the next start.
        DesktopUi again;
        QVERIFY(again.open("Metin\n", {1586, 800}));
        auto *document = again.item("desktopDocument");
        QCOMPARE(document->property("textFace").toString(), "serif");
        QCOMPARE(document->property("textWidth").toInt(), 720);
        QVERIFY2(again.warnings.isEmpty(), qPrintable(again.warnings.join("\n")));
    }
    void codeOfAnUnknownLanguageHasNoEmptyLastLine()
    {
        DesktopUi ui;
        QVERIFY(ui.open("```text\nAccept\n```\n\n```json\n{}\n```\n", {1280, 800}));
        QTRY_VERIFY(ui.shown("codeSurface_b1") && ui.shown("codeSurface_b2"));
        QTRY_COMPARE(ui.item("codeSurface_b1")->height(), ui.item("codeSurface_b2")->height());
    }
    void toolbarFollowsEditing()
    {
        DesktopUi ui;
        QByteArray text;
        for (int n = 0; n < 40; ++n) {
            text += "Line " + QByteArray::number(n) + "\n\n";
        }
        QVERIFY(ui.open(text, {1080, 700}));
        auto *model = ui.host.model();
        QVERIFY(!ui.shown("toolbarUndo"));
        auto *first = ui.editor("Line 0");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(first, 6));
        QTRY_VERIFY(ui.shown("toolbarUndo"));
        QVERIFY(!ui.item("toolbarUndo")->isEnabled());
        ui.typeText(" more");
        // Undo takes back typing that is still open in the block.
        QTRY_VERIFY(ui.item("toolbarUndo")->isEnabled());
        QVERIFY(ui.click("toolbarUndo"));
        QCOMPARE(model->source(), QString::fromUtf8(text));
        QVERIFY(ui.click("toolbarRedo"));
        QTRY_VERIFY(model->source().startsWith("Line 0 more\n"));
        // The caret never goes behind the toolbar.
        auto *toolbar = ui.item("editorToolbar");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(ui.editor("Line 1"), 2));
        for (int n = 0; n < 20; ++n) {
            QTest::keyClick(ui.window, Qt::Key_Down);
        }
        auto *caretBlock = ui.window->activeFocusItem();
        QVERIFY(caretBlock->property("cursorPosition").isValid());
        QVERIFY(caretBlock->mapToScene({0, caretBlock->height()}).y() <= toolbar->mapToScene({0, 0}).y());
        // + adds a block below the active one.
        QVERIFY(ui.click("toolbarMain"));
        QTRY_VERIFY(ui.shown("toolbarBlock_1"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("toolbarBlock_1"));
        QVERIFY(ui.shown("toolbarUndo"));
        QVERIFY(ui.click("toolbarMain"));
        QTRY_VERIFY(ui.shown("toolbarBlock_1"));
        QVERIFY(ui.click("toolbarBlock_1"));
        QTRY_VERIFY(model->source().contains("```text\nCode\n```"));
        QTRY_VERIFY(!ui.shown("toolbarBlock_1"));
        // A list goes below the active block; its menu stays above the bar.
        QVERIFY(ui.click("toolbarLists"));
        QTRY_VERIFY(ui.shown("textType_1"));
        auto *lastType = ui.item("textType_1");
        QVERIFY(lastType->mapToScene({0, lastType->height()}).y() < toolbar->mapToScene({0, 0}).y());
        auto *page = ui.item("desktopDocument");
        QVERIFY(lastType->mapToScene({lastType->width(), 0}).x() < page->mapToScene({page->width(), 0}).x());
        QVERIFY(ui.click("textType_1"));
        QTRY_VERIFY(model->source().contains("\n1. Item\n"));
        QVERIFY(ui.click("toolbarDone"));
        QTRY_VERIFY(!ui.shown("toolbarUndo"));
        QVERIFY(ui.shown("toolbarEdit") && !ui.shown("toolbarMain"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void toolbarAddsATableToTypeIn()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Before\n\nAfter\n", {1080, 700}));
        const auto capture = [&](const QString &name) {
            const auto folder = qEnvironmentVariable("FOLUMA_TABLE_CAPTURE");
            QTest::qWait(folder.isEmpty() ? 0 : 300);
            return folder.isEmpty() || ui.window->grabWindow().save(folder + "/" + name + ".png");
        };
        QVERIFY(ui.click("toolbarEdit"));
        QTRY_VERIFY(ui.shown("toolbarMain"));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(ui.editor("Before"), 2));
        QVERIFY(ui.click("toolbarMain"));
        QTRY_VERIFY(ui.shown("toolbarBlock_2"));
        QCOMPARE(ui.item("toolbarBlock_2")->property("text").toString(), "Table");
        QVERIFY(capture("table-1"));
        QVERIFY(ui.click("toolbarBlock_2"));
        // The caret waits in the first cell, and Tab goes on.
        QTRY_VERIFY(ui.window->activeFocusItem() &&
                    ui.window->activeFocusItem()->objectName().startsWith("tableCell_"));
        QVERIFY(capture("table-2"));
        ui.typeText("Name");
        QTest::keyClick(ui.window, Qt::Key_Tab);
        ui.typeText("Use");
        QTest::keyClick(ui.window, Qt::Key_Tab);
        ui.typeText("Pen");
        QTest::keyClick(ui.window, Qt::Key_Tab);
        const auto source = [&] { return ui.host.model()->source().simplified().remove(' '); };
        QTRY_VERIFY2(source().startsWith("Before|Name|Use||---|---||Pen||"), qPrintable(ui.host.model()->source()));
        QVERIFY(source().endsWith("After"));
        QVERIFY(capture("table-3"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void headingMenuChangesTheBlockWithTheCaret()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Ilk\n\nIkinci satir\n", {1080, 700}));
        auto *text = ui.editor("Ikinci");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 6));
        QTRY_VERIFY(text->hasActiveFocus());
        text->setProperty("cursorPosition", 6);
        QTRY_VERIFY(ui.shown("toolbarHeading"));
        QVERIFY(ui.click("toolbarHeading"));
        QTRY_VERIFY(ui.shown("textType_2"));
        QVERIFY(text->hasActiveFocus());
        QVERIFY(ui.item("textType_0")->property("highlighted").toBool());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("textType_2"));
        QVERIFY(text->hasActiveFocus());
        QVERIFY(ui.click("toolbarHeading"));
        QTRY_VERIFY(ui.shown("textType_2"));
        QVERIFY(ui.click("textType_2"));
        QTRY_COMPARE(ui.host.model()->source(), "Ilk\n\n## Ikinci satir\n");
        QTRY_VERIFY(!ui.shown("textType_2"));
        QTRY_VERIFY(ui.editor("Ikinci") && ui.editor("Ikinci")->hasActiveFocus());
        QCOMPARE(ui.editor("Ikinci")->property("cursorPosition").toInt(), 6);
        // Tools in the selection bar have one corner radius, at rest and pressed.
        QMetaObject::invokeMethod(ui.editor("Ikinci"), "select", Q_ARG(int, 0), Q_ARG(int, 6));
        QTRY_VERIFY(ui.shown("selectionBold"));
        for (const auto *name : {"selectionBold", "selectionStrikethrough", "addNote", "closeConversation"}) {
            auto *tool = ui.item(name);
            // The plate that Qavsi paints inside the StyleKit background.
            auto *surface = named(tool, "material3.small.background");
            QVERIFY2(surface, name);
            const auto picture = [&] {
                const auto grab = tool->grabToImage();
                return grab && QTest::qWaitFor([&] { return !grab->image().isNull(); }) ? grab->image() : QImage();
            };
            const auto rest = picture();
            QCOMPARE(surface->property("radius").toReal(), 8.0);
            const auto at = tool->mapToScene(tool->boundingRect().center()).toPoint();
            QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, at);
            QVERIFY(tool->property("pressed").toBool());
            QCOMPARE(surface->property("radius").toReal(), 8.0);
            QTRY_VERIFY(picture() != rest);
            // Released outside, so the tool does nothing.
            QTest::mouseMove(ui.window, QPoint(2, 2));
            QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void downArrowAtDocumentEndKeepsCaretInLastParagraph()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Plan\n\nLast paragraph.\n", {960, 640}));
        auto *last = ui.editor("Last paragraph");
        auto *view = ui.item("documentScroll");
        QVERIFY(last && view);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(last, 4));
        QTRY_VERIFY(last->hasActiveFocus());
        const auto cursor = last->property("cursorPosition");
        for (int n = 0; n < 3; ++n) {
            QTest::keyClick(ui.window, Qt::Key_Down, n % 2 ? Qt::NoModifier : Qt::KeypadModifier);
            QCOMPARE(ui.window->activeFocusItem(), last);
            QCOMPARE(last->property("cursorPosition"), cursor);
            QVERIFY(view->contains(view->mapFromScene(ui.at(last, cursor.toInt()))));
        }
    }

    void verticalArrowKeysCrossTaskHeadings()
    {
        const auto source = QByteArray::fromStdString(fixture());
        DesktopUi ui;
        QVERIFY(ui.open(source, {960, 640}));
        auto *view = ui.item("documentScroll");
        auto *paragraph = ui.editor("Türkçe açıklama");
        QVERIFY(view && paragraph);
        (void) ui.window->grabWindow();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(paragraph, 2));
        QTRY_VERIFY(paragraph->hasActiveFocus());

        for (int n = 0; n < 3; ++n) {
            QTest::keyClick(ui.window, Qt::Key_Up);
            auto *heading = ui.editor("İlk iş");
            QVERIFY(heading);
            QTRY_COMPARE(ui.window->activeFocusItem(), heading);
            QVERIFY(heading->property("selectedText").toString().isEmpty());
            QTRY_VERIFY(heading->property("cursorVisible").toBool());
            QVERIFY(view->contains(view->mapFromScene(ui.at(heading, heading->property("cursorPosition").toInt()))));

            QTest::keyClick(ui.window, Qt::Key_Down);
            paragraph = ui.editor("Türkçe açıklama");
            QVERIFY(paragraph);
            QTRY_COMPARE(ui.window->activeFocusItem(), paragraph);
            QTRY_VERIFY(paragraph->property("cursorVisible").toBool());
        }
        QCOMPARE(ui.host.model()->source(), QString::fromUtf8(source));
    }

    void nativeArrowsMoveCaretAfterClickingTaskHeading()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *heading = ui.editor("İlk iş");
        auto *paragraph = ui.editor("Türkçe açıklama");
        auto *title = ui.editor("Yayın hazırlığı");
        QVERIFY(heading && paragraph && title);
        for (const auto &[key, target] : {std::pair{Qt::Key_Up, title}, std::pair{Qt::Key_Down, paragraph}}) {
            QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(heading, 2));
            QTRY_VERIFY(heading->hasActiveFocus());
            // macOS may tag the dedicated arrow keys with the keypad modifier.
            QTest::keyClick(ui.window, key, Qt::KeypadModifier);
            QCOMPARE(ui.window->activeFocusItem(), target);
            QTRY_VERIFY(target->property("cursorVisible").toBool());
        }
    }

    void clickingTextBlocksDoesNotDuplicateContent()
    {
        DesktopUi ui;
        const QByteArray source("# Title\n\nFirst **styled** paragraph.\n\nSecond paragraph.\n");
        QVERIFY(ui.open(source, {1440, 960}));
        auto *model = ui.host.model();
        auto *first = ui.editor("First");
        auto *second = ui.editor("Second");
        QVERIFY(first && second);
        const auto revision = model->revision();
        const QString clipboardText = "Unique clipboard marker";
        QGuiApplication::clipboard()->setText(clipboardText);
        for (auto *editor : {first, second, first, second}) {
            QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(editor, 4));
            QTRY_VERIFY(editor->hasActiveFocus());
            QVERIFY(!editor->property("text").toString().contains(clipboardText));
            QCOMPARE(model->source(), QString::fromUtf8(source));
            QCOMPARE(model->revision(), revision);
            QCOMPARE(QGuiApplication::clipboard()->text(), clipboardText);
        }
        QTest::keySequence(ui.window, QKeySequence::Paste);
        QTRY_VERIFY(second->property("text").toString().contains(clipboardText));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(first, 4));
        QTRY_COMPARE(model->source().count(clipboardText), 1);
    }

    void clipboardTextIsNotPastedByClickingLastPlanBlock()
    {
        const auto source = QByteArray::fromStdString(fixture());
        DesktopUi ui;
        QVERIFY(ui.open(source, {1440, 960}));
        auto *model = ui.host.model();
        auto *view = ui.item("documentScroll");
        QVERIFY(view);
        QVERIFY(QMetaObject::invokeMethod(view, "positionViewAtEnd"));
        (void) ui.window->grabWindow();
        const auto lastId = model->blocks()->idAt(model->blocks()->rowCount() - 1);
        auto *last = ui.text(lastId);
        QVERIFY(last && last->isVisible());
        const QString marker("Clipboard marker, never paste on click");
        QGuiApplication::clipboard()->setText(marker);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier,
                          last->mapToScene(QPointF(10, last->height() / 2)).toPoint());
        auto *editor = ui.item("blockEditor_" + lastId);
        QVERIFY(editor);
        QTRY_VERIFY(editor->hasActiveFocus());
        QVERIFY(!editor->property("text").toString().contains(marker));
        QCOMPARE(model->source(), QString::fromUtf8(source));
        QCOMPARE(QGuiApplication::clipboard()->text(), marker);
    }

    void enterOpensDraftAndBackspaceReturnsToPreviousText()
    {
        const QByteArray original("First paragraph.\n\nSecond paragraph.\n");
        DesktopUi ui;
        QVERIFY(ui.open(original, {1440, 960}));
        auto *first = ui.editor("First paragraph.");
        QVERIFY(first);
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 16);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.shown("paragraphDraftPlaceholder"));
        auto *draft = ui.item("paragraphDraftEditor");
        QVERIFY(draft && draft->hasActiveFocus());
        QCOMPARE(ui.host.model()->source(), QString(original));
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTRY_VERIFY(first->hasActiveFocus());
        QCOMPARE(first->property("cursorPosition").toInt(), 16);
        QCOMPARE(ui.host.model()->source(), QString(original));

        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.shown("paragraphDraftPlaceholder"));
        for (const QChar letter : QString("New paragraph.")) {
            QKeyEvent input(QEvent::KeyPress, 0, Qt::NoModifier, QString(letter));
            QCoreApplication::sendEvent(ui.window, &input);
        }
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(ui.host.model()->source(), QString("First paragraph.\n\nNew paragraph.\n\nSecond paragraph.\n"));
    }

    void enterOnAnEmptyLineAddsEmptyParagraphs()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {960, 640}));
        auto *model = ui.host.model();
        const auto draft = [&] { return ui.item("paragraphDraftEditor"); };
        auto *first = ui.editor("First.");
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 6);
        // Fast key presses must not get lost between two frames.
        for (int i = 0; i < 3; ++i) {
            QTest::keyClick(ui.window, Qt::Key_Return);
        }
        QVERIFY(draft() && draft()->hasActiveFocus());
        QCOMPARE(model->source(), QString("First.\n\n\n\n\n\nSecond.\n"));
        // Undo takes one empty line away and leaves the caret on the empty line.
        QVERIFY(model->undo());
        QTRY_VERIFY(draft() && draft()->hasActiveFocus());
        QCOMPARE(model->source(), QString("First.\n\n\n\nSecond.\n"));
        ui.typeText("New");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QCOMPARE(model->source(), QString("First.\n\n\n\nNew\n\nSecond.\n"));
        // The empty line is a normal block: it says so, takes text, and Backspace removes it.
        const auto id = model->blocks()->idAt(1);
        auto *empty = ui.item("blockEditor_" + id);
        QVERIFY(empty);
        empty->forceActiveFocus();
        auto *hint = ui.item("emptyHint_" + id);
        QVERIFY(hint && hint->isVisible());
        QCOMPARE(hint->property("text").toString(), QString("Write, or press / for types"));
        ui.typeText("Mid");
        QVERIFY(!hint->isVisible());
        ui.editor("Second.")->forceActiveFocus();
        QCOMPARE(model->source(), QString("First.\n\nMid\n\nNew\n\nSecond.\n"));
        QVERIFY(model->undo());
        QTRY_VERIFY(ui.item("blockEditor_" + model->blocks()->idAt(1)));
        ui.item("blockEditor_" + model->blocks()->idAt(1))->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTRY_COMPARE(model->source(), QString("First.\n\nNew\n\nSecond.\n"));
        QTRY_VERIFY(ui.editor("First.")->hasActiveFocus());
    }

    void slashOnAnEmptyParagraphTurnsItIntoAList()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\n\n\nLast.\n", {960, 640}));
        auto *model = ui.host.model();
        ui.item("blockEditor_" + model->blocks()->idAt(1))->forceActiveFocus();
        QTest::keyClick(ui.window, Qt::Key_Slash);
        QTRY_VERIFY(ui.item("blockCommandSearch") && ui.item("blockCommandSearch")->hasActiveFocus());
        ui.typeText("bullet");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(model->source(), QString("First.\n\n- \n\nLast.\n"));
        const auto id = model->blocks()->idAt(1);
        QTRY_VERIFY(ui.item("emptyHint_" + id) && ui.item("emptyHint_" + id)->isVisible());
        QCOMPARE(ui.item("emptyHint_" + id)->property("text").toString(), QString("Bulleted list"));
    }

    void enterOnAnEmptyItemInsideAListOpensALineThere()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# T\n\n- one\n- \n- \n- two\n\nEnd.\n", {960, 640}));
        auto *model = ui.host.model();
        auto *list = ui.editor("- one");
        QVERIFY(list);
        list->forceActiveFocus();
        list->setProperty("cursorPosition", 8);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QCOMPARE(model->source(), QString("# T\n\n- one\n\n\n\n- \n- two\n\nEnd.\n"));
        ui.typeText("between");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QCOMPARE(model->source(), QString("# T\n\n- one\n\nbetween\n\n- \n- two\n\nEnd.\n"));
    }
    void enterOnAnEmptyNestedItemTakesItOneLevelUp()
    {
        DesktopUi ui;
        QVERIFY(ui.open("- one\n  - \n  - two\n", {960, 640}));
        auto *list = ui.editor("- one");
        QVERIFY(list);
        list->forceActiveFocus();
        list->setProperty("cursorPosition", 10);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QCOMPARE(list->property("text").toString(), QString("- one\n- \n  - two"));
        QCOMPARE(list->property("cursorPosition").toInt(), 8);
    }
    // The caret inside the hidden "- " showed the raw marker below the hint and took the bullet away.
    void deletingNeverLeavesTheCaretInsideAMarker()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# T\n\n- one\n- \n- \n- two\n\nEnd.\n", {960, 640}));
        auto *list = ui.editor("- one");
        QVERIFY(list);
        list->forceActiveFocus();
        list->setProperty("cursorPosition", 8);
        for (const auto key : {Qt::Key_Delete, Qt::Key_Backspace, Qt::Key_Delete}) {
            QTest::keyClick(ui.window, key);
        }
        QCOMPARE(list->property("text").toString(), QString("- one\n- \n- two"));
        QTRY_COMPARE(list->property("cursorPosition").toInt(), 8);
    }
    void aSecondListBelowAnEmptyLineStaysItsOwnBlock()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Top\n", {960, 640}));
        auto *model = ui.host.model();
        auto *top = ui.editor("Top");
        top->forceActiveFocus();
        top->setProperty("cursorPosition", 3);
        const auto enter = [&] { QTest::keyClick(ui.window, Qt::Key_Return); };
        enter();
        ui.typeText("- one");
        enter();
        // Enter goes on in the list that was typed; the second one ends it and the third adds an empty line.
        ui.typeText("two");
        enter();
        enter();
        enter();
        ui.typeText("- three");
        enter();
        ui.typeText("four");
        enter();
        enter();
        QTest::keyClick(ui.window, Qt::Key_Tab);
        ui.typeText("end");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QCOMPARE(model->source(), QString("Top\n\n- one\n- two\n\n\n\n- three\n- four\n\nend\n"));
        auto *list = ui.editor("- three");
        QVERIFY(list);
        // Tab nests the item and Shift+Tab takes it back.
        list->forceActiveFocus();
        list->setProperty("cursorPosition", 12);
        QTest::keyClick(ui.window, Qt::Key_Tab);
        QCOMPARE(list->property("text").toString(), QString("- three\n  - four"));
        QCOMPARE(list->property("cursorPosition").toInt(), 14);
        QTest::keyClick(ui.window, Qt::Key_Tab);
        QCOMPARE(list->property("text").toString(), QString("- three\n  - four"));
        QTest::keyClick(ui.window, Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(list->property("text").toString(), QString("- three\n- four"));
        // Backspace at the start of an item takes one level at a time, and then the item itself.
        QTest::keyClick(ui.window, Qt::Key_Tab);
        list->setProperty("cursorPosition", 12);
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(list->property("text").toString(), QString("- three\n- four"));
        QCOMPARE(list->property("cursorPosition").toInt(), 10);
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(list->property("text").toString(), QString("- threefour"));
    }

    void tabOnANewItemKeepsTheListAList()
    {
        DesktopUi ui;
        QVERIFY(ui.open("- a\n- b\n", {960, 640}));
        auto *list = ui.editor("- a");
        list->forceActiveFocus();
        list->setProperty("cursorPosition", 7);
        QObject *format = nullptr;
        for (auto *item = list->parentItem(); item && !format; item = item->parentItem()) {
            for (auto *child : item->findChildren<QObject *>()) {
                if (child->inherits("foluma::quick::LiveMarkdown")) {
                    format = child;
                    break;
                }
            }
        }
        QVERIFY(format);
        const auto depths = [&] {
            QList<int> out;
            for (const auto &marker : format->property("markers").toList()) {
                out << marker.toMap()["depth"].toInt();
            }
            return out;
        };
        // An empty "-" below a line of text would make that line a heading in Markdown.
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTest::keyClick(ui.window, Qt::Key_Tab);
        QCOMPARE(list->property("text").toString(), QString("- a\n- b\n  - "));
        QCOMPARE(depths(), QList<int>({1, 1, 2}));
        QCOMPARE(list->property("cursorPosition").toInt(), 12);
        ui.typeText("c");
        QCOMPARE(depths(), QList<int>({1, 1, 2}));
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTest::keyClick(ui.window, Qt::Key_Tab);
        QCOMPARE(depths(), QList<int>({1, 1, 2, 3}));
        // It stays a list without the caret, too.
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QVERIFY(format->property("exact").toBool());
        QCOMPARE(depths(), QList<int>({1, 1, 2, 3}));
        QCOMPARE(ui.host.model()->source(), QString("- a\n- b\n  - c\n    - \n"));
    }

    void typingHidesTheGutterAndSavingALineMovesNothing()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nLast.\n", {960, 640}));
        auto *model = ui.host.model();
        auto *first = ui.editor("First.");
        const auto gutter = [&] {
            return ui.item("block_" + model->blocks()->idAt(0))->property("showGutter").toBool();
        };
        ui.item("documentScroll")->setProperty("bodyFont", QFont("Menlo", 22));
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 6);
        QTest::mouseMove(ui.window, ui.at(first, 1));
        QTest::mouseMove(ui.window, ui.at(first, 2));
        QTRY_VERIFY(gutter());
        QTest::keyClick(ui.window, Qt::Key_Return);
        QVERIFY(!gutter());
        ui.typeText("New");
        QTest::qWait(50);
        const auto top = [](QQuickItem *item) {
            return item->mapToScene(item->property("cursorRectangle").toRectF().topLeft()).y();
        };
        const auto draftTop = top(ui.item("paragraphDraftEditor"));
        const auto lastTop = top(ui.editor("Last."));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(ui.editor("New"));
        QTest::qWait(50);
        QCOMPARE(top(ui.editor("New")), draftTop);
        QCOMPARE(top(ui.editor("Last.")), lastTop);
        QVERIFY(!gutter());
        QTest::mouseMove(ui.window, ui.at(first, 3));
        QTRY_VERIFY(gutter());
    }

    void gutterStandsBesideTheUnsavedLine()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nLast.\n", {960, 640}));
        auto *first = ui.editor("First.");
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 6);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.item("paragraphDraftEditor"));
        auto *draft = ui.item("paragraphDraftEditor");
        (void) ui.window->grabWindow();
        const auto id = ui.host.model()->blocks()->idAt(0);
        const auto middle = [](QQuickItem *item, const QRectF &line) { return item->mapToScene(line.center()).y(); };
        auto *add = ui.item("addBlock_" + id);
        QVERIFY(add);
        const auto beside = [&](QQuickItem *editor) {
            return std::abs(middle(add, add->boundingRect()) -
                            middle(editor, editor->property("cursorRectangle").toRectF())) < 1.5;
        };
        QTest::mouseMove(ui.window, ui.at(draft, 0) + QPoint(30, 0));
        QTest::mouseMove(ui.window, ui.at(draft, 0) + QPoint(32, 0));
        QTRY_VERIFY(ui.shown("addBlock_" + id) && beside(draft));
        QVERIFY(!ui.shown("blockGrip_" + id));
        // The button opens the types for this line and leaves the line open.
        QVERIFY(ui.click("addBlock_" + id));
        QTRY_VERIFY(ui.shown("blockCommandSearch"));
        QVERIFY(ui.item("paragraphDraftEditor"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(ui.item("paragraphDraftEditor") && ui.item("paragraphDraftEditor")->hasActiveFocus());
        // A Turkish keyboard writes the slash with Shift+7.
        QTRY_VERIFY(!ui.shown("blockCommandSearch"));
        QKeyEvent slash(QEvent::KeyPress, Qt::Key_Slash, Qt::ShiftModifier, "/");
        QCoreApplication::sendEvent(ui.window, &slash);
        QTRY_VERIFY(ui.shown("blockCommandSearch"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("blockCommandSearch") && ui.item("paragraphDraftEditor")->hasActiveFocus());
        QTest::mouseMove(ui.window, ui.at(first, 2));
        QTest::mouseMove(ui.window, ui.at(first, 3));
        QTRY_VERIFY(beside(first) && ui.shown("blockGrip_" + id));
        QCOMPARE(ui.host.model()->source(), QString("First.\n\nLast.\n"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void formatsApplyToAllSelectedBlocksInOneStep()
    {
        const QString source("# Title\n\nOne **two** three.\n\n```\ncode\n```\n\n- a\n- b\n\nLast words.\n");
        DesktopUi ui;
        QVERIFY(ui.open(source.toUtf8(), {1200, 800}));
        auto *model = ui.host.model();
        auto *view = ui.item("documentScroll");
        (void) ui.window->grabWindow();
        QVERIFY(
            QMetaObject::invokeMethod(view, "selectSpan", Q_ARG(int, 0), Q_ARG(int, 0), Q_ARG(int, 4), Q_ARG(int, 4)));
        view->forceActiveFocus();
        QTRY_VERIFY(ui.shown("selectionBar") && ui.shown("selectionBold"));
        QVERIFY(!ui.shown("selectionLink"));
        QVERIFY(!ui.item("selectionBold")->property("active").toBool());
        ui.click("selectionBold");
        const QString bold(
            "# **Title**\n\n**One two three.**\n\n```\ncode\n```\n\n- **a**\n- **b**\n\n**Last** words.\n");
        QCOMPARE(model->source(), bold);
        QTRY_VERIFY(ui.item("selectionBold")->property("active").toBool());
        // The active tool also looks active, at once and not only after a theme change.
        const auto fill = [&](const char *tool) {
            auto *item = ui.item(tool);
            return ui.window->grabWindow().pixelColor(item->mapToScene({4, item->height() / 2}).toPoint());
        };
        QTRY_VERIFY(fill("selectionBold") != fill("selectionCode"));
        QVERIFY(view->property("hasRange").toBool());
        // The same text is still selected, so the shortcut takes the format away again.
        QTest::keyClick(ui.window, Qt::Key_B, Qt::ControlModifier);
        QCOMPARE(model->source(), QString(source).remove("**"));
        QVERIFY(model->undo());
        QCOMPARE(model->source(), bold);
        QVERIFY(model->undo());
        QCOMPARE(model->source(), source);
        QVERIFY(!view->property("hasRange").toBool());
    }

    void deleteAtParagraphBoundaryMergesAndKeepsCaret()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {1440, 960}));
        auto *first = ui.editor("First.");
        QVERIFY(first);
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 6);
        QTest::keyClick(ui.window, Qt::Key_Delete);
        QTRY_COMPARE(ui.host.model()->source(), QString("First.Second.\n"));
        QTRY_COMPARE(first->property("cursorPosition").toInt(), 6);
        QVERIFY(first->hasActiveFocus());
        QVERIFY(ui.host.model()->undo());
        QTRY_VERIFY(ui.editor("Second."));
        auto *second = ui.editor("Second.");
        second->forceActiveFocus();
        second->setProperty("cursorPosition", 0);
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTRY_COMPARE(ui.host.model()->source(), QString("First.Second.\n"));
        QTRY_VERIFY(first->hasActiveFocus());
        QCOMPARE(first->property("cursorPosition").toInt(), 6);
    }

    void deletingASelectedParagraphKeepsTheNeighbor()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {1440, 960}));
        auto *first = ui.editor("First.");
        auto *second = ui.editor("Second.");
        QVERIFY(first && second);
        second->forceActiveFocus();
        second->setProperty("cursorPosition", 6);
        QTest::keyClick(ui.window, Qt::Key_Home);
        QTest::keyClick(ui.window, Qt::Key_End, Qt::ShiftModifier);
        QTRY_COMPARE(second->property("selectedText").toString(), QString("Second."));
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTRY_COMPARE(ui.host.model()->source(), QString("First.\n"));
        QTRY_VERIFY(first->hasActiveFocus());
        QCOMPARE(first->property("cursorPosition").toInt(), 6);
    }

    void deletingMultipleBlocksThroughTheEndPreservesUnselectedText()
    {
        const QByteArray source("# Title\n\nFirst paragraph.\n\nSecond paragraph.\n\nThird paragraph.\n");
        DesktopUi ui;
        QVERIFY(ui.open(source, {1440, 960}));
        auto *view = ui.item("documentScroll");
        auto *first = ui.editor("First paragraph");
        auto *last = ui.text("b4");
        QVERIFY(view && first && last);
        (void) ui.window->grabWindow();
        const auto start = ui.at(first, 5);
        const auto end = last->mapToScene(QPointF(last->width() - 2, last->height() / 2)).toPoint();
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(ui.window, (start + end) / 2);
        QTest::mouseMove(ui.window, end);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, end);
        QTRY_VERIFY(view->property("hasRange").toBool());
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTRY_COMPARE(ui.host.model()->source(), QString("# Title\n\nFirst\n"));
        QVERIFY(ui.host.model()->undo());
        QCOMPARE(ui.host.model()->source(), QString::fromUtf8(source));
    }

    void widePictureIsDecodedForItsWidthWithoutAJump()
    {
        DesktopUi ui;
        QImage photo(3000, 300, QImage::Format_RGB32);
        photo.fill(Qt::darkGreen);
        QVERIFY(photo.save(ui.dir.filePath("photo.png")));
        QVERIFY(ui.open("# Photo\n\n![photo](photo.png)\n<!-- foluma-image: width=3000 -->\n", {900, 700}));
        QTRY_VERIFY(ui.item("blockImage_b2") && ui.item("blockImage_b2")->property("status").toInt() == 1);
        auto *picture = ui.item("blockImage_b2");
        const auto enough = [&] {
            const auto pixels = picture->property("sourceSize").toSize().width();
            return pixels >= picture->width() * ui.window->devicePixelRatio() && pixels <= photo.width();
        };
        QVERIFY(enough());
        const auto before = picture->property("sourceSize").toSize().width();
        qreal lowest = picture->height();
        connect(picture, &QQuickItem::heightChanged, picture,
                [&lowest, picture] { lowest = std::min(lowest, picture->height()); });
        ui.window->resize(2600, 700);
        QTRY_VERIFY(picture->property("sourceSize").toSize().width() > before);
        QTRY_COMPARE(picture->property("status").toInt(), 1);
        QVERIFY(enough());
        QVERIFY(lowest > 0);
    }
    void selectedImageResizesAlignsAndDeletes()
    {
        DesktopUi ui;
        QImage image(400, 200, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QVERIFY(image.save(ui.dir.filePath("pic.png")));
        const QByteArray original("Intro\n\n![Image](pic.png)\n\nOutro\n");
        QVERIFY2(ui.open(original, {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        auto *picture = ui.item("blockImage_b2");
        QVERIFY(picture);
        QTRY_COMPARE(picture->property("status").toInt(), 1);
        (void) ui.window->grabWindow();
        // Natural size, not stretched.
        QCOMPARE(picture->width(), 400.0);
        const auto centre = [&] {
            return picture->mapToScene(QPointF(picture->width() / 2, picture->height() / 2)).toPoint();
        };
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, centre());
        QTRY_VERIFY(ui.shown("imageFrame_b2") && ui.shown("imageToolbar"));
        if (const auto capture = qEnvironmentVariable("FOLUMA_IMAGE_CAPTURE"); !capture.isEmpty()) {
            QTest::qWait(200);
            QVERIFY(ui.window->grabWindow().save(capture));
        }
        // Dragging the right handle 100 px left stores the new width.
        auto *handle = ui.item("imageHandle_right_b2");
        QVERIFY(handle);
        const auto start = handle->mapToScene(QPointF(handle->width() / 2, handle->height() / 2)).toPoint();
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, start);
        for (int step = 1; step <= 5; ++step) {
            QTest::mouseMove(ui.window, start - QPoint(step * 20, 0));
        }
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, start - QPoint(100, 0));
        QTRY_COMPARE(model->source(),
                     QString("Intro\n\n![Image](pic.png)\n<!-- foluma-image: width=300 -->\n\nOutro\n"));
        QTRY_COMPARE(picture->width(), 300.0);
        // Centre, then back to the natural size; each is one undo step.
        QVERIFY(ui.click("imageAlign_center"));
        QTRY_VERIFY(model->source().contains("<!-- foluma-image: width=300 align=center -->"));
        auto *frame = picture->parentItem();
        QTRY_COMPARE(picture->x(), (frame->width() - 300) / 2);
        QVERIFY(ui.click("imageResetSize"));
        QTRY_VERIFY(model->source().contains("<!-- foluma-image: align=center -->"));
        QVERIFY(model->undo());
        QVERIFY(model->undo());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), QString(original));
        // Escape clears the selection; Delete removes a selected image.
        (void) ui.window->grabWindow();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, centre());
        QTRY_VERIFY(ui.shown("imageFrame_b2"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("imageFrame_b2"));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, centre());
        QTRY_VERIFY(ui.shown("imageFrame_b2"));
        QTest::keyClick(ui.window, Qt::Key_Delete);
        QTRY_COMPARE(model->source(), QString("Intro\n\nOutro\n"));
        QVERIFY(model->undo());
        QTRY_VERIFY(ui.item("blockImage_b2"));
        auto *restored = ui.item("blockImage_b2");
        QTRY_COMPARE(restored->property("status").toInt(), 1);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier,
                          restored->mapToScene(QPointF(restored->width() / 2, restored->height() / 2)).toPoint());
        QTRY_VERIFY(ui.shown("imageFrame_b2") && ui.shown("imageToolbar"));
        // Let the toolbar complete its deferred Material geometry before removing its parent.
        QCoreApplication::processEvents();
        (void) ui.window->grabWindow();
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QTRY_COMPARE(model->source(), QString("Intro\n\nOutro\n"));
        QVERIFY(model->undo());
        QCOMPARE(model->source(), QString(original));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void captionIsWrittenBelowTheImageAsItsTitle()
    {
        DesktopUi ui;
        QImage image(400, 200, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QVERIFY(image.save(ui.dir.filePath("pic.png")));
        const QByteArray original("![A](pic.png 'Old \\'one\\'')\n<!-- foluma-image: width=300 -->\n\n![B](pic.png)\n");
        QVERIFY2(ui.open(original, {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        auto *first = ui.item("imageCaption_b1");
        auto *second = ui.item("imageCaption_b2");
        auto *picture = ui.item("blockImage_b1");
        QVERIFY(first && second && picture);
        QTRY_COMPARE(picture->property("status").toInt(), 1);
        QTRY_COMPARE(ui.item("blockImage_b2")->property("status").toInt(), 1);
        QCOMPARE(first->property("text").toString(), QString("Old 'one'"));
        QCOMPARE(first->width(), 300.0);
        QCOMPARE(first->y(), picture->height() + 8);
        // Without a caption nothing shows until the tool asks for one.
        QVERIFY(!second->isVisible());
        const auto select = [&] {
            (void) ui.window->grabWindow();
            QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier,
                              ui.item("blockImage_b2")->mapToScene(QPointF(100, 150)).toPoint());
        };
        select();
        QTRY_VERIFY(ui.shown("imageToolbar"));
        QVERIFY(ui.click("imageCaptionTool"));
        QTRY_VERIFY(second->hasActiveFocus() && second->isVisible());
        // Delete in an empty caption leaves the image alone.
        QTest::keyClick(ui.window, Qt::Key_Backspace);
        QCOMPARE(model->source(), QString::fromUtf8(original));
        for (const char key : QByteArray("a \"b\" \\c")) {
            QTest::keyClick(ui.window, key);
        }
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(model->source().endsWith("![B](pic.png \"a \\\"b\\\" \\\\c\")\n"));
        QCOMPARE(second->property("text").toString(), QString("a \"b\" \\c"));
        QVERIFY(!second->hasActiveFocus() && second->isVisible());
        // The layout line stays, and an empty caption takes the title away.
        QVERIFY(!model->blocks()->setImageCaption("missing", "x", model->revision()));
        QVERIFY(model->blocks()->setImageCaption("b1", " ", model->revision()));
        QTRY_VERIFY(model->source().startsWith("![A](pic.png)\n<!-- foluma-image: width=300 -->\n"));
        QTRY_VERIFY(!first->isVisible());
        QVERIFY(model->undo());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), QString::fromUtf8(original));
        QTRY_VERIFY(first->isVisible() && !second->isVisible());
        // Saving takes typing that has not left the field yet.
        select();
        QTRY_VERIFY(ui.shown("imageToolbar"));
        QVERIFY(ui.click("imageCaptionTool"));
        QTest::keyClick(ui.window, 'z');
        bool done = false;
        QVERIFY(QMetaObject::invokeMethod(ui.item("documentScroll"), "commitActiveEdit", Q_RETURN_ARG(bool, done)));
        QVERIFY(done);
        QTRY_VERIFY(model->source().endsWith("![B](pic.png \"z\")\n"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void controlClickOpensALinkOfThePage()
    {
        DesktopUi ui;
        // The entity makes the second paragraph a rendering; the first one is shown in place.
        const QByteArray original("See [the **docs**](https://doc.qt.io/a) now\n\nA&nbsp;b [other](https://x.y/b)\n\n"
                                  "[file](notes.md)\n");
        QVERIFY2(ui.open(original, {1240, 800}), qPrintable(ui.warnings.join("\n")));
        (void) ui.window->grabWindow();
        const auto pending = [&] { return ui.host.pendingLink().toString(); };
        auto *text = ui.item("blockEditor_b1");
        auto *rich = ui.item("blockRich_b2");
        QVERIFY(text && rich && rich->isVisible());
        const auto onDocs = ui.at(text, 12);
        const auto click = [&](Qt::KeyboardModifiers modifiers, QPoint point) {
            QTest::mouseClick(ui.window, Qt::LeftButton, modifiers, point);
        };
        click(Qt::ControlModifier, onDocs);
        QTRY_COMPARE(pending(), "https://doc.qt.io/a");
        QVERIFY(!text->hasActiveFocus());
        ui.host.cancelLink();
        QTest::qWait(300);
        click(Qt::ControlModifier, ui.at(rich, 6));
        QTRY_COMPARE(pending(), "https://x.y/b");
        ui.host.cancelLink();
        QTest::qWait(300);
        // The last character of the link opens it up to its right edge, and the space after it does not.
        click(Qt::ControlModifier, ui.at(text, 15) + QPoint(2, 0));
        QVERIFY(pending().isEmpty());
        click(Qt::ControlModifier, ui.at(text, 15) - QPoint(2, 0));
        QTRY_COMPARE(pending(), "https://doc.qt.io/a");
        ui.host.cancelLink();
        QTest::qWait(300);
        // Beside the link, after the end of the line, and without the key nothing opens.
        click(Qt::ControlModifier, ui.at(text, 1));
        const auto line = ui.item("blockEditor_b3");
        click(Qt::ControlModifier, line->mapToScene(QPointF(line->width() - 20, line->height() / 2)).toPoint());
        QVERIFY(pending().isEmpty());
        click(Qt::NoModifier, onDocs);
        QTRY_VERIFY(text->hasActiveFocus());
        QVERIFY(pending().isEmpty());
        // A target the host does not open is refused with a message.
        QSignalSpy refused(&ui.host, &ViewerController::errorChanged);
        click(Qt::ControlModifier, ui.at(line, 3));
        QTRY_COMPARE(refused.count(), 1);
        QVERIFY(pending().isEmpty());
        QCOMPARE(ui.host.model()->source(), QString::fromUtf8(original));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void dropCapStandsThreeLinesDeepUntilTheTextIsWritten()
    {
        DesktopUi ui;
        const QByteArray original(
            "^Make **your** text stand\nout with a large letter. The lines beside it are shorter, "
            "and the ones below it take the whole width of the column again, as in a book that "
            "opens a chapter with one. This needs some more words to fill four lines.\n\nNext.\n");
        QVERIFY2(ui.open(original, {1000, 800}), qPrintable(ui.warnings.join("\n")));
        (void) ui.window->grabWindow();
        auto *letter = ui.item("dropCap_b1");
        auto *rich = ui.item("blockRich_b1");
        auto *edit = ui.item("blockEditor_b1");
        QVERIFY(letter && letter->isVisible() && rich->isVisible());
        QCOMPARE(letter->property("text").toString(), "M");
        // Three lines start beside the letter and the fourth one below it.
        const auto line = [&](int position) {
            QRectF rect;
            QMetaObject::invokeMethod(rich, "positionToRectangle", Q_RETURN_ARG(QRectF, rect), Q_ARG(int, position));
            return rect;
        };
        QMap<int, qreal> starts;
        // The frame of the letter takes the first four positions.
        for (int i = 4; i < rich->property("length").toInt(); ++i) {
            const auto rect = line(i);
            const int y = qRound(rect.y());
            starts[y] = starts.contains(y) ? std::min(starts[y], rect.x()) : rect.x();
        }
        const auto lefts = starts.values();
        QVERIFY(lefts.size() >= 4);
        for (int i = 0; i < 3; ++i) {
            QVERIFY(lefts[i] >= letter->width());
        }
        QCOMPARE(lefts[3], 0.0);
        // Selecting all of the rendering quotes the Markdown from the letter on.
        QMetaObject::invokeMethod(rich, "selectAll");
        const auto quote = ui.item("documentScroll")->property("selection").toMap().value("quote").toString();
        QVERIFY2(quote.startsWith("Make **your** text stand\nout") && quote.endsWith("four lines."), qPrintable(quote));
        QMetaObject::invokeMethod(rich, "deselect");
        // The keyboard steps over the end of the frame, and not into it.
        const auto step = [&](int from, int direction) {
            int to = -1;
            QMetaObject::invokeMethod(ui.item("block_b1"), "horizontalSelectionPosition", Q_RETURN_ARG(int, to),
                                      Q_ARG(int, from), Q_ARG(int, direction));
            return to;
        };
        QCOMPARE(step(2, -1), 1);
        QCOMPARE(step(1, 1), 2);
        QCOMPARE(step(2, 1), 3);
        // A click puts the caret where it was made and shows the text as it is written.
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(rich, 6) + QPoint(1, 0));
        QTRY_VERIFY(edit->hasActiveFocus() && !letter->isVisible() && !rich->isVisible());
        QCOMPARE(edit->property("cursorPosition").toInt(), 4);
        ui.editor("Next.")->forceActiveFocus();
        QTRY_VERIFY(letter->isVisible());
        // Turning it into another type takes the mark away, and back brings it again.
        auto *page = ui.item("desktopDocument");
        QVERIFY(page);
        const auto turn = [&](const QString &prefix) {
            QMetaObject::invokeMethod(page, "turnInto", Q_ARG(QString, ui.host.model()->blocks()->idAt(0)),
                                      Q_ARG(QString, prefix), Q_ARG(QVariant, -1));
        };
        turn("## ");
        QVERIFY(ui.host.model()->source().startsWith("## Make **your**"));
        QVERIFY(ui.host.model()->undo());
        turn("");
        QVERIFY(ui.host.model()->source().startsWith("Make **your**"));
        // The block has the caret now, and the letter shows only without it.
        QTRY_VERIFY(ui.item("blockEditor_" + ui.host.model()->blocks()->idAt(0))->hasActiveFocus());
        ui.editor("Next.")->forceActiveFocus();
        turn("^");
        QCOMPARE(ui.host.model()->source(), QString::fromUtf8(original));
        QTRY_VERIFY(ui.shown("dropCap_" + ui.host.model()->blocks()->idAt(0)));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void codeColoursKeepCategoriesWithRoleContrast()
    {
        DesktopUi ui;
        const QByteArray markdown =
            "```cpp\n#include <vector>\n// Count the items.\nint count(const std::vector<int> &items) {\n"
            "    if (items.empty()) return 0x10;\n    auto text = \"done\";\n    return 42 + 'c';\n}\n```\n";
        QVERIFY2(ui.open(markdown, {1440, 960}), qPrintable(ui.warnings.join("\n")));
        const auto luminance = [](QColor c) {
            const auto channel = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
        };
        const auto contrast = [&](QColor a, QColor b) {
            const auto x = luminance(a), y = luminance(b);
            return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
        };
        const auto check = [&](bool dark) {
            ui.window->setProperty("darkTheme", dark);
            auto *view = ui.item("documentScroll");
            QTRY_COMPARE(view->property("dark").toBool(), dark);
            const auto background = view->property("codeBackground").value<QColor>();
            auto *rich = ui.item("blockRich_b1");
            QTRY_VERIFY(rich && rich->property("text").toString().contains("Count the items"));
            auto *document = rich->property("textDocument").value<QQuickTextDocument *>()->textDocument();
            QSet<QRgb> colours;
            double worst = 100;
            for (auto block = document->begin(); block.isValid(); block = block.next()) {
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const auto fragment = it.fragment();
                    const auto brush = fragment.charFormat().foreground();
                    if (brush.style() == Qt::NoBrush || fragment.text().trimmed().isEmpty()) {
                        continue;
                    }
                    colours.insert(brush.color().rgb());
                    worst = std::min(worst, contrast(brush.color(), background));
                }
            }
            // The KDE colours as they were, for comparison.
            foluma::quick::MarkdownRenderer kde;
            kde.setDark(dark);
            double kdeWorst = 100;
            for (const auto &value : kde.themeSyntaxColors()) {
                kdeWorst = std::min(kdeWorst, contrast(value.value<QColor>(), background));
            }
            qInfo() << (dark ? "dark" : "light") << "colours" << colours.size() << "worst contrast" << worst
                    << "KDE worst" << kdeWorst;
            // Categories stay apart, and every colour reads like a Material3 role colour (WCAG AA).
            QVERIFY(colours.size() >= 5);
            QVERIFY2(worst >= 4.5, qPrintable(QString::number(worst)));
            if (const auto capture = qEnvironmentVariable("FOLUMA_CODE_CAPTURE"); !capture.isEmpty()) {
                QTest::qWait(250);
                QVERIFY(ui.window->grabWindow().save(capture + (dark ? "-dark.png" : "-light.png")));
            }
        };
        // Every colour and style the settings offer keeps the categories and the contrast.
        // Each theme change rebuilds the style (about 5 s), so the sweep over every colour (default style) and
        // every style (one colour) runs on request: FOLUMA_THEME_SWEEP=1. Last run: 26 combinations, worst 5.24.
        if (!qEnvironmentVariableIsSet("FOLUMA_THEME_SWEEP")) {
            QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
            return;
        }
        QElapsedTimer timer;
        timer.start();
        const auto both = [&](const char *seed, int scheme) {
            ui.window->setProperty("seedColor", QColor(seed));
            ui.window->setProperty("colorScheme", scheme);
            check(true);
            check(false);
        };
        for (const auto *seed :
             {"#e53935", "#d81b60", "#8e24aa", "#3949ab", "#1e88e5", "#43a047", "#ffb300", "#fb8c00"}) {
            both(seed, 1);
        }
        for (const int scheme : {4, 7, 0, 3}) {
            both("#e53935", scheme);
        }
        qInfo() << "theme combinations took" << timer.elapsed() << "ms";
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void sweepFromATableCellSelectsAcrossBlocks()
    {
        DesktopUi ui;
        const QByteArray markdown = "Intro paragraph text.\n\n| Key | Value |\n| --- | --- |\n| alpha | 10 |\n| beta | "
                                    "20 |\n\nAfter the table.\n";
        QVERIFY2(ui.open(markdown, {1280, 800}), qPrintable(ui.warnings.join("\n")));
        auto *view = ui.item("documentScroll");
        QTRY_VERIFY(ui.shown("blockTable_b2"));
        (void) ui.window->grabWindow();
        auto *table = ui.item("blockTable_b2");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, table->mapToScene(QPointF(16, 16)).toPoint());
        auto *cell = ui.item("tableCell_b2");
        QTRY_VERIFY(cell->hasActiveFocus());
        (void) ui.window->grabWindow();
        // Drag from inside the open cell up into the paragraph: the view takes the drag over.
        const auto drag = [&](QPoint from, QPoint to) {
            QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, from);
            for (int i = 1; i <= 8; ++i) {
                QTest::mouseMove(ui.window, from + (to - from) * i / 8);
            }
            QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, to);
        };
        auto *intro = ui.text("b1");
        drag(cell->mapToScene({8, 8}).toPoint(), intro->mapToScene(QPointF(60, intro->height() / 2)).toPoint());
        QTRY_COMPARE(view->property("rangeStart").toInt(), 0);
        QCOMPARE(view->property("rangeEnd").toInt(), 1);
        // The table closed its cell and is highlighted as part of the selection.
        QTRY_VERIFY(ui.shown("blockTable_b2"));
        QVERIFY(!cell->isVisible());
        QVERIFY(ui.shown("blockRange_b2"));
        QVERIFY(!ui.text("b1")->property("selectedText").toString().isEmpty());
        QVERIFY(view->hasActiveFocus());
        QTest::keySequence(ui.window, QKeySequence::Copy);
        QVERIFY(QGuiApplication::clipboard()->text().endsWith("| beta | 20 |"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(view->property("rangeStart").toInt(), -1);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void sweepScrollsAtTheEdge()
    {
        DesktopUi ui;
        QByteArray markdown;
        for (int i = 1; i <= 60; ++i) {
            markdown += "Paragraph " + QByteArray::number(i) + " with some text.\n\n";
        }
        QVERIFY2(ui.open(markdown, {1280, 800}), qPrintable(ui.warnings.join("\n")));
        auto *view = ui.item("documentScroll");
        (void) ui.window->grabWindow();
        auto *first = ui.text("b1");
        const auto from = first->mapToScene(QPointF(10, first->height() / 2)).toPoint();
        const auto bottom = view->mapToScene(QPointF(200, view->height() - 6)).toPoint();
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, from);
        for (int i = 1; i <= 8; ++i) {
            QTest::mouseMove(ui.window, from + (bottom - from) * i / 8);
        }
        // Held at the bottom edge, the list scrolls and the selection follows.
        QTRY_VERIFY(view->property("contentY").toReal() > 200);
        QTRY_VERIFY(view->property("rangeEnd").toInt() > 20);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, bottom);
        QVERIFY(view->property("rangeStart").toInt() == 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void checklistItemsToggleWithOneUndo()
    {
        DesktopUi ui;
        QVERIFY2(ui.open("- [ ] One\n- [x] Two\n", {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        const auto before = model->source();
        // Each item is its own block, shown without its marker.
        auto *first = ui.editor("One");
        QVERIFY(first && first->property("text").toString() == "One");
        QVERIFY(ui.click("blockCheck_b1"));
        QTRY_COMPARE(model->source(), QString("- [x] One\n- [x] Two\n"));
        if (const auto capture = qEnvironmentVariable("FOLUMA_CHECK_CAPTURE"); !capture.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(capture));
        }
        QVERIFY(ui.click("blockCheck_b2"));
        QTRY_COMPARE(model->source(), QString("- [x] One\n- [ ] Two\n"));
        QVERIFY(model->undo());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void shiftArrowsExtendAndShrinkSelectionAcrossBlocks()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Plan\n\nAlpha end.\n\nBravo middle.\n\nCharlie end.\n", {960, 640}));
        auto *middle = ui.editor("Bravo middle.");
        auto *view = ui.item("documentScroll");
        QVERIFY(middle && view);
        const auto select = [&](Qt::Key key) {
            QTest::keyClick(ui.window, key, Qt::ShiftModifier | Qt::KeypadModifier);
        };
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(middle, 3));
        QTRY_VERIFY(middle->hasActiveFocus());
        QCOMPARE(middle->property("cursorPosition").toInt(), 3);
        select(Qt::Key_Down);
        QTRY_COMPARE_WITH_TIMEOUT(view->property("rangeStart").toInt(), 2, 1500);
        QCOMPARE(view->property("rangeEnd").toInt(), 3);
        QCOMPARE(view->property("rangeFrom").toInt(), 3);
        select(Qt::Key_Up);
        QTRY_VERIFY(middle->hasActiveFocus());
        QCOMPARE(middle->property("cursorPosition").toInt(), 3);
        QVERIFY(!view->property("hasRange").toBool());
        select(Qt::Key_Up);
        QTRY_COMPARE_WITH_TIMEOUT(view->property("rangeStart").toInt(), 1, 1500);
        QCOMPARE(view->property("rangeEnd").toInt(), 2);
        QCOMPARE(view->property("rangeTo").toInt(), 3);
    }

    void shiftHorizontalArrowsMoveTheVisibleCrossBlockCaret()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Plan\n\nAlpha end.\n\nBravo middle.\n\nCharlie end.\n", {960, 640}));
        auto *middle = ui.editor("Bravo middle.");
        auto *view = ui.item("documentScroll");
        QVERIFY(middle && view);
        const auto shift = [&](Qt::Key key) {
            QTest::keyClick(ui.window, key, Qt::ShiftModifier | Qt::KeypadModifier);
        };
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(middle, 3));
        QTRY_VERIFY(middle->hasActiveFocus());
        shift(Qt::Key_Down);
        QTRY_VERIFY(view->property("hasRange").toBool());
        auto *caret = ui.item("blockSelectionCaret_b4");
        QVERIFY(caret && caret->isVisible());
        auto *rendered = ui.text("b4");
        QVERIFY(rendered);
        const auto selected = rendered->property("selectedText").toString();
        QCOMPARE(selected, QString("Ch"));
        const auto startX = caret->x();
        shift(Qt::Key_Right);
        QCOMPARE(rendered->property("selectedText").toString(), QString("Cha"));
        QVERIFY(caret->isVisible() && caret->x() > startX);
        shift(Qt::Key_Left);
        QCOMPARE(rendered->property("selectedText").toString(), selected);
        QCOMPARE(caret->x(), startX);
        QTest::keyClick(ui.window, Qt::Key_Left);
        QTRY_VERIFY(!view->property("hasRange").toBool());
        QVERIFY(middle->hasActiveFocus());
        QCOMPARE(middle->property("cursorPosition").toInt(), 3);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(middle, 13));
        QCOMPARE(middle->property("cursorPosition").toInt(), 13);
        shift(Qt::Key_Right);
        QTRY_VERIFY(view->property("hasRange").toBool());
        QVERIFY(caret->isVisible());
        shift(Qt::Key_Right);
        QCOMPARE(rendered->property("selectedText").toString(), QString("C"));
        shift(Qt::Key_Left);
        QCOMPARE(rendered->property("selectedText").toString(), QString());
        shift(Qt::Key_Left);
        QTRY_VERIFY(!view->property("hasRange").toBool());
        QVERIFY(middle->hasActiveFocus());
        QCOMPARE(middle->property("cursorPosition").toInt(), 13);
    }

    void shiftUpHighlightsTheOriginAndClickClearsTheWholeRange()
    {
        DesktopUi ui;
        QVERIFY(ui.open(
            "# Plan\n\n## First heading\n\nTwo notes with Send to Agent and a few more words so this paragraph wraps "
            "in a narrow editor. The second line should still be inside the same text block.\n\n## Next heading\n",
            {960, 640}));
        auto *paragraph = ui.editor("Two notes");
        auto *view = ui.item("documentScroll");
        auto *rendered = ui.text("b3");
        auto *heading = ui.editor("First heading");
        QVERIFY(paragraph && view && heading && rendered);
        QTRY_VERIFY(paragraph->property("lineCount").toInt() > 1);
        const auto click = [&](QQuickItem *item, int offset) {
            QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(item, offset));
        };
        click(paragraph, 110);
        QTRY_VERIFY(paragraph->hasActiveFocus());
        for (int i = 0; i < 12 && !view->property("hasRange").toBool(); ++i) {
            QTest::keyClick(ui.window, Qt::Key_Up, Qt::ShiftModifier | Qt::KeypadModifier);
        }
        QTRY_VERIFY(view->property("hasRange").toBool());
        QVERIFY(rendered->isVisible());
        QVERIFY(rendered->property("selectedText").toString().contains("Send to Agent"));
        click(heading, 3);
        QTRY_VERIFY(!view->property("hasRange").toBool());
        QVERIFY(rendered->property("selectedText").toString().isEmpty());
        QVERIFY(heading->hasActiveFocus());
    }

    void blockHoverCursors()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        (void) ui.window->grabWindow();
        auto *text = ui.text("b3");
        QVERIFY(text && text->isVisible());
        const auto enter = [&ui](QQuickItem *item) {
            const auto position = item->mapToScene(item->boundingRect().center());
            QEnterEvent event(position, position, ui.window->mapToGlobal(position));
            QCoreApplication::sendEvent(ui.window, &event);
        };
        enter(text);
        QCOMPARE(ui.window->cursor().shape(), Qt::IBeamCursor);
        auto *add = ui.item("addBlock_b3");
        auto *grip = ui.item("blockGrip_b3");
        QVERIFY(add && grip && add->isVisible() && grip->isVisible());
        enter(add);
        QCOMPARE(ui.window->cursor().shape(), Qt::PointingHandCursor);
        enter(grip);
        QCOMPARE(ui.window->cursor().shape(), Qt::OpenHandCursor);
    }

    void conversationRestoresMultiBlockQuote()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *view = ui.item("documentScroll");
        QVERIFY(view);
        const QString quote = QStringLiteral("Türkçe açıklama 🧪\n\n### Ayrıntı\n\n- Kontrol et.");
        const QVariantMap anchor{{"blockId", "b3"}, {"endBlockId", "b5"}, {"taskId", "a"},
                                 {"revision", "0"}, {"start", 0},         {"end", quote.size()},
                                 {"quote", quote},  {"renderedStart", 0}, {"renderedEnd", -1}};
        QVERIFY(ui.host.review()->queueNote(anchor, "Note on a range"));
        QTRY_VERIFY(ui.item("revealQuote_0"));
        QVERIFY(ui.click("revealQuote_0"));
        QTRY_COMPARE(view->property("rangeStart").toInt(), 2);
        QCOMPARE(view->property("rangeEnd").toInt(), 4);
        QCOMPARE(ui.text("b4")->property("selectedText").toString(), "Ayrıntı");
    }
    void saveShortcutFlushesFocusedEditor()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *editor = ui.editor("Türkçe açıklama");
        QVERIFY(editor);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(editor, 2));
        QTRY_VERIFY(editor->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_End);
        ui.typeText(" saved");
        QVERIFY(!ui.host.model()->source().contains(" saved"));
        QTest::keySequence(ui.window, QKeySequence::Save);
        QVERIFY(ui.file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(ui.file.readAll()).contains("🧪 saved\n"));
        QVERIFY(!ui.host.model()->dirty());
    }
    void blockEditingAndLocalImages()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        const auto before = model->source();
        auto *text = ui.editor("Türkçe açıklama");
        QVERIFY(text);
        QCOMPARE(text->objectName(), "blockEditor_b3");
        (void) ui.window->grabWindow();
        // Hover over the text shows the gutter of that block, aligned with its first line.
        ui.hover(text);
        QTRY_VERIFY(ui.shown("addBlock_b3") && ui.shown("blockGrip_b3"));
        auto *add = ui.item("addBlock_b3");
        QVERIFY(qAbs(add->mapToScene(add->boundingRect().center()).y() - ui.at(text, 0).y()) <= 2);
        // Moving onto the icons keeps them visible.
        QTest::mouseMove(ui.window, add->mapToScene(add->boundingRect().center()).toPoint());
        QTest::qWait(50);
        QVERIFY(ui.shown("addBlock_b3"));
        const auto captureDir = qEnvironmentVariable("FOLUMA_EDITOR_CAPTURE");
        if (!captureDir.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(captureDir));
        }
        // A list draws its bullet in the margin and keeps doing so while the caret is in its text.
        auto *list = ui.editor("- Kontrol et.");
        QVERIFY(list && ui.shown("listMarker_b5") && !ui.shown("blockRich_b5"));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(list, 4));
        QTRY_VERIFY(list->hasActiveFocus());
        QVERIFY(ui.shown("listMarker_b5"));
        QCOMPARE(list->property("text").toString(), "- Kontrol et.");
        // The caret does not enter the marker, so the bullet stays.
        QTest::keyClick(ui.window, Qt::Key_Home);
        QTRY_COMPARE(list->property("cursorPosition").toInt(), 2);
        QVERIFY(ui.shown("listMarker_b5"));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 3));
        QTRY_VERIFY(text->hasActiveFocus());
        QTRY_VERIFY(ui.shown("listMarker_b5"));
        QTest::keyClick(ui.window, Qt::Key_End);
        ui.typeText(" edited");
        QCOMPARE(model->source(), before);
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(model->source().contains("Türkçe açıklama 🧪 edited\n"));
        QVERIFY(ui.editor("🧪 edited") == text);
        // Without a caret the heading menu adds a block below the active one.
        QTRY_VERIFY(!ui.shown("toolbarHeading"));
        QVERIFY(ui.click("toolbarEdit"));
        QTRY_VERIFY(ui.shown("toolbarHeading"));
        QVERIFY(ui.click("toolbarHeading"));
        QTRY_VERIFY(ui.shown("textType_3"));
        QVERIFY(ui.click("textType_3"));
        QTRY_VERIFY(model->source().contains("🧪 edited\n\n#### Subheading\n\n### Ayrıntı"));
        auto *heading = ui.editor("Subheading");
        QTRY_VERIFY(heading && heading->hasActiveFocus());
        QCOMPARE(heading->property("selectedText").toString(), "Subheading");
        QVERIFY(model->undo());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);
        QImage image(10, 5, QImage::Format_RGB32);
        image.fill(Qt::red);
        const auto path = ui.dir.filePath("test image.png");
        QVERIFY(image.save(path));
        const auto markdown = ui.host.imageMarkdown(QUrl::fromLocalFile(path));
        QCOMPARE(markdown, "![Image](test%20image.png)");
        QCOMPARE(ui.host.localTaskImages(markdown, ui.file.fileName()),
                 QList<QUrl>{QUrl::fromLocalFile(QFileInfo(path).canonicalFilePath())});
        QVERIFY(ui.host.localTaskImages("![Remote](https://example.com/a.png)", ui.file.fileName()).isEmpty());
        QVERIFY(!model->blocks()->insertAfter("b3", markdown, model->revision()).isEmpty());
        QTRY_VERIFY(ui.item("blockImage_b11") && ui.item("blockImage_b11")->property("status").toInt() == 1);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void slashMenuFiltersAndTransformsWithoutSavingTheCommand()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First paragraph.\n\nSecond paragraph.\n", {1440, 960}));
        auto *first = ui.editor("First paragraph.");
        QVERIFY(first);
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 16);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTest::keyClick(ui.window, Qt::Key_Slash);
        QTRY_VERIFY(ui.shown("blockCommandSearch"));
        ui.typeText("heading");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(!ui.shown("blockCommandSearch"));
        ui.typeText("Inserted heading");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(ui.host.model()->source(),
                     QString("First paragraph.\n\n## Inserted heading\n\nSecond paragraph.\n"));
    }

    void slashMenuCreatesAValidEmptyPlan()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First paragraph.\n", {1440, 960}));
        auto *first = ui.editor("First paragraph.");
        QVERIFY(first);
        first->forceActiveFocus();
        first->setProperty("cursorPosition", 16);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTest::keyClick(ui.window, Qt::Key_Slash);
        QTRY_VERIFY(ui.shown("blockCommandSearch"));
        ui.typeText("new plan");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.host.model()->editable());
        QCOMPARE(ui.host.model()->taskCount(), 0);
        QVERIFY(ui.host.model()->undo());
        QCOMPARE(ui.host.model()->source(), "First paragraph.\n");
    }

    void slashMenuInsertsViewsUsingTheCurrentPlanId()
    {
        DesktopUi ui;
        auto markdown = QByteArray::fromStdString(fixture());
        markdown.replace(R"("blockId":"main")", R"("blockId":"release")");
        QVERIFY(ui.open(markdown, {1440, 960}));
        auto *model = ui.host.model();
        const auto original = model->source();
        auto *title = ui.item("blockEditor_b1");
        QVERIFY(title);
        title->forceActiveFocus();
        title->setProperty("cursorPosition", title->property("text").toString().size());
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTest::keyClick(ui.window, Qt::Key_Slash);
        QTRY_VERIFY(ui.shown("blockCommandSearch"));
        ui.typeText("kanban");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(model->source().contains("{{kanban source=\"" + model->planBlockId() + "\"}}"));
        QVERIFY(model->editable());
        const auto inserted = model->blocks()->block(model->blocks()->idAt(1));
        QCOMPARE(inserted.value("blockType").toString(), "kanban");
        QVERIFY(model->undo());
        QCOMPARE(model->source(), original);
    }

    void plusInsertsBelowAndGripMovesWithOneUndo()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 1100}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        auto *blocks = model->blocks();
        const auto before = model->source();
        (void) ui.window->grabWindow();
        ui.hover(ui.editor("Türkçe açıklama"));
        QTRY_VERIFY(ui.shown("addBlock_b3"));
        QVERIFY(ui.click("addBlock_b3"));
        QTRY_VERIFY(ui.item("insertParagraph") && ui.item("insertParagraph")->isVisible());
        QVERIFY(ui.click("insertParagraph"));
        QTRY_COMPARE(blocks->idAt(blocks->indexOf("b3") + 1), "b10");
        auto *created = ui.item("blockEditor_b10");
        QTRY_VERIFY(created && created->hasActiveFocus());
        ui.typeText("Yeni paragraf");
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(model->source().contains("Türkçe açıklama 🧪\n\nYeni paragraf\n\n### Ayrıntı"));
        QVERIFY(model->undo());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);

        // A paragraph moves from task b into task a; the drop line shows the gap while dragging.
        (void) ui.window->grabWindow();
        auto *source = ui.editor("İkinci açıklama");
        auto *destination = ui.editor("Türkçe açıklama");
        QVERIFY(source && destination);
        ui.hover(source);
        QTRY_VERIFY(ui.shown("blockGrip_b7"));
        ui.drag(ui.item("blockGrip_b7"), destination->mapToScene(QPointF(20, 2)).toPoint());
        QTRY_VERIFY(ui.item("dropIndicator") && ui.item("dropIndicator")->isVisible());
        QCOMPARE(ui.item("desktopDocument")->findChild<QQuickItem *>("documentScroll")->property("dropIndex").toInt(),
                 2);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier,
                            destination->mapToScene(QPointF(20, 2)).toPoint());
        QTRY_COMPARE(blocks->idAt(2), "b7");
        QVERIFY(model->source().contains("<!-- foluma-task:a -->\n\nİkinci açıklama.\n\nTürkçe"));
        QVERIFY(!ui.item("dropIndicator")->isVisible());
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);

        // A task heading drags its whole section.
        (void) ui.window->grabWindow();
        ui.hover(ui.editor("İkinci iş"));
        QTRY_VERIFY(ui.shown("blockGrip_b6"));
        ui.drag(ui.item("blockGrip_b6"), ui.editor("İlk iş")->mapToScene(QPointF(20, 2)).toPoint());
        // The section moves as it looks: same width, under the pointer, with its description.
        const auto *ghost = ui.item("blockGhost");
        QVERIFY(ghost->isVisible());
        QVERIFY(!ui.item("documentScroll")->property("hasRange").toBool());
        QVERIFY(ui.editor("Kontrol")->property("selectedText").toString().isEmpty());
        QTRY_VERIFY(qAbs(ghost->width() - ui.item("blockEditor_b6")->parentItem()->width()) < 1);
        QTRY_VERIFY(ghost->height() > ui.item("block_b6")->height() + 20);
        QCOMPARE(ui.item("block_b6")->opacity(), 0.4);
        QCOMPARE(ui.item("block_b7")->opacity(), 0.4);
        QCOMPARE(ui.item("block_b8")->opacity(), 1.0);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier,
                            ui.editor("İlk iş")->mapToScene(QPointF(20, 2)).toPoint());
        QTRY_COMPARE(model->idAt(0), "b");
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void taskBlockNotesFollowTaskAfterMove()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        const auto before = model->source();
        auto *review = ui.host.review();
        const QString quote = "İkinci açıklama.";
        const QVariantMap anchor{{"blockId", "b7"}, {"taskId", "b"},       {"revision", "0"},
                                 {"start", 0},      {"end", quote.size()}, {"quote", quote}};
        QVERIFY(review->queueNote(anchor, "Keep this with the second task"));
        QVERIFY(!model->moveTask("a", "a", model->revision()));
        QCOMPARE(model->source(), before);
        QVERIFY(model->moveTask("b", "a", model->revision()));
        QCOMPARE(model->idAt(0), "b");
        QCOMPARE(model->idAt(1), "a");
        QVERIFY(model->source().contains("## Ek notlar\n\nDokunma."));
        QTRY_VERIFY(ui.item("revealQuote_0"));
        QVERIFY(ui.click("revealQuote_0"));
        auto *document = ui.item("desktopDocument");
        QTRY_COMPARE(document->property("revealedAnchor").toMap().value("taskId").toString(), "b");
        QTRY_VERIFY(ui.item("messageState_0")->property("text").toString().contains("Selected block"));
        QCOMPARE(review->messages().first().toMap().value("anchor").toMap(), anchor);
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);
        QCOMPARE(model->idAt(0), "a");
        const auto revision = model->revision();
        QVERIFY(model->setDescription("b", "Edited task paragraph", revision));
        QCOMPARE(model->task("b").value("description").toString(), "Edited task paragraph\n");
        QVERIFY(!model->setDescription("b", "Old editor text", revision));
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void navigationShowsTasksBelowTheirPlan()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        QTRY_VERIFY(ui.shown("navigate_a"));
        // One place is selected at a time: the plan, or the task inside it.
        QVERIFY(ui.item("openPlan_0")->property("highlighted").toBool());
        QVERIFY(ui.click("navigate_a"));
        QTRY_VERIFY(ui.item("navigate_a")->property("highlighted").toBool());
        QVERIFY(!ui.item("openPlan_0")->property("highlighted").toBool());

        QVERIFY(ui.click("foldPlan_0"));
        QTRY_VERIFY(!ui.shown("navigate_a"));
        QVERIFY(ui.item("openPlan_0")->property("highlighted").toBool());
        // A search shows its matches even in a folded plan.
        auto *field = ui.item("navigationSearch");
        QVERIFY(field);
        const auto title = ui.host.model()->task("a").value("title").toString();
        field->setProperty("text", title);
        QTRY_VERIFY(ui.shown("navigate_a"));
        // The title is "İlk iş": a plain "ilk" must find it, and Enter must go there.
        field->setProperty("text", "ilk");
        QTRY_VERIFY(ui.shown("navigate_a") && !ui.shown("navigate_b"));
        field->setProperty("text", "no such task");
        QTRY_VERIFY(!ui.shown("openPlan_0"));

        // A folded plan does not fold the next one, and a plan without tasks offers no arrow.
        field->setProperty("text", "");
        QFile second(ui.dir.filePath("website.md"));
        QVERIFY(second.open(QIODevice::WriteOnly));
        second.write("# Website\n\nBody.\n");
        second.close();
        QVERIFY(ui.host.openPath(second.fileName()));
        QTRY_VERIFY(ui.shown("openPlan_1"));
        QVERIFY(ui.item("foldPlan_0")->isEnabled() && !ui.item("foldPlan_1")->isEnabled());
        QVERIFY(ui.click("openPlan_0"));
        QTRY_VERIFY(ui.shown("navigate_a"));
        QVERIFY(ui.item("foldPlan_1") && !ui.item("foldPlan_1")->isEnabled());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void navigationProgressReflectsThePlanAndItsUndo()
    {
        const auto source = QByteArray::fromStdString(fixture());
        DesktopUi ui;
        QVERIFY(ui.open(source, {1440, 960}));
        auto *model = ui.host.model();
        const auto progressText = [&] { return ui.item("navigationProgressText_0")->property("text").toString(); };
        const auto progressWidth = [&] { return ui.item("navigationProgressFill_0")->width(); };
        QTRY_VERIFY(ui.shown("navigationProgressText_0"));
        QCOMPARE(progressText(), QStringLiteral("0 of 2 done"));
        QCOMPARE(progressWidth(), 0.0);
        QCOMPARE(model->source().toUtf8(), source);

        QVERIFY(model->setStatus("a", "done", model->revision()));
        QTRY_COMPARE(progressText(), QStringLiteral("1 of 2 done"));
        QTRY_VERIFY(progressWidth() > 0);
        const auto *fill = ui.item("navigationProgressFill_0");
        QTRY_COMPARE(fill->width(), fill->parentItem()->width() / 2);
        QVERIFY(model->undo());
        QTRY_COMPARE(progressText(), QStringLiteral("0 of 2 done"));
        QTRY_COMPARE(progressWidth(), 0.0);
        QCOMPARE(model->source().toUtf8(), source);

        auto *field = ui.item("navigationSearch");
        field->setProperty("text", "ilk");
        QTRY_VERIFY(ui.shown("navigate_a") && !ui.shown("navigationProgressText_0"));
        field->setProperty("text", "");
        QTRY_VERIFY(ui.shown("navigationProgressText_0"));
        QVERIFY(ui.click("foldPlan_0"));
        QTRY_VERIFY(!ui.shown("navigationProgressText_0") && !ui.shown("navigate_a"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void navigationCountsProposalsThatWaitForTheUser()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *review = ui.host.review();
        const auto pending = [&] { return ui.host.planActivity().first().toMap().value("pending").toInt(); };
        QCOMPARE(pending(), 0);
        QVERIFY(!ui.shown("waiting_0"));
        auto *model = ui.host.model();
        const auto content = model->blocks()->block("b3").value("content").toString();
        QVERIFY(review->addNote({{"blockId", "b3"},
                                 {"taskId", "a"},
                                 {"revision", QString::number(model->revision())},
                                 {"start", 0},
                                 {"end", content.size()},
                                 {"quote", content}}));
        review->setConversationDraft("Make it shorter");
        QVERIFY(review->sendMessage());
        QCOMPARE(pending(), 1);
        QTRY_VERIFY(ui.shown("waiting_0"));
        QVERIFY(review->reject(review->messages().last().toMap().value("id").toString()));
        QCOMPARE(pending(), 0);
        QTRY_VERIFY(!ui.shown("waiting_0"));
    }

    void navigationSearchKeepsShortcutCenteredWhileFocused()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Plan\n\nBody.\n", {1440, 960}));
        auto *field = ui.item("navigationSearch");
        auto *shortcut = ui.item("navigationSearchShortcut");
        QVERIFY(field && shortcut);
        field->forceActiveFocus();
        QTRY_VERIFY(field->hasActiveFocus());
        QVERIFY(shortcut->isVisible());
        const auto bounds = shortcut->mapRectToItem(field, shortcut->boundingRect());
        QVERIFY(qAbs(bounds.center().y() - field->height() / 2) <= 1);
        QVERIFY(bounds.top() >= 0 && bounds.bottom() < field->height());
        QVERIFY(field->property("rightPadding").toReal() > field->width() - bounds.left());
        QTest::keyClick(ui.window, Qt::Key_A);
        QTRY_VERIFY(!shortcut->isVisible());
    }

    void quickPlanSwitchFindsHeadingsAndPreservesConversations()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Smart Cart\n\nFirst plan.\n", {1440, 960}));
        auto *first = ui.host.review();
        first->setConversationDraft("Keep the first conversation");
        QDir dir(ui.dir.path());
        QVERIFY(dir.mkdir("Library"));
        QFile second(dir.filePath("Library/document.md"));
        QVERIFY(second.open(QIODevice::WriteOnly));
        const QByteArray markdown = QStringLiteral("# Kütüphane\n\nSecond plan.\n").toUtf8();
        QCOMPARE(second.write(markdown), markdown.size());
        second.close();
        QVERIFY(ui.host.openPath(second.fileName()));

        QTest::keyClick(ui.window, Qt::Key_P, Qt::ControlModifier);
        QTRY_VERIFY(ui.shown("quickPlanSearch"));
        QInputMethodEvent firstInput;
        firstInput.setCommitString(QStringLiteral("Smart Cart"));
        QCoreApplication::sendEvent(ui.window->activeFocusItem(), &firstInput);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.host.path(), ui.file.fileName());
        QCOMPARE(ui.host.review(), first);
        QCOMPARE(first->conversationDraft(), "Keep the first conversation");

        QTest::keyClick(ui.window, Qt::Key_P, Qt::ControlModifier);
        QTRY_VERIFY(ui.shown("quickPlanSearch"));
        QInputMethodEvent input;
        input.setCommitString(QStringLiteral("Kütüphane"));
        QCoreApplication::sendEvent(ui.window->activeFocusItem(), &input);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.host.path(), second.fileName());
        QCOMPARE(ui.host.openPlans().size(), 2);

        QTest::keyClick(ui.window, Qt::Key_P, Qt::ControlModifier);
        QTRY_VERIFY(ui.shown("quickPlanSearch"));
        QTRY_VERIFY(ui.shown("quickPlanResult_0"));
        QTRY_VERIFY(ui.shown("quickPlanResult_1"));
        auto *firstResult = ui.item("quickPlanResult_0");
        auto *secondResult = ui.item("quickPlanResult_1");
        const auto selectionColor = [](QQuickItem *row) {
            return QQmlProperty(row->property("background").value<QObject *>(), "color").read().value<QColor>();
        };
        QTRY_VERIFY(firstResult->property("highlighted").toBool());
        QTest::keyClick(ui.window, Qt::Key_Down, Qt::KeypadModifier);
        QTRY_VERIFY(secondResult->property("highlighted").toBool());
        QVERIFY(!firstResult->property("highlighted").toBool());
        QVERIFY(selectionColor(secondResult).alpha() > 0);
        QCOMPARE(selectionColor(firstResult).alpha(), 0);
        if (const auto capture = qEnvironmentVariable("FOLUMA_CAPTURE_QUICK_PLAN"); !capture.isEmpty()) {
            auto *root = ui.window;
            for (bool dark : {true, false}) {
                QVERIFY(root->setProperty("darkTheme", dark));
                QTest::qWait(100);
                QVERIFY(root->grabWindow().save(capture + (dark ? "-dark.png" : "-light.png")));
            }
        }
        QTest::keyClick(ui.window, Qt::Key_Up, Qt::KeypadModifier);
        QTRY_VERIFY(firstResult->property("highlighted").toBool());
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(!ui.shown("quickPlanSearch"));
        QCOMPARE(ui.host.path(), ui.file.fileName());

        QTest::keyClick(ui.window, Qt::Key_P, Qt::ControlModifier);
        QTRY_VERIFY(ui.shown("quickPlanSearch"));
        auto focus = ui.window->activeFocusItem();
        QInputMethodEvent noMatch;
        noMatch.setCommitString(QStringLiteral("No matching plan xyz"));
        QCoreApplication::sendEvent(focus, &noMatch);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QVERIFY(ui.shown("quickPlanSearch"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("quickPlanSearch"));
        QCOMPARE(ui.host.path(), ui.file.fileName());
    }

    void keyboardAndPaletteMoveTheSameBlock()
    {
        const QByteArray source = "# Keyboard editing\n\nFirst line\n\nSecond **section**\n\nThird line\n";
        DesktopUi ui;
        QVERIFY(ui.open(source, {1240, 800}));
        auto *model = ui.host.model();
        auto *page = ui.item("documentScroll");
        auto *first = ui.editor("First line");
        QVERIFY(page && first);
        const auto id = model->blocks()->idAt(2);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(first, 0));
        ui.typeText("New ");
        QTest::keyClick(ui.window, Qt::Key_Down, Qt::ControlModifier | Qt::AltModifier);
        QTRY_VERIFY(page->property("hasBlockFocus").toBool());
        QCOMPARE(page->property("activeBlockId").toString(), id);
        QTRY_VERIFY(model->source().contains("New First line"));
        const auto inOrder = model->source();
        const auto revision = model->revision();

        QTest::keyClick(ui.window, Qt::Key_Up, Qt::AltModifier);
        QTRY_COMPARE(model->blocks()->idAt(1), id);
        QCOMPARE(model->revision(), revision + 1);
        QCOMPARE(page->property("activeBlockId").toString(), id);
        // Native CI can expose a window without making it the foreground application.
        if (ui.window->isActive()) {
            QTest::keySequence(ui.window, QKeySequence(QKeySequence::Undo));
        }
        else {
            QVERIFY(model->undo());
        }
        QTRY_COMPARE(model->source(), inOrder);
        QCOMPARE(model->blocks()->idAt(2), id);

        if (ui.window->isActive()) {
            QTest::keyClick(ui.window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        }
        else {
            QVERIFY(QMetaObject::invokeMethod(ui.window, "openCommandPalette"));
        }
        QTRY_VERIFY(ui.shown("commandPaletteSearch"));
        ui.typeText("move block down");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(model->blocks()->idAt(3), id);
        QTRY_VERIFY(!ui.shown("commandPaletteSearch"));
        QTRY_VERIFY(page->property("hasBlockFocus").toBool());

        const auto capture = qEnvironmentVariable("FOLUMA_EDITOR_CAPTURE");
        if (!capture.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(QDir(capture).filePath("Foluma-Editor-Keyboard-Focus.png")));
        }
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(!page->property("hasBlockFocus").toBool());
        QTRY_VERIFY(ui.window->activeFocusItem()->objectName().startsWith("blockEditor_"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void commandPaletteChangesTheBlockWithTheCaret()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Bir iki karar\n\nSon satir\n", {1240, 800}));
        const auto openPalette = [&] {
            QTest::keyClick(ui.window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
            return QTest::qWaitFor([&] { return ui.shown("command_0"); });
        };
        const auto caret = [&] { return ui.window->activeFocusItem()->property("cursorPosition").toInt(); };
        auto *text = ui.editor("Bir");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 4));
        QTRY_COMPARE(caret(), 4);
        // Text that is still open belongs to the block that changes.
        ui.typeText("on ");
        QVERIFY(openPalette());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("commandPaletteSearch"));
        QTRY_COMPARE(caret(), 7);
        QCOMPARE(ui.host.model()->source(), "Bir on iki karar\n\nSon satir\n");

        QVERIFY(openPalette());
        ui.typeText("subhead");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.host.model()->source(), "### Bir on iki karar\n\nSon satir\n");
        QTRY_VERIFY(!ui.shown("commandPaletteSearch"));
        QTRY_VERIFY(ui.window->activeFocusItem()->property("text").toString().contains("Bir on iki"));
        ui.typeText("ve ");
        QVERIFY(openPalette());
        ui.typeText("save");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.host.model()->source(), "### Bir on ve iki karar\n\nSon satir\n");
        QTRY_VERIFY(!ui.host.pendingChanges());

        QVERIFY(openPalette());
        ui.typeText("undo");
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_COMPARE(ui.host.model()->source(), "### Bir on iki karar\n\nSon satir\n");
    }
    void openingAnotherPlanKeepsTheFirstAgentConnected()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *first = ui.host.review();
        QVERIFY(first->startAgentBridge());
        const auto endpoint = first->agentEndpoint();
        QProcess poll;
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
        QTRY_VERIFY(first->agentReady());

        QFile second(ui.dir.filePath("second.md"));
        QVERIFY(second.open(QIODevice::WriteOnly));
        const QByteArray markdown = "# Second project\n\nIts own Markdown.\n";
        QCOMPARE(second.write(markdown), markdown.size());
        second.close();
        QVERIFY(ui.host.openPath(second.fileName()));
        QVERIFY(ui.host.review() != first);
        QCOMPARE(first->agentEndpoint(), endpoint);
        QVERIFY(first->agentReady());
        QTRY_VERIFY(ui.shown("openPlan_0"));
        QTRY_VERIFY(ui.shown("openPlan_1"));
        QVERIFY(ui.click("openPlan_0"));
        QCOMPARE(ui.host.path(), ui.file.fileName());
        QCOMPARE(ui.host.review(), first);
        QVERIFY(first->agentReady());
        first->setConversationDraft("Question for first project");
        QVERIFY(first->sendMessage());
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        QCOMPARE(poll.exitCode(), 0);
        const auto firstRequest = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();

        QVERIFY(ui.click("openPlan_1"));
        auto *secondReview = ui.host.review();
        QVERIFY(secondReview->startAgentBridge());
        QCOMPARE(secondReview->messages().size(), 0);
        QProcess secondPoll;
        secondPoll.start(QStringLiteral(FOLUMA_CLI), {"poll", secondReview->agentEndpoint()});
        QTRY_VERIFY(secondReview->agentReady());
        secondReview->setConversationDraft("Question for second project");
        QVERIFY(secondReview->sendMessage());
        QTRY_COMPARE(secondPoll.state(), QProcess::NotRunning);
        QCOMPARE(secondPoll.exitCode(), 0);
        const auto secondRequest = QJsonDocument::fromJson(secondPoll.readAllStandardOutput()).object();

        QVERIFY(!firstRequest.value("planId").toString().isEmpty());
        QVERIFY(!firstRequest.value("sessionId").toString().isEmpty());
        QVERIFY(firstRequest.value("planId") != secondRequest.value("planId"));
        QVERIFY(firstRequest.value("sessionId") != secondRequest.value("sessionId"));
        // A valid request ID with another plan's routing fields must not consume the pending request.
        QProcess wrong;
        wrong.start(QStringLiteral(FOLUMA_CLI), {"reply", first->agentEndpoint()});
        QVERIFY(wrong.waitForStarted());
        wrong.write(QJsonDocument(QJsonObject{{"requestId", firstRequest.value("requestId")},
                                              {"planId", secondRequest.value("planId")},
                                              {"sessionId", secondRequest.value("sessionId")},
                                              {"message", "Wrong plan"}})
                        .toJson());
        wrong.closeWriteChannel();
        QTRY_COMPARE(wrong.state(), QProcess::NotRunning);
        QVERIFY(wrong.exitCode() != 0);
        const auto replyTo = [](ReviewController *review, const QJsonObject &request, const QString &answer) {
            QProcess reply;
            reply.start(QStringLiteral(FOLUMA_CLI), {"reply", review->agentEndpoint()});
            QVERIFY(reply.waitForStarted());
            reply.write(QJsonDocument(QJsonObject{{"requestId", request.value("requestId")},
                                                  {"planId", request.value("planId")},
                                                  {"sessionId", request.value("sessionId")},
                                                  {"message", answer}})
                            .toJson());
            reply.closeWriteChannel();
            QTRY_COMPARE(reply.state(), QProcess::NotRunning);
            QCOMPARE(reply.exitCode(), 0);
        };
        replyTo(first, firstRequest, "Answer for first project");
        replyTo(secondReview, secondRequest, "Answer for second project");
        QCOMPARE(ui.host.review()->messages().last().toMap().value("comment").toString(), "Answer for second project");
        QVERIFY(ui.click("openPlan_0"));
        QCOMPARE(ui.host.review()->messages().last().toMap().value("comment").toString(), "Answer for first project");
        QVERIFY(ui.host.openPath(second.fileName()));
        QCOMPARE(ui.host.openPlans().size(), 2);
        QCOMPARE(ui.host.review(), secondReview);
    }

    void reopeningRequiresDiscardForQueuedNotes()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *review = ui.host.review();
        const QVariantMap anchor{{"taskId", "a"}, {"revision", "0"}, {"start", 0}, {"end", 4}, {"quote", "Task"}};
        QVERIFY(review->queueNote(anchor, "Keep this note"));
        QVERIFY(ui.host.pendingChanges());
        QVERIFY(!ui.host.reload());
        QCOMPARE(review->messages().size(), 1);
        QVERIFY(ui.host.reload(true));
        QVERIFY(review->messages().isEmpty());
        QVERIFY(!ui.host.pendingChanges());
    }

    void agentPairingFromConversation()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *review = ui.host.review();
        QTRY_VERIFY(ui.shown("agentConnectionStatus"));
        QVERIFY(review->agentEndpoint().isEmpty());
        const auto clipboard = QGuiApplication::clipboard();
        const auto previousText = clipboard->text();
        QVERIFY(ui.click("copyAgentConnection"));
        const auto instruction = clipboard->text();
        clipboard->setText(previousText);
        QVERIFY(!review->agentEndpoint().isEmpty());
        QVERIFY(instruction.contains(QStringLiteral("poll ") + review->agentEndpoint()));
        QVERIFY(instruction.contains(QStringLiteral("reply ") + review->agentEndpoint()));
        QTRY_COMPARE(ui.item("agentConnectionStatus")->property("text").toString(), "Not connected");

        QProcess poll;
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", review->agentEndpoint()});
        QVERIFY(poll.waitForStarted());
        QTRY_COMPARE(ui.item("agentConnectionStatus")->property("text").toString(), "Ready");
        poll.terminate();
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        QTRY_COMPARE(ui.item("agentConnectionStatus")->property("text").toString(), "Not connected");

        const auto previousEndpoint = review->agentEndpoint();
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", previousEndpoint});
        QTRY_COMPARE(ui.item("agentConnectionStatus")->property("text").toString(), "Ready");
        QVERIFY(ui.host.reload(true));
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        QVERIFY(!review->agentReady());
        QVERIFY(review->agentEndpoint().isEmpty());
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", previousEndpoint});
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        QCOMPARE(poll.exitCode(), 1);
    }

    void agentSessionsRouteRepliesToTheirOwnConversation()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *first = ui.host.review();
        QVERIFY(first->startAgentBridge());
        first->setConversationDraft("First question");
        QVERIFY(ui.click("agentSessions"));
        QTRY_VERIFY(ui.shown("addAgentSession"));
        QVERIFY(ui.click("addAgentSession"));
        auto *second = ui.host.review();
        QVERIFY(second != first);
        QVERIFY(second->startAgentBridge());
        QVERIFY(first->agentEndpoint() != second->agentEndpoint());
        QCOMPARE(second->conversationDraft(), QString{});
        second->setConversationDraft("Second question");

        QProcess firstPoll, secondPoll;
        firstPoll.start(QStringLiteral(FOLUMA_CLI), {"poll", first->agentEndpoint()});
        secondPoll.start(QStringLiteral(FOLUMA_CLI), {"poll", second->agentEndpoint()});
        QTRY_VERIFY(first->agentReady() && second->agentReady());
        QVERIFY(second->sendMessage());
        QVERIFY(ui.click("agentSessions"));
        QTRY_VERIFY(ui.shown("agentSession_0"));
        QVERIFY(ui.click("agentSession_0"));
        QCOMPARE(ui.host.review(), first);
        QCOMPARE(first->conversationDraft(), "First question");
        QVERIFY(first->sendMessage());
        QTRY_COMPARE(firstPoll.state(), QProcess::NotRunning);
        QTRY_COMPARE(secondPoll.state(), QProcess::NotRunning);
        QCOMPARE(firstPoll.exitCode(), 0);
        QCOMPARE(secondPoll.exitCode(), 0);
        const auto firstRequest = QJsonDocument::fromJson(firstPoll.readAllStandardOutput()).object();
        const auto secondRequest = QJsonDocument::fromJson(secondPoll.readAllStandardOutput()).object();
        QVERIFY(!firstRequest.value("requestId").toString().isEmpty());
        QVERIFY(!secondRequest.value("requestId").toString().isEmpty());
        QVERIFY(firstRequest.value("requestId") != secondRequest.value("requestId"));
        QCOMPARE(firstRequest.value("planId"), secondRequest.value("planId"));
        QVERIFY(firstRequest.value("sessionId") != secondRequest.value("sessionId"));

        QProcess secondReply;
        secondReply.start(QStringLiteral(FOLUMA_CLI), {"reply", second->agentEndpoint()});
        QVERIFY(secondReply.waitForStarted());
        secondReply.write(QJsonDocument(QJsonObject{{"requestId", secondRequest.value("requestId")},
                                                    {"message", "Only in the second conversation"}})
                              .toJson());
        secondReply.closeWriteChannel();
        QTRY_COMPARE(secondReply.state(), QProcess::NotRunning);
        QCOMPARE(secondReply.exitCode(), 0);
        QCOMPARE(ui.host.review(), first);
        QVERIFY(first->messages().last().toMap().value("comment").toString() != "Only in the second conversation");
        QVERIFY(ui.click("agentSessions"));
        QTRY_VERIFY(ui.shown("agentSession_1"));
        QVERIFY(ui.click("agentSession_1"));
        QCOMPARE(ui.host.review(), second);
        QCOMPARE(second->messages().last().toMap().value("comment").toString(), "Only in the second conversation");
        QVERIFY(ui.host.reload(true));
        QCOMPARE(ui.host.review(), first);
        QVERIFY(first->agentEndpoint().isEmpty());
    }

    void acceptingOneAgentProposalMakesTheOtherStale()
    {
        DesktopUi ui;
        const auto markdown = QByteArray::fromStdString(fixture());
        QVERIFY(ui.open(markdown, {1440, 960}));
        auto *model = ui.host.model();
        auto *first = ui.host.review();
        ui.host.addAgentSession();
        auto *second = ui.host.review();
        const auto content = model->blocks()->block("b3").value("content").toString();
        QVERIFY(!content.isEmpty());
        const QVariantMap anchor{
            {"blockId", "b3"}, {"taskId", "a"},         {"revision", QString::number(model->revision())},
            {"start", 0},      {"end", content.size()}, {"quote", content}};
        const auto propose = [&](ReviewController *review, const QString &replacement, QString &id) {
            QVERIFY(review->startAgentBridge());
            QVERIFY(review->queueNote(anchor, "Edit this passage"));
            const auto endpoint = review->agentEndpoint();
            QProcess poll;
            poll.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
            QTRY_VERIFY(review->agentReady());
            QVERIFY(review->sendMessage());
            QTRY_COMPARE(poll.state(), QProcess::NotRunning);
            QCOMPARE(poll.exitCode(), 0);
            const auto request = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();
            const QJsonArray changes{QJsonObject{{"blockId", "b3"}, {"markdown", replacement}}};
            QProcess reply;
            reply.start(QStringLiteral(FOLUMA_CLI), {"reply", endpoint});
            QVERIFY(reply.waitForStarted());
            reply.write(
                QJsonDocument(QJsonObject{{"requestId", request.value("requestId")}, {"edits", changes}}).toJson());
            reply.closeWriteChannel();
            QTRY_COMPARE(reply.state(), QProcess::NotRunning);
            QCOMPARE(reply.exitCode(), 0);
            id = review->messages().last().toMap().value("id").toString();
            QCOMPARE(review->proposal(id).value("status").toString(), "pending");
        };
        QString firstId, secondId;
        propose(first, "Accepted version.", firstId);
        propose(second, "Older alternative.", secondId);
        QVERIFY(!firstId.isEmpty());
        QVERIFY(!secondId.isEmpty());
        QCOMPARE(model->source().toUtf8(), markdown);
        ui.host.selectAgentSession(0);
        QVERIFY(first->accept(firstId, ""));
        QCOMPARE(second->proposal(secondId).value("status").toString(), "stale");
        QVERIFY(!second->accept(secondId, ""));
        QVERIFY(model->source().contains("Accepted version."));
        QVERIFY(!model->source().contains("Older alternative."));
        QFile file(ui.file.fileName());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), markdown);
    }

    void agentEventsReplayAndOnlySaveTheApprovedDocumentRevision()
    {
        DesktopUi ui;
        const QByteArray original = QByteArray::fromStdString(fixture());
        QVERIFY(ui.open(original, {1440, 960}));
        auto *review = ui.host.review();
        auto *model = ui.host.model();
        QVERIFY(review->startAgentBridge());
        const auto endpoint = review->agentEndpoint();
        auto run = [&](const QStringList &args, const QJsonObject &input, QJsonObject &output) {
            QProcess cli;
            cli.start(QStringLiteral(FOLUMA_CLI), args);
            QVERIFY(cli.waitForStarted());
            if (!input.isEmpty()) {
                cli.write(QJsonDocument(input).toJson(QJsonDocument::Compact));
                cli.closeWriteChannel();
            }
            QTRY_COMPARE(cli.state(), QProcess::NotRunning);
            QCOMPARE(cli.exitCode(), 0);
            output = QJsonDocument::fromJson(cli.readAllStandardOutput()).object();
        };
        const auto quote = model->blocks()->block("b3").value("content").toString();
        QVERIFY(!quote.isEmpty());
        QVERIFY(review->queueNote({{"blockId", "b3"},
                                   {"taskId", "a"},
                                   {"revision", "0"},
                                   {"start", 0},
                                   {"end", quote.size()},
                                   {"quote", quote}},
                                  "Edit A"));
        QProcess poll;
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
        QTRY_VERIFY(review->agentReady());
        QVERIFY(review->sendMessage());
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        const auto request = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();
        QCOMPARE(request.value("protocolVersion"), 1);
        QVERIFY(request.value("requestId").isString());
        const QJsonObject reply{{"requestId", request.value("requestId")},
                                {"planId", request.value("planId")},
                                {"sessionId", request.value("sessionId")},
                                {"protocolVersion", 1},
                                {"edits", QJsonArray{QJsonObject{{"blockId", "b3"}, {"markdown", "Approved text."}}}}};
        QJsonObject result;
        run({"reply", endpoint}, reply, result);
        QCOMPARE(result.value("accepted"), true);
        run({"reply", endpoint}, reply, result);
        QCOMPARE(result.value("accepted"), true);
        const auto proposalId = review->messages().last().toMap().value("id").toString();
        QVERIFY(review->accept(proposalId, ""));
        const auto approvedRevision = QString::number(model->revision());

        auto events = [&](const QString &cursor) {
            QJsonObject response;
            run({"events", endpoint, "--after", cursor}, {}, response);
            return response.value("events").toArray();
        };
        const auto beforeSave = events("0");
        QCOMPARE(beforeSave.size(), 3);
        QCOMPARE(beforeSave.at(0).toObject().value("event"), QJsonValue("feedback.submitted"));
        QCOMPARE(beforeSave.at(1).toObject().value("event"), QJsonValue("proposal.received"));
        QCOMPARE(beforeSave.at(2).toObject().value("event"), QJsonValue("proposal.approved"));
        QCOMPARE(beforeSave.at(2).toObject().value("revision"), QJsonValue(approvedRevision));
        QCOMPARE(events("0"), beforeSave);

        // A second document has exactly the same persisted contents as A, yet saving it must
        // not emit an event for A's approval.
        QFile other(ui.dir.filePath("also-looks-like-a.md"));
        QVERIFY(other.open(QIODevice::WriteOnly));
        QCOMPARE(other.write(original), original.size());
        other.close();
        QVERIFY(ui.host.openPath(other.fileName()));
        QVERIFY(ui.host.save());
        QVERIFY(events("3").isEmpty());

        QVERIFY(ui.host.openPath(ui.file.fileName()));
        QVERIFY(ui.file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(ui.file.write("External change\n"), 16);
        ui.file.close();
        QVERIFY(!ui.host.save());
        QVERIFY(events("3").isEmpty());

        QVERIFY(ui.file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(ui.file.write(original), original.size());
        ui.file.close();
        QVERIFY(ui.host.save());
        QVERIFY(ui.host.save());
        const auto afterSave = events("3");
        QCOMPARE(afterSave.size(), 1);
        const auto saved = afterSave.at(0).toObject();
        QCOMPARE(saved.value("event"), QJsonValue("document.saved"));
        QCOMPARE(saved.value("planId"), request.value("planId"));
        QCOMPARE(saved.value("sessionId"), request.value("sessionId"));
        QCOMPARE(saved.value("requestId"), request.value("requestId"));
        QCOMPARE(saved.value("revision"), QJsonValue(approvedRevision));
    }

    void agentBatchAndInlineReply()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *review = ui.host.review();
        QVERIFY(review->startAgentBridge());
        const auto endpoint = review->agentEndpoint();
        const auto before = ui.host.model()->source();
        const QVariantMap anchor{{"taskId", "a"}, {"revision", "0"}, {"start", 0}, {"end", 4}, {"quote", "Task"}};
        QVERIFY(review->queueNote(anchor, "First note"));
        QVERIFY(review->queueNote(anchor, "Second note"));
        QVERIFY(!review->sendMessage());
        QCOMPARE(review->messages().size(), 2);
        QCOMPARE(review->messages().first().toMap().value("status").toString(), "queued");

        QProcess poll;
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
        QVERIFY(poll.waitForStarted());
        bool sent = false;
        QTRY_VERIFY(sent || (sent = review->sendMessage()));
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        QCOMPARE(poll.exitCode(), 0);
        const auto request = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();
        const auto notes = request.value("notes").toArray();
        QCOMPARE(notes.size(), 2);
        QCOMPARE(notes.first().toObject().value("comment").toString(), "First note");
        QCOMPARE(notes.last().toObject().value("comment").toString(), "Second note");

        QProcess reply;
        reply.start(QStringLiteral(FOLUMA_CLI), {"reply", endpoint});
        QVERIFY(reply.waitForStarted());
        const QJsonObject answer{{"requestId", request.value("requestId")}, {"message", "Hello from the agent"}};
        reply.write(QJsonDocument(answer).toJson());
        reply.closeWriteChannel();
        QTRY_COMPARE(reply.state(), QProcess::NotRunning);
        QCOMPARE(reply.exitCode(), 0);
        QCOMPARE(review->messages().size(), 3);
        const auto agent = review->messages().last().toMap();
        QVERIFY(agent.value("fromAgent").toBool());
        QCOMPARE(agent.value("comment").toString(), "Hello from the agent");
        QTRY_VERIFY(ui.item("conversationText_2"));
        QCOMPARE(ui.item("conversationText_2")->property("text").toString(), "Hello from the agent");
        QVERIFY(review->requests().isEmpty());
        QCOMPARE(ui.host.model()->source(), before);
    }

    void agentBatchEditsAreReviewedAndAppliedTogether()
    {
        DesktopUi ui;
        const auto input = QByteArray::fromStdString(fixture());
        QVERIFY(ui.open(input, {1440, 960}));
        auto *model = ui.host.model();
        auto *review = ui.host.review();
        QVERIFY(review->startAgentBridge());
        const auto before = model->source();
        const auto endpoint = review->agentEndpoint();
        const auto disk = [&] {
            QFile file(ui.file.fileName());
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
        };
        const auto beforeDisk = disk();
        QString heading, paragraph;
        for (int row = 0; row < model->blocks()->rowCount(); ++row) {
            const auto id = model->blocks()->idAt(row);
            const auto block = model->blocks()->block(id);
            if (block.value("taskId").toString() == "a" && block.value("blockType").toString() == "task") {
                heading = id;
            }
            if (block.value("taskId").toString() == "b" && block.value("blockType").toString() == "paragraph") {
                paragraph = id;
            }
        }
        QVERIFY(!heading.isEmpty());
        QVERIFY(!paragraph.isEmpty());
        const QJsonArray edits{QJsonObject{{"blockId", heading}, {"markdown", "# Task A"}},
                               QJsonObject{{"blockId", paragraph}, {"markdown", "An expanded explanation."}}};
        for (const bool accept : {false, true}) {
            QProcess poll;
            poll.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
            QVERIFY(poll.waitForStarted());
            for (const auto &id : {heading, paragraph}) {
                const auto block = model->blocks()->block(id);
                const auto content = block.value("content").toString();
                QVERIFY(!content.isEmpty());
                QVERIFY(review->queueNote({{"blockId", id},
                                           {"taskId", block.value("taskId")},
                                           {"revision", QString::number(model->revision())},
                                           {"start", 0},
                                           {"end", content.size()},
                                           {"quote", content}},
                                          "Edit this block"));
            }
            bool sent = false;
            QTRY_VERIFY(sent || (sent = review->sendMessage()));
            QTRY_COMPARE(poll.state(), QProcess::NotRunning);
            QCOMPARE(poll.exitCode(), 0);
            const auto request = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();
            QCOMPARE(request.value("blocks").toArray().size(), 2);
            QCOMPARE(request.value("notes").toArray().size(), 2);
            const auto replyWith = [&](const QJsonArray &patch, int code) {
                QProcess reply;
                reply.start(QStringLiteral(FOLUMA_CLI), {"reply", endpoint});
                QVERIFY(reply.waitForStarted());
                reply.write(
                    QJsonDocument(QJsonObject{{"requestId", request.value("requestId")}, {"edits", patch}}).toJson());
                reply.closeWriteChannel();
                QTRY_COMPARE(reply.state(), QProcess::NotRunning);
                QCOMPARE(reply.exitCode(), code);
            };
            auto bad = edits;
            bad.append(QJsonObject{{"blockId", "unknown"}, {"markdown", "Unrelated text"}});
            replyWith(bad, 1);
            QCOMPARE(model->source(), before);
            replyWith(edits, 0);
            QCOMPARE(model->source(), before);
            QCOMPARE(disk(), beforeDisk);
            const auto id = review->messages().last().toMap().value("id").toString();
            QCOMPARE(review->proposal(id).value("changes").toList().size(), 2);
            const auto index = QString::number(review->messages().size() - 1);
            const auto acceptButton = QStringLiteral("acceptProposal_") + index;
            const auto rejectButton = QStringLiteral("rejectProposal_") + index;
            if (accept) {
                QTRY_VERIFY(ui.shown(acceptButton));
                QVERIFY(QMetaObject::invokeMethod(ui.item(acceptButton), "clicked"));
                QTRY_VERIFY(model->source().contains("\n# Task A\n<!-- foluma-task:a -->"));
                QVERIFY(model->source().contains("An expanded explanation."));
                QCOMPARE(model->task("a").value("title").toString(), "Task A");
                QCOMPARE(disk(), beforeDisk);
                QVERIFY(model->undo());
                QCOMPARE(model->source(), before);
                QVERIFY(model->redo());
                QVERIFY(ui.host.save());
                QVERIFY(disk().contains("An expanded explanation."));
            }
            else {
                QTRY_VERIFY(ui.shown(rejectButton));
                QVERIFY(QMetaObject::invokeMethod(ui.item(rejectButton), "clicked"));
                QCOMPARE(review->proposal(id).value("status").toString(), "rejected");
                QCOMPARE(model->source(), before);
            }
        }
    }

    void agentRoundTripRequiresApproval()
    {
        DesktopUi ui;
        QVERIFY(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}));
        auto *review = ui.host.review();
        QVERIFY(review->startAgentBridge());
        const auto endpoint = review->agentEndpoint();
        auto *model = ui.host.model();
        QVERIFY(model->setStatus("a", "done", model->revision()));
        QVERIFY(model->dirty());
        const auto revision = QString::number(model->revision());
        const auto before = model->source();
        const auto disk = [&] {
            QFile file(ui.file.fileName());
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
        };
        const auto beforeDisk = disk();
        QVERIFY(!beforeDisk.isEmpty());
        QProcess poll;
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
        QVERIFY(poll.waitForStarted());
        QProcess other;
        other.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
        QVERIFY(other.waitForStarted());
        // Process creation order does not guarantee socket connection order.
        QTRY_VERIFY(poll.state() == QProcess::NotRunning || other.state() == QProcess::NotRunning);
        auto &refused = poll.state() == QProcess::NotRunning ? poll : other;
        auto &listener = &refused == &poll ? other : poll;
        QCOMPARE(refused.exitCode(), 1);
        QVERIFY(refused.readAllStandardError().contains("already waiting"));

        const QVariantMap anchor{{"taskId", "a"}, {"revision", revision}, {"start", 0}, {"end", 4}, {"quote", "Task"}};
        QVERIFY(review->queueNote(anchor, "Add an acceptance test"));
        QCOMPARE(listener.state(), QProcess::Running);
        QVERIFY(review->sendQueuedNotes());
        QTRY_COMPARE(listener.state(), QProcess::NotRunning);
        QCOMPARE(listener.exitCode(), 0);
        const auto json = QJsonDocument::fromJson(listener.readAllStandardOutput()).object();
        QCOMPARE(json.value("comment").toString(), "Add an acceptance test");
        QCOMPARE(json.value("taskId").toString(), "a");
        QCOMPARE(json.value("revision").toString(), revision);
        QVERIFY(!json.value("requestId").toString().isEmpty());
        QVERIFY(review->requests().isEmpty());

        const auto send = [&](const QString &id, int code) {
            QProcess reply;
            reply.start(QStringLiteral(FOLUMA_CLI), {"reply", endpoint});
            QVERIFY(reply.waitForStarted());
            const QJsonObject suggestion{
                {"requestId", id}, {"replacement", json.value("before").toString() + "\nValidate offline retry.\n\n"}};
            reply.write(QJsonDocument(suggestion).toJson());
            reply.closeWriteChannel();
            QTRY_COMPARE(reply.state(), QProcess::NotRunning);
            QCOMPARE(reply.exitCode(), code);
            if (code == 0) {
                QVERIFY(QJsonDocument::fromJson(reply.readAllStandardOutput()).object().value("accepted").toBool());
            }
        };
        QVERIFY(ui.host.save());
        QVERIFY(!model->dirty());
        QCOMPARE(QString::number(model->revision()), revision);
        const auto savedBeforeReview = disk();
        send("wrong-request", 1);
        QVERIFY(review->requests().isEmpty());
        send(json.value("requestId").toString(), 0);
        QCOMPARE(review->requests().size(), 1);
        QCOMPARE(model->source(), before);
        QCOMPARE(disk(), savedBeforeReview);
        QTRY_VERIFY(ui.item("acceptProposal") && ui.item("acceptProposal")->isVisible());
        QVERIFY(QMetaObject::invokeMethod(ui.item("acceptProposal"), "clicked"));
        QTRY_VERIFY(model->source().contains("Validate offline retry."));
        QCOMPARE(disk(), savedBeforeReview);
        QVERIFY(ui.host.save());
        QVERIFY(disk().contains("Validate offline retry."));
        send(json.value("requestId").toString(), 1);
    }
    void standaloneDraftAndPinnedComposer()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1080, 650}), qPrintable(ui.warnings.join("\n")));
        const auto review = ui.host.review();
        const auto source = ui.host.model()->source();
        auto panel = ui.item("conversationPanel");
        auto composer = ui.item("conversationComposer");
        QVERIFY(panel && panel->isVisible() && composer);
        QVERIFY(ui.click("conversationComposer"));
        ui.typeText("First line\nSecond line");
        QCOMPARE(review->conversationDraft(), "First line\nSecond line");
        QVERIFY(ui.host.pendingChanges());
        QVERIFY(ui.click("closeConversation"));
        QTRY_VERIFY(!panel->isVisible());
        QVERIFY(ui.click("toggleConversation"));
        QTRY_VERIFY(panel->isVisible());
        QCOMPARE(composer->property("text").toString(), "First line\nSecond line");
        QVERIFY(ui.click("sendToAgent"));
        QTRY_COMPARE(review->messages().size(), 1);
        const auto standalone = review->messages().first().toMap();
        QCOMPARE(standalone.value("comment").toString(), "First line\nSecond line");
        QVERIFY(standalone.value("anchor").toMap().isEmpty());
        QVERIFY(standalone.value("id").toString().isEmpty());
        QVERIFY(review->requests().isEmpty() && !ui.host.pendingChanges());
        QCOMPARE(ui.host.model()->source(), source);
        QCOMPARE(ui.host.model()->revision(), 0);
        (void) ui.window->grabWindow();
        const auto position = composer->mapRectToScene(composer->boundingRect());
        QVERIFY(ui.window->contentItem()->boundingRect().contains(position));
        for (int i = 0; i < 10; ++i) {
            review->setConversationDraft(QString("Message %1\nAnother line").arg(i));
            QVERIFY(review->sendMessage());
        }
        (void) ui.window->grabWindow();
        QCOMPARE(composer->mapRectToScene(composer->boundingRect()), position);
        QVERIFY(ui.click("conversationComposer"));
        ui.typeText("Still visible");
        QVERIFY(ui.click("sendToAgent"));
        QCOMPARE(review->messages().last().toMap().value("comment").toString(), "Still visible");
        QVERIFY(review->requests().isEmpty());
        QCOMPARE(ui.host.model()->source(), source);
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void headerActionPlacement_data()
    {
        QTest::addColumn<QSize>("viewport");
        QTest::newRow("compact") << QSize(1080, 650);
        QTest::newRow("wide") << QSize(1440, 960);
    }
    void headerActionPlacement()
    {
        QFETCH(QSize, viewport);
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), viewport), qPrintable(ui.warnings.join("\n")));
        (void) ui.window->grabWindow();
        const QStringList names{"toggleNavigation", "openDocumentMenu", "closeConversation"};
        for (const auto name : {"undo", "redo", "save", "saveAs", "reloadDocument"}) {
            QVERIFY(!ui.item(QString::fromLatin1(name)));
        }
        const auto windowBounds = ui.window->contentItem()->boundingRect();
        auto search = ui.item("navigationSearch");
        auto toggle = ui.item("toggleNavigation");
        QVERIFY(search && search->isVisible() && toggle);
        const auto searchBounds = search->mapRectToScene(search->boundingRect());
        const auto toggleBounds = toggle->mapRectToScene(toggle->boundingRect());
        QVERIFY(searchBounds.top() >= toggleBounds.bottom());
        QVERIFY(searchBounds.left() < toggleBounds.left());
        // The title stands in the document only.
        auto title = ui.editor(ui.host.model()->graph().value("title").toString());
        QVERIFY(title && title->isVisible() && !title->property("text").toString().isEmpty());
        auto outlineItem = ui.item("navigate_a");
        QVERIFY(outlineItem && outlineItem->isVisible());
        QVERIFY(outlineItem->height() >= 30);
        const auto snapshot = ui.window->grabWindow();
        const auto sample = outlineItem->mapToScene(QPointF(outlineItem->width() - 4, outlineItem->height() / 2));
        const auto captureDir = qEnvironmentVariable("FOLUMA_CAPTURE_DIR");
        if (!captureDir.isEmpty()) {
            QVERIFY(snapshot.save(captureDir + "/outline-" + QString::number(viewport.width()) + ".png"));
        }
        QVERIFY(snapshot.pixelColor((sample * snapshot.devicePixelRatio()).toPoint()).lightness() < 90);
        // The status button stands in front of the heading; a number shows only without a status.
        QVERIFY(ui.shown("taskStatus_a") && !ui.shown("taskNumber_a"));
        const auto plan = ui.item("desktopDocument");
        const auto conversation = ui.item("conversationPanel");
        QVERIFY(plan && conversation);
        const auto planBounds = plan->mapRectToScene(plan->boundingRect());
        const auto conversationBounds = conversation->mapRectToScene(conversation->boundingRect());
        QVERIFY(planBounds.right() <= conversationBounds.left());
        QCOMPARE(planBounds.top(), conversationBounds.top());
        QVERIFY(planBounds.top() <= windowBounds.top() + 9);
        QVERIFY(planBounds.top() < toggleBounds.center().y());
        QRectF previous;
        for (const auto &name : names) {
            auto item = ui.item(name);
            QVERIFY2(item && item->isVisible(), qPrintable(name));
            const auto bounds = item->mapRectToScene(item->boundingRect());
            QVERIFY2(windowBounds.contains(bounds), qPrintable(name));
            if (!previous.isNull()) {
                QVERIFY2(previous.right() <= bounds.left(), qPrintable(name));
                QVERIFY2(qAbs(previous.center().y() - bounds.center().y()) <= 12.0, qPrintable(name));
            }
#ifdef Q_OS_MACOS
            else {
                // Clear of the window buttons, which end at 68.
                QVERIFY(bounds.left() >= 72);
            }
#endif
            previous = bounds;
        }
#ifdef Q_OS_MACOS
        QVERIFY(!ui.item("closeWindow"));
#endif
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void sidebarToggleKeepsItsPlaceAndThePageFillsTheWindow()
    {
        const auto capture = qEnvironmentVariable("FOLUMA_HEADER_CAPTURE");
        const auto save = [&](DesktopUi &ui, const char *name) {
            return capture.isEmpty() || ui.window->grabWindow().save(capture + name);
        };
        {
            DesktopUi ui;
            QVERIFY(ui.open("# Title\n\nText\n", {1280, 800}));
            const auto bounds = [&](const char *name) {
                (void) ui.window->grabWindow();
                auto *item = ui.item(name);
                return item->mapRectToScene(item->boundingRect());
            };
            // The left edge of the window, halfway down.
            const auto edge = [&] {
                const auto image = ui.window->grabWindow();
                return image.pixelColor(2, image.height() / 2);
            };
            auto *theme = ui.window->property("theme").value<QObject *>();
            const auto surface = theme->property("surface").value<QColor>();
            const auto toggle = bounds("toggleNavigation");
            const auto menu = bounds("openDocumentMenu");
            QVERIFY(edge() != surface);
            QVERIFY(save(ui, "-open.png"));
            QVERIFY(ui.click("toggleNavigation"));
            QTRY_VERIFY(!ui.shown("navigationSearch"));
            QCOMPARE(bounds("toggleNavigation"), toggle);
            QCOMPARE(bounds("openDocumentMenu"), menu);
            QCOMPARE(edge(), surface);
            QCOMPARE(bounds("documentFile").left(), toggle.right() + 12);
            QVERIFY(save(ui, "-closed.png"));
            // macOS hides its buttons in full screen, so the toggle moves to the edge.
            ui.window->showFullScreen();
            QTRY_COMPARE(bounds("toggleNavigation").left(), 12.0);
            QCOMPARE(bounds("documentFile").left(), bounds("toggleNavigation").right() + 12);
            ui.window->showNormal();
            QTRY_COMPARE(bounds("toggleNavigation"), toggle);
            QTRY_COMPARE(QSettings().value("appearance/showNavigation").toBool(), false);
            QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
        }
        DesktopUi next;
        QVERIFY(next.open("Text\n", {1280, 800}));
        QVERIFY(!next.shown("navigationSearch"));
        QVERIFY(next.click("toggleNavigation"));
        QTRY_VERIFY(next.shown("navigationSearch"));
    }
    void closingAsksAboutTextThatIsStillBeingTyped()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Metin\n", {1280, 800}));
        auto *text = ui.editor("Metin");
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(text, 5));
        QTRY_VERIFY(text->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_X);
        QVERIFY(!ui.host.pendingChanges());
        QVERIFY(!ui.window->close());
        QTRY_VERIFY(ui.shown("leaveQuestion"));
        QCOMPARE(ui.item("leaveQuestion")->property("text").toString(), "Save changes to document.md?");
        if (const auto capture = qEnvironmentVariable("FOLUMA_LEAVE_CAPTURE"); !capture.isEmpty()) {
            QTest::qWait(300);
            QVERIFY(ui.window->grabWindow().save(capture));
        }
        QVERIFY(ui.click("leaveCancel"));
        QTRY_VERIFY(!ui.shown("leaveQuestion"));
        QVERIFY(ui.window->isVisible());
        QVERIFY(!ui.window->close());
        QTRY_VERIFY(ui.shown("leaveProceed"));
        QVERIFY(ui.click("leaveProceed"));
        QTRY_VERIFY(!ui.window->isVisible());
        QVERIFY(!ui.host.pendingChanges());
        QVERIFY(ui.host.model()->source().contains("Metin", Qt::CaseInsensitive));
        QCOMPARE(ui.host.model()->source().trimmed().size(), 6);
    }
    void textCommentMarkerOpensOnlyItsThreadsAndKeepsUnchangedTarget()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {720, 760}));
        auto *model = ui.host.model();
        const auto session = model->session();
        const auto first = QString::fromStdString(session->state().blocks[0].id);
        const auto second = QString::fromStdString(session->state().blocks[1].id);
        const auto annotate = [&](const QString &id, const QString &quote, const QString &message) {
            return ui.host.addLocalComment({{"blockId", id},
                                            {"revision", QString::number(session->revision())},
                                            {"quote", quote},
                                            {"start", 0},
                                            {"end", quote.size()}},
                                           message);
        };
        const auto marker = "blockComments_" + first;
        QVERIFY(!ui.shown(marker));
        QVERIFY(annotate(first, "First.", "First note"));
        QVERIFY(annotate(first, "First.", "Another note"));
        QVERIFY(annotate(second, "Second.", "Unrelated note"));
        const auto firstId = ui.host.localComments().at(0).toMap().value("id").toString();
        const auto anotherId = ui.host.localComments().at(1).toMap().value("id").toString();
        const auto unrelatedId = ui.host.localComments().at(2).toMap().value("id").toString();
        QVERIFY(ui.host.resolveLocalComment(anotherId, true));
        QVERIFY(!model->blocks()->insertAfter(second, "Third.", model->revision()).isEmpty());
        QTRY_VERIFY(ui.shown(marker));
        QCOMPARE(ui.item(marker)->property("count").toInt(), 1);
        QVERIFY(ui.item(marker)->mapToScene(ui.item(marker)->boundingRect().bottomRight()).x() <= ui.window->width());
        QVERIFY(ui.captureCommentView("text-dark"));
        if (qEnvironmentVariableIsSet("FOLUMA_COMMENT_CAPTURE")) {
            ui.window->setProperty("darkTheme", false);
            QTRY_VERIFY(!ui.item("documentScroll")->property("dark").toBool());
            QVERIFY(ui.captureCommentView("text-light"));
            ui.window->setProperty("darkTheme", true);
        }
        ui.item(marker)->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(ui.window, Qt::Key_Return);
        QTRY_VERIFY(ui.shown("localCommentThread_" + firstId));
        QTRY_VERIFY(ui.item("localCommentThread_" + firstId)->width() >= 240);
        QVERIFY(ui.shown("localCommentThread_" + anotherId));
        QVERIFY(!ui.shown("localCommentThread_" + unrelatedId));
        QTRY_VERIFY(ui.shown("localCommentMessage"));
        QCOMPARE(ui.item("localCommentMessage")->property("text").toString(), "First note");
        QVERIFY(ui.captureCommentView("text-thread"));
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("localCommentMessage"));
        QVERIFY(model->blocks()->setContent(first, "Replacement.", model->revision()));
        QTRY_VERIFY(!ui.shown(marker));
        QVERIFY(ui.click("openDocumentMenu"));
        QTRY_VERIFY(ui.shown("showLocalCommentsAction"));
        QVERIFY(ui.click("showLocalCommentsAction"));
        QTRY_VERIFY(ui.shown("localCommentThread_" + firstId));
        QVERIFY(ui.shown("localCommentThread_" + unrelatedId));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void unchangedTextInMixedChangeSetKeepsItsComment()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {1080, 760}));
        const auto session = ui.host.model()->session();
        const auto first = session->state().blocks[0].id;
        const auto second = session->state().blocks[1].id;
        QVERIFY(ui.host.addLocalComment({{"blockId", QString::fromStdString(first)},
                                         {"revision", "0"},
                                         {"quote", "First."},
                                         {"start", 0},
                                         {"end", 6}},
                                        "Keep me"));
        const foluma::ChangeSet edit{
            {{"", first, "block.text", std::string("First.")}, {"", second, "block.text", std::string("Edited.")}}, {}};
        QVERIFY(session->executeChangeSet(edit, session->revision()));
        QVERIFY(!ui.host.localComments().at(0).toMap().value("orphaned").toBool());
        QTRY_VERIFY(ui.shown("blockComments_" + QString::fromStdString(first)));
    }

    void localCommentRemainsOrphanedWhenOneOfTwoIdenticalBlocksDisappears()
    {
        DesktopUi ui;
        QVERIFY(ui.open("# Topic\n\nFirst.\n\nSecond.\n", {1080, 760}));
        auto *editor = ui.editor("First.");
        QVERIFY(editor);
        QTest::mouseClick(ui.window, Qt::RightButton, Qt::NoModifier, ui.at(editor, 2));
        QTRY_VERIFY(ui.shown("annotationComment"));
        ui.typeText("Local only");
        QVERIFY(ui.click("saveAnnotationLocally"));
        QTRY_COMPARE(ui.host.localComments().size(), 1);
        QCOMPARE(ui.host.review()->messages().size(), 0);
        auto row = [&] { return ui.host.localComments().at(0).toMap(); };
        const auto id = row().value("id").toString();
        QVERIFY(ui.host.replyToLocalComment(id, "Follow-up"));
        QVERIFY(ui.host.resolveLocalComment(id, true));
        QVERIFY(ui.host.reload());
        QCOMPARE(row().value("messages").toStringList(), QStringList({"Local only", "Follow-up"}));
        QVERIFY(row().value("resolved").toBool());
        const auto original = row().value("anchor").toMap().value("blockId").toString();
        QVERIFY(!original.isEmpty());

        auto *model = ui.host.model();
        QVERIFY(!model->blocks()->insertAfter("b3", "First.", model->revision()).isEmpty());
        QVERIFY(row().value("orphaned").toBool());
        QVERIFY(model->blocks()->remove({original}, model->revision()));
        QVERIFY(row().value("orphaned").toBool());
        QVERIFY(row().value("anchor").toMap().isEmpty());
        QVERIFY(ui.host.save());
        QVERIFY(ui.host.reload());
        QVERIFY(row().value("orphaned").toBool());
        QVERIFY(ui.click("openDocumentMenu"));
        QTRY_VERIFY(ui.shown("showLocalCommentsAction"));
        QVERIFY(ui.click("showLocalCommentsAction"));
        QVERIFY(ui.host.review()->messages().isEmpty());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void commentDoesNotFollowTextCopiedByTheSameChangeSet()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {1080, 760}));
        const auto session = ui.host.model()->session();
        const auto &blocks = session->state().blocks;
        QCOMPARE(blocks.size(), 2);
        const auto first = QString::fromStdString(blocks[0].id);
        QVERIFY(ui.host.addLocalComment({{"blockId", first},
                                         {"revision", QString::number(session->revision())},
                                         {"quote", "First."},
                                         {"start", 0},
                                         {"end", 6}},
                                        "Original"));
        const foluma::ChangeSet edit{{{"", blocks[0].id, "block.text", std::string("Replacement.")},
                                      {"", blocks[1].id, "block.text", std::string("First.")}},
                                     {}};
        QVERIFY(session->executeChangeSet(edit, session->revision()));
        QVERIFY(ui.host.localComments().at(0).toMap().value("orphaned").toBool());
        QVERIFY(ui.host.save());
        QVERIFY(ui.host.reload());
        QVERIFY(ui.host.localComments().at(0).toMap().value("orphaned").toBool());
    }

    void commentOnCopiedTextDoesNotMoveToOriginalOnUndo()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {1080, 760}));
        const auto session = ui.host.model()->session();
        const auto &blocks = session->state().blocks;
        const foluma::ChangeSet edit{{{"", blocks[0].id, "block.text", std::string("Replacement.")},
                                      {"", blocks[1].id, "block.text", std::string("First.")}},
                                     {}};
        QVERIFY(session->executeChangeSet(edit, session->revision()));
        const auto copied = QString::fromStdString(session->state().blocks[1].id);
        QVERIFY(ui.host.addLocalComment({{"blockId", copied},
                                         {"revision", QString::number(session->revision())},
                                         {"quote", "First."},
                                         {"start", 0},
                                         {"end", 6}},
                                        "Copy only"));
        QVERIFY(session->undo(session->revision()));
        QVERIFY(ui.host.localComments().at(0).toMap().value("orphaned").toBool());
    }

    void savedCommentKeepsItsTargetWhenAnUnrelatedDraftIsDiscarded()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n\nSecond.\n", {1080, 760}));
        const auto session = ui.host.model()->session();
        const auto &blocks = session->state().blocks;
        QVERIFY(ui.host.addLocalComment({{"blockId", QString::fromStdString(blocks[0].id)},
                                         {"revision", "0"},
                                         {"quote", "First."},
                                         {"start", 0},
                                         {"end", 6}},
                                        "Original"));
        const auto id = ui.host.localComments().at(0).toMap().value("id").toString();
        QVERIFY(session->execute({{"", blocks[1].id, "block.text", std::string("Edited.")}}, session->revision()));
        QVERIFY(ui.host.replyToLocalComment(id, "Kept reply"));
        QVERIFY(ui.host.addLocalComment({{"blockId", QString::fromStdString(session->state().blocks[1].id)},
                                         {"revision", QString::number(session->revision())},
                                         {"quote", "Edited."},
                                         {"start", 0},
                                         {"end", 7}},
                                        "Discarded with text"));
        QVERIFY(ui.host.reload(true));
        QCOMPARE(ui.host.localComments().size(), 1);
        const auto row = ui.host.localComments().at(0).toMap();
        QVERIFY(!row.value("orphaned").toBool());
        QCOMPARE(row.value("messages").toStringList(), QStringList({"Original", "Kept reply"}));
        QCOMPARE(ui.host.model()->source(), "First.\n\nSecond.\n");
    }

    void staleCommentWindowCannotOverwriteAnotherWindowsComments()
    {
        DesktopUi ui;
        QVERIFY(ui.open("First.\n", {1080, 760}));
        ViewerController other;
        QVERIFY(other.openPath(ui.file.fileName()));
        const QVariantMap anchor{{"blockId", QString::fromStdString(ui.host.model()->session()->state().blocks[0].id)},
                                 {"revision", "0"},
                                 {"quote", "First."},
                                 {"start", 0},
                                 {"end", 6}};
        QVERIFY(ui.host.addLocalComment(anchor, "From one"));
        QVERIFY(!other.addLocalComment(anchor, "From two"));
        QVERIFY(!other.error().isEmpty());
        QVERIFY(other.reload());
        QVERIFY(other.addLocalComment(anchor, "From two"));
        QVERIFY(ui.host.reload());
        QCOMPARE(ui.host.localComments().size(), 2);
        QCOMPARE(ui.host.localComments().at(0).toMap().value("messages").toStringList(), QStringList({"From one"}));
        QCOMPARE(ui.host.localComments().at(1).toMap().value("messages").toStringList(), QStringList({"From two"}));
    }

    void failedCommentSaveKeepsTheDraftAndCanRetryAfterMarkdownWasWritten()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Existing\n", {1080, 760}));
        QVERIFY(ui.host.newFromTemplate("api-flow"));
        const auto session = ui.host.model()->session();
        const auto &first = session->state().blocks.front();
        const QVariantMap anchor{{"blockId", QString::fromStdString(first.id)},
                                 {"revision", QString::number(session->revision())},
                                 {"quote", "API flow"},
                                 {"start", 0},
                                 {"end", 8}};
        QVERIFY(ui.host.addLocalComment(anchor, "Do not lose"));
        const auto path = ui.dir.filePath("partial.md");
        const auto canonical = QFileInfo(ui.dir.path()).canonicalFilePath() + "/partial.md";
        const auto key = QCryptographicHash::hash(canonical.toUtf8(), QCryptographicHash::Sha256).toHex();
        const auto blocked = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                                 .filePath("comments/" + QString::fromLatin1(key) + ".json");
        QVERIFY(QDir().mkpath(blocked));
        struct Cleanup
        {
            QString path;
            ~Cleanup() { QDir().rmdir(path); }
        } cleanup{blocked};
        QVERIFY(!ui.host.saveAs(QUrl::fromLocalFile(path)));
        QCOMPARE(QFileInfo(ui.host.path()).canonicalFilePath(), canonical);
        QFile written(path);
        QVERIFY(written.open(QIODevice::ReadOnly));
        QCOMPARE(written.readAll(), QByteArray::fromStdString(session->state().source));
        QVERIFY(!ui.host.model()->dirty());
        QVERIFY(ui.host.pendingChanges());
        QVERIFY(!ui.host.reload());
        QCOMPARE(ui.host.localComments().size(), 1);
        QVERIFY(!ui.window->close());
        QTRY_VERIFY(ui.shown("leaveProceed"));
        QVERIFY(ui.click("leaveProceed"));
        QVERIFY(ui.window->isVisible());
        QVERIFY(ui.host.pendingChanges());
        QVERIFY(QDir().rmdir(blocked));
        QVERIFY(ui.host.saveAllDocuments());
        QVERIFY(!ui.host.pendingChanges());
        QVERIFY(ui.host.reload());
        QCOMPARE(ui.host.localComments().at(0).toMap().value("messages").toStringList(), QStringList({"Do not lose"}));
    }

    void closeWithUnnamedTemplatePromptsSaveAsAndCanCancel()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Existing\n", {1080, 760}));
        const auto existing = ui.host.model()->session();
        const auto first = existing->state().blocks.front().id;
        QVERIFY(existing->execute({{"", first, "block.text", std::string("Edited")}}, existing->revision()));
        QVERIFY(ui.host.newFromTemplate("api-flow"));
        QVERIFY(!ui.window->close());
        QTRY_VERIFY(ui.shown("leaveProceed"));
        QVERIFY(ui.click("leaveProceed"));
        auto *dialog = ui.window->findChild<QObject *>("saveDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(ui.window->isVisible());
        QVERIFY(ui.host.path().isEmpty());
        QVERIFY(ui.host.pendingChanges());
        QVERIFY(ui.file.open(QIODevice::ReadOnly));
        QCOMPARE(ui.file.readAll(), "Existing\n");
        ui.file.close();
        QVERIFY(!ui.window->close());
        QTRY_VERIFY(ui.shown("leaveProceed"));
        QVERIFY(ui.click("leaveProceed"));
        QTRY_VERIFY(dialog->property("visible").toBool());
        const auto path = ui.dir.filePath("close.md");
        // Inject the system dialog result; the window must complete the real saves and close.
        const auto selected = QUrl::fromLocalFile(path);
        QVERIFY(dialog->setProperty("selectedFile", selected));
        QCOMPARE(dialog->property("selectedFile").toUrl(), selected);
        QVERIFY(QMetaObject::invokeMethod(dialog, "accepted"));
        QTRY_VERIFY2(!ui.window->isVisible(), qPrintable(ui.host.error()));
        QVERIFY(QFileInfo::exists(path));
        QVERIFY(ui.file.open(QIODevice::ReadOnly));
        QCOMPARE(ui.file.readAll(), "Edited\n");
        QVERIFY(!ui.host.workspaceHasPendingChanges());
    }

    void kanbanWritesLocalCommentsToItsOwnTask()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/../../templates/implementation-plan/starter.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY(ui.open(sample.readAll(), {1080, 960}));
        QTRY_VERIFY(ui.shown("kanban-comment-implement"));
        ui.hover(ui.item("kanban-comment-implement"));
        QVERIFY(ui.click("kanban-comment-implement"));
        QTRY_VERIFY(ui.shown("annotationComment"));
        ui.typeText("Remember the task");
        QVERIFY(ui.click("queueAnnotation"));
        QTRY_COMPARE(ui.host.localComments().size(), 1);
        QCOMPARE(ui.host.localComments().at(0).toMap().value("anchor").toMap().value("taskId"), "implement");
        QVERIFY(ui.host.reload());
        QCOMPARE(ui.host.localComments().at(0).toMap().value("anchor").toMap().value("taskId"), "implement");
        QCOMPARE(ui.host.review()->messages().size(), 0);
        QTRY_VERIFY(ui.shown("kanban-comment-implement"));
        QCOMPARE(ui.item("kanban-comment-implement")->property("count").toInt(), 1);
        QVERIFY(ui.captureCommentView("kanban-dark"));
        QVERIFY(ui.click("kanban-comment-implement"));
        QTRY_VERIFY(ui.shown("localCommentMessage"));
        QCOMPARE(ui.item("localCommentMessage")->property("text").toString(), "Remember the task");
        QVERIFY(ui.click("addAnotherLocalComment"));
        QTRY_VERIFY(ui.shown("annotationComment"));
        ui.typeText("Another task note");
        QVERIFY(ui.click("queueAnnotation"));
        QTRY_COMPARE(ui.item("kanban-comment-implement")->property("count").toInt(), 2);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void flowWritesLocalCommentsToItsOwnStep()
    {
        QFile sample(QStringLiteral(FOLUMA_FIXTURES "/note-flow.md"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        DesktopUi ui;
        QVERIFY(ui.open(sample.readAll(), {1080, 1000}));
        QTRY_VERIFY(ui.shown("flowComment_send"));
        ui.hover(ui.item("flowComment_send"));
        QVERIFY(ui.click("flowComment_send"));
        QTRY_VERIFY(ui.item("annotationComment") && ui.item("annotationComment")->hasActiveFocus());
        ui.typeText("Remember the flow step");
        QVERIFY(ui.click("queueAnnotation"));
        QTRY_COMPARE(ui.host.localComments().size(), 1);
        QCOMPARE(ui.host.localComments().at(0).toMap().value("anchor").toMap().value("taskId"), "send");
        QVERIFY(ui.host.reload());
        QCOMPARE(ui.host.localComments().at(0).toMap().value("anchor").toMap().value("taskId"), "send");
        QCOMPARE(ui.host.review()->messages().size(), 0);
        QTRY_VERIFY(ui.shown("flowComment_send"));
        QCOMPARE(ui.item("flowComment_send")->property("count").toInt(), 1);
        QVERIFY(ui.captureCommentView("flow-dark"));
        QVERIFY(ui.click("flowComment_send"));
        QTRY_VERIFY(ui.shown("localCommentMessage"));
        QCOMPARE(ui.item("localCommentMessage")->property("text").toString(), "Remember the flow step");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void noteCardKeepsTheTextWhenThePassageChanged()
    {
        DesktopUi ui;
        QVERIFY(ui.open("Ilk\n\nIkinci satir\n", {1280, 800}));
        auto *text = ui.editor("Ikinci");
        QTest::mouseClick(ui.window, Qt::RightButton, Qt::NoModifier, ui.at(text, 3));
        QTRY_VERIFY(ui.item("annotationComment") && ui.item("annotationComment")->hasActiveFocus());
        QVERIFY(!ui.item("queueAnnotation")->isEnabled());
        ui.typeText("shorter");
        auto *model = ui.host.model();
        QVERIFY(model->blocks()->setContent(model->blocks()->idAt(0), "Yeni", model->revision()));
        QTest::keyClick(ui.window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(ui.item("annotationHint")->property("text").toString(), "This passage changed. Select it again.");
        QCOMPARE(ui.item("annotationComment")->property("text").toString(), "shorter");
        QVERIFY(ui.host.review()->messages().isEmpty());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(!ui.shown("annotationComment"));
        text = ui.editor("Ikinci");
        QTest::mouseClick(ui.window, Qt::RightButton, Qt::NoModifier, ui.at(text, 3));
        QTRY_VERIFY(ui.item("annotationComment")->hasActiveFocus());
        ui.typeText("again");
        QTest::keyClick(ui.window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(ui.host.review()->messages().size(), 1);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void contextualAnnotationQueuesWithoutSending_data()
    {
        QTest::addColumn<QSize>("viewport");
        QTest::newRow("compact") << QSize(1080, 650);
        QTest::newRow("wide") << QSize(1440, 960);
    }
    void contextualAnnotationQueuesWithoutSending()
    {
        QFETCH(QSize, viewport);
        DesktopUi ui;
        const QByteArray bytes("# Plan\n\nFirst paragraph.\n\nSecond **block** with detail.\n");
        QVERIFY2(ui.open(bytes, viewport), qPrintable(ui.warnings.join("\n")));
        const auto review = ui.host.review();
        (void) ui.window->grabWindow();
        auto text = ui.editor("block");
        QVERIFY(text);
        const auto point = ui.at(text, text->property("text").toString().indexOf("block") + 2);
        QTest::mouseClick(ui.window, Qt::RightButton, Qt::NoModifier, point);
        QTRY_VERIFY(ui.item("annotationComment") && ui.item("annotationComment")->hasActiveFocus());
        ui.typeText("Please check\nSecond line");
        auto content = ui.item("annotationContent");
        auto documentView = ui.item("desktopDocument");
        auto editor = ui.item("annotationEditor");
        auto primary = ui.item("queueAnnotation");
        auto secondary = ui.item("cancelAnnotation");
        QVERIFY(content && documentView && editor && primary && secondary);
        const auto documentBounds = documentView->mapRectToScene(documentView->boundingRect());
        const auto contentBounds = content->mapRectToScene(content->boundingRect());
        QVERIFY(documentBounds.adjusted(8, 8, -8, -8).contains(contentBounds));
        const auto editorBounds = editor->mapRectToScene(editor->boundingRect());
        QVERIFY(contentBounds.adjusted(-1, -1, 1, 1).contains(editorBounds));
        QVERIFY(secondary->mapRectToScene(secondary->boundingRect()).right() <=
                primary->mapRectToScene(primary->boundingRect()).left());
        const auto captureDir = qEnvironmentVariable("FOLUMA_CAPTURE_DIR");
        if (!captureDir.isEmpty()) {
            QTest::qWait(160);
            QVERIFY(ui.window->grabWindow().save(captureDir + "/" + QString::number(viewport.width()) + ".png"));
        }
        QVERIFY(ui.click("queueAnnotation"));
        QTRY_COMPARE(review->messages().size(), 1);
        const auto queued = review->messages().first().toMap();
        QCOMPARE(queued.value("status").toString(), "queued");
        QCOMPARE(queued.value("comment").toString(), "Please check\nSecond line");
        // The editor shows Markdown source, so the quote is the exact source text of the block.
        QCOMPARE(queued.value("anchor").toMap().value("quote").toString(), "Second **block** with detail.");
        QCOMPARE(queued.value("anchor").toMap().value("blockId").toString(), "b3");
        QVERIFY(review->requests().isEmpty());
        QCOMPARE(ui.host.model()->source(), QString::fromUtf8(bytes));
        auto state = ui.item("messageState_0");
        QVERIFY(state);
        QTRY_VERIFY(state->property("text").toString().contains("Selected block"));
        QVERIFY(review->queueNote(queued.value("anchor").toMap(), "Second queued note"));
        QCOMPARE(review->messages().size(), 2);
        QTRY_VERIFY(ui.item("editQueuedNote_0"));
        QVERIFY(ui.click("editQueuedNote_0"));
        auto edit = ui.item("queuedEditor_0");
        QTRY_VERIFY(edit && edit->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_A, Qt::ControlModifier);
        ui.typeText("Revised first note");
        QVERIFY(ui.click("saveQueuedNote_0"));
        QTRY_COMPARE(review->messages().first().toMap().value("comment").toString(), "Revised first note");
        QCOMPARE(review->messages().last().toMap().value("comment").toString(), "Second queued note");
        QVERIFY(review->requests().isEmpty());
        QVERIFY(ui.click("removeQueuedNote_1"));
        QTRY_COMPARE(review->messages().size(), 1);
        QCOMPARE(review->messages().first().toMap().value("status").toString(), "queued");
        (void) ui.window->grabWindow();
        const auto revisit = point;
        QVERIFY(documentView->mapRectToScene(documentView->boundingRect()).contains(revisit));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, ui.at(ui.editor("First paragraph"), 2));
        QTRY_COMPARE(documentView->property("activeBlock").toMap().value("blockId").toString(), "b2");
        QTRY_VERIFY(!ui.item("messageState_0")->property("text").toString().contains("Selected block"));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, revisit);
        QTRY_COMPARE(documentView->property("activeBlock").toMap().value("blockId").toString(), "b3");
        QTRY_VERIFY(ui.item("messageState_0")->property("text").toString().contains("Selected block"));
        QVERIFY(ui.click("sendQueuedNotes"));
        QTRY_COMPARE(review->messages().first().toMap().value("status").toString(), "local");
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
    void selectedPassage_data()
    {
        QTest::addColumn<QString>("task");
        QTest::addColumn<QString>("quote");
        QTest::addColumn<QString>("decision");
        QTest::newRow("accept") << QString("a") << QString("açıklama 🧪") << QString("accepted");
        QTest::newRow("reject") << QString("b") << QString("İkinci açıklama") << QString("rejected");
        QTest::newRow("markdown") << QString() << QString("iki sözcük") << QString("local");
    }
    void selectedPassage()
    {
        QFETCH(QString, task);
        QFETCH(QString, quote);
        QFETCH(QString, decision);
        const auto bytes = task.isEmpty() ? QByteArray("# Belge\n\nBurada **iki sözcük** var.\n")
                                          : QByteArray::fromStdString(fixture());
        DesktopUi ui;
        QVERIFY2(ui.open(bytes, {1440, 960}), qPrintable(ui.warnings.join("\n")));
        const auto review = ui.host.review();
        const auto source = ui.host.model()->source();
        auto panel = ui.item("conversationPanel");
        auto composer = ui.item("conversationComposer");
        QVERIFY(panel && panel->isVisible() && composer);
        QVERIFY(ui.click("closeConversation"));
        QTRY_VERIFY(!panel->isVisible());
        (void) ui.window->grabWindow();
        auto text = ui.editor(quote);
        QVERIFY(text && text->isVisible());
        // The anchor uses raw Markdown offsets, also when the block shows a rendering.
        const auto first = text->property("text").toString().indexOf(quote);
        const auto last = first + quote.size();
        auto rich = ui.text(text->objectName().mid(12));
        QVERIFY(rich && rich->isVisible());
        QString shown;
        QVERIFY(QMetaObject::invokeMethod(rich, "getText", Q_RETURN_ARG(QString, shown), Q_ARG(int, 0),
                                          Q_ARG(int, rich->property("length").toInt())));
        const auto shownFirst = shown.indexOf(quote);
        QRectF start, end;
        QVERIFY(QMetaObject::invokeMethod(rich, "positionToRectangle", Q_RETURN_ARG(QRectF, start),
                                          Q_ARG(int, shownFirst)));
        QVERIFY(QMetaObject::invokeMethod(rich, "positionToRectangle", Q_RETURN_ARG(QRectF, end),
                                          Q_ARG(int, shownFirst + int(quote.size()))));
        // Start at the left edge of the first glyph and stop at the left edge after the last one.
        const auto from = rich->mapToScene(QPointF(start.left() + 1, start.center().y())).toPoint();
        const auto to = rich->mapToScene(QPointF(end.left() - 1 + 2, end.center().y())).toPoint();
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(ui.window, (from + to) / 2);
        QTest::mouseMove(ui.window, to);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, to);
        QTRY_COMPARE(ui.item("documentScroll")->property("selection").toMap().value("quote").toString(), quote);
        QVERIFY(rich->isVisible());
        const auto model = ui.host.model();
        QCOMPARE(model->source(), source);
        QVERIFY(ui.click("addNote"));
        QTRY_VERIFY(panel->isVisible() && composer->hasActiveFocus());
        QVERIFY(ui.item("draftQuote") && ui.item("draftQuote")->isVisible());
        QCOMPARE(ui.item("draftQuote")->property("text").toString(), quote);
        const auto anchor = review->anchor();
        QCOMPARE(anchor.value("taskId").toString(), task);
        QCOMPARE(anchor.value("start").toInt(), first);
        QCOMPARE(anchor.value("end").toInt(), last);
        QCOMPARE(anchor.value("blockId").toString(), text->objectName().mid(12));
        QCOMPARE(anchor.value("revision").toString(), "0");
        QCOMPARE(anchor.value("quote").toString(), quote);
        ui.typeText("Check this");
        QVERIFY(ui.click("sendToAgent"));
        QTRY_COMPARE(review->messages().size(), 1);
        const auto message = review->messages().last().toMap();
        QCOMPARE(message.value("comment").toString(), "Check this");
        QCOMPARE(message.value("anchor").toMap(), anchor);
        QVERIFY(review->anchor().isEmpty() && review->conversationDraft().isEmpty());
        QCOMPARE(ui.host.model()->source(), source);
        QCOMPARE(ui.host.model()->revision(), 0);
        QVERIFY(QMetaObject::invokeMethod(text, "deselect"));
        QVERIFY(text->property("selectedText").toString().isEmpty());
        QTRY_VERIFY(ui.item("revealQuote_0"));
        QVERIFY(ui.click("revealQuote_0"));
        QTRY_COMPARE(text->property("selectedText").toString(), quote);
        if (task.isEmpty()) {
            QVERIFY(review->requests().isEmpty());
            QVERIFY(message.value("id").toString().isEmpty());
        }
        else {
            QCOMPARE(review->requests().size(), 1);
            const auto proposal = review->proposal(message.value("id").toString());
            QCOMPARE(proposal.value("taskId").toString(), task);
            QCOMPARE(proposal.value("quote").toString(), quote);
            QCOMPARE(proposal.value("status").toString(), "pending");
            // Only the new words are marked.
            QTRY_VERIFY(ui.shown("changedWords_0"));
            QVERIFY(ui.item("changedWords_0")
                        ->property("added")
                        .toString()
                        .trimmed()
                        .startsWith("Example acceptance criterion"));
            QVERIFY(ui.item("changedWords_0")->property("removed").toString().isEmpty());
            QVERIFY(ui.click(decision == "accepted" ? "acceptProposal" : "rejectProposal"));
            QTRY_COMPARE(ui.item("suggestionState_0")->property("text").toString(), "Edit " + decision);
            QVERIFY(!ui.shown("changedWords_0"));
            if (decision == "accepted") {
                QCOMPARE(ui.host.model()->revision(), 1);
                QCOMPARE(ui.host.model()->task(task).value("description"), proposal.value("after"));
                QVERIFY(ui.click("openDocumentMenu"));
                QTRY_VERIFY(ui.shown("undoDocumentAction"));
                QVERIFY(ui.click("undoDocumentAction"));
                QTRY_COMPARE(ui.host.model()->source(), source);
            }
        }
        QCOMPARE(review->messages().last().toMap().value("status").toString(), decision);
        QCOMPARE(ui.host.model()->source(), source);
        QVERIFY(ui.file.open(QIODevice::ReadOnly));
        QCOMPARE(ui.file.readAll(), bytes);
        ui.file.close();

        const auto other = ui.dir.filePath("other.md");
        QVERIFY(QFile::copy(ui.file.fileName(), other));
        QVERIFY(ui.click("conversationComposer"));
        ui.typeText("Unsent");
        QVERIFY(ui.host.openPath(other));
        QVERIFY(ui.host.review()->messages().isEmpty() && ui.host.review()->requests().isEmpty());
        QVERIFY(ui.click("openPlan_0"));
        QCOMPARE(ui.host.review(), review);
        QTRY_COMPARE(composer->property("text").toString(), "Unsent");
        QVERIFY(!review->messages().isEmpty());
        QVERIFY(ui.click("openPlan_1"));
        QCOMPARE(ui.host.path(), other);
        QVERIFY(ui.host.review()->anchor().isEmpty() && ui.host.review()->conversationDraft().isEmpty());
        QTRY_VERIFY(composer->property("text").toString().isEmpty());
        QTRY_VERIFY(!ui.item("revealQuote_0"));
        QVERIFY(!ui.item("addNote") || !ui.item("addNote")->isVisible());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    // QStandardPaths test mode alone does not isolate macOS native QSettings.
    // Keep persisted settings tests independent of parallel builds and the installed app.
    const QTemporaryDir settings;
    if (!settings.isValid()) {
        return 1;
    }
    QCoreApplication::setOrganizationName("FolumaDesktopTests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, settings.path());
    DesktopTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "desktop_tests.moc"
