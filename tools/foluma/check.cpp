#include "commands.hpp"

#include <QFile>
#include <QJsonArray>
#include <algorithm>
#include <cstdio>
#include <foluma/plan.hpp>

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
    int tasks = 0, views = 0;
    try {
        const auto state = planCodec()->parse(source);
        if (!state.model && state.type != "markdown") {
            throw std::runtime_error("Unsupported block type: " + state.type);
        }
        const auto &model = plan(state);
        const auto viewBlocks = PlanPlugin{}.viewBlocks();
        tasks = int(model.tasks.size());
        if (state.type != "foluma.plan" || model.metadata.empty()) {
            errors.append(problem(0, "No ```foluma plan block"));
        }
        for (const auto &block : state.blocks) {
            if (block.type == "view-source") {
                // The editor shows such a block as plain text instead of a view.
                errors.append(problem(lineOf(source, block.begin),
                                      "View block is not shown: unknown type, source other than the plan blockId, "
                                      "inside a task section, or no matching closing line"));
            }
            else if (std::ranges::contains(viewBlocks, block.type, &ViewBlockSpec::type)) {
                ++views;
            }
        }
    }
    catch (const std::exception &error) {
        errors.append(problem(0, QString::fromUtf8(error.what())));
    }
    return {{"path", path}, {"ok", errors.isEmpty()}, {"tasks", tasks}, {"views", views}, {"errors", errors}};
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
            std::printf("%s: ok, %d tasks, %d views\n", qUtf8Printable(path), result.value("tasks").toInt(),
                        result.value("views").toInt());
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
