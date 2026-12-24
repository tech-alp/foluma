#include "test_helpers.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <foluma/plan.hpp>
#include <foluma/question.hpp>
#include <foluma/session.hpp>

using namespace foluma;
namespace
{
const std::string cards = "## Which corner?\n<!-- foluma-question:corner suggest=2 -->\n\nLook at `16 px`.\n\n"
                          "- [ ] **Today** Sharp.\n  ![Box](a.svg)\n  <!-- foluma-image: width=80 -->\n"
                          "- [ ] **Soft** Outer 4,\n  inner 2.\n- [ ] Round";
std::shared_ptr<const Codec> codec()
{
    auto registry = builtInPlugins();
    registry.add(questionBlock());
    return std::make_shared<MarkdownCodec>(std::move(registry));
}
std::vector<std::string> types(const State &state)
{
    std::vector<std::string> result;
    for (const auto &block : state.blocks) {
        result.push_back(block.type);
    }
    return result;
}
} // namespace
TEST_CASE("a question reads its options, suggestion and pictures from Markdown")
{
    const auto question = readQuestion(cards);
    REQUIRE(question);
    CHECK(question->id == "corner");
    CHECK(question->title == "Which corner?");
    CHECK(question->text == "Look at `16 px`.");
    CHECK(question->suggested == 1);
    CHECK_FALSE((question->choice || question->answered));
    REQUIRE(question->options.size() == 3);
    CHECK(question->options[0].image == "![Box](a.svg)");
    CHECK(question->options[0].text == "Sharp.");
    CHECK(question->options[1].text == "Outer 4,\ninner 2.");
    CHECK((question->options[2].name == "Round" && question->options[2].text.empty()));
}
TEST_CASE("an answer changes only its own marks and can be taken back")
{
    const auto picked = writeAnswer(cards, 1, "Check\n\nat 16 px", true);
    CHECK(picked == replaced(replaced(cards, "suggest=2 -->", "suggest=2 answered -->"), "[ ] **Soft", "[x] **Soft") +
                        "\n\n> Check\n>\n> at 16 px");
    const auto question = readQuestion(picked);
    REQUIRE(question);
    CHECK((question->choice == 1 && question->answered && question->note == "Check\n\nat 16 px"));
    CHECK(writeAnswer(picked, 2, question->note, true).find("- [x] Round\n\n> Check") != std::string::npos);
    CHECK(writeAnswer(picked, {}, "", false) == cards);
    CHECK_THROWS(writeAnswer(cards, 3, "", false));
}
TEST_CASE("a text that is not a clear question stays Markdown")
{
    CHECK_FALSE(readQuestion(replaced(cards, "suggest=2", "suggest=4")));
    CHECK_FALSE(readQuestion(replaced(cards, "suggest=2", "pick=2")));
    CHECK_FALSE(readQuestion(replaced(replaced(cards, "[ ] **Today", "[x] **Today"), "[ ] **Soft", "[x] **Soft")));
    CHECK_FALSE(readQuestion("## One\n<!-- foluma-question:one -->\n\n- [ ] Only\n"));
    const auto state = codec()->parse(replaced(cards, "suggest=2", "suggest=4") + "\n");
    CHECK(std::ranges::count(types(state), "question") == 0);
    CHECK(std::ranges::count(types(state), "check") == 3);
}
TEST_CASE("a question is one block between ordinary blocks")
{
    for (const std::string eol : {"\n", "\r\n"}) {
        auto source = "Before\n\n" + cards + "\n\nAfter\n\n### Next\n\n- [ ] item\n";
        for (std::size_t at = 0; eol != "\n" && (at = source.find('\n', at)) != std::string::npos; at += 2) {
            source.replace(at, 1, eol);
        }
        Session session(codec(), source);
        CHECK(types(session.state()) ==
              std::vector<std::string>{"paragraph", "question", "paragraph", "heading", "check"});
        const auto block = session.state().blocks[1];
        const auto text = session.state().source.substr(block.begin, block.end - block.begin);
        REQUIRE(session.execute({{"", block.id, "block.text", writeAnswer(text, 0, "Why", true)}}, session.revision()));
        CHECK(session.state().blocks[1].id == block.id);
        CHECK(types(session.state()).size() == 5);
        CHECK(session.state().source.find("> Why" + eol + eol + "After") != std::string::npos);
        REQUIRE(session.undo(session.revision()));
        CHECK(session.state().source == source);
    }
}
TEST_CASE("a question can stand in a task and between tasks")
{
    const auto source = fixture();
    const auto question = replaced(cards, "## Which", "### Which") + "\n\n";
    const auto second = source.find("\n## ", source.find("<!-- foluma-task:") + 1) + 1;
    auto text = source;
    text.insert(second, question);
    const auto state = codec()->parse(text);
    const auto block = std::ranges::find(state.blocks, "question", &Block::type);
    REQUIRE(block != state.blocks.end());
    CHECK(block->taskId == plan(state).tasks.front().id);
    CHECK(plan(state).tasks.size() == plan(codec()->parse(source)).tasks.size());
}
