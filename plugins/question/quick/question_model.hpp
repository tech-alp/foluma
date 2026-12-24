#pragma once

#include <QPointer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <document_session.hpp>

namespace foluma::quick
{
// The questions of an open document and the answers that the reader did not send yet.
class QuestionModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(foluma::quick::DocumentSession *session READ session WRITE setSession NOTIFY sessionChanged REQUIRED)
    // Questions without a sent answer.
    Q_PROPERTY(int open READ open NOTIFY questionsChanged)
    // {title, answer, note} of every open question that has a choice or a note, in document order.
    Q_PROPERTY(QVariantList ready READ ready NOTIFY questionsChanged)
public:
    using QObject::QObject;
    DocumentSession *session() const { return session_; }
    void setSession(DocumentSession *);
    int open() const { return open_; }
    QVariantList ready() const { return ready_; }
    // {id, title, text, note, answered, choice, suggested, options: [{name, text, image}]} of a question
    // block; -1 is no choice and no suggestion. Empty when the text is not a question.
    Q_INVOKABLE QVariantMap read(const QString &markdown) const;
    // Writes the answer into the block; choice -1 clears it.
    Q_INVOKABLE bool answer(const QString &blockId, int choice, const QString &note, bool answered);
    // Marks every ready answer as sent, as one undo step.
    Q_INVOKABLE bool markSent();
signals:
    void sessionChanged();
    void questionsChanged();

private:
    void update();
    QPointer<DocumentSession> session_;
    QVariantList ready_;
    int open_ = 0;
};
} // namespace foluma::quick
