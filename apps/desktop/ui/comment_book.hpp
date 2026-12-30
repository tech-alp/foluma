#pragma once

#include <QByteArray>
#include <QStringList>
#include <QVariantList>
#include <foluma/anchor.hpp>
#include <span>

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
    bool savedOrphaned = false;
    bool draftOnly = false;
    // Runtime identity, not a persistent identifier across document reloads.
    std::string boundBlockId;
};
class CommentBook
{
public:
    static CommentBook load(const QString &canonicalPath, const QByteArray &fileToken);
    bool save(const QString &canonicalPath, const QByteArray &fileToken, QString &error);
    void checkpoint();
    void newLocation();
    void refresh(const State &, const QString &key, std::span<const std::string> touched = {});
    QVariantList rows(const State &, const QString &key, std::uint64_t revision) const;

    std::vector<CommentThread> threads;
    // An unreadable local file must not be silently replaced.
    QString readError;

private:
    QByteArray diskToken_;
};
} // namespace foluma::desktop
