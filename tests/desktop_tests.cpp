#include "test_helpers.hpp"
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QtTest>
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
    void inlineEditingAndLocalImages()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 960}), qPrintable(ui.warnings.join("\n")));
        auto *view = ui.item("planText_a");
        QVERIFY(view);
        auto *text = named(view, "documentText");
        QVERIFY(text);
        const auto document = text->property("textDocument").value<QQuickTextDocument *>();
        const auto cursor = document->textDocument()->find("Türkçe");
        QVERIFY(cursor.hasSelection());
        QRectF rect;
        QVERIFY(QMetaObject::invokeMethod(text, "positionToRectangle", Q_RETURN_ARG(QRectF, rect),
                                          Q_ARG(int, cursor.selectionStart() + 3)));
        const auto point = text->mapToScene(rect.center()).toPoint();
        (void) ui.window->grabWindow();
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, point);
        QTest::mouseMove(ui.window, point);
        QTRY_VERIFY(ui.item("editTaskBlock_a") && ui.item("editTaskBlock_a")->parentItem()->opacity() > 0.9);
        const auto captureDir = qEnvironmentVariable("FOLUMA_EDITOR_CAPTURE");
        if (!captureDir.isEmpty()) {
            QVERIFY(ui.window->grabWindow().save(captureDir));
        }
        QVERIFY(ui.click("editTaskBlock_a"));
        QTRY_VERIFY(ui.item("taskTextEditor") && ui.item("taskTextEditor")->hasActiveFocus());
        auto *editor = ui.item("taskTextEditor");
        QVERIFY(editor->property("cursorPosition").toInt() > 2);
        const auto before = ui.host.model()->source();
        QTest::keyClick(ui.window, Qt::Key_End);
        ui.typeText(" edited");
        QVERIFY(ui.click("toolbarHeading"));
        QTRY_VERIFY(ui.item("insertSubheading"));
        QVERIFY(ui.click("insertSubheading"));
        QTRY_VERIFY(editor->property("text").toString().contains("#### Subheading"));
        QVERIFY(ui.click("applyTaskText"));
        QTRY_VERIFY(ui.host.model()->source() != before);
        QVERIFY(ui.host.model()->undo());
        QCOMPARE(ui.host.model()->source(), before);
        QImage image(10, 5, QImage::Format_RGB32);
        image.fill(Qt::red);
        const auto path = ui.dir.filePath("test image.png");
        QVERIFY(image.save(path));
        const auto markdown = ui.host.imageMarkdown(QUrl::fromLocalFile(path));
        QCOMPARE(markdown, "![Image](test%20image.png)");
        QCOMPARE(ui.host.localTaskImages(markdown, ui.file.fileName()),
                 QList<QUrl>{QUrl::fromLocalFile(QFileInfo(path).canonicalFilePath())});
        QVERIFY(ui.host.localTaskImages("![Remote](https://example.com/a.png)", ui.file.fileName()).isEmpty());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }

    void gutterAddsABlockAndDragReordersTasks()
    {
        DesktopUi ui;
        QVERIFY2(ui.open(QByteArray::fromStdString(fixture()), {1440, 1100}), qPrintable(ui.warnings.join("\n")));
        auto *model = ui.host.model();
        const auto before = model->source();
        auto *passage = ui.item("planText_a");
        QVERIFY(passage);
        const auto point = passage->mapToScene(QPointF(12, 8)).toPoint();
        QTest::mouseMove(ui.window, point);
        QTRY_VERIFY(ui.item("addTaskBlock_a") && ui.item("addTaskBlock_a")->isVisible());
        QVERIFY(ui.click("addTaskBlock_a"));
        QTRY_VERIFY(ui.item("addBlockHeading") && ui.item("addBlockHeading")->isVisible());
        QVERIFY(ui.click("addBlockHeading"));
        QTRY_VERIFY(ui.item("taskTextEditor"));
        QCOMPARE(ui.item("taskTextEditor")->property("selectedText").toString(), "### Heading");
        QVERIFY(ui.click("applyTaskText"));
        QTRY_VERIFY(model->source().contains("### Heading"));
        QVERIFY(model->undo());
        QCOMPARE(model->source(), before);

        (void) ui.window->grabWindow();
        passage = ui.item("planText_a");
        auto *destination = ui.item("planText_b");
        QVERIFY(passage && destination);
        QTest::mouseMove(ui.window, passage->mapToScene(QPointF(12, 8)).toPoint());
        QTRY_VERIFY(ui.item("taskGrip_a") && ui.item("taskGrip_a")->isVisible());
        auto *handle = ui.item("taskGrip_a");
        const auto start = handle->mapToScene(handle->boundingRect().center()).toPoint();
        const auto finish = destination->mapToScene(QPointF(16, 8)).toPoint();
        QVERIFY(ui.window->contentItem()->contains(finish));
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(ui.window, (start + finish) / 2);
        QTest::mouseMove(ui.window, finish);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, finish);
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
        const QVariantMap anchor{
            {"taskId", "b"}, {"revision", "0"}, {"start", 0}, {"end", quote.size()}, {"quote", quote}};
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
        QVERIFY(review->sendQueuedNote(0));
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
        QTRY_VERIFY(ui.item("viewConversationSuggestion_0"));
        QVERIFY(ui.click("viewConversationSuggestion_0"));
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
        const QStringList names{"toggleNavigation", "toggleConversation"};
        for (const auto name : {"undo", "redo", "save", "saveAs", "reloadDocument"}) {
            QVERIFY(!ui.item(QString::fromLatin1(name)));
        }
        const auto windowBounds = ui.window->contentItem()->boundingRect();
        auto brand = ui.item("headerBrand");
        auto toggle = ui.item("toggleNavigation");
        QVERIFY(brand && brand->isVisible() && toggle);
        const auto brandBounds = brand->mapRectToScene(brand->boundingRect());
        const auto toggleBounds = toggle->mapRectToScene(toggle->boundingRect());
        QVERIFY(brandBounds.top() > toggleBounds.center().y());
        QVERIFY(brandBounds.left() < toggleBounds.left());
        auto title = ui.item("planHeroTitle");
        QVERIFY(title && title->isVisible() && !title->property("text").toString().isEmpty());
        auto outlineItem = ui.item("navigate_a");
        QVERIFY(outlineItem && outlineItem->isVisible());
        QVERIFY(outlineItem->height() >= 32);
        const auto snapshot = ui.window->grabWindow();
        const auto sample = outlineItem->mapToScene(QPointF(outlineItem->width() - 4, outlineItem->height() / 2));
        const auto captureDir = qEnvironmentVariable("FOLUMA_CAPTURE_DIR");
        if (!captureDir.isEmpty()) {
            QVERIFY(snapshot.save(captureDir + "/outline-" + QString::number(viewport.width()) + ".png"));
        }
        QVERIFY(snapshot.pixelColor((sample * snapshot.devicePixelRatio()).toPoint()).lightness() < 90);
        auto firstSection = ui.item("planSectionNumber_a");
        QVERIFY(firstSection && firstSection->isVisible());
        QCOMPARE(firstSection->property("text").toString(), "01");
        const auto plan = ui.item("desktopDocument");
        const auto conversation = ui.item("conversationPanel");
        QVERIFY(plan && conversation);
        const auto planBounds = plan->mapRectToScene(plan->boundingRect());
        const auto conversationBounds = conversation->mapRectToScene(conversation->boundingRect());
        QVERIFY(planBounds.right() < conversationBounds.left());
        QCOMPARE(planBounds.top(), conversationBounds.top());
        QVERIFY(planBounds.top() <= windowBounds.top() + 8);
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
                QVERIFY(bounds.left() >= 96);
            }
