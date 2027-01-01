#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace foluma
{
struct MarkdownTable
{
    std::vector<std::vector<std::string>> rows;
    std::string alignments;
};
struct MarkdownCode
{
    std::string text, language;
};
struct RenderedMarkdown
{
    std::string html;
    std::vector<std::string> linkTargets;
    bool omittedImages = false;
    // Only populated when the input contains exactly one top-level block of that kind.
    std::optional<MarkdownTable> table;
    std::optional<MarkdownCode> code;
};
// Read-only projection. Internal link tokens require a host intent handler.
RenderedMarkdown renderMarkdown(std::string_view source, bool preserveLineSpacing = false);
// A standalone Markdown link explicitly marked as an attachment. No file access.
std::optional<std::string> attachmentTarget(std::string_view source);
// Visible prose only, without code, HTML syntax, or link destinations. Not a source map.
std::string markdownProse(std::string_view source);
} // namespace foluma
