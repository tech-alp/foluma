#pragma once

#include <QByteArray>
#include <QStringList>
#include <QVariantList>
#include <foluma/anchor.hpp>

namespace foluma::desktop
{
struct CommentThread
{
    QString id, quote;
    int start = 0, end = 0;
    PersistentAnchor anchor;
    QStringList messages;
    bool resolved = false;
    bool orphaned = false;
};
class CommentBook
{
public:
    static CommentBook load(const QString &canonicalPath, const QByteArray &fileToken);
    bool save(const QString &canonicalPath, const QByteArray &fileToken, QString &error) const;
    bool refresh(const State &, const QString &key);
    QVariantList rows(const State &, const QString &key, std::uint64_t revision) const;

    std::vector<CommentThread> threads;
    // An unreadable local file must not be silently replaced.
    QString readError;
};
} // namespace foluma::desktop
