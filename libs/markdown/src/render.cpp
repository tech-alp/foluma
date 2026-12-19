#include <cmark-gfm.h>
#include <foluma/render.hpp>
#include <memory>

namespace foluma
{
namespace
{
std::string escaped(std::string_view value)
{
    std::string out;
    for (char ch : value) {
        switch (ch) {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '"':
            out += "&quot;";
            break;
        default:
            out += ch;
        }
    }
    return out;
}
std::string literal(cmark_node *node)
{
    const auto value = cmark_node_get_literal(node);
    return value ? escaped(value) : std::string{};
}
void render(cmark_node *node, RenderedMarkdown &result, unsigned depth)
{
    if (depth > 128) {
        result.html += "[…]";
        return;
    }
    auto children = [&] {
        for (auto child = cmark_node_first_child(node); child; child = cmark_node_next(child)) {
            render(child, result, depth + 1);
        }
    };
    auto pair = [&](const std::string &open, const std::string &close) {
        result.html += open;
        children();
        result.html += close;
    };
    switch (cmark_node_get_type(node)) {
    case CMARK_NODE_DOCUMENT:
        children();
        break;
    case CMARK_NODE_BLOCK_QUOTE:
        pair("<blockquote>", "</blockquote>");
        break;
    case CMARK_NODE_LIST:
        if (cmark_node_get_list_type(node) == CMARK_ORDERED_LIST) {
            pair("<ol start=\"" + std::to_string(cmark_node_get_list_start(node)) + "\">", "</ol>");
        }
        else {
            pair("<ul>", "</ul>");
        }
        break;
    case CMARK_NODE_ITEM:
        pair("<li>", "</li>");
        break;
    case CMARK_NODE_PARAGRAPH:
        pair("<p>", "</p>");
        break;
    case CMARK_NODE_HEADING: {
        const auto level = std::to_string(cmark_node_get_heading_level(node));
        pair("<h" + level + ">", "</h" + level + ">");
        break;
    }
    case CMARK_NODE_THEMATIC_BREAK:
        result.html += "<hr/>";
        break;
    case CMARK_NODE_TEXT:
        result.html += literal(node);
        break;
    case CMARK_NODE_SOFTBREAK:
        result.html += '\n';
        break;
    case CMARK_NODE_LINEBREAK:
        result.html += "<br/>";
        break;
    case CMARK_NODE_CODE:
        result.html += "<code>" + literal(node) + "</code>";
        break;
    case CMARK_NODE_CODE_BLOCK:
        result.html += "<table width=\"100%\" cellpadding=\"10\" cellspacing=\"0\"><tr><td><pre><code>" +
                       literal(node) + "</code></pre></td></tr></table>";
        break;
    case CMARK_NODE_HTML_INLINE:
        result.html += literal(node);
        break;
    case CMARK_NODE_HTML_BLOCK:
        result.html += "<pre>" + literal(node) + "</pre>";
        break;
    case CMARK_NODE_EMPH:
        pair("<em>", "</em>");
        break;
    case CMARK_NODE_STRONG:
        pair("<strong>", "</strong>");
        break;
    case CMARK_NODE_LINK: {
        const auto index = result.linkTargets.size();
        const auto url = cmark_node_get_url(node);
        result.linkTargets.emplace_back(url ? url : "");
        pair("<a href=\"foluma-link:" + std::to_string(index) + "\">", "</a>");
        break;
    }
    case CMARK_NODE_IMAGE:
        result.omittedImages = true;
        pair("[", "]");
        break;
    default:
        children();
        break;
    }
}
} // namespace
RenderedMarkdown renderMarkdown(std::string_view source)
{
    RenderedMarkdown result;
    if (source.size() > 2 * 1024 * 1024) {
        result.html = "<p>Markdown preview exceeds 2 MiB.</p>";
        return result;
    }
    std::unique_ptr<cmark_node, decltype(&cmark_node_free)> ast(
        cmark_parse_document(source.data(), source.size(), CMARK_OPT_VALIDATE_UTF8), cmark_node_free);
    if (ast) {
        render(ast.get(), result, 0);
    }
    return result;
}
} // namespace foluma
