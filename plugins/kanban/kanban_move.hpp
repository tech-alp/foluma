#pragma once

#include "plan_model.hpp"
#include <QPointer>

namespace foluma::quick
{
class KanbanMove : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(foluma::quick::PlanListModel *sourceModel READ sourceModel WRITE setSourceModel NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool pending READ pending NOTIFY changed)
    Q_PROPERTY(int token READ token NOTIFY changed)
    Q_PROPERTY(QString taskId READ taskId NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString fromStatus READ fromStatus NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
public:
    explicit KanbanMove(QObject *parent = nullptr) : QObject(parent) {}
    PlanListModel *sourceModel() const { return model_; }
    void setSourceModel(PlanListModel *);
    bool active() const { return active_; }
    bool pending() const { return pending_; }
    int token() const { return token_; }
    QString taskId() const { return id_; }
    QString title() const { return title_; }
    QString fromStatus() const { return from_; }
    QString message() const { return message_; }
    Q_INVOKABLE int begin(const QString &id);
    Q_INVOKABLE bool canDrop(int token, const QString &status) const;
    Q_INVOKABLE bool finish(int token, const QString &status);
    Q_INVOKABLE bool finishAt(int token, const QString &status, const QString &beforeId);
    Q_INVOKABLE void cancel(int token, const QString &reason);
signals:
    void changed();

private:
    void reset(const QString &reason);
    void advanceToken();
    bool finishImpl(int token, const QString &status, const QString &beforeId, bool usePlacement);
    QPointer<PlanListModel> model_, captured_;
    QMetaObject::Connection sessionConnection_, destroyConnection_;
    QString id_, title_, from_, message_;
    qulonglong revision_ = 0;
    int token_ = 0;
    bool active_ = false, pending_ = false;
};
} // namespace foluma::quick
