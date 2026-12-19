#pragma once

#include <QPointer>
#include <QQuickTextDocument>
#include <QSyntaxHighlighter>
#include <QtQml/qqmlregistration.h>
#include <vector>

namespace foluma::quick
{
class SourceHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *textDocument READ quickDocument WRITE setQuickDocument NOTIFY quickDocumentChanged)
    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY darkChanged)
public:
    explicit SourceHighlighter(QObject *parent = nullptr) : QSyntaxHighlighter(parent)
    {
        if (document()) {
            setDocument(document());
        }
    }
    void setDocument(QTextDocument *);
    QQuickTextDocument *quickDocument() const { return quickDocument_; }
    void setQuickDocument(QQuickTextDocument *);
    bool dark() const { return dark_; }
    void setDark(bool);
signals:
    void quickDocumentChanged();
    void darkChanged();

protected:
    void highlightBlock(const QString &) override;

private:
    QPointer<QQuickTextDocument> quickDocument_;
    QMetaObject::Connection documentConnection_;
    QMetaObject::Connection contentsConnection_;
    struct CodeBlock
    {
        int first;
        int last;
        bool json;
        bool fenced;
        int fenceLength;
        char fenceCharacter;
    };
    void updateCodeBlocks();
    QPointer<QTextDocument> parsedDocument_;
    int parsedRevision_ = -1;
    std::vector<CodeBlock> codeBlocks_;
    bool dark_ = false;
};
} // namespace foluma::quick
