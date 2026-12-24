#pragma once

#include <QColor>
#include <QFont>
#include <QPoint>
#include <QPointer>
#include <QQuickTextDocument>
#include <QSyntaxHighlighter>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <vector>

namespace foluma::quick
{
// Formats raw Markdown in place: markup keeps its characters but takes no width, except in the part that
// holds the caret. Positions in the editor are therefore always positions in the Markdown.
class LiveMarkdown : public QSyntaxHighlighter
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *textDocument READ quickDocument WRITE setQuickDocument NOTIFY quickDocumentChanged)
    // "heading", "paragraph" or "list"; anything else is left as plain text.
    Q_PROPERTY(QString kind MEMBER kind_ NOTIFY styleChanged)
    Q_PROPERTY(QFont font MEMBER font_ NOTIFY styleChanged)
    Q_PROPERTY(bool struck MEMBER struck_ NOTIFY styleChanged)
    Q_PROPERTY(QColor linkColor MEMBER linkColor_ NOTIFY styleChanged)
    Q_PROPERTY(QColor markupColor MEMBER markupColor_ NOTIFY styleChanged)
    Q_PROPERTY(QColor codeBackground MEMBER codeBackground_ NOTIFY styleChanged)
    Q_PROPERTY(QString monospaceFamily MEMBER monospaceFamily_ NOTIFY styleChanged)
    // Caret position whose markup is shown; -1 hides all markup.
    Q_PROPERTY(int caret READ caret WRITE setCaret NOTIFY caretChanged)
    // False when the text has something this cannot show in place (HTML, images, entities, loose lists).
    Q_PROPERTY(bool exact READ exact NOTIFY exactChanged)
    // List markers to draw in the margin: {position, label, depth}, position being where the item text starts.
    // depth starts at 1.
    Q_PROPERTY(QVariantList markers READ markers NOTIFY markersChanged)
    // Runs of items nested in another one: {level, start, end}; level 1 is the outermost list.
    Q_PROPERTY(QVariantList guides READ guides NOTIFY guidesChanged)
public:
    explicit LiveMarkdown(QObject *parent = nullptr);
    ~LiveMarkdown() override;
    QQuickTextDocument *quickDocument() const { return quickDocument_; }
    void setQuickDocument(QQuickTextDocument *);
    int caret() const { return caret_; }
    void setCaret(int);
    bool exact() const { return exact_; }
    QVariantList markers() const { return markers_; }
    QVariantList guides() const { return guides_; }
    // Moves a selection edge off hidden markup: a start to the next shown character, an end to just after
    // the previous one.
    Q_INVOKABLE int snap(int position, bool end) const;
    // Next caret stop in the shown text, or -1 when there is none in this direction.
    Q_INVOKABLE int step(int position, int direction) const;
    // A line end inside a paragraph reads as a space, so the editor holds a stand-in for it: one character
    // for one, so positions stay equal. Hard breaks keep their line end.
    Q_INVOKABLE QString fromSource(const QString &source) const;
    // Editor text, or a part of it, as Markdown.
    Q_INVOKABLE QString toSource(const QString &text) const;
    // The whole editor text to save. Joins the lines when typing made one of them start another block.
    Q_INVOKABLE QString source();
    // Target of the link that is written around a position, or an empty string.
    Q_INVOKABLE QString linkAt(int position) const;
    // Formats that all of the text between two positions has: "**", "*", "~~", "`" or "link".
    Q_INVOKABLE QStringList formats(int start, int end) const;
    // Adds one of these formats to the text, or takes it away when all of it has it, as one undo step.
    // Returns where the same text is now. Changes nothing when Markdown cannot write the result.
    Q_INVOKABLE QPoint toggleFormat(int start, int end, const QString &format, const QString &url = {});
    // The same for Markdown that is in no editor. An end of -1 is the end of the text, and no format only
    // reads. Returns the new `text`, `start` and `end`, the `formats` from before, and `shown`: whether
    // there is text here that can be formatted.
    Q_INVOKABLE static QVariantMap formatSource(const QString &kind, const QString &source, int start, int end,
                                                const QString &format);
signals:
    void quickDocumentChanged();
    void styleChanged();
    void caretChanged();
    void exactChanged();
    void markersChanged();
    void guidesChanged();

protected:
    void highlightBlock(const QString &) override;

private:
    enum Style : unsigned char
    {
        Bold = 1,
        Italic = 2,
        Code = 4,
        Link = 8,
        Struck = 16,
        Hidden = 32,
    };
    // Markup that is shown together: an inline part with its delimiters, or a list marker.
    struct Part
    {
        int start, end;
        QString label = {};
        int depth = 0;
        bool holds(int caret) const { return caret >= start && (depth ? caret < end : caret <= end); }
    };
    // One formatted part: [start, end) with its delimiters, [innerStart, innerEnd) without them.
    struct Span
    {
        int start, end, innerStart, innerEnd;
        unsigned char style;
        QString target = {};
    };
    void attach(QTextDocument *);
    void parse();
    void refresh();
    void update(bool all);
    void indentItems();
    void publish();
    bool hidden(int position) const;
    bool styled(int start, int end, unsigned char style) const;
    QString shownText(int start, int end) const;
    void spanFormat(int start, int end, unsigned char style, bool remove, const QString &open, const QString &close,
                    std::vector<bool> &drop, std::vector<QString> &insert) const;

    QPointer<QQuickTextDocument> quickDocument_;
    QMetaObject::Connection documentConnection_, changeConnection_, changedConnection_;
    QString kind_, text_, monospaceFamily_;
    QFont font_;
    QColor linkColor_, markupColor_, codeBackground_;
    std::vector<unsigned char> styles_;
    std::vector<Part> parts_;
    std::vector<Span> spans_;
    QVariantList markers_;
    QVariantList guides_;
    int caret_ = -1;
    bool struck_ = false, dirty_ = true, paragraph_ = true, edited_ = false, updating_ = false, toggling_ = false,
         parsedExact_ = true, exact_ = true;
};
} // namespace foluma::quick
