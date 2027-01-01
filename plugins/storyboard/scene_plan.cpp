#include "scene_plan.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSet>
#include <QUuid>
#include <algorithm>

namespace foluma::storyboard
{
namespace
{
QString message(const char *text)
{
    return QCoreApplication::translate("QraftStoryboard", text);
}
bool relativePath(const QString &path)
{
    return !path.isEmpty() && path.size() <= 512 && QDir::isRelativePath(path) && !path.contains(u'\\') &&
           !path.contains(u':') && !path.contains(QChar::Null) && QDir::cleanPath(path) == path &&
           path != QStringLiteral("..") && !path.startsWith(QStringLiteral("../"));
}
bool validSettings(const graph::Node &node)
{
    const auto &settings = node.settings;
    if (node.kind == QStringLiteral("source")) {
        const auto scene = settings.value("scene").toString();
        const auto poster = settings.value("poster").toString();
        return graph::integer(settings.value("frames"), 1, Storyboard::maxFrames) && relativePath(scene) &&
               scene.endsWith(QStringLiteral(".qml")) &&
               (!settings.contains("poster") ||
                (relativePath(poster) &&
                 QStringList{"png", "jpg", "jpeg", "webp"}.contains(QFileInfo(poster).suffix().toLower())));
    }
    if (node.kind == QStringLiteral("transition")) {
        return graph::integer(settings.value("frames"), 2, Storyboard::maxTransitionFrames) &&
               QStringList{"fade", "slide", "wipe", "zoom"}.contains(settings.value("style").toString()) &&
               QStringList{"linear", "smooth", "out-cubic"}.contains(settings.value("easing").toString());
    }
    return settings.isEmpty();
}

class Planner
{
public:
    Planner(const graph::Graph &topology, const QString &documentPath, QString &error) :
        topology_(topology), documentPath_(documentPath), error_(error)
    {}

