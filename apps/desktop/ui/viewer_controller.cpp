#include "viewer_controller.hpp"
#include <QBuffer>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <algorithm>
#include <markdown_renderer.hpp>

namespace foluma::desktop
{
ViewerController::ViewerController(QObject *parent) :
    QObject(parent), model_(std::make_unique<quick::PlanListModel>(
                         std::make_shared<Session>(planCodec(), "# Foluma\n\nBir plan dosyası açın.\n")))
{
    connectReview(&primaryReview_);
    bindModel();
}
void ViewerController::connectReview(ReviewController *review)
{
    connect(review, &ReviewController::changed, this, &ViewerController::stateChanged);
    connect(review, &ReviewController::draftsChanged, this, &ViewerController::stateChanged);
    connect(review, &ReviewController::errorOccurred, this, &ViewerController::report);
}
ReviewController *ViewerController::review()
{
    return activeAgentSession_ == 0 ? &primaryReview_ : additionalReviews_[activeAgentSession_ - 1].get();
}
QStringList ViewerController::agentSessions() const
{
    QStringList sessions;
    for (std::size_t index = 0; index <= additionalReviews_.size(); ++index) {
        sessions << tr("Agent %1").arg(index + 1);
    }
    return sessions;
}
bool ViewerController::hasConversation() const
{
    const auto hasMessages = [](const ReviewController &review) {
        return review.hasDrafts() || !review.messages().isEmpty();
    };
    return hasMessages(primaryReview_) ||
           std::ranges::any_of(additionalReviews_, [&](const auto &review) { return hasMessages(*review); });
}
bool ViewerController::pendingChanges() const
{
    return model_->dirty() || model_->hasDrafts() || primaryReview_.hasDrafts() ||
           std::ranges::any_of(additionalReviews_, [](const auto &review) { return review->hasDrafts(); });
}
void ViewerController::addAgentSession()
{
    auto next = std::make_unique<ReviewController>();
    next->reset(model_.get());
    connectReview(next.get());
    additionalReviews_.push_back(std::move(next));
    emit agentSessionsChanged();
    selectAgentSession(static_cast<int>(additionalReviews_.size()));
}
void ViewerController::selectAgentSession(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) > additionalReviews_.size() || activeAgentSession_ == index) {
        return;
    }
    activeAgentSession_ = index;
    emit activeAgentSessionChanged();
}
namespace
{
const QStringList imageFormats{"png", "jpg", "jpeg", "webp", "gif", "svg"};
constexpr qint64 maxImageSize = 20 * 1024 * 1024;
QString safeImagePath(const QString &root, const QString &path)
{
    const QFileInfo info(path);
    const auto canonical = info.canonicalFilePath();
    return !root.isEmpty() && canonical.startsWith(root + '/') && info.isFile() && info.size() <= maxImageSize &&
                   imageFormats.contains(info.suffix(), Qt::CaseInsensitive)
               ? canonical
               : QString{};
}
} // namespace
QString ViewerController::newPlanMarkdown() const
{
    const QJsonObject metadata{{"schemaVersion", 1},
                               {"documentId", "plan-" + QUuid::createUuid().toString(QUuid::Id128)},
                               {"blockId", "main"},
                               {"type", "foluma.plan"},
                               {"title", tr("Untitled plan")},
                               {"tasks", QJsonArray{}}};
    return QStringLiteral("```foluma\n%1```").arg(QString::fromUtf8(QJsonDocument(metadata).toJson()));
}
QString ViewerController::imageMarkdown(const QUrl &selected)
{
    const auto root = QFileInfo(path_).canonicalPath();
    const auto image = selected.isLocalFile() ? safeImagePath(root, selected.toLocalFile()) : QString{};
    if (image.isEmpty()) {
        report(tr("Choose an image in the Markdown file’s folder (or a subfolder), up to 20 MiB."));
        return {};
    }
    QUrl relative;
    relative.setPath(QDir(root).relativeFilePath(image));
    const auto target = relative.toEncoded().replace("(", "%28").replace(")", "%29");
    return QStringLiteral("![Image](%1)").arg(QString::fromUtf8(target));
}
bool ViewerController::isImageFile(const QUrl &url) const
{
    return url.isLocalFile() && imageFormats.contains(QFileInfo(url.toLocalFile()).suffix(), Qt::CaseInsensitive);
}
QSize ViewerController::imageSize(const QUrl &url) const
{
    if (!url.isLocalFile()) {
        return {};
    }
    QImageReader reader(url.toLocalFile());
    reader.setAutoTransform(true);
    return reader.size();
}
QString ViewerController::importImage(const QUrl &dropped)
{
    const auto root = QFileInfo(path_).canonicalPath();
    if (path_.isEmpty() || root.isEmpty()) {
        report(tr("Save the document first to insert images."));
        return {};
    }
    const QFileInfo source(dropped.isLocalFile() ? dropped.toLocalFile() : QString{});
    if (!isImageFile(dropped) || !source.isFile() || source.size() > maxImageSize) {
        report(tr("Drop a PNG, JPEG, WebP, GIF or SVG image up to 20 MiB."));
        return {};
    }
    // Already next to the document: link it where it is.
    if (!safeImagePath(root, source.filePath()).isEmpty()) {
        return imageMarkdown(dropped);
    }
    QDir folder(root);
    if (!folder.mkpath("images") || !folder.cd("images")) {
        report(tr("Could not create the images folder next to the document."));
        return {};
    }
    auto name = source.fileName();
    for (int n = 2; folder.exists(name); ++n) {
        name = QStringLiteral("%1-%2.%3").arg(source.completeBaseName()).arg(n).arg(source.suffix());
    }
    if (!QFile::copy(source.filePath(), folder.filePath(name))) {
        report(tr("Could not copy the image next to the document."));
        return {};
    }
    return imageMarkdown(QUrl::fromLocalFile(folder.filePath(name)));
}
bool ViewerController::hasClipboardImage() const
{
    const auto *mime = QGuiApplication::clipboard()->mimeData();
    return mime && mime->hasImage();
}
QString ViewerController::importClipboardImage()
{
    if (!hasClipboardImage()) {
        return {};
    }
    const auto root = QFileInfo(path_).canonicalPath();
    if (path_.isEmpty() || root.isEmpty()) {
        report(tr("Save the document first to paste images."));
        return {};
    }
    const auto image = QGuiApplication::clipboard()->image();
    QByteArray png;
    QBuffer buffer(&png);
    if (image.isNull() || qint64(image.width()) * image.height() > 32 * 1024 * 1024 ||
        !buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG") || png.size() > maxImageSize) {
        report(tr("The pasted image is unreadable or too large (up to 20 MiB as PNG)."));
        return {};
    }
    QDir folder(root);
    if (!folder.mkpath("images") || !folder.cd("images") || !folder.canonicalPath().startsWith(root + '/')) {
        report(tr("Could not use the images folder next to the document."));
        return {};
    }
    const auto path = folder.filePath("clipboard-" + QUuid::createUuid().toString(QUuid::Id128) + ".png");
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(png) != png.size() || !output.commit()) {
        report(tr("Could not save the pasted image next to the document."));
        return {};
    }
    return imageMarkdown(QUrl::fromLocalFile(path));
}
QList<QUrl> ViewerController::localTaskImages(const QString &markdown, const QString &documentPath) const
{
    QList<QUrl> images;
    const auto root = QFileInfo(documentPath).canonicalPath();
    static const QRegularExpression imageLine(R"(^[ \t]*!\[[^\]\n]*\]\(([^()\s]+)\)[ \t\r]*$)",
                                              QRegularExpression::MultilineOption);
    auto matches = imageLine.globalMatch(markdown);
    while (matches.hasNext() && images.size() < 12) {
        const auto url = QUrl::fromEncoded(matches.next().captured(1).toUtf8(), QUrl::StrictMode);
        if (!url.isValid() || !url.isRelative() || !url.authority().isEmpty() || url.hasQuery() || url.hasFragment()) {
            continue;
        }
        const auto file = safeImagePath(root, QDir(root).absoluteFilePath(url.path(QUrl::FullyDecoded)));
        if (!file.isEmpty()) {
            images.push_back(QUrl::fromLocalFile(file));
        }
    }
    return images;
}
bool ViewerController::requestLink(const QUrl &url)
{
    cancelLink();
    if (!quick::isHttpLink(url)) {
        report("Bu bağlantı türüne izin verilmiyor.");
        return false;
    }
    pendingLink_ = url;
    emit pendingLinkChanged();
    return true;
}
void ViewerController::cancelLink()
{
    if (!pendingLink_.isEmpty()) {
        pendingLink_.clear();
        emit pendingLinkChanged();
    }
}
bool ViewerController::confirmLink()
{
    if (!quick::isHttpLink(pendingLink_)) {
        return false;
    }
    const auto url = pendingLink_;
    cancelLink();
    if (!QDesktopServices::openUrl(url)) {
        report("Bağlantı tarayıcıda açılamadı.");
        return false;
    }
    return true;
}
void ViewerController::bindModel()
{
    // Rebind the active conversation before releasing any QML-referenced controllers.
    auto oldReviews = std::move(additionalReviews_);
    additionalReviews_.clear();
    selectAgentSession(0);
    primaryReview_.reset(model_.get());
    emit agentSessionsChanged();
    connect(model_.get(), &quick::PlanListModel::sessionChanged, this, &ViewerController::stateChanged);
    connect(model_.get(), &quick::PlanListModel::draftsChanged, this, &ViewerController::stateChanged);
    connect(model_.get(), &quick::PlanListModel::errorOccurred, this, &ViewerController::report);
}
void ViewerController::report(const QString &message)
{
    error_ = message;
    emit errorChanged();
}
void ViewerController::clearError()
{
    error_.clear();
    emit errorChanged();
}
bool ViewerController::openPath(const QString &path, bool discard)
{
    if (pendingChanges() && !discard) {
        report("Kaydedilmemiş değişiklikler var. Kaydedin veya vazgeçmeyi onaylayın.");
        return false;
    }
    try {
        auto loaded = LocalStore::load(path);
        auto next =
            std::make_unique<quick::PlanListModel>(std::make_shared<Session>(planCodec(), loaded.source.toStdString()));
        // Keep the old model alive until QML has rebound to the new one.
        auto old = std::move(model_);
        model_ = std::move(next);
        bindModel();
        path_ = QFileInfo(path).absoluteFilePath();
        token_ = std::move(loaded.token);
        clearError();
        emit modelChanged();
        emit stateChanged();
        return true;
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
bool ViewerController::openUrl(const QUrl &url, bool discard)
{
    if (!url.isLocalFile()) {
        report("Yalnız yerel dosyalar açılabilir.");
        return false;
    }
    return openPath(url.toLocalFile(), discard);
}
bool ViewerController::reload(bool discard)
{
    if (path_.isEmpty()) {
        report("Önce bir dosya açın.");
        return false;
    }
    return openPath(path_, discard);
}
bool ViewerController::save()
{
    if (path_.isEmpty()) {
        report("Önce bir dosya açın veya yeni bir konuma kaydedin.");
        return false;
    }
    if (!model_->applyAllNotes()) {
        return false;
    }
    try {
        auto snapshot = model_->session()->snapshot();
        token_ = LocalStore::save(path_, QByteArray::fromStdString(snapshot.source), token_);
        model_->session()->markSaved(snapshot);
        clearError();
        emit stateChanged();
        return true;
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
bool ViewerController::saveAs(const QUrl &url)
{
    if (!url.isLocalFile()) {
        report("Yeni kayıt konumu yerel dosya olmalıdır.");
        return false;
    }
    if (!model_->applyAllNotes()) {
        return false;
    }
    try {
        auto snapshot = model_->session()->snapshot();
        auto path = url.toLocalFile();
        auto token = LocalStore::save(path, QByteArray::fromStdString(snapshot.source), {});
        path_ = QFileInfo(path).absoluteFilePath();
        token_ = std::move(token);
        model_->session()->markSaved(snapshot);
        clearError();
        emit modelChanged();
        emit stateChanged();
        return true;
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
} // namespace foluma::desktop
