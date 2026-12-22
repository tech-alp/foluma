#include "plan_model.hpp"
#include <QPointer>
#include <QRegularExpression>
#include <QUuid>
#include <algorithm>

namespace foluma::quick
{
PlanListModel::PlanListModel(std::shared_ptr<Session> session, QObject *parent) :
    QAbstractListModel(parent), session_(std::move(session))
{
    if (!session_) {
        throw std::invalid_argument("PlanListModel requires a Session");
    }
    taskCount_ = editable() ? static_cast<int>(plan(session_->state()).tasks.size()) : 0;
    for (auto [proxy, status] : {std::pair{&todo_, "todo"}, std::pair{&doing_, "doing"}, std::pair{&done_, "done"}}) {
        proxy->setSourceModel(this);
        proxy->setFilterRole(Status);
        proxy->setFilterFixedString(status);
        proxy->setDynamicSortFilter(true);
    }
    observer_ = session_->subscribe([this] {
        QPointer<PlanListModel> guard(this);
        blocks_.sync();
        if (!guard) {
            return;
        }
        const auto nextCount = editable() ? static_cast<int>(plan(session_->state()).tasks.size()) : 0;
        if (nextCount != taskCount_) {
            beginResetModel();
            taskCount_ = nextCount;
            endResetModel();
        }
        else if (rowCount() > 0) {
            emit dataChanged(index(0), index(rowCount() - 1));
        }
        if (guard) {
            emit sessionChanged();
        }
    });
}
PlanListModel::~PlanListModel()
{
    session_->unsubscribe(observer_);
}
int PlanListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : taskCount_;
}
QVariant PlanListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount() || !editable()) {
        return {};
    }
    const auto &tasks = plan(session_->state()).tasks;
    const auto row = static_cast<std::size_t>(index.row());
    // Block-model notifications can query this model before its row count is reset.
    if (row >= tasks.size()) {
        return {};
    }
    const auto &task = tasks[row];
    switch (role) {
    case Id:
        return QString::fromUtf8(task.id);
    case Title:
        return QString::fromUtf8(task.title);
    case Description:
        return QString::fromUtf8(task.description);
    case Status:
        return QString::fromUtf8(task.status);
    case Note:
        return QString::fromUtf8(task.note);
    case Reviewed:
        return task.reviewed;
    default:
        return {};
    }
}
QHash<int, QByteArray> PlanListModel::roleNames() const
{
    return {{Id, "taskId"},     {Title, "title"}, {Description, "description"},
            {Status, "status"}, {Note, "note"},   {Reviewed, "reviewed"}};
}
QVariantMap PlanListModel::task(const QString &id) const
{
    for (int i = 0; i < rowCount(); ++i) {
        if (data(index(i), Id).toString() == id) {
            auto idx = index(i);
            auto note = data(idx, Note);
            auto draft = drafts_.find(id);
            QVariantMap result{{"id", id},
                               {"title", data(idx, Title)},
                               {"description", data(idx, Description)},
                               {"status", data(idx, Status)},
                               {"note", note},
                               {"reviewed", data(idx, Reviewed)},
                               {"draftNote", draft == drafts_.end() ? note : QVariant(draft->second)}};
            const auto &details = plan(session_->state()).tasks[static_cast<std::size_t>(i)];
            QVariantList subtasks, predecessors, successors;
            int completed = 0;
            for (const auto &sub : details.subtasks) {
                subtasks.push_back(QVariantMap{{"id", QString::fromStdString(sub.id)},
                                               {"title", QString::fromStdString(sub.title)},
                                               {"done", sub.done}});
                completed += sub.done;
            }
            int number = 0;
            for (const auto &other : plan(session_->state()).tasks) {
                ++number;
                QVariantMap link{{"number", number},
                                 {"id", QString::fromStdString(other.id)},
                                 {"title", QString::fromStdString(other.title)},
                                 {"status", QString::fromStdString(other.status)}};
                if (std::find(details.dependsOn.begin(), details.dependsOn.end(), other.id) !=
                    details.dependsOn.end()) {
                    predecessors.push_back(link);
                }
                if (std::find(other.dependsOn.begin(), other.dependsOn.end(), details.id) != other.dependsOn.end()) {
                    successors.push_back(link);
                }
            }
            result["stageId"] = QString::fromStdString(details.stage);
            result["number"] = i + 1;
            result["subtasks"] = subtasks;
            result["completedSubtasks"] = completed;
            result["predecessors"] = predecessors;
            result["successors"] = successors;
            return result;
        }
    }
    return {};
}
QVariantMap PlanListModel::graph() const
{
    QVariantList nodes, edges, stages;
    if (!editable()) {
        return {{"nodes", nodes}, {"edges", edges}, {"stages", stages}, {"width", 0},
                {"height", 0},    {"completed", 0}, {"total", 0}};
    }
    const auto &p = plan(session_->state());
    const auto layout = layoutPlan(p);
    std::map<std::string, std::size_t> indices;
    for (std::size_t i = 0; i < p.tasks.size(); ++i) {
        indices[p.tasks[i].id] = i;
    }
    int completed = 0;
    for (std::size_t i = 0; i < p.tasks.size(); ++i) {
        const auto &t = p.tasks[i];
        const auto &position = layout.nodes[i];
        int blocked = 0;
        for (const auto &dependency : t.dependsOn) {
            const auto from = indices.at(dependency);
            blocked += p.tasks[from].status != "done";
            edges.push_back(QVariantMap{{"from", QString::fromStdString(dependency)},
                                        {"to", QString::fromStdString(t.id)},
                                        {"x1", layout.nodes[from].x + 142},
                                        {"y1", layout.nodes[from].y + 126},
                                        {"x2", position.x + 142},
                                        {"y2", position.y},
                                        {"done", p.tasks[from].status == "done" && t.status == "done"}});
        }
        completed += t.status == "done";
        nodes.push_back(QVariantMap{{"id", QString::fromStdString(t.id)},
                                    {"title", QString::fromStdString(t.title)},
                                    {"description", QString::fromStdString(t.description).trimmed()},
                                    {"status", QString::fromStdString(t.status)},
                                    {"stageId", QString::fromStdString(t.stage)},
                                    {"number", static_cast<int>(i + 1)},
                                    {"x", position.x},
                                    {"y", position.y},
                                    {"depth", position.depth},
                                    {"blocked", blocked}});
    }
    auto addStage = [&](const std::string &id, const QString &title) {
        int total = 0, done = 0;
        for (const auto &t : p.tasks) {
            if (t.stage == id) {
                ++total;
                done += t.status == "done";
            }
        }
        stages.push_back(
            QVariantMap{{"id", QString::fromStdString(id)}, {"title", title}, {"total", total}, {"completed", done}});
    };
    for (const auto &s : p.stages) {
        addStage(s.id, QString::fromStdString(s.title));
    }
    if (p.stages.empty() ||
        std::any_of(p.tasks.begin(), p.tasks.end(), [](const Task &t) { return t.stage.empty(); })) {
        addStage("", p.stages.empty() ? tr("Tüm görevler") : tr("Atanmamış"));
    }
    return {{"title", QString::fromStdString(p.title)},
            {"nodes", nodes},
            {"edges", edges},
            {"stages", stages},
            {"width", layout.width},
            {"height", layout.height},
            {"completed", completed},
            {"total", static_cast<int>(p.tasks.size())}};
}
bool PlanListModel::setDependency(const QString &from, const QString &to, bool connected, qulonglong expected)
{
    return submit({{session_->state().documentId, to.toStdString(), connected ? "addDependency" : "removeDependency",
                    from.toStdString()}},
                  expected);
}
bool PlanListModel::setSubtask(const QString &id, const QString &subtaskId, bool done, qulonglong expected)
{
    return submit({{session_->state().documentId, id.toStdString(), "subtask:" + subtaskId.toStdString(), done}},
                  expected);
}
QString PlanListModel::firstId() const
{
    return rowCount() ? data(index(0), Id).toString() : QString{};
}
QString PlanListModel::idAt(int row) const
{
    return row >= 0 && row < rowCount() ? data(index(row), Id).toString() : QString{};
}
int PlanListModel::indexOfTask(const QString &id) const
{
    for (int row = 0; row < rowCount(); ++row) {
        if (idAt(row) == id) {
            return row;
        }
    }
    return -1;
}