    std::optional<ScenePlan> compile(const graph::Node &node)
    {
        if (--budget_ < 0) {
            error_ = message("The Output expands to too many clips.");
            return std::nullopt;
        }
        if (node.kind == QStringLiteral("source")) {
            const auto clip = source(node);
            return clip ? std::optional<ScenePlan>(ScenePlan{clip->frames, QJsonArray{segment(*clip, 0, clip->frames)}})
                        : std::nullopt;
        }
        if (node.kind == QStringLiteral("output")) {
            const auto *input = child(node, "input");
            return input ? compile(*input) : std::nullopt;
        }
        const bool transition = node.kind == QStringLiteral("transition");
        const auto *left = child(node, transition ? "a" : "main");
        if (!left) {
            return std::nullopt;
        }
        const auto *right = child(node, transition ? "b" : "end");
        if (!right) {
            return std::nullopt;
        }
        if (transition) {
            return blend(node, *left, *right);
        }
        auto first = compile(*left);
        if (!first) {
            return std::nullopt;
        }
        const auto second = compile(*right);
        if (!second) {
            return std::nullopt;
        }
        if (first->frames + second->frames > Storyboard::maxFrames) {
            error_ = message("The sequence exceeds the storyboard frame limit.");
            return std::nullopt;
        }
        first->frames += second->frames;
        for (const auto value : second->segments) {
            first->segments.append(value);
        }
        return first;
    }

private:
    struct Source
    {
        QString id;
        QString title;
        QString url;
        int frames;
    };
    std::optional<Source> source(const graph::Node &node)
    {
        const auto file = localAsset(documentPath_, node.settings.value("scene").toString());
        if (file.isEmpty()) {
            error_ = message("The QML source for “%1” must exist inside the storyboard folder.").arg(node.title);
            return std::nullopt;
        }
        return Source{node.id, node.title, file.toString(QUrl::FullyEncoded), node.settings.value("frames").toInt()};
    }
    const graph::Node *child(const graph::Node &node, const QString &port)
    {
        const auto *edge = topology_.incoming({node.id, port});
        if (!edge) {
            error_ = message("Connect the %1 input on “%2”.").arg(port, node.title);
            return nullptr;
        }
        return topology_.find(edge->from.node);
    }
    static QJsonObject clip(const Source &source, int first) { return {{"url", source.url}, {"first", first}}; }
    static QJsonObject segment(const Source &source, int first, int frames)
    {
        return {{"id", source.id}, {"title", source.title}, {"a", clip(source, first)}, {"frames", frames}};
    }
    std::optional<ScenePlan> blend(const graph::Node &transition, const graph::Node &left, const graph::Node &right)
    {
        const auto first = source(left);
        const auto second = source(right);
        if (!first || !second) {
            return std::nullopt;
        }
        const int overlap = transition.settings.value("frames").toInt();
        if (overlap > (std::min) (first->frames, second->frames)) {
            error_ = message("“%1” is longer than one of its source scenes.").arg(transition.title);
            return std::nullopt;
        }
        const int intro = first->frames - overlap;
        const int outro = second->frames - overlap;
        if (intro + overlap + outro > Storyboard::maxFrames) {
            error_ = message("The transition exceeds the storyboard frame limit.");
            return std::nullopt;
        }
        ScenePlan result = {intro + overlap + outro, {}};
        if (intro > 0) {
            result.segments.append(segment(*first, 0, intro));
        }
        result.segments.append(QJsonObject{
            {"id", transition.id},
            {"title", transition.title},
            {"a", clip(*first, intro)},
            {"b", clip(*second, 0)},
            {"frames", overlap},
            {"style", transition.settings.value("style")},
            {"easing", transition.settings.value("easing")},
        });
        if (outro > 0) {
            result.segments.append(segment(*second, overlap, outro));
        }
        return result;
    }
    const graph::Graph &topology_;
    const QString &documentPath_;
    QString &error_;
    int budget_ = 64;
};
} // namespace

const graph::Catalog &catalog()
{
    static const graph::Catalog types{
        {"source", {{}, {{"video", "scene"}}}},
        {"transition", {{{"a", {"scene"}}, {"b", {"scene"}}}, {{"video", "sequence"}}}},
        {"sequence", {{{"end", {"scene", "sequence"}}, {"main", {"scene", "sequence"}}}, {{"video", "sequence"}}}},
        {"output", {{{"input", {"scene", "sequence"}}}, {}}},
    };
    return types;
}

FencedBlockSpec blockSpec()
{
    return {.type = "foluma-storyboard", .accepts = [](std::string_view text) {
                if (text.size() > Storyboard::maxTextBytes) {
                    return false;
                }
                QString error;
                return Storyboard::parse(QByteArrayView(text).toByteArray(), error).has_value();
            }};
}

std::optional<Storyboard> Storyboard::parse(const QByteArray &text, QString &error)
{
    if (text.size() > maxTextBytes) {
        error = message("The storyboard block is too large.");
        return std::nullopt;
    }
    const auto json = QJsonDocument::fromJson(text);
    if (!json.isObject()) {
        error = message("The storyboard body must be a JSON object.");
        return std::nullopt;
    }
    const auto document = json.object();
    const auto width = graph::integer(document.value("width"), 160, 4096);
    const auto height = graph::integer(document.value("height"), 90, 2160);
    const auto fps = graph::integer(document.value("fps"), 1, 60);
    if (graph::integer(document.value("schemaVersion"), 1, 1) != 1 || !width || !height || *width % 2 || *height % 2 ||
        !fps) {
        error = message("The storyboard needs a supported version, even dimensions and a frame rate.");
        return std::nullopt;
    }
    auto topology = graph::Graph::parse(document, catalog(), error);
    if (!topology) {
        return std::nullopt;
    }
    int outputs = 0;
    for (const auto &node : topology->nodes) {
        outputs += node.kind == QStringLiteral("output") ? 1 : 0;
        if (!validSettings(node)) {
            error = message("“%1” has invalid settings.").arg(node.title);
            return std::nullopt;
        }
    }
    if (outputs != 1) {
        error = message("The storyboard needs exactly one Output.");
        return std::nullopt;
    }
    return Storyboard{document, std::move(*topology), *width, *height, *fps};
}
QByteArray Storyboard::serialize() const
{
    auto object = document;
    graph.write(object);
    return QJsonDocument(object).toJson(QJsonDocument::Indented).trimmed();
}
std::optional<ScenePlan> Storyboard::compile(const QString &documentPath, QString &error) const
{
    const auto output = std::ranges::find(graph.nodes, QStringLiteral("output"), &graph::Node::kind);
    if (output == graph.nodes.end()) {
        error = message("The storyboard has no Output.");
        return std::nullopt;
    }
    return Planner(graph, documentPath, error).compile(*output);
}

std::optional<TimelineOrder> Storyboard::timelineOrder() const
{
    const auto output = std::ranges::find(graph.nodes, QStringLiteral("output"), &graph::Node::kind);
    if (output == graph.nodes.end()) {
        return std::nullopt;
    }
    TimelineOrder result;
    int budget = 64;
    // Flatten only Sequence nodes. A transition, including both of its scenes, is indivisible.
    const auto walk = [&](auto &&self, const graph::Endpoint &input) -> bool {
        if (--budget < 0) {
            return false;
        }
        const auto *edge = graph.incoming(input);
        if (!edge) {
            return false;
        }
        const auto *node = graph.find(edge->from.node);
        if (!node) {
            return false;
        }
        if (node->kind == QStringLiteral("sequence")) {
            const auto uses =
                std::ranges::count_if(graph.edges, [&](const graph::Edge &link) { return link.from.node == node->id; });
            result.sharedSequence |= uses != 1;
            return self(self, {node->id, "main"}) && self(self, {node->id, "end"});
        }
        int frames = node->settings.value("frames").toInt();
        if (node->kind == QStringLiteral("transition")) {
            const auto *first = graph.incoming({node->id, "a"});
            const auto *second = graph.incoming({node->id, "b"});
            if (!first || !second) {
                return false;
            }
            const auto a = graph.find(first->from.node)->settings.value("frames").toInt();
            const auto b = graph.find(second->from.node)->settings.value("frames").toInt();
            if (frames > (std::min) (a, b)) {
                return false;
            }
            frames = a + b - frames;
        }
        result.placements.append({*edge, frames});
        return true;
    };
    if (!walk(walk, {output->id, "input"})) {
        return std::nullopt;
    }
    return result;
}

bool Storyboard::movePlacements(const QList<int> &indices, int boundary, QString &error)
{
    const auto order = timelineOrder();
    if (!order || order->sharedSequence) {
        error = message("Edit shared or incomplete sequences in the graph.");
        return false;
    }
    const auto &placements = order->placements;
    if (indices.isEmpty() || boundary < 0 || boundary > placements.size()) {
        error = message("The timeline drop is outside the current composition.");
        return false;
    }
    QSet<int> selected;
    for (const auto index : indices) {
        if (index < 0 || index >= placements.size() || selected.contains(index)) {
            error = message("The timeline selection is invalid.");
            return false;
        }
        selected.insert(index);
    }
    QList<graph::Endpoint> moved, remaining;
    int removedBeforeBoundary = 0;
    for (int i = 0; i < placements.size(); ++i) {
        if (selected.contains(i)) {
            moved.append(placements.at(i).link.from);
            removedBeforeBoundary += i < boundary ? 1 : 0;
        }
        else {
            remaining.append(placements.at(i).link.from);
        }
    }
    const int insertion = boundary - removedBeforeBoundary;
    for (int i = 0; i < moved.size(); ++i) {
        remaining.insert(insertion + i, moved.at(i));
    }
    auto candidate = graph;
    bool changed = false;
    for (int i = 0; i < placements.size(); ++i) {
        if (remaining.at(i) != placements.at(i).link.from) {
            candidate.disconnect(placements.at(i).link.to);
            changed = true;
        }
    }
    if (!changed) {
        return false;
    }
    for (int i = 0; i < placements.size(); ++i) {
        if (remaining.at(i) != placements.at(i).link.from &&
            !candidate.connect({remaining.at(i), placements.at(i).link.to}, catalog(), error)) {
            return false;
        }
    }
    graph = std::move(candidate);
    return true;
}

bool Storyboard::insertScene(const QString &id, int boundary, QString &error)
{
    const auto order = timelineOrder();
    if (!order || order->sharedSequence) {
        error = message("Edit shared or incomplete sequences in the graph.");
        return false;
    }
    const auto *scene = graph.find(id);
    if (!scene || scene->kind != QStringLiteral("source")) {
        error = message("Only a scene source can be linked from the catalog.");
        return false;
    }
    if (boundary < 0 || boundary > order->placements.size() || order->placements.isEmpty()) {
        error = message("The timeline drop is outside the current composition.");
        return false;
    }
    if (graph.nodes.size() >= graph::Graph::maxNodes) {
        error = message("The graph has reached its node limit.");
        return false;
    }
    const bool append = boundary == order->placements.size();
    const auto target = order->placements.at(append ? boundary - 1 : boundary).link;
    auto candidate = graph;
    const auto sequence = QUuid::createUuid().toString(QUuid::Id128);
    const auto *parent = graph.find(target.to.node);
    const int bottom = std::ranges::max_element(graph.nodes, {}, &graph::Node::y)->y;
    candidate.nodes.append({sequence,
                            "sequence",
                            message("Sequence"),
                            (std::max) (0, parent->x - 185),
                            (std::min) (graph::Graph::maxCoordinate, bottom + 160),
                            {}});
    candidate.disconnect(target.to);
    const graph::Endpoint linked{id, "video"};
    if (!candidate.connect({append ? target.from : linked, {sequence, "main"}}, catalog(), error) ||
        !candidate.connect({append ? linked : target.from, {sequence, "end"}}, catalog(), error) ||
        !candidate.connect({{sequence, "video"}, target.to}, catalog(), error)) {
        return false;
    }
    graph = std::move(candidate);
    return true;
}

QUrl localAsset(const QString &documentPath, const QString &relative)
{
    if (documentPath.isEmpty() || !relativePath(relative)) {
        return {};
    }
    const QFileInfo document(documentPath);
    const auto base = QFileInfo(document.absolutePath()).canonicalFilePath();
    const QFileInfo file(QDir(base).filePath(relative));
    const auto path = file.canonicalFilePath();
    if (base.isEmpty() || !file.isFile() || !path.startsWith(base.endsWith(u'/') ? base : base + u'/')) {
        return {};
    }
    return QUrl::fromLocalFile(path);
}
} // namespace foluma::storyboard
