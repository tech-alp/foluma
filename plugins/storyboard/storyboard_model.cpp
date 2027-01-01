#include "storyboard_model.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace foluma::storyboard
{
namespace
{
QString executable()
{
    const auto configured = qEnvironmentVariable("FOLUMA_QRAFT_EXECUTABLE");
    if (configured.isEmpty()) {
        return QStandardPaths::findExecutable(QStringLiteral("qraft"));
    }
    const QFileInfo file(configured);
    return file.isAbsolute() && file.isFile() && file.isExecutable() ? file.canonicalFilePath() : QString();
}
QString portLabel(const QString &id)
{
    if (id == QStringLiteral("a") || id == QStringLiteral("b")) {
        return id.toUpper();
    }
    if (id == QStringLiteral("main")) {
        return StoryboardModel::tr("Main");
    }
    if (id == QStringLiteral("end")) {
        return StoryboardModel::tr("End");
    }
    return StoryboardModel::tr("Video");
}
} // namespace

StoryboardModel::StoryboardModel(QObject *parent) :
    QObject(parent), program_(executable()), scratch_(QDir::temp().filePath("foluma-storyboard-XXXXXX"))
{
    process_.setStandardOutputFile(QProcess::nullDevice());
    connect(&process_, &QProcess::readyReadStandardError, this,
            [this] { stderr_ = (stderr_ + process_.readAllStandardError()).right(8192); });
    connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        stderr_ = (stderr_ + process_.readAllStandardError()).right(8192);
        finishRender(code == 0 && status == QProcess::NormalExit, QString::fromUtf8(stderr_).trimmed());
    });
    connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finishRender(false, process_.errorString());
        }
    });
}
StoryboardModel::~StoryboardModel()
{
    if (process_.state() != QProcess::NotRunning) {
        disconnect(&process_, nullptr, this, nullptr);
        process_.kill();
        process_.waitForFinished(1000);
    }
}
void StoryboardModel::setText(const QString &text)
{
    if (text_ != text) {
        text_ = text;
        refresh();
    }
}
void StoryboardModel::setDocumentPath(const QString &path)
{
    if (documentPath_ != path) {
        // The host workspace can outlive the currently open document. A preview
        // and any pending render belong only to the document that requested them.
        cancelRender();
        const auto oldPreview = preview_.toLocalFile();
        preview_.clear();
        previewSpec_ = {};
        notice_.clear();
        documentPath_ = path;
        refresh();
        if (!oldPreview.isEmpty()) {
            QFile::remove(oldPreview);
        }
    }
}
QUrl StoryboardModel::projectFolder() const
{
    return documentPath_.isEmpty() ? QUrl{} : QUrl::fromLocalFile(QFileInfo(documentPath_).absolutePath());
}
void StoryboardModel::refresh()
{
    problem_.clear();
    storyboard_ = Storyboard::parse(text_.toUtf8(), problem_);
    plan_ = storyboard_ ? storyboard_->compile(documentPath_, problem_) : std::nullopt;
    if (plan_ && program_.isEmpty()) {
        problem_ = tr("Qraft was not found. Set FOLUMA_QRAFT_EXECUTABLE to its local executable.");
    }
    order_ = plan_ ? storyboard_->timelineOrder() : std::nullopt;
    ++generation_;
    emit changed();
    emit renderChanged();
}
QVariantList StoryboardModel::nodes() const
{
    QVariantList result;
    if (!storyboard_) {
        return result;
    }
    for (const auto &node : storyboard_->graph.nodes) {
        QVariantList inputs, outputs;
        const auto ports = catalog().value(node.kind);
        // Keep the logical order as displayed in the graph and inspector.
        for (const auto &name : QStringList{"a", "b", "main", "end", "input"}) {
            if (ports.inputs.contains(name)) {
                const auto *link = storyboard_->graph.incoming({node.id, name});
                inputs.append(
                    QVariantMap{{"id", name},
                                {"label", portLabel(name)},
                                {"sourceId", link ? link->from.node : QString()},
                                {"source", link ? storyboard_->graph.find(link->from.node)->title : QString()}});
            }
        }
        for (auto it = ports.outputs.keyBegin(); it != ports.outputs.keyEnd(); ++it) {
            outputs.append(QVariantMap{{"id", *it}, {"label", portLabel(*it)}});
        }
        result.append(QVariantMap{{"id", node.id},
                                  {"kind", node.kind},
                                  {"title", node.title},
                                  {"x", node.x},
                                  {"y", node.y},
                                  {"settings", node.settings.toVariantMap()},
                                  {"inputs", inputs},
                                  {"outputs", outputs},
                                  {"poster", localAsset(documentPath_, node.settings.value("poster").toString())}});
    }
    return result;
}
QVariantList StoryboardModel::edges() const
{
    QVariantList result;
    if (storyboard_) {
        for (const auto &edge : storyboard_->graph.edges) {
            result.append(QVariantMap{
                {"from", edge.from.node}, {"output", edge.from.port}, {"to", edge.to.node}, {"input", edge.to.port}});
        }
    }
    return result;
}
QVariantList StoryboardModel::timeline() const
{
    QVariantList result;
    if (plan_) {
        int start = 0;
        for (const auto value : plan_->segments) {
            const auto part = value.toObject();
            const auto frames = part.value("frames").toInt();
            result.append(QVariantMap{{"id", part.value("id").toString()},
                                      {"title", part.value("title").toString()},
                                      {"start", start},
                                      {"frames", frames},
                                      {"isTransition", part.contains("b")}});
            start += frames;
        }
    }
    return result;
}
QVariantList StoryboardModel::placements() const
{
    QVariantList result;
    if (!order_) {
        return result;
    }
    int start = 0;
    for (const auto &placement : order_->placements) {
        const auto *node = storyboard_->graph.find(placement.link.from.node);
        const bool transition = node->kind == QStringLiteral("transition");
        const auto posterNode =
            transition ? storyboard_->graph.find(storyboard_->graph.incoming({node->id, "a"})->from.node) : node;
        QString detail;
        if (transition) {
            const auto *right = storyboard_->graph.find(storyboard_->graph.incoming({node->id, "b"})->from.node);
            detail = tr("%1 → %2").arg(posterNode->title, right->title);
        }
        result.append(
            QVariantMap{{"id", node->id},
                        {"title", node->title},
                        {"detail", detail},
                        {"start", start},
                        {"frames", placement.frames},
                        {"isTransition", transition},
                        {"poster", localAsset(documentPath_, posterNode->settings.value("poster").toString())}});
        start += placement.frames;
    }
    return result;
}

