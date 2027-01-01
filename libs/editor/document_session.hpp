#pragma once

#include "document_blocks.hpp"
#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <foluma/session.hpp>
#include <memory>

namespace foluma::quick
{
// One open document for Qt: state, undo and blocks of a core Session. It knows no plugin.
class DocumentSession final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The host supplies the document Session")
    Q_PROPERTY(bool editable READ editable NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool blockNative READ blockNative CONSTANT)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(QString diagnostic READ diagnostic NOTIFY changed)
    // "markdown", or the type of the Foluma block; its id is empty when no plugin owns that type.
    Q_PROPERTY(QString documentType READ documentType NOTIFY changed)
    Q_PROPERTY(QString blockId READ blockId NOTIFY changed)
    Q_PROPERTY(foluma::quick::DocumentBlocks *blocks READ blocks CONSTANT)
public:
    explicit DocumentSession(std::shared_ptr<Session>, QObject *parent = nullptr);
    ~DocumentSession() override;
    bool editable() const { return session_->editable(); }
    bool dirty() const { return session_->dirty(); }
    bool blockNative() const;
    bool canUndo() const { return session_->canUndo(); }
    bool canRedo() const { return session_->canRedo(); }
    qulonglong revision() const { return session_->revision(); }
    QString source() const { return QString::fromUtf8(session_->state().source); }
    QString diagnostic() const { return QString::fromStdString(session_->diagnostic()); }
    QString documentType() const { return QString::fromStdString(session_->state().type); }
    QString blockId() const { return QString::fromStdString(session_->state().blockId); }
    DocumentBlocks *blocks() { return &blocks_; }
    // A direct command must retain the Session if a signal deletes this object.
    std::shared_ptr<Session> session() const { return session_; }
    bool submit(const std::vector<Edit> &, qulonglong expected);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    // A plugin with unapplied input refuses undo and redo with this reason; empty allows them.
    void setUndoBlock(const QString &reason) { undoBlock_ = reason; }
signals:
    void changed();
    void errorOccurred(const QString &message);

private:
    bool step(Result (Session::*)(std::uint64_t));
    std::shared_ptr<Session> session_;
    std::size_t observer_ = 0;
    QString undoBlock_;
    DocumentBlocks blocks_{*this};
};
} // namespace foluma::quick
