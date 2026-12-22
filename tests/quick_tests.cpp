#include "test_helpers.hpp"
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QtTest>
#include <plan_model.hpp>
#ifndef FOLUMA_UI_MODULE
#define FOLUMA_UI_MODULE "Foluma.PlanTabs"
#endif
using namespace foluma;
using namespace foluma::quick;
static bool configureUiEngine(QQmlEngine &engine)
{
    (void) engine;
    return true;
}
class QuickTests : public QObject
{
    Q_OBJECT
private slots:

    void modelDeletionDuringDraftCommit_data()
    {
        QTest::addColumn<bool>("allNotes");
        QTest::newRow("one") << false;
        QTest::newRow("all") << true;
    }
    void modelDeletionDuringDraftCommit()
    {
        QFETCH(bool, allNotes);
        auto session = std::make_shared<Session>(planCodec(), fixture());
        auto model = std::make_unique<PlanListModel>(session);
        model->setNoteDraft("a", "committed note");
        if (allNotes) {
            model->setNoteDraft("b", "second note");
        }
        connect(model.get(), &PlanListModel::sessionChanged, this, [&] { model.reset(); });
        auto current = model.get();
        QVERIFY(allNotes ? current->applyAllNotes() : current->applyNote("a", 0));
        QVERIFY(!model);
        QCOMPARE(session->revision(), 1);
        QCOMPARE(plan(session->state()).tasks[0].note, std::string("committed note"));
        if (allNotes) {
            QCOMPARE(plan(session->state()).tasks[1].note, std::string("second note"));
        }
        QVERIFY(session->canUndo());
        QVERIFY(session->undo(1));
        QCOMPARE(session->state().source, fixture());
    }
    void commandsRetainLastSessionOwner_data()
    {
        QTest::addColumn<QString>("operation");
        QTest::addColumn<bool>("fromDataChanged");
        for (const auto &operation : {"status", "reviewed", "undo", "redo", "saved", "direct"}) {
            for (bool dataChanged : {false, true}) {
                QTest::newRow(qPrintable(QString(operation) + (dataChanged ? "-data" : "-session")))
                    << QString(operation) << dataChanged;
            }
        }
    }
    void commandsRetainLastSessionOwner()
    {
        QFETCH(QString, operation);
        QFETCH(bool, fromDataChanged);
        auto model = std::make_unique<PlanListModel>(std::make_shared<Session>(planCodec(), fixture()));
        if (operation == "undo" || operation == "redo" || operation == "saved") {
            QVERIFY(model->setStatus("a", "done", 0));
        }
        if (operation == "redo") {
            QVERIFY(model->undo());
        }
        std::weak_ptr<Session> weak = model->session();
        bool aliveInsideSignal = false;
        auto remove = [&] {
            model.reset();
            aliveInsideSignal = !weak.expired();
        };
        if (fromDataChanged) {
            connect(model.get(), &PlanListModel::dataChanged, this, remove);
        }
        else {
            connect(model.get(), &PlanListModel::sessionChanged, this, remove);
        }
        auto current = model.get();
        bool success = false;
        if (operation == "status") {
            success = current->setStatus("a", "done", 0);
        }
        else if (operation == "reviewed") {
            success = current->setReviewed("a", true, 0);
        }
        else if (operation == "undo") {
            success = current->undo();
        }
        else if (operation == "redo") {
            success = current->redo();
        }
        else if (operation == "saved") {
            const auto snapshot = current->session()->snapshot();
            current->session()->markSaved(snapshot);
            success = true;
        }
        else {
            success = bool(current->session()->execute({{"doc", "a", "status", std::string("done")}}, 0));
        }
        QVERIFY(success);
        QVERIFY(!model);
        QVERIFY(aliveInsideSignal);
        QVERIFY(weak.expired());
    }
    void modelDeletionFromDataChangedDuringDraftCommit_data()
    {
        QTest::addColumn<bool>("allNotes");
        QTest::addColumn<bool>("retainSession");
        QTest::newRow("one-retained") << false << true;
        QTest::newRow("all-retained") << true << true;
        QTest::newRow("one-last-owner") << false << false;
        QTest::newRow("all-last-owner") << true << false;
    }
    void modelDeletionFromDataChangedDuringDraftCommit()
    {
        QFETCH(bool, allNotes);
        QFETCH(bool, retainSession);
        auto session = std::make_shared<Session>(planCodec(), fixture());
        std::weak_ptr<Session> weak = session;
        auto model = std::make_unique<PlanListModel>(session);
        model->setNoteDraft("a", "committed note");
        if (allNotes) {
            model->setNoteDraft("b", "second note");
        }
        QString committedSource;
        qulonglong committedRevision = 0;
        bool aliveInsideSignal = false;
        connect(model.get(), &PlanListModel::dataChanged, this, [&] {
            committedSource = model->source();
            committedRevision = model->revision();
            model.reset();
            aliveInsideSignal = !weak.expired();
        });
        if (!retainSession) {
            session.reset();
        }
        auto current = model.get();
        QVERIFY(allNotes ? current->applyAllNotes() : current->applyNote("a", 0));
        QVERIFY(!model);
        QVERIFY(aliveInsideSignal);
        QCOMPARE(committedRevision, 1);
        const auto committed = planCodec()->parse(committedSource.toStdString());
        QCOMPARE(plan(committed).tasks[0].note, std::string("committed note"));
        if (allNotes) {
            QCOMPARE(plan(committed).tasks[1].note, std::string("second note"));
        }
        if (retainSession) {
            QCOMPARE(session->revision(), 1);
            QVERIFY(session->undo(1));
            QCOMPARE(session->state().source, fixture());
        }
        else {
            QVERIFY(weak.expired());
        }
    }
    void noteDraftBlocksDocumentUndoUntilItIsApplied()
    {
        PlanListModel model(std::make_shared<Session>(planCodec(), fixture()));
        QVERIFY(model.setStatus("a", "done", 0));
        QSignalSpy errors(&model, &PlanListModel::errorOccurred);
        model.setNoteDraft("a", "pending note");
        QVERIFY(!model.undo());
        QVERIFY(!model.document()->undo());
        QCOMPARE(errors.size(), 2);
        QVERIFY(model.applyAllNotes());
        QVERIFY(model.document()->undo());
        QVERIFY(model.undo());
    }
    void previewAndHighlightedSourceDoNotMutateTheSession()
    {
        auto session = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(session);
        QQmlApplicationEngine engine;
        QVERIFY(configureUiEngine(engine));
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(1100, 700);
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        window.show();
        auto preview = root->findChild<QQuickItem *>("descriptionPreview");
        QVERIFY(preview);
        auto document = preview->property("textDocument").value<QQuickTextDocument *>();
        QVERIFY(document);
        const auto plain = document->textDocument()->toPlainText();
        QVERIFY(plain.contains("Ayrıntı"));
        QVERIFY(!plain.contains("###"));
        root->setProperty("activeTab", 3);
        QTest::qWait(50);
        auto source = root->findChild<QQuickItem *>("sourceText");
        QVERIFY(source);
        QVERIFY(source->property("readOnly").toBool());
        auto sourceDoc = source->property("textDocument").value<QQuickTextDocument *>();
        QVERIFY(sourceDoc);
        QCOMPARE(sourceDoc->textDocument()->toPlainText(), QString::fromStdString(fixture()).replace("\r\n", "\n"));
        bool colored = false;
        for (auto block = sourceDoc->textDocument()->begin(); block.isValid(); block = block.next()) {
            colored |= !block.layout()->formats().isEmpty();
        }
        QVERIFY(colored);
        const auto json = sourceDoc->textDocument()->find("documentId").block();
        auto syntaxAt = [&](int position) {
            for (const auto &range : json.layout()->formats()) {
                if (range.start <= position && range.start + range.length > position) {
                    return range.format.foreground().color();
                }
            }
            return QColor();
        };
        const auto key = syntaxAt(json.text().indexOf("documentId")), value = syntaxAt(json.text().indexOf("doc\""));
        QVERIFY2(key.isValid() && value.isValid() && key != value,
                 "First source load must distinguish JSON keys and strings without changing theme");
        QCOMPARE(session->revision(), 0);
        QVERIFY(!model.dirty());
        QCOMPARE(session->state().source, fixture());
    }
    void tabIntoNoteAfterLongDescriptionRevealsCaret()
    {
        const auto source = replaced(fixture(), "- Kontrol et.",
                                     QString("Long paragraph with wrapped content.\n\n").repeated(150).toStdString());
        auto session = std::make_shared<Session>(planCodec(), source);
        PlanListModel model(session);
        QQmlApplicationEngine engine;
        QVERIFY(configureUiEngine(engine));
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(720, 760);
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        window.show();
        auto preview = root->findChild<QQuickItem *>("descriptionPreview");
        auto editor = root->findChild<QQuickItem *>("noteEditor");
        auto viewport = root->findChild<QQuickItem *>("detailsScroll");
        QVERIFY(preview);
        QVERIFY(editor);
        QVERIFY(viewport);
        QTRY_VERIFY(preview->height() > viewport->height());
        QVERIFY(!preview->childItems().isEmpty());
        preview->childItems().first()->forceActiveFocus();
        QTest::keyClick(&window, Qt::Key_Tab);
        QTRY_VERIFY(editor->hasActiveFocus());
        const auto caret = editor->mapRectToItem(viewport, editor->property("cursorRectangle").toRectF());
        QVERIFY2(caret.top() >= 0 && caret.bottom() <= viewport->height(),
                 qPrintable(QString("caret y=%1..%2, viewport=%3, contentY=%4")
                                .arg(caret.top())
                                .arg(caret.bottom())
                                .arg(viewport->height())
                                .arg(viewport->property("contentY").toReal())));
        QCOMPARE(session->revision(), 0);
        QVERIFY(!model.hasDrafts());
        QVERIFY(!model.dirty());
    }
    void sourceKeyboardNavigationRevealsCaret()
    {
        const auto source =
            replaced(fixture(), "- Kontrol et.", QString("Long paragraph.\n\n").repeated(150).toStdString());
        auto session = std::make_shared<Session>(planCodec(), source);
        PlanListModel model(session);
        QQmlApplicationEngine engine;
        QVERIFY(configureUiEngine(engine));
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(720, 760);
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        window.show();
        root->setProperty("activeTab", 3);
        QTest::qWait(50);
        auto sourceView = root->findChild<QQuickItem *>("sourceText");
        QVERIFY(sourceView);
        QVERIFY(!sourceView->childItems().isEmpty());
        auto text = sourceView->childItems().first();
        auto viewport = sourceView->parentItem();
        while (viewport && viewport->metaObject()->indexOfProperty("contentY") < 0) {
            viewport = viewport->parentItem();
        }
        QVERIFY(viewport);
        text->forceActiveFocus();
        const auto keys = QKeySequence::keyBindings(QKeySequence::MoveToEndOfDocument);
        QVERIFY(!keys.isEmpty());
        for (int i = 0; i < keys.first().count(); ++i) {
            QTest::keyClick(&window, keys.first()[i].key(), keys.first()[i].keyboardModifiers());
        }
        QTRY_COMPARE(text->property("cursorPosition").toInt(), QString::fromStdString(source).size());
        const auto caret = text->mapRectToItem(viewport, text->property("cursorRectangle").toRectF());
        QVERIFY2(caret.top() >= 0 && caret.bottom() <= viewport->height() + 1,
                 qPrintable(QString("source caret y=%1..%2, viewport=%3, contentY=%4")
                                .arg(caret.top())
                                .arg(caret.bottom())
                                .arg(viewport->height())
                                .arg(viewport->property("contentY").toReal())));
        QCOMPARE(session->revision(), 0);
        QVERIFY(!model.dirty());
    }
    void standaloneViewCreatesAndSwitchesTabsWithoutWarnings()
    {
        auto session = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(session);
        QQmlApplicationEngine engine;
        QVERIFY(configureUiEngine(engine));
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings << error.toString();
            }
        });
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(1100, 700);
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        window.show();
        for (int tab = 0; tab < 4; ++tab) {
            root->setProperty("activeTab", tab);
            QTest::qWait(20);
        }
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
    }
    void userTitlesAreAlwaysPlainText_data()
    {
        QTest::addColumn<QString>("title");
        QTest::newRow("markup") << QStringLiteral("<b>Literal task title</b>");
        QTest::newRow("local-image") << QStringLiteral("<img src=\"file:///foluma-no-such-image.png\">");
        QTest::newRow("remote-image") << QStringLiteral(
            "<img src=\"https://example.invalid/foluma-no-such-image.png\">");
    }
    void userTitlesAreAlwaysPlainText()
    {
        QFETCH(QString, title);
        auto source = replaced(fixture(), "İlk iş", title.toStdString());
        auto s = std::make_shared<Session>(planCodec(), source);
        PlanListModel model(s);
        QQmlApplicationEngine engine;
        QVERIFY(configureUiEngine(engine));
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(1100, 700);
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        window.show();
        for (int tab = 0; tab < 2; ++tab) {
            root->setProperty("activeTab", tab);
            QTest::qWait(50);
            int titles = 0;
            std::function<void(QQuickItem *)> check = [&](QQuickItem *item) {
                if (item->isVisible() && item->property("text").toString() == title &&
                    item->metaObject()->indexOfProperty("textFormat") >= 0) {
                    ++titles;
                    QCOMPARE(item->property("textFormat").toInt(), 0);
                }
                for (auto child : item->childItems()) {
                    check(child);
                }
            };
            check(root);
            QVERIFY(titles > 0);
        }
    }
    void keyboardNoteSurvivesSelectionAndViewSwitches()
    {
        auto s = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(s);
        QQmlApplicationEngine engine;
        QVERIFY(configureUiEngine(engine));
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(root);
        QQuickWindow window;
        window.resize(1100, 700);
        root->setParentItem(window.contentItem());
        root->setSize(window.size());
        window.show();
        auto editor = root->findChild<QQuickItem *>("noteEditor");
        QVERIFY(editor);
        QTRY_VERIFY_WITH_TIMEOUT(editor->width() > 500, 1000);
        editor->forceActiveFocus();
        QTest::keyClick(&window, Qt::Key_N);
        QTest::keyClick(&window, Qt::Key_O);
        QTest::keyClick(&window, Qt::Key_T);
        QTRY_COMPARE(model.task("a")["draftNote"].toString(), "not");
        root->setProperty("selectedId", "b");
        QTRY_COMPARE(editor->property("text").toString(), "");
        root->setProperty("selectedId", "a");
        QTRY_COMPARE(editor->property("text").toString(), "not");
        root->setProperty("activeTab", 1);
        QVERIFY(model.setStatus("a", "done", 0));
        root->setProperty("activeTab", 0);
        QTRY_COMPARE(editor->property("text").toString(), "not");
        QVERIFY(model.applyNote("a", 1));
        QCOMPARE(model.task("a")["note"].toString(), "not");
        QVERIFY(!model.hasDrafts());
        QTest::qWait(50);
        QDir().mkpath("test-artifacts");
        window.grabWindow().save("test-artifacts/focus.png");
        root->setProperty("activeTab", 1);
        QTest::qWait(50);
        window.grabWindow().save("test-artifacts/kanban.png");
    }

    void sharedSessionUpdatesBothModels()
    {
        auto s = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel first(s), second(s);
        QCOMPARE(first.rowCount(), 2);
        QSignalSpy a(&first, &PlanListModel::sessionChanged), b(&second, &PlanListModel::sessionChanged);
        QVERIFY(first.setStatus("a", "done", 0));
        QCOMPARE(second.task("a")["status"].toString(), "done");
        QCOMPARE(a.size(), 1);
        QCOMPARE(b.size(), 1);
        QCOMPARE(first.todo()->rowCount(), 0);
        QCOMPARE(first.done()->rowCount(), 1);
        QSignalSpy error(&second, &PlanListModel::errorOccurred);
        QVERIFY(!second.setStatus("a", "todo", 0));
        QCOMPARE(error.size(), 1);
        QCOMPARE(a.size(), 1);
    }
    void noteDraftIsOneCommandAndSurvivesOtherChanges()
    {
        auto s = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(s);
        model.setNoteDraft("a", "draft 🧪");
        QVERIFY(model.hasDrafts());
        QCOMPARE(s->revision(), 0);
        QVERIFY(model.setStatus("b", "done", 0));
        QCOMPARE(model.task("a")["draftNote"].toString(), "draft 🧪");
        QVERIFY(model.applyNote("a", 1));
        QVERIFY(!model.hasDrafts());
        QCOMPARE(s->revision(), 2);
        QCOMPARE(model.task("a")["note"].toString(), "draft 🧪");
        QVERIFY(model.undo());
        QCOMPARE(model.task("a")["note"].toString(), "");
    }
    void qmlViewsShareSelectionAndSession()
    {
        auto s = std::make_shared<Session>(planCodec(), fixture());
        PlanListModel model(s);
        QQmlApplicationEngine engine;
        QVERIFY(configureUiEngine(engine));
        engine.setInitialProperties({{"sourceModel", QVariant::fromValue(&model)}});
        engine.loadFromModule(FOLUMA_UI_MODULE, "PlanView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto root = engine.rootObjects().first();
        auto focus = root->findChild<QObject *>("focusView");
        auto kanban = root->findChild<QObject *>("kanbanView");
        QVERIFY(focus);
        QVERIFY(kanban);
        QCOMPARE(root->property("selectedId").toString(), "a");
        QVERIFY(QMetaObject::invokeMethod(focus, "chooseStatus", Q_ARG(QString, QStringLiteral("done"))));
        QTRY_COMPARE(model.task("a")["status"].toString(), "done");
        QCOMPARE(model.done()->rowCount(), 1);
        root->setProperty("activeTab", 1);
        QVERIFY(model.setReviewed("a", true, model.revision()));
        QTRY_VERIFY(focus->property("currentTask").toMap()["reviewed"].toBool());
        QCOMPARE(focus->property("currentTask").toMap()["status"].toString(), "done");
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QuickTests test;
    return QTest::qExec(&test, argc, argv);
}
#include "quick_tests.moc"
