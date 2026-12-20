#include "viewer_controller.hpp"
#include "viewer_engine.hpp"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QTimer>
#ifdef FOLUMA_WITH_QWINDOWKIT
#include <QWKQuick/quickwindowagent.h>
#endif
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    foluma::desktop::ViewerController controller;
    QCoreApplication::setApplicationName(QStringLiteral("Fomula"));
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({QStringLiteral("agent-bridge"), QStringLiteral("Start the local review bridge.")});
    parser.addOption({QStringLiteral("smoke-test"), QStringLiteral("Open the window briefly, then exit.")});
    parser.addPositionalArgument(QStringLiteral("plan"), QStringLiteral("Markdown plan to open."),
                                 QStringLiteral("[plan]"));
    parser.process(app);
    const auto paths = parser.positionalArguments();
    if (paths.size() > 1 || (!paths.isEmpty() && !controller.openPath(paths.first()))) {
        return 2;
    }
    if (parser.isSet(QStringLiteral("agent-bridge"))) {
        if (!controller.review()->startAgentBridge()) {
            qCritical("Could not start the local agent bridge.");
            return 2;
        }
        qInfo().noquote() << "Fomula agent session:" << controller.review()->agentEndpoint();
    }
    QQmlApplicationEngine engine;
    if (!foluma::desktop::configureViewerEngine(engine)) {
        return 2;
    }
    QVariantMap initialProperties{{"controller", QVariant::fromValue(&controller)}};
#ifdef FOLUMA_WITH_QWINDOWKIT
    QWK::QuickWindowAgent *agent = nullptr;
    const auto platform = QGuiApplication::platformName();
    if (platform == "cocoa" || platform == "windows" || platform == "xcb" || platform.startsWith("wayland")) {
        agent = new QWK::QuickWindowAgent(&engine);
        initialProperties.insert("windowKitAgent", QVariant::fromValue(static_cast<QObject *>(agent)));
    }
#endif
    engine.setInitialProperties(initialProperties);
    engine.loadFromModule("Foluma.Desktop", "DesktopMain");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
#ifdef FOLUMA_WITH_QWINDOWKIT
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (agent && window->property("windowKitActive").toBool()) {
        const auto registerButton = [&](QWK::WindowAgentBase::SystemButton role, const QString &name) {
            if (auto *button = window->findChild<QQuickItem *>(name)) {
                agent->setSystemButton(role, button);
            }
        };
#ifdef Q_OS_MACOS
        // AppKit lays the traffic lights out again on the first frame, so apply the area after it.
        if (auto *area = window->findChild<QQuickItem *>(QStringLiteral("trafficLights"))) {
            QObject::connect(window, &QQuickWindow::frameSwapped, agent, [agent, area] { agent->setSystemButtonArea(area); },
                             Qt::SingleShotConnection);
        }
#endif
        if (platform != "cocoa") {
            registerButton(QWK::WindowAgentBase::Minimize, QStringLiteral("windowMinimize"));
            registerButton(QWK::WindowAgentBase::Maximize, QStringLiteral("windowMaximize"));
            registerButton(QWK::WindowAgentBase::Close, QStringLiteral("windowClose"));
        }
    }
#endif
    if (parser.isSet(QStringLiteral("smoke-test"))) {
        QTimer::singleShot(300, &app, &QCoreApplication::quit);
    }
    return app.exec();
}
