#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <qanGraph.h>

namespace foluma::storyboard
{
// Qanava owns the visual topology. Connections are authored exclusively by the
// document model, so its built-in connector cannot insert an unvalidated edge.
class PortGraph : public qan::Graph
{
    Q_OBJECT
    QML_ELEMENT

protected:
    void componentComplete() override { QQuickItem::componentComplete(); }
};
} // namespace foluma::storyboard
