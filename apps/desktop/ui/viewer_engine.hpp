#pragma once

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
    return true;
}
} // namespace foluma::desktop
