#include "markdown_table_model.hpp"

namespace foluma::quick
{
namespace
{
constexpr int AlignmentRole = Qt::UserRole + 1;
}

MarkdownTableModel::MarkdownTableModel(QObject *parent) : QAbstractTableModel(parent) {}

void MarkdownTableModel::setSource(const QString &value)
{
    if (value == source_) {
        return;
    }
    auto parsed = renderMarkdown(value.toUtf8().toStdString());
    beginResetModel();
    source_ = value;
    table_ = parsed.table ? std::move(*parsed.table) : MarkdownTable{};
    endResetModel();
    emit sourceChanged();
}

int MarkdownTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(table_.rows.size());
}

int MarkdownTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() || table_.rows.empty() ? 0 : static_cast<int>(table_.rows.front().size());
}

QVariant MarkdownTableModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    if (role == Qt::DisplayRole) {
        return QString::fromUtf8(table_.rows[index.row()][index.column()]);
    }
    if (role == AlignmentRole) {
        const auto column = static_cast<std::size_t>(index.column());
        const auto alignment = column < table_.alignments.size() ? table_.alignments[column] : 'l';
        return static_cast<int>(alignment == 'r'   ? Qt::AlignRight
                                : alignment == 'c' ? Qt::AlignHCenter
                                                   : Qt::AlignLeft);
    }
    return {};
}

QHash<int, QByteArray> MarkdownTableModel::roleNames() const
{
    return {{Qt::DisplayRole, "display"}, {AlignmentRole, "cellAlignment"}};
}
} // namespace foluma::quick
