#include "test_helpers.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <foluma/session.hpp>

using namespace foluma;
TEST_CASE("natural Markdown task order owns titles and descriptions")
{
    auto state = planCodec()->parse(fixture());
    const auto &p = plan(state);
    REQUIRE(state.source == fixture());
    REQUIRE(p.tasks.size() == 2);
    CHECK(p.tasks[0].id == "a");
    CHECK(p.tasks[0].title == "İlk iş");
    CHECK(p.tasks[0].description.find("### Ayrıntı") != std::string::npos);
    CHECK(p.tasks[0].description.find("İkinci iş") == std::string::npos);
    CHECK(p.tasks[1].status == "doing");
    CHECK(p.tasks[1].reviewed);
}
TEST_CASE("empty plan is editable")
{
    auto s = R"(# Empty
```foluma
{"schemaVersion":1,"documentId":"d","blockId":"b","type":"foluma.plan","title":"Empty","tasks":[]}
```
)";
    CHECK(plan(planCodec()->parse(s)).tasks.empty());
}
TEST_CASE("invalid metadata is rejected")
{
    auto codec = planCodec();
    auto source = fixture();
    for (auto [a, b] : std::vector<std::pair<std::string, std::string>>{
             {"\"schemaVersion\":1", "\"schemaVersion\":2"},
             {"\"schemaVersion\":1", "\"schemaVersion\":1.0"},
             {"\"schemaVersion\":1", "\"schemaVersion\":1,\"schemaVersion\":1"},
             {"\"type\":\"foluma.plan\"", "\"type\":\"unknown\""},
             {"\"title\":\"Yayın\"", "\"title\":\"\""},
             {"\"status\":\"todo\"", "\"status\":\"blocked\""},
             {"\"reviewed\":false", "\"reviewed\":0"},
             {"\"reviewed\":false", "\"reviewed\":false,\"extra\":1"},
             {"\"id\":\"b\"", "\"id\":\"a\""},
             {"<!-- foluma-task:a -->", "<!-- foluma-task:missing -->"},
             {"<!-- foluma-task:a -->", "<!-- foluma-task:a! -->"},
             {"## İlk iş", "İlk iş\n------"},
             {"## İlk iş\n<!--", "## İlk iş\n\n<!--"}}) {
        INFO(a << " -> " << b);
        CHECK_THROWS(codec->parse(replaced(source, a, b)));
    }
}
TEST_CASE("metadata and marked sections must form a bijection")
{
    CHECK_THROWS(planCodec()->parse(fixture() + "\n## Extra\n<!-- foluma-task:c -->\n"));
    CHECK_THROWS(planCodec()->parse(fixture() + "\n## Extra\n<!-- foluma-task:a -->\n"));
}
TEST_CASE("multiple unclosed or task-embedded metadata fences are refused")
{
    CHECK_THROWS(planCodec()->parse(fixture() + "\n```foluma\n{}\n```\n"));
    CHECK_THROWS(planCodec()->parse(replaced(fixture(), "}\n```", "}")));
    auto s = fixture();
    auto start = s.find("```foluma");
    auto end = s.find("```", start + 3) + 3;
    auto block = s.substr(start, end - start);
    s.erase(start, end - start);
    s.insert(s.find("Türkçe"), block + "\n");
    CHECK_THROWS(planCodec()->parse(s));
}
TEST_CASE("nested markers and nested non-foluma fences are ordinary Markdown")
{
    auto s = fixture() + "\n> ## Quote\n> <!-- foluma-task:q -->\n\n- ## List\n  <!-- foluma-task:l "
                         "-->\n\n````text\n## Code\n<!-- foluma-task:c -->\n```foluma\n{}\n```\n````\n";
    CHECK(plan(planCodec()->parse(s)).tasks.size() == 2);
}
TEST_CASE("BOM CRLF Unicode and tilde fences parse without source normalization")
{
    auto s = fixture();
    std::string crlf = "\xef\xbb\xbf";
    for (char c : s) {
        if (c == '\n') {
            crlf += '\r';
        }
        crlf += c;
    }
    auto state = planCodec()->parse(crlf);
    CHECK(state.source == crlf);
    CHECK(plan(state).tasks[0].title == "İlk iş");
    s = replaced(s, "```foluma", "~~~~foluma");
    s = replaced(s, "\n```\n", "\n~~~~~\n");
    CHECK(plan(planCodec()->parse(s)).tasks.size() == 2);
}
TEST_CASE("byte limits and invalid UTF8 fail closed")
{
    CHECK_THROWS(planCodec()->parse(std::string(2 * 1024 * 1024 + 1, 'x')));
    CHECK_THROWS(planCodec()->parse(fixture() + std::string("\xc0\xaf", 2)));
    CHECK_THROWS(
        planCodec()->parse(replaced(fixture(), "\"note\":\"\"", "\"note\":\"" + std::string(65537, 'x') + "\"")));
}
TEST_CASE("registry rejects duplicate registration")
{
    Registry r;
    r.add(std::make_shared<PlanPlugin>());
    CHECK_THROWS(r.add(std::make_shared<PlanPlugin>()));
}

