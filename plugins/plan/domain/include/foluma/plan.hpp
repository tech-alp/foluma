#pragma once

#include <foluma/markdown.hpp>

namespace foluma
{
struct Stage
{
    std::string id, title;
};
struct Subtask
{
    std::string id, title;
    bool done = false;
};
struct Task
{
    std::string id, title, description, status, note;
    bool reviewed = false;
    std::string stage;
    std::vector<std::string> dependsOn;
    std::vector<Subtask> subtasks;
    std::size_t descriptionBegin = 0, descriptionEnd = 0, headingBegin = 0;
};
struct PlanModel final : Model
{
    std::string title, metadata;
    std::size_t bodyBegin = 0, bodyEnd = 0;
    std::vector<Task> tasks;
    std::vector<Stage> stages;
};
struct PlanNodePlacement
{
    double x = 0, y = 0;
    int depth = 0;
};
struct PlanLayout
{
    std::vector<PlanNodePlacement> nodes;
    double width = 0, height = 0;
};
PlanLayout layoutPlan(const PlanModel &);
class PlanPlugin final : public Plugin
{
public:
    std::string type() const override { return "foluma.plan"; }
    std::vector<ViewBlockSpec> viewBlocks() const override;
    bool acceptsViewSource(std::string_view source, const State &, bool inTask) const override;
    State decode(const Input &) const override;
    Rewrite rewrite(const State &, const std::vector<Edit> &) const override;
    Removal removeHeadings(const State &, const std::vector<std::string> &ids) const override;
};
Registry builtInPlugins();
std::shared_ptr<const Codec> planCodec();
const PlanModel &plan(const State &);
} // namespace foluma
