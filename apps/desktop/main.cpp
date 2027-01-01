#include "viewer_controller.hpp"
#include "viewer_engine.hpp"
#include "visual_export_worker.hpp"
#include <QCommandLineParser>
#include <QFileOpenEvent>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <cstring>
#include <functional>
#include <memory>
#include <utility>
#ifdef FOLUMA_WITH_QWINDOWKIT
#include <QWKQuick/quickwindowagent.h>
#endif
namespace
{
class FolumaApplication final : public QGuiApplication
{
public:
    using QGuiApplication::QGuiApplication;
    QStringList pendingFiles;
    std::function<void(const QString &)> openFile;

protected:
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::FileOpen) {
            const auto path = static_cast<QFileOpenEvent *>(event)->file();
            if (!path.isEmpty()) {
                if (openFile) {
                    openFile(path);
                }
                else {
                    pendingFiles.append(path);
                }
                return true;
            }
        }
        return QGuiApplication::event(event);
    }
};
} // namespace
int main(int argc, char **argv)
{
    if (argc == 3 && std::strcmp(argv[1], "--visual-export-worker") == 0) {
        return foluma::desktop::runVisualExportWorker(argc, argv);
    }
    // The smoke-test settings must outlive both the engine and application.
    std::unique_ptr<QTemporaryDir> smokeSettings;
    FolumaApplication app(argc, argv);
    foluma::desktop::ViewerController controller;
    QCoreApplication::setApplicationName(QStringLiteral("Fomula"));
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({QStringLiteral("agent-bridge"), QStringLiteral("Start the local review bridge.")});
    parser.addOption({QStringLiteral("smoke-test"), QStringLiteral("Open the window briefly, then exit.")});
    parser.addPositionalArgument(QStringLiteral("plan"), QStringLiteral("Markdown plans to open."),
                                 QStringLiteral("[plan...]"));
    parser.process(app);
    if (parser.isSet(QStringLiteral("smoke-test"))) {
        // This test mode must not write preferences used by a running Foluma window.
        smokeSettings = std::make_unique<QTemporaryDir>();
        if (!smokeSettings->isValid()) {
            qCritical("Could not allocate private smoke-test settings.");
            return 2;
        }
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("FolumaSmokeTest"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, smokeSettings->path());
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, smokeSettings->path());
    }
    for (const auto &path : parser.positionalArguments()) {
        if (!controller.openPath(path)) {
            return 2;
        }
    }
    if (parser.isSet(QStringLiteral("agent-bridge"))) {
        if (!controller.review()->startAgentBridge()) {
            qCritical("Could not start the local agent bridge.");
            return 2;
        }
        qInfo().noquote() << "Fomula agent session:" << controller.review()->agentEndpoint();
    }
    auto engine = std::make_unique<QQmlApplicationEngine>();
    if (!foluma::desktop::configureViewerEngine(*engine)) {
        return 2;
    }
    QVariantMap initialProperties{{"controller", QVariant::fromValue(&controller)}};
#ifdef FOLUMA_WITH_QWINDOWKIT
    QWK::QuickWindowAgent *agent = nullptr;
    const auto platform = QGuiApplication::platformName();
    if (platform == "cocoa" || platform == "windows" || platform == "xcb" || platform.startsWith("wayland")) {
        agent = new QWK::QuickWindowAgent(engine.get());
        initialProperties.insert("windowKitAgent", QVariant::fromValue(static_cast<QObject *>(agent)));
    }
#endif
    engine->setInitialProperties(initialProperties);
    engine->loadFromModule("Foluma.Desktop", "DesktopMain");
    if (engine->rootObjects().isEmpty()) {
        return 1;
    }
#ifdef FOLUMA_WITH_QWINDOWKIT
    auto *window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
    if (agent && window->property("windowKitActive").toBool()) {
        const auto registerButton = [&](QWK::WindowAgentBase::SystemButton role, const QString &name) {
            if (auto *button = window->findChild<QQuickItem *>(name)) {
                agent->setSystemButton(role, button);
            }
        };
#ifdef Q_OS_MACOS
        // AppKit lays the traffic lights out again on the first frame and with every new title, so apply the
        // area after those. The agent ignores an area it already has.
        if (auto *area = window->findChild<QQuickItem *>(QStringLiteral("trafficLights"))) {
            const auto place = [agent, area] {
                agent->setSystemButtonArea(nullptr);
                agent->setSystemButtonArea(area);
            };
            QObject::connect(window, &QQuickWindow::frameSwapped, agent, place, Qt::SingleShotConnection);
            QObject::connect(window, &QWindow::windowTitleChanged, agent, place, Qt::QueuedConnection);
        }
#endif
        if (platform != "cocoa") {
            registerButton(QWK::WindowAgentBase::Minimize, QStringLiteral("windowMinimize"));
            registerButton(QWK::WindowAgentBase::Maximize, QStringLiteral("windowMaximize"));
            registerButton(QWK::WindowAgentBase::Close, QStringLiteral("windowClose"));
        }
    }
#endif
    auto *windowRoot = engine->rootObjects().first();
    app.openFile = [windowRoot](const QString &path) {
        QMetaObject::invokeMethod(windowRoot, "openExternalPlan", Q_ARG(QString, path));
    };
    for (const auto &path : std::exchange(app.pendingFiles, {})) {
        app.openFile(path);
    }
    if (parser.isSet(QStringLiteral("smoke-test"))) {
        QTimer::singleShot(300, &app, &QCoreApplication::quit);
    }
    const auto result = app.exec();
    app.openFile = {};
    // Render delegates may defer their destruction during native window teardown. Drain them
    // while the application and Qt's font database are still live.
    engine.reset();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return result;
}
