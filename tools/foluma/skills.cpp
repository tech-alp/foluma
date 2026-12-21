#include "commands.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <algorithm>
#include <cstdio>

namespace foluma::cli
{
namespace
{
struct Agent
{
    QString name, configDir, skillsDir;
};
QList<Agent> knownAgents()
{
    const auto home = QDir::homePath();
    const auto claude = qEnvironmentVariable("CLAUDE_CONFIG_DIR", home + "/.claude");
    const auto codex = qEnvironmentVariable("CODEX_HOME", home + "/.codex");
    return {{"claude", claude, claude + "/skills"}, {"codex", codex, home + "/.agents/skills"}};
}
QString skillsDir()
{
    const QDir executableDir(QCoreApplication::applicationDirPath());
    const auto buildDir = QFileInfo(QStringLiteral(FOLUMA_BUILD_CLI_DIR)).canonicalFilePath();
    if (!buildDir.isEmpty() && executableDir.canonicalPath() == buildDir) {
        return QStringLiteral(FOLUMA_BUILD_SKILLS_DIR);
    }
    return QDir::cleanPath(executableDir.absoluteFilePath(QStringLiteral(FOLUMA_INSTALLED_SKILLS_DIR)));
}
enum class State
{
    Missing,
    Linked,
    Broken,
    Conflict,
};
const char *stateName(State state)
{
    switch (state) {
    case State::Missing:
        return "missing";
    case State::Linked:
        return "linked";
    case State::Broken:
        return "broken";
    case State::Conflict:
        return "conflict";
    }
    return "";
}
State stateOf(const QString &link, const QString &source)
{
    const QFileInfo info(link);
    if (!info.isSymLink()) {
        return info.exists() ? State::Conflict : State::Missing;
    }
    const auto target = info.symLinkTarget();
    if (QDir::cleanPath(target) != QDir::cleanPath(source)) {
        return State::Conflict;
    }
    if (!QFileInfo::exists(target)) {
        return State::Broken;
    }
    return State::Linked;
}
} // namespace

int skills(const QString &action, const QStringList &requested, bool dryRun, bool json)
{
    const auto root = skillsDir();
    QStringList names;
    for (const auto &entry : QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (QFileInfo::exists(entry.absoluteFilePath() + "/SKILL.md")) {
            names << entry.fileName();
        }
    }
    if (names.isEmpty()) {
        std::fprintf(stderr, "No skills in %s\n", qUtf8Printable(root));
        return 1;
    }
    QList<Agent> agents;
    for (const auto &agent : knownAgents()) {
        // Without --agent only installed agents are touched; a named agent gets its folder created.
        if (requested.isEmpty() ? QFileInfo::exists(agent.configDir) || QFileInfo::exists(agent.skillsDir)
                                : requested.contains(agent.name)) {
            agents << agent;
        }
    }
    for (const auto &name : requested) {
        if (std::none_of(agents.begin(), agents.end(), [&](const Agent &a) { return a.name == name; })) {
            std::fprintf(stderr, "Unknown agent: %s (use claude, codex)\n", qUtf8Printable(name));
            return 2;
        }
    }
    if (agents.isEmpty()) {
        std::fprintf(stderr, "No agent found. Pass --agent claude,codex\n");
        return 1;
    }

    bool ok = true;
    QJsonArray rows;
    for (const auto &agent : agents) {
        const auto &dir = agent.skillsDir;
        for (const auto &name : names) {
            const auto source = root + "/" + name;
            const auto link = dir + "/" + name;
            const auto before = stateOf(link, source);
            auto after = before;
            QString note;
            if (action == "link" && before != State::Linked) {
                if (before == State::Conflict) {
                    note = "exists and is not a Foluma link; left unchanged";
                    ok = false;
                }
                else if (dryRun) {
                    note = "would link";
                }
                else {
                    const bool cleared = before == State::Missing || QFile::remove(link);
                    if (cleared && QDir().mkpath(dir) && QFile::link(source, link)) {
                        after = State::Linked;
                    }
                    else {
                        note = "cannot create the link";
                        ok = false;
                    }
                }
            }
            else if (action == "unlink" && before != State::Missing && before != State::Conflict) {
                if (dryRun) {
                    note = "would remove";
                }
                else if (QFile::remove(link)) {
                    after = State::Missing;
                }
                else {
                    note = "cannot remove the link";
                    ok = false;
                }
            }
            else if (action == "status" && before != State::Linked) {
                ok = false;
            }
            QJsonObject row{{"agent", agent.name}, {"skill", name}, {"path", link}, {"state", stateName(after)}};
            if (after != before) {
                row.insert("was", stateName(before));
            }
            if (!note.isEmpty()) {
                row.insert("note", note);
            }
            rows.append(row);
            if (!json) {
                std::printf("%s %s: %s%s%s%s\n", qUtf8Printable(agent.name), qUtf8Printable(name), stateName(after),
                            after != before ? qUtf8Printable(QString(" (was %1)").arg(stateName(before))) : "",
                            dryRun && action != "status" ? " [dry run]" : "",
                            note.isEmpty() ? "" : qUtf8Printable(" - " + note));
            }
        }
    }
    if (json && writeJson({{"ok", ok}, {"skills", root}, {"links", rows}}) != 0) {
        return 1;
    }
    return ok ? 0 : 1;
}
} // namespace foluma::cli
