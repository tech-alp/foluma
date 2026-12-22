#include "live_markdown.hpp"
#include <QFontMetricsF>
#include <QTextBlock>
#include <QTextBoundaryFinder>
#include <QTextCursor>
#include <QTextDocument>
#include <algorithm>
#include <cctype>
#include <markdown_ast.hpp>
#include <memory>

namespace foluma::quick
{
namespace
{
constexpr qreal itemIndent = 26;
// FOUR-PER-EM SPACE: lines may wrap at it, and nobody types it.
constexpr QChar softBreak(0x2005);
bool isPunctuation(QChar value)
{
    return value.unicode() < 128 && std::ispunct(value.unicode());
}
// Two spaces or an unescaped backslash before a line end keep the break.
bool isHardBreak(const QString &text, qsizetype lineEnd)
{
    auto slash = lineEnd;
    while (slash > 0 && text[slash - 1] == '\\') {
        --slash;
    }
    return (lineEnd - slash) % 2 || (lineEnd > 1 && text[lineEnd - 1] == ' ' && text[lineEnd - 2] == ' ');
}
using Ast = std::unique_ptr<cmark_node, decltype(&cmark_node_free)>;
Ast parseSource(const QByteArray &source)
{
    return parseMarkdownAst({source.constData(), std::size_t(source.size())});
}
bool isOneParagraph(const Ast &root)
{
    const auto node = root ? cmark_node_first_child(root.get()) : nullptr;
    return node && !cmark_node_next(node) && cmark_node_get_type(node) == CMARK_NODE_PARAGRAPH;
}
// What a parse says apart from line ends and the spaces around them.
QByteArray outline(const Ast &root)
{
    QByteArray out;
    const std::unique_ptr<cmark_iter, decltype(&cmark_iter_free)> iter(cmark_iter_new(root.get()), cmark_iter_free);
    for (auto event = cmark_iter_next(iter.get()); event != CMARK_EVENT_DONE; event = cmark_iter_next(iter.get())) {
        const auto node = cmark_iter_get_node(iter.get());
        const auto type = cmark_node_get_type(node);
        if (type == CMARK_NODE_TEXT) {
            out += QByteArray(cmark_node_get_literal(node)).replace(' ', "");
        }
        else if (type != CMARK_NODE_SOFTBREAK && type != CMARK_NODE_LINEBREAK) {
            out += '<' + QByteArray::number(int(event)) + cmark_node_get_type_string(node);
            out += type == CMARK_NODE_CODE ? QByteArray(cmark_node_get_literal(node)) : QByteArray();
        }
    }
    return out;
}
} // namespace
LiveMarkdown::LiveMarkdown(QObject *parent) : QSyntaxHighlighter(parent)
{
    connect(this, &LiveMarkdown::styleChanged, this, &LiveMarkdown::refresh);
}
LiveMarkdown::~LiveMarkdown()
{
    // The base destructor clears its formats, and the document reports that to this half-destroyed object.
    disconnect(changeConnection_);
    disconnect(changedConnection_);
}
void LiveMarkdown::attach(QTextDocument *value)
{
    disconnect(changeConnection_);
    disconnect(changedConnection_);
    dirty_ = true;
    if (value) {
        // Connected before QSyntaxHighlighter's own slot, so it never formats with an old parse.
        changeConnection_ = connect(value, &QTextDocument::contentsChange, this, [this](int, int removed, int added) {
            if (removed || added) {
                dirty_ = edited_ = true;
            }
        });
    }
    setDocument(value);
    if (value) {
        changedConnection_ = connect(value, &QTextDocument::contentsChanged, this, [this] {
            // Formatting emits this signal too; only text edits matter here.
            if (edited_ && !updating_) {
                update(document()->blockCount() > 1);
            }
        });
    }
}
void LiveMarkdown::setQuickDocument(QQuickTextDocument *value)
{
    if (quickDocument_ == value) {
        return;
    }
    disconnect(documentConnection_);
    quickDocument_ = value;
    attach(value ? value->textDocument() : nullptr);
    if (value) {
        documentConnection_ = connect(value, &QQuickTextDocument::textDocumentChanged, this,
                                      [this] { attach(quickDocument_ ? quickDocument_->textDocument() : nullptr); });
    }
    emit quickDocumentChanged();
}
void LiveMarkdown::refresh()
{
    dirty_ = true;
    if (document() && !document()->isEmpty()) {
        update(true);
    }
}
// `all` formats every line again: one edited line can change how the others read.
void LiveMarkdown::update(bool all)
{
    updating_ = true;
    parse();
    if (all) {
        rehighlight();
    }
    indentItems();
    updating_ = edited_ = false;
    publish();
}
void LiveMarkdown::setCaret(int value)
{
    if (caret_ == value) {
        return;
    }
    const auto before = caret_;
    caret_ = value;
    if (document()) {
        parse();
        int formatted = -1;
        for (const auto &part : parts_) {
            if (part.holds(before) == part.holds(caret_)) {
                continue;
            }
            const auto line = document()->findBlock(part.start);
            if (line.isValid() && line.blockNumber() != formatted) {
                formatted = line.blockNumber();
                rehighlightBlock(line);
            }
        }
        publish();
    }
    emit caretChanged();
}
bool LiveMarkdown::hidden(int position) const
{
    return position >= 0 && position < int(styles_.size()) && (styles_[position] & Hidden);
}
int LiveMarkdown::snap(int position, bool end) const
{
    if (end) {
        while (position > 0 && hidden(position - 1)) {
            --position;
        }
    }
    else {
        while (hidden(position)) {
            ++position;
        }
    }
    return position;
}
int LiveMarkdown::step(int position, int direction) const
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text_);
    finder.setPosition(snap(position, direction < 0));
    return int(direction < 0 ? finder.toPreviousBoundary() : finder.toNextBoundary());
}
QString LiveMarkdown::fromSource(const QString &source) const
{
    auto text = source;
    if (kind_ != "paragraph" || source.contains(softBreak)) {
        return text;
    }
    for (qsizetype i = 1; i < text.size(); ++i) {
        if (text[i] == '\n' && !isHardBreak(text, i)) {
            text[i] = softBreak;
        }
    }
    return text;
}
QString LiveMarkdown::toSource(const QString &text) const
{
    return kind_ == "paragraph" ? QString(text).replace(softBreak, '\n') : text;
}
QString LiveMarkdown::source()
{
    parse();
    return paragraph_ ? toSource(text_) : QString(text_).replace(softBreak, ' ');
}
void LiveMarkdown::parse()
{
    if (!dirty_ || !document()) {
        return;
    }
    dirty_ = false;
    text_ = document()->toPlainText();
    styles_.assign(text_.size(), 0);
    parts_.clear();
    const bool heading = kind_ == "heading", list = kind_ == "list";
    parsedExact_ = heading || list || kind_ == "paragraph";
    paragraph_ = true;
    if (!parsedExact_ || text_.isEmpty()) {
        return;
    }
    // A heading's text is parsed as a heading, so "1. Setup" does not become a list.
    const QByteArray prefix = heading ? "# " : "";
    // A paragraph is read as one line: line ends count as spaces there, and cmark's positions are not
    // reliable after indented lines, hard breaks and code that wraps.
    auto flat = text_;
    if (!heading && !list) {
        for (qsizetype i = 0; i < flat.size(); ++i) {
            if (flat[i] == '\n' && i > 0 && flat[i - 1] == '\\') {
                flat[i - 1] = ' ';
            }
            if (flat[i] == '\n' || flat[i] == softBreak) {
                flat[i] = ' ';
            }
        }
    }
    const auto source = prefix + flat.toUtf8();
    // UTF-16 position of every byte, and the first byte of every line.
    std::vector<int> positions;
    std::vector<int> lines{0};
    positions.reserve(source.size() + 1);
    int position = -int(prefix.size());
    for (qsizetype i = 0; i < source.size(); ++i) {
        const auto byte = static_cast<unsigned char>(source[i]);
        if ((byte & 0xc0) == 0x80) {
            positions.push_back(position);
            continue;
        }
        positions.push_back(position);
        position += byte >= 0xf0 ? 2 : 1;
        if (byte == '\n') {
            lines.push_back(int(i) + 1);
        }
    }
    positions.push_back(position);
    const auto root = parseSource(source);
    if (flat != text_) {
        const auto written = parseSource(toSource(text_).toUtf8());
        paragraph_ = isOneParagraph(written);
        parsedExact_ = paragraph_ && root && outline(written) == outline(root);
    }
    const auto at = [&](int line, int column) {
        if (line < 1 || line > int(lines.size())) {
            return -1;
        }
        const auto byte = lines[line - 1] + column - 1;
        return byte >= 0 && byte < int(positions.size()) ? positions[byte] : -1;
    };
    const auto startOf = [&](cmark_node *node) {
        return at(cmark_node_get_start_line(node), cmark_node_get_start_column(node));
    };
    const auto endOf = [&](cmark_node *node) {
        return at(cmark_node_get_end_line(node), cmark_node_get_end_column(node) + 1);
    };
    // Marks a part whose markup is hidden; what the part shows is cleared again by its text.
    const auto open = [&](int start, int end, unsigned char style) {
        for (int i = start; i < end; ++i) {
            styles_[i] |= style | Hidden;
        }
        if (!parts_.empty() && !parts_.back().depth && start <= parts_.back().end) {
            parts_.back().end = std::max(parts_.back().end, end);
        }
        else {
            parts_.push_back({start, end});
        }
    };
    const auto valid = [&](int start, int end) { return start >= 0 && end >= start && end <= int(text_.size()); };
    const auto text = [&](cmark_node *node) {
        const auto literal = QString::fromUtf8(cmark_node_get_literal(node));
        int raw = startOf(node);
        if (!valid(raw, raw)) {
            return false;
        }
        std::vector<int> escapes;
        const int first = raw;
        for (const auto value : literal) {
            if (raw + 1 < flat.size() && flat[raw] == '\\' && isPunctuation(flat[raw + 1])) {
                escapes.push_back(raw++);
            }
            if (raw >= flat.size() || flat[raw] != value) {
                return false;
            }
            ++raw;
        }
        // Left over text means the literal is not what was written, as in "&amp;" read as "&".
        if (const int end = endOf(node); end > raw && !QStringView(flat).mid(raw, end - raw).trimmed().isEmpty()) {
            return false;
        }
        for (int i = first; i < raw; ++i) {
            styles_[i] &= ~Hidden;
        }
        for (const auto escape : escapes) {
            open(escape, escape + 1, 0);
        }
        return true;
    };
    const auto code = [&](cmark_node *node) {
        const auto literal = QString::fromUtf8(cmark_node_get_literal(node));
        const int inner = startOf(node);
        if (!valid(inner, inner)) {
            return false;
        }
        int ticks = 0;
        while (inner - ticks > 0 && text_[inner - ticks - 1] == '`') {
            ++ticks;
        }
        // CommonMark strips one space next to the backticks on each side.
        const int pad = QStringView(flat).mid(inner).startsWith(literal) ? 0 : 1;
        const int shown = inner + pad, end = shown + int(literal.size()) + pad + ticks;
        if (!ticks || end > text_.size() || QStringView(flat).mid(shown, literal.size()) != literal ||
            text_[end - 1] != '`') {
            return false;
        }
        open(inner - ticks, end, Code);
        for (int i = shown; i < shown + literal.size(); ++i) {
            styles_[i] &= ~Hidden;
        }
        return true;
    };
    const auto inlines = [&](const auto &self, cmark_node *parent) -> void {
        for (auto node = cmark_node_first_child(parent); node; node = cmark_node_next(node)) {
            const auto type = cmark_node_get_type(node);
            const bool struck = std::string_view(cmark_node_get_type_string(node)) == "strikethrough";
            bool shown = false;
            if (type == CMARK_NODE_TEXT) {
                shown = text(node);
            }
            else if (type == CMARK_NODE_CODE) {
                shown = code(node);
            }
            else if (type == CMARK_NODE_STRONG || type == CMARK_NODE_EMPH || type == CMARK_NODE_LINK || struck) {
                const int start = startOf(node), end = endOf(node);
                if (valid(start, end)) {
                    open(start, end,
                         struck                      ? Struck
                         : type == CMARK_NODE_STRONG ? Bold
                         : type == CMARK_NODE_EMPH   ? Italic
                                                     : Link);
                    shown = true;
                    self(self, node);
                }
            }
            if (!shown) {
                // Never hide what could not be placed: show this part as it is written.
                parsedExact_ = false;
                const int start = startOf(node), end = endOf(node);
                if (valid(start, end)) {
                    for (int i = start; i < end; ++i) {
                        styles_[i] &= ~Hidden;
                    }
                }
            }
        }
    };
    int itemLines = 0;
    const auto items = [&](const auto &self, cmark_node *node, int depth) -> void {
        int number = cmark_node_get_list_start(node);
        const bool ordered = cmark_node_get_list_type(node) == CMARK_ORDERED_LIST;
        for (auto item = cmark_node_first_child(node); item; item = cmark_node_next(item), ++number) {
            const int line = cmark_node_get_start_line(item);
            const int lineStart = at(line, 1);
            auto child = cmark_node_first_child(item);
            const bool own =
                child && cmark_node_get_type(child) == CMARK_NODE_PARAGRAPH && cmark_node_get_start_line(child) == line;
            int textStart = own ? startOf(child) : -1;
            if (!child) {
                const auto lineEnd = text_.indexOf('\n', lineStart);
                textStart = int(lineEnd < 0 ? text_.size() : lineEnd);
            }
            if (!valid(lineStart, textStart) || textStart == lineStart) {
                parsedExact_ = false;
                continue;
            }
            ++itemLines;
            auto label = ordered ? QString::number(number) + '.' : QStringLiteral("•");
            if (own) {
                inlines(inlines, child);
                const auto box = QStringView(text_).mid(textStart, 4);
                if (box == u"[ ] " || box == u"[x] " || box == u"[X] ") {
                    label = box[1] == ' ' ? QStringLiteral("☐") : QStringLiteral("☑");
                    textStart += 4;
                }
                child = cmark_node_next(child);
            }
            for (int i = lineStart; i < textStart; ++i) {
                styles_[i] = Hidden;
            }
            parts_.push_back({lineStart, textStart, label, depth});
            for (; child; child = cmark_node_next(child)) {
                if (cmark_node_get_type(child) == CMARK_NODE_LIST) {
                    self(self, child, depth + 1);
                }
                else {
                    parsedExact_ = false;
                }
            }
        }
    };
    const auto wanted = heading ? CMARK_NODE_HEADING : list ? CMARK_NODE_LIST : CMARK_NODE_PARAGRAPH;
    for (auto node = root ? cmark_node_first_child(root.get()) : nullptr; node; node = cmark_node_next(node)) {
        if (cmark_node_get_type(node) != wanted) {
            parsedExact_ = false;
        }
        else if (list) {
            items(items, node, 1);
        }
        else {
            inlines(inlines, node);
        }
    }
    if (list || heading) {
        // Blank lines and wrapped lines need the flowing layout of the rendered view.
        parsedExact_ = parsedExact_ && int(lines.size()) == (list ? itemLines : 1);
    }
    else {
        parsedExact_ = parsedExact_ && isOneParagraph(root);
        // Spaces around a line end are not shown, and neither is the backslash of a hard break.
        for (int i = 0; paragraph_ && i < text_.size(); ++i) {
            if (text_[i] != softBreak && text_[i] != '\n') {
                continue;
            }
            if (text_[i] == '\n' && ((styles_[i] & Code) || !isHardBreak(text_, i))) {
                // Shown as a break, but it is a space.
                parsedExact_ = false;
            }
            if (hidden(i)) {
                continue;
            }
            int start = i, end = i + 1;
            if (text_[i] == '\n' && start > 0 && text_[start - 1] == '\\') {
                --start;
            }
            while (start > 0 && text_[start - 1] == ' ') {
                --start;
            }
            while (end < text_.size() && (text_[end] == ' ' || text_[end] == '\t')) {
                ++end;
            }
            for (int k = start; k < end; ++k) {
                if (k != i) {
                    styles_[k] |= Hidden;
                }
            }
            if (start < i) {
                parts_.push_back({start, i});
            }
            if (end > i + 1) {
                parts_.push_back({i + 1, end});
            }
        }
    }
    std::sort(parts_.begin(), parts_.end(), [](const Part &a, const Part &b) { return a.start < b.start; });
}
void LiveMarkdown::indentItems()
{
    std::vector<qreal> margins(document()->blockCount(), 0);
    for (const auto &part : parts_) {
        if (part.depth) {
            margins[document()->findBlock(part.start).blockNumber()] = itemIndent * part.depth;
        }
    }
    QTextCursor cursor(document());
    bool changed = false;
    for (int i = 0; i < int(margins.size()); ++i) {
        const auto line = document()->findBlockByNumber(i);
        auto format = line.blockFormat();
        if (format.leftMargin() == margins[i]) {
            continue;
        }
        if (!changed) {
            // The indent belongs to the typing that caused it, so one undo reverts both.
            cursor.joinPreviousEditBlock();
            changed = true;
        }
        format.setLeftMargin(margins[i]);
        cursor.setPosition(line.position());
        cursor.setBlockFormat(format);
    }
    if (changed) {
        cursor.endEditBlock();
    }
}
void LiveMarkdown::publish()
{
    QVariantList markers;
    for (const auto &part : parts_) {
        if (part.depth && !part.holds(caret_)) {
            markers.push_back(QVariantMap{{"position", part.end}, {"label", part.label}});
        }
    }
    if (markers != markers_) {
        markers_ = markers;
        emit markersChanged();
    }
    if (exact_ != parsedExact_) {
        exact_ = parsedExact_;
        emit exactChanged();
    }
}
void LiveMarkdown::highlightBlock(const QString &line)
{
    parse();
    const int offset = currentBlock().position();
    if (offset + line.size() > qsizetype(styles_.size())) {
        return;
    }
    auto part = parts_.cbegin();
    auto small = font_;
    small.setPixelSize(1);
    small.setLetterSpacing(QFont::AbsoluteSpacing, 0);
    auto full = font_;
    full.setLetterSpacing(QFont::AbsoluteSpacing, 0);
    const QFontMetricsF smallMetrics(small), fullMetrics(full);
    for (int i = 0; i < line.size(); ++i) {
        const int position = offset + i;
        const auto style = styles_[position];
        QTextCharFormat format;
        if (style & Hidden) {
            while (part != parts_.cend() && part->end <= position) {
                ++part;
            }
            if (part != parts_.cend() && part->start <= position && part->holds(caret_)) {
                format.setForeground(markupColor_);
            }
            else {
                // A negative advance takes the width away and keeps the character. The last one of a list
                // marker keeps its size, so an empty item still has the height of a line.
                const bool tall = part != parts_.cend() && part->depth && position + 1 == part->end;
                if (!tall) {
                    format.setProperty(QTextFormat::FontPixelSize, 1);
                }
                format.setForeground(Qt::transparent);
                format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
                format.setFontLetterSpacing(-(tall ? fullMetrics : smallMetrics).horizontalAdvance(line[i]));
            }
            setFormat(i, 1, format);
            continue;
        }
        if (style & Bold) {
            format.setFontWeight(QFont::Bold);
        }
        if (style & Italic) {
            format.setFontItalic(true);
        }
        if (style & Code) {
            format.setFontFamilies({monospaceFamily_});
            format.setBackground(codeBackground_);
        }
        if (style & Link) {
            format.setForeground(linkColor_);
            format.setFontUnderline(true);
        }
        if (struck_ || (style & Struck)) {
            format.setFontStrikeOut(true);
        }
        if (line[i] == softBreak && kind_ == "paragraph") {
            // As wide as a space, but small: the font may lack this character and take it from a taller one.
            format.setProperty(QTextFormat::FontPixelSize, 1);
            format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
            format.setFontLetterSpacing(fullMetrics.horizontalAdvance(' ') - smallMetrics.horizontalAdvance(line[i]));
        }
        if (!format.isEmpty()) {
            setFormat(i, 1, format);
        }
    }
}
} // namespace foluma::quick
