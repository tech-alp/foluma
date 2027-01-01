#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>
#include <scene_plan.hpp>

using namespace foluma;

namespace
{
const auto fixture = QStringLiteral(FOLUMA_STORYBOARD_FIXTURE);

QByteArray fixturePayload()
{
    QFile file(fixture);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto source = file.readAll();
    const auto start = source.indexOf('{');
    return start < 0 ? QByteArray{} : source.mid(start, source.lastIndexOf('}') - start + 1);
}
} // namespace

class StoryboardTests final : public QObject
{
    Q_OBJECT

private slots:
    void typedGraphRejectsBadConnections()
    {
        QString error;
        auto board = storyboard::Storyboard::parse(fixturePayload(), error);
        QVERIFY2(board, qPrintable(error));
        auto &graph = board->graph;
        const auto original = graph.edges;
        QVERIFY(!graph.connect({{"opening", "video"}, {"transition", "a"}}, storyboard::catalog(), error));
        QCOMPARE(graph.edges, original);
        QVERIFY(graph.disconnect({"transition", "a"}));
        QVERIFY(!graph.connect({{"sequence", "video"}, {"transition", "a"}}, storyboard::catalog(), error));
        QVERIFY(!graph.connect({{"missing", "video"}, {"transition", "a"}}, storyboard::catalog(), error));
        QCOMPARE(graph.edges.size(), 4);
        QVERIFY(graph.connect({{"opening", "video"}, {"transition", "a"}}, storyboard::catalog(), error));

        graph.nodes.append({"extra", "sequence", "Second sequence", 100, 100, {}});
        QVERIFY(graph.connect({{"sequence", "video"}, {"extra", "main"}}, storyboard::catalog(), error));
        QVERIFY(graph.disconnect({"sequence", "main"}));
        QVERIFY(!graph.connect({{"extra", "video"}, {"sequence", "main"}}, storyboard::catalog(), error));
        QVERIFY(!graph.connect({{"extra", "video"}, {"extra", "end"}}, storyboard::catalog(), error));
        QVERIFY(graph.remove("extra"));
        QVERIFY(std::ranges::none_of(graph.edges, [](const graph::Edge &edge) { return edge.to.node == "extra"; }));
    }

    void compilesHalfOpenFrameRanges()
    {
        QString error;
        auto board = storyboard::Storyboard::parse(fixturePayload(), error);
        QVERIFY2(board, qPrintable(error));
        const auto plan = board->compile(fixture, error);
        QVERIFY2(plan, qPrintable(error));
        QCOMPARE(plan->frames, 240);
        QCOMPARE(plan->segments.size(), 4);
        QCOMPARE(plan->segments.at(0).toObject().value("frames").toInt(), 66);
        const auto blend = plan->segments.at(1).toObject();
        QCOMPARE(blend.value("style").toString(), "zoom");
        QCOMPARE(blend.value("frames").toInt(), 24);
        QCOMPARE(blend.value("a").toObject().value("first").toInt(), 66);
        QCOMPARE(blend.value("b").toObject().value("first").toInt(), 0);
        QCOMPARE(plan->segments.at(2).toObject().value("a").toObject().value("first").toInt(), 24);
        QCOMPARE(plan->segments.at(3).toObject().value("id").toString(), "logo");

        auto &transition = *board->graph.find("transition");
        transition.settings["frames"] = 30;
        transition.settings["style"] = "wipe";
        const auto revised = board->compile(fixture, error);
        QVERIFY2(revised, qPrintable(error));
        QCOMPARE(revised->frames, 234);
        QCOMPARE(revised->segments.at(1).toObject().value("style").toString(), "wipe");
        QCOMPARE(board->serialize(), storyboard::Storyboard::parse(board->serialize(), error)->serialize());
        QVERIFY(board->graph.disconnect({"sequence", "end"}));
        QVERIFY(!board->compile(fixture, error));
        QVERIFY(storyboard::Storyboard::parse(board->serialize(), error)); // a useful unfinished graph
        QVERIFY(board->graph.connect({{"walkthrough", "video"}, {"sequence", "end"}}, storyboard::catalog(), error));
        const auto reconnected = board->compile(fixture, error);
        QVERIFY2(reconnected, qPrintable(error));
        QCOMPARE(reconnected->frames, 288);
        QCOMPARE(reconnected->segments.last().toObject().value("id").toString(), "walkthrough");
    }

