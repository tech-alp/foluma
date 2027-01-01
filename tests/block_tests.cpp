#include "test_helpers.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <foluma/anchor.hpp>
#include <foluma/session.hpp>

using namespace foluma;
namespace
{
Edit blockEdit(const Session &s, std::string operation, std::string id, std::string value = {})
{
    return {s.state().documentId, std::move(id), std::move(operation), std::move(value)};
}
std::string text(const Session &s, std::size_t row)
{
    const auto &b = s.state().blocks.at(row);
    return s.state().source.substr(b.begin, b.end - b.begin);
}
std::vector<std::string> ids(const Session &s)
{
    std::vector<std::string> result;
    for (const auto &b : s.state().blocks) {
        result.push_back(b.id);
    }
    return result;
}
} // namespace

TEST_CASE("plain Markdown splits into typed top-level blocks")
{
    Session s(planCodec(), "# Title\n\nFirst *para*\nline two.\n\n![Alt](a.png)\n\n### Sub\n\n- item\n- item\n");
    REQUIRE(s.editable());
    const auto &blocks = s.state().blocks;
    REQUIRE(blocks.size() == 5);
    CHECK(blocks[0].type == "heading");
    CHECK(blocks[0].level == 1);
    CHECK(blocks[1].type == "paragraph");
    CHECK(text(s, 1) == "First *para*\nline two.");
    CHECK(blocks[2].type == "image");
    CHECK(blocks[3].level == 3);
    CHECK(blocks[4].type == "markdown");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b2", "b3", "b4", "b5"});
}

TEST_CASE("custom fence registration leaves other Markdown alone")
{
    Registry registry;
    const FencedBlockSpec spec = {
        .type = "foluma-note",
        .accepts = [](std::string_view text) { return text.starts_with("label: "); },
    };
    REQUIRE_THROWS(registry.add(FencedBlockSpec{.type = "cpp", .accepts = spec.accepts}));
    registry.add(spec);
    CHECK_THROWS(registry.add(spec));
    registry.add(FencedBlockSpec{
        .type = "foluma-invalid",
        .accepts = [](std::string_view) -> bool { throw std::invalid_argument("Malformed custom data"); },
    });

    const auto custom = std::make_shared<MarkdownCodec>(std::move(registry));
    const std::string supported = "\xef\xbb\xbf~~~~foluma-note\r\nlabel: Ödeme\r\n~~~~";
    const Session active(custom, supported);
    REQUIRE(active.editable());
    REQUIRE(active.state().blocks.size() == 1);
    const auto &block = active.state().blocks.front();
    CHECK(block.type == "markdown");
    REQUIRE(block.extension);
    CHECK(block.extension.value().type == "foluma-note");
    CHECK(block.extension.value().text(active.state().source) == "label: Ödeme");
    CHECK(active.state().source == supported);
    CHECK_FALSE(active.dirty());

    for (const auto &raw : {
             "~~~foluma-note\ninvalid\n~~~",
             "~~~foluma-note\nlabel: valid but unclosed",
             "~~~foluma-note\nlabel: bad close\n~~",
             "~~~foluma-unknown\nlabel: valid\n~~~",
             "~~~foluma-invalid\ninvalid payload\n~~~",
             "  ~~~foluma-note\n  label: not column one\n  ~~~",
             "> ~~~foluma-note\n> label: not top-level\n> ~~~",
         }) {
        CAPTURE(raw);
        const Session plain(custom, raw);
        REQUIRE(plain.editable());
        REQUIRE(plain.state().blocks.size() == 1);
        CHECK_FALSE(plain.state().blocks.front().extension);
        CHECK(plain.state().source == raw);
    }
    const Session unextended(std::make_shared<MarkdownCodec>(Registry{}), supported);
    REQUIRE(unextended.editable());
    CHECK_FALSE(unextended.state().blocks.front().extension);
    CHECK(unextended.state().source == supported);
}

