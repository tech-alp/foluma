#include "agent_bridge.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cstdio>
#include <foluma/plan.hpp>

namespace
{
int writeJson(const QJsonObject &object)
{
    const auto output = QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
    return std::fwrite(output.constData(), 1, output.size(), stdout) == size_t(output.size()) ? 0 : 1;
}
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
    const QCommandLineOption jsonOption("json", "Output capabilities as JSON.");
    parser.addOption(jsonOption);
    parser.addPositionalArgument(
        "command",
        "capabilities: list supported blocks; poll: wait for feedback; reply: read a JSON response from stdin.");
    parser.addPositionalArgument("SESSION", "Session identifier provided by Foluma.", "[SESSION]");
    parser.process(app); // Handles --help and unknown options, then exits.

    const auto args = parser.positionalArguments();
    if (args == QStringList{"capabilities"}) {
        QJsonArray plugins;
        for (const auto &plugin : foluma::builtInPlugins().plugins()) {
            QJsonArray blocks;
            for (const auto &block : plugin->viewBlocks()) {
                blocks.append(QJsonObject{{"type", QString::fromStdString(block.type)},
                                          {"version", int(block.version)},
                                          {"example", QString::fromStdString(block.example)}});
            }
            plugins.append(QJsonObject{{"id", QString::fromStdString(plugin->type())}, {"blocks", blocks}});
        }
        return writeJson({{"plugins", plugins}});
    }
    if (parser.isSet(jsonOption) || args.size() != 2 || args[1].isEmpty() ||
        (args[0] != "poll" && args[0] != "reply")) {
        QCommandLineParser::showMessageAndExit(QCommandLineParser::MessageType::Error,
                                               "Expected 'poll SESSION' or 'reply SESSION'. See --help.\n", 2);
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
