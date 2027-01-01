#include "url_attributes.hpp"

#include <QBuffer>
#include <QHostInfo>
#include <QImageReader>
#include <QNetworkProxy>
#include <QRegularExpression>
#include <QSslConfiguration>
#include <QSslSocket>
#include <algorithm>

namespace foluma::links
{
namespace
{
constexpr qsizetype pageLimit = 1024 * 1024;
constexpr qsizetype coverLimit = 2 * 1024 * 1024;
constexpr int ttlMs = 15 * 60 * 1000;
constexpr int cacheEntries = 8;
constexpr int maxRedirects = 3;

bool sameOrigin(const QUrl &a, const QUrl &b)
{
    const auto port = [](const QUrl &u) { return u.port(u.scheme() == "https" ? 443 : 80); };
    return a.scheme() == b.scheme() && a.host() == b.host() && port(a) == port(b);
}

QString plain(QString value, qsizetype max)
{
    // Decode common and numeric entities once. No rich-text/HTML renderer receives a response.
    static const QRegularExpression entity(R"(&(amp|lt|gt|quot|apos|nbsp|#[0-9]{1,7}|#[xX][0-9a-fA-F]{1,6});)");
    QString result;
    qsizetype start = 0;
    auto it = entity.globalMatch(value);
    while (it.hasNext()) {
        const auto match = it.next();
        result += QStringView(value).mid(start, match.capturedStart() - start);
        const auto name = match.capturedView(1);
        if (name == u"amp") {
            result += u'&';
        }
        else if (name == u"lt") {
            result += u'<';
        }
        else if (name == u"gt") {
            result += u'>';
        }
        else if (name == u"quot") {
            result += u'"';
        }
        else if (name == u"apos") {
            result += u'\'';
        }
        else if (name == u"nbsp") {
            result += u' ';
        }
        else {
            bool ok = false;
            const bool hex = name.size() > 1 && name.at(1).toLower() == u'x';
            const char32_t code = static_cast<char32_t>(name.mid(hex ? 2 : 1).toUInt(&ok, hex ? 16 : 10));
            if (ok && code > 0 && code <= 0x10ffff && !(code >= 0xd800 && code <= 0xdfff)) {
                result += QString::fromUcs4(&code, 1);
            }
        }
        start = match.capturedEnd();
    }
    result += QStringView(value).mid(start);
    for (qsizetype i = 0; i < result.size(); ++i) {
        // Stop directional controls and other invisible formatting in remote card text.
        if (result.at(i).category() == QChar::Other_Control || result.at(i).category() == QChar::Other_Format) {
            result[i] = u' ';
        }
    }
    result = result.simplified().left(max);
    if (!result.isEmpty() && result.at(result.size() - 1).isHighSurrogate()) {
        result.chop(1);
    }
    return result;
}

QByteArray mediaType(QNetworkReply *reply)
{
    return reply->rawHeader("Content-Type").split(';').value(0).trimmed().toLower();
}
} // namespace

bool publicAddress(const QHostAddress &address)
{
    if (!address.scopeId().isEmpty()) {
        return false;
    }
    bool ipv4 = false;
    const quint32 ip = address.toIPv4Address(&ipv4);
    if (ipv4) {
        const auto prefix = [ip](quint32 base, unsigned bits) { return (ip >> (32 - bits)) == (base >> (32 - bits)); };
        return ip < 0xe0000000 && !prefix(0x00000000, 8) && !prefix(0x0a000000, 8) && !prefix(0x64400000, 10) &&
               !prefix(0x7f000000, 8) && !prefix(0xa9fe0000, 16) && !prefix(0xac100000, 12) &&
               !prefix(0xc0000000, 24) && !prefix(0xc0000200, 24) && !prefix(0xc0586300, 24) &&
               !prefix(0xc0a80000, 16) && !prefix(0xc6120000, 15) && !prefix(0xc6336400, 24) && !prefix(0xcb007100, 24);
    }
    // Fail closed outside ordinary global IPv6 unicast, including transition/tunnel ranges.
    if (address.protocol() != QAbstractSocket::IPv6Protocol || !address.scopeId().isEmpty()) {
        return false;
    }
    return address.isInSubnet(QHostAddress("2000::"), 3) && !address.isInSubnet(QHostAddress("2001::"), 23) &&
           !address.isInSubnet(QHostAddress("2001:db8::"), 32) && !address.isInSubnet(QHostAddress("2002::"), 16) &&
           !address.isInSubnet(QHostAddress("3fff::"), 20);
}

bool allowedUrl(const QUrl &url)
{
    if (!url.isValid() || url.isRelative() || url.toEncoded().size() > 4096 ||
        (url.scheme() != "https" && url.scheme() != "http") || url.authority().contains(u'@')) {
        return false;
    }
    if (url.port(-1) != -1 && url.port() != (url.scheme() == "https" ? 443 : 80)) {
        return false;
    }
    const auto host = url.host();
    QHostAddress address;
    if (address.setAddress(host)) {
        return publicAddress(address);
    }
    const auto ace = QUrl::toAce(host);
    if (ace.size() > 253 || !ace.contains('.') || ace.endsWith('.') || ace.isEmpty()) {
        return false;
    }
    for (const auto &suffix : {".local", ".localhost", ".internal", ".lan", ".home", ".test", ".invalid", ".onion"}) {
        if (ace.endsWith(suffix)) {
            return false;
        }
    }
    static const QRegularExpression label("^[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?$");
    const auto labels = ace.split('.');
    static const QRegularExpression alphabet("[A-Za-z]");
    if (!QString::fromLatin1(labels.last()).contains(alphabet)) {
        return false;
    }
    return std::ranges::all_of(
        labels, [](const QByteArray &part) { return label.match(QString::fromLatin1(part)).hasMatch(); });
}

QNetworkRequest pinnedRequest(const QUrl &url, const QHostAddress &address, bool image)
{
    QUrl pinned = url;
    pinned.setHost(address.toString());
    QNetworkRequest request(pinned);
    const auto host = url.host();
    QByteArray authority = host.contains(u':') ? '[' + host.toLatin1() + ']' : QUrl::toAce(host);
    if (url.port(-1) != -1) {
        authority += ':' + QByteArray::number(url.port());
    }
    request.setRawHeader("Host", authority);
    request.setRawHeader("User-Agent", "Foluma-LinkPreview/1");
    request.setRawHeader("Accept", image ? "image/png,image/jpeg,image/webp" : "text/html");
    request.setRawHeader("Accept-Encoding", "identity");
    request.setRawHeader("Connection", "close");
    request.setPeerVerifyName(QString::fromLatin1(host.contains(u':') ? host.toLatin1() : QUrl::toAce(host)));
    auto ssl = QSslConfiguration::defaultConfiguration();
    ssl.setPeerVerifyMode(QSslSocket::VerifyPeer);
    request.setSslConfiguration(ssl);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setTransferTimeout(5000);
    request.setDecompressedSafetyCheckThreshold(pageLimit);
    return request;
}

Metadata extractMetadata(const QByteArray &html, const QUrl &page)
{
    // Only inspect a bounded head; skip comments and script/style bodies.
    // Remote attributes are display text, never QML, HTML or executable URLs.
    const auto head = QString::fromUtf8(html.left(256 * 1024));
    static const QRegularExpression attributes(
        R"attr(([a-zA-Z_:][a-zA-Z0-9_:\-.]*)\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'=<>]+)))attr");
    QHash<QString, QString> values;
    QString fallbackTitle;
    qsizetype pos = 0;
    while ((pos = head.indexOf(u'<', pos)) >= 0) {
        if (QStringView(head).mid(pos, 4) == u"<!--") {
            const auto end = head.indexOf("-->", pos + 4);
            if (end < 0) {
                break;
            }
            pos = end + 3;
            continue;
        }
        const auto start = pos++;
        char16_t quote = 0;
        for (; pos < head.size(); ++pos) {
            const auto c = head.at(pos);
            if (quote) {
                if (c == quote) {
                    quote = 0;
                }
            }
            else if (c == u'\'' || c == u'"') {
                quote = c.unicode();
            }
            else if (c == u'>') {
                break;
            }
        }
        if (pos == head.size()) {
            break;
        }
        const auto tag = QStringView(head).mid(start + 1, pos - start - 1);
        ++pos;
        auto n = qsizetype(0);
        while (n < tag.size() && !tag.at(n).isSpace() && tag.at(n) != u'/') {
            ++n;
        }
        const auto name = tag.left(n).toString().toLower();
        if (name == "body" || tag.startsWith(u"/head", Qt::CaseInsensitive)) {
            break;
        }
        if (name == "script" || name == "style" || name == "title") {
            const auto end = head.indexOf("</" + name, pos, Qt::CaseInsensitive);
            if (end < 0) {
                break;
            }
            if (name == "title" && fallbackTitle.isEmpty()) {
                fallbackTitle = plain(head.mid(pos, std::min<qsizetype>(end - pos, 2048)), 180);
            }
            pos = end;
            // Skip the closing tag on the next iteration.
            continue;
        }
        if (name != "meta" || tag.size() > 8192) {
            continue;
        }
        QHash<QString, QString> fields;
        auto matches = attributes.globalMatch(tag.mid(n).toString());
        while (matches.hasNext()) {
            const auto m = matches.next();
            QString val;
            for (int i = 2; i <= 4; ++i) {
                if (m.capturedStart(i) >= 0) {
                    val = m.captured(i);
                    break;
                }
            }
            fields.insert(m.captured(1).toLower(), val);
        }
        const auto key = fields.value("property", fields.value("name")).toLower();
        if (key == "og:title" || key == "twitter:title" || key == "og:description" || key == "description" ||
            key == "twitter:description" || key == "og:type" || key == "og:image" || key == "twitter:image") {
            if (!values.contains(key)) {
                values.insert(key, fields.value("content"));
            }
        }
    }
    const auto pick = [&values](std::initializer_list<const char *> keys, qsizetype max) {
        for (auto key : keys) {
            const auto value = plain(values.value(QString::fromLatin1(key)), max);
            if (!value.isEmpty()) {
                return value;
            }
        }
        return QString{};
    };
    Metadata result;
    result.hostname = page.host(QUrl::FullyEncoded);
    result.title = pick({"og:title", "twitter:title"}, 180);
    if (result.title.isEmpty()) {
        result.title = fallbackTitle.isEmpty() ? result.hostname : fallbackTitle;
    }
    result.description = pick({"og:description", "description", "twitter:description"}, 360);
    result.siteType = pick({"og:type"}, 40);
    const auto candidate = pick({"og:image", "twitter:image"}, 2048);
    if (!candidate.isEmpty()) {
        const auto cover = page.resolved(QUrl(candidate, QUrl::StrictMode));
        if (allowedUrl(cover) && sameOrigin(page, cover)) {
            result.coverSource = cover.adjusted(QUrl::RemoveFragment);
        }
    }
    return result;
}

QByteArray safeCover(const QByteArray &bytes, const QByteArray &type)
{
    const QByteArray format = type == "image/png"    ? "png"
                              : type == "image/jpeg" ? "jpeg"
                              : type == "image/webp" ? "webp"
                                                     : "";
    if (format.isEmpty() || bytes.isEmpty() || bytes.size() > coverLimit) {
        return {};
    }
    QBuffer input;
    input.setData(bytes);
    if (!input.open(QIODevice::ReadOnly)) {
        return {};
    }
    QImageReader reader(&input, format);
    reader.setAutoDetectImageFormat(false);
    reader.setDecideFormatFromContent(false);
    const auto size = reader.size();
    if (!size.isValid() || size.width() > 4096 || size.height() > 4096 ||
        qint64(size.width()) * size.height() > 4 * 1024 * 1024) {
        return {};
    }
    const auto scaled = size.scaled(QSize(384, 256), Qt::KeepAspectRatio);
    if (scaled.width() < size.width() || scaled.height() < size.height()) {
        reader.setScaledSize(scaled);
    }
    auto image = reader.read();
    if (image.isNull() || image.width() > 4096 || image.height() > 4096) {
        return {};
    }
    if (image.width() > 384 || image.height() > 256) {
        image = image.scaled(QSize(384, 256), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    // Flatten metadata, profiles and any source animation: a tiny, local PNG only.
    QImage clean(image.size(), QImage::Format_ARGB32);
    clean.fill(Qt::transparent);
    for (int row = 0; row < image.height(); ++row) {
        auto *dst = reinterpret_cast<QRgb *>(clean.scanLine(row));
        for (int col = 0; col < image.width(); ++col) {
            dst[col] = image.pixel(col, row);
        }
    }
    QByteArray output;
    QBuffer sink(&output);
    if (!sink.open(QIODevice::WriteOnly) || !clean.save(&sink, "PNG") || output.size() > 512 * 1024) {
        return {};
    }
    return output;
}

FencedBlockSpec blockSpec()
{
    return {.type = "foluma-link-preview", .accepts = [](std::string_view payload) {
                if (payload.size() > 4096) {
                    return false;
                }
                const auto value = QString::fromUtf8(payload.data(), static_cast<qsizetype>(payload.size())).trimmed();
                return !value.contains(u'\n') && !value.contains(u'\r') && allowedUrl(QUrl(value, QUrl::StrictMode));
            }};
}

UrlAttributes::UrlAttributes(QObject *parent) : QObject(parent), network_(new QNetworkAccessManager(this))
{
    initialize();
}
UrlAttributes::UrlAttributes(QNetworkAccessManager &network, Resolver resolver, QObject *parent) :
    QObject(parent), network_(&network), resolver_(std::move(resolver))
{
    initialize();
}
UrlAttributes::~UrlAttributes()
{
    stop();
}

void UrlAttributes::initialize()
{
    network_->setProxy(QNetworkProxy::NoProxy);
    connect(network_, &QNetworkAccessManager::authenticationRequired, this,
            [](QNetworkReply *reply, QAuthenticator *) { reply->abort(); });
    cacheClock_.start();
    deadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] { reject(tr("The preview timed out.")); });
}
QUrl UrlAttributes::cover() const
{
    return metadata_.coverPng.isEmpty() ? QUrl{}
                                        : QUrl::fromEncoded("data:image/png;base64," + metadata_.coverPng.toBase64());
}
void UrlAttributes::stop()
{
    ++generation_;
    deadline_.stop();
    if (dnsLookup_ != -1) {
        QHostInfo::abortHostLookup(dnsLookup_);
        dnsLookup_ = -1;
    }
    if (reply_) {
        auto *old = reply_.data();
        reply_.clear();
        old->disconnect(this);
        old->abort();
        old->deleteLater();
    }
    bytes_.clear();
}
void UrlAttributes::reset()
{
    stop();
    initial_ = QUrl{};
    page_ = QUrl{};
    metadata_ = {};
    hasPage_ = false;
    error_.clear();
    status_ = Idle;
    emit changed();
}
void UrlAttributes::load(const QUrl &url)
{
    reset();
    if (!allowedUrl(url)) {
        reject(tr("Only public HTTP(S) addresses without credentials or custom ports can be previewed."));
        return;
    }
    initial_ = url.adjusted(QUrl::RemoveFragment);
    const auto now = cacheClock_.elapsed();
    for (auto it = cache_.begin(); it != cache_.end();) {
        it = it->expires <= now ? cache_.erase(it) : ++it;
    }
    if (auto it = cache_.constFind(initial_); it != cache_.cend()) {
        metadata_ = it->metadata;
        status_ = Ready;
        emit changed();
        return;
    }
    status_ = Loading;
    emit changed();
    deadline_.start(10000);
    resolveAndGet(initial_, false, 0);
}
void UrlAttributes::resolveAndGet(const QUrl &url, bool image, int redirects)
{
    if (!allowedUrl(url) || redirects > maxRedirects || (image && !sameOrigin(page_, url))) {
        reject(tr("This preview redirects to an unsupported address."));
        return;
    }
    QHostAddress literal;
    if (literal.setAddress(url.host())) {
        get(url, literal, image, redirects);
        return;
    }
    const QPointer<UrlAttributes> self(this);
    const auto generation = generation_;
    const auto resolved = [self, generation, url, image, redirects](const QList<QHostAddress> &addresses) {
        if (!self || self->generation_ != generation) {
            return;
        }
        self->dnsLookup_ = -1;
        if (addresses.isEmpty() || !std::ranges::all_of(addresses, publicAddress)) {
            self->reject(tr("The website did not resolve to a public Internet address."));
            return;
        }
        // Dial only this vetted literal. No DNS lookup can happen between validation and connect.
        self->get(url, addresses.first(), image, redirects);
    };
    if (resolver_) {
        resolver_(url.host(), resolved);
    }
    else {
        dnsLookup_ = QHostInfo::lookupHost(
            QString::fromLatin1(QUrl::toAce(url.host())) + u'.', this, [resolved](const QHostInfo &info) {
                resolved(info.error() == QHostInfo::NoError ? info.addresses() : QList<QHostAddress>{});
            });
    }
}
void UrlAttributes::get(const QUrl &url, const QHostAddress &address, bool image, int redirects)
{
    // Prevent cross-host TLS/auth connection reuse when distinct hosts share an IP.
    network_->clearAccessCache();
    bytes_.clear();
    auto *reply = network_->get(pinnedRequest(url, address, image));
    reply_ = reply;
    reply->setReadBufferSize(64 * 1024);
    const auto limit = image ? coverLimit : pageLimit;
    const auto drain = [this, reply, limit] {
        if (reply_ != reply || reply->error() != QNetworkReply::NoError) {
            return;
        }
        const auto encoding = reply->rawHeader("Content-Encoding").toLower();
        if ((!encoding.isEmpty() && encoding != "identity") ||
            reply->header(QNetworkRequest::ContentLengthHeader).toLongLong() > limit) {
            reject(tr("The preview response is too large or unsupported."));
            return;
        }
        // Drain while streaming, before the server can fill an unbounded response buffer.
        bytes_ += reply->read(limit - bytes_.size() + 1);
        if (bytes_.size() > limit) {
            reject(tr("The preview response is too large."));
        }
    };
    connect(reply, &QNetworkReply::metaDataChanged, this, drain);
    connect(reply, &QIODevice::readyRead, this, drain);
    connect(reply, &QNetworkReply::sslErrors, this, [this, reply](const QList<QSslError> &) {
        if (reply_ == reply) {
            reject(tr("The website's TLS certificate could not be verified."));
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, url, image, redirects, drain] {
        if (reply_ != reply) {
            return;
        }
        drain();
        if (reply_ == reply) {
            completed(reply, url, image, redirects);
        }
    });
}
void UrlAttributes::completed(QNetworkReply *reply, const QUrl &url, bool image, int redirects)
{
    reply_.clear();
    reply->deleteLater();
    const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError) {
        reject(tr("The website did not return a usable preview."));
        return;
    }
    if (status >= 300 && status < 400) {
        const auto target = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        const auto next = url.resolved(target).adjusted(QUrl::RemoveFragment);
        if (target.isEmpty() || (url.scheme() == "https" && next.scheme() != "https")) {
            reject(tr("The website returned an unsupported redirect."));
            return;
        }
        resolveAndGet(next, image, redirects + 1);
        return;
    }
    if (status != 200) {
        reject(tr("The website did not return a usable preview."));
        return;
    }
    if (image) {
        metadata_.coverPng = safeCover(bytes_, mediaType(reply));
        accept();
        return;
    }
    if (mediaType(reply) != "text/html" && mediaType(reply) != "application/xhtml+xml") {
        reject(tr("The address is not an HTML page."));
        return;
    }
    page_ = url;
    metadata_ = extractMetadata(bytes_, page_);
    hasPage_ = true;
    if (metadata_.coverSource.isEmpty()) {
        accept();
    }
    else {
        resolveAndGet(metadata_.coverSource, true, 0);
    }
}
void UrlAttributes::reject(const QString &reason)
{
    if (hasPage_) {
        accept(); // A cover failure must not hide valid page metadata.
        return;
    }
    stop();
    status_ = Failed;
    error_ = reason;
    emit changed();
}
void UrlAttributes::accept()
{
    stop();
    status_ = Ready;
    if (cache_.size() >= cacheEntries) {
        const auto oldest = std::min_element(cache_.begin(), cache_.end(),
                                             [](const Cached &a, const Cached &b) { return a.expires < b.expires; });
        cache_.erase(oldest);
    }
    cache_.insert(initial_, {metadata_, cacheClock_.elapsed() + ttlMs});
    emit changed();
}
} // namespace foluma::links