#endif
            previous = bounds;
        }
#ifdef Q_OS_MACOS
        QVERIFY(!ui.item("closeWindow"));
#endif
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
        auto view = ui.item("planText");
        QVERIFY(view);
        auto text = named(view, "documentText");
        QVERIFY(text);
        const auto document = text->property("textDocument").value<QQuickTextDocument *>();
        QVERIFY(document);
        const auto cursor = document->textDocument()->find("block");
        QVERIFY(cursor.hasSelection());
        QRectF rect;
        QVERIFY(QMetaObject::invokeMethod(text, "positionToRectangle", Q_RETURN_ARG(QRectF, rect),
                                          Q_ARG(int, cursor.selectionStart() + 2)));
        const auto point = text->mapToScene(rect.center()).toPoint();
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
        QCOMPARE(queued.value("anchor").toMap().value("quote").toString(), "Second block with detail.");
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
        const auto revisit = text->mapToScene(rect.center()).toPoint();
        QVERIFY(documentView->mapRectToScene(documentView->boundingRect()).contains(revisit));
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier, revisit);
        const auto selectedAnchor = queued.value("anchor").toMap();
        QTRY_COMPARE(documentView->property("activeBlock").toMap().value("revision"), selectedAnchor.value("revision"));
        QCOMPARE(documentView->property("activeBlock").toMap().value("start"), selectedAnchor.value("start"));
        QTRY_VERIFY(ui.item("messageState_0")->property("text").toString().contains("Selected block"));
        QVERIFY(ui.click("sendQueuedNote_0"));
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
        QTest::newRow("reject") << QString("b") << QString("açıklama") << QString("rejected");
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
        auto view = ui.item(task.isEmpty() ? "planText" : "planText_" + task);
        QVERIFY(view && view->isVisible());
        auto text = named(view, "documentText");
        QVERIFY(text);
        const auto document = text->property("textDocument").value<QQuickTextDocument *>();
        QVERIFY(document);
        const auto cursor = document->textDocument()->find(quote);
        QVERIFY(cursor.hasSelection());
        QRectF start, end;
        QVERIFY(QMetaObject::invokeMethod(text, "positionToRectangle", Q_RETURN_ARG(QRectF, start),
                                          Q_ARG(int, cursor.selectionStart())));
        QVERIFY(QMetaObject::invokeMethod(text, "positionToRectangle", Q_RETURN_ARG(QRectF, end),
                                          Q_ARG(int, cursor.selectionEnd())));
        const auto from = text->mapToScene(start.center()).toPoint();
        const auto to = text->mapToScene(end.center()).toPoint();
        QTest::mousePress(ui.window, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(ui.window, (from + to) / 2);
        QTest::mouseMove(ui.window, to);
        QTest::mouseRelease(ui.window, Qt::LeftButton, Qt::NoModifier, to);
        QTRY_COMPARE(text->property("selectedText").toString(), quote);
        QVERIFY(ui.click("addNote"));
        QTRY_VERIFY(panel->isVisible() && composer->hasActiveFocus());
        QVERIFY(ui.item("draftQuote") && ui.item("draftQuote")->isVisible());
        QCOMPARE(ui.item("draftQuote")->property("text").toString(), quote);
        const auto anchor = review->anchor();
        QCOMPARE(anchor.value("taskId").toString(), task);
        QCOMPARE(anchor.value("start").toInt(), cursor.selectionStart());
        QCOMPARE(anchor.value("end").toInt(), cursor.selectionEnd());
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
            QVERIFY(ui.click(decision == "accepted" ? "acceptProposal" : "rejectProposal"));
            if (decision == "accepted") {
                QCOMPARE(ui.host.model()->revision(), 1);
                QCOMPARE(ui.host.model()->task(task).value("description"), proposal.value("after"));
                QVERIFY(ui.click("openDocumentMenu"));
                QTRY_VERIFY(ui.item("undoDocumentAction"));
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
        QVERIFY(!ui.host.openPath(other));
        QVERIFY(ui.host.openPath(other, true));
        QVERIFY(review->messages().isEmpty() && review->requests().isEmpty());
        QVERIFY(review->anchor().isEmpty() && review->conversationDraft().isEmpty());
        QTRY_VERIFY(composer->property("text").toString().isEmpty());
        QTRY_VERIFY(!ui.item("revealQuote_0"));
        QVERIFY(!ui.item("addNote") || !ui.item("addNote")->isVisible());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join("\n")));
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    DesktopTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "desktop_tests.moc"
