#include "agent_bridge.hpp"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QTimer>
#include <QUuid>
#include <algorithm>

namespace foluma::agent
{
namespace
{
QByteArray frame(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}
void respond(QLocalSocket *socket, const QJsonObject &object)
{
    socket->write(frame(object));
    socket->disconnectFromServer();
}
void error(QLocalSocket *socket, const QString &message)
{
    respond(socket, {{"error", message}});
}
} // namespace
AgentBridge::AgentBridge(Reply reply, std::function<void()> stateChanged) :
    reply_(std::move(reply)), stateChanged_(std::move(stateChanged))
{
    server_.setSocketOptions(QLocalServer::UserAccessOption);
    QObject::connect(&server_, &QLocalServer::newConnection, &server_, [this] {
        while (auto *socket = server_.nextPendingConnection()) {
            QObject::connect(socket, &QLocalSocket::disconnected, socket, [this, socket] {
                if (listener_ == socket) {
                    listener_.clear();
                    notifyStateChanged();
                }
                socket->deleteLater();
            });
            QTimer::singleShot(10000, socket, [socket] {
                if (!socket->property("commandRead").toBool()) {
                    socket->abort();
                }
            });
            socket->setReadBufferSize(maxFrame + 1);
            QObject::connect(socket, &QLocalSocket::readyRead, socket, [this, socket] { read(socket); });
            if (socket->bytesAvailable()) {
                read(socket);
            }
        }
    });
}
AgentBridge::~AgentBridge()
{
    // Close sockets before member teardown; callbacks refer to this bridge.
    server_.close();
    for (auto *socket : server_.findChildren<QLocalSocket *>()) {
        QObject::disconnect(socket, nullptr, socket, nullptr);
        socket->abort();
    }
}
void AgentBridge::notifyStateChanged() const
{
    if (stateChanged_) {
        stateChanged_();
    }
}
bool AgentBridge::listen()
{
    return server_.listen("foluma-" + QUuid::createUuid().toString(QUuid::Id128));
}
void AgentBridge::reset()
{
    pending_.clear();
    inFlight_ = {};
    if (listener_) {
        auto *socket = listener_.data();
        listener_.clear();
        error(socket, "Document session changed; poll again");
    }
    notifyStateChanged();
}
bool AgentBridge::ready() const
{
    return listener_ && inFlight_.isEmpty() && pending_.isEmpty();
}
void AgentBridge::enqueue(const QJsonObject &request)
{
    pending_.enqueue(request);
    dispatch();
}
void AgentBridge::recordEvent(QJsonObject event)
{
    event.insert("sequence", QString::number(++eventSequence_));
    events_.enqueue(std::move(event));
    constexpr qsizetype historyLimit = 256;
    if (events_.size() > historyLimit) {
        events_.dequeue();
    }
}
void AgentBridge::dispatch()
{
    if (!listener_ || pending_.isEmpty() || !inFlight_.isEmpty()) {
        return;
    }
    auto *socket = listener_.data();
    listener_.clear();
    inFlight_ = pending_.dequeue();
    respond(socket, inFlight_);
    notifyStateChanged();
}
void AgentBridge::read(QLocalSocket *socket)
{
    if (socket->bytesAvailable() > maxFrame || socket->property("commandRead").toBool()) {
        error(socket, "Invalid frame");
        return;
    }
    if (!socket->canReadLine()) {
        return;
    }
    socket->setProperty("commandRead", true);
    const auto input = QJsonDocument::fromJson(socket->readLine()).object();
    const auto command = input.value("command").toString();
    if (command == "poll") {
        if (!inFlight_.isEmpty()) {
            respond(socket, inFlight_); // Recover a request if the previous poll was interrupted.
        }
        else if (listener_) {
            error(socket, "A poll listener is already waiting");
        }
        else {
            listener_ = socket;
            dispatch();
            notifyStateChanged();
        }
    }
    else if (command == "events") {
        bool valid = false;
        const auto after = input.value("after").toString().toULongLong(&valid);
        if (input.value("protocolVersion") != 1 || !valid || after > eventSequence_) {
            error(socket, "Unsupported event protocol or invalid cursor");
            return;
        }
        const auto oldest = eventSequence_ - quint64(events_.size());
        QJsonArray batch;
        for (const auto &event : events_) {
            if (event.value("sequence").toString().toULongLong() > after) {
                batch.append(event);
            }
        }
        respond(socket, {{"protocolVersion", 1},
                         {"cursor", QString::number(eventSequence_)},
                         {"historyLost", after < oldest},
                         {"events", batch}});
    }
    else if (command == "reply") {
        if (input.contains("protocolVersion") && input.value("protocolVersion") != 1) {
            error(socket, "Unsupported reply protocol");
            return;
        }
        const bool versioned = input.value("protocolVersion") == 1;
        if (versioned && std::ranges::find(confirmedReplies_, input) != confirmedReplies_.end()) {
            respond(socket, {{"accepted", true}});
            return;
        }
        if (inFlight_.isEmpty() || input.value("requestId") != inFlight_.value("requestId")) {
            error(socket, "Reply does not match the active request");
            return;
        }
        QString why;
        if (!reply_(input, why)) {
            error(socket, why);
            return;
        }
        inFlight_ = {};
        // Preserve a successful ACK when a process dies after sending its reply.
        if (versioned) {
            confirmedReplies_.enqueue(input);
            constexpr qsizetype replyHistoryLimit = 32;
            if (confirmedReplies_.size() > replyHistoryLimit) {
                confirmedReplies_.dequeue();
            }
        }
        respond(socket, {{"accepted", true}});
        notifyStateChanged();
    }
    else {
        error(socket, "Unknown command");
    }
}
QJsonObject sendRequest(const QString &session, const QJsonObject &request, int timeoutMs)
{
    const auto data = frame(request);
    if (data.size() > maxFrame) {
        return {{"error", "Request is too large"}};
    }
    QLocalSocket socket;
    socket.connectToServer(session);
    if (!socket.waitForConnected(3000)) {
        return {{"error", "Cannot reach the Foluma session: " + socket.errorString()}};
    }
    if (socket.write(data) != data.size() || (socket.bytesToWrite() && !socket.waitForBytesWritten(3000))) {
        return {{"error", "Could not send request"}};
    }
    socket.setReadBufferSize(maxFrame + 1);
    while (!socket.canReadLine() && socket.bytesAvailable() <= maxFrame) {
        if (!socket.waitForReadyRead(timeoutMs)) {
            return {{"error", "Session closed or reply not acknowledged"}};
        }
    }
    const auto response = QJsonDocument::fromJson(socket.readLine()).object();
    return response.isEmpty() ? QJsonObject{{"error", "Invalid response"}} : response;
}
} // namespace foluma::agent