QVariantList StoryboardModel::sceneCatalog() const
{
    QVariantList result;
    if (!storyboard_) {
        return result;
    }
    for (const auto &node : storyboard_->graph.nodes) {
        if (node.kind != QStringLiteral("source")) {
            continue;
        }
        const auto linked = std::ranges::any_of(storyboard_->graph.edges,
                                                [&](const graph::Edge &edge) { return edge.from.node == node.id; });
        result.append(QVariantMap{{"id", node.id},
                                  {"title", node.title},
                                  {"frames", node.settings.value("frames").toInt()},
                                  {"linked", linked},
                                  {"poster", localAsset(documentPath_, node.settings.value("poster").toString())}});
    }
    return result;
}

bool StoryboardModel::timelineEditable() const
{
    return order_ && !order_->sharedSequence;
}

bool StoryboardModel::publishTimeline(const Storyboard &candidate)
{
    QString error;
    if (!candidate.compile(documentPath_, error)) {
        return refuse(error);
    }
    return publish(candidate);
}

bool StoryboardModel::movePlacements(const QList<int> &indices, int boundary, int expectedGeneration)
{
    if (expectedGeneration != generation_ || !timelineEditable()) {
        return refuse(tr("The timeline changed or is not editable. Start the drag again."));
    }
    auto candidate = *storyboard_;
    QString error;
    if (!candidate.movePlacements(indices, boundary, error)) {
        return error.isEmpty() ? false : refuse(error);
    }
    return publishTimeline(candidate);
}