TEST_CASE("custom payload edits cannot escape the block and share undo")
{
    Registry registry;
    registry.add(FencedBlockSpec{
        .type = "foluma-note",
        .accepts = [](std::string_view text) { return text.starts_with("label: "); },
    });
    const std::string source = "# Önce  \n\n~~~~foluma-note\r\nlabel: İlk\r\n~~~~  \n\n**Sonra**";
    Session s(std::make_shared<MarkdownCodec>(std::move(registry)), source);
    REQUIRE(s.editable());
    REQUIRE(s.state().blocks.size() == 3);
    const auto id = s.state().blocks.at(1).id;
    REQUIRE(s.state().blocks.at(1).extension);
    for (const auto &invalid : {"oops", "label: İki\n~~~~\nExtra", "label: bare\rCR"}) {
        CAPTURE(invalid);
        CHECK_FALSE(s.execute({blockEdit(s, "block.extensionText", id, invalid)}, 0));
        CHECK(s.state().source == source);
        CHECK(s.revision() == 0);
        CHECK_FALSE(s.canUndo());
    }
    CHECK_FALSE(s.execute({blockEdit(s, "block.extensionText", s.state().blocks.front().id, "label: Not a fence")}, 0));
    CHECK_FALSE(s.execute({blockEdit(s, "block.extensionText", id, "label: Stale")}, 5));
    const auto unchanged = s.execute({blockEdit(s, "block.extensionText", id, "label: İlk")}, 0);
    REQUIRE(unchanged);
    CHECK_FALSE(unchanged.changed);
    CHECK(s.revision() == 0);

    const std::string expected = "# Önce  \n\n~~~~foluma-note\r\nlabel: İki\r\n~~~\r\nText\r\n~~~~  \n\n**Sonra**";
    REQUIRE(s.execute({blockEdit(s, "block.extensionText", id, "label: İki\n~~~\nText")}, 0));
    CHECK(s.state().source == expected);
    CHECK(s.state().blocks.at(1).id == id);
    CHECK(s.touchedTextBlocks() == std::vector<std::string>{id});
    REQUIRE(s.undo(1));
    CHECK(s.state().source == source);
    REQUIRE(s.redo(2));
    CHECK(s.state().source == expected);
}

TEST_CASE("plan blocks hide metadata and markers and know their task")
{
    Session s(planCodec(), fixture());
    const auto &blocks = s.state().blocks;
    REQUIRE(blocks.size() == 9);
    CHECK(blocks[0].type == "heading");
    CHECK(blocks[0].taskId.empty());
    CHECK(blocks[1].type == "task");
    CHECK(blocks[1].taskId == "a");
    CHECK(text(s, 1) == "## İlk iş");
    CHECK(s.state().source.substr(blocks[1].end, blocks[1].tail - blocks[1].end) == "\n<!-- foluma-task:a -->");
    CHECK(blocks[2].taskId == "a");
    CHECK(blocks[3].type == "heading");
    CHECK(blocks[3].taskId == "a");
    CHECK(blocks[5].type == "task");
    CHECK(blocks[5].taskId == "b");
    CHECK(blocks[7].taskId.empty());
}

