#pragma once

#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlEngine>

namespace foluma::desktop
{
inline bool configureViewerEngine(QQmlEngine &engine)
{
#ifdef FOLUMA_DESKTOP_IMPORT_PATH
    engine.addImportPath(QStringLiteral(FOLUMA_DESKTOP_IMPORT_PATH));
#else
    (void) engine;
#endif
    if (const auto id =
            QFontDatabase::addApplicationFont(QStringLiteral(":/qt/qml/Foluma/Desktop/fonts/InterVariable.ttf"));
        id >= 0) {
        QGuiApplication::setFont(QFontDatabase::applicationFontFamilies(id).constFirst());
    }
    return true;
}
} // namespace foluma::desktop