int PlanListModel::statusIndexOfTask(const QString &id, const QString &status) const
{
    if (!editable() || (status != "todo" && status != "doing" && status != "done")) {
        return -1;
    }
    int position = 0;
    const auto targetId = id.toStdString();
    const auto targetStatus = status.toStdString();
    for (const auto &task : plan(session_->state()).tasks) {
        if (task.id == targetId) {
            return position;
        }
        if (task.status == targetStatus) {
            ++position;
        }
    }
    return -1;
}

bool PlanListModel::submit(const std::vector<Edit> &edits, qulonglong expected)
{
    // Synchronous observers may delete the model and its Session owner.
    const auto session = session_;
    QPointer<PlanListModel> guard(this);
    const auto result = session->execute(edits, expected);
    if (guard && !result) {
        emit errorOccurred(QString::fromStdString(result.error));
    }
    return static_cast<bool>(result);
}
bool PlanListModel::addTask(const QString &title, const QString &status, qulonglong expected)
{
    const auto id = "task-" + QUuid::createUuid().toString(QUuid::Id128).toStdString();
    return submit(
        {{session_->state().documentId, id, "addTask:" + status.toStdString(), title.simplified().toStdString()}},
        expected);
}
bool PlanListModel::placeKanbanTask(const QString &id, const QString &status, const QString &beforeId,
                                    qulonglong expected)
{
    return submit(
        {{session_->state().documentId, id.toStdString(), "placeKanbanTask", (status + u':' + beforeId).toStdString()}},
        expected);
}
bool PlanListModel::setStatus(const QString &id, const QString &value, qulonglong expected)
{
    return submit({{session_->state().documentId, id.toStdString(), "status", value.toUtf8().toStdString()}}, expected);
}
namespace
{
struct TaskBody
{
    QString prefix, content, suffix;
};

TaskBody separateTaskBody(QString body)
{
    static const QRegularExpression leading(QStringLiteral(R"(\A(?:[ \t]*\n)*)"));
    static const QRegularExpression trailing(QStringLiteral(R"((?:\n[ \t]*)*\z)"));
    body.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    const auto prefixEnd = leading.match(body).capturedEnd();
    const auto suffixBegin = trailing.match(body, prefixEnd).capturedStart();
    return {body.left(prefixEnd), body.mid(prefixEnd, suffixBegin - prefixEnd), body.mid(suffixBegin)};
}
} // namespace

