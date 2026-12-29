#include <algorithm>
#include <foluma/templates.hpp>
#include <stdexcept>

namespace foluma
{
namespace
{
constexpr TemplateSpec builtins[] = {
#include "templates.inc"
};
} // namespace
std::span<const TemplateSpec> templates()
{
    return builtins;
}
const TemplateSpec *findTemplate(std::string_view id)
{
    const auto found = std::ranges::find(builtins, id, &TemplateSpec::id);
    return found == std::end(builtins) ? nullptr : found;
}
std::string startTemplate(const TemplateSpec &entry, std::string_view documentId)
{
    constexpr std::string_view placeholder = "__FOLUMA_DOCUMENT_ID__";
    const auto pos = entry.starter.find(placeholder);
    if (pos == std::string_view::npos ||
        entry.starter.find(placeholder, pos + placeholder.size()) != std::string_view::npos) {
        throw std::invalid_argument("Foluma template must contain one document identity placeholder");
    }
    if (documentId.empty() || documentId.size() > 64 || !std::ranges::all_of(documentId, [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        })) {
        throw std::invalid_argument("Invalid Foluma document identity");
    }
    auto source = std::string(entry.starter);
    source.replace(pos, placeholder.size(), documentId);
    return source;
}
} // namespace foluma
