#pragma once

#include <foluma/markdown.hpp>

namespace foluma::example
{
inline FencedBlockSpec milestoneBlock()
{
    return {
        .type = "foluma-milestone",
        .accepts =
            [](std::string_view text) {
                const auto separator = text.find('\n');
                if (separator == text.npos) {
                    return false;
                }
                auto status = text.substr(0, separator);
                if (status.ends_with('\r')) {
                    status.remove_suffix(1);
                }
                const auto title = text.substr(separator + 1);
                return (status == "pending" || status == "done") && title.size() <= 160 &&
                       title.find_first_not_of(" \t") != title.npos && title.find_first_of("\r\n") == title.npos;
            },
    };
}
} // namespace foluma::example
