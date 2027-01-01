#include "markdown_ast.hpp"
#include <algorithm>
#include <exception>
#include <foluma/markdown.hpp>
#include <nlohmann/json.hpp>
#include <optional>
#include <regex>
#include <set>
#include <string_view>
#include <utility>

namespace foluma
{
namespace
{
[[noreturn]] void fail(const std::string &reason)
{
    throw std::runtime_error(reason);
}
struct Lines
{
    const std::string &source;
    std::vector<std::size_t> offsets{0};
    explicit Lines(const std::string &s) : source(s)
    {
        for (std::size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '\n') {
                offsets.push_back(i + 1);
            }
        }
    }
    std::size_t offset(int line) const
    {
        if (line < 1 || static_cast<std::size_t>(line) > offsets.size()) {
            fail("Invalid parser source position");
        }
        return offsets[static_cast<std::size_t>(line) - 1];
    }
    // Byte offset of the end of line n, before its line break.
    std::size_t lineEnd(int n) const
    {
        auto end = source.find('\n', offset(n));
        if (end == std::string::npos) {
            return source.size();
        }
        return end > 0 && source[end - 1] == '\r' ? end - 1 : end;
    }
    std::string line(int n) const
    {
        auto start = offset(n);
        auto end = source.find('\n', start);
        if (end == std::string::npos) {
            end = source.size();
        }
        if (end > start && source[end - 1] == '\r') {
            --end;
        }
        auto result = source.substr(start, end - start);
        if (n == 1 && result.starts_with("\xef\xbb\xbf")) {
            result.erase(0, 3);
        }
        return result;
    }
    int count() const { return static_cast<int>(offsets.size()); }
    // Number of the line that holds a byte offset.
    int lineAt(std::size_t position) const
    {
        return static_cast<int>(std::ranges::upper_bound(offsets, position) - offsets.begin());
    }
};
std::regex markerPattern(const SectionMarker &marker)
{
    return std::regex("^[ \\t]*<!-- foluma-" + marker.name + ":([A-Za-z0-9_-]{1,64})" +
                      (marker.position ? "(?: x=(-?[0-9]{1,5}) y=(-?[0-9]{1,5}))?" : "") + " -->[ \\t]*$");
}
// Layout of the image on the line above, e.g. <!-- foluma-image: width=320 align=right -->.
const std::regex
    imageMarker(R"(^[ \t]*<!-- foluma-image:(?: (?:width=[0-9]{1,4}|align=(?:left|center|right)))+ -->[ \t]*$)");
const std::regex checkItem(R"(^ {0,3}[-*+][ \t]+\[[ xX]\](?:[ \t]|$))");

bool blank(const std::string &line)
{
    return line.find_first_not_of(" \t") == std::string::npos;
}
bool onlyImage(cmark_node *paragraph)
{
    auto child = cmark_node_first_child(paragraph);
    return child && cmark_node_get_type(child) == CMARK_NODE_IMAGE && !cmark_node_next(child);
}
// List items that all start with [ ] or [x]; each one becomes its own "check" block.
bool checklist(const std::vector<int> &items, const Lines &lines)
{
    return std::ranges::all_of(items, [&](int line) { return std::regex_search(lines.line(line), checkItem); });
}
// Last node of the section block that begins with this heading, or null.
cmark_node *sectionBlockEnd(cmark_node *heading, const Lines &lines, const std::string &name, cmark_node *metadata)
{
    auto node = cmark_node_next(heading);
    const int markerLine = cmark_node_get_start_line(heading) + 1;
    if (!node || cmark_node_get_type(node) != CMARK_NODE_HTML_BLOCK || cmark_node_get_start_line(node) != markerLine ||
        lines.line(markerLine).find("<!-- foluma-" + name + ":") == std::string::npos) {
        return nullptr;
    }
    for (; node && node != metadata && cmark_node_get_type(node) != CMARK_NODE_HEADING; node = cmark_node_next(node)) {
        if (cmark_node_get_type(node) != CMARK_NODE_LIST) {
            continue;
        }
        std::vector<int> items;
        for (auto item = cmark_node_first_child(node); item; item = cmark_node_next(item)) {
            items.push_back(cmark_node_get_start_line(item));
        }
        if (checklist(items, lines)) {
            const auto quote = cmark_node_next(node);
            return quote && cmark_node_get_type(quote) == CMARK_NODE_BLOCK_QUOTE ? quote : node;
        }
    }
    return nullptr;
}
std::optional<BlockExtension> extensionOf(cmark_node *node, const Lines &lines, int first, int last,
                                          const Registry &registry)
{
    int length = 0;
    int indent = 0;
    char marker = 0;
    if (first >= last || cmark_node_get_fenced(node, &length, &indent, &marker) == 0 || indent != 0) {
        return {};
    }
    // An unclosed fence still has a code-block AST node. It must stay ordinary Markdown.
    const auto close = lines.line(last);
    const auto start = close.find_first_not_of(' ');
    if (start > 3) {
        return {};
    }
    const auto stop = close.find_first_not_of(marker, start);
    const auto run = (stop == std::string::npos ? close.size() : stop) - start;
    if (std::cmp_less(run, length) ||
        (stop != std::string::npos && close.find_first_not_of(" \t", stop) != std::string::npos)) {
        return {};
    }
    BlockExtension extension = {
        .type = cmark_node_get_fence_info(node),
        .begin = lines.offset(first + 1),
        .end = lines.offset(last),
    };
    if (!registry.acceptsFencedBlock(extension, lines.source)) {
        return {};
    }
    return extension;
}
std::vector<Block> splitBlocks(cmark_node *root, const Lines &lines, const std::vector<Section> &sections,
                               cmark_node *metadata, const Registry &registry, const Plugin *plugin = nullptr,
                               const State *state = nullptr)
{
    const auto &sectionBlocks = registry.sectionBlocks();
    std::vector<Block> blocks;
    const auto views = plugin ? plugin->viewBlocks() : std::vector<ViewBlockSpec>{};
    const auto marker = markerPattern(plugin ? plugin->sectionMarker() : SectionMarker{});
    static const std::regex viewOpen(
        R"rx(^ {0,3}\{\{([a-z][a-z0-9-]{0,63}) source="([A-Za-z0-9_-]{1,64})"\}\}[ \t]*$)rx");
    static const std::regex viewClose(R"(^ {0,3}\{\{/([a-z][a-z0-9-]{0,63})\}\}[ \t]*$)");
    // The task section a block is in, and whether the block is its heading.
    const auto place = [&](Block &block) {
        for (const auto &section : sections) {
            if (block.begin >= section.headingBegin && block.begin < section.end) {
                block.taskId = section.id;
                if (block.begin == section.headingBegin) {
                    block.type = "task";
                }
            }
        }
    };
    // Adds lines [first, last] without trailing blank lines; returns the block's end offset.
    const auto add = [&](int first, int last, std::string type, int level) {
        while (last > first && blank(lines.line(last))) {
            --last;
        }
        Block block;
        block.begin = lines.offset(first);
        if (first == 1 && lines.source.starts_with("\xef\xbb\xbf")) {
            block.begin = 3;
        }
        block.end = block.tail = lines.lineEnd(last);
        block.type = std::move(type);
        block.level = level;
        place(block);
        blocks.push_back(std::move(block));
    };
    const auto addSectionBlock = [&](cmark_node *heading) -> cmark_node * {
        for (const auto &section : sectionBlocks) {
            const auto end = sectionBlockEnd(heading, lines, section.name, metadata);
            if (!end) {
                continue;
            }
            const auto next = cmark_node_next(end);
            const int first = cmark_node_get_start_line(heading);
            int last = next ? cmark_node_get_start_line(next) - 1 : lines.count();
            while (blank(lines.line(last))) {
                --last;
            }
            if (section.accepts(lines.source.substr(lines.offset(first), lines.lineEnd(last) - lines.offset(first)))) {
                add(first, last, section.name, 0);
                return end;
            }
        }
        return nullptr;
    };
    for (auto node = cmark_node_first_child(root); node; node = cmark_node_next(node)) {
        const int first = cmark_node_get_start_line(node);
        // cmark-gfm can report an HTML block's end line before its start line.
        int last = std::max(first, cmark_node_get_end_line(node));
        if (auto next = cmark_node_next(node); next && cmark_node_get_start_line(next) <= last) {
            last = std::max(first, cmark_node_get_start_line(next) - 1);
        }
        const auto type = cmark_node_get_type(node);
        if (node == metadata) {
            continue;
        }
        if (type == CMARK_NODE_HTML_BLOCK && first == last && std::regex_match(lines.line(first), marker)) {
            if (!blocks.empty() && blocks.back().type == "task") {
                blocks.back().tail = lines.lineEnd(last);
            }
            continue;
        }
        // An image marker right below an image belongs to its text, so edits, moves and removes keep them
        // together. A marker anywhere else stays plain Markdown.
        if (type == CMARK_NODE_HTML_BLOCK && first == last && !blocks.empty() && blocks.back().type == "image" &&
            blocks.back().end == lines.lineEnd(first - 1) && std::regex_match(lines.line(first), imageMarker)) {
            blocks.back().end = blocks.back().tail = lines.lineEnd(last);
            continue;
        }
        const auto text = lines.line(first);
        if (type == CMARK_NODE_HEADING && text.find_first_not_of(' ') != std::string::npos &&
            text[text.find_first_not_of(' ')] == '#') {
            if (const auto end = addSectionBlock(node)) {
                node = end;
                continue;
            }
            add(first, last, "heading", cmark_node_get_heading_level(node));
        }
        else if (type == CMARK_NODE_PARAGRAPH) {
            std::smatch open;
            if (std::regex_match(text, open, viewOpen)) {
                const auto kind = open[1].str();
                const auto source = open[2].str();
                const auto closingLine = lines.line(last);
                std::smatch close;
                const bool closed =
                    last == first + 1 && std::regex_match(closingLine, close, viewClose) && close[1] == open[1];
                const auto found = std::find_if(views.begin(), views.end(),
                                                [&](const ViewBlockSpec &view) { return view.type == kind; });
                const bool inTask = std::any_of(sections.begin(), sections.end(), [&](const Section &section) {
                    return lines.offset(first) >= section.headingBegin && lines.offset(first) < section.end;
                });
                const bool active = closed && found != views.end() && plugin && state &&
                                    plugin->acceptsViewSource(source, *state, inTask);
                add(first, last, active ? kind : "view-source", 0);
            }
            else {
                add(first, last, onlyImage(node) ? "image" : attachmentLink(node) ? "attachment" : "paragraph", 0);
            }
        }
        else if (std::string_view(cmark_node_get_type_string(node)) == "table") {
            add(first, last, "table", 0);
        }
        else if (type == CMARK_NODE_LIST) {
            // Markdown joins lists across blank lines. Here a blank line between two items ends the block, so
            // each block reads the same alone as in the document.
            for (auto item = cmark_node_first_child(node); item;) {
                std::vector<int> items;
                do {
                    items.push_back(cmark_node_get_start_line(item));
                    item = cmark_node_next(item);
                } while (item && !blank(lines.line(cmark_node_get_start_line(item) - 1)));
                const int end = item ? cmark_node_get_start_line(item) - 1 : last;
                if (!checklist(items, lines)) {
                    add(items.front(), end, "markdown", 0);
                    continue;
                }
                for (std::size_t i = 0; i < items.size(); ++i) {
                    add(items[i], i + 1 < items.size() ? items[i + 1] - 1 : end, "check", 0);
                }
            }
        }
        else {
            add(first, last, "markdown", 0);
            if (type == CMARK_NODE_CODE_BLOCK) {
                blocks.back().extension = extensionOf(node, lines, first, last, registry);
            }
        }
    }
    // One blank line separates two blocks. Every two more hold an empty paragraph between them, as if its
    // text were empty; Markdown itself has none, and other programs do not show it.
    std::vector<Block> result;
    for (auto &block : blocks) {
        const int last = lines.lineAt(block.tail);
        result.push_back(std::move(block));
        for (int n = last + 2;
             n < lines.count() && blank(lines.line(n - 1)) && blank(lines.line(n)) && blank(lines.line(n + 1));
             n += 2) {
            Block empty;
            empty.begin = lines.offset(n);
            empty.end = empty.tail = lines.lineEnd(n);
            empty.type = "paragraph";
            place(empty);
            result.push_back(std::move(empty));
        }
    }
    for (std::size_t i = 0; i < result.size(); ++i) {
        result[i].id = "b" + std::to_string(i + 1);
    }
    return result;
}
} // namespace
bool validUtf8(const std::string &s)
{
    for (std::size_t i = 0; i < s.size();) {
        auto c = static_cast<unsigned char>(s[i++]);
        if (c < 0x80) {
            if (c == 0) {
                return false;
            }
            continue;
        }
        unsigned cp = 0, remaining = 0, minimum = 0;
        if (c >= 0xc2 && c <= 0xdf) {
            cp = c & 31;
            remaining = 1;
            minimum = 0x80;
        }
        else if (c >= 0xe0 && c <= 0xef) {
            cp = c & 15;
            remaining = 2;
            minimum = 0x800;
        }
        else if (c >= 0xf0 && c <= 0xf4) {
            cp = c & 7;
            remaining = 3;
            minimum = 0x10000;
        }
        else {
            return false;
        }
        if (i + remaining > s.size()) {
            return false;
        }
        while (remaining--) {
            auto d = static_cast<unsigned char>(s[i++]);
            if ((d & 0xc0) != 0x80) {
                return false;
            }
            cp = (cp << 6) | (d & 63);
        }
        if (cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) {
            return false;
        }
    }
    return true;
}
std::vector<CodeFence> fencedCode(const std::string &source)
{
    std::vector<CodeFence> result;
    const Lines lines(source);
    const auto root = parseMarkdownAst(source);
    for (auto node = root ? cmark_node_first_child(root.get()) : nullptr; node; node = cmark_node_next(node)) {
        int length = 0, offset = 0;
        char character = 0;
        if (cmark_node_get_type(node) == CMARK_NODE_CODE_BLOCK &&
            cmark_node_get_fenced(node, &length, &offset, &character)) {
            result.push_back({{cmark_node_get_literal(node), cmark_node_get_fence_info(node)},
                              lines.offset(cmark_node_get_start_line(node)),
                              lines.lineEnd(cmark_node_get_end_line(node))});
        }
    }
    return result;
}
void Registry::add(std::shared_ptr<const Plugin> p)
{
    if (!p || p->apiVersion() != 1) {
        fail("Unsupported plugin API version");
    }
    auto type = p->type();
    if (type.empty() || plugins_.contains(type)) {
        fail("Duplicate or empty plugin type");
    }
    plugins_.emplace(std::move(type), std::move(p));
}
void Registry::add(FencedBlockSpec block)
{
    static const std::regex name(R"(^foluma-[a-z][a-z0-9-]{0,55}$)");
    if (!std::regex_match(block.type, name) || !block.accepts) {
        fail("A fenced block requires a foluma- name and a payload validator");
    }
    if (!fencedBlocks_.emplace(std::move(block.type), std::move(block.accepts)).second) {
        fail("Duplicate fenced block type");
    }
}
bool Registry::acceptsFencedBlock(const BlockExtension &block, std::string_view source) const
{
    const auto it = fencedBlocks_.find(block.type);
    if (it == fencedBlocks_.end()) {
        return false;
    }
    try {
        return it->second(block.text(source));
    }
    catch (const std::exception &) {
        // A parser rejecting one custom payload must not disable the entire document.
        return false;
    }
}
std::shared_ptr<const Plugin> Registry::find(const std::string &type) const
{
    const auto it = plugins_.find(type);
    return it == plugins_.end() ? nullptr : it->second;
}
std::shared_ptr<const Plugin> Registry::get(const std::string &type) const
{
    auto plugin = find(type);
    if (!plugin) {
        fail("Unsupported block type: " + type);
    }
    return plugin;
}
std::vector<std::shared_ptr<const Plugin>> Registry::plugins() const
{
    std::vector<std::shared_ptr<const Plugin>> result;
    for (const auto &entry : plugins_) {
        result.push_back(entry.second);
    }
    return result;
}
State MarkdownCodec::parse(std::string source) const
{
    if (source.size() > 2 * 1024 * 1024) {
        fail("Source exceeds 2 MiB");
    }
    if (!validUtf8(source)) {
        fail("Source is not valid UTF-8 text");
    }
    Lines lines(source);
    auto root = parseMarkdownAst(source);
    if (!root) {
        fail("Markdown parse failed");
    }
    cmark_node *metadata = nullptr;
    std::unique_ptr<cmark_iter, decltype(&cmark_iter_free)> iter(cmark_iter_new(root.get()), cmark_iter_free);
    while (cmark_iter_next(iter.get()) != CMARK_EVENT_DONE) {
        if (cmark_iter_get_event_type(iter.get()) != CMARK_EVENT_ENTER) {
            continue;
        }
        auto node = cmark_iter_get_node(iter.get());
        if (cmark_node_get_type(node) == CMARK_NODE_CODE_BLOCK &&
            std::string_view(cmark_node_get_fence_info(node)) == "foluma") {
            if (metadata) {
                fail("Only one Foluma block is supported");
            }
            if (cmark_node_parent(node) != root.get()) {
                fail("Foluma block must be top-level");
            }
            metadata = node;
        }
    }
    if (!metadata) {
        State plain;
        plain.type = "markdown";
        plain.blocks = splitBlocks(root.get(), lines, {}, nullptr, registry_);
        plain.source = std::move(source);
        plain.nextBlockId = plain.blocks.size() + 1;
        return plain;
    }
    auto first = cmark_node_get_start_line(metadata), last = cmark_node_get_end_line(metadata);
    auto opening = lines.line(first), closing = lines.line(last);
    std::smatch match;
    const std::regex opener(R"(^ {0,3}(`{3,}|~{3,})[ \t]*foluma[ \t]*$)");
    if (!std::regex_match(opening, match, opener) || last <= first) {
        fail("Invalid Foluma fence");
    }
    const auto fence = match[1].str();
    const std::regex closer("^ {0,3}" + std::string(1, fence[0]) + "{" + std::to_string(fence.size()) + ",}[ \\t]*$");
    if (!std::regex_match(closing, closer)) {
        fail("Unclosed Foluma fence");
    }
    Input input;
    input.source = std::move(source);
    input.bodyBegin = lines.offset(first + 1);
    input.bodyEnd = lines.offset(last);
    input.metadata = input.source.substr(input.bodyBegin, input.bodyEnd - input.bodyBegin);
    // Lines references the original string, now moved: create a view of the owned bytes.
    Lines owned(input.source);
    std::vector<std::set<std::string>> keys;
    auto callback = [&](int depth, nlohmann::json::parse_event_t event, nlohmann::json &value) {
        if (depth > 128) {
            fail("JSON nesting exceeds 128 levels");
        }
        if (event == nlohmann::json::parse_event_t::object_start) {
            keys.emplace_back();
        }
        if (event == nlohmann::json::parse_event_t::key && !keys.back().insert(value.get<std::string>()).second) {
            fail("Duplicate JSON key");
        }
        if (event == nlohmann::json::parse_event_t::object_end) {
            keys.pop_back();
        }
        return true;
    };
    auto json = nlohmann::json::parse(input.metadata, callback);
    if (!json.is_object() || !json.contains("type") || !json["type"].is_string()) {
        fail("Block type must be a string");
    }
    const auto type = json["type"].get<std::string>();
    const auto plugin = registry_.find(type);
    if (!plugin) {
        // A newer Foluma or another program owns this block: show it as text and keep it.
        State plain;
        plain.type = type;
        plain.blocks = splitBlocks(root.get(), owned, {}, nullptr, registry_);
        plain.source = std::move(input.source);
        plain.nextBlockId = plain.blocks.size() + 1;
        return plain;
    }
    std::vector<cmark_node *> headings;
    for (auto n = cmark_node_first_child(root.get()); n; n = cmark_node_next(n)) {
        if (cmark_node_get_type(n) == CMARK_NODE_HEADING && cmark_node_get_heading_level(n) <= 2) {
            headings.push_back(n);
        }
    }
    const std::regex heading(R"(^ {0,3}#{1,2}[ \t]+(.*)$)");
    const auto kind = plugin->sectionMarker();
    const auto marker = markerPattern(kind);
    std::set<std::string> ids;
    for (std::size_t i = 0; i < headings.size(); ++i) {
        auto node = headings[i];
        int line = cmark_node_get_start_line(node);
        auto header = owned.line(line);
        std::smatch title;
        if (!std::regex_match(header, title, heading)) {
            continue;
        }
        auto next = cmark_node_next(node);
        if (!next || cmark_node_get_start_line(next) != line + 1 ||
            cmark_node_get_type(next) != CMARK_NODE_HTML_BLOCK) {
            continue;
        }
        auto raw = owned.line(line + 1);
        std::smatch marked;
        if (!std::regex_match(raw, marked, marker)) {
            if (raw.find("foluma-" + kind.name + ":") != std::string::npos) {
                fail("Malformed " + kind.name + " marker");
            }
            continue;
        }
        const auto id = marked[1].str();
        if (!ids.insert(id).second) {
            fail("Duplicate " + kind.name + " section: " + id);
        }
        auto begin =
            static_cast<std::size_t>(line + 2) > owned.offsets.size() ? input.source.size() : owned.offset(line + 2);
        auto end =
            i + 1 < headings.size() ? owned.offset(cmark_node_get_start_line(headings[i + 1])) : input.source.size();
        auto metadataStart = owned.offset(first);
        if (metadataStart >= begin && metadataStart < end) {
            fail("Foluma metadata cannot be inside a " + kind.name + " description");
        }
        auto headingText = std::regex_replace(title[1].str(), std::regex(R"([ \t]+#+[ \t]*$)"), "");
        std::optional<SectionPosition> position;
        if (kind.position && marked[2].matched) {
            position = {std::stoi(marked[2]), std::stoi(marked[3])};
        }
        input.sections.push_back(
            {id, headingText, input.source.substr(begin, end - begin), begin, end, owned.offset(line), position});
    }
    auto state = plugin->decode(input);
    state.blocks = splitBlocks(root.get(), owned, input.sections, metadata, registry_, plugin.get(), &state);
    state.nextBlockId = state.blocks.size() + 1;
    return state;
}
namespace
{
// Inserts a block's text at `at` (a line end or the source end) as its own paragraph.
void insertBlock(std::string &source, std::size_t at, const std::string &text, const std::string &eol)
{
    if (source.empty()) {
        source = text + eol;
    }
    else if (at == 0) {
        source.insert(0, text + eol + eol);
    }
    else {
        source.insert(at, eol + eol + text);
        if (text.empty()) {
            // An empty paragraph shows only with a blank line, or the end of the text, below it.
            const auto rest = at + 2 * eol.size();
            const auto next = rest == source.size() ? rest : source.find('\n', rest) + 1;
            const auto shown = source.find_first_not_of(" \t", next);
            if (rest == source.size() ||
                (shown != std::string::npos && source[shown] != '\n' && source[shown] != '\r')) {
                source.insert(rest, eol);
            }
        }
    }
}
// Removes a block with its line break and the blank lines after it, but no empty paragraph next to it;
// returns the removed length.
std::size_t removeBlock(std::string &source, const std::vector<Block> &blocks, const Block &block)
{
    const auto row = static_cast<std::size_t>(&block - blocks.data());
    const auto floor = row > 0 ? blocks[row - 1].tail : 0;
    const auto ceiling = row + 1 < blocks.size() ? blocks[row + 1].begin : std::string::npos;
    auto begin = block.begin;
    auto end = block.tail;
    const auto skipBreak = [&] {
        if (end < source.size() && source[end] == '\r') {
            ++end;
        }
        if (end < source.size() && source[end] == '\n') {
            ++end;
            return true;
        }
        return false;
    };
    skipBreak();
    while (end < std::min(ceiling, source.size())) {
        const auto next = source.find_first_not_of(" \t", end);
        if (next == std::string::npos || (source[next] != '\n' && source[next] != '\r')) {
            break;
        }
        end = next;
        skipBreak();
    }
    if (end == source.size()) {
        // Last block: drop the blank lines before it instead, but keep the previous line's break.
        while (begin > floor && (source[begin - 1] == '\n' || source[begin - 1] == '\r')) {
            --begin;
        }
        if (begin > 0) {
            begin += source[begin] == '\r' ? 2 : 1;
        }
    }
    source.erase(begin, end - begin);
    return end - begin;
}
const Block &findBlock(const State &state, const std::string &id)
{
    const auto block = std::ranges::find(state.blocks, id, &Block::id);
    if (block == state.blocks.end()) {
        fail("Unknown block: " + id);
    }
    return *block;
}
std::string replaceExtensionText(const State &state, const Block &block, std::string_view text)
{
    if (!block.extension) {
        fail("This block has no editable extension payload");
    }
    const auto &extension = *block.extension;
    if (extension.text(state.source) == text) {
        return state.source;
    }
    const std::string_view eol = state.source.at(extension.begin - 2) == '\r' ? "\r\n" : "\n";
    std::string body;
    while (!text.empty()) {
        const auto character = text.front();
        text.remove_prefix(1);
        if (character == '\r') {
            if (!text.starts_with('\n')) {
                fail("Use LF or CRLF in an extension payload");
            }
        }
        else if (character == '\n') {
            body += eol;
        }
        else {
            body += character;
        }
    }
    if (!body.empty()) {
        body += eol;
    }
    auto source = state.source;
    source.replace(extension.begin, extension.end - extension.begin, body);
    return source;
}
std::string applyBlockEdit(const State &state, const Edit &edit)
{
    if (edit.documentId != state.documentId) {
        throw std::runtime_error("Document ID mismatch");
    }
    const auto *value = std::get_if<std::string>(&edit.value);
    if (!value || !validUtf8(*value) || value->size() > 65536) {
        throw std::runtime_error("Block command requires UTF-8 text within 64 KiB");
    }
    if (edit.operation == "block.extensionText") {
        return replaceExtensionText(state, findBlock(state, edit.targetId), *value);
    }
    const auto eol = state.source.find("\r\n") != std::string::npos ? std::string("\r\n") : std::string("\n");
    // shortcut: block text uses the document's first line break style; mixed files get normalised text.
    auto text = *value;
    for (std::size_t at = 0; eol == "\r\n" && (at = text.find('\n', at)) != std::string::npos; at += 2) {
        if (at == 0 || text[at - 1] != '\r') {
            text.insert(at, 1, '\r');
        }
    }
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    auto source = state.source;
    if (edit.operation == "block.insertAfter") {
        // An empty text adds an empty paragraph, which needs a block above it.
        if (text.find_first_not_of(" \t\r\n") == std::string::npos && (!text.empty() || edit.targetId.empty())) {
            throw std::runtime_error("A new block needs text");
        }
        const auto *anchor = edit.targetId.empty() ? nullptr : &findBlock(state, edit.targetId);
        if (anchor && anchor->type == "check" && std::regex_search(text, checkItem)) {
            // A checklist item joins its list without a blank line, so the list stays tight.
            source.insert(anchor->tail, eol + text);
            return source;
        }
        insertBlock(source, anchor ? anchor->tail : source.size(), text, eol);
        return source;
    }
    const auto &block = findBlock(state, edit.targetId);
    if (edit.operation == "block.text") {
        source.replace(block.begin, block.end - block.begin, text);
        return source;
    }
    if (edit.operation == "block.remove") {
        removeBlock(source, state.blocks, block);
        return source;
    }
    throw std::runtime_error("Unknown operation: " + edit.operation);
}
// A move is an operation on two known block identities, not on input text.
struct BlockMove
{
    const Block &block;
    const Block &anchor;
    bool after;
};

BlockMove resolveMove(const State &state, const Edit &edit)
{
    if (edit.documentId != state.documentId) {
        fail("Document ID mismatch");
    }
    const auto *anchorId = std::get_if<std::string>(&edit.value);
    if (!anchorId) {
        fail("A block move requires a destination block");
    }
    const auto source = std::ranges::find(state.blocks, edit.targetId, &Block::id);
    const auto anchor = std::ranges::find(state.blocks, *anchorId, &Block::id);
    if (source == state.blocks.end() || anchor == state.blocks.end() || source == anchor) {
        fail("A block move requires distinct, known blocks");
    }
    if (source->type == "task") {
        fail("Move a task with task commands");
    }
    return {*source, *anchor, source < anchor};
}

std::string writeMove(const State &state, const BlockMove &move)
{
    const std::string eol = state.source.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    auto source = state.source;
    const auto chunk = source.substr(move.block.begin, move.block.tail - move.block.begin);
    const auto removed = removeBlock(source, state.blocks, move.block);
    if (move.after) {
        insertBlock(source, move.anchor.tail - removed, chunk, eol);
    }
    else {
        source.insert(move.anchor.begin, chunk + eol + eol);
    }
    return source;
}
std::string applyBlockEdits(const State &state, const std::vector<Edit> &edits, const std::optional<Removal> &removal)
{
    if (edits.size() == 1 && !removal) {
        const auto &edit = edits.front();
        return edit.operation == "block.move" ? writeMove(state, resolveMove(state, edit))
                                              : applyBlockEdit(state, edit);
    }
    // Text and remove commands on distinct blocks form one step, so one undo restores a
    // multi-block selection edit (for example a delete that merges two blocks).
    if (!std::ranges::all_of(edits, [](const Edit &edit) {
            return edit.operation == "block.remove" || edit.operation == "block.text";
        })) {
        fail("Send one block command at a time");
    }
    std::vector<std::pair<std::size_t, const Edit *>> rows;
    for (const auto &edit : edits) {
        const auto it = std::ranges::find(state.blocks, edit.targetId, &Block::id);
        if (it == state.blocks.end()) {
            fail("Unknown block: " + edit.targetId);
        }
        rows.emplace_back(static_cast<std::size_t>(it - state.blocks.begin()), &edit);
    }
    std::ranges::sort(rows, std::greater{}, &std::pair<std::size_t, const Edit *>::first);
    if (std::ranges::adjacent_find(rows, {}, &std::pair<std::size_t, const Edit *>::first) != rows.end()) {
        fail("A block is changed twice");
    }
    // Each command only touches its own block; going from the end keeps earlier offsets valid.
    auto current = state;
    bool pending = removal.has_value();
    const auto writeRemoval = [&] {
        current.source.replace(removal->begin, removal->end - removal->begin, removal->text);
        pending = false;
    };
    for (const auto &[row, edit] : rows) {
        if (pending && state.blocks[row].begin < removal->begin) {
            writeRemoval();
        }
        current.source = applyBlockEdit(current, *edit);
    }
    if (pending) {
        writeRemoval();
    }
    return current.source;
}
bool isBlockEdit(const Edit &edit)
{
    return edit.operation.starts_with("block.");
}
// Views the document shows, as sorted type and text; `edits` may change the views they name.
std::vector<std::pair<std::string, std::string>> shownViews(const State &state, const std::vector<ViewBlockSpec> &views,
                                                            const std::vector<Edit> &edits)
{
    std::vector<std::pair<std::string, std::string>> result;
    for (const auto &block : state.blocks) {
        const bool named = std::ranges::any_of(edits, [&](const Edit &edit) {
            return isBlockEdit(edit) && edit.operation != "block.move" && edit.targetId == block.id;
        });
        if (!named && std::ranges::find(views, block.type, &ViewBlockSpec::type) != views.end()) {
            result.emplace_back(block.type, state.source.substr(block.begin, block.tail - block.begin));
        }
    }
    std::ranges::sort(result);
    return result;
}
} // namespace
Removal Plugin::removeHeadings(const State &, const std::vector<std::string> &) const
{
    throw std::runtime_error("This block cannot be removed");
}
// The only way a command changes a document: write, parse once, then check the result.
State MarkdownCodec::apply(const State &state, const std::vector<Edit> &edits) const
{
    const auto plugin = state.model ? registry_.get(state.type) : nullptr;
    // A removed task heading takes the plugin's data for that task with it, in the same step.
    std::vector<std::string> headings;
    for (const auto &edit : edits) {
        const auto block = std::ranges::find(state.blocks, edit.targetId, &Block::id);
        if (edit.operation == "block.remove" && block != state.blocks.end() && block->type == "task") {
            headings.push_back(block->taskId);
        }
    }
    std::optional<Removal> removal;
    if (plugin && !headings.empty()) {
        removal = plugin->removeHeadings(state, headings);
    }
    auto next = !edits.empty() && isBlockEdit(edits.front())
                    ? Rewrite{applyBlockEdits(state, edits, removal), removal ? removal->check : nullptr}
                    : registry_.get(state.type)->rewrite(state, edits);
    auto candidate = parse(std::move(next.source));
    if (edits.size() == 1 && edits.front().operation == "block.extensionText") {
        // A premature closing fence cannot escape the registered block.
        const auto &before = findBlock(state, edits.front().targetId);
        const auto &original = before.extension.value();
        const auto after = std::ranges::find(candidate.blocks, before.begin, &Block::begin);
        if (after == candidate.blocks.end() || !after->extension || after->extension->type != original.type ||
            candidate.source.size() - after->end != state.source.size() - before.end) {
            fail("The new payload must keep a valid " + original.type + " block");
        }
    }
    if (plugin) {
        if (candidate.type != state.type || candidate.documentId != state.documentId ||
            candidate.blockId != state.blockId) {
            fail("The change would break the plan of this document");
        }
        // A changed heading or an open code fence can also hide a view that the command did not name.
        const auto views = plugin->viewBlocks();
        if (!std::ranges::includes(shownViews(candidate, views, {}), shownViews(state, views, edits))) {
            fail("The change would hide a plan view or move it into a task section");
        }
    }
    if (next.check) {
        next.check(candidate);
    }
    return candidate;
}
} // namespace foluma
