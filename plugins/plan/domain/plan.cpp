#include <algorithm>
#include <foluma/plan.hpp>
#include <map>
#include <nlohmann/json-schema.hpp>
#include <nlohmann/json.hpp>
#include <plan_schema.hpp>
#include <queue>
#include <set>

namespace foluma
{
State PlanPlugin::decode(const Input &input) const
{
    const auto json = nlohmann::json::parse(input.metadata);
    static const nlohmann::json_schema::json_validator validator(nlohmann::json::parse(planSchema));
    validator.validate(json);
    if (!json["schemaVersion"].is_number_integer()) {
        throw std::runtime_error("schemaVersion must be an integer token");
    }
    auto p = std::make_shared<PlanModel>();
    p->title = json["title"].get<std::string>();
    p->metadata = input.metadata;
    p->bodyBegin = input.bodyBegin;
    p->bodyEnd = input.bodyEnd;
    std::set<std::string> stageIds;
    if (json.contains("stages")) {
        for (const auto &item : json["stages"]) {
            Stage stage{item["id"], item["title"]};
            if (!stageIds.insert(stage.id).second) {
                throw std::runtime_error("Duplicate stage ID: " + stage.id);
            }
            p->stages.push_back(std::move(stage));
        }
    }
    std::map<std::string, Task> tasks;
    for (const auto &item : json["tasks"]) {
        Task task;
        task.id = item["id"];
        task.status = item["status"];
        task.note = item["note"];
        task.reviewed = item["reviewed"];
        if (item.contains("stage")) {
            task.stage = item["stage"];
            if (!stageIds.contains(task.stage)) {
                throw std::runtime_error("Unknown stage: " + task.stage);
            }
        }
        if (item.contains("dependsOn")) {
            task.dependsOn = item["dependsOn"].get<std::vector<std::string>>();
        }
        std::set<std::string> subtaskIds;
        if (item.contains("subtasks")) {
            for (const auto &sub : item["subtasks"]) {
                Subtask value{sub["id"], sub["title"], sub["done"]};
                if (!subtaskIds.insert(value.id).second) {
                    throw std::runtime_error("Duplicate subtask ID: " + value.id);
                }
                task.subtasks.push_back(std::move(value));
            }
        }
        if (task.note.size() > 65536) {
            throw std::runtime_error("Note exceeds 64 KiB");
        }
        if (!tasks.emplace(task.id, task).second) {
            throw std::runtime_error("Duplicate task ID: " + task.id);
        }
    }
    if (tasks.size() != input.sections.size()) {
        throw std::runtime_error("Task metadata and sections do not match");
    }
    for (const auto &section : input.sections) {
        auto it = tasks.find(section.id);
        if (it == tasks.end()) {
            throw std::runtime_error("Missing task metadata: " + section.id);
        }
        auto task = it->second;
        task.title = section.title;
        task.description = section.description;
        task.headingBegin = section.headingBegin;
        task.descriptionBegin = section.begin;
        task.descriptionEnd = section.end;
        p->tasks.push_back(std::move(task));
    }
    layoutPlan(*p);
    return {input.source, json["documentId"], json["blockId"], type(), p, {}};
}
namespace
{
void requireStatus(const std::string &status)
{
    if (status != "todo" && status != "doing" && status != "done") {
        throw std::runtime_error("Invalid task status");
    }
}
std::string metadataText(const nlohmann::ordered_json &metadata, const std::string &eol)
{
    std::string text;
    for (const char ch : metadata.dump(2)) {
        if (ch == '\n') {
            text += eol;
        }
        else {
            text += ch;
        }
    }
    return text + eol;
}
std::function<void(const State &)> expectOrder(const std::vector<const Task *> &tasks)
{
    return [tasks](const State &after) {
        if (!std::ranges::equal(plan(after).tasks, tasks, {}, &Task::id, &Task::id)) {
            throw std::runtime_error("The change would alter other tasks");
        }
    };
}
Rewrite updateTasks(const State &state, const std::vector<Edit> &edits)
{
    const auto &p = plan(state);
    auto metadata = nlohmann::ordered_json::parse(p.metadata);
    const auto original = metadata;
    std::map<std::string, std::string> titles;
    std::map<std::string, std::string> descriptions;
    for (const auto &edit : edits) {
        if (edit.documentId != state.documentId) {
            throw std::runtime_error("Document ID mismatch");
        }
        auto &tasks = metadata["tasks"];
        auto item = std::find_if(tasks.begin(), tasks.end(), [&](const auto &t) { return t["id"] == edit.targetId; });
        if (item == tasks.end()) {
            throw std::runtime_error("Unknown task: " + edit.targetId);
        }
        if (edit.operation == "renameTask") {
            const auto *title = std::get_if<std::string>(&edit.value);
            if (!title || title->empty() || title->size() > 640 || !validUtf8(*title) ||
                title->find_first_of("\r\n") != std::string::npos) {
                throw std::runtime_error("Invalid task title");
            }
            titles[edit.targetId] = *title;
        }
        else if (edit.operation == "description") {
            const auto *value = std::get_if<std::string>(&edit.value);
            if (!value || !validUtf8(*value) || value->size() > 65536 || (!value->empty() && value->back() != '\n')) {
                throw std::runtime_error("Description requires UTF-8 text ending in newline, within 64 KiB");
            }
            descriptions[edit.targetId] = *value;
        }
        else if (edit.operation == "reviewed") {
            const auto *value = std::get_if<bool>(&edit.value);
            if (!value) {
                throw std::runtime_error("reviewed requires boolean");
            }
            (*item)["reviewed"] = *value;
        }
        else if (edit.operation == "subtask") {
            const auto *value = std::get_if<bool>(&edit.value);
            if (!value || !item->contains("subtasks")) {
                throw std::runtime_error("subtask command requires an existing subtask and boolean");
            }
            const auto &id = edit.argument;
            auto &subtasks = (*item)["subtasks"];
            auto sub = std::find_if(subtasks.begin(), subtasks.end(), [&](const auto &s) { return s["id"] == id; });
            if (sub == subtasks.end()) {
                throw std::runtime_error("Unknown subtask: " + id);
            }
            (*sub)["done"] = *value;
        }
        else if (edit.operation == "addDependency" || edit.operation == "removeDependency") {
            const auto *dependency = std::get_if<std::string>(&edit.value);
            if (!dependency || !validUtf8(*dependency) || dependency->empty()) {
                throw std::runtime_error("Dependency requires a task ID");
            }
            if (*dependency == edit.targetId) {
                throw std::runtime_error("A task cannot depend on itself");
            }
            if (std::none_of(tasks.begin(), tasks.end(), [&](const auto &t) { return t["id"] == *dependency; })) {
                throw std::runtime_error("Unknown dependency: " + *dependency);
            }
            auto dependencies = item->contains("dependsOn") ? (*item)["dependsOn"] : nlohmann::ordered_json::array();
            auto existing = std::find(dependencies.begin(), dependencies.end(), *dependency);
            if (edit.operation == "addDependency" && existing == dependencies.end()) {
                dependencies.push_back(*dependency);
                (*item)["dependsOn"] = dependencies;
            }
            else if (edit.operation == "removeDependency" && existing != dependencies.end()) {
                dependencies.erase(existing);
                (*item)["dependsOn"] = dependencies;
            }
            // Codec reparses the candidate through layoutPlan's DAG validation before Session commits it.
        }
        else if (edit.operation == "status" || edit.operation == "note") {
            const auto *value = std::get_if<std::string>(&edit.value);
            if (!value || !validUtf8(*value)) {
                throw std::runtime_error("Command requires valid UTF-8 text");
            }
            (*item)[edit.operation] = *value;
        }
        else {
            throw std::runtime_error("Unknown operation: " + edit.operation);
        }
    }
    if (metadata == original && titles.empty() && descriptions.empty()) {
        return {state.source};
    }
    nlohmann::ordered_json canonical;
    for (const char *field : {"schemaVersion", "documentId", "blockId", "type", "title"}) {
        canonical[field] = metadata[field];
    }
    if (metadata.contains("stages")) {
        canonical["stages"] = metadata["stages"];
    }
    canonical["tasks"] = nlohmann::ordered_json::array();
    for (const auto &item : metadata["tasks"]) {
        nlohmann::ordered_json task;
        for (const char *field : {"id", "status", "note", "reviewed"}) {
            task[field] = item[field];
        }
        for (const char *field : {"stage", "dependsOn", "subtasks"}) {
            if (item.contains(field)) {
                task[field] = item[field];
            }
        }
        canonical["tasks"].push_back(std::move(task));
    }
    struct Patch
    {
        std::size_t begin, end;
        std::string text;
    };
    std::vector<Patch> patches;
    if (metadata != original) {
        patches.push_back({p.bodyBegin, p.bodyEnd, canonical.dump(2) + "\n"});
    }
    for (const auto &task : p.tasks) {
        if (auto found = titles.find(task.id); found != titles.end()) {
            auto begin = state.source.find('#', task.headingBegin);
            begin = state.source.find_first_of(" \t", begin);
            begin = task.title.empty() ? state.source.find_first_of("\r\n", begin)
                                       : state.source.find_first_not_of(" \t", begin);
            if (begin == std::string::npos || state.source.compare(begin, task.title.size(), task.title) != 0) {
                throw std::runtime_error("Task heading does not match its title");
            }
            // Do not touch heading markers or the following task ID.
            patches.push_back({begin, begin + task.title.size(), found->second});
        }
        if (auto found = descriptions.find(task.id); found != descriptions.end()) {
            auto text = found->second;
            // A valid empty EOF section may have an unterminated marker line. Its
            // separator belongs to the marker, not to the proposed description.
            if (!text.empty() && task.descriptionBegin == state.source.size() && state.source.back() != '\n') {
                const auto previousNewline = state.source.rfind('\n');
                const auto eol = previousNewline != std::string::npos && previousNewline > 0 &&
                                         state.source[previousNewline - 1] == '\r'
                                     ? "\r\n"
                                     : "\n";
                text.insert(0, eol);
            }
            patches.push_back({task.descriptionBegin, task.descriptionEnd, std::move(text)});
        }
    }
    std::sort(patches.begin(), patches.end(), [](const auto &a, const auto &b) { return a.begin > b.begin; });
    auto source = state.source;
    for (const auto &patch : patches) {
        source.replace(patch.begin, patch.end - patch.begin, patch.text);
    }
    if (titles.empty() && descriptions.empty()) {
        return {std::move(source)};
    }
    // Card text must never change task structure.
    return {std::move(source), [&p, titles, descriptions](const State &after) {
                const auto &updated = plan(after).tasks;
                if (updated.size() != p.tasks.size()) {
                    throw std::runtime_error("Description cannot change document or task identity");
                }
                for (std::size_t i = 0; i < p.tasks.size(); ++i) {
                    const auto &before = p.tasks[i];
                    const auto title = titles.find(before.id);
                    const auto text = descriptions.find(before.id);
                    if (updated[i].id != before.id ||
                        updated[i].title != (title == titles.end() ? before.title : title->second) ||
                        updated[i].description != (text == descriptions.end() ? before.description : text->second)) {
                        throw std::runtime_error("Description cannot change section structure");
                    }
                }
            }};
}
Rewrite placeTask(const State &state, const Edit &edit)
{
    const auto &p = plan(state);
    const auto *value = std::get_if<std::string>(&edit.value);
    if (!value || edit.documentId != state.documentId) {
        throw std::runtime_error("Invalid task placement");
    }
    const auto &status = *value;
    const auto &beforeId = edit.argument;
    requireStatus(status);
    const auto moving = std::ranges::find(p.tasks, edit.targetId, &Task::id);
    if (moving == p.tasks.end() || beforeId == edit.targetId) {
        throw std::runtime_error("Unknown task");
    }
    std::vector<const Task *> order;
    for (const auto &task : p.tasks) {
        if (&task != &*moving) {
            order.push_back(&task);
        }
    }
    auto insertion = order.end();
    if (!beforeId.empty()) {
        insertion = std::ranges::find(order, beforeId, &Task::id);
        if (insertion == order.end() || (*insertion)->status != status) {
            throw std::runtime_error("Unknown task placement");
        }
    }
    else {
        const auto last =
            std::find_if(order.rbegin(), order.rend(), [&](const Task *task) { return task->status == status; });
        insertion = last != order.rend() ? last.base() : order.begin() + (moving - p.tasks.begin());
    }
    // Dropping between the same visible neighbors must not move hidden tasks.
    const auto originalNext =
        std::find_if(std::next(moving), p.tasks.end(), [&](const Task &task) { return task.status == status; });
    if (status == moving->status && (originalNext == p.tasks.end() ? beforeId.empty() : originalNext->id == beforeId)) {
        return {state.source};
    }
    order.insert(insertion, &*moving);
    auto source = status == moving->status
                      ? state.source
                      : updateTasks(state, {{state.documentId, moving->id, "status", status}}).source;
    const auto candidate = planCodec()->parse(source);
    const auto &updated = plan(candidate);
    // Keep non-task Markdown at its existing positions. Replace only task sections.
    const auto eol = source.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    const auto written = source;
    for (std::size_t index = order.size(); index-- > 0;) {
        if (updated.tasks[index].id == order[index]->id) {
            continue;
        }
        const auto &slot = updated.tasks[index];
        const auto &task = *std::ranges::find(updated.tasks, order[index]->id, &Task::id);
        auto section = written.substr(task.headingBegin, task.descriptionEnd - task.headingBegin);
        if (slot.descriptionEnd < written.size() && !section.ends_with('\n')) {
            section += eol;
        }
        source.replace(slot.headingBegin, slot.descriptionEnd - slot.headingBegin, section);
    }
    return {std::move(source), expectOrder(order)};
}
Rewrite moveTask(const State &state, const Edit &edit)
{
    const auto &p = plan(state);
    const auto *target = std::get_if<std::string>(&edit.value);
    if (!target || edit.documentId != state.documentId) {
        throw std::runtime_error("Invalid task move");
    }
    const auto a = std::ranges::find(p.tasks, edit.targetId, &Task::id);
    const auto b = std::ranges::find(p.tasks, *target, &Task::id);
    if (a == p.tasks.end() || b == p.tasks.end() || a == b) {
        throw std::runtime_error("Invalid task move");
    }
    const auto first = std::min(a, b);
    const auto last = std::max(a, b);
    for (auto it = first; it != last; ++it) {
        if (it->descriptionEnd != (it + 1)->headingBegin) {
            throw std::runtime_error("Tasks separated by other document content cannot be moved");
        }
    }
    std::vector<const Task *> expected;
    for (const auto &task : p.tasks) {
        expected.push_back(&task);
    }
    const auto from = a - p.tasks.begin();
    const auto to = b - p.tasks.begin();
    if (from < to) {
        std::rotate(expected.begin() + from, expected.begin() + from + 1, expected.begin() + to + 1);
    }
    else {
        std::rotate(expected.begin() + to, expected.begin() + from, expected.begin() + from + 1);
    }
    std::string reordered;
    for (auto it = expected.begin() + (first - p.tasks.begin()); it != expected.begin() + (last - p.tasks.begin()) + 1;
         ++it) {
        reordered += state.source.substr((*it)->headingBegin, (*it)->descriptionEnd - (*it)->headingBegin);
        if (!reordered.ends_with('\n')) {
            reordered += state.source.find("\r\n") != std::string::npos ? "\r\n" : "\n";
        }
    }
    auto source = state.source;
    source.replace(first->headingBegin, last->descriptionEnd - first->headingBegin, reordered);
    return {std::move(source), expectOrder(expected)};
}
Rewrite addTask(const State &state, const Edit &edit)
{
    const auto &p = plan(state);
    const auto *title = std::get_if<std::string>(&edit.value);
    if (edit.documentId != state.documentId || !title || !validUtf8(*title) || title->empty() || title->size() > 640 ||
        title->find_first_of("\r\n") != std::string::npos || !edit.targetId.starts_with("task-") ||
        edit.targetId.size() > 64 ||
        edit.targetId.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos ||
        std::ranges::find(p.tasks, edit.targetId, &Task::id) != p.tasks.end()) {
        throw std::runtime_error("Invalid new task");
    }
    requireStatus(edit.argument);
    auto metadata = nlohmann::ordered_json::parse(p.metadata);
    metadata["tasks"].push_back({{"id", edit.targetId}, {"status", edit.argument}, {"note", ""}, {"reviewed", false}});
    const auto eol = state.source.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    auto source = state.source;
    source.replace(p.bodyBegin, p.bodyEnd - p.bodyBegin, metadataText(metadata, eol));
    // Task headings and metadata are written in the same edit.
    const auto section = "## " + *title + eol + "<!-- foluma-task:" + edit.targetId + " -->" + eol;
    if (!source.ends_with('\n') && !p.tasks.empty()) {
        const auto offset = source.size() - (state.source.size() - p.tasks.front().headingBegin);
        source.insert(offset, section + eol);
    }
    else {
        if (!source.ends_with('\n')) {
            source += eol;
        }
        source += section;
    }
    return {std::move(source), [&p, id = edit.targetId, title = *title](const State &after) {
                const auto &tasks = plan(after).tasks;
                const auto created = std::ranges::find(tasks, id, &Task::id);
                if (tasks.size() != p.tasks.size() + 1 || created == tasks.end() || created->title != title) {
                    throw std::runtime_error("Title cannot change document structure");
                }
            }};
}
// The plan data without these tasks; other tasks must not keep a dependency on them.
std::string metadataWithout(const State &state, const std::vector<std::string> &ids)
{
    auto metadata = nlohmann::ordered_json::parse(plan(state).metadata);
    const auto gone = [&](const nlohmann::ordered_json &id) {
        return std::ranges::find(ids, id.get<std::string>()) != ids.end();
    };
    auto &tasks = metadata["tasks"];
    tasks.erase(std::remove_if(tasks.begin(), tasks.end(), [&](const auto &task) { return gone(task["id"]); }),
                tasks.end());
    for (auto &task : tasks) {
        if (task.contains("dependsOn")) {
            auto &dependencies = task["dependsOn"];
            dependencies.erase(std::remove_if(dependencies.begin(), dependencies.end(), gone), dependencies.end());
        }
    }
    return metadataText(metadata, state.source.find("\r\n") != std::string::npos ? "\r\n" : "\n");
}
std::function<void(const State &)> expectWithout(const State &state, const std::vector<std::string> &ids)
{
    std::vector<const Task *> expected;
    for (const auto &task : plan(state).tasks) {
        if (std::ranges::find(ids, task.id) == ids.end()) {
            expected.push_back(&task);
        }
    }
    return expectOrder(expected);
}
Rewrite removeTask(const State &state, const Edit &edit)
{
    const auto &p = plan(state);
    const auto victim = std::ranges::find(p.tasks, edit.targetId, &Task::id);
    if (edit.documentId != state.documentId || victim == p.tasks.end()) {
        throw std::runtime_error("Unknown task: " + edit.targetId);
    }
    // Replace the later range first so the earlier offsets stay valid.
    auto source = state.source;
    const auto body = metadataWithout(state, {edit.targetId});
    const auto replaceBody = [&] { source.replace(p.bodyBegin, p.bodyEnd - p.bodyBegin, body); };
    const auto removeSection = [&] {
        source.erase(victim->headingBegin, victim->descriptionEnd - victim->headingBegin);
    };
    if (victim->headingBegin > p.bodyBegin) {
        removeSection();
        replaceBody();
    }
    else {
        replaceBody();
        removeSection();
    }
    return {std::move(source), expectWithout(state, {edit.targetId})};
}
} // namespace
Removal PlanPlugin::removeHeadings(const State &state, const std::vector<std::string> &ids) const
{
    const auto &p = plan(state);
    return {p.bodyBegin, p.bodyEnd, metadataWithout(state, ids), expectWithout(state, ids)};
}
Rewrite PlanPlugin::rewrite(const State &state, const std::vector<Edit> &edits) const
{
    if (edits.size() == 1) {
        const auto &edit = edits.front();
        if (edit.operation == "placeTask") {
            return placeTask(state, edit);
        }
        if (edit.operation == "moveTaskTo") {
            return moveTask(state, edit);
        }
        if (edit.operation == "addTask") {
            return addTask(state, edit);
        }
        if (edit.operation == "removeTask") {
            return removeTask(state, edit);
        }
    }
    return updateTasks(state, edits);
}
PlanLayout layoutPlan(const PlanModel &p)
{
    const auto count = p.tasks.size();
    std::map<std::string, std::size_t> indices;
    for (std::size_t i = 0; i < count; ++i) {
        if (!indices.emplace(p.tasks[i].id, i).second) {
            throw std::runtime_error("Duplicate task ID: " + p.tasks[i].id);
        }
    }
    std::vector<std::vector<std::size_t>> successors(count);
    std::vector<int> incoming(count), depth(count);
    for (std::size_t i = 0; i < count; ++i) {
        for (const auto &id : p.tasks[i].dependsOn) {
            const auto found = indices.find(id);
            if (found == indices.end()) {
                throw std::runtime_error("Unknown dependency: " + id);
            }
            if (found->second == i) {
                throw std::runtime_error("Self dependency: " + id);
            }
            successors[found->second].push_back(i);
            ++incoming[i];
        }
    }
    std::queue<std::size_t> ready;
    for (std::size_t i = 0; i < count; ++i) {
        if (!incoming[i]) {
            ready.push(i);
        }
    }
    std::size_t visited = 0;
    while (!ready.empty()) {
        const auto i = ready.front();
        ready.pop();
        ++visited;
        for (const auto next : successors[i]) {
            depth[next] = std::max(depth[next], depth[i] + 1);
            if (!--incoming[next]) {
                ready.push(next);
            }
        }
    }
    if (visited != count) {
        throw std::runtime_error("Dependency cycle");
    }
    PlanLayout result;
    if (!count) {
        return result;
    }
    const auto levels = *std::max_element(depth.begin(), depth.end()) + 1;
    std::vector<int> totals(levels), used(levels);
    for (const auto d : depth) {
        ++totals[d];
    }
    result.width = 64 + *std::max_element(totals.begin(), totals.end()) * 284 +
                   (*std::max_element(totals.begin(), totals.end()) - 1) * 56;
    result.height = 48 + levels * 126 + (levels - 1) * 44;
    for (std::size_t i = 0; i < count; ++i) {
        const auto d = depth[i];
        const auto rowWidth = totals[d] * 284 + (totals[d] - 1) * 56;
        result.nodes.push_back({(result.width - rowWidth) / 2 + used[d]++ * 340, 24.0 + d * 170, d});
    }
    return result;
}
std::vector<ViewBlockSpec> PlanPlugin::viewBlocks() const
{
    return {{"kanban", 1, "{{kanban source=\"main\"}}\n{{/kanban}}"},
            {"plan-map", 1, "{{plan-map source=\"main\"}}\n{{/plan-map}}"}};
}
bool PlanPlugin::acceptsViewSource(std::string_view source, const State &state, bool inTask) const
{
    return !inTask && source == state.blockId;
}
Registry builtInPlugins()
{
    Registry r;
    r.add(std::make_shared<PlanPlugin>());
    return r;
}
std::shared_ptr<const Codec> planCodec()
{
    return std::make_shared<MarkdownCodec>(builtInPlugins());
}
const PlanModel &plan(const State &state)
{
    if (!state.model) {
        throw std::runtime_error("No editable plan");
    }
    return dynamic_cast<const PlanModel &>(*state.model);
}
} // namespace foluma
