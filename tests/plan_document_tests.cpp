#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest>
#include <plan_model.hpp>

using namespace foluma;
using namespace foluma::quick;

// Links the plan without any view plugin: a document with a Kanban block must still open and edit.
class PlanDocumentTests : public QObject
{
    Q_OBJECT
private slots:
    void opensAViewBlockWhoseViewIsNotListed()
    {
        QFile file(QStringLiteral(FOLUMA_FIXTURES "/explicit-plan-views.md"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto source = file.readAll().toStdString();
        PlanListModel model(std::make_shared<Session>(planCodec(), source));
        QVERIFY(model.editable());
        QStringList warnings;
        QQmlEngine engine;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors) {
                warnings << error.toString();
            }
        });
        QQmlComponent component(&engine, "Foluma.Plan", "PlanDocumentView");
        std::unique_ptr<QObject> object(
            component.createWithInitialProperties({{"sourceModel", QVariant::fromValue(&model)}}));
        QVERIFY2(object, qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(700, 500);
        auto *view = qobject_cast<QQuickItem *>(object.get());
        view->setParentItem(window.contentItem());
        view->setSize(window.size());
        window.show();
        QTRY_COMPARE(view->property("count").toInt(), model.blocks()->rowCount());
        const auto id = model.firstId();
        const auto status = model.task(id)["status"].toString() == "done" ? "todo" : "done";
        QVERIFY(model.setStatus(id, status, model.revision()));
        QCOMPARE(model.revision(), 1);
        QVERIFY(model.undo());
        QCOMPARE(model.source().toStdString(), source);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};
QTEST_MAIN(PlanDocumentTests)
#include "plan_document_tests.moc"