TEST_CASE("block ids survive text edits, moves, inserts and undo")
{
    const std::string source = "# T\n\nAlpha.\n\nBeta.\n\nGamma.\n";
    Session s(planCodec(), source);
    REQUIRE(ids(s) == std::vector<std::string>{"b1", "b2", "b3", "b4"});

    REQUIRE(s.execute({blockEdit(s, "block.text", "b3", "Beta edited.")}, 0));
    CHECK(s.state().source == "# T\n\nAlpha.\n\nBeta edited.\n\nGamma.\n");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b2", "b3", "b4"});

    REQUIRE(s.execute({blockEdit(s, "block.move", "b4", "b2")}, 1));
    CHECK(s.state().source == "# T\n\nGamma.\n\nAlpha.\n\nBeta edited.\n");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b4", "b2", "b3"});

    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "b4", "New.")}, 2));
    CHECK(s.state().source == "# T\n\nGamma.\n\nNew.\n\nAlpha.\n\nBeta edited.\n");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b4", "b5", "b2", "b3"});

    REQUIRE(s.execute({blockEdit(s, "block.move", "b4", "b3")}, 3));
    CHECK(s.state().source == "# T\n\nNew.\n\nAlpha.\n\nBeta edited.\n\nGamma.\n");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b5", "b2", "b3", "b4"});

    REQUIRE(s.execute({blockEdit(s, "block.remove", "b4")}, 4));
    CHECK(s.state().source == "# T\n\nNew.\n\nAlpha.\n\nBeta edited.\n");

    REQUIRE(s.undo(5));
    CHECK(ids(s) == std::vector<std::string>{"b1", "b5", "b2", "b3", "b4"});
    REQUIRE(s.undo(6));
    REQUIRE(s.undo(7));
    REQUIRE(s.undo(8));
    REQUIRE(s.undo(9));
    CHECK(s.state().source == source);
    CHECK(ids(s) == std::vector<std::string>{"b1", "b2", "b3", "b4"});
    // An undone block's id is not handed out again.
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "b4", "Later.")}, 10));
    CHECK(s.state().blocks.back().id == "b6");
}

TEST_CASE("block commands keep every other byte and the line break style")
{
    const std::string source = "Intro  \r\n\r\n\r\nKeep *this*   \r\n\r\nLast";
    Session s(planCodec(), source);
    REQUIRE(s.state().blocks.size() == 3);
    REQUIRE(s.execute({blockEdit(s, "block.text", "b1", "Changed\nline")}, 0));
    CHECK(s.state().source == "Changed\r\nline\r\n\r\n\r\nKeep *this*   \r\n\r\nLast");
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "b3", "After last")}, 1));
    CHECK(s.state().source.ends_with("Last\r\n\r\nAfter last"));
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "", "Appended")}, 2));
    CHECK(s.state().source.ends_with("After last\r\n\r\nAppended"));
}

TEST_CASE("empty documents accept a first block")
{
    Session s(planCodec(), "");
    REQUIRE(s.state().blocks.empty());
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "", "# Start")}, 0));
    CHECK(s.state().source == "# Start\n");
    CHECK(s.state().blocks.at(0).id == "b1");
}

TEST_CASE("extra blank lines are empty paragraphs")
{
    // Two blank lines are only spacing; every two after the first hold one empty paragraph.
    CHECK(Session(planCodec(), "A\n\n\nB\n\n").state().blocks.size() == 2);
    CHECK(Session(planCodec(), "A\r\n\r\n\r\n\r\n\r\n\r\nB\r\n").state().blocks.size() == 4);

    Session s(planCodec(), "A\n\nB\n");
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "b1", "")}, 0));
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "b3", "")}, 1));
    CHECK(s.state().source == "A\n\n\n\n\n\nB\n");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b3", "b4", "b2"});
    // Text in one of them leaves the other, and both ids, alone.
    REQUIRE(s.execute({blockEdit(s, "block.text", "b3", "X")}, 2));
    CHECK(s.state().source == "A\n\nX\n\n\n\nB\n");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b3", "b4", "b2"});
    // Removing or moving a neighbour keeps the empty line.
    REQUIRE(s.execute({blockEdit(s, "block.remove", "b3")}, 3));
    CHECK(s.state().source == "A\n\n\n\nB\n");
    REQUIRE(s.execute({blockEdit(s, "block.remove", "b2")}, 4));
    CHECK(s.state().source == "A\n\n\n");
    CHECK(s.state().blocks.size() == 2);
    REQUIRE(s.undo(5));
    REQUIRE(s.execute({blockEdit(s, "block.move", "b4", "b2")}, 6));
    CHECK(s.state().source == "A\n\nB\n\n\n");
    CHECK(s.state().blocks.size() == 3);
    REQUIRE(s.execute({blockEdit(s, "block.remove", s.state().blocks.back().id)}, 7));
    CHECK(s.state().source == "A\n\nB\n");
    REQUIRE(s.undo(8));
    REQUIRE(s.undo(9));
    REQUIRE(s.execute({blockEdit(s, "block.remove", "b1"), blockEdit(s, "block.remove", "b4")}, 10));
    CHECK(s.state().source == "B\n");

    // It gets the blank lines it needs, also in a tight list and at an end without a line break.
    for (const std::string source : {"- [ ] A\n- [ ] B\n", "# A\nB", "A"}) {
        Session tight(planCodec(), source);
        const auto before = tight.state().blocks.size();
        REQUIRE(tight.execute({blockEdit(tight, "block.insertAfter", "b1", "")}, 0));
        CHECK(tight.state().blocks.size() == before + 1);
        CHECK(text(tight, 1).empty());
    }
}