QString PlanListModel::kanbanTaskDraft(const QString &id) const
{
    const auto current = task(id);
    const auto title = current["title"].toString();
    const auto body = separateTaskBody(current["description"].toString());
    return body.content.isEmpty() ? title : title + u'\n' + body.content;
}

bool PlanListModel::commitKanbanTaskDraft(const QString &id, const QString &draft, qulonglong expected)
{
    const auto current = task(id);
    if (expected != session_->revision() || current.empty()) {
        return false;
    }
    const auto lineBreak = draft.indexOf(u'\n');
    const auto title = (lineBreak < 0 ? draft : draft.left(lineBreak)).trimmed();
    if (title.isEmpty()) {
        return false;
    }
    const auto content = lineBreak < 0 ? QString{} : draft.mid(lineBreak + 1);
    const auto original = current["description"].toString();
    const auto body = separateTaskBody(original);
    const auto documentId = session_->state().documentId;
    const auto taskId = id.toStdString();
    std::vector<Edit> edits;
    if (title != current["title"].toString()) {
        edits.push_back({documentId, taskId, "renameTask", title.toStdString()});
    }
    if (content != body.content) {
        auto description = content.isEmpty() ? QString{} : body.prefix + content + body.suffix;
        if (!description.isEmpty() && !description.endsWith(u'\n')) {
            description += u'\n';
        }
        if (original.contains(QStringLiteral("\r\n")) ||
            (original.isEmpty() && session_->state().source.contains("\r\n"))) {
            description.replace(u'\n', QStringLiteral("\r\n"));
        }
        edits.push_back({documentId, taskId, "description", description.toStdString()});
    }
    return edits.empty() || submit(edits, expected);
}
bool PlanListModel::removeTask(const QString &id, qulonglong expected)
{
    return submit({{session_->state().documentId, id.toStdString(), "removeTask", std::string()}}, expected);
}
bool PlanListModel::moveTask(const QString &id, const QString &neighbour, qulonglong expected)
{
    return submit({{session_->state().documentId, id.toStdString(), "moveTaskTo", neighbour.toStdString()}}, expected);
}
bool PlanListModel::setDescription(const QString &id, QString description, qulonglong expected)
{
    if (!description.isEmpty() && !description.endsWith(u'\n')) {
        description += u'\n';
    }
    return submit({{session_->state().documentId, id.toStdString(), "description", description.toStdString()}},
                  expected);
}
bool PlanListModel::setReviewed(const QString &id, bool value, qulonglong expected)
{
    return submit({{session_->state().documentId, id.toStdString(), "reviewed", value}}, expected);
}
void PlanListModel::setNoteDraft(const QString &id, const QString &value)
{
    auto existing = task(id);
    if (existing.empty()) {
        return;
    }
    auto it = drafts_.find(id);
    if (value == existing["note"].toString()) {
        if (it == drafts_.end()) {
            return;
        }
        drafts_.erase(it);
    }
    else {
        if (it != drafts_.end() && it->second == value) {
            return;
        }
        drafts_[id] = value;
    }
    ++draftRevision_;
    emit draftsChanged();
}
bool PlanListModel::applyNote(const QString &id, qulonglong expected)
{
    auto it = drafts_.find(id);
    if (it == drafts_.end()) {
        return true;
    }
    QPointer<PlanListModel> guard(this);
    if (!submit({{session_->state().documentId, id.toStdString(), "note", it->second.toUtf8().toStdString()}},
                expected)) {
        return false;
    }
    if (!guard) {
        return true;
    }
    drafts_.erase(id);
    ++draftRevision_;
    emit draftsChanged();
    return true;
}
bool PlanListModel::applyAllNotes()
{
    if (drafts_.empty()) {
        return true;
    }
    std::vector<Edit> edits;
    for (const auto &[id, note] : drafts_) {
        edits.push_back({session_->state().documentId, id.toStdString(), "note", note.toUtf8().toStdString()});
    }
    QPointer<PlanListModel> guard(this);
    if (!submit(edits, revision())) {
        return false;
    }
    if (!guard) {
        return true;
    }
    drafts_.clear();
    ++draftRevision_;
    emit draftsChanged();
    return true;
}
bool PlanListModel::undo()
{
    if (hasDrafts()) {
        emit errorOccurred("Önce not taslağını uygulayın; metin alanındaki geri alma yereldir.");
        return false;
    }
    const auto session = session_;
    QPointer<PlanListModel> guard(this);
    const auto result = session->undo(session->revision());
    if (guard && !result) {
        emit errorOccurred(QString::fromStdString(result.error));
    }
    return static_cast<bool>(result);
}
bool PlanListModel::redo()
{
    if (hasDrafts()) {
        emit errorOccurred("Önce not taslağını uygulayın.");
        return false;
    }
    const auto session = session_;
    QPointer<PlanListModel> guard(this);
    const auto result = session->redo(session->revision());
    if (guard && !result) {
        emit errorOccurred(QString::fromStdString(result.error));
    }
    return static_cast<bool>(result);
}
} // namespace foluma::quick
