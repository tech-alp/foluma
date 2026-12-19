#include "test_helpers.hpp"
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTemporaryDir>
#include <QtTest>
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>

using namespace foluma::desktop;
static void typeText(QWindow *window, const char *text)
{
    for (const char c : QByteArray(text)) {
        QTest::keyClick(window, c);
    }
}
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
class ReviewUiTests : public QObject
{
    Q_OBJECT
private slots:
    void hostQueueProtectsDraftsAndResetsOnDocumentChange()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("plan.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray::fromStdString(fixture()));
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(path));
        auto review = host.review();
        review->setDraft("a", "A <test> 123 # yorum");
        review->setDraft("b", "B taslağı");
        QCOMPARE(review->draft("a"), "A <test> 123 # yorum");
        QVERIFY(host.pendingChanges());
        QVERIFY(!host.reload());
        QVERIFY(review->propose("a"));
        QCOMPARE(review->requests().size(), 1);
        auto entry = review->requests().front().toMap();
        QCOMPARE(entry["taskId"].toString(), "a");
        QCOMPARE(entry["comment"].toString(), "A <test> 123 # yorum");
        QVERIFY(host.save());
        QCOMPARE(host.model()->revision(), 0);
        QVERIFY(host.pendingChanges()); // Save must not apply a comment draft or proposal.
        host.model()->setNoteDraft("b", "existing user note");
        QVERIFY(!review->accept(entry["id"].toString(), "a"));
        QVERIFY(host.model()->applyAllNotes());
        QVERIFY(!review->accept(entry["id"].toString(), "a")); // note command made the proposal stale
        QVERIFY(host.reload(true));
        QVERIFY(review->requests().empty());
        QVERIFY(!review->hasDrafts());
        QVERIFY(!review->accept(entry["id"].toString(), "a"));
        QCOMPARE(host.model()->revision(), 0);
        QVERIFY(!host.pendingChanges());
    }
    void applicationApprovalRequiresTheExpectedTask()
    {
        QTemporaryDir dir;
        QFile file(dir.filePath("plan.md"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray::fromStdString(fixture()));
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(file.fileName()));
        auto review = host.review();
        review->setDraft("a", "A request");
        QVERIFY(review->propose("a"));
        review->setDraft("b", "B request");
        QVERIFY(review->propose("b"));
        const auto before = host.model()->source();
        QVERIFY(!review->accept("2", "a"));
        QVERIFY(!review->accept("2", ""));
        QVERIFY(!review->accept("2", "unknown"));
        QCOMPARE(host.model()->source(), before);
        QCOMPARE(host.model()->revision(), 0);
        QCOMPARE(review->proposal("2")["status"].toString(), "pending");
        QVERIFY(review->accept("2", "b"));
        QCOMPARE(host.model()->revision(), 1);
        QCOMPARE(host.model()->task("a")["description"].toString(),
                 QString::fromUtf8(foluma::plan(foluma::planCodec()->parse(fixture())).tasks[0].description));
        QVERIFY(host.model()->undo());
        QCOMPARE(host.model()->source(), before);
    }
    void selectionChangeApprovesOnlyTheVisibleTask_data()
    {
        QTest::addColumn<QString>("component");
        QTest::addColumn<bool>("qanava");
#ifdef FOLUMA_WITH_QANAVA
        QTest::newRow("basic-qanava") << QString("Main") << true;
#endif
        QTest::newRow("basic-shapes") << QString("Main") << false;
    }
    void selectionChangeApprovesOnlyTheVisibleTask()
    {
        QFETCH(QString, component);
        QFETCH(bool, qanava);
        QTemporaryDir dir;
        QFile input(QStringLiteral(FOLUMA_FIXTURES "/plan-map-demo.md"));
        QVERIFY(input.open(QIODevice::ReadOnly));
        QFile file(dir.filePath("plan.md"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(input.readAll());
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(file.fileName()));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings << error.toString();
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.TestHost", component);
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join("\n")));
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1440, 960);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto item = [&](const QString &name) { return named(window->contentItem(), name); };
        auto click = [&](const QString &name) {
            (void) window->grabWindow();
            auto target = item(name);
            if (!target || !target->isVisible() || !target->isEnabled()) {
                return false;
            }
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint());
            return true;
        };
        auto view = item("planView");
        QVERIFY(view);
        view->setProperty("activeTab", 2);
        QTRY_VERIFY(item("mapViewport"));
        item("mapViewport")->setProperty("qanavaEnabled", qanava);
        QTRY_COMPARE(item("qanavaGraph") != nullptr, qanava);
        view->setProperty("selectedId", "drag");
        host.review()->setDraft("drag", "Drag feedback");
        QVERIFY(host.review()->propose("drag"));
        const auto dragProposal = host.review()->proposal("1");
        view->setProperty("selectedId", "keyboard");
        host.review()->setDraft("keyboard", "Keyboard feedback");
        QVERIFY(host.review()->propose("keyboard"));
        const auto keyboardBefore = host.model()->task("keyboard")["description"].toString();
        const auto before = host.model()->source();
        QVERIFY(click("openReview"));
        auto panel = window->findChild<QObject *>("reviewPanel");
        QVERIFY(panel);
        QTRY_COMPARE(panel->property("position").toReal(), 1.0);
        QTRY_COMPARE(panel->property("requestId").toString(), "2");
        auto keyboardCard = item("map-task-keyboard");
        QVERIFY(keyboardCard);
        keyboardCard->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Left);
        QTRY_COMPARE(view->property("selectedId").toString(), "drag");
        QTRY_COMPARE(panel->property("requestId").toString(), "1");
        QCOMPARE(item("reviewBefore")->property("text").toString(), dragProposal["before"].toString());
        QCOMPARE(item("reviewAfter")->property("text").toString(), dragProposal["after"].toString());
        panel->setProperty("requestId", "2");
        QTRY_VERIFY(!item("acceptProposal")->isEnabled());
        QCOMPARE(item("reviewBefore")->property("text").toString(), "");
        QCOMPARE(item("reviewAfter")->property("text").toString(), "");
        QVERIFY(!host.review()->accept("2", "drag"));
        QCOMPARE(host.model()->source(), before);
        QCOMPARE(host.model()->revision(), 0);
        panel->setProperty("requestId", "1");
        QTRY_VERIFY(item("acceptProposal")->isEnabled());
        const auto shownTask = host.review()->proposal(panel->property("requestId").toString())["taskId"].toString();
        qInfo() << "selection approval" << component << "qanava" << qanava << "selected" << view->property("selectedId")
                << "proposalTask" << shownTask;
        QVERIFY(click("acceptProposal"));
        QTRY_COMPARE(host.model()->revision(), 1);
        const auto dragAfter = host.model()->task("drag")["description"].toString();
        const auto keyboardAfter = host.model()->task("keyboard")["description"].toString();
        window->setProperty("allowClose", true);
        window->close();
        QCOMPARE(shownTask, "drag");
        QCOMPARE(dragAfter, dragProposal["after"].toString());
        QCOMPARE(keyboardAfter, keyboardBefore);
        QVERIFY(host.model()->undo());
        QCOMPARE(host.model()->source(), before);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
    }
    void reviewFlow_data()
    {
        QTest::addColumn<QString>("component");
        QTest::newRow("basic") << QString("Main");
    }
    void reviewFlow()
    {
        QFETCH(QString, component);
        QTemporaryDir dir;
        QFile fixtureFile(QStringLiteral(FOLUMA_FIXTURES "/plan-map-demo.md"));
        QVERIFY(fixtureFile.open(QIODevice::ReadOnly));
        const auto bytes = fixtureFile.readAll();
        const auto path = dir.filePath("plan.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(bytes);
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(path));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings << error.toString();
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.TestHost", component);
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join("\n")));
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1440, 960);
        window->show();
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        qInfo() << "QtTest window exposed" << QGuiApplication::platformName() << "active" << window->isActive();
        auto item = [&](const QString &name) { return named(window->contentItem(), name); };
        auto click = [&](const QString &name) {
            (void) window->grabWindow();
            auto target = item(name);
            if (!target || !target->isVisible() || !target->isEnabled()) {
                return false;
            }
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint());
            return true;
        };
        auto view = item("planView");
        QVERIFY(view);
        view->setProperty("activeTab", 2);
        QTRY_VERIFY(item("map-task-drag"));
        QTest::qWait(150);
        QVERIFY(click("map-task-drag"));
        QTRY_COMPARE(view->property("selectedId").toString(), "drag");
        auto original = host.model()->source();
        QVERIFY(click("openReview"));
        QTRY_VERIFY(item("reviewComment"));
        auto comment = item("reviewComment");
        comment->forceActiveFocus();
        typeText(window, "More detail 123 # <example>");
        QTRY_VERIFY(host.review()->hasDrafts());
        const auto unsent = host.review()->draft("drag");
        QVERIFY(host.saveAs(QUrl::fromLocalFile(dir.filePath("copy.md"))));
        QCOMPARE(host.review()->draft("drag"), unsent);
        QVERIFY(click("openReview"));
        QTRY_VERIFY(item("reviewComment")->isVisible());
        auto panel = window->findChild<QObject *>("reviewPanel");
        QVERIFY(panel);
        QTRY_COMPARE(panel->property("position").toReal(), 1.0);
        QCOMPARE(item("reviewComment")->property("text").toString(), unsent);
        QVERIFY(click("requestProposal"));
        QTRY_COMPARE(host.review()->requests().size(), 1);
        QCOMPARE(host.model()->source(), original);
        QCOMPARE(host.model()->revision(), 0);
        auto proposal = host.review()->proposal(host.review()->requests().front().toMap()["id"].toString());
        QCOMPARE(proposal["taskId"].toString(), "drag");
        QCOMPARE(proposal["comment"].toString(), "More detail 123 # <example>");
        QCOMPARE(item("reviewBefore")->property("text").toString(), proposal["before"].toString());
        QCOMPARE(item("reviewAfter")->property("text").toString(), proposal["after"].toString());
        QDir().mkpath("test-artifacts");
        QTRY_COMPARE(panel->property("position").toReal(), 1.0);
        qInfo() << "review screenshot" << component << "platform" << QGuiApplication::platformName() << "graphics"
                << window->rendererInterface()->graphicsApi() << window->size() << "DPR" << window->devicePixelRatio();
        QVERIFY(window->grabWindow().save("test-artifacts/review-proposal-" + component + ".png"));
        window->resize(800, 700);
        QTRY_VERIFY(item("acceptProposal")->mapRectToScene(item("acceptProposal")->boundingRect()).right() <=
                    window->width());
        QTest::qWait(50);
        QVERIFY(window->grabWindow().save("test-artifacts/review-narrow-" + component + ".png"));
        window->resize(1440, 960);
        QVERIFY(click("acceptProposal"));
        QTRY_COMPARE(host.model()->revision(), 1);
        QCOMPARE(host.model()->task("drag")["description"].toString(), proposal["after"].toString());
        QVERIFY(click("reviewUndo"));
        QTRY_COMPARE(host.model()->revision(), 2);
        QCOMPARE(host.model()->source(), original);
        QVERIFY(host.model()->redo());
        QCOMPARE(host.model()->task("drag")["description"].toString(), proposal["after"].toString());
        QVERIFY(click("closeReview"));
        view->setProperty("activeTab", 1);
        QCOMPARE(view->property("selectedId").toString(), "drag");
        QCOMPARE(host.model()->doing()->index(0, 0).data(foluma::quick::PlanListModel::Id).toString(), "drag");
        QCOMPARE(host.model()->doing()->index(0, 0).data(foluma::quick::PlanListModel::Description).toString(),
                 proposal["after"].toString());
        QVERIFY(host.save());
        QVERIFY(!host.pendingChanges());
        QVERIFY(host.reload());
        QVERIFY(host.review()->requests().empty());
        QCOMPARE(host.model()->task("drag")["description"].toString(), proposal["after"].toString());
        // Reject through the UI, then prove another user's edit disables acceptance.
        view->setProperty("activeTab", 2);
        view->setProperty("selectedId", "drag");
        QVERIFY(click("openReview"));
        QTRY_VERIFY(item("reviewComment")->isVisible());
        comment = item("reviewComment");
        comment->forceActiveFocus();
        typeText(window, "Reject");
        QVERIFY(click("requestProposal"));
        QTRY_COMPARE(host.review()->requests().size(), 1);
        auto saved = host.model()->source();
        QVERIFY(click("rejectProposal"));
        QTRY_COMPARE(host.review()->requests()[0].toMap()["status"].toString(), "rejected");
        QCOMPARE(host.model()->source(), saved);
        comment->forceActiveFocus();
        typeText(window, "Stale");
        QVERIFY(click("requestProposal"));
        QTRY_COMPARE(host.review()->requests().size(), 2);
        QVERIFY(host.model()->setStatus("keyboard", "doing", host.model()->revision()));
        QTRY_VERIFY(!item("acceptProposal")->isEnabled());
        QVERIFY(!host.review()->accept(host.review()->requests()[1].toMap()["id"].toString(), "drag"));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
        window->setProperty("allowClose", true);
        window->close();
    }
};
int main(int argc, char **argv)
{
    QQuickStyle::setStyle("Basic");
    QGuiApplication app(argc, argv);
    ReviewUiTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "review_ui_tests.moc"
