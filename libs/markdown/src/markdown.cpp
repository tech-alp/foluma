#include <cmark-gfm.h>
#include <foluma/markdown.hpp>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <string_view>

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
};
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
std::shared_ptr<const Plugin> Registry::get(const std::string &type) const
{
    auto it = plugins_.find(type);
    if (it == plugins_.end()) {
        fail("Unsupported block type: " + type);
    }
    return it->second;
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
    std::unique_ptr<cmark_node, decltype(&cmark_node_free)> root(
        cmark_parse_document(source.data(), source.size(), CMARK_OPT_DEFAULT), cmark_node_free);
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
        fail("Plain Markdown: no Foluma block");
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
    std::vector<cmark_node *> headings;
    for (auto n = cmark_node_first_child(root.get()); n; n = cmark_node_next(n)) {
        if (cmark_node_get_type(n) == CMARK_NODE_HEADING && cmark_node_get_heading_level(n) <= 2) {
            headings.push_back(n);
        }
    }
    const std::regex heading(R"(^ {0,3}##[ \t]+(.*)$)");
    const std::regex marker(R"(^[ \t]*<!-- foluma-task:([A-Za-z0-9_-]{1,64}) -->[ \t]*$)");
    std::set<std::string> ids;
    for (std::size_t i = 0; i < headings.size(); ++i) {
        auto node = headings[i];
        int line = cmark_node_get_start_line(node);
        if (cmark_node_get_heading_level(node) != 2) {
            continue;
        }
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
            if (raw.find("foluma-task:") != std::string::npos) {
                fail("Malformed task marker");
            }
            continue;
        }
        const auto id = marked[1].str();
        if (!ids.insert(id).second) {
            fail("Duplicate task section: " + id);
        }
        auto begin =
            static_cast<std::size_t>(line + 2) > owned.offsets.size() ? input.source.size() : owned.offset(line + 2);
        auto end =
            i + 1 < headings.size() ? owned.offset(cmark_node_get_start_line(headings[i + 1])) : input.source.size();
        auto metadataStart = owned.offset(first);
        if (metadataStart >= begin && metadataStart < end) {
            fail("Foluma metadata cannot be inside a task description");
        }
        auto headingText = std::regex_replace(title[1].str(), std::regex(R"([ \t]+#+[ \t]*$)"), "");
        input.sections.push_back(
            {id, headingText, input.source.substr(begin, end - begin), begin, end, owned.offset(line)});
    }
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
    return registry_.get(json["type"].get<std::string>())->decode(input);
}
State MarkdownCodec::apply(const State &state, const std::vector<Edit> &edits) const
{
    return parse(registry_.get(state.type)->rewrite(state, edits));
}
} // namespace foluma
