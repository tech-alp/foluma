#include "test_helpers.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <foluma/flow.hpp>
#include <foluma/session.hpp>

using namespace foluma;
namespace
{
std::shared_ptr<const Codec> flowCodec()
{
    Registry registry;
    registry.add(std::make_shared<FlowPlugin>());
    return std::make_shared<MarkdownCodec>(std::move(registry));
}
std::string noteFlow()
{
    std::ifstream file(std::string(FOLUMA_FIXTURES) + "/note-flow.md", std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(file), {}};
    // The sample leaves its layout to Foluma; here the user placed one step.
    const std::string step = "foluma-step:send";
    return text.insert(text.find(step) + step.size(), " x=276 y=36");
}
} // namespace
TEST_CASE("a flow reads its steps, links, samples and positions from Markdown")
{
    const auto state = flowCodec()->parse(noteFlow());
    const auto &steps = flow(state).steps;
    CHECK(state.source == noteFlow());
    REQUIRE(steps.size() == 6);
    CHECK(steps[0].title == "Notu yaz");
    CHECK(steps[0].by == "You");
    CHECK(steps[0].gives == "note");
    REQUIRE((steps[0].in && steps[0].out));
    CHECK(steps[0].in->language == "text");
    CHECK(steps[0].in->text == "Kararlar aşağıda, açık işler panoda.\n");
    CHECK(steps[0].out->language == "json");
    CHECK_FALSE(steps[1].in);
    REQUIRE(steps[1].position);
    CHECK((steps[1].position->x == 276 && steps[1].position->y == 36));
    REQUIRE(steps[4].next.size() == 2);
    CHECK((steps[4].next[1].to == "write" && steps[4].next[1].label == "rejected"));
    CHECK(steps[5].next.empty());
    CHECK(std::ranges::count(state.blocks, "flow", &Block::type) == 1);
}
TEST_CASE("section order numbers the steps and a position is optional")
{
    const auto source = replaced(replaced(noteFlow(), "{ \"id\": \"write\"", "{ \"id\": \"swap\""),
                                 "{ \"id\": \"send\"", "{ \"id\": \"write\"");
    const auto state = flowCodec()->parse(replaced(replaced(source, "{ \"id\": \"swap\"", "{ \"id\": \"send\""),
                                                   "foluma-step:send x=276 y=36", "foluma-step:send"));
    CHECK(flow(state).steps[0].id == "write");
    CHECK(flow(state).steps[1].id == "send");
    CHECK_FALSE(flow(state).steps[1].position);
}
TEST_CASE("a code block without a mark is part of the step text")
{
    const auto source =
        replaced(noteFlow(), "```text in\n", "```text\nplain\n```\n\n```in\nplain\n```\n\n~~~text  in\n");
    const auto step = flow(flowCodec()->parse(replaced(source, "panoda.\n```", "panoda.\n~~~"))).steps[0];
    REQUIRE(step.in);
    CHECK(step.in->language == "text");
    CHECK(step.in->text == "Kararlar aşağıda, açık işler panoda.\n");
}
TEST_CASE("an invalid flow is refused")
{
    for (const auto &[a, b] : std::vector<std::pair<std::string, std::string>>{
             {"\"schemaVersion\": 1", "\"schemaVersion\": 2"},
             {"\"by\": \"You\"", "\"by\": \"\""},
             {"\"gives\": \"note\"", "\"extra\": 1"},
             {"{ \"to\": \"draft\" }", "{ \"to\": \"missing\" }"},
             {"{ \"to\": \"draft\" }", "{ \"to\": \"draft\" }, { \"to\": \"draft\", \"label\": \"again\" }"},
             {"{ \"id\": \"send\"", "{ \"id\": \"write\""},
             {"<!-- foluma-step:send x=276 y=36 -->", ""},
             {"foluma-step:send x=276 y=36", "foluma-step:other"},
             {"foluma-step:send x=276 y=36", "foluma-step:write"},
             {"foluma-step:send x=276 y=36", "foluma-step:send x=276"},
             {"foluma-step:send x=276 y=36", "foluma-step:send x=1.5 y=36"},
             {"```text in", "```text out"}}) {
        INFO(a << " -> " << b);
        CHECK_THROWS(flowCodec()->parse(replaced(noteFlow(), a, b)));
    }
}
TEST_CASE("text edits keep a flow valid and one undo restores them")
{
    Session session(flowCodec(), noteFlow());
    REQUIRE(session.editable());
    const auto id = [&](const std::string &text) {
        const auto &state = session.state();
        return std::ranges::find_if(
                   state.blocks,
                   [&](const Block &block) {
                       return state.source.substr(block.begin, block.end - block.begin).starts_with(text);
                   })
            ->id;
    };
    REQUIRE(session.execute({{"note-flow", id("## Notu ajana ver"), "block.text", std::string("## Gönder")}}, 0));
    CHECK(flow(session.state()).steps[1].title == "Gönder");
    CHECK(flow(session.state()).steps[1].position);
    // Neither a second sample nor the loss of a step heading may break the flow.
    CHECK_FALSE(
        session.execute({{"note-flow", id("```text in"), "block.text", std::string("```text out\nx\n```")}}, 1));
    CHECK_FALSE(session.execute({{"note-flow", id("## Gönder"), "block.remove", std::string()}}, 1));
    REQUIRE(session.undo(1));
    CHECK(session.state().source == noteFlow());
}
TEST_CASE("plan task markers do not take a position")
{
    CHECK_THROWS(planCodec()->parse(replaced(fixture(), "foluma-task:a", "foluma-task:a x=1 y=2")));
}
TEST_CASE("the step text leaves its samples out and keeps other code")
{
    const auto steps = flow(flowCodec()->parse(noteFlow())).steps;
    CHECK(steps[0].text == "Belgede bir yer seçip ne değişsin istediğini yazarsın.");
    const auto source = replaced(noteFlow(), "```text in\n", "```cpp\nint a;\n```\n\n```text in\n");
    const auto step = flow(flowCodec()->parse(source)).steps[0];
    CHECK(step.text.ends_with("```cpp\nint a;\n```"));
    CHECK(step.in);
}
TEST_CASE("steps without a position fill free places on the map")
{
    FlowModel model;
    model.steps.resize(5);
    model.steps[2].position = SectionPosition{280, 40};
    const auto places = layoutFlow(model);
    CHECK((places[2].x == 280 && places[2].y == 40));
    for (std::size_t a = 0; a < places.size(); ++a) {
        for (std::size_t b = a + 1; b < places.size(); ++b) {
            INFO(a << " and " << b);
            CHECK((std::abs(places[a].x - places[b].x) >= flowStepWidth ||
                   std::abs(places[a].y - places[b].y) >= flowStepHeight));
        }
    }
    // The rows turn: the fourth place is under the third.
    model.steps[2].position.reset();
    CHECK((layoutFlow(model)[3].x == layoutFlow(model)[2].x && layoutFlow(model)[3].y > layoutFlow(model)[2].y));
    // A narrow map has shorter rows, unless the user placed a step.
    CHECK((layoutFlow(model, 2)[2].x == layoutFlow(model, 2)[1].x &&
           layoutFlow(model, 2)[2].y > layoutFlow(model, 2)[1].y));
    model.steps[4].position = SectionPosition{24, 400};
    CHECK(layoutFlow(model, 1)[1].x == layoutFlow(model)[1].x);
}
TEST_CASE("placing a step changes one line and tidying removes every position")
{
    for (const std::string eol : {"\n", "\r\n"}) {
        auto source = replaced(noteFlow(), " x=276 y=36", "");
        if (eol != "\n") {
            for (std::size_t at = 0; (at = source.find('\n', at)) != std::string::npos; at += 2) {
                source.replace(at, 1, eol);
            }
        }
        Session session(flowCodec(), source);
        const auto place = [](const std::string &id, const std::string &at) {
            return Edit{"note-flow", id, "placeStep", at};
        };
        REQUIRE(session.execute({place("send", "300 -40")}, 0));
        CHECK(session.state().source == replaced(source, "foluma-step:send", "foluma-step:send x=300 y=-40"));
        REQUIRE(session.execute({place("send", "1 2"), place("save", "3 4")}, 1));
        CHECK(flow(session.state()).steps[1].position->x == 1);
        CHECK(flow(session.state()).steps[5].position->y == 4);
        REQUIRE(session.execute({{"note-flow", "", "tidySteps", std::string()}}, 2));
        CHECK(session.state().source == source);
        REQUIRE(session.undo(3));
        CHECK(flow(session.state()).steps[5].position);
        for (const auto &bad : {place("send", "1"), place("send", "1.5 2"), place("send", "123456 2"),
                                place("missing", "1 2"), Edit{"note-flow", "send", "status", std::string("done")}}) {
            CHECK_FALSE(session.execute({bad}, 4));
        }
    }
}
TEST_CASE("moving one step leaves the others in place")
{
    FlowModel model;
    model.steps.resize(6);
    const auto before = layoutFlow(model);
    const auto same = [](const SectionPosition &a, const SectionPosition &b) { return a.x == b.x && a.y == b.y; };
    model.steps[1].position = SectionPosition{276, 500};
    auto after = layoutFlow(model);
    for (const std::size_t i : {0, 2, 3, 4, 5}) {
        CHECK(same(after[i], before[i]));
    }
    // Dropped on another step, the two change places.
    model.steps[1].position = before[3];
    after = layoutFlow(model);
    CHECK(same(after[3], before[1]));
    CHECK(same(after[4], before[4]));
}
