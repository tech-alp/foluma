#include "viewer_controller.hpp"
#include "document_export.hpp"
#include "document_files.hpp"
#include "project_paths.hpp"
#include <QBuffer>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeData>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryFile>
#include <QTimer>
#include <QUuid>
#include <algorithm>
#include <foluma/catalog.hpp>
#include <foluma/flow.hpp>
#include <foluma/question.hpp>
#include <foluma/templates.hpp>
#include <markdown_renderer.hpp>
#include <milestone.hpp>
#ifdef FOLUMA_WITH_LINK_PREVIEW
#include <url_attributes.hpp>
#endif
#ifdef FOLUMA_WITH_STORYBOARD
#include <scene_plan.hpp>
#endif

namespace foluma::desktop
{
namespace
{
bool nativePath(const QString &path)
{
    return QFileInfo(path).fileName().endsWith(".foluma.json", Qt::CaseInsensitive);
}
bool jsonPath(const QString &path)
{
    return QFileInfo(path).suffix().compare("json", Qt::CaseInsensitive) == 0;
}
qint64 nativeLimit(bool native)
{
    return native ? static_cast<qint64>(JsonBlockCodec::MaxSourceBytes) : -1;
}
std::shared_ptr<const Codec> documentCodec(bool native = false)
{
    if (native) {
        static const auto codec = [] {
            auto validators = milestone::milestoneValidators();
#ifdef FOLUMA_WITH_LINK_PREVIEW
            validators.emplace("foluma-link-preview", [](const nlohmann::json &properties) {
                if (!properties.contains("url") || !properties.at("url").is_string()) {
                    return false;
                }
                return links::allowedUrl(
                    QUrl(QString::fromStdString(properties.at("url").get<std::string>()), QUrl::StrictMode));
            });
#endif
            return std::make_shared<JsonBlockCodec>(std::move(validators));
        }();
        return codec;
    }
    static const auto registry = [] {
        auto plugins = defaultCatalog();
        plugins.add(milestone::milestoneBlock());
#ifdef FOLUMA_WITH_STORYBOARD
        plugins.add(storyboard::blockSpec());
#endif
#ifdef FOLUMA_WITH_LINK_PREVIEW
        plugins.add(links::blockSpec());
#endif
        return plugins;
    }();
    return std::make_shared<MarkdownCodec>(registry);
}
// The worker writes only in our private stage. QTemporaryFile::rename is atomic and,
// unlike QFile::rename, never falls back to a non-atomic copy/delete.
bool publishVisualOutput(const QTemporaryDir &stage, const QString &destination)
{
    if (project::newDestination(destination) != destination) {
        return false;
    }
    const auto path = project::ordinaryFile(stage.path(), QFileInfo(destination).fileName());
    QFile source(path);
    if (path.isEmpty() || !source.open(QIODevice::ReadOnly) || source.size() < 100 ||
        source.size() > 128LL * 1024 * 1024) {
        return false;
    }
    QTemporaryFile output(stage.filePath("publish-XXXXXX"));
    if (!output.open()) {
        return false;
    }
    const auto expected = source.size();
    qint64 copied = 0;
    while (copied < expected) {
        const auto data = source.read((std::min) (expected - copied, 1024LL * 1024));
        if (data.isEmpty() || output.write(data) != data.size()) {
            return false;
        }
        copied += data.size();
    }
    if (!output.flush() || output.error() != QFileDevice::NoError || !output.rename(destination)) {
        return false;
    }
    output.setAutoRemove(false);
    return true;
}

struct OpenedDocument
{
    std::shared_ptr<Session> session;
    QByteArray token;
};
OpenedDocument readDocument(const QString &path)
{
    const bool native = nativePath(path);
    if (jsonPath(path) && !native) {
        throw std::runtime_error(
            QCoreApplication::translate("foluma::desktop::ViewerController",
                                        "Only .foluma.json native block documents can be opened as JSON.")
                .toStdString());
    }
    auto loaded = LocalStore::load(path, nativeLimit(native));
    auto session = std::make_shared<Session>(documentCodec(native), loaded.source.toStdString());
    // Keep the existing read-only Markdown diagnostic, but never open a malformed native document.
    if (native && !session->editable()) {
        throw std::runtime_error(session->diagnostic());
    }
    return {std::move(session), std::move(loaded.token)};
}
} // namespace
bool ViewerController::linkPreviewAvailable() const
{
#ifdef FOLUMA_WITH_LINK_PREVIEW
    return true;
#else
    return false;
#endif
}
bool ViewerController::storyboardAvailable() const
{
#ifdef FOLUMA_WITH_STORYBOARD
    return true;
#else
    return false;
#endif
}
ViewerController::ViewerController(QObject *parent) : QObject(parent)
{
    plans_.push_back(makePlan(std::make_unique<quick::PlanListModel>(
        std::make_shared<Session>(documentCodec(), "# Foluma\n\nOpen a plan file.\n"))));
}
ViewerController::~ViewerController()
{
    // Stop the worker before members (especially the private stage) are destroyed.
    if (visualProcess_) {
        disconnect(visualProcess_, nullptr, this, nullptr);
        if (visualProcess_->state() != QProcess::NotRunning) {
            visualProcess_->kill();
            visualProcess_->waitForFinished();
        }
        delete visualProcess_;
        visualProcess_ = nullptr;
    }
}

std::unique_ptr<ViewerController::OpenPlan> ViewerController::makePlan(std::unique_ptr<quick::PlanListModel> model)
{
    auto plan = std::make_unique<OpenPlan>();
    plan->id = QUuid::createUuid().toString(QUuid::Id128);
    plan->model = std::move(model);
    connectReview(&plan->primaryReview);
    bindModel(*plan);
    return plan;
}
void ViewerController::connectReview(ReviewController *review)
{
    connect(review, &ReviewController::changed, this, &ViewerController::stateChanged);
    connect(review, &ReviewController::draftsChanged, this, &ViewerController::stateChanged);
    connect(review, &ReviewController::errorOccurred, this, &ViewerController::report);
}
ReviewController *ViewerController::review()
{
    return current().activeAgentSession == 0 ? &current().primaryReview
                                             : current().additionalReviews[current().activeAgentSession - 1].get();
}
void ViewerController::retranslate()
{
    emit agentSessionsChanged();
    emit current().model -> sessionChanged();
}
QStringList ViewerController::agentSessions() const
{
    QStringList sessions;
    for (std::size_t index = 0; index <= current().additionalReviews.size(); ++index) {
        sessions << tr("Agent %1").arg(index + 1);
    }
    return sessions;
}
bool ViewerController::OpenPlan::hasConversation() const
{
    const auto hasMessages = [](const ReviewController &review) {
        return review.hasDrafts() || !review.messages().isEmpty();
    };
    return hasMessages(primaryReview) ||
           std::ranges::any_of(additionalReviews, [&](const auto &review) { return hasMessages(*review); });
}
bool ViewerController::OpenPlan::hasDocumentEdits() const
{
    return model->dirty() || model->hasDrafts() || commentsPending ||
           std::ranges::any_of(comments.threads, &CommentThread::draftOnly);
}
bool ViewerController::OpenPlan::pendingChanges() const
{
    return hasDocumentEdits() || primaryReview.hasDrafts() ||
           std::ranges::any_of(additionalReviews, [](const auto &review) { return review->hasDrafts(); });
}
bool ViewerController::hasConversation() const
{
    return current().hasConversation();
}
bool ViewerController::pendingChanges() const
{
    return current().pendingChanges();
}
bool ViewerController::workspaceHasPendingChanges() const
{
    return std::ranges::any_of(plans_, [](const auto &plan) { return plan->pendingChanges(); });
}
bool ViewerController::workspaceHasDocumentEdits() const
{
    return std::ranges::any_of(plans_, [](const auto &plan) { return plan->hasDocumentEdits(); });
}
bool ViewerController::workspaceHasConversation() const
{
    return std::ranges::any_of(plans_, [](const auto &plan) { return plan->hasConversation(); });
}
void ViewerController::addAgentSession()
{
    if (model()->document()->blockNative()) {
        return;
    }
    auto next = std::make_unique<ReviewController>();
    next->reset(current().model.get(), current().id);
    connectReview(next.get());
    current().additionalReviews.push_back(std::move(next));
    emit agentSessionsChanged();
    selectAgentSession(static_cast<int>(current().additionalReviews.size()));
}
void ViewerController::selectAgentSession(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) > current().additionalReviews.size() ||
        current().activeAgentSession == index) {
        return;
    }
    current().activeAgentSession = index;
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
QVariantList ViewerController::insertableViews(quick::DocumentSession *document) const
{
    // QML also reads document.revision to refresh the menu when blocks change.
    QVariantList entries;
    if (!document) {
        return entries;
    }
    const auto session = document->session();
    const auto &state = session->state();
    const auto plugin = defaultCatalog().find(state.type);
    if (!session->editable() || !plugin || state.blockId.empty()) {
        return entries;
    }
    for (const auto &view : plugin->viewBlocks()) {
        if (std::ranges::any_of(state.blocks, [&](const Block &block) { return block.type == view.type; })) {
            continue;
        }
        auto snippet = QString::fromStdString(view.example);
        snippet.replace(QStringLiteral("source=\"main\""),
                        QStringLiteral("source=\"%1\"").arg(QString::fromStdString(state.blockId)));
        entries.push_back(QVariantMap{{"type", QString::fromStdString(view.type)}, {"markdown", snippet}});
    }
    return entries;
}
QVariantList ViewerController::documentTemplates() const
{
    QVariantList result;
    for (const auto &entry : foluma::templates()) {
        result.push_back(QVariantMap{{"id", QString::fromUtf8(entry.id)}, {"title", QString::fromUtf8(entry.title)}});
    }
    result.push_back(QVariantMap{{"id", "native-milestones"}, {"title", tr("Native milestone document")}});
    return result;
}
bool ViewerController::newFromTemplate(const QString &id)
{
    const bool native = id == "native-milestones";
    const auto *entry = native ? nullptr : findTemplate(id.toStdString());
    if (!native && !entry) {
        report(tr("Unknown document template."));
        return false;
    }
    try {
        const auto documentId = QUuid::createUuid().toString(QUuid::Id128);
        std::string source;
        if (native) {
            const QJsonArray blocks{
                QJsonObject{{"id", "brief"},
                            {"type", "foluma-milestone"},
                            {"properties", QJsonObject{{"title", tr("Define the launch brief")}, {"done", true}}}},
                QJsonObject{{"id", "review"},
                            {"type", "foluma-milestone"},
                            {"properties", QJsonObject{{"title", tr("Review the first cut")}, {"done", false}}}},
                QJsonObject{{"id", "publish"},
                            {"type", "foluma-milestone"},
                            {"properties", QJsonObject{{"title", tr("Approve the final release")}, {"done", false}}}}};
            source =
                QJsonDocument(
                    QJsonObject{{"format", "foluma.blocks"}, {"version", 1}, {"id", documentId}, {"blocks", blocks}})
                    .toJson(QJsonDocument::Indented)
                    .toStdString();
        }
        else {
            source = startTemplate(*entry, documentId.toStdString());
        }
        auto session = std::make_shared<Session>(documentCodec(native), std::move(source));
        if (!session->editable()) {
            report(QString::fromStdString(session->diagnostic()));
            return false;
        }
        // A starter document is not on disk yet. Keep it dirty until its first successful Save As.
        session->markSaved({"", 0});
        auto plan = makePlan(std::make_unique<quick::PlanListModel>(std::move(session)));
        if (plans_.size() == 1 && current().path.isEmpty() && !pendingChanges() && !hasConversation()) {
            auto old = std::move(plans_.front());
            plans_.front() = std::move(plan);
            notifyPlanChanged();
        }
        else {
            plans_.push_back(std::move(plan));
            selectPlan(static_cast<int>(plans_.size() - 1));
        }
        return true;
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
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
    if (model()->document()->blockNative()) {
        report(tr("This action is only available for Markdown documents."));
        return {};
    }
    const auto root = QFileInfo(current().path).canonicalPath();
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
    if (model()->document()->blockNative()) {
        report(tr("This action is only available for Markdown documents."));
        return {};
    }
    const auto root = QFileInfo(current().path).canonicalPath();
    if (current().path.isEmpty() || root.isEmpty()) {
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
    if (!folder.mkpath("images") || !folder.cd("images") || !folder.canonicalPath().startsWith(root + '/')) {
        report(tr("Could not use the images folder next to the document."));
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
    if (model()->document()->blockNative()) {
        report(tr("This action is only available for Markdown documents."));
        return {};
    }
    if (!hasClipboardImage()) {
        return {};
    }
    const auto root = QFileInfo(current().path).canonicalPath();
    if (current().path.isEmpty() || root.isEmpty()) {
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
    // The title after the target is the caption of the image.
    static const QRegularExpression imageLine(
        R"rx(^[ \t]*!\[[^\]\n]*\]\(([^()\s]+)(?:[ \t]+["'(][^\n]*["')])?[ \t]*\)[ \t\r]*$)rx",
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
QUrl ViewerController::documentFolder() const
{
    return path().isEmpty() ? QUrl{} : QUrl::fromLocalFile(QFileInfo(path()).absolutePath());
}
QString ViewerController::attachmentMarkdown(const QUrl &selected)
{
    if (model()->document()->blockNative()) {
        report(tr("This action is only available for Markdown documents."));
        return {};
    }
    const auto markdown = files::attachmentMarkdown(path(), selected);
    if (markdown.isEmpty()) {
        report(tr("Choose a file in the saved Markdown document’s folder (or a subfolder), up to 64 MiB."));
    }
    return markdown;
}
QVariantMap ViewerController::attachmentInfo(const QString &markdown, const QString &documentPath) const
{
    const auto attachment = files::inspectAttachment(documentPath, markdown);
    if (!attachment) {
        return {};
    }
    return {{"available", true},
            {"name", attachment.name},
            {"path", attachment.relativePath},
            {"type", attachment.mimeType},
            {"size", QLocale().formattedDataSize(attachment.bytes)}};
}
bool ViewerController::revealAttachment(const QString &markdown)
{
    // Revalidate at the explicit click, not when the card is first drawn. Never launch an attachment.
    const auto attachment = files::inspectAttachment(path(), markdown);
    if (!attachment ||
        !QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(attachment.absolutePath).absolutePath()))) {
        report(tr("The attachment could not be found in the document folder."));
        return false;
    }
    return true;
}
QVariantList ViewerController::exportFormats() const
{
    if (model()->document()->blockNative()) {
        return {};
    }
    QVariantList formats;
    for (const auto &descriptor : files::exportFormats()) {
        formats.append(QVariantMap{{"id", descriptor.id},
                                   {"title", descriptor.title},
                                   {"suffix", descriptor.suffix},
                                   {"description", descriptor.description},
                                   {"pageOptions", descriptor.pageOptions},
                                   {"visualInDesktop", descriptor.visualInDesktop}});
    }
    return formats;
}
bool ViewerController::exportDocument(const QString &format, const QUrl &destination, const QString &pageSize,
                                      int marginMillimeters)
{
    if (model()->document()->blockNative()) {
        report(tr("Native block documents support Save As, not Markdown export."));
        return false;
    }
    if (!destination.isLocalFile() || !destination.authority().isEmpty() || destination.hasQuery() ||
        destination.hasFragment()) {
        report(tr("Choose a new local export file."));
        return false;
    }
    if (!model()->session()->editable() || model()->hasDrafts()) {
        report(tr("Finish the document edits before exporting."));
        return false;
    }
    const auto selected = files::exportFormat(format);
    if (!selected || (pageSize != "a4" && pageSize != "letter")) {
        report(tr("Choose an available format and paper size."));
        return false;
    }
    const auto result = files::exportDocument(
        model()->source(), *selected, destination.toLocalFile(),
        {pageSize == "letter" ? files::ExportPageSize::Letter : files::ExportPageSize::A4, marginMillimeters});
    if (!result) {
        report(result.error);
        return false;
    }
    clearError();
    return true;
}
bool ViewerController::exportPdf(const QUrl &destination)
{
    return exportDocument("pdf", destination, "a4", 16);
}
bool ViewerController::openVisualSnapshot(const QString &markdown, const QString &originalPath)
{
    const auto source = markdown.toUtf8();
    if (source.size() > 2 * 1024 * 1024 || !markdown.isValidUtf16() || markdown.contains(QChar::Null)) {
        return false;
    }
    auto session = std::make_shared<Session>(documentCodec(), source.toStdString());
    if (!session->editable()) {
        return false;
    }
    auto snapshot = makePlan(std::make_unique<quick::PlanListModel>(std::move(session)));
    if (snapshot->model->blocks()->rowCount() < 1 || snapshot->model->blocks()->rowCount() > 300) {
        return false;
    }
    // The original path is only a base for existing local image/attachment references. Do not load the file or
    // sidecars.
    snapshot->path = originalPath;
    plans_.clear();
    plans_.push_back(std::move(snapshot));
    activePlan_ = 0;
    notifyPlanChanged();
    return true;
}
bool ViewerController::startVisualExport(const QString &format, const QUrl &destination, const QString &pageSize,
                                         int marginMillimeters, const QVariantMap &appearance)
{
    if (model()->document()->blockNative()) {
        report(tr("Native block documents support Save As, not Markdown export."));
        return false;
    }
    if (visualExportBusy()) {
        report(tr("An export is already running."));
        return false;
    }
    const auto selected = files::exportFormat(format);
    const auto path = project::newDestination(destination.toLocalFile());
    if (!selected || (*selected != files::ExportFormat::Pdf && *selected != files::ExportFormat::Html) ||
        !destination.isLocalFile() || !destination.authority().isEmpty() || destination.hasQuery() ||
        destination.hasFragment() || path.isEmpty() ||
        QFileInfo(path).suffix().compare(format, Qt::CaseInsensitive) != 0) {
        report(tr("Choose a new local PDF or HTML file."));
        return false;
    }
    if (!model()->session()->editable() || model()->hasDrafts() || model()->blocks()->rowCount() < 1 ||
        model()->blocks()->rowCount() > 300 || model()->source().toUtf8().size() > 2 * 1024 * 1024) {
        report(tr("Visual export supports committed documents of up to 300 blocks and 2 MiB."));
        return false;
    }
    if ((pageSize != "a4" && pageSize != "letter") ||
        (marginMillimeters != 8 && marginMillimeters != 16 && marginMillimeters != 24)) {
        report(tr("Choose valid paper settings."));
        return false;
    }
    visualStage_ = std::make_unique<QTemporaryDir>(QFileInfo(path).dir().filePath(".foluma-visual-XXXXXX"));
    if (!visualStage_->isValid()) {
        visualStage_.reset();
        report(tr("Could not prepare the private export snapshot."));
        return false;
    }
    const auto request = visualStage_->filePath("request.json");
    const auto bytes = QJsonDocument(QJsonObject{{"source", model()->source()},
                                                 {"documentPath", this->path()},
                                                 {"destination", visualStage_->filePath(QFileInfo(path).fileName())},
                                                 {"format", format},
                                                 {"pageSize", pageSize},
                                                 {"marginMillimeters", marginMillimeters},
                                                 {"appearance", QJsonObject::fromVariantMap(appearance)}})
                           .toJson(QJsonDocument::Compact);
    QFile input(request);
    if (!input.open(QIODevice::WriteOnly | QIODevice::NewOnly) || input.write(bytes) != bytes.size() ||
        !input.flush()) {
        input.close();
        visualStage_.reset();
        report(tr("Could not write the private export snapshot."));
        return false;
    }
    input.close();
    visualDestination_ = path;
    auto *process = new QProcess(this);
    visualProcess_ = process;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("QT_QPA_PLATFORM", "offscreen");
    environment.insert("QT_QUICK_BACKEND", "software");
    environment.insert("QT_SCALE_FACTOR", "2");
    environment.insert("QML_DISABLE_DISK_CACHE", "1");
    process->setProcessEnvironment(environment);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && visualProcess_ == process) {
            finishVisualExport(false, tr("Could not start the isolated visual renderer."));
        }
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
        if (visualProcess_ != process) {
            return;
        }
        const auto reply = QJsonDocument::fromJson(process->readAllStandardOutput());
        const auto result = reply.isObject() ? reply.object() : QJsonObject{};
        const auto ok = status == QProcess::NormalExit && code == 0 && result.value("ok").toBool();
        if (ok && !publishVisualOutput(*visualStage_, visualDestination_)) {
            finishVisualExport(false, tr("Could not publish visual export without replacing an existing file."));
            return;
        }
        const auto message = ok ? tr("Visual export created (%1 pages).").arg(result.value("pages").toInt())
                                : result.value("error").toString(tr("Visual rendering did not finish."));
        finishVisualExport(ok, message);
    });
    QTimer::singleShot(visualTimeout_, process, [process] {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
        }
    });
    emit visualExportBusyChanged();
    process->start(visualExecutable_.isEmpty() ? QCoreApplication::applicationFilePath() : visualExecutable_,
                   {"--visual-export-worker", request});
    return true;
}
void ViewerController::finishVisualExport(bool success, const QString &message)
{
    if (visualProcess_) {
        visualProcess_->deleteLater();
        visualProcess_ = nullptr;
    }
    visualStage_.reset();
    visualDestination_.clear();
    if (success) {
        clearError();
    }
    else {
        report(message);
    }
    emit visualExportBusyChanged();
    emit visualExportFinished(success, message);
}
bool ViewerController::requestLink(const QUrl &url)
{
    cancelLink();
    if (!quick::isHttpLink(url)) {
        report(tr("This type of link is not allowed."));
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
        report(tr("Could not open the link in the browser."));
        return false;
    }
    return true;
}
namespace
{
bool validLocalMessage(const QString &message)
{
    return !message.trimmed().isEmpty() && message.isValidUtf16() && !message.contains(QChar::Null) &&
           message.toUtf8().size() <= 4096;
}
} // namespace
QString ViewerController::OpenPlan::commentKey() const
{
    return path.isEmpty() ? id : ViewerController::normalizedPath(path);
}
QVariantList ViewerController::localComments() const
{
    if (model()->document()->blockNative()) {
        return {};
    }
    const auto &plan = current();
    const auto session = plan.model->session();
    return plan.comments.rows(session->state(), plan.commentKey(), session->revision());
}
bool ViewerController::writeComments(OpenPlan &plan, bool markdownSaved)
{
    QString error;
    if (!plan.comments.save(plan.path.isEmpty() ? QString{} : plan.commentKey(), plan.token, error)) {
        report((markdownSaved ? tr("Markdown saved, but local comments could not be saved: %1")
                              : tr("Could not save local comments: %1"))
                   .arg(error));
        return false;
    }
    plan.commentsPending = false;
    return true;
}
bool ViewerController::saveCommentsAfterMarkdown(OpenPlan &plan)
{
    plan.comments.checkpoint();
    const auto saved = writeComments(plan, true);
    plan.commentsPending = !saved;
    emit stateChanged();
    return saved;
}
bool ViewerController::addLocalComment(const QVariantMap &selection, const QString &message)
{
    if (model()->document()->blockNative()) {
        report(tr("Text comments are only available for Markdown documents."));
        return false;
    }
    auto &plan = current();
    const auto session = plan.model->session();
    if (!validLocalMessage(message) || plan.comments.threads.size() >= 64 ||
        selection.value("revision").toString() != QString::number(session->revision())) {
        report(tr("Select an up-to-date passage and write a comment of 1–4096 UTF-8 bytes (64 threads per file)."));
        return false;
    }
    const auto blockId = selection.value("blockId").toString();
    const auto endBlockId = selection.value("endBlockId").toString();
    const auto kind = selection.value("section").toBool() ? AnchorKind::Section : AnchorKind::Text;
    if (kind == AnchorKind::Text && !endBlockId.isEmpty() && blockId != endBlockId) {
        report(tr("Select a passage within one block for a local comment."));
        return false;
    }
    auto anchor = captureAnchor(session->state(), plan.commentKey().toStdString(), blockId.toStdString(),
                                session->revision(), kind);
    const auto quote = selection.value("quote").toString();
    const auto start = selection.value("start").toInt();
    const auto end = selection.value("end").toInt();
    if (!anchor || quote.trimmed().isEmpty() || quote.size() > 65536 || start < 0 || end <= start ||
        end - start != quote.size()) {
        report(tr("This passage cannot be identified uniquely. Select a single distinct text block or a section."));
        return false;
    }
    const bool draftOnly = plan.path.isEmpty() || session->dirty();
    plan.comments.threads.push_back({QUuid::createUuid().toString(QUuid::Id128),
                                     quote,
                                     start,
                                     end,
                                     std::move(*anchor),
                                     {message.trimmed()},
                                     false,
                                     false,
                                     false,
                                     draftOnly,
                                     blockId.toStdString()});
    if (!draftOnly && !writeComments(plan)) {
        plan.comments.threads.pop_back();
        return false;
    }
    clearError();
    emit localCommentsChanged();
    emit stateChanged();
    return true;
}
bool ViewerController::replyToLocalComment(const QString &id, const QString &message)
{
    auto &plan = current();
    const auto found = std::ranges::find(plan.comments.threads, id, &CommentThread::id);
    if (found == plan.comments.threads.end() || found->resolved || found->messages.size() >= 24 ||
        !validLocalMessage(message)) {
        report(tr("Write a comment of 1–4096 UTF-8 bytes in an open thread (24 messages per thread)."));
        return false;
    }
    found->messages.push_back(message.trimmed());
    if (!found->draftOnly && !writeComments(plan)) {
        found->messages.removeLast();
        return false;
    }
    clearError();
    emit localCommentsChanged();
    emit stateChanged();
    return true;
}
bool ViewerController::resolveLocalComment(const QString &id, bool resolved)
{
    auto &plan = current();
    const auto found = std::ranges::find(plan.comments.threads, id, &CommentThread::id);
    if (found == plan.comments.threads.end() || found->resolved == resolved) {
        return false;
    }
    found->resolved = resolved;
    if (!found->draftOnly && !writeComments(plan)) {
        found->resolved = !resolved;
        return false;
    }
    clearError();
    emit localCommentsChanged();
    emit stateChanged();
    return true;
}
void ViewerController::bindModel(OpenPlan &plan)
{
    plan.primaryReview.reset(plan.model.get(), plan.id);
    plan.commentRevision = plan.model->session()->revision();
    connect(plan.model.get(), &quick::PlanListModel::sessionChanged, this, [this, &plan] {
        const auto session = plan.model->session();
        if (plan.commentRevision != session->revision()) {
            plan.commentRevision = session->revision();
            plan.comments.refresh(session->state(), plan.commentKey(), session->touchedTextBlocks());
        }
        if (&plan == &current() && !plan.comments.threads.empty()) {
            emit localCommentsChanged();
        }
        emit stateChanged();
    });
    connect(plan.model.get(), &quick::PlanListModel::draftsChanged, this, &ViewerController::stateChanged);
    connect(plan.model.get(), &quick::PlanListModel::errorOccurred, this, &ViewerController::report);
}
QString ViewerController::normalizedPath(const QString &path)
{
    const QFileInfo info(path);
    const auto canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}
