#include <QQmlEngine>
#include <QtQuickTest>

class Setup : public QObject
{
    Q_OBJECT
public slots:
    void qmlEngineAvailable(QQmlEngine *engine) { engine->addImportPath(QStringLiteral(FOLUMA_DESKTOP_IMPORT_PATH)); }
};
QUICK_TEST_MAIN_WITH_SETUP(foluma_desktop_qml, Setup)
#include "main.moc"
