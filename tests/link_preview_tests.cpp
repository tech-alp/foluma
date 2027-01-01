#include <QBuffer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QNetworkProxy>
#include <QPainter>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
#include <cstring>
#include <url_attributes.hpp>
#ifdef FOLUMA_LINK_PREVIEW_DESKTOP_TEST
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>
#endif

using namespace foluma;
using namespace foluma::links;

namespace
{
struct Response
{
    QByteArray body;
    QByteArray type = "text/html; charset=utf-8";
    int status = 200;
    QUrl redirect;
    bool sslError = false;
    bool hold = false;
};

class Reply final : public QNetworkReply
{
public:
    Reply(const QNetworkRequest &req, Response response, QObject *parent) :
        QNetworkReply(parent), response_(std::move(response))
    {
        setRequest(req);
        setUrl(req.url());
        setOperation(QNetworkAccessManager::GetOperation);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        if (!response_.hold) {
            QTimer::singleShot(0, this, [this] { deliver(); });
        }
    }

    void abort() override
    {
        if (isFinished()) {
            return;
        }
        setError(OperationCanceledError, "aborted");
        setFinished(true);
        emit finished();
    }

    qint64 bytesAvailable() const override
    {
        return (delivered_ ? response_.body.size() - offset_ : 0) + QNetworkReply::bytesAvailable();
    }

protected:
    qint64 readData(char *data, qint64 max) override
    {
        if (!delivered_) {
            return 0;
        }
        const qint64 count = std::min<qint64>(max, response_.body.size() - offset_);
        if (!count) {
            return -1;
        }
        std::memcpy(data, response_.body.constData() + offset_, static_cast<size_t>(count));
        offset_ += count;
        return count;
    }

private:
    void deliver()
    {
        if (isFinished()) {
            return;
        }
        if (response_.sslError) {
            emit sslErrors({QSslError(QSslError::HostNameMismatch)});
            if (!isFinished()) {
                abort();
            }
            return;
        }
        setRawHeader("Content-Type", response_.type);
        // Leave length unknown to exercise incrementally bounded reads as well as metadata checks.
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, response_.status);
        if (!response_.redirect.isEmpty()) {
            setAttribute(QNetworkRequest::RedirectionTargetAttribute, response_.redirect);
        }
        emit metaDataChanged();
        if (isFinished()) {
            return;
        }
        delivered_ = true;
        // Simulate bounded chunks; a malicious response need not advertise Content-Length.
        while (offset_ < response_.body.size()) {
            const auto before = offset_;
            emit readyRead();
            if (isFinished() || offset_ == before) {
                return;
            }
        }
        setFinished(true);
        emit finished();
    }
    Response response_;
    qint64 offset_ = 0;
    bool delivered_ = false;
};

class Network final : public QNetworkAccessManager
{
public:
    QList<Response> responses;
    QList<QNetworkRequest> requests;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &req, QIODevice *data) override
    {
        Q_ASSERT(op == GetOperation && !data);
        requests.append(req);
        // Never fall through to a real network request.
        return new Reply(req, responses.isEmpty() ? Response{.status = 404} : responses.takeFirst(), this);
    }
};

const QHostAddress publicIp("93.184.216.34");
const auto page = QUrl("https://studio.example.com/news?id=1");
const auto sample = QByteArray(
    "<html><head><!-- <meta property='og:title' content='fake'> -->"
    "<script>let fake=\"<meta property='og:title' content='ignored'>\"</script>"
    "<meta property='og:title' content='Studio North &amp; Co.'>"
    "<meta name='description' content='Design work, new ideas and notes. A preview from the original website.'>"
    "<meta property='og:type' content='website'>"
    "<meta property='og:image' content='/cover.png'>"
    "<title>fallback</title></head></html>");

UrlAttributes::Resolver publicDns()
{
    return [](const QString &, UrlAttributes::Resolved done) { done({publicIp}); };
}

