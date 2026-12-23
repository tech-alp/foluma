#pragma once

#include <QColor>
#include <QObject>
#include <QQuickTextDocument>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <foluma/render.hpp>

namespace foluma::quick
{
bool isHttpLink(const QUrl &url);
class MarkdownRenderer : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY renderedChanged)
    Q_PROPERTY(QString html READ html NOTIFY renderedChanged)
    Q_PROPERTY(int paragraphLineHeight READ paragraphLineHeight WRITE setParagraphLineHeight NOTIFY renderedChanged)
    Q_PROPERTY(bool preserveLineSpacing READ preserveLineSpacing WRITE setPreserveLineSpacing NOTIFY renderedChanged)
    Q_PROPERTY(bool compact READ compact WRITE setCompact NOTIFY renderedChanged)
    // A code block without padding, for a host that draws its surface.
    Q_PROPERTY(bool bareCode MEMBER bareCode_ NOTIFY renderedChanged)
    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY renderedChanged)
    Q_PROPERTY(bool omittedImages READ omittedImages NOTIFY renderedChanged)
    Q_PROPERTY(QColor codeBackground READ codeBackground WRITE setCodeBackground NOTIFY renderedChanged)
    Q_PROPERTY(QColor linkColor READ linkColor WRITE setLinkColor NOTIFY renderedChanged)
    Q_PROPERTY(QString monospaceFamily READ monospaceFamily WRITE setMonospaceFamily NOTIFY renderedChanged)
    // Code colours by KSyntaxHighlighting text style name ("Keyword", "Comment", ...). The host fits them to
    // its theme; a style missing here keeps the KDE theme colour.
    Q_PROPERTY(QVariantMap syntaxPalette READ syntaxPalette WRITE setSyntaxPalette NOTIFY renderedChanged)
public:
    explicit MarkdownRenderer(QObject *parent = nullptr);
    QString source() const { return source_; }
    void setSource(const QString &);
    QString html() const;
    int paragraphLineHeight() const { return paragraphLineHeight_; }
    void setParagraphLineHeight(int);
    Q_INVOKABLE void applyParagraphSpacing(QQuickTextDocument *) const;
    bool preserveLineSpacing() const { return preserveLineSpacing_; }
    void setPreserveLineSpacing(bool);
    bool compact() const { return compact_; }
    void setCompact(bool);
    bool dark() const { return dark_; }
    void setDark(bool);
    bool omittedImages() const { return rendered_.omittedImages; }
    QColor codeBackground() const { return codeBackground_; }
    void setCodeBackground(const QColor &);
    QColor linkColor() const { return linkColor_; }
    void setLinkColor(const QColor &);
    QString monospaceFamily() const { return monospaceFamily_; }
    void setMonospaceFamily(const QString &);
    QVariantMap syntaxPalette() const { return syntaxPalette_; }
    void setSyntaxPalette(const QVariantMap &);
    // KDE theme colour of every text style for the current `dark`, the base for syntaxPalette.
    // Empty without KSyntaxHighlighting.
    Q_INVOKABLE QVariantMap themeSyntaxColors() const;
    Q_INVOKABLE bool requestLink(const QString &token);
signals:
    void renderedChanged();
    void linkRequested(const QUrl &url);

private:
    QString source_, monospaceFamily_;
    QVariantMap syntaxPalette_;
    RenderedMarkdown rendered_;
    int paragraphLineHeight_ = 100;
    bool compact_ = false;
    bool bareCode_ = false;
    bool preserveLineSpacing_ = false;
    bool dark_ = false;
    QColor codeBackground_{"#e9eceb"}, linkColor_{"#006b63"};
};
} // namespace foluma::quick
