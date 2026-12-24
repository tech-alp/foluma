#pragma once

#include <foluma/markdown.hpp>

namespace foluma
{
struct FlowLink
{
    std::string to, label;
};
struct FlowStep
{
    // `text` is the section without its samples.
    std::string id, title, text, by, gives;
    std::vector<FlowLink> next;
    // Sample data from the code blocks marked `in` and `out`; `language` is without the mark.
    std::optional<MarkdownCode> in, out;
    // Set when the user placed the step; Foluma lays out the others.
    std::optional<SectionPosition> position;
};
// Steps in the order of their sections in the document.
struct FlowModel final : Model
{
    std::string title;
    std::vector<FlowStep> steps;
};
constexpr int flowStepWidth = 196, flowStepHeight = 56;
// Where every step goes on the map. Steps without a position fill free places in rows that turn
// at each end, so the first link of a step usually leads to its neighbour. Rows have `columns` places, or
// three as soon as the user placed a step: such a map has one shape at every width.
std::vector<SectionPosition> layoutFlow(const FlowModel &, int columns = 3);
class FlowPlugin final : public Plugin
{
public:
    std::string type() const override { return "foluma.flow"; }
    SectionMarker sectionMarker() const override { return {"step", true}; }
    std::vector<ViewBlockSpec> viewBlocks() const override;
    bool acceptsViewSource(std::string_view source, const State &, bool inSection) const override;
    State decode(const Input &) const override;
    Rewrite rewrite(const State &, const std::vector<Edit> &) const override;
};
const FlowModel &flow(const State &);
} // namespace foluma
