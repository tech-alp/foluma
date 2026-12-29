#include "agent_bridge.hpp"
#include "commands.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cstdio>
#include <foluma/catalog.hpp>

int foluma::cli::writeJson(const QJsonObject &object)
{
    const auto output = QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
    return std::fwrite(output.constData(), 1, output.size(), stdout) == size_t(output.size()) ? 0 : 1;
}
namespace
{
using foluma::cli::writeJson;
int fail(const QString &message, int code)
{
    std::fputs(qUtf8Printable(message + '\n'), stderr);
    return code;
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("foluma");

    QCommandLineParser parser;
    parser.setApplicationDescription("Exchange review messages with a local Foluma session.");
    parser.addHelpOption();
    const QCommandLineOption jsonOption("json", "Output capabilities, check and skills results as JSON.");
    const QCommandLineOption agentOption("agent", "skills: agents to use, comma-separated (claude, codex).", "names");
    const QCommandLineOption dryRunOption("dry-run", "skills: show the changes without making them.");
    const QCommandLineOption afterOption("after", "events: last observed event cursor.", "cursor", "0");
    parser.addOptions({jsonOption, agentOption, dryRunOption, afterOption});
    parser.addPositionalArgument(
        "command", "capabilities: list supported blocks; check FILE...: validate Foluma Markdown plans and flows; "
                   "skills link|unlink|status: manage agent skill links; poll: wait for feedback; "
                   "reply: read a JSON response from stdin; events: read proposal lifecycle events.");
    parser.addPositionalArgument("SESSION", "Session identifier provided by Foluma.", "[SESSION]");
    parser.process(app); // Handles --help and unknown options, then exits.

    const auto args = parser.positionalArguments();
    if (!args.isEmpty() && args[0] == "check") {
        if (args.size() < 2) {
            QCommandLineParser::showMessageAndExit(QCommandLineParser::MessageType::Error,
                                                   "Expected 'check FILE...'. See --help.\n", 2);
        }
        return foluma::cli::check(args.mid(1), parser.isSet(jsonOption));
    }
    if (!args.isEmpty() && args[0] == "skills") {
        if (args.size() != 2 || !QStringList{"link", "unlink", "status"}.contains(args[1])) {
            QCommandLineParser::showMessageAndExit(QCommandLineParser::MessageType::Error,
                                                   "Expected 'skills link|unlink|status'. See --help.\n", 2);
        }
        auto agents = parser.value(agentOption).split(',', Qt::SkipEmptyParts);
        for (auto &agent : agents) {
            agent = agent.trimmed();
        }
        return foluma::cli::skills(args[1], agents, parser.isSet(dryRunOption), parser.isSet(jsonOption));
    }
    if (args == QStringList{"capabilities"}) {
        QJsonArray plugins;
        const auto &registry = foluma::defaultCatalog();
        for (const auto &plugin : registry.plugins()) {
            QJsonArray blocks;
            for (const auto &block : plugin->viewBlocks()) {
                blocks.append(QJsonObject{{"type", QString::fromStdString(block.type)},
                                          {"version", int(block.version)},
                                          {"example", QString::fromStdString(block.example)}});
            }
            plugins.append(QJsonObject{{"id", QString::fromStdString(plugin->type())}, {"blocks", blocks}});
        }
        QJsonArray sections;
        for (const auto &section : registry.sectionBlocks()) {
            sections.append(QJsonObject{{"type", QString::fromStdString(section.name)},
                                        {"version", int(section.version)},
                                        {"example", QString::fromStdString(section.example)}});
        }
        return writeJson({{"plugins", plugins}, {"sections", sections}});
    }
    if (args.size() == 2 && args[0] == "events" && !args[1].isEmpty()) {
        const auto response = foluma::agent::sendRequest(
            args[1], {{"command", "events"}, {"protocolVersion", 1}, {"after", parser.value(afterOption)}}, 5000);
        return response.contains("error") ? fail(response.value("error").toString(), 1) : writeJson(response);
    }
    if (parser.isSet(afterOption) || parser.isSet(jsonOption) || args.size() != 2 || args[1].isEmpty() ||
        (args[0] != "poll" && args[0] != "reply")) {
        QCommandLineParser::showMessageAndExit(
            QCommandLineParser::MessageType::Error,
            "Expected 'poll SESSION', 'reply SESSION' or 'events SESSION'. See --help.\n", 2);
    }
    const bool poll = args[0] == "poll";

    QJsonObject request;
    if (!poll) {
        QFile input;
        if (!input.open(stdin, QIODevice::ReadOnly)) {
            return fail("Cannot read stdin", 2);
        }
        const auto bytes = input.read(foluma::agent::maxFrame + 1);
        request = QJsonDocument::fromJson(bytes).object();
        if (bytes.size() > foluma::agent::maxFrame || !request.value("requestId").isString()) {
            return fail("Reply must be a JSON object with requestId", 2);
        }
    }
    request.insert("command", args[0]);

    // poll waits until the user leaves feedback; reply only waits for the ack.
    const auto response = foluma::agent::sendRequest(args[1], request, poll ? -1 : 5000);
    if (response.contains("error")) {
        return fail(response.value("error").toString(), 1);
    }
    return writeJson(response);
}
