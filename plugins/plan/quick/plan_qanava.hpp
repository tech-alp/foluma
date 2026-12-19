#pragma once

#include "plan_model.hpp"
#include <QHash>
#include <QPointer>
#include <qanGraph.h>

namespace foluma::quick
{
// Presentation-only graph. Document edits always go through PlanListModel/Session.
class PlanQanavaGraph : public qan::Graph
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(
        foluma::quick::PlanListModel *sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(QVariantMap presentation READ presentation NOTIFY presentationChanged)
public:
    explicit PlanQanavaGraph(QQuickItem *parent = nullptr);
    PlanListModel *sourceModel() const { return source_; }
    void setSourceModel(PlanListModel *source);
    QVariantMap presentation() const { return presentation_; }
    void componentComplete() override;
    Q_INVOKABLE QObject *nodeForTask(const QString &id) const;
    Q_INVOKABLE bool moveTask(const QString &id, qreal x, qreal y);
    Q_INVOKABLE void resetPositions();
    // Reject upstream topology mutations outside the snapshot projection.
    qan::Edge *insertEdge(qan::Node *, qan::Node *, QQmlComponent * = nullptr) override;
    bool removeEdge(qan::Edge *, bool = false) override;
    bool removeEdge(qan::Node *, qan::Node *) override;
signals:
    void sourceModelChanged();
    void presentationChanged();

private:
    void synchronize();
    QPointer<PlanListModel> source_;
    QMetaObject::Connection sourceConnection_, destructionConnection_;
    QHash<QString, QPointer<qan::Node>> nodes_;
    QList<QPointer<qan::Edge>> edges_;
    QHash<QString, QPointF> positions_;
    QVariantMap presentation_;
    bool complete_ = false, projecting_ = false;
};
} // namespace foluma::quick
