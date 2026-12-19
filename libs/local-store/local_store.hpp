#pragma once

#include <QByteArray>
#include <QString>

namespace foluma::desktop
{
struct Loaded
{
    QByteArray source, token;
};
class LocalStore
{
public:
    static Loaded load(const QString &path);
    // Empty expected token means create a new path only; never overwrite an existing file.
    static QByteArray save(const QString &path, const QByteArray &bytes, const QByteArray &expectedToken);
};
} // namespace foluma::desktop
