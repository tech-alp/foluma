#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace foluma::spelling
{
struct Issue
{
    QString word;
    QStringList suggestions;
};

// Source ranges in already-extracted prose, before Unicode normalization.
struct WordSpan
{
    QString word;
    qsizetype offset;
    qsizetype length;
};
QList<WordSpan> wordsInProse(const QString &prose);

struct Report
{
    QList<Issue> issues = {};
    QString error = {};
    bool truncated = false;
};

inline constexpr qsizetype maxMarkdownBytes = 128 * 1024;

QStringList dictionaries();
// Call on the application thread: the platform spell backend may depend on its native UI toolkit.
Report checkMarkdown(const QString &markdown, const QString &dictionary);
} // namespace foluma::spelling
