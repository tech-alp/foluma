#pragma once

#include <QPointer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <document_session.hpp>

namespace foluma::quick
{
// The steps of the flow in an open document, ready to draw.
class FlowMapModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(foluma::quick::DocumentSession *session READ session WRITE setSession NOTIFY sessionChanged REQUIRED)
    // Places in a row of a map that the user did not lay out.
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)
    // The user placed at least one step.
    Q_PROPERTY(bool placed READ placed NOTIFY stepsChanged)
    // {id, title, by, gives, text, x, y, links: [{to, label}], inputs: [{from, language, code}],
    // output: [{language, code}]} in document order. `to` is an index, `code` is a Markdown code block,
    // and `output` has at most one entry.
    Q_PROPERTY(QVariantList steps READ steps NOTIFY stepsChanged)
public:
    using QObject::QObject;
    DocumentSession *session() const { return session_; }
    void setSession(DocumentSession *);
    int columns() const { return columns_; }
    void setColumns(int);
    bool placed() const { return placed_; }
    QVariantList steps() const { return steps_; }
    // Writes where the user put a step; the document takes it as one undo step.
    Q_INVOKABLE bool place(const QString &id, int x, int y);
    // Removes every position, so Foluma lays out the map again.
    Q_INVOKABLE bool tidy();
signals:
    void sessionChanged();
    void columnsChanged();
    void stepsChanged();

private:
    void update();
    QPointer<DocumentSession> session_;
    QVariantList steps_;
    int columns_ = 3;
    bool placed_ = false;
};
} // namespace foluma::quick