bool StoryboardModel::insertScene(const QString &id, int boundary, int expectedGeneration)
{
    if (expectedGeneration != generation_ || !timelineEditable()) {
        return refuse(tr("The timeline changed or is not editable. Start the drag again."));
    }
    auto candidate = *storyboard_;
    QString error;
    if (!candidate.insertScene(id, boundary, error)) {
        return refuse(error);
    }
    return publishTimeline(candidate);
}

QUrl StoryboardModel::poster() const
{
    if (plan_ && !plan_->segments.isEmpty()) {
        const auto id = plan_->segments.first().toObject().value("id").toString();
        if (const auto *node = storyboard_->graph.find(id)) {
            return localAsset(documentPath_, node->settings.value("poster").toString());
        }
    }
    return {};
}
bool StoryboardModel::refuse(const QString &message)
{
    notice_ = message;
    emit renderChanged();
    return false;
}
bool StoryboardModel::publish(const Storyboard &candidate)
{
    const auto serialized = candidate.serialize();
    QString error;
    if (!Storyboard::parse(serialized, error)) {
        return refuse(error);
    }
    notice_.clear();
    emit renderChanged();
    emit editRequested(QString::fromUtf8(serialized));
    return true;
}
bool StoryboardModel::connectPorts(const QString &from, const QString &output, const QString &to, const QString &input)
{
    if (!storyboard_) {
        return false;
    }
    auto candidate = *storyboard_;
    QString error;
    if (!candidate.graph.connect({{from, output}, {to, input}}, catalog(), error)) {
        return refuse(error);
    }
    return publish(candidate);
}
QVariantList StoryboardModel::inputChoices(const QString &node, const QString &port) const
{
    QVariantList result = {QVariantMap{{"id", QString{}}, {"title", tr("Not connected")}}};
    if (!storyboard_) {
        return result;
    }
    auto topology = storyboard_->graph;
    topology.disconnect({node, port});
    for (const auto &source : storyboard_->graph.nodes) {
        QString error;
        const graph::Edge connection{{source.id, "video"}, {node, port}};
        if (topology.connect(connection, catalog(), error)) {
            topology.disconnect(connection.to);
            result.append(QVariantMap{{"id", source.id}, {"title", source.title}});
        }
    }
    return result;
}

bool StoryboardModel::setInput(const QString &node, const QString &port, const QString &source)
{
    if (source.isEmpty()) {
        return disconnectInput(node, port);
    }
    if (!storyboard_) {
        return false;
    }
    auto candidate = *storyboard_;
    const graph::Endpoint destination{node, port};
    if (const auto *current = candidate.graph.incoming(destination); current && current->from.node == source) {
        return false;
    }
    candidate.graph.disconnect(destination);
    QString error;
    if (!candidate.graph.connect({{source, "video"}, destination}, catalog(), error)) {
        return refuse(error);
    }
    return publish(candidate);
}

bool StoryboardModel::replaceSource(const QString &id, const QUrl &url)
{
    if (!storyboard_ || !url.isLocalFile()) {
        return false;
    }
    auto candidate = *storyboard_;
    auto *node = candidate.graph.find(id);
    if (!node || node->kind != QStringLiteral("source")) {
        return false;
    }
    const QFileInfo file(url.toLocalFile());
    const auto path = QFileInfo(documentPath_).absoluteDir().relativeFilePath(file.absoluteFilePath());
    if (localAsset(documentPath_, path).isEmpty() || file.suffix() != QStringLiteral("qml")) {
        return refuse(tr("Place the local .qml source inside the storyboard folder first."));
    }
    if (node->settings.value("scene").toString() == path) {
        return false;
    }
    node->settings["scene"] = path;
    node->settings.remove("poster");
    return publish(candidate);
}

