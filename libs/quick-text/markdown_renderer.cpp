#include "markdown_renderer.hpp"
#include <QFontDatabase>
#include <QMetaEnum>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#ifdef FOLUMA_WITH_KDE_SYNTAX
#include <KSyntaxHighlighting/AbstractHighlighter>
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Format>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/State>
#include <KSyntaxHighlighting/Theme>
#endif

namespace foluma::quick
{
bool isHttpLink(const QUrl &url)
{
    return url.isValid() && !url.isRelative() && (url.scheme() == "https" || url.scheme() == "http") &&
           !url.host().isEmpty() && url.userInfo().isEmpty();
}
MarkdownRenderer::MarkdownRenderer(QObject *parent) :
    QObject(parent), monospaceFamily_(QFontDatabase::systemFont(QFontDatabase::FixedFont).family())
{}
void MarkdownRenderer::setSource(const QString &source)
{
    if (source_ == source) {
        return;
    }
    source_ = source;
    rendered_ = renderMarkdown(source.toUtf8().toStdString(), preserveLineSpacing_);
    emit renderedChanged();
}
void MarkdownRenderer::setPreserveLineSpacing(bool value)
{
    if (preserveLineSpacing_ == value) {
        return;
    }
    preserveLineSpacing_ = value;
    rendered_ = renderMarkdown(source_.toUtf8().toStdString(), value);
    emit renderedChanged();
}
void MarkdownRenderer::setCodeBackground(const QColor &value)
{
    if (value.isValid() && value != codeBackground_) {
        codeBackground_ = value;
        emit renderedChanged();
    }
}
void MarkdownRenderer::setLinkColor(const QColor &value)
{
    if (value.isValid() && value != linkColor_) {
        linkColor_ = value;
        emit renderedChanged();
    }
}
void MarkdownRenderer::setMonospaceFamily(const QString &value)
{
    if (!value.isEmpty() && value != monospaceFamily_) {
        monospaceFamily_ = value;
        emit renderedChanged();
    }
}
void MarkdownRenderer::setDark(bool value)
{
    if (dark_ != value) {
        dark_ = value;
        emit renderedChanged();
    }
}

#ifdef FOLUMA_WITH_KDE_SYNTAX
namespace
{
KSyntaxHighlighting::Repository &repository()
{
    static KSyntaxHighlighting::Repository instance;
    return instance;
}
KSyntaxHighlighting::Theme defaultTheme(bool dark)
{
    return repository().defaultTheme(dark ? KSyntaxHighlighting::Repository::DarkTheme
                                          : KSyntaxHighlighting::Repository::LightTheme);
}
const char *styleName(KSyntaxHighlighting::Theme::TextStyle style)
{
    return QMetaEnum::fromType<KSyntaxHighlighting::Theme::TextStyle>().valueToKey(style);
}
class HighlightedCode : public KSyntaxHighlighting::AbstractHighlighter
{
public:
    explicit HighlightedCode(const QVariantMap &palette) : palette_(palette) {}
    QString render(const MarkdownCode &code, bool dark)
    {
        auto &repository = foluma::quick::repository();
        const auto tag = QString::fromUtf8(code.language).section(QRegularExpression("\\s+"), 0, 0);
        if (tag.isEmpty()) {
            return {};
        }
        auto definition = repository.definitionForName(tag);
        if (!definition.isValid()) {
            definition = repository.definitionForFileName(QStringLiteral("source.") + tag);
        }
        if (!definition.isValid()) {
            return {};
        }
        setDefinition(definition);
        setTheme(defaultTheme(dark));
        auto source = QString::fromUtf8(code.text);
        if (source.endsWith('\n')) {
            source.chop(1);
        }
        KSyntaxHighlighting::State state;
        for (const auto line : QStringView(source).split(u'\n')) {
            if (!first_) {
                html_ += u'\n';
            }
            first_ = false;
            line_ = line;
            end_ = 0;
            state = highlightLine(line, state);
            html_ += line_.mid(end_).toString().toHtmlEscaped();
        }
        return QStringLiteral("<table width=\"100%\" cellpadding=\"10\" cellspacing=\"0\"><tr><td><pre><code>") +
               html_ + QStringLiteral("</code></pre></td></tr></table>");
    }

private:
    void applyFormat(int offset, int length, const KSyntaxHighlighting::Format &format) override
    {
        if (offset > end_) {
            html_ += line_.mid(end_, offset - end_).toString().toHtmlEscaped();
        }
        const auto text = line_.mid(offset, length).toString().toHtmlEscaped();
        QString style;
        const auto themed = palette_.value(QString::fromLatin1(styleName(format.textStyle()))).value<QColor>();
        if (themed.isValid()) {
            style += QStringLiteral("color:%1;").arg(themed.name());
        }
        else if (format.hasTextColor(theme())) {
            style += QStringLiteral("color:%1;").arg(format.textColor(theme()).name());
        }
        if (format.isBold(theme())) {
            style += QStringLiteral("font-weight:bold;");
        }
        if (format.isItalic(theme())) {
            style += QStringLiteral("font-style:italic;");
        }
        html_ += style.isEmpty() ? text : QStringLiteral("<span style=\"%1\">%2</span>").arg(style, text);
        end_ = offset + length;
    }

