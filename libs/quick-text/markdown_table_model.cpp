#include "markdown_table_model.hpp"
#include <QFontMetricsF>
#include <algorithm>
#include <numeric>

namespace foluma::quick
{
namespace
{
constexpr int AlignmentRole = Qt::UserRole + 1;
struct Cell
{
    qsizetype start = 0;
    qsizetype size = 0;
};
// The cells written on one line, without the spaces around them. Only a backslash keeps a pipe in a cell.
std::vector<Cell> cellsOf(const QString &line)
{
    std::vector<Cell> cells;
    qsizetype at = 0, end = line.size();
    const auto add = [&](qsizetype from, qsizetype to) {
        while (from < to && line[from].isSpace()) {
            ++from;
        }
        while (to > from && line[to - 1].isSpace()) {
            --to;
        }
        cells.push_back({from, to - from});
    };
    while (at < end && line[at].isSpace()) {
        ++at;
    }
    while (end > at && line[end - 1].isSpace()) {
        --end;
    }
    if (at < end && line[at] == '|') {
        ++at;
    }
    auto start = at;
    for (; at < end; ++at) {
        if (line[at] == '\\' && at + 1 < end && line[at + 1] == '|') {
            ++at;
        }
        else if (line[at] == '|') {
            add(start, at);
            start = at + 1;
        }
    }
    if (start < end) {
        add(start, end);
    }
    return cells;
}
QStringList textsOf(const QString &line, int columns)
{
    QStringList texts;
    for (const auto &cell : cellsOf(line)) {
        texts << line.mid(cell.start, cell.size);
    }
    while (texts.size() < columns) {
        texts << QString();
    }
    return texts;
}
QString lineOf(const QStringList &texts)
{
    return "| " + texts.join(" | ") + " |";
}
// The delimiter is the second line.
int lineAt(int row)
{
    return row ? row + 1 : 0;
}
} // namespace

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
        return alignment(index.column());
    }
    return {};
}