TEST_CASE("an edited block keeps its id with a new type or a text that another block has")
{
    Session s(planCodec(), "A\n\n\n\nB\n\nsame\n");
    REQUIRE(ids(s) == std::vector<std::string>{"b1", "b2", "b3", "b4"});
    REQUIRE(s.execute({blockEdit(s, "block.text", "b2", "- item")}, 0));
    CHECK(s.state().blocks.at(1).type == "markdown");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b2", "b3", "b4"});
    REQUIRE(s.execute({blockEdit(s, "block.text", "b2", "same")}, 1));
    CHECK(ids(s) == std::vector<std::string>{"b1", "b2", "b3", "b4"});
}

TEST_CASE("a blank line between list items ends the block")
{
    Session s(planCodec(), "- a\n- b\n\n\n\n- c\n\n  more\n\n- [ ] d\n- [x] e\n");
    const auto &blocks = s.state().blocks;
    REQUIRE(blocks.size() == 5);
    CHECK(text(s, 0) == "- a\n- b");
    CHECK(text(s, 1).empty());
    CHECK(text(s, 2) == "- c\n\n  more");
    CHECK(blocks[3].type == "check");
    CHECK(blocks[4].type == "check");
}

TEST_CASE("plan block commands keep task structure valid")
{
    Session s(planCodec(), fixture());
    const auto before = s.state().source;
    // A paragraph moves from task a to the end of task b and is undone in one step.
    REQUIRE(s.execute({blockEdit(s, "block.move", "b3", "b7")}, 0));
    CHECK(plan(s.state()).tasks[0].description.find("Türkçe") == std::string::npos);
    CHECK(plan(s.state()).tasks[1].description.find("Türkçe") != std::string::npos);
    CHECK(s.state().blocks.at(6).id == "b3");
    REQUIRE(s.undo(1));
    CHECK(s.state().source == before);

    // Inserting after a task heading lands below its hidden marker.
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "b2", "Önce bu.")}, 2));
    CHECK(s.state().source.find("<!-- foluma-task:a -->\n\nÖnce bu.\n\nTürkçe") != std::string::npos);
    CHECK(plan(s.state()).tasks[0].description.starts_with("\nÖnce bu."));
    REQUIRE(s.undo(3));

    // Task headings keep their marker: renaming works, demoting or moving does not.
    REQUIRE(s.execute({blockEdit(s, "block.text", "b2", "## İlk iş yeniden")}, 4));
    CHECK(plan(s.state()).tasks[0].title == "İlk iş yeniden");
    CHECK(s.state().blocks.at(1).id == "b2");
    CHECK_FALSE(s.execute({blockEdit(s, "block.text", "b2", "### Demoted")}, 5));
    CHECK_FALSE(s.execute({blockEdit(s, "block.move", "b2", "b8")}, 5));
    CHECK_FALSE(s.execute({blockEdit(s, "block.text", "missing", "x")}, 5));
    CHECK_FALSE(s.execute({{"wrong", "b3", "block.text", std::string("x")}}, 5));
    CHECK_FALSE(s.execute({blockEdit(s, "block.insertAfter", "b3", "  \n")}, 5));
    CHECK(s.revision() == 5);
}
TEST_CASE("several block removes are one undo step")
{
    Session s(planCodec(), fixture());
    const auto before = s.state().source;
    REQUIRE(s.execute(
        {blockEdit(s, "block.remove", "b3"), blockEdit(s, "block.remove", "b5"), blockEdit(s, "block.remove", "b4")},
        0));
    CHECK(s.state().source.find("Türkçe") == std::string::npos);
    CHECK(s.state().source.find("Ayrıntı") == std::string::npos);
    CHECK(s.state().source.find("Kontrol et.") == std::string::npos);
    CHECK(s.state().blocks.at(2).id == "b6");
    REQUIRE(s.undo(1));
    CHECK(s.state().source == before);
    // A repeated block or a mixed batch rejects the whole step.
    CHECK_FALSE(s.execute({blockEdit(s, "block.remove", "b3"), blockEdit(s, "block.remove", "b3")}, 2));
    CHECK_FALSE(s.execute({blockEdit(s, "block.remove", "b3"), blockEdit(s, "block.move", "b4", "b7")}, 2));
    CHECK(s.state().source == before);
    // A delete across blocks: trim the first, drop the middle, merge the rest of the last into the first.
    REQUIRE(s.execute({blockEdit(s, "block.text", "b3", "Türkçe Kontrol et."), blockEdit(s, "block.remove", "b4"),
                       blockEdit(s, "block.remove", "b5")},
                      2));
    CHECK(s.state().source.find("Türkçe Kontrol et.\n") != std::string::npos);
    CHECK(s.state().source.find("Ayrıntı") == std::string::npos);
    REQUIRE(s.undo(3));
    CHECK(s.state().source == before);
}

