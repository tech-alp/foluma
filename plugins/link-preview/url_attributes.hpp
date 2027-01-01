#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QHostAddress>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <foluma/markdown.hpp>
#include <functional>

namespace foluma::links
{
struct Metadata
{
    QString title, description, siteType, hostname;
    QUrl coverSource;
    QByteArray coverPng;
};

// Internal policy/codec functions are exposed for deterministic native tests,
// not as alternate transport APIs. Fetch through UrlAttributes.
bool allowedUrl(const QUrl &url);
bool publicAddress(const QHostAddress &address);
QNetworkRequest pinnedRequest(const QUrl &url, const QHostAddress &address, bool image);
Metadata extractMetadata(const QByteArray &html, const QUrl &page);
QByteArray safeCover(const QByteArray &bytes, const QByteArray &mediaType);
FencedBlockSpec blockSpec();

// A preview is transient metadata. It is deliberately not a DocumentSession edit.
class UrlAttributes : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Status status READ status NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString description READ description NOTIFY changed)
    Q_PROPERTY(QString siteType READ siteType NOTIFY changed)
    Q_PROPERTY(QString hostname READ hostname NOTIFY changed)
    Q_PROPERTY(QUrl cover READ cover NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    enum Status
    {
        Idle,
        Loading,
        Ready,
        Failed,
    };
    Q_ENUM(Status)
    using Resolved = std::function<void(QList<QHostAddress>)>;
    using Resolver = std::function<void(const QString &, Resolved)>;
    explicit UrlAttributes(QObject *parent = nullptr);
    // C++ test seam; no override of transport or DNS is exposed to QML.
    UrlAttributes(QNetworkAccessManager &network, Resolver resolver, QObject *parent = nullptr);
    ~UrlAttributes() override;

    Status status() const { return status_; }
    QString title() const { return metadata_.title; }
    QString description() const { return metadata_.description; }
    QString siteType() const { return metadata_.siteType; }
    QString hostname() const { return metadata_.hostname; }
    QUrl cover() const;
    QString error() const { return error_; }

    Q_INVOKABLE void load(const QUrl &url);
    Q_INVOKABLE void reset();
signals:
    void changed();

private:
    void initialize();
    void resolveAndGet(const QUrl &url, bool image, int redirects);
    void get(const QUrl &url, const QHostAddress &address, bool image, int redirects);
    void completed(QNetworkReply *reply, const QUrl &url, bool image, int redirects);
    void reject(const QString &reason);
    void accept();
    void stop();
    struct Cached
    {
        Metadata metadata;
        qint64 expires;
    };
    QNetworkAccessManager *network_;
    Resolver resolver_;
    QTimer deadline_;
    QElapsedTimer cacheClock_;
    QPointer<QNetworkReply> reply_;
    int dnsLookup_ = -1;
    quint64 generation_ = 0;
    bool hasPage_ = false;
    Status status_ = Idle;
    QUrl initial_, page_;
    QByteArray bytes_;
    Metadata metadata_;
    QString error_;
    QHash<QUrl, Cached> cache_;
};
} // namespace foluma::links
