#include "test_helpers.hpp"
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlError>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>

using namespace foluma::desktop;
class LinkReceiver : public QObject
{
    Q_OBJECT
public:
    QList<QUrl> opened;
public slots:
    void receive(const QUrl &url) { opened << url; }
};
struct LinkHandlers
{
    explicit LinkHandlers(LinkReceiver &receiver)
    {
        QDesktopServices::setUrlHandler("https", &receiver, "receive");
        QDesktopServices::setUrlHandler("http", &receiver, "receive");
    }
    ~LinkHandlers()
    {
        QDesktopServices::unsetUrlHandler("https");
        QDesktopServices::unsetUrlHandler("http");
    }
};
class HostTests : public QObject
{
    Q_OBJECT
    static QQuickItem *control(QQuickItem *root, const QString &text)
    {
        if (root->isVisible() && root->property("text").toString() == text &&
            root->metaObject()->indexOfProperty("pressed") >= 0) {
            return root;
        }
        for (auto child : root->childItems()) {
            if (auto result = control(child, text)) {
                return result;
            }
        }
        return nullptr;
    }
    static void click(QQuickWindow *window, QQuickItem *item)
    {
        const auto point = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
    }
private slots:
    void externalLinksRequireHostConfirmationAndCannotChangeTheDocument()
    {
        ViewerController host;
        const auto source = host.model()->source();
        LinkReceiver receiver;
        LinkHandlers handlers(receiver);
        QVERIFY(!host.confirmLink());
        const QUrl safe("https://doc.qt.io/qt-6/");
        QVERIFY(host.requestLink(safe));
        QCOMPARE(host.pendingLink(), safe);
        QVERIFY(receiver.opened.isEmpty());
        host.cancelLink();
        QVERIFY(host.pendingLink().isEmpty());
        QVERIFY(!host.confirmLink());
        QVERIFY(receiver.opened.isEmpty());
        QVERIFY(host.requestLink(safe));
        QVERIFY(host.confirmLink());
        QCOMPARE(receiver.opened, QList<QUrl>{safe});
        QVERIFY(host.pendingLink().isEmpty());
        for (const auto &unsafe : {"file:///tmp/secret", "javascript:run()", "data:text/html,hi", "qrc:/secret",
                                   "relative.md", "https://name:pass@example.com/"}) {
            QVERIFY(!host.requestLink(QUrl(QString::fromLatin1(unsafe))));
            QVERIFY(host.pendingLink().isEmpty());
        }
        QCOMPARE(receiver.opened.size(), 1);
        QCOMPARE(host.model()->source(), source);
        QCOMPARE(host.model()->revision(), 0);
        QVERIFY(!host.pendingChanges());
    }