TEST_CASE("removing a task heading drops the task and keeps its text")
{
    const auto check = [](const std::string &source) {
        Session s(planCodec(), source);
        REQUIRE(s.state().model);
        REQUIRE(plan(s.state()).tasks.size() == 2);
        const auto row = [&](const std::string &type, const std::string &taskId) {
            return std::ranges::find_if(s.state().blocks,
                                        [&](const Block &b) { return b.type == type && b.taskId == taskId; })
                ->id;
        };
        REQUIRE(s.execute({blockEdit(s, "block.remove", row("task", "a"))}, 0));
        REQUIRE(plan(s.state()).tasks.size() == 1);
        CHECK(plan(s.state()).tasks[0].id == "b");
        CHECK(s.state().source.find("foluma-task:a") == std::string::npos);
        CHECK(s.state().source.find("Türkçe açıklama") != std::string::npos);
        CHECK(plan(s.state()).metadata.find("\"a\"") == std::string::npos);
        REQUIRE(s.undo(1));
        CHECK(s.state().source == source);
        // Both headings, a paragraph between them and new text in the last block are one step.
        const auto text = s.state().blocks.back().id;
        REQUIRE(
            s.execute({blockEdit(s, "block.remove", row("task", "a")), blockEdit(s, "block.remove", row("task", "b")),
                       blockEdit(s, "block.remove", row("paragraph", "a")), blockEdit(s, "block.text", text, "Son")},
                      2));
        CHECK(plan(s.state()).tasks.empty());
        CHECK(s.state().source.find("Türkçe") == std::string::npos);
        CHECK(s.state().source.find("Son") != std::string::npos);
        REQUIRE(s.undo(3));
        CHECK(s.state().source == source);
    };
    check(fixture());
    // The plan data can also come after the tasks.
    auto moved = fixture();
    const auto begin = moved.find("```foluma");
    const auto end = moved.find("```\n", begin + 3) + 4;
    const auto data = moved.substr(begin, end - begin);
    moved.erase(begin, end - begin);
    check(moved + "\n" + data);
}
TEST_CASE("checklist items are separate blocks and stay one tight list")
{
    Session s(planCodec(), "- [ ] One\n- [x] Two\n  more\n\n* plain\n* list\n");
    const auto &blocks = s.state().blocks;
    REQUIRE(blocks.size() == 3);
    CHECK(blocks[0].type == "check");
    CHECK(text(s, 0) == "- [ ] One");
    CHECK(text(s, 1) == "- [x] Two\n  more");
    CHECK(blocks[2].type == "markdown");
    // A new item lands right below without a blank line; removing one keeps the rest of the list.
    REQUIRE(s.execute({blockEdit(s, "block.insertAfter", "b1", "- [ ] Half")}, 0));
    CHECK(s.state().source == "- [ ] One\n- [ ] Half\n- [x] Two\n  more\n\n* plain\n* list\n");
    CHECK(ids(s) == std::vector<std::string>{"b1", "b4", "b2", "b3"});
    REQUIRE(s.execute({blockEdit(s, "block.remove", "b1")}, 1));
    CHECK(s.state().source == "- [ ] Half\n- [x] Two\n  more\n\n* plain\n* list\n");
    REQUIRE(s.execute({blockEdit(s, "block.text", "b2", "- [ ] Two")}, 2));
    CHECK(s.state().source == "- [ ] Half\n- [ ] Two\n\n* plain\n* list\n");
}

