#include "document_blocks.hpp"
#include "document_session.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>
#include <foluma/block_document.hpp>
#include <string_view>
#include <unordered_set>

namespace foluma::quick
{
namespace
{
// The list marker and box of a checklist item, e.g. "- [x] ".
const QRegularExpression checkMarker(R"(^ {0,3}[-*+][ \t]+\[([ xX])\][ \t]?)");
// The layout line the parser attaches to an image block.
const QRegularExpression imageMarker(R"(\r?\n[ \t]*<!-- foluma-image:([^\n]*) -->[ \t]*$)");
// An inline image up to its title, then the title in any of its three quotes.
// shortcut: a target in <> or with a space has no caption, as the host does not show such an image either.
const QRegularExpression imageTitle(
    R"rx(^([ \t]*!\[[^\]\n]*\]\([^()\s]+)(?:[ \t]+(?:"((?:\\.|[^"\\\n])*)"|'((?:\\.|[^'\\\n])*)'|\(((?:\\.|[^()\\\n])*)\)))?[ \t]*\))rx");
QString imageCaption(const QString &markdown)
{
    static const QRegularExpression escape(R"(\\([!-/:-@\[-`{-~]))");
    const auto found = imageTitle.match(markdown);
    return (found.captured(2) + found.captured(3) + found.captured(4)).replace(escape, QStringLiteral("\\1"));
}
QString imageSetting(const QString &markdown, const QString &key)
{
    static const QRegularExpression setting(R"(\b(width|align)=([a-z0-9]+))");
    auto settings = setting.globalMatch(imageMarker.match(markdown).captured(1));
    while (settings.hasNext()) {
        const auto found = settings.next();
        if (found.captured(1) == key) {
            return found.captured(2);
        }
    }
    return {};
}
std::string_view extensionType(const Block &block)
{
    const auto &extension = block.extension;
    return extension ? std::string_view(extension->type) : std::string_view{};
}
} // namespace
DocumentBlocks::DocumentBlocks(DocumentSession &owner) : QAbstractListModel(&owner), owner_(owner)
{
    sync();
}
int DocumentBlocks::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}
QString DocumentBlocks::content(const Row &row)
{
    if (row.block.type == "check") {
        return QString(row.text).remove(checkMarker);
    }
    if (row.block.type == "paragraph" && row.text.trimmed().isEmpty()) {
        return {};
    }
    if (row.block.type != "heading" && row.block.type != "task") {
        return row.text;
    }
    static const QRegularExpression atx(R"(^ {0,3}#{1,6}(?:[ \t]+|$)|[ \t]+#+[ \t]*$|[ \t]+$)");
    return QString(row.text).remove(atx);
}
QVariant DocumentBlocks::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    const auto &row = rows_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case Id:
        return QString::fromStdString(row.block.id);
    case Type:
        return QString::fromStdString(row.block.type);
    case Level:
        return row.block.level;
    case Text:
        return row.text;
    case Content:
        return content(row);
    case TaskId:
        return QString::fromStdString(row.block.taskId);
    case Checked:
        return row.block.type == "check" &&
               checkMarker.match(row.text).captured(1).compare(u"x", Qt::CaseInsensitive) == 0;
    case ImageWidth:
        return row.block.type == "image" ? imageSetting(row.text, "width").toInt() : 0;
    case ImageAlign: {
        const auto align = row.block.type == "image" ? imageSetting(row.text, "align") : QString{};
        return align.isEmpty() ? QStringLiteral("left") : align;
    }
    case ImageCaption:
        return row.block.type == "image" ? imageCaption(row.text) : QString{};
    case ExtensionType:
        return row.extensionType;
    case ExtensionText:
        return row.extensionText;
    case BlockProperties:
        return row.properties;
    default:
        return {};
    }
}
QHash<int, QByteArray> DocumentBlocks::roleNames() const
{
    return {
        {Id, "blockId"},
        {Type, "blockType"},
        {Level, "level"},
        {Text, "markdown"},
        {Content, "content"},
        {TaskId, "taskId"},
        {Checked, "checked"},
        {ImageWidth, "imageWidth"},
        {ImageAlign, "imageAlign"},
        {ImageCaption, "imageCaption"},
        {ExtensionType, "extensionType"},
        {ExtensionText, "extensionText"},
        {BlockProperties, "blockProperties"},
    };
}
int DocumentBlocks::sectionNumber(const QString &taskId) const
{
    int number = 0;
    for (const auto &row : rows_) {
        if (row.block.type == "task") {
            ++number;
            if (row.block.taskId == taskId.toStdString()) {
                return number;
            }
        }
    }
    return 0;
}
bool DocumentBlocks::editable() const
{
    return owner_.session()->editable();
}
std::vector<DocumentBlocks::Row> DocumentBlocks::current() const
{
    std::vector<Row> result;
    const auto &state = owner_.session()->state();
    if (!owner_.session()->editable()) {
        return result;
    }
    if (const auto *document = dynamic_cast<const BlockDocument *>(state.model.get())) {
        result.reserve(document->blocks.size());
        for (const auto &node : document->blocks) {
            const auto json = QByteArray::fromStdString(node.properties.dump());
            Row row;
            row.block.id = node.id;
            row.block.type = "view-source";
            row.text = QString::fromStdString(node.properties.dump(2));
            const auto view = QJsonDocument::fromJson(json);
            if (view.isObject()) {
                row.extensionType = QString::fromStdString(node.type);
                row.properties = view.object().toVariantMap();
            } // Otherwise the original JSON remains visible as a read-only source block.
            result.push_back(std::move(row));
        }
        return result;
    }
    result.reserve(state.blocks.size());
    for (const auto &block : state.blocks) {
        result.push_back({
            .block = block,
            .text = QString::fromUtf8(std::string_view(state.source).substr(block.begin, block.end - block.begin)),
            .extensionText = block.extension ? QString::fromUtf8(block.extension->text(state.source)) : QString{},
            .extensionType = QString::fromUtf8(extensionType(block)),
            .properties = {},
        });
    }
    return result;
}
void DocumentBlocks::sync()
{
    auto next = current();
    const auto id = [](const Row &row) -> const std::string & { return row.block.id; };
    // Typing and undo usually retain the same identities in order. When structure changes,
    // index the new IDs once rather than scanning the document per old row.
    if (!rows_.empty() && !std::ranges::equal(rows_, next, {}, id, id)) {
        std::unordered_set<std::string_view> incoming;
        incoming.reserve(next.size());
        for (const auto &row : next) {
            incoming.insert(id(row));
        }
        for (auto i = static_cast<int>(rows_.size()) - 1; i >= 0; --i) {
            if (!incoming.contains(id(rows_[static_cast<std::size_t>(i)]))) {
                beginRemoveRows({}, i, i);
                rows_.erase(rows_.begin() + i);
                endRemoveRows();
            }
        }
    }
    for (std::size_t i = 0; i < next.size(); ++i) {
        const auto row = static_cast<int>(i);
        const auto found = std::find_if(rows_.begin() + static_cast<std::ptrdiff_t>(std::min(i, rows_.size())),
                                        rows_.end(), [&](const Row &r) { return r.block.id == next[i].block.id; });
        if (found == rows_.end()) {
            beginInsertRows({}, row, row);
            rows_.insert(rows_.begin() + row, next[i]);
            endInsertRows();
            continue;
        }
        if (const auto from = static_cast<int>(found - rows_.begin()); from != row) {
            beginMoveRows({}, from, from, {}, row);
            auto moved = std::move(rows_[static_cast<std::size_t>(from)]);
            rows_.erase(rows_.begin() + from);
            rows_.insert(rows_.begin() + row, std::move(moved));
            endMoveRows();
        }
        auto &existing = rows_.at(i);
        auto &incoming = next.at(i);
        const bool changed =
            existing.text != incoming.text || existing.block.type != incoming.block.type ||
            existing.block.level != incoming.block.level || existing.block.taskId != incoming.block.taskId ||
            existing.extensionType != incoming.extensionType || existing.properties != incoming.properties;
        existing = std::move(incoming);
        if (changed) {
            emit dataChanged(index(row), index(row));
        }
    }
    if (editable_ != editable()) {
        editable_ = editable();
        emit editableChanged();
    }
}
int DocumentBlocks::indexOf(const QString &id) const
{
    const auto key = id.toStdString();
    const auto it = std::ranges::find(rows_, key, [](const Row &r) { return r.block.id; });
    return it == rows_.end() ? -1 : static_cast<int>(it - rows_.begin());
}
QString DocumentBlocks::idAt(int row) const
{
    return row >= 0 && row < rowCount() ? QString::fromStdString(rows_[static_cast<std::size_t>(row)].block.id)
                                        : QString{};
}
QVariantMap DocumentBlocks::block(const QString &id) const
{
    return blockAt(indexOf(id));
}
QVariantMap DocumentBlocks::blockAt(int row) const
{
    const auto item = index(row);
    if (!item.isValid()) {
        return {};
    }
    QVariantMap result;
    const auto names = roleNames();
    for (auto it = names.begin(); it != names.end(); ++it) {
        result.insert(QString::fromUtf8(it.value()), data(item, it.key()));
    }
    return result;
}
bool DocumentBlocks::submit(const char *operation, const QString &id, const QString &value, qulonglong expected)
{
    return owner_.submit({{owner_.session()->state().documentId, id.toStdString(), operation, value.toStdString()}},
                         expected);
}
QString DocumentBlocks::markdown(const Row &target, const QString &content)
{
    if (target.block.type == "heading" || target.block.type == "task") {
        // A heading stays one line; its level comes from the block, not from the editor.
        return QString(target.block.level, u'#') + u' ' + content.simplified();
    }
    if (target.block.type == "check") {
        return checkMarker.match(target.text).captured(0) + content;
    }
    if (target.block.type == "paragraph") {
        // Indented text would become code, or a part of the list above.
        static const QRegularExpression indent(R"(^[ \t]+)");
        return QString(content).remove(indent);
    }
    return content;
}
bool DocumentBlocks::setContent(const QString &id, const QString &text, qulonglong expected)
{
    return setContents({{id, text}}, expected);
}
bool DocumentBlocks::setExtensionText(const QString &id, const QString &text, qulonglong expected)
{
    return submit("block.extensionText", id, text, expected);
}
bool DocumentBlocks::setBlockProperty(const QString &id, const QString &key, const QJsonValue &value,
                                      qulonglong expected)
{
    if (value.isUndefined()) {
        return false;
    }
    const auto array = QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    return owner_.submit({{owner_.session()->state().documentId, id.toStdString(), "block.property",
                           array.mid(1, array.size() - 2).toStdString(), key.toStdString()}},
                         expected);
}
bool DocumentBlocks::setContents(const QVariantMap &contents, qulonglong expected)
{
    std::vector<Edit> edits;
    for (auto it = contents.begin(); it != contents.end(); ++it) {
        const auto row = indexOf(it.key());
        if (row < 0) {
            return false;
        }
        const auto &target = rows_[static_cast<std::size_t>(row)];
        if (const auto text = markdown(target, it.value().toString()); text != target.text) {
            edits.push_back(
                {owner_.session()->state().documentId, it.key().toStdString(), "block.text", text.toStdString()});
        }
    }
    return edits.empty() || owner_.submit(edits, expected);
}
QString DocumentBlocks::insertAfter(const QString &id, const QString &markdown, qulonglong expected)
{
    const auto row = id.isEmpty() ? rowCount() - 1 : indexOf(id);
    if ((!id.isEmpty() && row < 0) || !submit("block.insertAfter", id, markdown, expected)) {
        return {};
    }
    // Ids carry over, so the new block sits right after the target (or last when appending).
    return idAt(row + 1);
}
bool DocumentBlocks::replaceRange(const QString &first, const QString &markdown, const QStringList &removed,
                                  qulonglong expected)
{
    const auto documentId = owner_.session()->state().documentId;
    std::vector<Edit> edits;
    if (markdown.trimmed().isEmpty()) {
        edits.push_back({documentId, first.toStdString(), "block.remove", std::string()});
    }
    else {
        edits.push_back({documentId, first.toStdString(), "block.text", markdown.toStdString()});
    }
    for (const auto &id : removed) {
        edits.push_back({documentId, id.toStdString(), "block.remove", std::string()});
    }
    return owner_.submit(edits, expected);
}
bool DocumentBlocks::setImageLayout(const QString &id, int width, const QString &align, qulonglong expected)
{
    const auto row = indexOf(id);
    if (row < 0 || rows_[static_cast<std::size_t>(row)].block.type != "image" || width < 0 || width > 9999 ||
        (align != "left" && align != "center" && align != "right")) {
        return false;
    }
    auto markdown = rows_[static_cast<std::size_t>(row)].text;
    markdown.remove(imageMarker);
    QStringList settings;
    if (width > 0) {
        settings << QStringLiteral("width=%1").arg(width);
    }
    if (align != "left") {
        settings << QStringLiteral("align=") + align;
    }
    if (!settings.isEmpty()) {
        markdown += QStringLiteral("\n<!-- foluma-image: ") + settings.join(u' ') + QStringLiteral(" -->");
    }
    return submit("block.text", id, markdown, expected);
}
bool DocumentBlocks::setImageCaption(const QString &id, const QString &caption, qulonglong expected)
{
    const auto row = indexOf(id);
    if (row < 0 || rows_[static_cast<std::size_t>(row)].block.type != "image") {
        return false;
    }
    auto markdown = rows_[static_cast<std::size_t>(row)].text;
    const auto found = imageTitle.match(markdown);
    if (!found.hasMatch()) {
        return false;
    }
    auto title = caption.simplified();
    if (title == imageCaption(markdown)) {
        return true;
    }
    title.replace(u'\\', QStringLiteral("\\\\")).replace(u'"', QStringLiteral("\\\""));
    markdown.replace(0, found.capturedLength(),
                     found.captured(1) + (title.isEmpty() ? QString{} : QStringLiteral(" \"") + title + u'"') + u')');
    return submit("block.text", id, markdown, expected);
}
bool DocumentBlocks::setChecked(const QString &id, bool checked, qulonglong expected)
{
    const auto row = indexOf(id);
    if (row < 0 || rows_[static_cast<std::size_t>(row)].block.type != "check") {
        return false;
    }
    auto markdown = rows_[static_cast<std::size_t>(row)].text;
    const auto box = checkMarker.match(markdown).capturedStart(1);
    markdown[box] = checked ? u'x' : u' ';
    return submit("block.text", id, markdown, expected);
}
bool DocumentBlocks::move(const QString &id, const QString &target, qulonglong expected)
{
    return submit("block.move", id, target, expected);
}
bool DocumentBlocks::remove(const QStringList &ids, qulonglong expected)
{
    std::vector<Edit> edits;
    for (const auto &id : ids) {
        edits.push_back({owner_.session()->state().documentId, id.toStdString(), "block.remove", std::string()});
    }
    return !edits.empty() && owner_.submit(edits, expected);
}
} // namespace foluma::quick
