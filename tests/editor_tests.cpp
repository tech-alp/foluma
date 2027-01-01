#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QtTest>
#include <document_session.hpp>
#include <foluma/markdown.hpp>
#include <milestone.hpp>

using namespace foluma;
using namespace foluma::quick;

namespace
{
QQuickItem *findItem(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name) {
        return root;
    }
    for (auto *item : root->childItems()) {
        if (auto *found = findItem(item, name)) {
            return found;
        }
    }
    return nullptr;
}
} // namespace

// Links no Plan domain or view target: the generic editor and the external block stand alone.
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
    void externalBlockRendersAndEditsOneSharedMarkdownSession()
    {
        Registry registry;
        registry.add(example::milestoneBlock());
        const std::string source = "# Yayın\n\n~~~foluma-milestone\npending\nÖdeme akışını doğrula\n~~~\n\nKalır.\n";
        DocumentSession document(
            std::make_shared<Session>(std::make_shared<MarkdownCodec>(std::move(registry)), source));
        QVERIFY(document.editable());

        QQmlEngine engine;
        QQuickWindow window;
        window.resize(640, 480);
        QQmlComponent custom(&engine, "Foluma.Examples.Blocks", "MilestoneDocument");
        QQmlComponent plain(&engine, "Foluma.Editor", "DocumentView");
        const QVariantMap properties{{"session", QVariant::fromValue(&document)}};
        const std::unique_ptr<QObject> left(custom.createWithInitialProperties(properties));
        const std::unique_ptr<QObject> right(custom.createWithInitialProperties(properties));
        const std::unique_ptr<QObject> fallback(plain.createWithInitialProperties(properties));
        QVERIFY2(left, qPrintable(custom.errorString()));
        QVERIFY2(right, qPrintable(custom.errorString()));
        QVERIFY2(fallback, qPrintable(plain.errorString()));
        const auto mount = [&](QObject *object, int x, int y) {
            auto *view = qobject_cast<QQuickItem *>(object);
            view->setParentItem(window.contentItem());
            view->setPosition({static_cast<qreal>(x), static_cast<qreal>(y)});
            view->setSize({320, 240});
            return view;
        };
        auto *first = mount(left.get(), 0, 0);
        auto *second = mount(right.get(), 320, 0);
        auto *raw = mount(fallback.get(), 0, 240);
        window.show();
        QTRY_VERIFY(findItem(first, "milestoneCard"));
        QTRY_VERIFY(findItem(second, "milestoneCard"));
        QTRY_COMPARE(raw->property("count").toInt(), 3);
        QVERIFY(!findItem(raw, "milestoneCard"));
        QCOMPARE(document.source().toStdString(), source);
        QVERIFY(!document.dirty());

        const auto heading = document.blocks()->idAt(0);
        const auto paragraph = document.blocks()->idAt(2);
        QVERIFY(QMetaObject::invokeMethod(first, "focusTextAt", Q_ARG(QString, heading), Q_ARG(int, -1)));
        QTRY_COMPARE(first->property("activeBlockId").toString(), heading);
        QTest::keyClick(&window, Qt::Key_Right, Qt::ShiftModifier);
        QTRY_VERIFY(first->property("hasRange").toBool());
        QCOMPARE(first->property("rangeStart").toInt(), 0);
        QCOMPARE(first->property("rangeEnd").toInt(), 2);
        QVERIFY(QMetaObject::invokeMethod(first, "clearRange"));
        QVERIFY(QMetaObject::invokeMethod(first, "focusTextAt", Q_ARG(QString, heading), Q_ARG(int, -1)));
        QTest::keyClick(&window, Qt::Key_Right);
        QTRY_COMPARE(first->property("activeBlockId").toString(), paragraph);

        const QPointer<QQuickItem> card(findItem(first, "milestoneCard"));
        const QPointer<QQuickItem> mirror(findItem(second, "milestoneCard"));
        const auto *button = findItem(card, "milestoneToggle");
        QVERIFY(button);
        QTRY_VERIFY(button->width() > 0 && button->height() > 0);
        QVERIFY(!card->property("completed").toBool());
        const auto point = button->mapToScene({button->width() / 2, button->height() / 2}).toPoint();
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_COMPARE(document.revision(), 1);
        QVERIFY(card && mirror);
        QVERIFY(card->property("completed").toBool());
        QVERIFY(mirror->property("completed").toBool());
        QCOMPARE(document.source().toStdString(),
                 "# Yayın\n\n~~~foluma-milestone\ndone\nÖdeme akışını doğrula\n~~~\n\nKalır.\n");
        const auto id = document.blocks()->idAt(1);
        QVERIFY(!document.blocks()->setExtensionText(id, "pending\nStale", 0));
        QCOMPARE(document.revision(), 1);
        QVERIFY(document.undo());
        QCOMPARE(document.source().toStdString(), source);
        QVERIFY(!card->property("completed").toBool());
        QVERIFY(!mirror->property("completed").toBool());
        QVERIFY(!document.dirty());
        QVERIFY(document.redo());
        QVERIFY(card->property("completed").toBool());
        QVERIFY(mirror->property("completed").toBool());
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
