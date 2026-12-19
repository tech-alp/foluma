#pragma once

#include <QColor>
#include <QObject>
#include <QUrl>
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
    Q_PROPERTY(bool omittedImages READ omittedImages NOTIFY renderedChanged)
    Q_PROPERTY(QColor codeBackground READ codeBackground WRITE setCodeBackground NOTIFY renderedChanged)
    Q_PROPERTY(QColor linkColor READ linkColor WRITE setLinkColor NOTIFY renderedChanged)
    Q_PROPERTY(QString monospaceFamily READ monospaceFamily WRITE setMonospaceFamily NOTIFY renderedChanged)
public:
    explicit MarkdownRenderer(QObject *parent = nullptr);
    QString source() const { return source_; }
    void setSource(const QString &);
    QString html() const;
    bool omittedImages() const { return rendered_.omittedImages; }
    QColor codeBackground() const { return codeBackground_; }
    void setCodeBackground(const QColor &);
    QColor linkColor() const { return linkColor_; }
    void setLinkColor(const QColor &);
    QString monospaceFamily() const { return monospaceFamily_; }
    void setMonospaceFamily(const QString &);
    Q_INVOKABLE bool requestLink(const QString &token);
signals:
    void renderedChanged();
    void linkRequested(const QUrl &url);

private:
    QString source_, monospaceFamily_;
    RenderedMarkdown rendered_;
    QColor codeBackground_{"#e9eceb"}, linkColor_{"#006b63"};
};
} // namespace foluma::quick
