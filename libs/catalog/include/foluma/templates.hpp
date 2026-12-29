#pragma once

#include <span>
#include <string>
#include <string_view>

namespace foluma
{
struct TemplateSpec
{
    std::string_view id, title, documentType;
    unsigned version;
    std::string_view starter, guide;
};
std::span<const TemplateSpec> templates();
const TemplateSpec *findTemplate(std::string_view id);
std::string startTemplate(const TemplateSpec &, std::string_view documentId);
} // namespace foluma
