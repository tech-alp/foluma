#pragma once

#include "comment_book.hpp"
#include "local_store.hpp"
#include "review_controller.hpp"
#include <QProcess>
#include <QSize>
#include <QTemporaryDir>
#include <QUrl>
#include <chrono>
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
    Q_PROPERTY(QVariantList openPlans READ openPlans NOTIFY openPlansChanged)
    Q_PROPERTY(QVariantList planActivity READ planActivity NOTIFY stateChanged)
    Q_PROPERTY(int activePlan READ activePlan NOTIFY openPlansChanged)
    Q_PROPERTY(bool workspaceHasPendingChanges READ workspaceHasPendingChanges NOTIFY stateChanged)
    Q_PROPERTY(bool workspaceHasDocumentEdits READ workspaceHasDocumentEdits NOTIFY stateChanged)
    Q_PROPERTY(bool workspaceHasConversation READ workspaceHasConversation NOTIFY stateChanged)
    Q_PROPERTY(bool visualExportBusy READ visualExportBusy NOTIFY visualExportBusyChanged)
    Q_PROPERTY(bool linkPreviewAvailable READ linkPreviewAvailable CONSTANT)
    Q_PROPERTY(bool storyboardAvailable READ storyboardAvailable CONSTANT)
    Q_PROPERTY(bool spellingAvailable READ spellingAvailable CONSTANT)
    Q_PROPERTY(bool archiveAvailable READ archiveAvailable CONSTANT)
    Q_PROPERTY(QString path READ path NOTIFY modelChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QUrl pendingLink READ pendingLink NOTIFY pendingLinkChanged)
    Q_PROPERTY(QVariantList localComments READ localComments NOTIFY localCommentsChanged)
    Q_PROPERTY(bool pendingChanges READ pendingChanges NOTIFY stateChanged)
public:
    explicit ViewerController(QObject *parent = nullptr);
    ~ViewerController() override;
    foluma::quick::PlanListModel *model() const { return current().model.get(); }
    QUrl pendingLink() const { return pendingLink_; }
    Q_INVOKABLE QString newPlanMarkdown() const;
    Q_INVOKABLE QVariantList documentTemplates() const;
    Q_INVOKABLE bool newFromTemplate(const QString &id);
    QVariantList localComments() const;
    Q_INVOKABLE bool addLocalComment(const QVariantMap &selection, const QString &message);
    Q_INVOKABLE bool replyToLocalComment(const QString &id, const QString &message);
    Q_INVOKABLE bool resolveLocalComment(const QString &id, bool resolved);
    // The available catalog views for a document snapshot, excluding existing views.
    Q_INVOKABLE QVariantList insertableViews(foluma::quick::DocumentSession *document) const;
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
    Q_INVOKABLE QUrl documentFolder() const;
    Q_INVOKABLE QString attachmentMarkdown(const QUrl &selected);
    Q_INVOKABLE QVariantMap attachmentInfo(const QString &markdown, const QString &documentPath) const;
    Q_INVOKABLE bool revealAttachment(const QString &markdown);
    // Optional desktop tools use the existing Sonnet and QuaZip SDKs.
    bool spellingAvailable() const;
    bool archiveAvailable() const;
    Q_INVOKABLE QStringList spellingDictionaries() const;
    Q_INVOKABLE QVariantMap checkSpelling(const QString &dictionary) const;
    Q_INVOKABLE bool applySpellingSuggestion(foluma::quick::DocumentSession *document, qulonglong revision,
                                             const QString &dictionary, const QString &blockId, int rawOffset,
                                             const QString &word, const QString &suggestion);
    Q_INVOKABLE QString archiveDocumentPath() const;
    Q_INVOKABLE QString archiveAssetPath(const QUrl &file) const;
    Q_INVOKABLE bool packProject(foluma::quick::DocumentSession *document, qulonglong revision,
                                 const QString &expectedPath, const QStringList &assets, const QUrl &destination);
    Q_INVOKABLE QString unpackProject(const QUrl &archiveFile, const QUrl &parent, const QString &newName);
    Q_INVOKABLE QVariantList exportFormats() const;
    Q_INVOKABLE bool exportDocument(const QString &format, const QUrl &destination, const QString &pageSize,
                                    int marginMillimeters);
    Q_INVOKABLE bool exportPdf(const QUrl &destination);
    Q_INVOKABLE bool startVisualExport(const QString &format, const QUrl &destination, const QString &pageSize,
                                       int marginMillimeters, const QVariantMap &appearance);
    bool visualExportBusy() const { return visualProcess_ != nullptr; }
    // Used by the isolated worker, never by QML.
    bool openVisualSnapshot(const QString &markdown, const QString &originalPath);
    void setVisualExportExecutable(const QString &path) { visualExecutable_ = path; }
    void setVisualExportTimeout(std::chrono::milliseconds duration) { visualTimeout_ = duration; }
    Q_INVOKABLE bool requestLink(const QUrl &);
    Q_INVOKABLE bool confirmLink();
    Q_INVOKABLE void cancelLink();
    // Texts that C++ holds do not follow Qt.uiLanguage by themselves.
    Q_INVOKABLE void retranslate();
    ReviewController *review();
    QStringList agentSessions() const;
    int activeAgentSession() const { return current().activeAgentSession; }
    bool hasConversation() const;
    Q_INVOKABLE void addAgentSession();
    Q_INVOKABLE void selectAgentSession(int index);
    bool linkPreviewAvailable() const;
    bool storyboardAvailable() const;
    QString path() const { return current().path; }
    QString error() const { return error_; }
    bool pendingChanges() const;
    QVariantList openPlans() const;
    // Per open plan: tasks, finished tasks and proposals that wait for the user. Apart from openPlans,
    // because it changes with every edit and must not rebuild the list of plans.
    QVariantList planActivity() const;
    int activePlan() const { return activePlan_; }
    Q_INVOKABLE bool selectPlan(int index);
    bool workspaceHasPendingChanges() const;
    bool workspaceHasDocumentEdits() const;
    bool workspaceHasConversation() const;
    Q_INVOKABLE bool saveAllDocuments();
    Q_INVOKABLE bool openPath(const QString &);
    Q_INVOKABLE bool openUrl(const QUrl &, bool discard = false);
    Q_INVOKABLE bool reload(bool discard = false);
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool saveAs(const QUrl &);
    Q_INVOKABLE void clearError();