QVariantList ViewerController::openPlans() const
{
    QVariantList entries;
    for (const auto &plan : plans_) {
        const QFileInfo info(plan->path);
        QString heading;
        if (plan->model->document()->blockNative()) {
            if (nativePath(plan->path)) {
                heading = info.fileName().chopped(QStringLiteral(".foluma.json").size());
            }
            if (heading.isEmpty()) {
                heading = tr("Native block document");
            }
        }
        const auto *blocks = plan->model->blocks();
        for (int row = 0; row < blocks->rowCount(); ++row) {
            const auto index = blocks->index(row);
            if (blocks->data(index, quick::DocumentBlocks::Type).toString() == QStringLiteral("heading") &&
                blocks->data(index, quick::DocumentBlocks::Level).toInt() == 1) {
                heading = blocks->data(index, quick::DocumentBlocks::Content).toString().trimmed();
                if (!heading.isEmpty()) {
                    break;
                }
            }
        }
        entries.append(QVariantMap{{"title", info.fileName()},
                                   {"folder", info.dir().dirName()},
                                   {"path", plan->path},
                                   {"heading", heading},
                                   {"edited", plan->hasDocumentEdits()}});
    }
    return entries;
}
QVariantList ViewerController::planActivity() const
{
    QVariantList entries;
    for (const auto &plan : plans_) {
        auto pending = plan->primaryReview.pendingProposals();
        for (const auto &review : plan->additionalReviews) {
            pending += review->pendingProposals();
        }
        entries.append(QVariantMap{
            {"tasks", plan->model->taskCount()}, {"done", plan->model->completedTaskCount()}, {"pending", pending}});
    }
    return entries;
}
bool ViewerController::selectPlan(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) >= plans_.size()) {
        return false;
    }
    if (activePlan_ != index) {
        activePlan_ = index;
        notifyPlanChanged();
    }
    return true;
}
void ViewerController::notifyPlanChanged()
{
    cancelLink();
    clearError();
    emit modelChanged();
    emit activeAgentSessionChanged();
    emit agentSessionsChanged();
    emit openPlansChanged();
    emit localCommentsChanged();
    emit stateChanged();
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
bool ViewerController::openPath(const QString &path)
{
    const auto key = normalizedPath(path);
    for (std::size_t i = 0; i < plans_.size(); ++i) {
        if (!plans_[i]->path.isEmpty() && normalizedPath(plans_[i]->path) == key) {
            return selectPlan(static_cast<int>(i));
        }
    }
    try {
        const auto absolute = QFileInfo(path).absoluteFilePath();
        auto loaded = readDocument(absolute);
        auto plan = makePlan(std::make_unique<quick::PlanListModel>(std::move(loaded.session)));
        plan->path = absolute;
        plan->token = std::move(loaded.token);
        if (!plan->model->document()->blockNative()) {
            plan->comments = CommentBook::load(plan->commentKey(), plan->token);
            plan->comments.refresh(plan->model->session()->state(), plan->commentKey());
        }
        if (plans_.size() == 1 && current().path.isEmpty() && !pendingChanges() && !hasConversation()) {
            auto old = std::move(plans_.front());
            plans_.front() = std::move(plan);
            notifyPlanChanged();
        }
        else {
            plans_.push_back(std::move(plan));
            selectPlan(static_cast<int>(plans_.size() - 1));
        }
        return true;
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
bool ViewerController::openUrl(const QUrl &url, bool)
{
    if (!url.isLocalFile()) {
        report(tr("Only local files can be opened."));
        return false;
    }
    return openPath(url.toLocalFile());
}
bool ViewerController::reload(bool discard)
{
    if (current().path.isEmpty()) {
        report(tr("Open a file first."));
        return false;
    }
    if (pendingChanges() && !discard) {
        report(tr("Unsaved changes. Save or confirm discard before reloading."));
        return false;
    }
    try {
        auto loaded = readDocument(current().path);
        auto next = std::make_unique<quick::PlanListModel>(std::move(loaded.session));
        auto oldModel = std::move(current().model);
        auto oldReviews = std::move(current().additionalReviews);
        current().additionalReviews.clear();
        current().activeAgentSession = 0;
        current().model = std::move(next);
        current().token = std::move(loaded.token);
        current().commentsPending = false;
        if (!current().model->document()->blockNative()) {
            current().comments = CommentBook::load(current().commentKey(), current().token);
            current().comments.refresh(current().model->session()->state(), current().commentKey());
        }
        bindModel(current());
        notifyPlanChanged();
        return true;
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
bool ViewerController::save()
{
    return savePlan(current());
}
bool ViewerController::saveAllDocuments()
{
    for (std::size_t i = 0; i < plans_.size(); ++i) {
        auto &plan = *plans_[i];
        if (plan.hasDocumentEdits() && !savePlan(plan)) {
            const auto why = error_;
            selectPlan(static_cast<int>(i));
            report(why);
            return false;
        }
    }
    return true;
}
bool ViewerController::savePlan(OpenPlan &plan)
{
    if (plan.path.isEmpty()) {
        report(tr("Open a file first, or save to a new location."));
        return false;
    }
    if (!plan.model->applyAllNotes()) {
        return false;
    }
    try {
        auto snapshot = plan.model->session()->snapshot();
        const bool native = plan.model->document()->blockNative();
        plan.token =
            LocalStore::save(plan.path, QByteArray::fromStdString(snapshot.source), plan.token, nativeLimit(native));
        plan.model->session()->markSaved(snapshot);
        plan.primaryReview.documentSaved(snapshot.revision);
        for (const auto &review : plan.additionalReviews) {
            review->documentSaved(snapshot.revision);
        }
        clearError();
        if (native) {
            emit stateChanged();
            return true;
        }
        return saveCommentsAfterMarkdown(plan);
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
bool ViewerController::saveAs(const QUrl &url)
{
    if (!url.isLocalFile()) {
        report(tr("The new location must be a local file."));
        return false;
    }
    const auto selected = url.toLocalFile();
    const bool native = model()->document()->blockNative();
    if ((native && !nativePath(selected)) || (!native && jsonPath(selected))) {
        report(native ? tr("Save native block documents with the .foluma.json extension.")
                      : tr("Markdown cannot be saved as a JSON block document."));
        return false;
    }
    const auto path = normalizedPath(selected);
    for (const auto &plan : plans_) {
        if (plan.get() != &current() && !plan->path.isEmpty() && path == normalizedPath(plan->path)) {
            report(tr("This file is already open in another plan."));
            return false;
        }
    }
    if (!current().path.isEmpty() && path == normalizedPath(current().path)) {
        return save();
    }
    if (!current().model->applyAllNotes()) {
        return false;
    }
    try {
        auto snapshot = current().model->session()->snapshot();
        auto token = LocalStore::save(path, QByteArray::fromStdString(snapshot.source), {}, nativeLimit(native));
        current().path = path;
        current().token = std::move(token);
        auto &plan = current();
        plan.comments.newLocation();
        for (auto &thread : plan.comments.threads) {
            thread.anchor.documentKey = plan.commentKey().toStdString();
        }
        plan.model->session()->markSaved(snapshot);
        plan.primaryReview.documentSaved(snapshot.revision);
        for (const auto &review : plan.additionalReviews) {
            review->documentSaved(snapshot.revision);
        }
        clearError();
        const auto saved = native || saveCommentsAfterMarkdown(plan);
        emit modelChanged();
        if (native) {
            emit stateChanged();
        }
        emit openPlansChanged();
        emit localCommentsChanged();
        return saved;
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
}
} // namespace foluma::desktop
