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
};

QUrl localAsset(const QString &documentPath, const QString &relativePath);
} // namespace foluma::storyboard