signals:
    void visualExportBusyChanged();
    void visualExportFinished(bool success, const QString &message);
    void modelChanged();
    void openPlansChanged();
    void agentSessionsChanged();
    void activeAgentSessionChanged();
    void pendingLinkChanged();
    void stateChanged();
    void localCommentsChanged();
    void errorChanged();

private:
    void report(const QString &);
    struct OpenPlan
    {
        QString id, path;
        QByteArray token;
        std::unique_ptr<quick::PlanListModel> model;
        ReviewController primaryReview;
        CommentBook comments;
        std::uint64_t commentRevision = 0;
        bool commentsPending = false;
        QString commentKey() const;
        std::vector<std::unique_ptr<ReviewController>> additionalReviews;
        int activeAgentSession = 0;
        bool pendingChanges() const;
        bool hasConversation() const;
        bool hasDocumentEdits() const;
    };
    const OpenPlan &current() const { return *plans_[activePlan_]; }
    OpenPlan &current() { return *plans_[activePlan_]; }
    void bindModel(OpenPlan &);
    void notifyPlanChanged();
    static QString normalizedPath(const QString &);
    std::unique_ptr<OpenPlan> makePlan(std::unique_ptr<quick::PlanListModel>);
    bool savePlan(OpenPlan &);
    bool writeComments(OpenPlan &, bool markdownSaved = false);
    bool saveCommentsAfterMarkdown(OpenPlan &);
    void connectReview(ReviewController *);
    std::vector<std::unique_ptr<OpenPlan>> plans_;
    int activePlan_ = 0;
    QUrl pendingLink_;
    QString error_;
    QProcess *visualProcess_ = nullptr;
    std::unique_ptr<QTemporaryDir> visualStage_;
    QString visualExecutable_;
    QString visualDestination_;
    std::chrono::milliseconds visualTimeout_ = std::chrono::seconds(90);
    void finishVisualExport(bool success, const QString &message);
};
} // namespace foluma::desktop
