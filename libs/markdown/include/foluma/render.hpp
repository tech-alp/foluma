#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace foluma
{
struct RenderedMarkdown
{
    std::string html;
    std::vector<std::string> linkTargets;
    bool omittedImages = false;
};
// Read-only projection. Internal link tokens require a host intent handler.
RenderedMarkdown renderMarkdown(std::string_view source);
} // namespace foluma