TEST_CASE("empty description at EOF without trailing newline is valid")
{
    auto s = fixture();
    s.erase(s.find("\n\nİkinci açıklama."));
    CHECK(plan(planCodec()->parse(s)).tasks[1].description.empty());
}
TEST_CASE("1000 tasks are accepted and 1001 are rejected")
{
    auto make = [](int count) {
        std::string meta =
            R"({"schemaVersion":1,"documentId":"d","blockId":"b","type":"foluma.plan","title":"Large","tasks":[)";
        std::string sections;
        for (int i = 0; i < count; ++i) {
            auto id = "t" + std::to_string(i);
            if (i) {
                meta += ",";
            }
            meta += "{\"id\":\"" + id + "\",\"status\":\"todo\",\"note\":\"\",\"reviewed\":false}";
            sections += "\n## Task\n<!-- foluma-task:" + id + " -->\n\nDetails.\n";
        }
        return "```foluma\n" + meta + "]}\n```\n" + sections;
    };
    CHECK(plan(planCodec()->parse(make(1000))).tasks.size() == 1000);
    CHECK_THROWS(planCodec()->parse(make(1001)));
}

TEST_CASE("standard whitespace before a fence info string is accepted and preserved")
{
    for (const auto &separator : {std::string(" "), std::string("\t")}) {
        auto source = replaced(fixture(), "```foluma", "```" + separator + "foluma");
        auto state = planCodec()->parse(source);
        CHECK(state.source == source);
        auto changed = planCodec()->apply(state, {{"doc", "a", "status", std::string("done")}});
        CHECK(changed.source.starts_with(source.substr(0, plan(state).bodyBegin)));
    }
}

TEST_CASE("registered plan views use the same source without copying plan data")
{
    const auto codec = planCodec();
    const auto source = replaced(fixture(), "## İlk iş",
                                 "{{kanban source=\"main\"}}\n{{/kanban}}\n\nBetween.\n\n"
                                 "{{plan-map source=\"main\"}}\n{{/plan-map}}\n\n## İlk iş");
    const auto state = codec->parse(source);
    const auto board = std::ranges::find(state.blocks, "kanban", &Block::type);
    REQUIRE(board != state.blocks.end());
    REQUIRE(state.blocks.end() - board > 2);
    CHECK((board + 1)->type == "paragraph");
    CHECK((board + 2)->type == "plan-map");
    CHECK(state.source == source);
    const foluma::PlanPlugin plugin;
    CHECK(plugin.viewBlocks().size() == 2);
    const auto invalid = codec->parse(replaced(source, "{{/plan-map}}", "{{/kanban}}"));
    CHECK(std::ranges::find(invalid.blocks, "plan-map", &Block::type) == invalid.blocks.end());
    CHECK(std::ranges::find(invalid.blocks, "view-source", &Block::type) != invalid.blocks.end());

    const std::string unknown = "{{timeline source=\"main\"}}\n{{/timeline}}\n";
    const auto plain = codec->parse(unknown);
    REQUIRE(plain.blocks.size() == 1);
    CHECK(plain.blocks.front().type == "view-source");
    CHECK(plain.source == unknown);
}

TEST_CASE("moving a rendered plan view cannot turn it into task description")
{
    const auto codec = planCodec();
    const auto source = replaced(fixture(), "## İlk iş",
                                 "{{kanban source=\"main\"}}\n{{/kanban}}\n\n"
                                 "{{plan-map source=\"main\"}}\n{{/plan-map}}\n\n## İlk iş");
    const auto state = codec->parse(source);
    const auto task = std::ranges::find(state.blocks, "task", &Block::type);
    REQUIRE(task != state.blocks.end());
    for (const auto *type : {"kanban", "plan-map"}) {
        const auto view = std::ranges::find(state.blocks, type, &Block::type);
        REQUIRE(view != state.blocks.end());
        CHECK_THROWS(codec->apply(state, {{"doc", view->id, "block.move", task->id}}));

        const auto moved = codec->apply(state, {{"doc", view->id, "block.move", state.blocks.front().id}});
        CHECK(moved.blocks.front().type == type);
        CHECK(plan(moved).tasks.front().description == plan(state).tasks.front().description);
    }
    CHECK(state.source == source);
}

