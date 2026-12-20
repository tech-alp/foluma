#pragma once

#include <QAbstractTableModel>
#include <QtQml/qqmlregistration.h>
#include <foluma/render.hpp>

namespace foluma::quick
{
class MarkdownTableModel : public QAbstractTableModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int tableRowCount READ tableRowCount NOTIFY sourceChanged)
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
public:
    explicit MarkdownTableModel(QObject *parent = nullptr);
    int tableRowCount() const { return rowCount(); }
    QString source() const { return source_; }
    void setSource(const QString &value);
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void sourceChanged();

private:
    QString source_;
    MarkdownTable table_;
};
} // namespace foluma::quick
