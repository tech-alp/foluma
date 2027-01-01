#include "markdown_ast.hpp"
#include <algorithm>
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
// The line under an image or a question belongs to the editor. Any other comment stays visible.
bool isEditorMarker(std::string_view html)
{
    while (!html.empty() && (html.back() == '\n' || html.back() == '\r' || html.back() == ' ' || html.back() == '\t')) {
        html.remove_suffix(1);
    }
    html.remove_prefix(std::min(html.find_first_not_of(" \t"), html.size()));
    return (html.starts_with("<!-- foluma-image:") || html.starts_with("<!-- foluma-question:")) &&
           html.find("-->") == html.size() - 3;
}
void appendPlain(cmark_node *node, std::string &out, unsigned depth = 0)
{
    if (depth > 128) {
        return;
    }
    if (const auto value = cmark_node_get_literal(node)) {
        out += value;
    }
    for (auto child = cmark_node_first_child(node); child; child = cmark_node_next(child)) {
        appendPlain(child, out, depth + 1);
    }
}
MarkdownTable readTable(cmark_node *node)
{
    MarkdownTable table;
    const auto columns = cmark_gfm_extensions_get_table_columns(node);
    if (const auto align = cmark_gfm_extensions_get_table_alignments(node)) {
        table.alignments.assign(reinterpret_cast<const char *>(align), columns);
    }
    for (auto row = cmark_node_first_child(node); row; row = cmark_node_next(row)) {
        auto &values = table.rows.emplace_back(columns);
        std::size_t column = 0;
        for (auto cell = cmark_node_first_child(row); cell && column < columns; cell = cmark_node_next(cell)) {
            appendPlain(cell, values[column++]);
        }
    }
    return table;
}
void appendProse(cmark_node *node, std::string &out, unsigned depth = 0)
{
    if (depth > 128) {
        return;
    }
    switch (cmark_node_get_type(node)) {
    case CMARK_NODE_TEXT:
        if (const char *text = cmark_node_get_literal(node)) {
            out += text;
        }
        return;
    case CMARK_NODE_HTML_BLOCK:
    case CMARK_NODE_CODE_BLOCK:
    case CMARK_NODE_CODE:
        out += ' ';
        return;
    case CMARK_NODE_SOFTBREAK:
    case CMARK_NODE_LINEBREAK:
        out += '\n';
        return;
    default:
        break;
    }
    for (auto child = cmark_node_first_child(node); child; child = cmark_node_next(child)) {
        appendProse(child, out, depth + 1);
    }
    if ((cmark_node_get_type(node) & CMARK_NODE_TYPE_MASK) == CMARK_NODE_TYPE_BLOCK) {
        out += '\n';
    }
}
void render(cmark_node *node, RenderedMarkdown &result, unsigned depth, bool preserveLineSpacing)
{
    if (depth > 128) {
        result.html += "[…]";
        return;
    }
    auto children = [&] {
        for (auto child = cmark_node_first_child(node); child; child = cmark_node_next(child)) {
            render(child, result, depth + 1, preserveLineSpacing);
        }
    };
    auto pair = [&](const std::string &open, const std::string &close) {
        result.html += open;
        children();
        result.html += close;
    };
    if (std::string_view(cmark_node_get_type_string(node)) == "tasklist") {
        pair(cmark_gfm_extensions_get_tasklist_item_checked(node) ? "<li>☑ " : "<li>☐ ", "</li>");
        return;
    }
    switch (cmark_node_get_type(node)) {
    case CMARK_NODE_DOCUMENT: {
        int previousEnd = 0;
        for (auto child = cmark_node_first_child(node); child; child = cmark_node_next(child)) {
            const auto firstLine = cmark_node_get_start_line(child);
            if (preserveLineSpacing && previousEnd > 0 && firstLine > previousEnd + 1) {
                result.html += "<p>";
                for (auto line = previousEnd + 1; line < firstLine - 1; ++line) {
                    result.html += "&nbsp;<br/>";
                }
                result.html += "&nbsp;</p>";
            }
            render(child, result, depth + 1, preserveLineSpacing);
            // cmark ends a one-line comment on the line before it.
            previousEnd = std::max(firstLine, cmark_node_get_end_line(child));
        }
        break;
    }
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
        result.html += preserveLineSpacing ? "<br/>" : "\n";
        break;
    case CMARK_NODE_LINEBREAK:
        result.html += "<br/>";
        break;
    case CMARK_NODE_CODE:
        result.html += "<code>" + literal(node) + "</code>";
        break;
    case CMARK_NODE_CODE_BLOCK: {
        auto code = literal(node);
        // The line end before the closing fence would show as an empty last line.
        if (code.ends_with('\n')) {
            code.pop_back();
        }
        result.html += "<table width=\"100%\" cellpadding=\"10\" cellspacing=\"0\"><tr><td><pre><code>" + code +
                       "</code></pre></td></tr></table>";
        break;
    }
    case CMARK_NODE_HTML_INLINE:
        result.html += literal(node);
        break;
    case CMARK_NODE_HTML_BLOCK:
        if (const auto value = cmark_node_get_literal(node); !value || !isEditorMarker(value)) {
            result.html += "<pre>" + literal(node) + "</pre>";
        }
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
        pair("<em>", "</em>");
        break;
    default: {
        const std::string_view type(cmark_node_get_type_string(node));
        if (type == "table") {
            pair("<table>", "</table>");
        }
        else if (type == "strikethrough") {
            pair("<s>", "</s>");
        }
        else if (type == "table_header" || type == "table_row") {
            pair("<tr>", "</tr>");
        }
        else if (type == "table_cell") {
            if (cmark_gfm_extensions_get_table_row_is_header(cmark_node_parent(node))) {
                pair("<th>", "</th>");
            }
            else {
                pair("<td>", "</td>");
            }
        }
        else {
            children();
        }
        break;
    }
    }
}
} // namespace
RenderedMarkdown renderMarkdown(std::string_view source, bool preserveLineSpacing)
{
    RenderedMarkdown result;
    if (source.size() > 2 * 1024 * 1024) {
        result.html = "<p>Markdown preview exceeds 2 MiB.</p>";
        return result;
    }
    const auto ast = parseMarkdownAst(source, true);
    if (ast) {
        if (auto block = cmark_node_first_child(ast.get()); block && !cmark_node_next(block)) {
            if (std::string_view(cmark_node_get_type_string(block)) == "table") {
                result.table = readTable(block);
            }
            else if (cmark_node_get_type(block) == CMARK_NODE_CODE_BLOCK) {
                const auto literalText = cmark_node_get_literal(block);
                const auto info = cmark_node_get_fence_info(block);
                result.code = MarkdownCode{literalText ? literalText : "", info ? info : ""};
            }
        }
        render(ast.get(), result, 0, preserveLineSpacing);
    }
    return result;
}
std::optional<std::string> attachmentTarget(std::string_view source)
{
    if (source.size() > 4096) {
        return std::nullopt;
    }
    if (const auto ast = parseMarkdownAst(source)) {
        if (auto paragraph = cmark_node_first_child(ast.get()); paragraph && !cmark_node_next(paragraph)) {
            if (auto link = attachmentLink(paragraph)) {
                if (const auto target = cmark_node_get_url(link)) {
                    return std::string(target);
                }
            }
        }
    }
    return std::nullopt;
}
std::string markdownProse(std::string_view source)
{
    std::string prose;
    if (const auto ast = parseMarkdownAst(source, true)) {
        appendProse(ast.get(), prose);
    }
    return prose;
}
} // namespace foluma