QByteArray sampleCover()
{
    // A deterministic, original illustration for test fixtures. There is no external image request.
    QImage image(320, 210, QImage::Format_RGB32);
    image.fill(QColor("#194d51"));
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#d4e6ad"));
    painter.drawEllipse(QRectF(196, -42, 172, 172));
    painter.setBrush(QColor("#7eb6af"));
    painter.drawRoundedRect(QRectF(22, 95, 245, 100), 18, 18);
    painter.setBrush(QColor("#25465c"));
    painter.drawRoundedRect(QRectF(86, 68, 222, 110), 18, 18);
    painter.setBrush(QColor("#f8e6b3"));
    painter.drawEllipse(QRectF(104, 85, 67, 67));
    painter.end();
    QByteArray png;
    QBuffer out(&png);
    if (!out.open(QIODevice::WriteOnly) || !image.save(&out, "PNG")) {
        return {};
    }
    return png;
}

#ifdef FOLUMA_LINK_PREVIEW_DESKTOP_TEST
QQuickItem *named(QQuickItem *root, const QString &name, bool visible = false)
{
    if (root->objectName() == name && (!visible || root->isVisible())) {
        return root;
    }
    for (auto *child : root->childItems()) {
        if (auto *found = named(child, name, visible)) {
            return found;
        }
    }
    return nullptr;
}

void click(QQuickWindow *window, QQuickItem *target)
{
    (void) window->grabWindow();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      target->mapToScene(target->boundingRect().center()).toPoint());
}
#endif
} // namespace

class LinkPreviewTests : public QObject
{
    Q_OBJECT
private slots:
    void publicPolicy()
    {
        for (const auto *address : {"0.0.0.0",     "10.0.0.1",         "127.1.2.3",      "100.64.1.2",
                                    "169.254.1.1", "172.31.0.1",       "192.0.2.1",      "192.168.1.1",
                                    "198.18.1.2",  "203.0.113.4",      "224.0.0.1",      "::",
                                    "::1",         "::ffff:127.0.0.1", "fc00::1",        "fe80::1",
                                    "ff02::1",     "64:ff9b::7f00:1",  "2002:7f00:1::1", "2001:db8::1"}) {
            QVERIFY2(!publicAddress(QHostAddress(QString::fromLatin1(address))), address);
        }
        QVERIFY(publicAddress(publicIp));
        QVERIFY(publicAddress(QHostAddress("2606:4700:4700::1111")));
        for (const auto *url :
             {"file:///etc/passwd", "data:text/html,hello", "http://localhost", "http://printer.local",
              "http://127.0.0.1", "http://2130706433", "http://0177.0.0.1", "http://[::1]/",
              "https://user:secret@studio.example.com", "https://@studio.example.com", "https://studio.example.com:444",
              "https://intranet", "https://site.internal"}) {
            QVERIFY2(!allowedUrl(QUrl(QString::fromLatin1(url), QUrl::StrictMode)), url);
        }
        QVERIFY(allowedUrl(page));
        QVERIFY(allowedUrl(QUrl("https://[2606:4700:4700::1111]/")));
    }

    void metadataIsPlainAndBounded()
    {
        const auto data = extractMetadata(sample, page);
        QCOMPARE(data.title, "Studio North & Co.");
        QCOMPARE(data.hostname, "studio.example.com");
        QCOMPARE(data.siteType, "website");
        QCOMPARE(data.coverSource, QUrl("https://studio.example.com/cover.png"));
        const auto untrusted =
            extractMetadata("<head><meta property='og:title' content='&lt;b&gt;Hi&lt;/b&gt;&#x202E;'>"
                            "<meta property='og:image' content='https://third.example.com/tracker.png'>"
                            "<meta name='description' content='" +
                                QByteArray(1000, 'x') + "'></head>",
                            page);
        QCOMPARE(untrusted.title, "<b>Hi</b>");
        QCOMPARE(untrusted.description.size(), 360);
        QVERIFY(untrusted.coverSource.isEmpty());
        const auto unsupported = extractMetadata("<meta property='og:image' content='file:///tmp/x.png'>", page);
        QVERIFY(unsupported.coverSource.isEmpty());
        QCOMPARE(extractMetadata("<head><title>Test &amp; rest</title></head>", page).title, "Test & rest");
        QVERIFY(!safeCover(sampleCover(), "image/png").isEmpty());
        QVERIFY(safeCover("<svg/>", "image/svg+xml").isEmpty());
        QVERIFY(safeCover(sampleCover(), "image/jpeg").isEmpty());
        QVERIFY(safeCover(QByteArray(2 * 1024 * 1024 + 1, 'a'), "image/png").isEmpty());
    }

