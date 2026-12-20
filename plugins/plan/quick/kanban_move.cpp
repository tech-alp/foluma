#include "kanban_move.hpp"
#include <QTimer>
#include <limits>

namespace foluma::quick
{
void KanbanMove::advanceToken()
{
    token_ = token_ == std::numeric_limits<int>::max() ? 1 : token_ + 1;
}
void KanbanMove::reset(const QString &reason)
{
    advanceToken();
    active_ = false;
    pending_ = false;
    captured_ = nullptr;
    id_.clear();
    title_.clear();
    from_.clear();
    message_ = reason;
}
void KanbanMove::setSourceModel(PlanListModel *value)
{
    if (model_ == value) {
        return;
    }
    disconnect(sessionConnection_);
    disconnect(destroyConnection_);
    reset(active_ || pending_ ? tr("Belge değişti; taşıma iptal edildi.") : QString{});
    model_ = value;
    if (value) {
        sessionConnection_ = connect(value, &PlanListModel::sessionChanged, this, [this] {
            if ((active_ || pending_) && (!model_ || !model_->editable() || model_->revision() != revision_)) {
                reset(tr("Belge değişti; taşıma iptal edildi."));
                emit changed();
            }
        });
        destroyConnection_ = connect(value, &QObject::destroyed, this, [this] {
            model_ = nullptr;
            reset(tr("Belge kapandı; taşıma iptal edildi."));
            emit changed();
        });
    }
    emit changed();
}
int KanbanMove::begin(const QString &id)
{
    if (active_ || pending_ || !model_ || !model_->editable()) {
        return 0;
    }
    const auto task = model_->task(id);
    if (task.isEmpty()) {
        return 0;
    }
    advanceToken();
    captured_ = model_;
    revision_ = model_->revision();
    id_ = id;
    title_ = task["title"].toString();
    from_ = task["status"].toString();
    message_.clear();
    active_ = true;
    const auto ticket = token_;
    emit changed();
    return ticket;
}
bool KanbanMove::canDrop(int token, const QString &status) const
{
    return active_ && token == token_ && captured_ && model_ == captured_ && model_->editable() &&
           model_->revision() == revision_ && (status == "todo" || status == "doing" || status == "done");
}
void KanbanMove::cancel(int token, const QString &reason)
{
    if (token != token_ || (!active_ && !pending_)) {
        return;
    }
    reset(reason);
    emit changed();
}
bool KanbanMove::finish(int token, const QString &status)
{
    return finishImpl(token, status, {}, false);
}
bool KanbanMove::finishAt(int token, const QString &status, const QString &beforeId)
{
    return finishImpl(token, status, beforeId, true);
}
bool KanbanMove::finishImpl(int token, const QString &status, const QString &beforeId, bool usePlacement)
{
    if (!canDrop(token, status)) {
        cancel(token, tr("Taşıma iptal edildi."));
        return false;
    }
    active_ = false;
    if (!usePlacement && status == from_) {
        captured_ = nullptr;
        message_ = tr("Durum değişmedi.");
        emit changed();
        return true;
    }
    pending_ = true;
    QTimer::singleShot(0, this, [this, token, status, beforeId, usePlacement] {
        if (token != token_ || !pending_) {
            return;
        }
        if (!captured_ || model_ != captured_ || !model_->editable() || model_->revision() != revision_) {
            reset(tr("Belge değişti; taşıma iptal edildi."));
            emit changed();
            return;
        }
        const auto model = captured_;
        const auto id = id_;
        const auto revision = revision_;
        pending_ = false;
        captured_ = nullptr;
        QPointer<KanbanMove> alive(this);
        const bool applied = usePlacement ? model->placeKanbanTask(id, status, beforeId, revision)
                                          : model->setStatus(id, status, revision);
        if (!alive || token != token_) {
            return;
        }
        message_ = applied ? tr("Görev taşındı.") : tr("Taşıma uygulanamadı.");
        emit changed();
    });
    emit changed();
    return true;
}
} // namespace foluma::quick