TEST_CASE("a view move validates the insertion boundary and is one undo step")
{
    const std::string marker = "{{kanban source=\"main\"}}\n{{/kanban}}";
    const auto source = fixture() + "\n" + marker + "\n";
    Session session(planCodec(), source);
    const auto &state = session.state();
    const auto view = std::ranges::find(state.blocks, "kanban", &Block::type);
    const auto secondTask =
        std::ranges::find_if(state.blocks, [](const Block &b) { return b.type == "task" && b.taskId == "b"; });
    const auto notes = std::ranges::find_if(
        state.blocks, [](const Block &b) { return b.type == "heading" && b.level == 2 && b.taskId.empty(); });
    REQUIRE(view != state.blocks.end());
    REQUIRE(secondTask != state.blocks.end());
    REQUIRE(notes != state.blocks.end());

    for (const auto &anchor : {secondTask->id, notes->id}) {
        // Both are insert-before; the preceding section still owns the gap.
        CHECK_FALSE(session.execute({{"doc", view->id, "block.move", anchor}}, 0));
        CHECK(session.state().source == source);
        CHECK(session.revision() == 0);
        CHECK_FALSE(session.canUndo());
    }
    const auto viewId = view->id;
    const auto firstHeading = state.blocks.front().id;
    REQUIRE(session.execute({{"doc", viewId, "block.move", firstHeading}}, 0));
    CHECK(session.state().source.starts_with(marker + "\n\n"));
    CHECK(session.state().blocks.front().id == viewId);
    REQUIRE(session.undo(1));
    CHECK(session.state().source == source);
}

TEST_CASE("moving a section heading cannot strand a view inside a task")
{
    const auto source = fixture() + "\n{{kanban source=\"main\"}}\n{{/kanban}}\n";
    Session session(planCodec(), source);
    const auto &state = session.state();
    const auto heading = std::ranges::find_if(
        state.blocks, [](const Block &b) { return b.type == "heading" && b.level == 2 && b.taskId.empty(); });
    REQUIRE(heading != state.blocks.end());
    CHECK_FALSE(session.execute({{"doc", heading->id, "block.move", state.blocks.front().id}}, 0));
    CHECK(session.state().source == source);
}
TEST_CASE("no block command can strand a view or lose the plan it did not name")
{
    const std::string view = "{{kanban source=\"main\"}}\n{{/kanban}}\n";
    // The view follows a heading that closes the last task's section.
    Session session(planCodec(), replaced(fixture(), "## Ek notlar", "## Board") + "\n" + view);
    REQUIRE(session.editable());
    const auto id = [&](const std::string &type, const std::string &text) {
        for (const auto &block : session.state().blocks) {
            if (block.type == type && session.state().source.substr(block.begin, block.end - block.begin) == text) {
                return block.id;
            }
        }
        FAIL("missing block: " + text);
        return std::string();
    };
    REQUIRE(std::ranges::count(session.state().blocks, "kanban", &Block::type) == 1);
    const auto heading = id("heading", "## Board");
    const auto intro = id("paragraph", "Dokunma.");
    const auto source = session.state().source;
    SECTION("removing the heading")
    {
        CHECK_FALSE(session.execute({{"doc", heading, "block.remove", std::string()}}, 0));
    }
    SECTION("removing the heading in a batch")
    {
        CHECK_FALSE(session.execute(
            {{"doc", heading, "block.remove", std::string()}, {"doc", intro, "block.text", std::string("Text")}}, 0));
    }
    SECTION("turning the heading into text")
    {
        CHECK_FALSE(session.execute({{"doc", heading, "block.text", std::string("Board")}}, 0));
    }
    SECTION("opening a code fence above the view")
    {
        CHECK_FALSE(session.execute({{"doc", intro, "block.text", std::string("```text")}}, 0));
        CHECK_FALSE(session.execute({{"doc", heading, "block.insertAfter", std::string("```text")}}, 0));
    }
    SECTION("opening a code fence above the plan")
    {
        const auto first = session.state().blocks.front().id;
        CHECK_FALSE(session.execute({{"doc", first, "block.text", std::string("~~~~text")}}, 0));
    }
    CHECK(session.state().source == source);
    // Naming the view itself still removes it.
    const auto kanban = std::ranges::find(session.state().blocks, "kanban", &Block::type)->id;
    CHECK(session.execute(
        {{"doc", kanban, "block.remove", std::string()}, {"doc", heading, "block.remove", std::string()}}, 0));
}
