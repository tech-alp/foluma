#pragma once

#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <document_session.hpp>
#include <foluma/plan.hpp>
#include <foluma/session.hpp>

namespace foluma::quick
{
class PlanListModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int taskCount READ taskCount NOTIFY sessionChanged)
    Q_PROPERTY(int completedTaskCount READ completedTaskCount NOTIFY sessionChanged)
    QML_ELEMENT
    QML_UNCREATABLE("The host supplies a shared document Session")
    Q_PROPERTY(bool qanavaAvailable READ qanavaAvailable CONSTANT)
    Q_PROPERTY(QVariantMap graph READ graph NOTIFY sessionChanged)
    Q_PROPERTY(QString planBlockId READ planBlockId NOTIFY sessionChanged)
    Q_PROPERTY(bool editable READ editable NOTIFY sessionChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY sessionChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY sessionChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY sessionChanged)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY sessionChanged)
    Q_PROPERTY(QString source READ source NOTIFY sessionChanged)
    Q_PROPERTY(QString diagnostic READ diagnostic NOTIFY sessionChanged)
    Q_PROPERTY(bool hasDrafts READ hasDrafts NOTIFY draftsChanged)
    Q_PROPERTY(int draftRevision READ draftRevision NOTIFY draftsChanged)
    Q_PROPERTY(QAbstractItemModel *todo READ todo CONSTANT)
    Q_PROPERTY(QAbstractItemModel *doing READ doing CONSTANT)
    Q_PROPERTY(QAbstractItemModel *done READ done CONSTANT)
    Q_PROPERTY(foluma::quick::DocumentSession *document READ document CONSTANT)
    Q_PROPERTY(foluma::quick::DocumentBlocks *blocks READ blocks CONSTANT)
public:
    enum Role
    {
        Id = Qt::UserRole + 1,
        Title,
        Description,
        Status,
        Note,
        Reviewed,
    };
    explicit PlanListModel(std::shared_ptr<Session>, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &, int) const override;
    QHash<int, QByteArray> roleNames() const override;
    // True when the document is an editable plan; plain Markdown edits go through blocks().
    bool editable() const { return session_->editable() && session_->state().type == "foluma.plan"; }
    QString planBlockId() const { return editable() ? QString::fromStdString(session_->state().blockId) : QString{}; }
    bool dirty() const { return session_->dirty(); }
    bool canUndo() const { return session_->canUndo(); }
    bool canRedo() const { return session_->canRedo(); }
    qulonglong revision() const { return session_->revision(); }
    QString source() const { return QString::fromUtf8(session_->state().source); }
    QString diagnostic() const { return QString::fromStdString(session_->diagnostic()); }
    bool hasDrafts() const { return !drafts_.empty(); }
    int draftRevision() const { return draftRevision_; }
    QAbstractItemModel *todo() { return &todo_; }
    QAbstractItemModel *doing() { return &doing_; }
    QAbstractItemModel *done() { return &done_; }
    DocumentSession *document() { return &document_; }
    DocumentBlocks *blocks() { return document_.blocks(); }
    // A direct command must retain the Session if a signal deletes this model.
    std::shared_ptr<Session> session() const { return session_; }
    bool qanavaAvailable() const
    {
#ifdef FOLUMA_WITH_QANAVA
        return true;
#else
        return false;
#endif
    }
    QVariantMap graph() const;
    Q_INVOKABLE bool setDependency(const QString &from, const QString &to, bool connected, qulonglong expected);
    Q_INVOKABLE QVariantMap task(const QString &id) const;
    Q_INVOKABLE bool setSubtask(const QString &id, const QString &subtaskId, bool done, qulonglong expected);
    Q_INVOKABLE QString firstId() const;
    Q_INVOKABLE QString idAt(int row) const;
    Q_INVOKABLE int indexOfTask(const QString &id) const;
    Q_INVOKABLE int statusIndexOfTask(const QString &id, const QString &status) const;
    int taskCount() const { return rowCount(); }
    int completedTaskCount() const { return done_.rowCount(); }
    Q_INVOKABLE bool addTask(const QString &title, const QString &status, qulonglong expected);
    bool placeKanbanTask(const QString &id, const QString &status, const QString &beforeId, qulonglong expected);
    Q_INVOKABLE bool setStatus(const QString &id, const QString &, qulonglong expected);
    Q_INVOKABLE bool removeTask(const QString &id, qulonglong expected);
    Q_INVOKABLE QString kanbanTaskDraft(const QString &id) const;
    Q_INVOKABLE bool commitKanbanTaskDraft(const QString &id, const QString &draft, qulonglong expected);
    Q_INVOKABLE bool moveTask(const QString &id, const QString &neighbour, qulonglong expected);
    Q_INVOKABLE bool setDescription(const QString &id, QString description, qulonglong expected);
    Q_INVOKABLE bool setReviewed(const QString &id, bool, qulonglong expected);
    Q_INVOKABLE void setNoteDraft(const QString &id, const QString &);
    Q_INVOKABLE bool applyNote(const QString &id, qulonglong expected);
    Q_INVOKABLE bool applyAllNotes();
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
signals:
    void sessionChanged();
    void draftsChanged();
    void errorOccurred(const QString &message);

private:
    void updateDrafts();
    bool submit(const std::vector<Edit> &, qulonglong);
    std::shared_ptr<Session> session_;
    DocumentSession document_{session_};
    int taskCount_ = 0;
    std::map<QString, QString> drafts_;
    int draftRevision_ = 0;
    QSortFilterProxyModel todo_, doing_, done_;
};
} // namespace foluma::quick
