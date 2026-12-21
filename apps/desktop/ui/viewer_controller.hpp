#pragma once

#include "local_store.hpp"
#include "review_controller.hpp"
#include <QSize>
#include <QUrl>
#include <plan_model.hpp>

namespace foluma::desktop
{
class ViewerController final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The desktop host owns file storage")
    Q_PROPERTY(foluma::quick::PlanListModel *model READ model NOTIFY modelChanged)
    Q_PROPERTY(ReviewController *review READ review NOTIFY activeAgentSessionChanged)
    Q_PROPERTY(QStringList agentSessions READ agentSessions NOTIFY agentSessionsChanged)
    Q_PROPERTY(int activeAgentSession READ activeAgentSession NOTIFY activeAgentSessionChanged)
    Q_PROPERTY(bool hasConversation READ hasConversation NOTIFY stateChanged)
    Q_PROPERTY(QString path READ path NOTIFY modelChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QUrl pendingLink READ pendingLink NOTIFY pendingLinkChanged)
    Q_PROPERTY(bool pendingChanges READ pendingChanges NOTIFY stateChanged)
public:
    explicit ViewerController(QObject *parent = nullptr);
    foluma::quick::PlanListModel *model() const { return model_.get(); }
    QUrl pendingLink() const { return pendingLink_; }
    Q_INVOKABLE QString newPlanMarkdown() const;
    Q_INVOKABLE QString imageMarkdown(const QUrl &selected);
    // For a dropped file: copies an image from outside the document folder into images/ next to the
    // Markdown file (never overwriting), then returns its Markdown. Empty and reported on failure.
    Q_INVOKABLE QString importImage(const QUrl &dropped);
    Q_INVOKABLE bool hasClipboardImage() const;
    Q_INVOKABLE QString importClipboardImage();
    // True for a local file with an image suffix this app can show.
    Q_INVOKABLE bool isImageFile(const QUrl &url) const;
    // Natural pixel size of a local image from its header, without decoding it; empty when unknown.
    Q_INVOKABLE QSize imageSize(const QUrl &url) const;
    Q_INVOKABLE QList<QUrl> localTaskImages(const QString &markdown, const QString &documentPath) const;
    Q_INVOKABLE bool requestLink(const QUrl &);
    Q_INVOKABLE bool confirmLink();
    Q_INVOKABLE void cancelLink();
    ReviewController *review();
    QStringList agentSessions() const;
    int activeAgentSession() const { return activeAgentSession_; }
    bool hasConversation() const;
    Q_INVOKABLE void addAgentSession();
    Q_INVOKABLE void selectAgentSession(int index);
    QString path() const { return path_; }
    QString error() const { return error_; }
    bool pendingChanges() const;
    bool openPath(const QString &, bool discard = false);
    Q_INVOKABLE bool openUrl(const QUrl &, bool discard = false);
    Q_INVOKABLE bool reload(bool discard = false);
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool saveAs(const QUrl &);
    Q_INVOKABLE void clearError();
signals:
    void modelChanged();
    void agentSessionsChanged();
    void activeAgentSessionChanged();
    void pendingLinkChanged();
    void stateChanged();
    void errorChanged();

private:
    void report(const QString &);
    void bindModel();
    void connectReview(ReviewController *);
    std::unique_ptr<foluma::quick::PlanListModel> model_;
    ReviewController primaryReview_;
    std::vector<std::unique_ptr<ReviewController>> additionalReviews_;
    int activeAgentSession_ = 0;
    QUrl pendingLink_;
    QString path_, error_;
    QByteArray token_;
};
} // namespace foluma::desktop
