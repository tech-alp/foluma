#pragma once

#include <QString>
#include <QStringList>

namespace foluma::archive
{
struct Result
{
    QString document = {};
    QString error = {};
    explicit operator bool() const { return error.isEmpty(); }
};

// Only the specified files, with names relative to root. Destination must not exist.
Result pack(const QString &root, const QString &document, const QStringList &assets, const QString &destination);
// Extracts one Markdown document and its assets to a new directory. Returns the relative document path.
Result unpack(const QString &input, const QString &destination);
} // namespace foluma::archive