    void windowEditsUndoRedoSaveReopenAndConflict()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("plan.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray::fromStdString(fixture()));
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(path));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.TestHost", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QTest::qWait(100);
        auto focus = window->findChild<QQuickItem *>("focusView");
        QVERIFY(focus);
        QQuickItem *status = nullptr;
        for (auto object : focus->findChildren<QQuickItem *>()) {
            if (object->metaObject()->indexOfSignal("activated(int)") >= 0) {
                status = object;
                break;
            }
        }
        QVERIFY(status);
        status->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(host.model()->task("a")["status"].toString(), "doing");
        auto editor = window->findChild<QQuickItem *>("noteEditor");
        QVERIFY(editor);
        editor->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_N);
        QTest::keyClick(window, Qt::Key_O);
        QTest::keyClick(window, Qt::Key_T);
        QTRY_COMPARE(host.model()->task("a")["draftNote"].toString(), "not");
        auto apply = control(window->contentItem(), "Notu uygula");
        QVERIFY(apply);
        click(window, apply);
        QTRY_COMPARE(host.model()->task("a")["note"].toString(), "not");
        auto undo = control(window->contentItem(), "Geri al");
        auto redo = control(window->contentItem(), "Yinele");
        QVERIFY(undo);
        QVERIFY(redo);
        click(window, undo);
        QTRY_COMPARE(host.model()->task("a")["note"].toString(), "");
        click(window, undo);
        QTRY_COMPARE(host.model()->task("a")["status"].toString(), "todo");
        click(window, redo);
        QTRY_COMPARE(host.model()->task("a")["status"].toString(), "doing");
        click(window, redo);
        QTRY_COMPARE(host.model()->task("a")["note"].toString(), "not");
        auto save = control(window->contentItem(), "Kaydet");
        QVERIFY(save);
        click(window, save);
        QTRY_VERIFY(!host.pendingChanges());
        auto reload = control(window->contentItem(), "Yeniden yükle");
        QVERIFY(reload);
        click(window, reload);
        QTRY_COMPARE(host.model()->revision(), 0);
        QCOMPARE(host.model()->task("a")["status"].toString(), "doing");
        QCOMPARE(host.model()->task("a")["note"].toString(), "not");
        QVERIFY(host.model()->setStatus("a", "done", 0));
        auto memory = host.model()->source();
        QVERIFY(file.open(QIODevice::Append));
        file.write("\nexternal edit\n");
        file.close();
        auto external = LocalStore::load(path).source;
        click(window, save);
        QTRY_VERIFY(!host.error().isEmpty());
        QVERIFY(host.pendingChanges());
        QCOMPARE(host.model()->source(), memory);
        QCOMPARE(LocalStore::load(path).source, external);
        QDir().mkpath("test-artifacts");
        window->grabWindow().save("test-artifacts/conflict.png");
    }

    void fullWindowHasNoQmlWarningsAndProtectsDirtyClose()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("plan.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray::fromStdString(fixture()));
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(path));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings << error.toString();
            }
        });
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.TestHost", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QTest::qWait(100);
        host.model()->setNoteDraft("a", "close must save");
        QVERIFY(!window->close());
        QTRY_VERIFY(window->isVisible());
        QCOMPARE(window->property("pendingAction").toString(), "close");
        QTest::qWait(100);
        QDir().mkpath("test-artifacts");
        window->grabWindow().save("test-artifacts/dirty-close.png");
        QVERIFY(QMetaObject::invokeMethod(window, "continueAction", Q_ARG(bool, true)));
        QTRY_VERIFY(!window->isVisible());
        QVERIFY(!host.pendingChanges());
        ViewerController reopened;
        QVERIFY(reopened.openPath(path));
        QCOMPARE(reopened.model()->task("a")["note"].toString(), "close must save");
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
    }

    void saveCommitsDraftThenReopens()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("plan.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray::fromStdString(fixture()));
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(path));
        QVERIFY(host.model()->setStatus("a", "done", 0));
        host.model()->setNoteDraft("a", "saved note");
        QVERIFY(host.pendingChanges());
        QVERIFY(host.save());
        QVERIFY(!host.pendingChanges());
        ViewerController reopened;
        QVERIFY(reopened.openPath(path));
        QCOMPARE(reopened.model()->task("a")["status"].toString(), "done");
        QCOMPARE(reopened.model()->task("a")["note"].toString(), "saved note");
    }
    void reloadRequiresDiscardAndSaveConflictPreservesSession()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("plan.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray::fromStdString(fixture()));
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(path));
        host.model()->setNoteDraft("a", "draft");
        QVERIFY(!host.reload());
        QVERIFY(host.pendingChanges());
        QVERIFY(file.open(QIODevice::Append));
        file.write("\nexternal\n");
        file.close();
        QVERIFY(!host.save());
        QVERIFY(!host.error().isEmpty());
        QVERIFY(host.pendingChanges());
        QCOMPARE(host.model()->task("a")["note"].toString(), "draft");
        auto copy = dir.filePath("copy.md");
        QVERIFY(host.saveAs(QUrl::fromLocalFile(copy)));
        QVERIFY(!host.pendingChanges());
        QCOMPARE(host.path(), copy);
        host.model()->setNoteDraft("a", "discard");
        QVERIFY(host.reload(true));
        QCOMPARE(host.model()->task("a")["draftNote"].toString(), "draft");
    }
    void invalidDocumentRemainsVisibleAndRemoteURLIsRejected()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("broken.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("```foluma\n{broken}\n```\n");
        file.close();
        ViewerController host;
        QVERIFY(host.openPath(path));
        QVERIFY(!host.model()->editable());
        QVERIFY(host.model()->source().contains("{broken}"));
        QVERIFY(!host.openUrl(QUrl("https://example.com/plan.md")));
        QCOMPARE(host.path(), path);
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    HostTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "host_tests.moc"
