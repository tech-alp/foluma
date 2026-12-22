#include "test_helpers.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <foluma/session.hpp>

using namespace foluma;
static std::string mapFixture()
{
    std::ifstream f(std::string(FOLUMA_FIXTURES) + "/plan-map-demo.md", std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
TEST_CASE("map metadata is optional and example graph has explicit branch and merge", "[plan-map]")
{
    const auto old = planCodec()->parse(fixture());
    CHECK(plan(old).stages.empty());
    for (const auto &task : plan(old).tasks) {
        CHECK(task.dependsOn.empty());
    }
    const auto state = planCodec()->parse(mapFixture());
    const auto &p = plan(state);
    REQUIRE(p.tasks.size() == 6);
    CHECK(p.stages.size() == 4);
    CHECK(p.tasks[2].dependsOn == std::vector<std::string>{"card"});
    CHECK(p.tasks[4].dependsOn == std::vector<std::string>{"drag", "keyboard"});
    REQUIRE(p.tasks[2].subtasks.size() == 4);
    CHECK(p.tasks[2].subtasks[0].done);
    CHECK_FALSE(p.tasks[2].subtasks[2].done);
}
TEST_CASE("map relationships reject unknown IDs self edges cycles and duplicate scoped IDs", "[plan-map]")
{
    const auto original = mapFixture();
    for (const auto &[before, after] :
         std::vector<std::pair<std::string, std::string>>{{"\"base\"", "\"bad id\""},
                                                          {"\"stage\": \"base\"", "\"stage\": \"unknown\""},
                                                          {"\"dependsOn\": []", "\"dependsOn\": [\"missing\"]"},
                                                          {"\"dependsOn\": []", "\"dependsOn\": [\"markdown\"]"},
                                                          {"\"dependsOn\": []", "\"dependsOn\": [\"handoff\"]"},
                                                          {"\"id\": \"animation\"", "\"id\": \"scroll\""},
                                                          {"\"done\": false", "\"done\": 0"}}) {
        INFO(before << " -> " << after);
        CHECK_THROWS(planCodec()->parse(replaced(original, before, after)));
    }
}
TEST_CASE("map layout is deterministic downward nonoverlapping and has no invented edges", "[plan-map]")
{
    const auto state = planCodec()->parse(mapFixture());
    const auto &p = plan(state);
    const auto layout = layoutPlan(p);
    REQUIRE(layout.nodes.size() == 6);
    CHECK(layout.nodes[2].y == layout.nodes[3].y);
    CHECK(layout.nodes[2].x + 284 < layout.nodes[3].x);
    CHECK(layout.nodes[4].y > layout.nodes[2].y + 126);
    CHECK(layout.nodes[0].x == layout.nodes[1].x);
    for (std::size_t i = 0; i < p.tasks.size(); ++i) {
        const auto &node = layout.nodes[i];
        CHECK(node.x >= 0);
        CHECK(node.y >= 0);
        CHECK(node.x + 284 <= layout.width);
        CHECK(node.y + 126 <= layout.height);
        CHECK(node.x == layoutPlan(p).nodes[i].x);
    }
    const auto legacy = planCodec()->parse(fixture());
    const auto independent = layoutPlan(plan(legacy));
    CHECK(independent.nodes[0].y == independent.nodes[1].y);
    PlanModel empty;
    CHECK(layoutPlan(empty).nodes.empty());
}
TEST_CASE("subtask and status commands preserve metadata body undo redo and reopen", "[plan-map]")
{
    const auto original = mapFixture();
    Session s(planCodec(), original);
    const auto body = original.substr(original.find("\n## Markdown modeli"));
    REQUIRE(s.execute({{"plan-map-example", "drag", "subtask", true, "scroll"}}, 0));
    CHECK(plan(s.state()).tasks[2].subtasks[2].done);
    CHECK(s.revision() == 1);
    CHECK(s.state().source.ends_with(body));
    CHECK(plan(s.state()).stages.size() == 4);
    CHECK(plan(s.state()).tasks[4].dependsOn.size() == 2);
    const auto saved = s.snapshot();
    s.markSaved(saved);
    Session reopened(planCodec(), saved.source);
    CHECK(reopened.editable());
    CHECK(plan(reopened.state()).tasks[2].subtasks[2].done);
    REQUIRE(s.undo(1));
    CHECK(s.state().source == original);
    REQUIRE(s.redo(2));
    CHECK(s.state().source == saved.source);
    CHECK_FALSE(s.execute({{"plan-map-example", "drag", "subtask", true, "missing"}}, 3));
    CHECK_FALSE(s.execute({{"plan-map-example", "drag", "subtask", std::string("yes"), "scroll"}}, 3));
    CHECK_FALSE(s.execute({{"plan-map-example", "drag", "status", std::string("done")}}, 0));
    CHECK(s.revision() == 3);
    REQUIRE(s.execute({{"plan-map-example", "drag", "status", std::string("done")}}, 3));
    CHECK(plan(s.state()).tasks[2].subtasks[2].done);
}
TEST_CASE("dependency commands validate atomically and preserve undo redo saved Markdown", "[plan-map][dependency]")
{
    const auto original = mapFixture();
    Session s(planCodec(), original);
    const auto body = original.substr(original.find("\n## Markdown modeli"));
    auto edit = [&](std::string from, std::string to, bool add, std::uint64_t revision) {
        return s.execute(
            {{"plan-map-example", std::move(to), add ? "addDependency" : "removeDependency", std::move(from)}},
            revision);
    };
    REQUIRE(edit("markdown", "drag", true, 0));
    CHECK(s.revision() == 1);
    CHECK(plan(s.state()).tasks[2].dependsOn == std::vector<std::string>{"card", "markdown"});
    CHECK(s.state().source.ends_with(body));
    const auto saved = s.snapshot();
    s.markSaved(saved);
    Session reopened(planCodec(), saved.source);
    CHECK(reopened.editable());
    CHECK(plan(reopened.state()).tasks[2].dependsOn.size() == 2);
    REQUIRE(edit("markdown", "drag", true, 1)); // duplicate is idempotent
    CHECK(s.revision() == 1);
    for (const auto &[from, to] : std::vector<std::pair<std::string, std::string>>{
             {"missing", "drag"}, {"drag", "missing"}, {"drag", "drag"}, {"handoff", "markdown"}}) {
        CHECK_FALSE(edit(from, to, true, 1));
        CHECK(s.revision() == 1);
        CHECK(s.state().source == saved.source);
        CHECK_FALSE(s.canRedo());
    }
    CHECK_FALSE(edit("card", "drag", false, 0)); // stale revision
    REQUIRE(s.undo(1));
    CHECK(s.state().source == original);
    REQUIRE(s.redo(2));
    CHECK(s.state().source == saved.source);
    REQUIRE(edit("markdown", "drag", false, 3));
    CHECK(plan(s.state()).tasks[2].dependsOn == std::vector<std::string>{"card"});
    CHECK(s.state().source.ends_with(body));
    REQUIRE(s.undo(4));
    CHECK(s.state().source == saved.source);
    REQUIRE(s.redo(5));
    CHECK(plan(s.state()).tasks[2].dependsOn.size() == 1);
}
TEST_CASE("removing a task drops its section, metadata and incoming dependencies", "[plan-map][remove]")
{
    const auto original = mapFixture();
    Session s(planCodec(), original);
    REQUIRE(s.execute({{"plan-map-example", "card", "removeTask", std::string()}}, 0));
    const auto &p = plan(s.state());
    REQUIRE(p.tasks.size() == 5);
    CHECK(std::ranges::find(p.tasks, std::string("card"), &Task::id) == p.tasks.end());
    CHECK(s.state().source.find("## Kart bileşeni") == std::string::npos);
    CHECK(s.state().source.find("foluma-task:card") == std::string::npos);
    for (const auto &task : p.tasks) {
        CHECK(std::ranges::find(task.dependsOn, std::string("card")) == task.dependsOn.end());
    }
    CHECK(s.state().source.find("## Sürükle & bırak") != std::string::npos);
    CHECK_FALSE(s.execute({{"plan-map-example", "missing", "removeTask", std::string()}}, 1));
    REQUIRE(s.undo(1));
    CHECK(s.state().source == original);
}
