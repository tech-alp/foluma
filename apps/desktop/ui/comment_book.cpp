#include "comment_book.hpp"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace foluma::desktop
{
namespace
{
constexpr auto maxBytes = 4 * 1024 * 1024;
QString fileName(const QString &path)
{
    const auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (root.isEmpty()) {
        return {};
    }
    const auto hash = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(root).filePath("comments/" + QString::fromLatin1(hash) + ".json");
}
QJsonObject encode(const CommentThread &thread)
{
    const auto &a = thread.anchor;
    return {{"id", thread.id},
            {"kind", a.kind == AnchorKind::Section ? "section" : "text"},
            {"documentId", QString::fromStdString(a.documentId)},
            {"documentType", QString::fromStdString(a.documentType)},
            {"sourceBlockId", QString::fromStdString(a.sourceBlockId)},
            {"sectionId", QString::fromStdString(a.sectionId)},
            {"blockType", QString::fromStdString(a.blockType)},
            {"markdown", QString::fromStdString(a.markdown)},
            {"capturedRevision", QString::number(a.capturedRevision)},
            {"start", thread.start},
            {"end", thread.end},
            {"quote", thread.quote},
            {"messages", QJsonArray::fromStringList(thread.messages)},
            {"resolved", thread.resolved},
            {"orphaned", thread.orphaned}};
}
} // namespace
CommentBook CommentBook::load(const QString &path, const QByteArray &fileToken)
{
    CommentBook book;
    QFile file(fileName(path));
    if (!file.exists()) {
        return book;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        book.readError = file.errorString();
        return book;
    }
    const auto bytes = file.read(maxBytes + 1);
    const auto root = QJsonDocument::fromJson(bytes).object();
    if (bytes.size() > maxBytes || root.value("version") != 1 || !root.value("threads").isArray() ||
        root.value("threads").toArray().size() > 64) {
        book.readError = "Invalid local comment file";
        return book;
    }
    const bool sameSource = !fileToken.isEmpty() && fileToken.toHex() == root.value("snapshot").toString().toLatin1();
    for (const auto &entry : root.value("threads").toArray()) {
        const auto row = entry.toObject();
        const auto string = [&](const char *field) { return row.value(QLatin1StringView(field)).toString(); };
        const bool section = string("kind") == "section";
        PersistentAnchor anchor{section ? AnchorKind::Section : AnchorKind::Text,
                                path.toStdString(),
                                string("documentId").toStdString(),
                                string("documentType").toStdString(),
                                string("sourceBlockId").toStdString(),
                                string("sectionId").toStdString(),
                                string("blockType").toStdString(),
                                string("markdown").toStdString(),
                                string("capturedRevision").toULongLong()};
        QStringList messages;
        for (const auto &message : row.value("messages").toArray()) {
            messages.push_back(message.toString());
        }
        const auto id = string("id");
        if ((string("kind") != "section" && string("kind") != "text") || id.isEmpty() || messages.isEmpty() ||
            messages.size() > 24) {
            book.threads.clear();
            book.readError = "Invalid local comment thread";
            return book;
        }
        // An external edit could have deleted an original and left a lookalike. Domain IDs
        // are explicit identity; text fingerprints require the same saved source checkpoint.
        const bool orphaned = row.value("orphaned").toBool() || (!section && !sameSource);
        book.threads.push_back({id, string("quote"), row.value("start").toInt(), row.value("end").toInt(),
                                std::move(anchor), std::move(messages), row.value("resolved").toBool(), orphaned});
    }
    return book;
}
bool CommentBook::save(const QString &path, const QByteArray &fileToken, QString &error) const
{
    if (path.isEmpty() || threads.empty()) {
        return true;
    }
    if (!readError.isEmpty()) {
        error = readError;
        return false;
    }
    const auto target = fileName(path);
    QJsonArray list;
    for (const auto &thread : threads) {
        list.append(encode(thread));
    }
    const auto bytes =
        QJsonDocument(
            QJsonObject{{"version", 1}, {"snapshot", QString::fromLatin1(fileToken.toHex())}, {"threads", list}})
            .toJson(QJsonDocument::Compact);
    if (bytes.size() > maxBytes || target.isEmpty() || !QDir().mkpath(QFileInfo(target).absolutePath())) {
        error = "Cannot store local comments";
        return false;
    }
    QSaveFile file(target);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
        file.write(bytes) != bytes.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}
bool CommentBook::refresh(const State &state, const QString &key)
{
    bool changed = false;
    for (auto &thread : threads) {
        if (!thread.orphaned && !resolveAnchor(state, key.toStdString(), thread.anchor)) {
            thread.orphaned = true;
            changed = true;
        }
    }
    return changed;
}
QVariantList CommentBook::rows(const State &state, const QString &key, std::uint64_t revision) const
{
    QVariantList result;
    for (const auto &thread : threads) {
        const auto *target = thread.orphaned ? nullptr : resolveAnchor(state, key.toStdString(), thread.anchor);
        QVariantMap display;
        if (target) {
            display.insert("blockId", QString::fromStdString(target->id));
            display.insert("taskId", QString::fromStdString(target->taskId));
            display.insert("revision", QString::number(revision));
            if (thread.anchor.kind == AnchorKind::Text) {
                display.insert("quote", thread.quote);
                display.insert("start", thread.start);
                display.insert("end", thread.end);
            }
        }
        result.append(QVariantMap{{"id", thread.id},
                                  {"quote", thread.quote},
                                  {"anchor", display},
                                  {"messages", thread.messages},
                                  {"resolved", thread.resolved},
                                  {"orphaned", !target}});
    }
    return result;
}
} // namespace foluma::desktop
