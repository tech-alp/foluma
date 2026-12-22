#pragma once

#include <QPointF>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace foluma::quick
{
// Turns a drag that leaves this item into a selection across items, as one owner for every kind of block.
// Presses still go to the children, so clicks, double clicks and selection inside one block stay native.
// When the pointer leaves this item vertically with the left button held, the item takes the grab from the
// child (as Flickable does before it flicks) and reports the drag until release. Drags that must stay with
// their item (a DragHandler, or a MouseArea with preventStealing) are not taken.
class BlockSweep : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool sweeping READ sweeping NOTIFY sweepingChanged)
public:
    explicit BlockSweep(QQuickItem *parent = nullptr);
    bool sweeping() const { return sweeping_; }
signals:
    // pressScene: where the drag began inside this item; scene: the pointer now.
    void sweepStarted(QPointF pressScene, QPointF scene);
    void swept(QPointF scene);
    void sweepFinished();
    void sweepingChanged();

protected:
    bool childMouseEventFilter(QQuickItem *child, QEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;

private:
    void finish();
    bool armed_ = false;
    bool sweeping_ = false;
    QPointF press_;
};
} // namespace foluma::quick
