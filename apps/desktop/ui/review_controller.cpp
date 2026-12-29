#include "review_controller.hpp"
#include "agent_bridge.hpp"
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace foluma::desktop
{
namespace
{
class ExampleReviewProvider final : public ReviewProvider
{
public:
    std::string proposeDescription(const ReviewRequest &request) const override
    {
        // Deliberately independent of the free-text comment: this is a fixed demonstration.
        const auto eol = request.beforeDescription.find("\r\n") == std::string::npos ? "\n" : "\r\n";
        return request.beforeDescription + eol +
               "Example acceptance criterion (PoC): The result is checked locally and its proof is added to the task "
               "note." +
               eol + eol;
    }
};
QString statusName(ReviewStatus status)
{
    switch (status) {
    case ReviewStatus::Pending:
        return QStringLiteral("pending");
    case ReviewStatus::Accepted:
        return QStringLiteral("accepted");
    case ReviewStatus::Rejected:
        return QStringLiteral("rejected");
    case ReviewStatus::Stale:
        return QStringLiteral("stale");
    }
    return {};
}
} // namespace
ReviewController::ReviewController(QObject *parent) : QObject(parent) {}
ReviewController::~ReviewController() = default;
bool ReviewController::hasDrafts() const
{
    return !drafts_.empty() || !conversationDraft_.isEmpty() || std::ranges::any_of(messages_, &Message::queued);
}

QString ReviewController::agentEndpoint() const
{
    return bridge_ ? bridge_->endpoint() : QString{};
}
bool ReviewController::agentReady() const
{
    return bridge_ && bridge_->ready();
}
bool ReviewController::agentBusy() const
{
    return bridge_ && bridge_->busy();
}
bool ReviewController::copyAgentConnection()
{
    if (!model_ || !startAgentBridge()) {
        return failConversation(tr("Could not start the local agent connection."));
    }
    const QDir appDir(QCoreApplication::applicationDirPath());
#ifdef Q_OS_WIN
    const auto name = QStringLiteral("foluma.exe");
#else
    const auto name = QStringLiteral("foluma");
#endif
    auto cli = QStandardPaths::findExecutable(name, {appDir.absolutePath()});
    if (cli.isEmpty()) {
        cli = QStandardPaths::findExecutable(name);
    }
    if (cli.isEmpty()) {
        const QStringList buildLayouts{QStringLiteral("../../tools/foluma"),
                                       QStringLiteral("../../../../../tools/foluma")};
        for (const auto &folder : buildLayouts) {
            cli = QStandardPaths::findExecutable(name, {appDir.absoluteFilePath(folder)});
            if (!cli.isEmpty()) {
                break;
            }
        }
    }
    if (cli.isEmpty()) {
        cli = name;
    }
    // Commands name the CLI; a plain separate path works with any shell.
    const auto instruction =
        tr("Connect to my local Foluma review session. Use this CLI executable (resolve it on PATH if only a name is "
           "shown): %1\n"
           "Run the CLI with arguments: poll %2\n"
           "When a request arrives, read its notes and editable Markdown blocks. Send JSON on stdin to the CLI with "
           "arguments: reply %2\n"
           "Echo the original planId, sessionId and requestId, and either a message string or an edits array of "
           "blockId and full replacement "
           "Markdown. Preserve task markers. Propose edits only; never write the plan file yourself. Poll again after "
           "replying, until I stop or the session closes.")
            .arg(QDir::cleanPath(cli), agentEndpoint());
    QGuiApplication::clipboard()->setText(
        instruction + QStringLiteral("\n") +
        tr("For mixed text, status and placement in protocol v1, see the Foluma review skill's ChangeSet example. "
           "Read outcomes with: events %1 --after 0. Approval and saving are separate events.")
            .arg(agentEndpoint()));
    conversationError_.clear();
    emit draftsChanged();
    return true;
}
bool ReviewController::startAgentBridge()
{
    if (bridge_) {
        return true;
    }
    auto bridge = std::make_unique<agent::AgentBridge>(
        [this](const QJsonObject &reply, QString &why) { return receiveAgentReply(reply, why); },
        [this] { emit agentConnectionChanged(); });
    if (!bridge->listen()) {
        return false;
    }
    bridge_ = std::move(bridge);
    emit agentConnectionChanged();
    return true;
}
void ReviewController::recordEvent(const QString &event, const RequestIdentity &identity, std::uint64_t revision)
{
    if (!bridge_ || !model_) {
        return;
    }
    bridge_->recordEvent({{"event", event},
                          {"planId", identity.planId},
                          {"sessionId", identity.sessionId},
                          {"requestId", identity.requestId},
                          {"documentId", QString::fromStdString(model_->session()->state().documentId)},
                          {"revision", QString::number(revision)}});
}
void ReviewController::finishProposal(const QString &id, ReviewStatus status)
{
    const auto found = agentProposals_.find(id);
    if (found == agentProposals_.end() || found->second.status != ReviewStatus::Pending) {
        return;
    }
    auto &proposal = found->second;
    proposal.status = status;
    if (status == ReviewStatus::Accepted) {
        proposal.revision = model_->revision();
        recordEvent("proposal.approved", proposal.identity, proposal.revision);
    }
    else {
        recordEvent(status == ReviewStatus::Rejected ? "proposal.rejected" : "proposal.stale", proposal.identity,
                    proposal.revision);
    }
}
void ReviewController::documentSaved(std::uint64_t revision)
{
    for (auto &[id, proposal] : agentProposals_) {
        if (proposal.status == ReviewStatus::Accepted && proposal.revision == revision && !proposal.saved) {
            proposal.saved = true;
            recordEvent("document.saved", proposal.identity, revision);
        }
    }
}
void ReviewController::invalidateAgentRequests()
{
    if (agentRequests_.empty()) {
        return;
    }
    for (auto &message : messages_) {
        if (agentRequests_.contains(message.agentRequestId)) {
            message.stale = true;
        }
    }
    for (const auto &[id, request] : agentRequests_) {
        recordEvent("proposal.stale", request.identity, request.legacy.revision);
    }
    agentRequests_.clear();
    bridge_->reset();
}
bool ReviewController::RequestIdentity::matches(const QJsonObject &reply) const
{
    // Old clients only send requestId. It is globally unique and already bound
    // to this bridge; any supplied routing fields must agree with that binding.
    const bool scoped = reply.contains("planId") || reply.contains("sessionId");
    return reply.value("requestId").toString() == requestId &&
           (!scoped ||
            (reply.value("planId").toString() == planId && reply.value("sessionId").toString() == sessionId));
}
bool ReviewController::receiveAgentReply(const QJsonObject &reply, QString &why)
{
    const auto id = reply.value("requestId").toString();
    const auto request = agentRequests_.find(id);
    if (request == agentRequests_.end()) {
        why = tr("Unknown or expired review request");
        return false;
    }
    const auto &identity = request->second.identity;
    if (identity.planId != planId_ || identity.sessionId != sessionId_ || !identity.matches(reply)) {
        why = tr("Reply belongs to a different plan or agent session");
        return false;
    }
    const auto text = reply.value("message").toString();
    const auto replacement = reply.value("replacement");
    const auto edits = reply.value("edits");
    const auto changeset = reply.value("changeSet");
    const bool mixed = !changeset.isUndefined();
    const bool hasBatch = mixed || !edits.isUndefined();
    QString proposalId;
    if (reply.contains("message") &&
        (!reply.value("message").isString() || text.trimmed().isEmpty() || !text.isValidUtf16() ||
         text.contains(QChar::Null) || text.toUtf8().size() > 16384)) {
        why = tr("Agent message must be 1–16384 UTF-8 bytes");
        return false;
    }
    if ((!replacement.isUndefined() && (!replacement.isString() || hasBatch)) || (mixed && !edits.isUndefined()) ||
        (replacement.isUndefined() && !hasBatch && text.isEmpty())) {
        why = tr("Reply requires a message or one edit format");
        return false;
    }
    if (hasBatch) {
        const auto payload = changeset.toObject();
        const auto entries = mixed ? payload.value("operations").toArray() : edits.toArray();
        if (mixed && (reply.value("protocolVersion") != 1 || payload.value("version") != 1)) {
            why = tr("Unsupported ChangeSet version");
            return false;
        }
        if (entries.isEmpty() || entries.size() > 100) {
            why = tr("Send 1–100 changes");
            return false;
        }
        const auto session = model_->session();
        const auto revision = request->second.legacy.revision;
        if (session->revision() != revision) {
            why = tr("The document changed; request a new suggestion");
            return false;
        }
        BatchProposal batch{identity, revision, {}, {}};
        QSet<QString> seen;
        bool domainOperationsStarted = false;
        const auto documentId = session->state().documentId;
        for (const auto &entry : entries) {
            const auto operation = entry.toObject();
            const auto kind = mixed ? operation.value("kind").toString() : QStringLiteral("text");
            if (kind == "text") {
                const auto blockId = operation.value("blockId").toString();
                const auto value = operation.value("markdown");
                const auto markdown = value.toString();
                const auto target = request->second.blocks.value(blockId).toMap();
                const auto key = "block:" + blockId;
                if (domainOperationsStarted || target.isEmpty() || seen.contains(key) || !value.isString() ||
                    markdown.trimmed().isEmpty() || !markdown.isValidUtf16() || markdown.contains(QChar::Null) ||
                    markdown.toUtf8().size() > 65536) {
                    why = tr("List distinct replacements for blocks in the request before task operations");
                    return false;
                }
                seen.insert(key);
                if (target.value("markdown").toString() != markdown) {
                    batch.changeset.replacements.push_back(
                        {documentId, blockId.toStdString(), "block.text", markdown.toUtf8().toStdString()});
                    batch.changes.push_back(
                        QVariantMap{{"blockId", blockId}, {"before", target.value("markdown")}, {"after", markdown}});
                }
                continue;
            }
            domainOperationsStarted = true;
            const auto taskId = operation.value("taskId").toString();
            const auto status = operation.value("status").toString();
            const auto key = kind + ':' + taskId;
            const auto task = model_->task(taskId);
            const bool place = kind == "place";
            const auto beforeId = operation.value("beforeTaskId");
            if ((!place && kind != "status") || task.isEmpty() || seen.contains(key) ||
                !request->second.taskTargets.contains(taskId) ||
                !QStringList{"todo", "doing", "done"}.contains(status) ||
                (place && (!beforeId.isString() ||
                           (!beforeId.toString().isEmpty() && model_->task(beforeId.toString()).isEmpty()))) ||
                (!place && !beforeId.isUndefined())) {
                why =
                    tr("A task operation must use an identified task from the request and a valid status or position");
                return false;
            }
            seen.insert(key);
            batch.changeset.operations.push_back({documentId, taskId.toStdString(), place ? "placeTask" : "status",
                                                  status.toStdString(), beforeId.toString().toStdString()});
            const auto target =
                beforeId.toString().isEmpty() ? QString{} : model_->task(beforeId.toString()).value("title").toString();
            batch.changes.push_back(
                QVariantMap{{"taskId", taskId},
                            {"label", place ? tr("Task placement") : tr("Task status")},
                            {"before", task.value("status")},
                            {"after", !place             ? status
                                      : target.isEmpty() ? tr("%1, end of column").arg(status)
                                                         : tr("%1, before %2").arg(status, target)}});
        }
        const auto preview = session->previewChangeSet(batch.changeset, revision);
        if (!preview || !preview.changed) {
            why = preview.error.empty() ? tr("The suggestion makes no changes") : QString::fromUtf8(preview.error);
            return false;
        }
        batchProposals_.emplace(id, std::move(batch));
        proposalId = id;
    }
    if (replacement.isString()) {
        if (request->second.legacy.taskId.empty()) {
            why = tr("This request has no single task to replace");
            return false;
        }
        const auto after = replacement.toString();
        if (!after.isValidUtf16() || after.contains(QChar::Null)) {
            why = tr("Invalid replacement text");
            return false;
        }
        const auto result = queue_->submit(request->second.legacy, after.toUtf8().toStdString());
        if (!result) {
            why = QString::fromUtf8(result.error);
            return false;
        }
        proposalId = QString::number(queue_->entries().back().request.id);
        for (auto &message : messages_) {
            if (message.agentRequestId == id && !message.anchor.value("taskId").toString().isEmpty()) {
                message.proposalIndex = queue_->entries().size() - 1;
                break;
            }
        }
    }
    for (auto &message : messages_) {
        if (message.agentRequestId == id) {
            message.agentRequestId.clear();
        }
    }
    if (!text.isEmpty() || hasBatch) {
        Message message{text.isEmpty() ? tr("Suggested document changes") : text, {}, std::nullopt};
        message.fromAgent = true;
        if (hasBatch) {
            message.batchId = id;
        }
        messages_.push_back(std::move(message));
    }
    if (!proposalId.isEmpty()) {
        agentProposals_.emplace(proposalId, AgentProposal{identity, request->second.legacy.revision});
        recordEvent("proposal.received", identity, request->second.legacy.revision);
    }
    else {
        recordEvent("feedback.answered", identity, request->second.legacy.revision);
    }
    agentRequests_.erase(request);
    notify();
    return true;
}
void ReviewController::reset(quick::PlanListModel *model, const QString &planId)
{
    disconnect(modelConnection_);
    model_ = model;
    planId_ = planId;
    sessionId_ = QUuid::createUuid().toString(QUuid::Id128);
    drafts_.clear();
    conversationDraft_.clear();
    conversationError_.clear();
    anchor_.clear();
    // A user paired an agent with the previous document, not with the next one.
    if (bridge_) {
        bridge_ = nullptr;
        emit agentConnectionChanged();
    }
    agentRequests_.clear();
    batchProposals_.clear();
    agentProposals_.clear();
    messages_.clear();
    queue_ = std::make_unique<ReviewQueue>(model->session(), std::make_shared<ExampleReviewProvider>());
    modelConnection_ =
        connect(model, &quick::PlanListModel::sessionChanged, this, [this, revision = model->revision()]() mutable {
            const auto currentRevision = model_->revision();
            if (currentRevision != revision) {
                revision = currentRevision;
                invalidateAgentRequests();
                for (const auto &[id, candidate] : agentProposals_) {
                    // Consult the actual proposal, so the synchronous observer during acceptance
                    // does not mark the proposal being applied as stale.
                    if (candidate.status == ReviewStatus::Pending && proposal(id).value("status") == "stale") {
                        finishProposal(id, ReviewStatus::Stale);
                    }
                }
            }
            notify();
        });
    emit draftsChanged();
    notify();
}
void ReviewController::notify()
{
    ++version_;
    emit changed();
}
bool ReviewController::report(const Result &result)
{
    if (!result) {
        emit errorOccurred(QString::fromUtf8(result.error));
    }
    notify();
    return static_cast<bool>(result);
}
bool ReviewController::failConversation(const QString &message)
{
    conversationError_ = message;
    emit draftsChanged();
    return false;
}
void ReviewController::setConversationDraft(const QString &comment)
{
    if (conversationDraft_ == comment) {
        return;
    }
    conversationDraft_ = comment;
    conversationError_.clear();
    emit draftsChanged();
}
bool ReviewController::validAnchor(const QVariantMap &anchor)
{
    if (!model_) {
        return false;
    }
    const auto taskId = anchor.value("taskId").toString();
    const auto quote = anchor.value("quote").toString();
    bool validStart = false, validEnd = false;
    const auto start = anchor.value("start").toInt(&validStart);
    const auto end = anchor.value("end").toInt(&validEnd);
    if (anchor.value("revision").toString() != QString::number(model_->revision()) ||
        (!taskId.isEmpty() && model_->blocks()->sectionNumber(taskId) == 0) ||
        (anchor.contains("blockId") && model_->blocks()->indexOf(anchor.value("blockId").toString()) < 0) ||
        (!anchor.value("endBlockId").toString().isEmpty() &&
         model_->blocks()->indexOf(anchor.value("endBlockId").toString()) < 0) ||
        !validStart || !validEnd || start < 0 || end <= start || end - start != quote.size() ||
        quote.trimmed().isEmpty() || !quote.isValidUtf16() || quote.contains(QChar::Null)) {
        return failConversation(tr("This passage changed. Select it again."));
    }
    if (quote.toUtf8().size() > 65536) {
        return failConversation(tr("Select a shorter quote (up to 64 KiB)."));
    }
    return true;
}
QString ReviewController::planTask(const QVariantMap &anchor) const
{
    // The step of a flow is a section too, but the plan queue knows tasks only.
    const auto id = anchor.value("taskId").toString();
    return model_ && model_->indexOfTask(id) >= 0 ? id : QString{};
}
bool ReviewController::addNote(const QVariantMap &anchor)
{
    if (!validAnchor(anchor)) {
        return false;
    }
    if (!conversationDraft_.isEmpty() && !anchor_.isEmpty() && anchor_ != anchor) {
        return failConversation(tr("Send your draft or remove its quote before selecting another passage."));
    }
    anchor_ = anchor;
    conversationError_.clear();
    emit draftsChanged();
    return true;
}
void ReviewController::removeQuote()
{
    anchor_.clear();
    conversationError_.clear();
    emit draftsChanged();
}
bool ReviewController::validComment(const QString &comment)
{
    if (comment.trimmed().isEmpty() || !comment.isValidUtf16() || comment.contains(QChar::Null) ||
        comment.toUtf8().size() > 4096) {
        return failConversation(tr("Enter a message of 1–4096 UTF-8 bytes."));
    }
    return true;
}
bool ReviewController::deliver(Message &message)
{
    if (!queue_ || !validComment(message.comment) || (!message.anchor.isEmpty() && !validAnchor(message.anchor))) {
        return false;
    }
    const auto taskId = planTask(message.anchor);
    if (bridge_) {
        return deliverAgent({&message});
    }
    if (!taskId.isEmpty()) {
        const auto result = queue_->request(taskId.toStdString(), message.comment.toStdString(),
                                            message.anchor.value("quote").toString().toStdString());
        if (!result) {
            return failConversation(QString::fromUtf8(result.error));
        }
        // The queue is append-only for the lifetime of this document session.
        message.proposalIndex = queue_->entries().size() - 1;
    }
    message.queued = false;
    return true;
}
bool ReviewController::deliverAgent(const std::vector<Message *> &messages)
{
    if (!bridge_->ready()) {
        return failConversation(tr("Agent not connected or busy. Your notes are kept."));
    }
    QJsonArray notes;
    QVariantMap blocks;
    QString taskId;
    bool multipleTasks = false;
    const Message *primary = messages.front();
    for (const auto *message : messages) {
        if (!validComment(message->comment) || (!message->anchor.isEmpty() && !validAnchor(message->anchor))) {
            return false;
        }
        const auto task = planTask(message->anchor);
        if (!task.isEmpty() && taskId.isEmpty()) {
            taskId = task;
            primary = message;
        }
        else if (!task.isEmpty() && taskId != task) {
            multipleTasks = true;
        }
        QJsonObject note{{"comment", message->comment}, {"anchor", QJsonObject::fromVariantMap(message->anchor)}};
        if (!task.isEmpty()) {
            note.insert("before", model_->task(task).value("description").toString());
        }
        const auto first = message->anchor.value("blockId").toString();
        const auto last = message->anchor.value("endBlockId").toString();
        const auto startRow = model_->blocks()->indexOf(first);
        const auto endRow = last.isEmpty() ? startRow : model_->blocks()->indexOf(last);
        for (int row = startRow; row >= 0 && row <= endRow; ++row) {
            const auto blockId = model_->blocks()->idAt(row);
            if (!blocks.contains(blockId)) {
                blocks.insert(blockId, model_->blocks()->block(blockId));
            }
        }
        notes.append(note);
    }
    ReviewRequest request;
    request.revision = model_->revision();
    if (!taskId.isEmpty() && !multipleTasks) {
        const auto result = queue_->prepare(taskId.toStdString(), primary->comment.toStdString(),
                                            primary->anchor.value("quote").toString().toStdString(), request);
        if (!result) {
            return failConversation(QString::fromUtf8(result.error));
        }
    }
    const auto id = QUuid::createUuid().toString(QUuid::Id128);
    QJsonArray targets;
    for (auto it = blocks.cbegin(); it != blocks.cend(); ++it) {
        targets.append(QJsonObject::fromVariantMap(it.value().toMap()));
    }
    QStringList taskTargets;
    if (!taskId.isEmpty()) {
        taskTargets << taskId;
    }
    for (const auto &target : blocks) {
        const auto inSection = target.toMap().value("taskId").toString();
        if (!inSection.isEmpty() && model_->indexOfTask(inSection) >= 0 && !taskTargets.contains(inSection)) {
            taskTargets << inSection;
        }
    }
    QJsonArray taskOrder;
    if (!taskTargets.isEmpty()) {
        for (int row = 0; row < model_->rowCount(); ++row) {
            const auto task = model_->idAt(row);
            taskOrder.append(QJsonObject{{"id", task},
                                         {"status", QJsonValue::fromVariant(model_->task(task).value("status"))},
                                         {"editable", taskTargets.contains(task)}});
        }
    }
    const RequestIdentity identity{planId_, sessionId_, id};
    const QJsonObject payload{{"protocolVersion", 1},
                              {"planId", identity.planId},
                              {"sessionId", identity.sessionId},
                              {"requestId", id},
                              {"blocks", targets},
                              {"taskOrder", taskOrder},
                              {"taskId", QString::fromStdString(request.taskId)},
                              {"revision", QString::number(request.revision)},
                              {"comment", primary->comment},
                              {"quote", QString::fromStdString(request.quote)},
                              {"before", QString::fromStdString(request.beforeDescription)},
                              {"notes", notes}};
    if (QJsonDocument(payload).toJson(QJsonDocument::Compact).size() + 1 > agent::maxFrame) {
        return failConversation(tr("This batch is too large. Send fewer notes."));
    }
    agentRequests_.emplace(id, AgentRequest{identity, request, std::move(blocks), std::move(taskTargets)});
    for (auto *message : messages) {
        message->agentRequestId = id;
        message->queued = false;
    }
    recordEvent("feedback.submitted", identity, request.revision);
    bridge_->enqueue(payload);
    return true;
}
bool ReviewController::queueNote(const QVariantMap &anchor, const QString &comment)
{
    if (messages_.size() >= 100) {
        return failConversation(tr("This conversation has reached its limit of 100 messages."));
    }
    if (!validAnchor(anchor) || !validComment(comment)) {
        return false;
    }
    messages_.push_back({comment, anchor, std::nullopt, true});
    conversationError_.clear();
    emit draftsChanged();
    notify();
    return true;
}
bool ReviewController::sendQueuedNotes()
{
    std::vector<Message *> batch;
    for (auto &message : messages_) {
        if (message.queued) {
            batch.push_back(&message);
        }
    }
    if (batch.empty()) {
        return false;
    }
    // Without an agent each note is delivered alone; the ones before a failure stay sent.
    const bool sent =
        bridge_ ? deliverAgent(batch) : std::ranges::all_of(batch, [this](Message *note) { return deliver(*note); });
    if (sent) {
        conversationError_.clear();
    }
    emit draftsChanged();
    notify();
    return sent;
}
bool ReviewController::editQueuedNote(int index, const QString &comment)
{
    if (index < 0 || static_cast<std::size_t>(index) >= messages_.size() || !messages_[index].queued ||
        !validComment(comment)) {
        return false;
    }
    messages_[index].comment = comment;
    conversationError_.clear();
    emit draftsChanged();
    notify();
    return true;
}
void ReviewController::removeQueuedNote(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) >= messages_.size() || !messages_[index].queued) {
        return;
    }
    messages_.erase(messages_.begin() + index);
    conversationError_.clear();
    emit draftsChanged();
    notify();
}
bool ReviewController::sendText(const QString &comment)
{
    Message message{comment, {}, std::nullopt};
    if (messages_.size() >= 100) {
        return failConversation(tr("This conversation has reached its limit of 100 messages."));
    }
    if (!deliver(message)) {
        return false;
    }
    messages_.push_back(std::move(message));
    conversationError_.clear();
    emit draftsChanged();
    notify();
    return true;
}
bool ReviewController::sendMessage()
{
    Message message{conversationDraft_, anchor_, std::nullopt};
    const bool hasText = !message.comment.trimmed().isEmpty();
    if (hasText && messages_.size() >= 100) {
        return failConversation(tr("This conversation has reached its limit of 100 messages."));
    }
    if (bridge_) {
        std::vector<Message *> batch;
        for (auto &queued : messages_) {
            if (queued.queued) {
                batch.push_back(&queued);
            }
        }
        if (hasText) {
            batch.push_back(&message);
        }
        if (batch.empty() || !deliverAgent(batch)) {
            return false;
        }
    }
    else if (!deliver(message)) {
        return false;
    }
    if (hasText) {
        messages_.push_back(std::move(message));
    }
    conversationDraft_.clear();
    conversationError_.clear();
    anchor_.clear();
    emit draftsChanged();
    notify();
    return true;
}
QVariantList ReviewController::messages() const
{
    QVariantList result;
    for (const auto &message : messages_) {
        QString id, status = message.queued ? QStringLiteral("queued") : QStringLiteral("local");
        if (!message.agentRequestId.isEmpty()) {
            status = message.stale ? QStringLiteral("stale") : QStringLiteral("waiting");
        }
        if (!message.batchId.isEmpty()) {
            id = message.batchId;
            status = proposal(id).value("status").toString();
        }
        if (message.proposalIndex) {
            const auto &proposal = queue_->entries().at(*message.proposalIndex);
            id = QString::number(proposal.request.id);
            status = statusName(queue_->status(proposal));
        }
        result.push_back(QVariantMap{{"id", id},
                                     {"comment", message.comment},
                                     {"anchor", message.anchor},
                                     {"status", status},
                                     {"fromAgent", message.fromAgent}});
    }
    return result;
}
int ReviewController::pendingProposals() const
{
    const auto all = messages();
    return static_cast<int>(std::ranges::count_if(
        all, [](const QVariant &message) { return message.toMap().value("status").toString() == "pending"; }));
}
QString ReviewController::draft(const QString &id) const
{
    const auto found = drafts_.find(id);
    return found == drafts_.end() ? QString{} : found->second;
}
void ReviewController::setDraft(const QString &id, const QString &comment)
{
    if (!model_ || model_->task(id).isEmpty() || comment == draft(id)) {
        return;
    }
    if (comment.isEmpty()) {
        drafts_.erase(id);
    }
    else {
        drafts_[id] = comment;
    }
    emit draftsChanged();
}
bool ReviewController::propose(const QString &id)
{
    if (!queue_) {
        return false;
    }
    const auto result = queue_->request(id.toStdString(), draft(id).toUtf8().toStdString());
    if (result) {
        drafts_.erase(id);
        emit draftsChanged();
    }
    return report(result);
}
QVariantList ReviewController::requests() const
{
    QVariantList result;
    if (queue_) {
        for (const auto &p : queue_->entries()) {
            result.push_back(QVariantMap{{"id", QString::number(p.request.id)},
                                         {"taskId", QString::fromUtf8(p.request.taskId)},
                                         {"comment", QString::fromUtf8(p.request.comment)},
                                         {"status", statusName(queue_->status(p))}});
        }
    }
    return result;
}
QVariantMap ReviewController::proposal(const QString &id) const
{
    if (const auto batch = batchProposals_.find(id); batch != batchProposals_.end()) {
        const auto &value = batch->second;
        const auto status = value.status == ReviewStatus::Pending &&
                                    (value.identity.planId != planId_ || value.identity.sessionId != sessionId_ ||
                                     value.revision != model_->revision())
                                ? ReviewStatus::Stale
                                : value.status;
        return {{"id", id},
                {"planId", value.identity.planId},
                {"sessionId", value.identity.sessionId},
                {"revision", QString::number(value.revision)},
                {"status", statusName(status)},
                {"changes", value.changes}};
    }
    if (!queue_) {
        return {};
    }
    bool valid = false;
    const auto number = id.toULongLong(&valid);
    if (!valid) {
        return {};
    }
    for (const auto &p : queue_->entries()) {
        if (p.request.id == number) {
            return {{"id", id},
                    {"taskId", QString::fromUtf8(p.request.taskId)},
                    {"documentId", QString::fromUtf8(p.request.documentId)},
                    {"revision", QString::number(p.request.revision)},
                    {"comment", QString::fromUtf8(p.request.comment)},
                    {"quote", QString::fromUtf8(p.request.quote)},
                    {"before", QString::fromUtf8(p.request.beforeDescription)},
                    {"after", QString::fromUtf8(p.afterDescription)},
                    {"status", statusName(queue_->status(p))}};
        }
    }
    return {};
}
bool ReviewController::accept(const QString &id, const QString &expectedTaskId)
{
    if (const auto found = batchProposals_.find(id); found != batchProposals_.end()) {
        auto &batch = found->second;
        if (proposal(id).value("status").toString() != "pending" || model_->hasDrafts()) {
            return report({false, "Proposal is resolved or stale, or the document has pending drafts"});
        }
        // Session notifies observers synchronously; prevent reentrant reapplication.
        batch.status = ReviewStatus::Accepted;
        const auto result = model_->session()->executeChangeSet(batch.changeset, batch.revision);
        if (!result || !result.changed) {
            batch.status = ReviewStatus::Pending;
        }
        else {
            finishProposal(id, ReviewStatus::Accepted);
        }
        return report(result);
    }
    if (!queue_ || !model_ || expectedTaskId.isEmpty() || proposal(id).value("taskId").toString() != expectedTaskId ||
        model_->task(expectedTaskId).isEmpty()) {
        emit errorOccurred(tr("The suggestion is for another task. Select its task again."));
        return false;
    }
    if (model_->hasDrafts()) {
        emit errorOccurred(tr("Apply the task note drafts first."));
        return false;
    }
    bool valid = false;
    const auto number = id.toULongLong(&valid);
    if (!valid) {
        return false;
    }
    const auto result = queue_->accept(number);
    if (result && result.changed) {
        finishProposal(id, ReviewStatus::Accepted);
    }
    return report(result);
}
bool ReviewController::reject(const QString &id)
{
    if (const auto found = batchProposals_.find(id); found != batchProposals_.end()) {
        if (proposal(id).value("status").toString() != "pending") {
            return report({false, "Proposal is resolved or stale"});
        }
        found->second.status = ReviewStatus::Rejected;
        finishProposal(id, ReviewStatus::Rejected);
        notify();
        return true;
    }
    if (!queue_) {
        return false;
    }
    bool valid = false;
    const auto number = id.toULongLong(&valid);
    if (!valid) {
        return false;
    }
    const auto result = queue_->reject(number);
    if (result && proposal(id).value("status") == "rejected") {
        finishProposal(id, ReviewStatus::Rejected);
    }
    return report(result);
}
} // namespace foluma::desktop
