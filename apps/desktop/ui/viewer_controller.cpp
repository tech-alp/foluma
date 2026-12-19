#include "viewer_controller.hpp"
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <markdown_renderer.hpp>

namespace foluma::desktop
{
ViewerController::ViewerController(QObject *parent) :
    QObject(parent), model_(std::make_unique<quick::PlanListModel>(
                         std::make_shared<Session>(planCodec(), "# Foluma\n\nBir plan dosyası açın.\n")))
{
    connect(&review_, &ReviewController::changed, this, &ViewerController::stateChanged);
    connect(&review_, &ReviewController::draftsChanged, this, &ViewerController::stateChanged);
    connect(&review_, &ReviewController::errorOccurred, this, &ViewerController::report);
    bindModel();
}
namespace
{
QString safeImagePath(const QString &root, const QString &path)
{
    const QFileInfo info(path);
    const auto canonical = info.canonicalFilePath();
    static const QStringList formats{"png", "jpg", "jpeg", "webp", "gif"};
    return !root.isEmpty() && canonical.startsWith(root + '/') && info.isFile() && info.size() <= 20 * 1024 * 1024 &&
                   formats.contains(info.suffix(), Qt::CaseInsensitive)
               ? canonical
               : QString{};
}
} // namespace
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
    review_.reset(model_.get());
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