    const QVariantMap &palette_;
    QString html_;
    QStringView line_;
    qsizetype end_ = 0;
    bool first_ = true;
};
} // namespace
#endif

QString MarkdownRenderer::html() const
{
    auto family = monospaceFamily_;
    family.replace("'", "\\27 ").replace("\n", " ").replace("<", "\\3c ");
    auto body = QString::fromUtf8(rendered_.html);
#ifdef FOLUMA_WITH_KDE_SYNTAX
    if (rendered_.code) {
        const auto highlighted = HighlightedCode{syntaxPalette_}.render(*rendered_.code, dark_);
        if (!highlighted.isEmpty()) {
            body = highlighted;
        }
    }
#endif
    if (rendered_.code && bareCode_) {
        body.replace(QLatin1String("cellpadding=\"10\""), QLatin1String("cellpadding=\"0\""));
    }
    const auto paragraphStyle = compact_
                                    ? QStringLiteral("p, ul, ol, blockquote { margin-top:0px; margin-bottom:0px; } "
                                                     "blockquote { margin-left:25px; margin-right:0px; } "
                                                     "p { line-height:%1%; }")
                                          .arg(paragraphLineHeight_)
                                    : QStringLiteral("p { margin-top:0px; margin-bottom:12px; line-height:130%; }");
    return QStringLiteral("<style>%4 code { "
                          "background-color:%1; } pre code { background-color:transparent; } pre { "
                          "white-space:pre-wrap; margin-top:0px; margin-bottom:0px; } "
                          "code,pre { font-family:'%2'; } a { color:%3; text-decoration:underline; }</style>")
               .arg(codeBackground_.name(), family, linkColor_.name(), paragraphStyle) +
           body;
}
void MarkdownRenderer::setParagraphLineHeight(int value)
{
    if (paragraphLineHeight_ != value) {
        paragraphLineHeight_ = value;
        emit renderedChanged();
    }
}
void MarkdownRenderer::applyParagraphSpacing(QQuickTextDocument *quickDocument) const
{
    auto *document = quickDocument ? quickDocument->textDocument() : nullptr;
    if (!document || paragraphLineHeight_ == 100) {
        return;
    }
    for (auto block = document->begin(); block.isValid(); block = block.next()) {
        auto format = block.blockFormat();
        format.setLineHeight(paragraphLineHeight_, QTextBlockFormat::ProportionalHeight);
        QTextCursor(block).setBlockFormat(format);
    }
    // Called only with newly loaded model text; layout alone is not an undoable edit.
    document->clearUndoRedoStacks();
}
void MarkdownRenderer::setCompact(bool value)
{
    if (compact_ != value) {
        compact_ = value;
        emit renderedChanged();
    }
}
void MarkdownRenderer::setSyntaxPalette(const QVariantMap &value)
{
    if (value != syntaxPalette_) {
        syntaxPalette_ = value;
        emit renderedChanged();
    }
}
QVariantMap MarkdownRenderer::themeSyntaxColors() const
{
    QVariantMap colors;
#ifdef FOLUMA_WITH_KDE_SYNTAX
    const auto theme = defaultTheme(dark_);
    const auto styles = QMetaEnum::fromType<KSyntaxHighlighting::Theme::TextStyle>();
    for (int i = 0; i < styles.keyCount(); ++i) {
        const auto style = static_cast<KSyntaxHighlighting::Theme::TextStyle>(styles.value(i));
        if (const auto rgb = theme.textColor(style)) {
            colors.insert(QString::fromLatin1(styles.key(i)), QColor::fromRgba(rgb));
        }
    }
#endif
    return colors;
}
bool MarkdownRenderer::requestLink(const QString &token)
{
    static const QRegularExpression pattern(QStringLiteral("^foluma-link:(0|[1-9][0-9]{0,8})$"));
    const auto match = pattern.match(token);
    if (!match.hasMatch()) {
        return false;
    }
    bool ok = false;
    const auto index = match.captured(1).toUInt(&ok);
    if (!ok || index >= rendered_.linkTargets.size()) {
        return false;
    }
    const QUrl url(QString::fromUtf8(rendered_.linkTargets[index]), QUrl::StrictMode);
    if (!isHttpLink(url)) {
        return false;
    }
    emit linkRequested(url);
    return true;
}
} // namespace foluma::quick
