#include <QFile>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <document_session.hpp>
#include <foluma/markdown.hpp>
#include <local_store.hpp>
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
    void nativeProjectUsesSameQmlCardAndFileStore()
    {
        const auto codec = std::make_shared<JsonBlockCodec>(example::milestoneValidators());
        const QByteArray source = R"({
 "id":"demo", "version":1, "format":"foluma.blocks",
 "blocks":[{"id":"payment-check","type":"foluma-milestone","properties":{"title":"Verify payment","done":false,
 "unknown":{"large":9007199254740993,"preserve":[1,2,3]}}},
 {"id":"scene-2","type":"vendor.graph","properties":{"fps":30,"nodes":[{"frames":90}],"edges":[]}}]
})";
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("native.foluma.json");
        const auto firstToken = foluma::desktop::LocalStore::save(path, source, {});
        const auto opened = foluma::desktop::LocalStore::load(path);
        QCOMPARE(opened.token, firstToken);
        QCOMPARE(opened.source, source);
        DocumentSession document(std::make_shared<Session>(codec, opened.source.toStdString()));
        QVERIFY(document.blockNative());
        QVERIFY(document.editable());
        QCOMPARE(document.blocks()->idAt(0), "payment-check");
        QCOMPARE(document.source().toUtf8(), source);

        QQmlEngine engine;
        QQmlComponent component(&engine, "Foluma.Examples.Blocks", "MilestoneDocument");
        QQmlComponent fallback(&engine, "Foluma.Editor", "DocumentView");
        QQuickWindow window;
        window.resize(640, 400);
        const QVariantMap properties{{"session", QVariant::fromValue(&document)}};
        const std::unique_ptr<QObject> object(component.createWithInitialProperties(properties));
        const std::unique_ptr<QObject> raw(fallback.createWithInitialProperties(properties));
        QVERIFY2(object, qPrintable(component.errorString()));
        QVERIFY2(raw, qPrintable(fallback.errorString()));
        auto *view = qobject_cast<QQuickItem *>(object.get());
        auto *plainView = qobject_cast<QQuickItem *>(raw.get());
        view->setParentItem(window.contentItem());
        view->setSize({320, 400});
        plainView->setParentItem(window.contentItem());
        plainView->setPosition({320, 0});
        plainView->setSize({320, 400});
        window.show();
        QTRY_VERIFY(findItem(view, "milestoneCard"));
        QTRY_COMPARE(plainView->property("count").toInt(), 2);
        QVERIFY(!findItem(plainView, "milestoneCard"));
        const QPointer<QQuickItem> card(findItem(view, "milestoneCard"));
        QVERIFY(card->property("nativeBlock").toBool());
        QVERIFY(!card->property("completed").toBool());
        const auto *button = findItem(card, "milestoneToggle");
        QVERIFY(button);
        QTRY_VERIFY(button->width() > 0 && button->height() > 0);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier,
                          button->mapToScene({button->width() / 2, button->height() / 2}).toPoint());
        QTRY_COMPARE(document.revision(), 1);
        QVERIFY(card->property("completed").toBool());
        QCOMPARE(document.blocks()->idAt(0), "payment-check");
        const auto &native = dynamic_cast<const BlockDocument &>(*document.session()->state().model);
        QCOMPARE(native.blocks.at(0).properties.at("unknown").at("large").get<qulonglong>(), 9007199254740993ULL);
        QVERIFY(native.blocks.at(0).properties.at("done").get<bool>());
        QVERIFY(!document.blocks()->setBlockProperty("payment-check", "done", false, 0));
        QVERIFY(!document.blocks()->setBlockProperty("payment-check", "done", QString("wrong"), document.revision()));
        QCOMPARE(document.revision(), 1);
        const auto snapshot = document.session()->snapshot();
        const auto savedToken =
            foluma::desktop::LocalStore::save(path, QByteArray::fromStdString(snapshot.source), opened.token);
        document.session()->markSaved(snapshot);
        QVERIFY(!document.dirty());
        const auto saved = foluma::desktop::LocalStore::load(path);
        QCOMPARE(saved.token, savedToken);
        const Session reopened(codec, saved.source.toStdString());
        QVERIFY(reopened.editable());
        const auto &reopenedModel = dynamic_cast<const BlockDocument &>(*reopened.state().model);
        QCOMPARE(reopenedModel.blocks.at(0).id, "payment-check");
        QVERIFY(reopenedModel.blocks.at(0).properties.at("done").get<bool>());
        QVERIFY(reopenedModel.blocks.at(1).properties == native.blocks.at(1).properties);

        DocumentSession reopenedDocument(std::make_shared<Session>(codec, saved.source.toStdString()));
        const std::unique_ptr<QObject> reopenedView(
            component.createWithInitialProperties({{"session", QVariant::fromValue(&reopenedDocument)}}));
        QVERIFY2(reopenedView, qPrintable(component.errorString()));
        auto *reopenedItem = qobject_cast<QQuickItem *>(reopenedView.get());
        plainView->setVisible(false);
        reopenedItem->setParentItem(window.contentItem());
        reopenedItem->setPosition({320, 0});
        reopenedItem->setSize({320, 400});
        QTRY_VERIFY(findItem(reopenedItem, "milestoneCard"));
        QVERIFY(findItem(reopenedItem, "milestoneCard")->property("completed").toBool());
        QCOMPARE(reopenedDocument.blocks()->idAt(0), "payment-check");
        // File create refuses an existing destination. External writes invalidate the writer token.
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, foluma::desktop::LocalStore::save(path, "must not clobber", {}));
        QFile external(path);
        QVERIFY(external.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(external.write(source), source.size());
        external.close();
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, foluma::desktop::LocalStore::save(path, saved.source, savedToken));
        QCOMPARE(foluma::desktop::LocalStore::load(path).source, source);

        QVERIFY(document.undo());
        QVERIFY(!card->property("completed").toBool());
        QCOMPARE(document.source().toUtf8(), source);
        QVERIFY(document.redo());
        QVERIFY(card->property("completed").toBool());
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
