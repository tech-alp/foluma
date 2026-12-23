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
    // {id, title, by, gives, text, x, y, links: [{to, label}], inputs: [{from, language, code}],
    // output: [{language, code}]} in document order. `to` is an index, `code` is a Markdown code block,
    // and `output` has at most one entry.
    Q_PROPERTY(QVariantList steps READ steps NOTIFY stepsChanged)
public:
    using QObject::QObject;
    DocumentSession *session() const { return session_; }
    void setSession(DocumentSession *);
    QVariantList steps() const { return steps_; }
signals:
    void sessionChanged();
    void stepsChanged();

private:
    void update();
    QPointer<DocumentSession> session_;
    QVariantList steps_;
};
} // namespace foluma::quick