TEST_CASE("an image layout marker belongs to the image above it")
{
    const std::string marker = "<!-- foluma-image: width=320 align=right -->";
    Session s(planCodec(), "Intro\n\n![Image](a.png)\n" + marker + "\n\nOutro\n\n" + marker + "\n");
    const auto &blocks = s.state().blocks;
    REQUIRE(blocks.size() == 4);
    CHECK(blocks[1].type == "image");
    CHECK(text(s, 1) == "![Image](a.png)\n" + marker);
    // Not below an image: the marker is plain Markdown.
    CHECK(blocks[3].type == "markdown");
    // Moving and changing the image carries the marker with it.
    REQUIRE(s.execute({blockEdit(s, "block.move", "b2", "b3")}, 0));
    CHECK(s.state().source == "Intro\n\nOutro\n\n![Image](a.png)\n" + marker + "\n\n" + marker + "\n");
    const auto image = s.state().blocks[2].id;
    REQUIRE(s.execute({blockEdit(s, "block.text", image, "![Image](a.png)\n<!-- foluma-image: width=200 -->")}, 1));
    CHECK(s.state().source.find("width=200 -->\n\n" + marker) != std::string::npos);
    REQUIRE(s.execute({blockEdit(s, "block.remove", image)}, 2));
    CHECK(s.state().source == "Intro\n\nOutro\n\n" + marker + "\n");
    // A malformed marker is not attached.
    Session bad(planCodec(), "![Image](a.png)\n<!-- foluma-image: width=wide -->\n");
    CHECK(bad.state().blocks.size() == 2);
}

TEST_CASE("persistent text anchors follow a move and reopen without using a session block id")
{
    constexpr auto key = "document.md";
    Session s(planCodec(), "# Topic\n\nFirst.\n\nSecond.\n\nThird.\n");
    const auto anchor = captureAnchor(s.state(), key, "b3", s.revision(), AnchorKind::Text);
    REQUIRE(anchor);
    REQUIRE(s.execute({blockEdit(s, "block.move", "b3", "b2")}, s.revision()));
    Session reopened(planCodec(), s.state().source);
    const auto *target = resolveAnchor(reopened.state(), key, *anchor);
    REQUIRE(target);
    CHECK(target->id == "b2");
    CHECK(text(reopened, 1) == "Second.");
    CHECK_FALSE(resolveAnchor(reopened.state(), "copy.md", *anchor));
}