bool StoryboardModel::disconnectInput(const QString &node, const QString &port)
{
    if (!storyboard_) {
        return false;
    }
    auto candidate = *storyboard_;
    return candidate.graph.disconnect({node, port}) && publish(candidate);
}
bool StoryboardModel::moveNode(const QString &id, int x, int y)
{
    if (!storyboard_) {
        return false;
    }
    auto candidate = *storyboard_;
    auto *node = candidate.graph.find(id);
    if (!node || (node->x == x && node->y == y)) {
        return false;
    }
    node->x = std::clamp(x, 0, graph::Graph::maxCoordinate);
    node->y = std::clamp(y, 0, graph::Graph::maxCoordinate);
    return publish(candidate);
}
bool StoryboardModel::setFrames(const QString &id, int frames)
{
    if (!storyboard_) {
        return false;
    }
    auto candidate = *storyboard_;
    auto *node = candidate.graph.find(id);
    if (!node || (node->kind != QStringLiteral("source") && node->kind != QStringLiteral("transition")) ||
        node->settings.value("frames").toInt() == frames) {
        return false;
    }
    node->settings["frames"] = frames;
    return publish(candidate);
}
bool StoryboardModel::setTransition(const QString &id, const QString &style, const QString &easing)
{
    if (!storyboard_) {
        return false;
    }
    auto candidate = *storyboard_;
    auto *node = candidate.graph.find(id);
    if (!node || node->kind != QStringLiteral("transition")) {
        return false;
    }
    node->settings["style"] = style;
    node->settings["easing"] = easing;
    return publish(candidate);
}
bool StoryboardModel::addNode(const QString &kind, const QUrl &url)
{
    if (!storyboard_ || storyboard_->graph.nodes.size() >= graph::Graph::maxNodes) {
        return refuse(tr("The graph has reached its node limit."));
    }
    auto candidate = *storyboard_;
    const auto id = QUuid::createUuid().toString(QUuid::Id128);
    const auto lowest = std::ranges::max_element(candidate.graph.nodes, {}, &graph::Node::y);
    const int bottom = lowest == candidate.graph.nodes.end() ? 0 : lowest->y;
    graph::Node node = {id,
                        kind,
                        {},
                        kind == QStringLiteral("source") ? 18 : 240,
                        (std::min) (graph::Graph::maxCoordinate, bottom + 146),
                        {}};
    if (kind == QStringLiteral("source")) {
        const auto directory = QFileInfo(documentPath_).absoluteDir();
        const auto file = QFileInfo(url.toLocalFile());
        const auto path = directory.relativeFilePath(file.absoluteFilePath());
        if (!url.isLocalFile() || localAsset(documentPath_, path).isEmpty() || file.suffix() != QStringLiteral("qml")) {
            return refuse(tr("Place the local .qml source inside the storyboard folder first."));
        }
        node.title = file.completeBaseName().left(100);
        node.settings = {{"scene", path}, {"frames", 90}};
    }
    else if (kind == QStringLiteral("transition")) {
        node.title = tr("Transition");
        node.settings = {{"style", "fade"}, {"easing", "smooth"}, {"frames", 24}};
    }
    else if (kind == QStringLiteral("sequence")) {
        node.title = tr("Sequence");
    }
    else {
        return false;
    }
    candidate.graph.nodes.append(node);
    if (!publish(candidate)) {
        return false;
    }
    emit nodeAdded(id);
    return true;
}
bool StoryboardModel::removeNode(const QString &id)
{
    if (!storyboard_) {
        return false;
    }
    auto candidate = *storyboard_;
    const auto *node = candidate.graph.find(id);
    return node && node->kind != QStringLiteral("output") && candidate.graph.remove(id) && publish(candidate);
}

