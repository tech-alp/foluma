#include "commands.hpp"

#include <QFile>
#include <QJsonArray>
#include <algorithm>
#include <cstdio>
#include <foluma/flow.hpp>
#include <foluma/plan.hpp>
#include <foluma/question.hpp>
#include <set>

namespace foluma::cli
{
namespace
{
int lineOf(const std::string &source, std::size_t offset)
{
    return 1 + int(std::count(source.begin(), source.begin() + std::min(offset, source.size()), '\n'));
}
QJsonObject problem(int line, const QString &message)
{
    QJsonObject result{{"message", message}};
    if (line > 0) {
        result.insert("line", line);
    }
    return result;
}
QJsonObject checkFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {{"path", path}, {"ok", false}, {"errors", QJsonArray{problem(0, file.errorString())}}};
    }
    const auto source = file.readAll().toStdString();
    QJsonArray errors;
    // What the document counts: "tasks" for a plan, "steps" for a flow.
    QString items = "tasks";
    int count = 0, views = 0, questions = 0;
    try {
        auto plugins = builtInPlugins();
        plugins.add(std::make_shared<FlowPlugin>());
        plugins.add(questionBlock());
        const auto state = MarkdownCodec(plugins).parse(source);
        if (!state.model && state.type != "markdown") {
            throw std::runtime_error("Unsupported block type: " + state.type);
        }
        std::set<std::string> ids;
        for (const auto &block : state.blocks) {
            const auto text = source.substr(block.begin, block.end - block.begin);
            if (block.type == "question") {
                ++questions;
                if (const auto id = readQuestion(text)->id; !ids.insert(id).second) {
                    errors.append(
                        problem(lineOf(source, block.begin), "Duplicate question: " + QString::fromStdString(id)));
                }
            }
            else if (block.type == "markdown" && text.starts_with("<!-- foluma-question:")) {
                errors.append(problem(lineOf(source, block.begin),
                                      "Question is not shown: it needs a heading on the line above, two or more "
                                      "'- [ ]' options with a name, at most one of them checked, and a valid "
                                      "'suggest' number"));
            }
        }
        if (!state.model && questions == 0 && errors.isEmpty()) {
            throw std::runtime_error("No ```foluma plan or flow block, and no question");
        }
        const auto viewBlocks = state.model ? plugins.get(state.type)->viewBlocks() : std::vector<ViewBlockSpec>{};
        if (state.type == "foluma.flow") {
            items = "steps";
            count = int(flow(state).steps.size());
        }
        else if (state.model) {
            count = int(plan(state).tasks.size());
        }
        for (const auto &block : state.blocks) {
            if (block.type == "view-source") {
                // The editor shows such a block as plain text instead of a view.
                errors.append(problem(lineOf(source, block.begin),
                                      "View block is not shown: unknown type, source other than the blockId, "
                                      "inside a task or step section, or no matching closing line"));
            }
            else if (std::ranges::contains(viewBlocks, block.type, &ViewBlockSpec::type)) {
                ++views;
            }
        }
    }
    catch (const std::exception &error) {
        errors.append(problem(0, QString::fromUtf8(error.what())));
    }
    return {{"path", path},   {"ok", errors.isEmpty()}, {items, count},
            {"views", views}, {"questions", questions}, {"errors", errors}};
}
} // namespace

int check(const QStringList &files, bool json)
{
    QJsonArray results;
    bool ok = true;
    for (const auto &path : files) {
        const auto result = checkFile(path);
        ok = ok && result.value("ok").toBool();
        results.append(result);
        if (json) {
            continue;
        }
        if (result.value("ok").toBool()) {
            const QString items = result.contains("steps") ? "steps" : "tasks";
            const auto questions = result.value("questions").toInt();
            std::printf("%s: ok, %d %s, %d views%s\n", qUtf8Printable(path), result.value(items).toInt(),
                        qUtf8Printable(items), result.value("views").toInt(),
                        questions ? qUtf8Printable(QStringLiteral(", %1 questions").arg(questions)) : "");
            continue;
        }
        for (const auto &value : result.value("errors").toArray()) {
            const auto error = value.toObject();
            const auto line = error.value("line").toInt();
            std::fprintf(stderr, "%s%s: %s\n", qUtf8Printable(path),
                         line > 0 ? qUtf8Printable(":" + QString::number(line)) : "",
                         qUtf8Printable(error.value("message").toString()));
        }
    }
    if (json && writeJson({{"ok", ok}, {"files", results}}) != 0) {
        return 1;
    }
    return ok ? 0 : 1;
}
} // namespace foluma::cli
