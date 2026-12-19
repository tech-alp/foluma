#include "plan_qanava.hpp"
#include <cmath>
#include <qanEdgeItem.h>
#include <qanNodeItem.h>

namespace foluma::quick
{
PlanQanavaGraph::PlanQanavaGraph(QQuickItem *parent) : qan::Graph(parent)
{
    setConnectorEnabled(false);
    setConnectorCreateDefaultEdge(false);
}
void PlanQanavaGraph::componentComplete()
{
    // This adapter has its own domain-controlled ports; do not instantiate upstream VisualConnector.
    QQuickItem::componentComplete();
    complete_ = true;
    synchronize();
}
void PlanQanavaGraph::setSourceModel(PlanListModel *source)
{
    if (source_ == source) {
        return;
    }
    disconnect(sourceConnection_);
    disconnect(destructionConnection_);
    source_ = source;
    positions_.clear();
    if (source) {
        // Never destroy a visual delegate in its own command/click stack.
        sourceConnection_ =
            connect(source, &PlanListModel::sessionChanged, this, &PlanQanavaGraph::synchronize, Qt::QueuedConnection);
        destructionConnection_ = connect(source, &QObject::destroyed, this, [this] {
            source_ = nullptr;
            synchronize();
        });
    }
    synchronize();
    emit sourceModelChanged();
}
QObject *PlanQanavaGraph::nodeForTask(const QString &id) const
{
    return nodes_.value(id);
}
qan::Edge *PlanQanavaGraph::insertEdge(qan::Node *from, qan::Node *to, QQmlComponent *delegate)
{
    return projecting_ ? qan::Graph::insertEdge(from, to, delegate ? delegate : getEdgeDelegate()) : nullptr;
}
bool PlanQanavaGraph::removeEdge(qan::Edge *edge, bool force)
{
    return projecting_ && qan::Graph::removeEdge(edge, force);
}
bool PlanQanavaGraph::removeEdge(qan::Node *from, qan::Node *to)
{
    return projecting_ && qan::Graph::removeEdge(from, to);
}
void PlanQanavaGraph::synchronize()
{
    if (!complete_) {
        return;
    }
    projecting_ = true;
    for (auto edge : edges_) {
        if (edge) {
            if (auto item = edge->getItem()) {
                item->setVisible(false);
                item->setParentItem(nullptr);
            }
            qan::Graph::removeEdge(edge, true);
        }
    }
    edges_.clear();
    auto next = source_ ? source_->graph()
                        : QVariantMap{{"nodes", QVariantList{}},
                                      {"edges", QVariantList{}},
                                      {"stages", QVariantList{}},
                                      {"width", 0},
                                      {"height", 0}};
    auto records = next.value("nodes").toList();
    QSet<QString> ids;
    for (auto &record : records) {
        auto data = record.toMap();
        const auto id = data.value("id").toString();
        ids.insert(id);
        if (positions_.contains(id)) {
            data["x"] = positions_[id].x();
            data["y"] = positions_[id].y();
        }
        auto node = nodes_.value(id);
        if (!node) {
            node = qan::Graph::insertNode();
            nodes_[id] = node;
        }
        if (node && node->getItem()) {
            node->setProperty("taskId", id);
            auto item = node->getItem();
            item->setProperty("taskData", data);
            item->setPosition({data["x"].toReal(), data["y"].toReal()});
            next["width"] = qMax(next.value("width").toReal(), item->x() + 308);
            next["height"] = qMax(next.value("height").toReal(), item->y() + 150);
        }
        record = data;
    }
    for (auto it = nodes_.begin(); it != nodes_.end();) {
        if (!ids.contains(it.key())) {
            if (it.value()) {
                if (auto item = it.value()->getItem()) {
                    item->setVisible(false);
                    item->setParentItem(nullptr);
                }
                qan::Graph::removeNode(it.value(), true);
            }
            positions_.remove(it.key());
            it = nodes_.erase(it);
        }
        else {
            ++it;
        }
    }
    next["nodes"] = records;
    auto links = next.value("edges").toList();
    for (auto &link : links) {
        auto data = link.toMap();
        auto from = nodes_.value(data["from"].toString()), to = nodes_.value(data["to"].toString());
        if (!from || !to) {
            continue;
        }
        if (auto edge = insertEdge(from, to)) {
            edges_.push_back(edge);
            edge->getItem()->setProperty("linkData", data);
            edge->getItem()->setZ(-1);
        }
        data["x1"] = from->getItem()->x() + 142;
        data["y1"] = from->getItem()->y() + 126;
        data["x2"] = to->getItem()->x() + 142;
        data["y2"] = to->getItem()->y();
        link = data;
    }
    next["edges"] = links;
    presentation_ = next;
    projecting_ = false;
    emit presentationChanged();
}
bool PlanQanavaGraph::moveTask(const QString &id, qreal x, qreal y)
{
    if (!nodes_.value(id) || !std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 || x > 100000 || y > 100000) {
        return false;
    }
    positions_[id] = {x, y};
    synchronize();
    return true;
}
void PlanQanavaGraph::resetPositions()
{
    positions_.clear();
    synchronize();
}
} // namespace foluma::quick
