#include "test_helpers.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <foluma/session.hpp>

using namespace foluma;
static Edit edit(std::string operation, std::variant<std::string, bool> value, std::string id = "a")
{
    return {"doc", std::move(id), std::move(operation), std::move(value)};
}
TEST_CASE("status note and reviewed commands share one history")
{
    Session s(planCodec(), fixture());
    int events = 0;
    s.subscribe([&] { ++events; });
    REQUIRE(s.execute({edit("status", std::string("doing"))}, 0));
    CHECK(plan(s.state()).tasks[0].status == "doing");
    CHECK(s.revision() == 1);
    CHECK(s.dirty());
    CHECK(events == 1);
    REQUIRE(s.execute({edit("note", std::string("Türkçe 🧪\n```\nnot"))}, 1));
    REQUIRE(s.execute({edit("reviewed", true)}, 2));
    CHECK(plan(s.state()).tasks[0].status == "doing");
    CHECK(plan(s.state()).tasks[0].reviewed);
    REQUIRE(s.undo(3));
    CHECK_FALSE(plan(s.state()).tasks[0].reviewed);
    REQUIRE(s.undo(4));
    CHECK(plan(s.state()).tasks[0].note.empty());
    REQUIRE(s.undo(5));
    CHECK(s.state().source == fixture());
    CHECK_FALSE(s.dirty());
    REQUIRE(s.redo(6));
    CHECK(plan(s.state()).tasks[0].status == "doing");
    CHECK(events == 7);
}
TEST_CASE("transaction validation failure never leaks partial changes")
{
    Session s(planCodec(), fixture());
    int events = 0;
    s.subscribe([&] { ++events; });
    auto result = s.execute({edit("status", std::string("doing")), edit("note", std::string("visible only if commit")),
                             edit("status", std::string("bad"), "b")},
                            0);
    CHECK_FALSE(result);
    CHECK(s.state().source == fixture());
    CHECK(s.revision() == 0);
    CHECK_FALSE(s.canUndo());
    CHECK(events == 0);
    CHECK_FALSE(s.dirty());
    REQUIRE(s.execute({edit("status", std::string("doing")), edit("note", std::string("one transaction"))}, 0));
    CHECK(events == 1);
    REQUIRE(s.undo(1));
    CHECK(s.state().source == fixture());
    CHECK_FALSE(s.canUndo());
}
TEST_CASE("stale revisions invalid targets operations and value types are rejected")
{
    Session s(planCodec(), fixture());
    CHECK_FALSE(s.execute({edit("status", std::string("done"))}, 1));
    CHECK_FALSE(s.execute({edit("status", std::string("done"), "missing")}, 0));
    CHECK_FALSE(s.execute({{"wrong", "a", "status", std::string("done")}}, 0));
    CHECK_FALSE(s.execute({edit("execute", std::string("rm"))}, 0));
    CHECK_FALSE(s.execute({edit("status", true)}, 0));
    CHECK_FALSE(s.execute({edit("reviewed", std::string("yes"))}, 0));
    CHECK_FALSE(s.execute({edit("note", std::string(65537, 'a'))}, 0));
    CHECK_FALSE(s.execute({edit("note", std::string("\xff", 1))}, 0));
    CHECK(s.state().source == fixture());
    CHECK(s.revision() == 0);
    CHECK_FALSE(s.canUndo());
}
TEST_CASE("no-op preserves bytes and history while a new edit clears redo")
{
    Session s(planCodec(), fixture());
    auto noOp = s.execute({edit("status", std::string("todo"))}, 0);
    REQUIRE(noOp);
    CHECK_FALSE(noOp.changed);
    CHECK(s.revision() == 0);
    CHECK(s.state().source == fixture());
    REQUIRE(s.execute({edit("status", std::string("doing"))}, 0));
    REQUIRE(s.undo(1));
    CHECK(s.canRedo());
    REQUIRE(s.execute({edit("note", std::string("new"))}, 2));
    CHECK_FALSE(s.canRedo());
    CHECK_FALSE(s.redo(3));
    CHECK(s.revision() == 3);
}
TEST_CASE("only JSON body is rewritten and metadata task order survives")
{
    auto original = fixture();
    Session s(planCodec(), original);
    auto before = plan(s.state());
    REQUIRE(s.execute({edit("note", std::string("line\n```\n🧪"))}, 0));
    auto after = plan(s.state());
    auto changed = s.state().source;
    CHECK(changed.substr(0, after.bodyBegin) == original.substr(0, before.bodyBegin));
    CHECK(changed.substr(after.bodyEnd) == original.substr(before.bodyEnd));
    CHECK(after.metadata.find("\"b\"") < after.metadata.find("\"a\""));
    CHECK(after.metadata.find("  \"schemaVersion\": 1") != std::string::npos);
    CHECK(plan(planCodec()->parse(changed)).tasks[0].note == "line\n```\n🧪");
}
TEST_CASE("saved snapshots do not clear newer edits and undo restores cleanliness")
{
    Session s(planCodec(), fixture());
    REQUIRE(s.execute({edit("note", std::string("first"))}, 0));
    auto snapshot = s.snapshot();
    REQUIRE(s.execute({edit("note", std::string("second"))}, 1));
    s.markSaved(snapshot);
    CHECK(s.dirty());
    REQUIRE(s.undo(2));
    CHECK_FALSE(s.dirty());
    REQUIRE(s.redo(3));
    CHECK(s.dirty());
    s.markSaved(s.snapshot());
    CHECK_FALSE(s.dirty());
}
TEST_CASE("invalid Markdown remains visible and uneditable")
{
    const std::string source = "```foluma\n{broken}\n```\n";
    Session s(planCodec(), source);
    CHECK(s.state().source == source);
    CHECK_FALSE(s.editable());
    CHECK_FALSE(s.diagnostic().empty());
    CHECK_FALSE(s.execute({edit("status", std::string("done"))}, 0));
    CHECK_FALSE(s.dirty());
}
TEST_CASE("plain Markdown is editable by block but rejects plan commands")
{
    const std::string source = "# Plain Markdown\n";
    Session s(planCodec(), source);
    CHECK(s.editable());
    CHECK(s.state().type == "markdown");
    CHECK_FALSE(s.execute({edit("status", std::string("done"))}, 0));
    CHECK_FALSE(s.dirty());
}
TEST_CASE("a Foluma block of an unknown type opens as plain editable Markdown")
{
    const std::string source = "# Title\n\n## Step\n<!-- foluma-task:a! -->\n\n```foluma\n{\"type\": "
                               "\"other.kind\", \"items\": [1]}\n```\n\nText\n";
    Session s(planCodec(), source);
    REQUIRE(s.editable());
    CHECK(s.state().type == "other.kind");
    CHECK(s.state().source == source);
    const auto fence = std::ranges::find_if(s.state().blocks, [&](const Block &block) {
        return s.state().source.substr(block.begin, block.end - block.begin).starts_with("```foluma");
    });
    REQUIRE(fence != s.state().blocks.end());
    CHECK(fence->type == "markdown");
    CHECK_FALSE(s.execute({edit("status", std::string("done"))}, 0));
    const auto text = s.state().blocks.back().id;
    REQUIRE(s.execute({{"", text, "block.text", std::string("New text")}}, 0));
    CHECK(s.state().source == replaced(source, "\nText\n", "\nNew text\n"));
}
TEST_CASE("CRLF BOM and unchanged surrounding bytes survive a command")
{
    std::string source = "\xef\xbb\xbf";
    for (char c : fixture()) {
        if (c == '\n') {
            source += '\r';
        }
        source += c;
    }
    Session s(planCodec(), source);
    auto before = plan(s.state());
    REQUIRE(s.execute({edit("status", std::string("done"))}, 0));
    auto after = plan(s.state());
    CHECK(s.state().source.substr(0, after.bodyBegin) == source.substr(0, before.bodyBegin));
    CHECK(s.state().source.substr(after.bodyEnd) == source.substr(before.bodyEnd));
}
TEST_CASE("throwing observer cannot turn a committed edit into a reported failure")
{
    Session s(planCodec(), fixture());
    s.subscribe([] { throw std::runtime_error("view error"); });
    auto result = s.execute({edit("status", std::string("done"))}, 0);
    REQUIRE(result);
    CHECK(result.changed);
    CHECK(s.revision() == 1);
}

TEST_CASE("saved-state notifications cannot bypass the observer command guard")
{
    Session s(planCodec(), fixture());
    Result nested;
    int callbacks = 0;
    s.subscribe([&] {
        ++callbacks;
        if (callbacks == 1) {
            s.markSaved(s.snapshot());
            nested = s.execute({edit("note", std::string("reentrant"))}, s.revision());
        }
    });
    REQUIRE(s.execute({edit("status", std::string("done"))}, 0));
    CHECK_FALSE(nested);
    CHECK(nested.error.find("observer") != std::string::npos);
    CHECK(s.revision() == 1);
    CHECK(plan(s.state()).tasks[0].note.empty());
    CHECK_FALSE(s.dirty());
    REQUIRE(s.execute({edit("note", std::string("allowed afterwards"))}, 1));
}