QString MarkdownTableModel::cellSource(int row, int column) const
{
    const auto line = source_.split('\n').value(lineAt(row));
    return textsOf(line, columnCount()).value(column).replace("\\|", "|");
}
QString MarkdownTableModel::withCell(int row, int column, const QString &text) const
{
    auto lines = source_.split('\n');
    if (row < 0 || column < 0 || column >= columnCount() || lineAt(row) >= lines.size()) {
        return source_;
    }
    auto written = text.simplified();
    written.replace('|', "\\|");
    auto &line = lines[lineAt(row)];
    const auto cells = cellsOf(line);
    if (column < int(cells.size()) && cells[column].size) {
        // The rest of the line keeps the spaces its writer lined it up with.
        line.replace(cells[column].start, cells[column].size, written);
    }
    else {
        auto texts = textsOf(line, columnCount());
        texts[column] = written;
        line = lineOf(texts);
    }
    return lines.join('\n');
}
QString MarkdownTableModel::withRowAfter(int row) const
{
    auto lines = source_.split('\n');
    lines.insert(std::clamp<qsizetype>(lineAt(row) + (row ? 1 : 2), 0, lines.size()),
                 lineOf(QStringList(columnCount(), QString())));
    return lines.join('\n');
}
QString MarkdownTableModel::withColumnAfter(int column) const
{
    auto lines = source_.split('\n');
    for (int i = 0; i < lines.size() && i <= rowCount(); ++i) {
        auto texts = textsOf(lines[i], columnCount());
        texts.insert(column + 1, i == 1 ? QStringLiteral("---") : QString());
        lines[i] = lineOf(texts);
    }
    return lines.join('\n');
}
int MarkdownTableModel::alignment(int column) const
{
    const auto at = static_cast<std::size_t>(column);
    const auto written = column >= 0 && at < table_.alignments.size() ? table_.alignments[at] : 'l';
    return static_cast<int>(written == 'r' ? Qt::AlignRight : written == 'c' ? Qt::AlignHCenter : Qt::AlignLeft);
}
QString MarkdownTableModel::withAlignment(int column, int alignment) const
{
    auto lines = source_.split('\n');
    if (column < 0 || column >= columnCount() || lines.size() < 2) {
        return source_;
    }
    const auto cells = cellsOf(lines[1]);
    if (column >= int(cells.size())) {
        return source_;
    }
    // As wide as it was, so a lined-up table stays lined up.
    QString rule(std::max<qsizetype>(3, cells[column].size), '-');
    if (alignment != Qt::AlignRight) {
        rule.front() = ':';
    }
    if (alignment != Qt::AlignLeft) {
        rule.back() = ':';
    }
    lines[1].replace(cells[column].start, cells[column].size, rule);
    return lines.join('\n');
}
QString MarkdownTableModel::withoutEmpty(int row, int column) const
{
    if (row < 0 || row >= rowCount() || column < 0 || column >= columnCount()) {
        return {};
    }
    auto lines = source_.split('\n');
    const auto empty = [](const QString &text) { return text.isEmpty(); };
    if (row > 0 && std::ranges::all_of(textsOf(lines.value(lineAt(row)), columnCount()), empty)) {
        lines.removeAt(lineAt(row));
        return lines.join('\n');
    }
    if (columnCount() < 2) {
        return {};
    }
    for (int i = 0; i < lines.size() && i <= rowCount(); ++i) {
        auto texts = textsOf(lines[i], columnCount());
        if (i != 1 && !texts[column].isEmpty()) {
            return {};
        }
        texts.removeAt(column);
        lines[i] = lineOf(texts);
    }
    return lines.join('\n');
}
QVariantMap MarkdownTableModel::measure(qreal width, const QFont &cell, const QFont &header, qreal horizontalPadding,
                                        qreal verticalPadding) const
{
    // A narrower column than this breaks most words.
    constexpr qreal narrowest = 112;
    const QFontMetricsF cellMetrics(cell), headerMetrics(header);
    const auto text = [&](int row, int column) { return QString::fromUtf8(table_.rows[row][column]); };
    std::vector<qreal> columns(columnCount(), 48), least(columnCount());
    for (int column = 0; column < columnCount(); ++column) {
        for (int row = 0; row < rowCount(); ++row) {
            const auto &metrics = row ? cellMetrics : headerMetrics;
            columns[column] = std::max(columns[column],
                                       std::ceil(metrics.horizontalAdvance(text(row, column))) + 2 + horizontalPadding);
        }
        least[column] = std::min(columns[column], narrowest);
    }
    const auto wanted = std::accumulate(columns.begin(), columns.end(), 0.0);
    const auto needed = std::accumulate(least.begin(), least.end(), 0.0);
    for (std::size_t i = 0; i < columns.size(); ++i) {
        if (wanted <= width) {
            columns[i] *= width / wanted;
        }
        else {
            // Short columns stay whole; long ones share what is left and wrap.
            columns[i] = least[i] + (columns[i] - least[i]) * std::max(0.0, width - needed) / (wanted - needed);
        }
    }
    QVariantList columnSizes, rowSizes;
    qreal height = 0;
    for (const auto column : columns) {
        columnSizes << column;
    }
    for (int row = 0; row < rowCount(); ++row) {
        const auto &metrics = row ? cellMetrics : headerMetrics;
        qreal tallest = metrics.height();
        for (int column = 0; column < columnCount(); ++column) {
            const QRectF space(0, 0, std::max(1.0, columns[column] - horizontalPadding), 1e6);
            const int wrap = Qt::TextWordWrap | Qt::TextWrapAnywhere;
            tallest = std::max(tallest, metrics.boundingRect(space, wrap, text(row, column)).height());
        }
        rowSizes << std::ceil(tallest + verticalPadding);
        height += rowSizes.back().toReal();
    }
    return {{"columns", columnSizes}, {"rows", rowSizes}, {"height", height}};
}

QHash<int, QByteArray> MarkdownTableModel::roleNames() const
{
    return {{Qt::DisplayRole, "display"}, {AlignmentRole, "cellAlignment"}};
}
} // namespace foluma::quick
