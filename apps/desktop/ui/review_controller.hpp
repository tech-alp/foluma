#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <foluma/review.hpp>
#include <map>
#include <memory>
#include <optional>
#include <plan_model.hpp>
#include <vector>

class QJsonObject;
namespace foluma::agent
{
class AgentBridge;
}

namespace foluma::desktop
{
class ReviewController final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The host owns the review queue and provider")
    Q_PROPERTY(QString agentEndpoint READ agentEndpoint NOTIFY agentConnectionChanged)
    Q_PROPERTY(bool agentReady READ agentReady NOTIFY agentConnectionChanged)
    Q_PROPERTY(bool agentBusy READ agentBusy NOTIFY agentConnectionChanged)
    Q_PROPERTY(int version READ version NOTIFY changed)
    Q_PROPERTY(bool hasDrafts READ hasDrafts NOTIFY draftsChanged)
    Q_PROPERTY(QVariantList requests READ requests NOTIFY changed)
    Q_PROPERTY(QVariantList messages READ messages NOTIFY changed)
    Q_PROPERTY(QString conversationDraft READ conversationDraft WRITE setConversationDraft NOTIFY draftsChanged)
    Q_PROPERTY(QString conversationError READ conversationError NOTIFY draftsChanged)
    Q_PROPERTY(QVariantMap anchor READ anchor NOTIFY draftsChanged)
public:
    explicit ReviewController(QObject *parent = nullptr);
    bool startAgentBridge();
    void documentSaved(std::uint64_t revision);
    ~ReviewController() override;
    QString agentEndpoint() const;
    bool agentReady() const;
    bool agentBusy() const;
    Q_INVOKABLE bool copyAgentConnection();
    void reset(quick::PlanListModel *, const QString &planId);
    int version() const { return version_; }
    bool hasDrafts() const;
    QVariantList requests() const;
    QVariantList messages() const;
    // Proposals from the agent that the user has not accepted or rejected yet.
    int pendingProposals() const;
    QString conversationDraft() const { return conversationDraft_; }
    QString conversationError() const { return conversationError_; }
    void setConversationDraft(const QString &);
    QVariantMap anchor() const { return anchor_; }
    Q_INVOKABLE bool addNote(const QVariantMap &anchor);
    Q_INVOKABLE void removeQuote();
    Q_INVOKABLE bool sendMessage();
    // Sends this text on its own; the message being written and the queued notes stay.
    Q_INVOKABLE bool sendText(const QString &comment);
    Q_INVOKABLE bool queueNote(const QVariantMap &anchor, const QString &comment);
    // Sends every queued note; an agent gets them as one request. Keeps the message being written.
    Q_INVOKABLE bool sendQueuedNotes();
    Q_INVOKABLE bool editQueuedNote(int index, const QString &comment);
    Q_INVOKABLE void removeQueuedNote(int index);
    Q_INVOKABLE QString draft(const QString &taskId) const;
    Q_INVOKABLE void setDraft(const QString &taskId, const QString &comment);
    Q_INVOKABLE bool propose(const QString &taskId);
    Q_INVOKABLE QVariantMap proposal(const QString &requestId) const;
    Q_INVOKABLE bool accept(const QString &requestId, const QString &expectedTaskId);
    Q_INVOKABLE bool reject(const QString &requestId);
signals:
    void changed();
    void draftsChanged();
    void agentConnectionChanged();
    void errorOccurred(const QString &message);

private:
    struct Message
    {
        QString comment;
        QVariantMap anchor;
        std::optional<std::size_t> proposalIndex;
        bool queued = false;
        QString agentRequestId;
        bool stale = false;
        bool fromAgent = false;
        QString batchId;
    };
    struct RequestIdentity
    {
        QString planId, sessionId, requestId;
        bool matches(const QJsonObject &) const;
    };
    struct BatchProposal
    {
        RequestIdentity identity;
        std::uint64_t revision;
        ChangeSet changeset;
        QVariantList changes;
        ReviewStatus status = ReviewStatus::Pending;
    };
    struct AgentRequest
    {
        RequestIdentity identity;
        ReviewRequest legacy;
        QVariantMap blocks;
        QStringList taskTargets;
    };
    bool receiveAgentReply(const QJsonObject &, QString &);
    void invalidateAgentRequests();
    void recordEvent(const QString &event, const RequestIdentity &, std::uint64_t revision);
    struct AgentProposal
    {
        RequestIdentity identity;
        std::uint64_t revision;
        ReviewStatus status = ReviewStatus::Pending;
        bool saved = false;
    };
    void finishProposal(const QString &, ReviewStatus);
    bool validAnchor(const QVariantMap &anchor);
    QString planTask(const QVariantMap &anchor) const;
    bool validComment(const QString &comment);
    bool deliver(Message &message);
    bool deliverAgent(const std::vector<Message *> &messages);
    void notify();
    bool failConversation(const QString &);
    bool report(const Result &);
    std::unique_ptr<ReviewQueue> queue_;
    quick::PlanListModel *model_ = nullptr;
    QMetaObject::Connection modelConnection_;
    std::map<QString, QString> drafts_;
    QString planId_, sessionId_;
    QString conversationDraft_, conversationError_;
    QVariantMap anchor_;
    std::vector<Message> messages_;
    int version_ = 0;
    std::map<QString, AgentRequest> agentRequests_;
    std::map<QString, BatchProposal> batchProposals_;
    std::map<QString, AgentProposal> agentProposals_;
    std::unique_ptr<agent::AgentBridge> bridge_;
};
} // namespace foluma::desktop
