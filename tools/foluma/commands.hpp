#pragma once

#include <QJsonObject>
#include <QStringList>

namespace foluma::cli
{
#ifdef FOLUMA_HAS_PROJECT_ARCHIVE
int archive(const QStringList &args);
#endif
#ifdef FOLUMA_HAS_SPELLING
int spell(const QStringList &args);
#endif
int attachment(const QStringList &args);
int pdf(int argc, char **argv);
int exportFile(int argc, char **argv);
// Parses each Markdown file as the desktop does. Returns 0 when every file is a valid Foluma plan.
int check(const QStringList &files, bool json);

// Links the installed skills into agent skill folders. `action` is link, unlink or status.
// `agents` may be empty: then agents whose configuration folder exists are used.
int skills(const QString &action, const QStringList &agents, bool dryRun, bool json);

int writeJson(const QJsonObject &object);
} // namespace foluma::cli
