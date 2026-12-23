#pragma once

#include <QAbstractTableModel>
#include <QFont>
#include <QVariantMap>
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

    // Markdown of one cell, and the table's Markdown after a change. Row 0 is the header.
    Q_INVOKABLE QString cellSource(int row, int column) const;
    Q_INVOKABLE QString withCell(int row, int column, const QString &text) const;
    Q_INVOKABLE QString withRowAfter(int row) const;
    Q_INVOKABLE QString withColumnAfter(int column) const;
    // Qt::AlignLeft, Qt::AlignHCenter or Qt::AlignRight.
    Q_INVOKABLE int alignment(int column) const;
    Q_INVOKABLE QString withAlignment(int column, int alignment) const;
    // Without the row or the column when it holds no text; empty when it cannot go.
    Q_INVOKABLE QString withoutEmpty(int row, int column) const;
    // {columns, rows, height} for a table this wide, with its text wrapped in the cells.
    Q_INVOKABLE QVariantMap measure(qreal width, const QFont &cell, const QFont &header, qreal horizontalPadding,
                                    qreal verticalPadding) const;

signals:
    void sourceChanged();

private:
    QString source_;
    MarkdownTable table_;
};
} // namespace foluma::quick
