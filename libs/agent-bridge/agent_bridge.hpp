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
    explicit AgentBridge(Reply reply);
    ~AgentBridge();
    bool listen();
    QString endpoint() const { return server_.serverName(); }
    void enqueue(const QJsonObject &);
    void reset();

private:
    void read(QLocalSocket *);
    void dispatch();
    QLocalServer server_;
    QPointer<QLocalSocket> listener_;
    QQueue<QJsonObject> pending_;
    QJsonObject inFlight_;
    Reply reply_;
};
// Sends one framed request; failures come back as {"error": ...} like server errors.
QJsonObject sendRequest(const QString &session, const QJsonObject &request, int timeoutMs);
} // namespace foluma::agent
