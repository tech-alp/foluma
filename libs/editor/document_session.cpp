#include "document_session.hpp"
#include <QPointer>
#include <foluma/block_document.hpp>
#include <stdexcept>

namespace foluma::quick
{
namespace
{
std::shared_ptr<Session> required(std::shared_ptr<Session> session)
{
    if (!session) {
        throw std::invalid_argument("DocumentSession requires a Session");
    }
    return session;
}
} // namespace
DocumentSession::DocumentSession(std::shared_ptr<Session> session, QObject *parent) :
    QObject(parent), session_(required(std::move(session)))
{
    observer_ = session_->subscribe([this] {
        QPointer<DocumentSession> guard(this);
        blocks_.sync();
        if (guard) {
            emit changed();
        }
    });
}
DocumentSession::~DocumentSession()
{
    session_->unsubscribe(observer_);
}
bool DocumentSession::blockNative() const
{
    return dynamic_cast<const BlockDocument *>(session_->state().model.get()) != nullptr;
}
bool DocumentSession::submit(const std::vector<Edit> &edits, qulonglong expected)
{
    // Synchronous observers may delete this object and its Session owner.
    const auto session = session_;
    QPointer<DocumentSession> guard(this);
    const auto result = session->execute(edits, expected);
    if (guard && !result) {
        emit errorOccurred(QString::fromStdString(result.error));
    }
    return static_cast<bool>(result);
}
bool DocumentSession::step(Result (Session::*command)(std::uint64_t))
{
    if (!undoBlock_.isEmpty()) {
        emit errorOccurred(undoBlock_);
        return false;
    }
    const auto session = session_;
    QPointer<DocumentSession> guard(this);
    const auto result = (session.get()->*command)(session->revision());
    if (guard && !result) {
        emit errorOccurred(QString::fromStdString(result.error));
    }
    return static_cast<bool>(result);
}
bool DocumentSession::undo()
{
    return step(&Session::undo);
}
bool DocumentSession::redo()
{
    return step(&Session::redo);
}
} // namespace foluma::quick
