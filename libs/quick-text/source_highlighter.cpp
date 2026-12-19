#include "source_highlighter.hpp"
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <algorithm>
#include <cmark-gfm.h>
#include <memory>

namespace foluma::quick
{
void SourceHighlighter::setDocument(QTextDocument *value)
{
    disconnect(contentsConnection_);
    parsedDocument_ = nullptr;
    parsedRevision_ = -1;
    codeBlocks_.clear();
    // Invalidate before QSyntaxHighlighter handles the same signal. During an
    // initial setPlainText, contentsChange can precede the revision increment.
    if (value) {
        contentsConnection_ = connect(value, &QTextDocument::contentsChange, this, [this](int, int removed, int added) {
            if (removed || added) {
                parsedRevision_ = -1;
            }
        });
    }
    QSyntaxHighlighter::setDocument(value);
}
void SourceHighlighter::setQuickDocument(QQuickTextDocument *value)
{
    if (quickDocument_ == value) {
        return;
    }
    disconnect(documentConnection_);
    quickDocument_ = value;
    setDocument(value ? value->textDocument() : nullptr);
    if (value) {
        documentConnection_ = connect(value, &QQuickTextDocument::textDocumentChanged, this, [this] {
            setDocument(quickDocument_ ? quickDocument_->textDocument() : nullptr);
        });
    }
    emit quickDocumentChanged();
}
void SourceHighlighter::setDark(bool value)
{
    if (value != dark_) {
        dark_ = value;
        rehighlight();
        emit darkChanged();
    }
}
void SourceHighlighter::updateCodeBlocks()
{
    if (parsedDocument_ == document() && parsedRevision_ == document()->revision()) {
        return;
    }
    parsedDocument_ = document();
    parsedRevision_ = document()->revision();
    codeBlocks_.clear();
    const auto source = document()->toPlainText().toUtf8();
    std::unique_ptr<cmark_node, decltype(&cmark_node_free)> ast(
        cmark_parse_document(source.constData(), source.size(), CMARK_OPT_VALIDATE_UTF8), cmark_node_free);
    if (!ast) {
        return;
    }
    std::unique_ptr<cmark_iter, decltype(&cmark_iter_free)> iter(cmark_iter_new(ast.get()), cmark_iter_free);
    while (cmark_iter_next(iter.get()) != CMARK_EVENT_DONE) {
        auto node = cmark_iter_get_node(iter.get());
        if (cmark_iter_get_event_type(iter.get()) != CMARK_EVENT_ENTER ||
            cmark_node_get_type(node) != CMARK_NODE_CODE_BLOCK) {
            continue;
        }
        const auto info = QString::fromUtf8(cmark_node_get_fence_info(node)).trimmed();
        int length = 0, offset = 0;
        char character = 0;
        const bool fenced = cmark_node_get_fenced(node, &length, &offset, &character);
        codeBlocks_.push_back({cmark_node_get_start_line(node), cmark_node_get_end_line(node),
                               info == "foluma" || info == "json", fenced, length, character});
    }
}
void SourceHighlighter::highlightBlock(const QString &text)
{
    const QColor accent(dark_ ? "#8fd6ce" : "#005e59"), stringColor(dark_ ? "#dfc28f" : "#795118"),
        keyword(dark_ ? "#c9b6fa" : "#67408c"), muted(dark_ ? "#9fb4ae" : "#536a62"),
        code(dark_ ? "#d2dfd9" : "#344a41");
    auto format = [&](const QColor &color, bool bold = false, bool italic = false) {
        QTextCharFormat f;
        f.setForeground(color);
        if (bold) {
            f.setFontWeight(QFont::Bold);
        }
        f.setFontItalic(italic);
        return f;
    };
    auto matches = [&](const QString &pattern, const QTextCharFormat &style) {
        auto it = QRegularExpression(pattern).globalMatch(text);
        while (it.hasNext()) {
            const auto match = it.next();
            setFormat(match.capturedStart(), match.capturedLength(), style);
        }
    };
    updateCodeBlocks();
    // A changed revision propagates highlighting through all following blocks.
    // Parsing once per revision keeps container/fence context consistent with CommonMark.
    setCurrentBlockState(parsedRevision_ & 0x7fffffff);
    const int line = currentBlock().blockNumber() + 1;
    const auto block = std::lower_bound(codeBlocks_.begin(), codeBlocks_.end(), line,
                                        [](const CodeBlock &candidate, int value) { return candidate.last < value; });
    if (block != codeBlocks_.end() && block->first <= line) {
        const auto closing =
            QStringLiteral("^\\s*(?:>\\s*)*%1{%2,}\\s*$").arg(QChar(block->fenceCharacter)).arg(block->fenceLength);
        if (block->fenced &&
            (line == block->first || (line == block->last && QRegularExpression(closing).match(text).hasMatch()))) {
            setFormat(0, text.size(), format(accent, true));
            return;
        }
        setFormat(0, text.size(), format(code));
        if (block->json) {
            matches(QStringLiteral(R"(\b(?:true|false|null)\b|-?\b\d+(?:\.\d+)?(?:[eE][+-]?\d+)?\b)"), format(keyword));
            static const QRegularExpression strings(QStringLiteral(R"("(?:\\.|[^"\\])*"?)"));
            auto it = strings.globalMatch(text);
            while (it.hasNext()) {
                const auto s = it.next();
                const auto tail = text.mid(s.capturedEnd()).trimmed();
                setFormat(s.capturedStart(), s.capturedLength(),
                          format(tail.startsWith(':') ? accent : stringColor, tail.startsWith(':')));
            }
        }
        return;
    }
    if (QRegularExpression(QStringLiteral("^ {0,3}#{1,6}(?:\\s|$)")).match(text).hasMatch()) {
        setFormat(0, text.size(), format(accent, true));
    }
    matches(QStringLiteral(R"(^\s*(?:[-+*]|\d+[.)])\s+)"), format(accent, true));
    matches(QStringLiteral(R"(\*\*[^*]+\*\*|__[^_]+__)"), format(accent, true));
    matches(QStringLiteral(R"((?<!\*)\*[^*]+\*(?!\*)|(?<!_)_[^_]+_(?!_))"), format(keyword, false, true));
    matches(QStringLiteral(R"(\[[^\]]*\]\([^)]*\))"), format(accent));
    matches(QStringLiteral(R"(<!--.*?(?:-->|$))"), format(muted, false, true));
    for (qsizetype pos = 0; pos < text.size();) {
        const auto start = text.indexOf('`', pos);
        if (start < 0) {
            break;
        }
        qsizetype length = 1;
        while (start + length < text.size() && text[start + length] == '`') {
            ++length;
        }
        const auto end = text.indexOf(QString(length, '`'), start + length);
        if (end < 0) {
            break;
        }
        setFormat(start, end + length - start, format(stringColor));
        pos = end + length;
    }
}
} // namespace foluma::quick
