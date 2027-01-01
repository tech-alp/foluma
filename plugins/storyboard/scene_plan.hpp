#pragma once

#include <QJsonArray>
#include <QUrl>
#include <foluma/markdown.hpp>
#include <graph.hpp>

namespace foluma::storyboard
{
const graph::Catalog &catalog();
FencedBlockSpec blockSpec();

struct ScenePlan
{
    int frames = 0;
    QJsonArray segments;
};

// A placement is an existing input edge in the ordered composition, not a new scene.
struct TimelinePlacement
{
    graph::Edge link;
    int frames;
};

struct TimelineOrder
{
    QList<TimelinePlacement> placements;
    bool sharedSequence = false;
};

struct Storyboard
{
    static constexpr int maxFrames = 18000;
    static constexpr int maxTransitionFrames = 1200;
    static constexpr int maxTextBytes = 128 * 1024;

    QJsonObject document;
    graph::Graph graph;
    int width;
    int height;
    int fps;

    // Missing links are allowed in an editing draft. Invalid links and settings are not.
    static std::optional<Storyboard> parse(const QByteArray &, QString &error);
    QByteArray serialize() const;
    std::optional<ScenePlan> compile(const QString &documentPath, QString &error) const;
    std::optional<TimelineOrder> timelineOrder() const;
    // Destination is an insertion boundary in the original order (0..count).
    // Mutations are atomic and preserve transition inputs and source identity.
    bool movePlacements(const QList<int> &indices, int boundary, QString &error);
    bool insertScene(const QString &id, int boundary, QString &error);
};

QUrl localAsset(const QString &documentPath, const QString &relativePath);
} // namespace foluma::storyboard
