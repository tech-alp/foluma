#include "block_sweep.hpp"
#include <QMouseEvent>

namespace foluma::quick
{
namespace
{
// A grab that must not be taken: a drag handler (block grip, a card in an embedded view) or an item that keeps its grab
// (a MouseArea with preventStealing, such as an image resize handle). Text keeps its grab while it selects,
// and that is the grab a sweep takes over.
bool keeps(QObject *grabber)
{
    if (!grabber) {
        return false;
    }
    if (grabber->inherits("QQuickDragHandler")) {
        return true;
    }
    const auto *item = qobject_cast<QQuickItem *>(grabber);
    return item && item->keepMouseGrab() && !item->inherits("QQuickTextEdit");
}
} // namespace
BlockSweep::BlockSweep(QQuickItem *parent) : QQuickItem(parent)
{
    setFiltersChildMouseEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
}
bool BlockSweep::childMouseEventFilter(QQuickItem *, QEvent *event)
{
    if (!isEnabled()) {
        return false;
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        armed_ = mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::NoModifier;
        press_ = mouse->scenePosition();
        return false;
    }
    case QEvent::MouseMove: {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (!armed_ || sweeping_ || !(mouse->buttons() & Qt::LeftButton)) {
            return false;
        }
        const auto y = mapFromScene(mouse->scenePosition()).y();
        if (y >= 0 && y < height()) {
            return false;
        }
        armed_ = false;
        const auto &point = mouse->points().constFirst();
        if (keeps(mouse->exclusiveGrabber(point))) {
            return false;
        }
        // Take the grab: the child stops its own selection and further moves come to this item.
        mouse->setExclusiveGrabber(point, this);
        setKeepMouseGrab(true);
        sweeping_ = true;
        emit sweepingChanged();
        emit sweepStarted(press_, mouse->scenePosition());
        return true;
    }
    case QEvent::MouseButtonRelease:
        armed_ = false;
        return false;
    default:
        return false;
    }
}
void BlockSweep::mouseMoveEvent(QMouseEvent *event)
{
    if (!sweeping_) {
        QQuickItem::mouseMoveEvent(event);
        return;
    }
    emit swept(event->scenePosition());
}
void BlockSweep::mouseReleaseEvent(QMouseEvent *event)
{
    if (!sweeping_) {
        QQuickItem::mouseReleaseEvent(event);
        return;
    }
    emit swept(event->scenePosition());
    finish();
}
void BlockSweep::mouseUngrabEvent()
{
    finish();
}
void BlockSweep::finish()
{
    if (!sweeping_) {
        return;
    }
    sweeping_ = false;
    setKeepMouseGrab(false);
    emit sweepingChanged();
    emit sweepFinished();
}
} // namespace foluma::quick
