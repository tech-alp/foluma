#include "local_store.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTemporaryFile>
#include <stdexcept>

namespace foluma::desktop
{
namespace
{
[[noreturn]] void fail(const QString &reason)
{
    throw std::runtime_error(reason.toStdString());
}
QByteArray hash(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
} // namespace
Loaded LocalStore::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(file.errorString());
    }
    const auto bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        fail(file.errorString());
    }
    return {bytes, hash(bytes)};
}
QByteArray LocalStore::save(const QString &path, const QByteArray &bytes, const QByteArray &expectedToken)
{
    // Hash comparison closes timestamp-only blind spots, not the final check/write race.
    if (QFileInfo::exists(path)) {
        auto current = load(path);
        if (expectedToken.isEmpty() || current.token != expectedToken) {
            fail("File changed outside Foluma; reload or save to a new path");
        }
        if (current.source == bytes) {
            return current.token;
        }
    }
    else if (!expectedToken.isEmpty()) {
        fail("File was removed outside Foluma");
    }
    if (expectedToken.isEmpty()) {
        QTemporaryFile file(path + QStringLiteral(".XXXXXX"));
        // Qt temporary rename is atomic and refuses an existing destination.
        if (!file.open() || file.write(bytes) != bytes.size() || !file.flush() || !file.rename(path)) {
            fail(file.errorString());
        }
        file.setAutoRemove(false);
        return hash(bytes);
    }
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        fail(file.errorString());
    }
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        fail(file.errorString());
    }
    if (!file.commit()) {
        fail(file.errorString());
    }
    return hash(bytes);
}
} // namespace foluma::desktop