    void requestPinningAndCache()
    {
        Network network;
        network.setProxy(QNetworkProxy(QNetworkProxy::HttpProxy, "local.example.com", 8888));
        network.responses = {{.body = sample}, {.body = sampleCover(), .type = "image/png"}};
        UrlAttributes attrs(network, publicDns());
        QVERIFY(network.requests.isEmpty());
        QCOMPARE(network.proxy().type(), QNetworkProxy::NoProxy);
        attrs.load(page);
        QTRY_COMPARE(attrs.status(), UrlAttributes::Ready);
        QCOMPARE(attrs.title(), "Studio North & Co.");
        QVERIFY(attrs.cover().toString().startsWith("data:image/png;base64,"));
        QCOMPARE(network.requests.size(), 2);
        for (const auto &req : network.requests) {
            QCOMPARE(req.url().host(), publicIp.toString());
            QCOMPARE(req.rawHeader("Host"), "studio.example.com");
            QCOMPARE(req.peerVerifyName(), "studio.example.com");
            QCOMPARE(req.sslConfiguration().peerVerifyMode(), QSslSocket::VerifyPeer);
            QCOMPARE(req.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(),
                     int(QNetworkRequest::ManualRedirectPolicy));
            for (const auto attr :
                 {QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::CookieLoadControlAttribute,
                  QNetworkRequest::AuthenticationReuseAttribute}) {
                QCOMPARE(req.attribute(attr).toInt(), int(QNetworkRequest::Manual));
            }
            QVERIFY(!req.attribute(QNetworkRequest::Http2AllowedAttribute).toBool());
            QVERIFY(!req.hasRawHeader("Cookie"));
            QVERIFY(!req.hasRawHeader("Authorization"));
            QVERIFY(!req.hasRawHeader("Referer"));
        }
        QCOMPARE(network.requests.first().url().query(), "id=1");
        attrs.reset();
        QCOMPARE(attrs.status(), UrlAttributes::Idle);
        attrs.load(page);
        QCOMPARE(attrs.status(), UrlAttributes::Ready);
        QCOMPARE(network.requests.size(), 2);
    }

