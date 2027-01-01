#pragma once

#include <foluma/block_document.hpp>
#include <foluma/markdown.hpp>

namespace foluma::milestone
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
inline BlockValidators milestoneValidators()
{
    return {{"foluma-milestone", [](const nlohmann::json &properties) {
                 if (!properties.contains("title") || !properties.at("title").is_string() ||
                     !properties.contains("done") || !properties.at("done").is_boolean()) {
                     return false;
                 }
                 const auto &title = properties.at("title").get_ref<const std::string &>();
                 return title.size() <= 160 && title.find_first_not_of(" \t") != std::string::npos &&
                        title.find_first_of("\r\n") == std::string::npos;
             }}};
}
} // namespace foluma::milestone