TEST_CASE("duplicate or deleted text targets never select another block by position")
{
    constexpr auto key = "document.md";
    Session s(planCodec(), "# Topic\n\nFirst.\n\nSecond.\n");
    const auto anchor = captureAnchor(s.state(), key, "b2", s.revision(), AnchorKind::Text);
    REQUIRE(anchor);
    Session duplicate(planCodec(), "# Topic\n\nFirst.\n\nSecond.\n\nFirst.\n");
    CHECK_FALSE(resolveAnchor(duplicate.state(), key, *anchor));
    CHECK_FALSE(captureAnchor(duplicate.state(), key, "b2", duplicate.revision(), AnchorKind::Text));
    Session deleted(planCodec(), "# Topic\n\nSecond.\n");
    CHECK_FALSE(resolveAnchor(deleted.state(), key, *anchor));
}

TEST_CASE("domain anchors distinguish tasks even when their headings are equal")
{
    constexpr auto key = "plan.md";
    Session s(planCodec(), fixture());
    const auto &before = s.state();
    const auto first =
        std::ranges::find_if(before.blocks, [](const Block &b) { return b.type == "task" && b.taskId == "a"; });
    const auto second =
        std::ranges::find_if(before.blocks, [](const Block &b) { return b.type == "task" && b.taskId == "b"; });
    REQUIRE(first != before.blocks.end());
    REQUIRE(second != before.blocks.end());
    const auto anchor = captureAnchor(before, key, first->id, s.revision(), AnchorKind::Section);
    REQUIRE(anchor);
    const auto secondId = second->id;
    const auto title = before.source.substr(first->begin, first->end - first->begin);
    REQUIRE(s.execute({blockEdit(s, "block.text", secondId, title)}, s.revision()));
    Session reopened(planCodec(), s.state().source);
    const auto *target = resolveAnchor(reopened.state(), key, *anchor);
    REQUIRE(target);
    CHECK(target->taskId == "a");
}

TEST_CASE("mixed ChangeSet previews and commits the text, status and position in one undo")
{
    const auto original = fixture();
    Session s(planCodec(), original);
    const auto &state = s.state();
    const ChangeSet changes{{{state.documentId, "b3", "block.text", "New detail."}},
                            {{state.documentId, "a", "status", "done"}, {state.documentId, "a", "moveTaskTo", "b"}}};
    const auto preview = s.previewChangeSet(changes, 0);
    REQUIRE(preview);
    CHECK(preview.changed);
    CHECK(s.state().source == original);
    int notifications = 0;
    s.subscribe([&] { ++notifications; });
    REQUIRE(s.executeChangeSet(changes, 0));
    REQUIRE(s.revision() == 1);
    CHECK(notifications == 1);
    const auto &tasks = plan(s.state()).tasks;
    REQUIRE(tasks.size() == 2);
    CHECK(tasks[0].id == "b");
    CHECK(tasks[1].id == "a");
    CHECK(tasks[1].status == "done");
    CHECK(tasks[1].description.find("New detail.") != std::string::npos);
    CHECK(tasks[0].description == plan(planCodec()->parse(original)).tasks[1].description);
    CHECK(s.state().source.substr(0, s.state().source.find("```foluma")) ==
          original.substr(0, original.find("```foluma")));
    CHECK(s.state().source.substr(s.state().source.rfind("# ")) == original.substr(original.rfind("# ")));
    REQUIRE(s.undo(1));
    CHECK(s.state().source == original);
    CHECK_FALSE(s.canUndo());
}

TEST_CASE("failed mixed ChangeSet leaves source, revision and undo untouched")
{
    const auto original = fixture();
    Session s(planCodec(), original);
    const auto &state = s.state();
    const ChangeSet changes{
        {{state.documentId, "b3", "block.text", "Uncommitted."}},
        {{state.documentId, "a", "status", "done"}, {state.documentId, "a", "moveTaskTo", "unknown-task"}}};
    CHECK_FALSE(s.previewChangeSet(changes, 0));
    CHECK_FALSE(s.executeChangeSet(changes, 0));
    CHECK(s.state().source == original);
    CHECK(s.revision() == 0);
    CHECK_FALSE(s.canUndo());
}