QJsonObject StoryboardModel::manifest() const
{
    if (!plan_) {
        return {};
    }
    return {{"schemaVersion", 1},
            {"entry", "Composition.qml"},
            {"width", storyboard_->width},
            {"height", storyboard_->height},
            {"fps", storyboard_->fps},
            {"frames", plan_->frames},
            {"props", QJsonObject{{"segments", plan_->segments}}}};
}
void StoryboardModel::renderPreview()
{
    if (scratch_.isValid()) {
        render(scratch_.filePath(QUuid::createUuid().toString(QUuid::Id128) + QStringLiteral(".mp4")), true);
    }
    else {
        refuse(tr("Could not create a private preview folder."));
    }
}
void StoryboardModel::renderFile(const QUrl &url)
{
    if (!url.isLocalFile() || QFileInfo(url.toLocalFile()).suffix() != QStringLiteral("mp4")) {
        refuse(tr("Choose a new local .mp4 file."));
        return;
    }
    render(url.toLocalFile(), false);
}
void StoryboardModel::render(const QString &output, bool preview)
{
    if (busy() || !canRender()) {
        return;
    }
    const QFileInfo destination(output);
    if (!scratch_.isValid() || destination.exists() || destination.isSymLink() || !destination.dir().exists()) {
        refuse(tr("Choose a new MP4 path in an existing folder."));
        return;
    }
    const auto resources = QStringLiteral(":/qt/qml/Foluma/Storyboard/renderer/");
    for (const auto &name : QStringList{"Composition.qml", "SceneSource.qml"}) {
        const auto destination = scratch_.filePath(name);
        if (!QFile::exists(destination) && !QFile::copy(resources + name + QStringLiteral(".in"), destination)) {
            refuse(tr("The packaged Qraft composition is missing."));
            return;
        }
    }
    const auto spec = manifest();
    QFile file(scratch_.filePath(QStringLiteral("render.qraft.json")));
    const auto bytes = QJsonDocument(spec).toJson(QJsonDocument::Compact);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.flush()) {
        refuse(tr("Could not write the Qraft project manifest."));
        return;
    }
    file.close();
    // Own the output staging directory so cancelling Qraft removes its partial files too.
    outputStage_.emplace(destination.dir().filePath(QStringLiteral(".foluma-render-XXXXXX")));
    if (!outputStage_->isValid()) {
        outputStage_.reset();
        refuse(tr("Could not create a render folder beside the output."));
        return;
    }
    pendingOutput_ = output;
    pendingSpec_ = spec;
    pendingPreview_ = preview;
    cancelled_ = false;
    stderr_.clear();
    notice_ = tr("Qraft is rendering %1 frames…").arg(frames());
    // The executable is host configuration, never content from a Markdown document.
    process_.setWorkingDirectory(QFileInfo(documentPath_).absolutePath());
    process_.start(program_, {"render", file.fileName(), outputStage_->filePath(QStringLiteral("video.mp4"))});
    emit renderChanged();
}
void StoryboardModel::cancelRender()
{
    if (busy()) {
        cancelled_ = true;
        process_.kill();
    }
}
void StoryboardModel::finishRender(bool success, const QString &error)
{
    if (!busy()) {
        return;
    }
    const auto staged = outputStage_->filePath(QStringLiteral("video.mp4"));
    if (cancelled_) {
        notice_ = tr("Render cancelled.");
    }
    else if (!success || QFileInfo(staged).size() <= 0) {
        notice_ = tr("Qraft could not render the storyboard. %1").arg(error);
    }
    else if (pendingPreview_ && pendingSpec_ != manifest()) {
        notice_ = tr("The storyboard changed during rendering. Render it again for a current preview.");
    }
    else if (!QFile::rename(staged, pendingOutput_)) {
        notice_ = tr("The render is ready, but the output path is no longer available.");
    }
    else if (pendingPreview_) {
        const auto oldPreview = preview_.toLocalFile();
        preview_ = QUrl::fromLocalFile(pendingOutput_);
        previewSpec_ = pendingSpec_;
        notice_ = tr("Preview ready.");
        if (!oldPreview.isEmpty()) {
            QFile::remove(oldPreview);
        }
    }
    else {
        notice_ = tr("Exported %1.").arg(QFileInfo(pendingOutput_).fileName());
    }
    outputStage_.reset();
    pendingSpec_ = {};
    pendingOutput_.clear();
    emit renderChanged();
}
} // namespace foluma::storyboard
