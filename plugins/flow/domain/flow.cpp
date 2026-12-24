#include <algorithm>
#include <cstdlib>
#include <flow_schema.hpp>
#include <foluma/flow.hpp>
#include <map>
#include <nlohmann/json-schema.hpp>
#include <nlohmann/json.hpp>
#include <set>

namespace foluma
{
namespace
{
// Splits the section into the step's text and its samples.
void readSection(FlowStep &step, const std::string &section)
{
    std::size_t from = 0;
    for (auto &[code, begin, end] : fencedCode(section)) {
        const auto split = code.language.find_last_of(" \t");
        const auto mark = split == std::string::npos ? std::string{} : code.language.substr(split + 1);
        if (mark != "in" && mark != "out") {
            continue;
        }
        auto &sample = mark == "in" ? step.in : step.out;
        if (sample) {
            throw std::runtime_error("Step " + step.id + " has more than one '" + mark + "' sample");
        }
        code.language.erase(code.language.find_last_not_of(" \t", split) + 1);
        sample = std::move(code);
        step.text += section.substr(from, begin - from);
        from = end;
    }
    step.text += section.substr(from);
    step.text.erase(0, step.text.find_first_not_of("\r\n"));
    step.text.erase(step.text.find_last_not_of(" \t\r\n") + 1);
}
} // namespace
State FlowPlugin::decode(const Input &input) const
{
    const auto json = nlohmann::json::parse(input.metadata);
    static const nlohmann::json_schema::json_validator validator(nlohmann::json::parse(flowSchema));
    validator.validate(json);
    if (!json["schemaVersion"].is_number_integer()) {
        throw std::runtime_error("schemaVersion must be an integer token");
    }
    auto model = std::make_shared<FlowModel>();
    model->title = json["title"];
    std::map<std::string, FlowStep> steps;
    for (const auto &item : json["steps"]) {
        FlowStep step;
        step.id = item["id"];
        step.by = item["by"];
        step.gives = item["gives"];
        std::set<std::string> targets;
        for (const auto &link : item.value("next", nlohmann::json::array())) {
            step.next.push_back({link["to"], link.value("label", "")});
            if (!targets.insert(step.next.back().to).second) {
                throw std::runtime_error("Duplicate link: " + step.id + " to " + step.next.back().to);
            }
        }
        const auto id = step.id;
        if (!steps.emplace(id, std::move(step)).second) {
            throw std::runtime_error("Duplicate step ID: " + id);
        }
    }
    for (const auto &[id, step] : steps) {
        for (const auto &link : step.next) {
            if (!steps.contains(link.to)) {
                throw std::runtime_error("Unknown step: " + link.to);
            }
        }
    }
    for (const auto &section : input.sections) {
        const auto it = steps.find(section.id);
        if (it == steps.end()) {
            throw std::runtime_error("Missing step metadata: " + section.id);
        }
        auto step = std::move(it->second);
        steps.erase(it);
        step.title = section.title;
        step.position = section.position;
        readSection(step, section.description);
        model->steps.push_back(std::move(step));
    }
    if (!steps.empty()) {
        throw std::runtime_error("Missing step section: " + steps.begin()->first);
    }
    return {input.source, json["documentId"], json["blockId"], type(), model, {}};
}
std::vector<SectionPosition> layoutFlow(const FlowModel &model, int columns)
{
    constexpr int stepX = flowStepWidth + 56, stepY = flowStepHeight + 96;
    std::vector<SectionPosition> result(model.steps.size()), taken;
    for (std::size_t i = 0; i < model.steps.size(); ++i) {
        if (model.steps[i].position) {
            taken.push_back(result[i] = *model.steps[i].position);
        }
    }
    columns = taken.empty() ? std::max(1, columns) : 3;
    int slot = 0;
    for (std::size_t i = 0; i < model.steps.size(); ++i) {
        if (model.steps[i].position) {
            continue;
        }
        const auto free = [&] {
            const int row = slot / columns, column = slot % columns;
            result[i] = {24 + (row % 2 ? columns - 1 - column : column) * stepX, 36 + row * stepY};
            return std::ranges::none_of(taken, [&](const SectionPosition &other) {
                return std::abs(other.x - result[i].x) < flowStepWidth + 24 &&
                       std::abs(other.y - result[i].y) < flowStepHeight + 24;
            });
        };
        while (!free()) {
            ++slot;
        }
        ++slot;
    }
    return result;
}
Rewrite FlowPlugin::rewrite(const State &, const std::vector<Edit> &) const
{
    // shortcut: a flow has block edits only, add step commands with the flow map.
    throw std::runtime_error("Flow steps can only be edited as text");
}
std::vector<ViewBlockSpec> FlowPlugin::viewBlocks() const
{
    return {{"flow", 1, "{{flow source=\"main\"}}\n{{/flow}}"}};
}
bool FlowPlugin::acceptsViewSource(std::string_view source, const State &state, bool inSection) const
{
    return !inSection && source == state.blockId;
}
const FlowModel &flow(const State &state)
{
    if (!state.model) {
        throw std::runtime_error("No editable flow");
    }
    return dynamic_cast<const FlowModel &>(*state.model);
}
} // namespace foluma