    void pinnedTlsConnectionChecksOriginalHostname()
    {
        if (!QSslSocket::supportsSsl()) {
            QSKIP("Qt TLS backend unavailable");
        }
        const auto openssl = QStandardPaths::findExecutable("openssl");
        if (openssl.isEmpty()) {
            QSKIP("openssl CLI is needed only to make an ephemeral localhost test CA");
        }
        QTemporaryDir certs;
        QVERIFY(certs.isValid());
        const auto run = [&](const QStringList &args) {
            QProcess process;
            process.setWorkingDirectory(certs.path());
            process.start(openssl, args);
            if (!process.waitForStarted(5000) || !process.waitForFinished(15000)) {
                process.kill();
                process.waitForFinished();
                return false;
            }
            if (process.exitCode() != 0) {
                qWarning().noquote() << process.readAllStandardError();
            }
            return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
        };
        // A short-lived root and leaf avoid macOS platform certificate lifetime restrictions.
        // Nothing is installed in the system trust store, and keys die with this temporary directory.
        QVERIFY(run({"req", "-x509", "-newkey", "rsa:2048", "-nodes", "-sha256", "-days", "2", "-subj",
                     "/CN=Foluma Ephemeral Test Root", "-addext", "basicConstraints=critical,CA:TRUE", "-addext",
                     "keyUsage=critical,keyCertSign,cRLSign", "-keyout", "ca.key", "-out", "ca.pem"}));
        QVERIFY(run({"req", "-new", "-newkey", "rsa:2048", "-nodes", "-sha256", "-subj", "/CN=preview.example.com",
                     "-keyout", "leaf.key", "-out", "leaf.csr"}));
        QFile extensions(certs.filePath("extensions.cnf"));
        QVERIFY(extensions.open(QIODevice::WriteOnly));
        QVERIFY(
            extensions.write("basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature,keyEncipherment\n"
                             "extendedKeyUsage=serverAuth\nsubjectAltName=DNS:preview.example.com\n") > 0);
        extensions.close();
        QVERIFY(run({"x509", "-req", "-in", "leaf.csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial",
                     "-sha256", "-days", "1", "-extfile", "extensions.cnf", "-out", "leaf.pem"}));
        QFile caFile(certs.filePath("ca.pem"));
        QFile certFile(certs.filePath("leaf.pem"));
        QFile keyFile(certs.filePath("leaf.key"));
        QVERIFY(caFile.open(QIODevice::ReadOnly));
        QVERIFY(certFile.open(QIODevice::ReadOnly));
        QVERIFY(keyFile.open(QIODevice::ReadOnly));
        const QSslCertificate ca(caFile.readAll(), QSsl::Pem);
        const QSslCertificate cert(certFile.readAll(), QSsl::Pem);
        const QSslKey key(keyFile.readAll(), QSsl::Rsa);
        QVERIFY(!ca.isNull() && !cert.isNull() && !key.isNull());
        QSslServer server;
        auto tls = QSslConfiguration::defaultConfiguration();
        tls.setLocalCertificateChain({cert, ca});
        tls.setPrivateKey(key);
        tls.setPeerVerifyMode(QSslSocket::VerifyNone);
        server.setSslConfiguration(tls);
        QVERIFY2(server.listen(QHostAddress::LocalHost, 0), qPrintable(server.errorString()));
        QList<QByteArray> headers;
        connect(&server, &QTcpServer::pendingConnectionAvailable, &server, [&] {
            auto *socket = server.nextPendingConnection();
            if (!socket) {
                return;
            }
            connect(socket, &QIODevice::readyRead, socket, [socket, &headers] {
                // The tiny GET has no body. Wait for full request headers before answering.
                const auto data = socket->peek(socket->bytesAvailable());
                if (!data.contains("\r\n\r\n")) {
                    return;
                }
                headers.append(socket->readAll());
                socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 19\r\nConnection: "
                              "close\r\n\r\n<title>safe</title>");
                socket->disconnectFromHost();
            });
        });
        QNetworkAccessManager manager;
        manager.setProxy(QNetworkProxy::NoProxy);
        const auto fetch = [&](const QString &name) {
            // Exercise the exact request helper using a loopback-only TLS fixture. The production
            // allowedUrl/publicAddress policy rejects both this address and the custom port.
            QUrl url;
            url.setScheme("https");
            url.setHost(name);
            url.setPort(server.serverPort());
            url.setPath("/");
            auto req = pinnedRequest(url, QHostAddress::LocalHost, false);
            auto conf = req.sslConfiguration();
            conf.setCaCertificates({ca});
            req.setSslConfiguration(conf);
            manager.clearAccessCache();
            return manager.get(req);
        };
        auto *good = fetch("preview.example.com");
        QStringList sslDiagnostics;
        connect(good, &QNetworkReply::sslErrors, this, [&sslDiagnostics](const QList<QSslError> &errors) {
            for (const auto &error : errors) {
                sslDiagnostics.append(error.errorString());
            }
        });
        QTRY_VERIFY_WITH_TIMEOUT(good->isFinished(), 8000);
        QVERIFY2(
            good->error() == QNetworkReply::NoError,
            qPrintable(good->errorString() + " / " + sslDiagnostics.join("; ") + " / " + QSslSocket::activeBackend()));
        QCOMPARE(good->readAll(), "<title>safe</title>");
        QCOMPARE(headers.size(), 1);
        QVERIFY(
            headers.first().toLower().contains("host: preview.example.com:" + QByteArray::number(server.serverPort())));
        auto *wrong = fetch("wrong.example.com");
        QTRY_VERIFY_WITH_TIMEOUT(wrong->isFinished(), 8000);
        QCOMPARE(wrong->error(), QNetworkReply::SslHandshakeFailedError);
        QCOMPARE(headers.size(), 1); // Wrong name never gets an HTTP request.
    }

    void rejectPrivateDnsRedirectTlsAndOversize()
    {
        Network blocked;
        UrlAttributes privateDns(blocked, [](const QString &, UrlAttributes::Resolved done) {
            done({publicIp, QHostAddress("127.0.0.1")});
        });
        privateDns.load(page);
        QCOMPARE(privateDns.status(), UrlAttributes::Failed);
        QVERIFY(blocked.requests.isEmpty());

        Network redirected;
        redirected.responses = {{.status = 302, .redirect = QUrl("https://other.example.com/private")}};
        UrlAttributes redirect(redirected, [](const QString &host, UrlAttributes::Resolved done) {
            done(host == "other.example.com" ? QList<QHostAddress>{QHostAddress("10.0.0.2")}
                                             : QList<QHostAddress>{publicIp});
        });
        redirect.load(page);
        QTRY_COMPARE(redirect.status(), UrlAttributes::Failed);
        QCOMPARE(redirected.requests.size(), 1);

        Network downgrade;
        downgrade.responses = {{.status = 302, .redirect = QUrl("http://studio.example.com/plain")}};
        UrlAttributes downgradeAttrs(downgrade, publicDns());
        downgradeAttrs.load(page);
        QTRY_COMPARE(downgradeAttrs.status(), UrlAttributes::Failed);
        QCOMPARE(downgrade.requests.size(), 1);

        Network ssl;
        ssl.responses = {{.sslError = true}};
        UrlAttributes tls(ssl, publicDns());
        tls.load(page);
        QTRY_COMPARE(tls.status(), UrlAttributes::Failed);
        QVERIFY(tls.error().contains("TLS"));

        Network large;
        large.responses = {{.body = QByteArray(1024 * 1024 + 1, 'a')}};
        UrlAttributes oversize(large, publicDns());
        oversize.load(page);
        QTRY_COMPARE(oversize.status(), UrlAttributes::Failed);
        QVERIFY(oversize.error().contains("large"));

        Network cover;
        cover.responses = {{.body = sample},
                           {.status = 302, .redirect = QUrl("https://other.example.com/tracker.png")}};
        UrlAttributes coverAttrs(cover, publicDns());
        coverAttrs.load(page);
        QTRY_COMPARE(coverAttrs.status(), UrlAttributes::Ready);
        QVERIFY(coverAttrs.cover().isEmpty());
        QCOMPARE(cover.requests.size(), 2);
    }

    void validRedirectIsPinnedAgainAndCancellationDropsOldResults()
    {
        Network net;
        const auto other = QHostAddress("1.1.1.1");
        net.responses = {{.status = 302, .redirect = QUrl("https://destination.example.com/page")},
                         {.body = "<title>Destination</title>"}};
        UrlAttributes attrs(net, [other](const QString &host, UrlAttributes::Resolved done) {
            done({host == "destination.example.com" ? other : publicIp});
        });
        attrs.load(page);
        QTRY_COMPARE(attrs.status(), UrlAttributes::Ready);
        QCOMPARE(net.requests.size(), 2);
        QCOMPARE(net.requests.last().url().host(), other.toString());
        QCOMPARE(net.requests.last().peerVerifyName(), "destination.example.com");
        QCOMPARE(attrs.hostname(), "destination.example.com");

        Network delayed;
        UrlAttributes::Resolved callback;
        UrlAttributes waiting(
            delayed, [&callback](const QString &, UrlAttributes::Resolved done) { callback = std::move(done); });
        waiting.load(page);
        QCOMPARE(waiting.status(), UrlAttributes::Loading);
        waiting.reset();
        callback({publicIp});
        QVERIFY(delayed.requests.isEmpty());
        QCOMPARE(waiting.status(), UrlAttributes::Idle);

        Network held;
        held.responses = {{.hold = true}};
        UrlAttributes aborting(held, publicDns());
        aborting.load(page);
        QCOMPARE(aborting.status(), UrlAttributes::Loading);
        aborting.reset();
        QCoreApplication::processEvents();
        QCOMPARE(aborting.status(), UrlAttributes::Idle);

        Network timeout;
        timeout.responses = {{.hold = true}};
        UrlAttributes stalled(timeout, publicDns());
        stalled.load(page);
        QTRY_COMPARE_WITH_TIMEOUT(stalled.status(), UrlAttributes::Failed, 12000);
        QVERIFY(stalled.error().contains("timed out"));
    }

