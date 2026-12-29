#pragma once

#include <QJsonObject>
#include <QLocalServer>
#include <QPointer>
#include <QQueue>
#include <functional>

class QLocalSocket;

namespace foluma::agent
{
inline constexpr qint64 maxFrame = 512 * 1024;

class AgentBridge
{
public:
    using Reply = std::function<bool(const QJsonObject &, QString &)>;
    explicit AgentBridge(Reply reply, std::function<void()> stateChanged = {});
    ~AgentBridge();
    bool listen();
    QString endpoint() const { return server_.serverName(); }
    bool ready() const;
    bool busy() const { return !inFlight_.isEmpty(); }
    void enqueue(const QJsonObject &);
    // A bounded replay log for clients that disconnect, scoped to this lifetime/endpoint.
    void recordEvent(QJsonObject);
    void reset();

private:
    void read(QLocalSocket *);
    void dispatch();
    QLocalServer server_;
    QPointer<QLocalSocket> listener_;
    QQueue<QJsonObject> pending_;
    QJsonObject inFlight_;
    QQueue<QJsonObject> events_, confirmedReplies_;
    quint64 eventSequence_ = 0;
    Reply reply_;
    std::function<void()> stateChanged_;
    void notifyStateChanged() const;
};
// Sends one framed request; failures come back as {"error": ...} like server errors.
QJsonObject sendRequest(const QString &session, const QJsonObject &request, int timeoutMs);
} // namespace foluma::agent
