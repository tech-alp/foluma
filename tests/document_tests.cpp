#include "test_helpers.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>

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