    void timelineLinksAndMovesGraphPlacements()
    {
        QString error;
        auto board = storyboard::Storyboard::parse(fixturePayload(), error);
        QVERIFY(board);
        const auto original = board->serialize();
        auto order = board->timelineOrder();
        QVERIFY(order);
        QVERIFY(!order->sharedSequence);
        QCOMPARE(order->placements.size(), 2);
        QCOMPARE(order->placements.first().frames, 180);
        QCOMPARE(order->placements.last().frames, 60);
        QVERIFY(!board->movePlacements({0, 0}, 2, error));
        QVERIFY(!board->movePlacements({-1}, 2, error));
        QVERIFY(!board->movePlacements({1}, 3, error));
        QVERIFY(!board->insertScene("transition", 1, error));
        QVERIFY(!board->insertScene("missing", 1, error));
        QVERIFY(!board->insertScene("opening", -1, error));
        QCOMPARE(board->serialize(), original);

        QVERIFY(board->movePlacements({1}, 0, error));
        const auto reversed = board->compile(fixture, error);
        QVERIFY2(reversed, qPrintable(error));
        QCOMPARE(reversed->frames, 240);
        QCOMPARE(reversed->segments.first().toObject().value("id").toString(), "logo");
        QCOMPARE(reversed->segments.at(2).toObject().value("id").toString(), "transition");
        QCOMPARE(board->graph.incoming({"transition", "a"})->from.node, "opening");
        QCOMPARE(board->graph.incoming({"transition", "b"})->from.node, "walkthrough");

        QVERIFY(board->insertScene("opening", 0, error));
        QCOMPARE(board->graph.nodes.size(), 7);
        QCOMPARE(
            std::ranges::count_if(board->graph.nodes, [](const graph::Node &node) { return node.kind == "source"; }),
            3);
        order = board->timelineOrder();
        QCOMPARE(order->placements.first().link.from.node, "opening");
        QCOMPARE(board->compile(fixture, error)->frames, 330);
        // Noncontiguous selection is moved in timeline order, not click order.
        QVERIFY(board->movePlacements({2, 0}, 3, error));
        order = board->timelineOrder();
        QCOMPARE(order->placements.at(0).link.from.node, "logo");
        QCOMPARE(order->placements.at(1).link.from.node, "opening");
        QCOMPARE(order->placements.at(2).link.from.node, "transition");
        QCOMPARE(board->compile(fixture, error)->frames, 330);
        auto saved = storyboard::Storyboard::parse(board->serialize(), error);
        QVERIFY(saved);
        QCOMPARE(saved->compile(fixture, error)->segments, board->compile(fixture, error)->segments);
        const auto unchanged = board->serialize();
        QVERIFY(!board->movePlacements({1, 2}, 3, error));
        QCOMPARE(board->serialize(), unchanged);
    }

    void timelineDoesNotMutateSharedSequences()
    {
        QString error;
        auto board = storyboard::Storyboard::parse(fixturePayload(), error);
        QVERIFY(board);
        board->graph.nodes.append({"other", "sequence", "Shared sequence user", 100, 300, {}});
        QVERIFY(board->graph.connect({{"sequence", "video"}, {"other", "main"}}, storyboard::catalog(), error));
        QVERIFY(board->compile(fixture, error));
        QVERIFY(board->timelineOrder()->sharedSequence);
        const auto original = board->serialize();
        QVERIFY(!board->movePlacements({1}, 0, error));
        QVERIFY(!board->insertScene("opening", 1, error));
        QCOMPARE(board->serialize(), original);
    }

    void preservesUnrecognizedGraphDataAsPlainMarkdown()
    {
        QString error;
        auto document = QJsonDocument::fromJson(fixturePayload()).object();
        auto nodes = document.value("nodes").toArray();
        auto first = nodes.first().toObject();
        first["futureData"] = "unsupported";
        nodes.replace(0, first);
        document["nodes"] = nodes;
        QVERIFY(!storyboard::Storyboard::parse(QJsonDocument(document).toJson(), error));
        QVERIFY(!storyboard::Storyboard::parse("[", error));
    }

    void rejectsInvalidTimingAndLocalAssets()
    {
        QString error;
        auto board = storyboard::Storyboard::parse(fixturePayload(), error);
        QVERIFY(board);
        board->graph.find("transition")->settings["frames"] = 91;
        QVERIFY(!board->compile(fixture, error));
        board->graph.find("transition")->settings["frames"] = 2.5;
        QVERIFY(!storyboard::Storyboard::parse(board->serialize(), error));
        QVERIFY(storyboard::localAsset(fixture, "../Opening.qml").isEmpty());
        QVERIFY(storyboard::localAsset(fixture, "https://example.org/scene.qml").isEmpty());
        QVERIFY(storyboard::localAsset(fixture, "/private/Opening.qml").isEmpty());
        QVERIFY(storyboard::localAsset(fixture, "Missing.qml").isEmpty());

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto real = QFileInfo(fixture).dir().filePath("Opening.qml");
        QVERIFY(QFile::link(real, directory.filePath("outside.qml")));
        QVERIFY(storyboard::localAsset(directory.filePath("story.md"), "outside.qml").isEmpty());
    }
};

QTEST_GUILESS_MAIN(StoryboardTests)
#include "storyboard_tests.moc"
