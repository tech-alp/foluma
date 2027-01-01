#include "agent_bridge.hpp"
#include "commands.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>
#include <cstdio>
#include <cstring>
#include <foluma/catalog.hpp>
#include <foluma/templates.hpp>

int foluma::cli::writeJson(const QJsonObject &object)
{
    const auto output = QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
    return std::fwrite(output.constData(), 1, output.size(), stdout) == size_t(output.size()) ? 0 : 1;
}
namespace
{
using foluma::cli::writeJson;
QJsonArray templateCatalog()
{
    QJsonArray result;
    for (const auto &entry : foluma::templates()) {
        result.append(QJsonObject{{"id", QString::fromUtf8(entry.id)},
                                  {"title", QString::fromUtf8(entry.title)},
                                  {"documentType", QString::fromUtf8(entry.documentType)},
                                  {"version", int(entry.version)}});
    }
    return result;
}
int fail(const QString &message, int code)
{
    std::fputs(qUtf8Printable(message + '\n'), stderr);
    return code;
}
} // namespace

int main(int argc, char **argv)
{
    if (argc > 1 && std::strcmp(argv[1], "pdf") == 0) {
        return foluma::cli::pdf(argc, argv);
    }
    if (argc > 1 && std::strcmp(argv[1], "export") == 0) {
        return foluma::cli::exportFile(argc, argv);
    }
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
        "command",
#ifdef FOLUMA_HAS_PROJECT_ARCHIVE
        "archive pack|unpack: package Markdown and selected local assets; "
#endif
#ifdef FOLUMA_HAS_SPELLING
        "spell languages | spell DICTIONARY FILE: report Markdown spelling suggestions; "
#endif
        "export formats|FORMAT INPUT.md OUTPUT: export a new file; pdf INPUT.md OUTPUT.pdf: compatibility; attachment "
        "DOCUMENT.md FILE: local file reference; "
        "capabilities: list supported blocks; check FILE...: validate Foluma Markdown plans and flows; "
        "skills link|unlink|status: manage agent skill links; poll: wait for feedback; "
        "reply: read a JSON response from stdin; events: read proposal lifecycle events; "
        "templates list|new ID|skill ID: list or use bundled Markdown templates.");
    parser.addPositionalArgument("SESSION", "Session identifier provided by Foluma.", "[SESSION]");
    parser.process(app); // Handles --help and unknown options, then exits.

    const auto args = parser.positionalArguments();
    if (!args.isEmpty() && args[0] == "attachment") {
        return foluma::cli::attachment(args.mid(1));
    }
#ifdef FOLUMA_HAS_PROJECT_ARCHIVE
    if (!args.isEmpty() && args[0] == "archive") {
        return foluma::cli::archive(args.mid(1));
    }
#endif
#ifdef FOLUMA_HAS_SPELLING
    if (!args.isEmpty() && args[0] == "spell") {
        return foluma::cli::spell(args.mid(1));
    }
#endif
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
    if (!args.isEmpty() && args[0] == "templates") {
        if (args == QStringList{"templates", "list"}) {
            return writeJson({{"templates", templateCatalog()}});
        }
        if (args.size() != 3 || (args[1] != "new" && args[1] != "skill")) {
            return fail("Expected 'templates list', 'templates new ID', or 'templates skill ID'.", 2);
        }
        const auto *entry = foluma::findTemplate(args[2].toStdString());
        if (!entry) {
            return fail("Unknown template: " + args[2], 2);
        }
        if (args[1] == "skill") {
            if (parser.isSet(jsonOption)) {
                return writeJson({{"id", args[2]}, {"skill", QString::fromUtf8(entry->guide)}});
            }
            return std::fwrite(entry->guide.data(), 1, entry->guide.size(), stdout) == entry->guide.size() ? 0 : 1;
        }
        try {
            const auto source = foluma::startTemplate(*entry, QUuid::createUuid().toString(QUuid::Id128).toStdString());
            if (parser.isSet(jsonOption)) {
                return writeJson({{"id", args[2]}, {"markdown", QString::fromStdString(source)}});
            }
            return std::fwrite(source.data(), 1, source.size(), stdout) == source.size() ? 0 : 1;
        }
        catch (const std::exception &error) {
            return fail(QString::fromUtf8(error.what()), 1);
        }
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
        return writeJson({{"plugins", plugins},
                          {"sections", sections},
                          {"templates", templateCatalog()},
                          {"feedback", QJsonObject{{"protocolVersion", 1}, {"changeSetVersion", 1}}}});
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
