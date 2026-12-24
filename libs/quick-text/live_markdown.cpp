#include "live_markdown.hpp"
#include <QFontMetricsF>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextBoundaryFinder>
#include <QTextCursor>
#include <QTextDocument>
#include <algorithm>
#include <cctype>
#include <map>
#include <markdown_ast.hpp>
#include <memory>

namespace foluma::quick
{
namespace
{
constexpr qreal itemIndent = 28;
constexpr qreal itemGap = 4;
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
    // The editor moves its caret in the middle of the change; toggleFormat formats once at the end.
    if (document() && !toggling_) {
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
    spans_.clear();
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
    // An item that has no text yet cannot start below a line of text: "-" makes that line a heading there.
    // Such an item is read with a stand-in for its text, which takes no position.
    constexpr char standIn = '\x01';
    auto read = flat;
    if (list) {
        static const QRegularExpression empty(R"(^([ \t]*(?:[-*+]|\d{1,9}[.)])[ \t]{1,4})$)",
                                              QRegularExpression::MultilineOption);
        read.replace(empty, QStringLiteral("\\1") + QChar(standIn));
    }
    const auto source = prefix + read.toUtf8();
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
        position += byte >= 0xf0 ? 2 : list && byte == standIn ? 0 : 1;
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
    // Where each inline node is written. cmark places the ends of nested parts such as "**a *b***" wrongly,
    // so a part's own bounds follow from its first and last child.
    std::map<cmark_node *, std::pair<int, int>> bounds;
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
        bounds[node] = {first, raw};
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
        spans_.push_back({inner - ticks, end, shown, shown + int(literal.size()), Code});
        bounds[node] = {inner - ticks, end};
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
                    const unsigned char style = struck                      ? Struck
                                                : type == CMARK_NODE_STRONG ? Bold
                                                : type == CMARK_NODE_EMPH   ? Italic
                                                                            : Link;
                    open(start, end, style);
                    self(self, node);
                    const auto first = bounds.find(cmark_node_first_child(node));
                    const auto last = bounds.find(cmark_node_last_child(node));
                    if (first != bounds.end() && last != bounds.end()) {
                        const int size = style == Italic || style == Link ? 1 : 2;
                        const int innerStart = first->second.first, innerEnd = last->second.second;
                        const int close = style == Link ? end : innerEnd + size;
                        bounds[node] = {innerStart - size, close};
                        spans_.push_back({innerStart - size, close, innerStart, innerEnd, style,
                                          style == Link ? QString::fromUtf8(cmark_node_get_url(node)) : QString{}});
                    }
                    shown = true;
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
            const bool empty = own && (textStart == text_.size() || text_[textStart] == '\n');
            if (own) {
                if (!empty) {
                    inlines(inlines, child);
                }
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
                    continue;
                }
                // Another paragraph of the item: its indent is hidden and the margin takes its place.
                const int first = cmark_node_get_start_line(child);
                const int from = at(first, 1), to = startOf(child);
                if (cmark_node_get_type(child) != CMARK_NODE_PARAGRAPH || cmark_node_get_end_line(child) != first ||
                    !valid(from, to) || QStringView(text_).mid(from, to - from).contains('\t')) {
                    parsedExact_ = false;
                    continue;
                }
                ++itemLines;
                inlines(inlines, child);
                std::fill(styles_.begin() + from, styles_.begin() + to, Hidden);
                parts_.push_back({from, to, {}, depth});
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
        // Wrapped lines need the flowing layout of the rendered view.
        const auto written = text_.split('\n');
        const auto blankLines =
            std::ranges::count_if(written, [](const QString &line) { return line.trimmed().isEmpty(); });
        parsedExact_ = parsedExact_ && int(lines.size()) == (list ? itemLines + int(blankLines) : 1);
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
QString LiveMarkdown::shownText(int start, int end) const
{
    QString out;
    for (int i = start; i < end; ++i) {
        if (!hidden(i)) {
            out += text_[i];
        }
    }
    return out;
}
bool LiveMarkdown::styled(int start, int end, unsigned char style) const
{
    bool found = false;
    for (int i = std::max(0, start); i < std::min(end, int(styles_.size())); ++i) {
        if (hidden(i) || text_[i].isSpace()) {
            continue;
        }
        if (!(styles_[i] & style)) {
            return false;
        }
        found = true;
    }
    return found;
}
QString LiveMarkdown::linkAt(int position) const
{
    const auto found = std::ranges::find_if(
        spans_, [&](const Span &span) { return span.style == Link && position >= span.start && position < span.end; });
    return found == spans_.end() ? QString{} : found->target;
}
QStringList LiveMarkdown::formats(int start, int end) const
{
    QStringList out;
    for (const auto &[name, style] :
         {std::pair{"**", Bold}, {"*", Italic}, {"~~", Struck}, {"`", Code}, {"link", Link}}) {
        if (parsedExact_ && styled(start, end, style)) {
            out << name;
        }
    }
    return out;
}
QVariantMap LiveMarkdown::formatSource(const QString &kind, const QString &source, int start, int end,
                                       const QString &format)
{
    QTextDocument document;
    // A document reports its changes only once it has a layout.
    document.documentLayout();
    LiveMarkdown live;
    live.kind_ = kind;
    document.setPlainText(live.fromSource(source));
    live.attach(&document);
    live.parse();
    QPoint range{std::max(0, start), end < 0 ? int(live.text_.size()) : std::min(end, int(live.text_.size()))};
    const bool shown = live.parsedExact_ && !live.shownText(range.x(), range.y()).trimmed().isEmpty();
    const auto formats = live.formats(range.x(), range.y());
    if (shown && !format.isEmpty()) {
        range = live.toggleFormat(range.x(), range.y(), format);
    }
    return {{"text", live.source()}, {"start", range.x()}, {"end", range.y()}, {"formats", formats}, {"shown", shown}};
}
// Plans the change for text on one line: which characters go, and what is written before each position.
void LiveMarkdown::spanFormat(int start, int end, unsigned char style, bool remove, const QString &open,
                              const QString &close, std::vector<bool> &drop, std::vector<QString> &insert) const
{
    const auto blank = [&](int i) { return hidden(i) || text_[i].isSpace(); };
    while (start < end && blank(start)) {
        ++start;
    }
    while (end > start && blank(end - 1)) {
        --end;
    }
    if (start == end) {
        return;
    }
    if (start > 0 && hidden(start - 1) && text_[start - 1] == '\\') {
        --start;
    }
    // Delimiters pair up like brackets, so the range takes in every part it would cut through.
    const auto grow = [&](auto &&takes) {
        for (bool again = true; again;) {
            again = false;
            for (const auto &span : spans_) {
                if ((span.start < start || span.end > end) && takes(span)) {
                    start = std::min(start, span.start);
                    end = std::max(end, span.end);
                    again = true;
                }
            }
        }
    };
    const auto within = [&](const Span &span) { return span.innerStart >= start && span.innerEnd <= end; };
    const auto dropMarks = [&](const Span &span) {
        std::fill(drop.begin() + span.start, drop.begin() + span.innerStart, true);
        std::fill(drop.begin() + span.innerEnd, drop.begin() + span.end, true);
    };
    if (remove) {
        grow([&](const Span &span) { return span.style != style && within(span); });
        for (const auto &span : spans_) {
            if (span.style != style || span.end <= start || span.start >= end) {
                continue;
            }
            dropMarks(span);
            // What is left on either side keeps the format, unless that would cut through another part.
            const auto keep = [&](int from, int to, int cut) {
                while (from < to && text_[from].isSpace()) {
                    ++from;
                }
                while (to > from && text_[to - 1].isSpace()) {
                    --to;
                }
                const bool cuts = std::any_of(spans_.begin(), spans_.end(), [&](const Span &other) {
                    return other.start > span.start && other.end < span.end && other.start < cut && other.end > cut;
                });
                if (style != Link && !cuts && !shownText(from, to).trimmed().isEmpty()) {
                    insert[from] += open;
                    insert[to] = close + insert[to];
                }
            };
            keep(span.innerStart, start, start);
            keep(end, span.innerEnd, end);
        }
        return;
    }
    grow([&](const Span &span) {
        if (span.style == style && (span.end == start || span.start == end)) {
            return true;
        }
        const bool holds = span.innerStart <= start && span.innerEnd >= end;
        return span.end > start && span.start < end && (within(span) || !holds || span.style == Code);
    });
    auto before = open, after = close;
    if (style == Code) {
        // Code shows markup as it is written, so only the shown text goes in.
        const auto shown = shownText(start, end);
        for (int i = start; i < end; ++i) {
            drop[i] = hidden(i);
        }
        while (shown.contains(before)) {
            before += '`';
        }
        after = before;
        if (shown.startsWith('`') || shown.endsWith('`')) {
            before += ' ';
            after.prepend(' ');
        }
    }
    else {
        for (const auto &span : spans_) {
            if (span.style == style && span.start >= start && span.end <= end) {
                dropMarks(span);
            }
        }
    }
    insert[start] += before;
    insert[end] = after + insert[end];
}
QPoint LiveMarkdown::toggleFormat(int start, int end, const QString &format, const QString &url)
{
    parse();
    const auto style = static_cast<unsigned char>(format == "**"   ? Bold
                                                  : format == "*"  ? Italic
                                                  : format == "~~" ? Struck
                                                  : format == "`"  ? Code
                                                                   : Link);
    if (!document() || start < 0 || start >= end || end > text_.size()) {
        return {start, end};
    }
    auto open = format, close = format;
    if (style == Link) {
        auto target = url.trimmed();
        target.replace('<', "%3C").replace('>', "%3E");
        const bool plain =
            std::none_of(target.begin(), target.end(), [](QChar c) { return c.isSpace() || c == '(' || c == ')'; });
        open = "[";
        close = plain ? "](" + target + ')' : "](<" + target + ">)";
    }
    const bool exact = parsedExact_, remove = exact && styled(start, end, style);
    if (style == Link && !remove && url.trimmed().isEmpty()) {
        return {start, end};
    }
    std::vector<bool> drop(text_.size() + 1);
    std::vector<QString> insert(text_.size() + 1);
    if (exact) {
        // A format cannot run over a line break or from one list item to the next.
        for (int from = start; from < end;) {
            const auto line = text_.indexOf('\n', from);
            const int to = line < 0 ? end : std::min(end, int(line));
            spanFormat(from, to, style, remove, open, close, drop, insert);
            from = to + 1;
        }
    }
    else {
        insert[start] = open;
        insert[end] = close;
    }
    QString text;
    int first = -1, last = 0;
    for (int i = 0; i <= text_.size(); ++i) {
        if (drop[i] || !insert[i].isEmpty()) {
            first = first < 0 ? i : first;
            last = drop[i] ? i + 1 : i;
        }
    }
    if (first < 0) {
        return {start, end};
    }
    for (int i = first; i <= last; ++i) {
        text += insert[i];
        if (i < last && !drop[i]) {
            text += text_[i];
        }
    }
    const auto shown = shownText(0, int(text_.size()));
    const auto before = shownText(0, start).size(), count = shownText(start, end).size();
    toggling_ = true;
    QTextCursor cursor(document());
    cursor.setPosition(first);
    cursor.setPosition(last, QTextCursor::KeepAnchor);
    cursor.insertText(text);
    toggling_ = false;
    update(true);
    if (!exact) {
        return {start + int(open.size()), end + int(open.size())};
    }
    // The shown text did not change, so the same characters are the selection.
    int from = 0, to = 0;
    for (int i = 0, seen = 0; i < text_.size(); ++i) {
        if (hidden(i)) {
            continue;
        }
        if (seen == before) {
            from = i;
        }
        if (++seen == before + count) {
            to = i + 1;
        }
    }
    if (!parsedExact_ || shownText(0, int(text_.size())) != shown || styled(from, to, style) == remove) {
        document()->undo();
        document()->clearUndoRedoStacks(QTextDocument::RedoStack);
        return {start, end};
    }
    return {from, to};
}
void LiveMarkdown::indentItems()
{
    std::vector<qreal> margins(document()->blockCount(), 0), gaps(document()->blockCount(), 0);
    for (const auto &part : parts_) {
        if (part.depth) {
            const auto line = document()->findBlock(part.start).blockNumber();
            margins[line] = itemIndent * part.depth;
            gaps[line] = line > 0 && !part.label.isEmpty() ? itemGap : 0;
        }
    }
    QTextCursor cursor(document());
    bool changed = false;
    for (int i = 0; i < int(margins.size()); ++i) {
        const auto line = document()->findBlockByNumber(i);
        auto format = line.blockFormat();
        if (format.leftMargin() == margins[i] && format.topMargin() == gaps[i]) {
            continue;
        }
        if (!changed) {
            // The indent belongs to the typing that caused it, so one undo reverts both.
            cursor.joinPreviousEditBlock();
            changed = true;
        }
        format.setLeftMargin(margins[i]);
        format.setTopMargin(gaps[i]);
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
        if (!part.label.isEmpty() && !part.holds(caret_)) {
            markers.push_back(QVariantMap{{"position", part.end}, {"label", part.label}, {"depth", part.depth}});
        }
    }
    // One entry per level that the lines are inside of; a deeper line keeps the outer ones going.
    QVariantList guides;
    std::vector<qsizetype> open;
    for (const auto &part : parts_) {
        if (!part.depth) {
            continue;
        }
        const auto lineEnd = text_.indexOf('\n', part.start);
        open.resize(std::min(open.size(), std::size_t(part.depth - 1)));
        while (open.size() < std::size_t(part.depth - 1)) {
            open.push_back(guides.size());
            guides.push_back(QVariantMap{{"level", int(open.size())}, {"start", part.start}});
        }
        for (const auto index : open) {
            auto guide = guides[index].toMap();
            guide["end"] = int(lineEnd < 0 ? text_.size() : lineEnd);
            guides[index] = guide;
        }
    }
    if (guides != guides_) {
        guides_ = guides;
        emit guidesChanged();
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
            // A fixed-width face looks larger than the text around it.
            format.setProperty(QTextFormat::FontPixelSize, qRound(font_.pixelSize() * 0.88));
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
