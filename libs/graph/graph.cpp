#include "graph.hpp"

#include <QCoreApplication>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace foluma::graph
{
namespace
{
QString message(const char *text)
{
    return QCoreApplication::translate("FolumaGraph", text);
}
bool identifier(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("\\A[a-zA-Z0-9][a-zA-Z0-9_-]{0,47}\\z"));
    return pattern.match(text).hasMatch();
}
Endpoint endpoint(const QJsonValue &value)
{
    const auto object = value.toObject();
    if (object.size() != 2) {
        return {};
    }
    return {object.value("node").toString(), object.value("port").toString()};
}
QJsonObject json(const Endpoint &value)
{
    return {{"node", value.node}, {"port", value.port}};
}
} // namespace

std::optional<int> integer(const QJsonValue &value, int minimum, int maximum)
{
    if (!value.isDouble()) {
        return std::nullopt;
    }
    const double number = value.toDouble();
    if (!std::isfinite(number) || number < minimum || number > maximum || std::trunc(number) != number) {
        return std::nullopt;
    }
    return static_cast<int>(number);
}

const Node *Graph::find(const QString &id) const
{
    const auto node = std::ranges::find(nodes, id, &Node::id);
    return node == nodes.end() ? nullptr : &*node;
}
Node *Graph::find(const QString &id)
{
    const auto node = std::ranges::find(nodes, id, &Node::id);
    return node == nodes.end() ? nullptr : &*node;
}
const Edge *Graph::incoming(const Endpoint &to) const
{
    const auto edge = std::ranges::find(edges, to, &Edge::to);
    return edge == edges.end() ? nullptr : &*edge;
}
bool Graph::connect(const Edge &edge, const Catalog &catalog, QString &error)
{
    const auto *from = std::as_const(*this).find(edge.from.node);
    const auto *to = std::as_const(*this).find(edge.to.node);
    if (!from || !to) {
        error = message("The connection references a missing node.");
        return false;
    }
    const auto output = catalog.value(from->kind).outputs.value(edge.from.port);
    const auto input = catalog.value(to->kind).inputs.value(edge.to.port);
    if (output.isEmpty() || !input.contains(output)) {
        error = message("These ports carry incompatible data.");
        return false;
    }
    if (incoming(edge.to)) {
        error = message("Disconnect this input before connecting a different source.");
        return false;
    }
    if (edges.size() >= maxEdges) {
        error = message("The graph has too many connections.");
        return false;
    }
    // If the target already reaches the source, adding this edge closes a cycle.
    QStringList pending{edge.to.node};
    QSet<QString> visited;
    while (!pending.isEmpty()) {
        const auto next = pending.takeLast();
        if (next == edge.from.node) {
            error = message("This connection would create a loop.");
            return false;
        }
        if (visited.contains(next)) {
            continue;
        }
        visited.insert(next);
        for (const auto &existing : std::as_const(edges)) {
            if (existing.from.node == next) {
                pending.append(existing.to.node);
            }
        }
    }
    edges.append(edge);
    return true;
}
bool Graph::disconnect(const Endpoint &to)
{
    return edges.removeIf([&](const Edge &edge) { return edge.to == to; }) != 0;
}
bool Graph::remove(const QString &id)
{
    if (nodes.removeIf([&](const Node &node) { return node.id == id; }) == 0) {
        return false;
    }
    edges.removeIf([&](const Edge &edge) { return edge.from.node == id || edge.to.node == id; });
    return true;
}
std::optional<Graph> Graph::parse(const QJsonObject &object, const Catalog &catalog, QString &error)
{
    const auto nodes = object.value("nodes");
    const auto edges = object.value("edges");
    if (!nodes.isArray() || !edges.isArray() || nodes.toArray().size() > maxNodes ||
        edges.toArray().size() > maxEdges) {
        error = message("Expected a bounded list of nodes and connections.");
        return std::nullopt;
    }
    Graph graph;
    for (const auto value : nodes.toArray()) {
        const auto data = value.toObject();
        const auto id = data.value("id").toString();
        const auto kind = data.value("kind").toString();
        const auto title = data.value("title").toString();
        const auto x = integer(data.value("x"), 0, maxCoordinate);
        const auto y = integer(data.value("y"), 0, maxCoordinate);
        if (data.size() != 6 || !identifier(id) || graph.find(id) || !catalog.contains(kind) ||
            title.trimmed().isEmpty() || title.size() > 100 || !x || !y || !data.value("settings").isObject()) {
            error = message("A graph node has an invalid ID, kind, title, position or settings.");
            return std::nullopt;
        }
        graph.nodes.append({id, kind, title, *x, *y, data.value("settings").toObject()});
    }
    for (const auto value : edges.toArray()) {
        const auto data = value.toObject();
        if (data.size() != 2) {
            error = message("A connection must contain exactly an output and an input.");
            return std::nullopt;
        }
        if (!graph.connect({endpoint(data.value("from")), endpoint(data.value("to"))}, catalog, error)) {
            return std::nullopt;
        }
    }
    return graph;
}
void Graph::write(QJsonObject &object) const
{
    QJsonArray records, links;
    for (const auto &node : nodes) {
        records.append(QJsonObject{{"id", node.id},
                                   {"kind", node.kind},
                                   {"title", node.title},
                                   {"x", node.x},
                                   {"y", node.y},
                                   {"settings", node.settings}});
    }
    for (const auto &edge : edges) {
        links.append(QJsonObject{{"from", json(edge.from)}, {"to", json(edge.to)}});
    }
    object["nodes"] = records;
    object["edges"] = links;
}
} // namespace foluma::graph
