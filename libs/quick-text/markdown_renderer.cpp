#include "markdown_renderer.hpp"
#include <QFontDatabase>
#include <QRegularExpression>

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
    rendered_ = renderMarkdown(source.toUtf8().toStdString());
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
QString MarkdownRenderer::html() const
{
    auto family = monospaceFamily_;
    family.replace("'", "\\27 ").replace("\n", " ").replace("<", "\\3c ");
    return QStringLiteral("<style>p { margin-top:0px; margin-bottom:12px; line-height:130%; } code { "
                          "background-color:%1; } pre { white-space:pre-wrap; margin-top:0px; margin-bottom:0px; } "
                          "code,pre { font-family:'%2'; } a { color:%3; text-decoration:underline; }</style>")
               .arg(codeBackground_.name(), family, linkColor_.name()) +
           QString::fromUtf8(rendered_.html);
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
