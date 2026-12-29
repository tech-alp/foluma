#include "test_helpers.hpp"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
#include <viewer_controller.hpp>

using namespace foluma::desktop;
class ChangeSetAgentTests : public QObject
{
    Q_OBJECT

private slots:
    void proposesAnAtomicScopedChangeWithOneUndo()
    {
        QTemporaryDir folder;
        QFile file(folder.filePath("review.md"));
        const auto original = QByteArray::fromStdString(fixture());
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(original), original.size());
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(file.fileName()));
        auto *review = host.review();
        auto *model = host.model();
        QVERIFY(review->startAgentBridge());
        const auto endpoint = review->agentEndpoint();
        const auto quote = model->blocks()->block("b3").value("content").toString();
        QVERIFY(review->queueNote({{"blockId", "b3"},
                                   {"taskId", "a"},
                                   {"revision", "0"},
                                   {"start", 0},
                                   {"end", quote.size()},
                                   {"quote", quote}},
                                  "Update task A"));
        QProcess poll;
        poll.start(QStringLiteral(FOLUMA_CLI), {"poll", endpoint});
        QTRY_VERIFY(review->agentReady());
        QVERIFY(review->sendMessage());
        QTRY_COMPARE(poll.state(), QProcess::NotRunning);
        QCOMPARE(poll.exitCode(), 0);
        const auto request = QJsonDocument::fromJson(poll.readAllStandardOutput()).object();
        const auto taskOrder = request.value("taskOrder").toArray();
        QCOMPARE(taskOrder.size(), 2);
        QCOMPARE(taskOrder[0].toObject().value("editable"), true);
        QCOMPARE(taskOrder[1].toObject().value("editable"), false);
        const auto reply = [&](const QJsonArray &commands, bool valid) {
            QProcess cli;
            cli.start(QStringLiteral(FOLUMA_CLI), {"reply", endpoint});
            QVERIFY(cli.waitForStarted());
            const QJsonObject input{{"protocolVersion", 1},
                                    {"planId", request.value("planId")},
                                    {"sessionId", request.value("sessionId")},
                                    {"requestId", request.value("requestId")},
                                    {"changeSet", QJsonObject{{"version", 1}, {"operations", commands}}}};
            cli.write(QJsonDocument(input).toJson(QJsonDocument::Compact));
            cli.closeWriteChannel();
            QTRY_COMPARE(cli.state(), QProcess::NotRunning);
            QCOMPARE(cli.exitCode() == 0, valid);
        };
        const QJsonObject text{{"kind", "text"}, {"blockId", "b3"}, {"markdown", "New detail."}};
        reply({text, QJsonObject{{"kind", "status"}, {"taskId", "b"}, {"status", "done"}}}, false);
        reply({text,
               QJsonObject{{"kind", "place"}, {"taskId", "a"}, {"status", "doing"}, {"beforeTaskId", "not-a-task"}}},
              false);
        QCOMPARE(model->source().toUtf8(), original);
        QVERIFY(!model->canUndo());

        reply({text, QJsonObject{{"kind", "status"}, {"taskId", "a"}, {"status", "doing"}},
               QJsonObject{{"kind", "place"}, {"taskId", "a"}, {"status", "doing"}, {"beforeTaskId", ""}}},
              true);
        const auto id = review->messages().last().toMap().value("id").toString();
        const auto proposal = review->proposal(id);
        QCOMPARE(proposal.value("status"), "pending");
        QCOMPARE(proposal.value("changes").toList().size(), 3);
        QCOMPARE(model->source().toUtf8(), original);
        QVERIFY(review->accept(id, ""));
        QCOMPARE(model->revision(), 1u);
        QCOMPARE(model->idAt(0), "b");
        QCOMPARE(model->idAt(1), "a");
        QCOMPARE(model->task("a").value("status"), "doing");
        QVERIFY(model->source().contains("New detail."));
        QVERIFY(model->source().endsWith("## Ek notlar\n\nDokunma.\n"));
        QVERIFY(model->undo());
        QCOMPARE(model->source().toUtf8(), original);
        QVERIFY(!model->canUndo());
    }
};
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    ChangeSetAgentTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "changeset_agent_tests.moc"