#ifdef FOLUMA_LINK_PREVIEW_DESKTOP_TEST
    void realDesktopShowsOnlyExplicitPreviewAndKeepsMarkdown()
    {
        const QByteArray original("# Research notes\n\n"
                                  "See [the **docs**](https://studio.example.com/news?id=1) now\n\n"
                                  "```foluma-link-preview\nhttps://studio.example.com/news?id=1\n```\n");
        QTemporaryDir dir;
        QFile file(dir.filePath("Research notes.md"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(original), original.size());
        file.close();

        Network network;
        network.responses = {{.body = sample}, {.body = sampleCover(), .type = "image/png"}};
        UrlAttributes fixture(network, publicDns());
        desktop::ViewerController host;
        QVERIFY(host.openPath(file.fileName()));
        QVERIFY(host.linkPreviewAvailable());
        QQmlApplicationEngine engine;
        QVERIFY(desktop::configureViewerEngine(engine));
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&warnings](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings.append(error.toString());
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY2(window, qPrintable(warnings.join("\n")));
        window->resize(1280, 900);
        window->setProperty("darkTheme", false);
        window->setProperty("showConversation", false);
        window->setProperty("showNavigation", true);
        window->setProperty("language", "en");
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTRY_VERIFY(named(window->contentItem(), "linkPreviewCard", true));
        auto *embedded = named(window->contentItem(), "linkPreviewCard", true);
        const auto initialRevision = host.model()->revision();
        QVERIFY(embedded->setProperty("attributes", QVariant::fromValue(&fixture)));
        QCOMPARE(network.requests.size(), 0);
        QCOMPARE(fixture.status(), UrlAttributes::Idle);
        auto *button = named(embedded, "loadLinkPreview", true);
        QVERIFY(button);
        click(window, button);
        QTRY_COMPARE(fixture.status(), UrlAttributes::Ready);
        QCOMPARE(network.requests.size(), 2);
        QTRY_VERIFY(named(embedded, "linkPreviewTitle", true));
        QCOMPARE(named(embedded, "linkPreviewTitle", true)->property("text").toString(), "Studio North & Co.");
        QCOMPARE(host.model()->source().toUtf8(), original);
        QCOMPARE(host.model()->revision(), initialRevision);
        if (const auto screenshot = qEnvironmentVariable("FOLUMA_LINK_PREVIEW_SCREENSHOT"); !screenshot.isEmpty()) {
            QTest::qWait(350);
            QVERIFY(window->grabWindow().save(screenshot));
        }
        // The regular link retains its confirmation workflow. Opening confirmation alone never fetches.
        auto *text = named(window->contentItem(), "blockEditor_b2", true);
        QVERIFY(text);
        QRectF rect;
        QVERIFY(QMetaObject::invokeMethod(text, "positionToRectangle", Q_RETURN_ARG(QRectF, rect), Q_ARG(int, 12)));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, text->mapToScene(rect.center()).toPoint());
        QTRY_COMPARE(host.pendingLink(), page);
        QCOMPARE(network.requests.size(), 2);
        auto *dialog = window->findChild<QObject *>("externalLinkDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("visible").toBool());
        auto *dialogCard = dialog->findChild<QQuickItem *>("linkPreviewCard");
        QVERIFY(dialogCard);
        auto *unloaded = dialogCard->property("attributes").value<UrlAttributes *>();
        QVERIFY(unloaded);
        QCOMPARE(unloaded->status(), UrlAttributes::Idle);
        QVERIFY(dialogCard->setProperty("attributes", QVariant::fromValue(&fixture)));
        button = named(dialogCard, "loadLinkPreview");
        QVERIFY(button);
        // Cached result belongs to the provider, not to Markdown. Reset for explicit cached load.
        fixture.reset();
        QTRY_VERIFY(button->isVisible());
        click(window, button);
        QTRY_COMPARE(fixture.status(), UrlAttributes::Ready);
        QCOMPARE(network.requests.size(), 2);
        host.cancelLink();
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(host.model()->source().toUtf8(), original);
        QCOMPARE(host.model()->revision(), initialRevision);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), original);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
    }
#endif
};

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QTemporaryDir settings;
    qputenv("XDG_CONFIG_HOME", settings.path().toUtf8());
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("FolumaLinkPreviewTest");
    QCoreApplication::setApplicationName("FolumaLinkPreviewTest");
    LinkPreviewTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "link_preview_tests.moc"
