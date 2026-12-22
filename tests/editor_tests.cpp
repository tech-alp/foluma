#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QtTest>
#include <document_session.hpp>
#include <foluma/markdown.hpp>

using namespace foluma;
using namespace foluma::quick;

// Links no plugin target: it fails to build or load when the editor needs plan code.
class EditorTests : public QObject
{
    Q_OBJECT
private slots:
    void editsPlainMarkdownWithoutAPlugin()
    {
        const std::string source = "# Title\n\nFirst\n\nSecond\n";
        DocumentSession document(std::make_shared<Session>(std::make_shared<MarkdownCodec>(Registry{}), source));
        QVERIFY(document.editable());
        QQmlEngine engine;
        QQmlComponent component(&engine, "Foluma.Editor", "DocumentView");
        std::unique_ptr<QObject> object(
            component.createWithInitialProperties({{"session", QVariant::fromValue(&document)}}));
        QVERIFY2(object, qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(600, 400);
        auto *view = qobject_cast<QQuickItem *>(object.get());
        view->setParentItem(window.contentItem());
        view->setSize(window.size());
        window.show();
        QTRY_COMPARE(view->property("count").toInt(), 3);

        auto *blocks = document.blocks();
        QVERIFY(blocks->setContent(blocks->idAt(1), "Changed", document.revision()));
        QVERIFY(document.dirty());
        QCOMPARE(view->property("revision").toString(), "1");
        QVERIFY(document.source().contains("Changed"));
        QVERIFY(document.undo());
        QCOMPARE(document.source().toStdString(), source);
        QVERIFY(document.redo());
    }
    void undoBlockRefusesBothDirections()
    {
        DocumentSession document(std::make_shared<Session>(std::make_shared<MarkdownCodec>(Registry{}), "One\n"));
        auto *blocks = document.blocks();
        QVERIFY(blocks->setContent(blocks->idAt(0), "Two", 0));
        QSignalSpy errors(&document, &DocumentSession::errorOccurred);
        document.setUndoBlock("pending");
        QVERIFY(!document.undo());
        document.setUndoBlock({});
        QVERIFY(document.undo());
        document.setUndoBlock("pending");
        QVERIFY(!document.redo());
        QCOMPARE(errors.size(), 2);
        QCOMPARE(errors.last().first().toString(), "pending");
        document.setUndoBlock({});
        QVERIFY(document.redo());
    }
};
QTEST_MAIN(EditorTests)
#include "editor_tests.moc"
