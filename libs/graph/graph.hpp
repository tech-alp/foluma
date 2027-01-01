#pragma once

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QStringList>
#include <optional>

namespace foluma::graph
{
struct Ports
{
    QMap<QString, QStringList> inputs;
    QMap<QString, QString> outputs;
};
using Catalog = QMap<QString, Ports>;

struct Endpoint
{
    QString node;
    QString port;
    bool operator==(const Endpoint &) const = default;
};

struct Edge
{
    Endpoint from;
    Endpoint to;
    bool operator==(const Edge &) const = default;
};

struct Node
{
    QString id;
    QString kind;
    QString title;
    int x;
    int y;
    QJsonObject settings;
};

// Only topology and presentation coordinates. No QML, Qanava or application-specific behavior.
struct Graph
{
    static constexpr int maxNodes = 32;
    static constexpr int maxEdges = 64;
    static constexpr int maxCoordinate = 20000;

    QList<Node> nodes;
    QList<Edge> edges;

    static std::optional<Graph> parse(const QJsonObject &, const Catalog &, QString &error);
    void write(QJsonObject &) const;
    const Node *find(const QString &) const;
    Node *find(const QString &);
    const Edge *incoming(const Endpoint &) const;
    // On failure the graph is unchanged. Success preserves insertion order.
    bool connect(const Edge &, const Catalog &, QString &error);
    bool disconnect(const Endpoint &);
    bool remove(const QString &);
};

std::optional<int> integer(const QJsonValue &, int minimum, int maximum);
} // namespace foluma::graph
