#include "test_helpers.hpp"
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest/QTest>
#include <atomic>
#include <barrier>
#include <foluma/session.hpp>
#include <local_store.hpp>
#include <stdexcept>
#include <thread>

using namespace foluma;
using namespace foluma::desktop;
static bool write(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
}

class StorageTests : public QObject
{
    Q_OBJECT

private slots:
    void localSaveReopenRetainsStateAndNote()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto path = dir.filePath("plan.md");
        QVERIFY(write(path, QByteArray::fromStdString(fixture())));
        auto opened = LocalStore::load(path);
        Session session(planCodec(), opened.source.toStdString());
        QVERIFY(session.execute(
            {{"doc", "a", "status", std::string("done")}, {"doc", "a", "note", std::string("Kanıt 🧪")}}, 0));
        auto snapshot = session.snapshot();
        auto token = LocalStore::save(path, QByteArray::fromStdString(snapshot.source), opened.token);
        session.markSaved(snapshot);
        auto loaded = LocalStore::load(path);
        QVERIFY(token == loaded.token);
        Session reopened(planCodec(), loaded.source.toStdString());
        QVERIFY(plan(reopened.state()).tasks[0].status == "done");
        QVERIFY(plan(reopened.state()).tasks[0].note == "Kanıt 🧪");
        QVERIFY(!session.dirty());
    }
    void contentConflictPreservesDiskAndDirtyMemory()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("plan.md");
        auto bytes = QByteArray::fromStdString(fixture());
        QVERIFY(write(path, bytes));
        auto opened = LocalStore::load(path);
        auto oldTime = QFileInfo(path).lastModified();
        Session session(planCodec(), opened.source.toStdString());
        QVERIFY(session.execute({{"doc", "a", "note", std::string("unsaved")}}, 0));
        QVERIFY(write(path, bytes + "\nexternal"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(oldTime, QFileDevice::FileModificationTime));
        f.close();
        QVERIFY_THROWS_EXCEPTION(
            std::runtime_error,
            LocalStore::save(path, QByteArray::fromStdString(session.state().source), opened.token));
        QVERIFY(LocalStore::load(path).source == bytes + "\nexternal");
        QVERIFY(session.dirty());
        QVERIFY(plan(session.state()).tasks[0].note == "unsaved");
    }
    void unchangedSavePreservesModificationTime()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("plan.md");
        QVERIFY(write(path, QByteArray::fromStdString(fixture())));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadWrite));
        auto time = QDateTime::fromSecsSinceEpoch(1000000000);
        QVERIFY(f.setFileTime(time, QFileDevice::FileModificationTime));
        f.close();
        auto opened = LocalStore::load(path);
        QVERIFY(LocalStore::save(path, opened.source, opened.token) == opened.token);
        QVERIFY(QFileInfo(path).lastModified() == time);
    }
    void simultaneousCreationNeverOverwritesTheWinner()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("new.foluma.json");
        std::barrier start(2);
        std::atomic<int> successes{0};
        const auto create = [&](const QByteArray &bytes) {
            start.arrive_and_wait();
            try {
                LocalStore::save(path, bytes, {});
                ++successes;
            }
            catch (const std::runtime_error &) {
                // Exactly the racing loser must be rejected.
            }
        };
        std::thread first(create, QByteArray("first"));
        std::thread second(create, QByteArray("second"));
        first.join();
        second.join();
        QCOMPARE(successes.load(), 1);
        const auto result = LocalStore::load(path).source;
        QVERIFY(result == "first" || result == "second");
    }
    void saveAsRefusesOverwriteAndIoFailureLeavesEditsDirty()
    {
        QTemporaryDir dir;
        auto path = dir.filePath("new.md");
        auto bytes = QByteArray::fromStdString(fixture());
        auto token = LocalStore::save(path, bytes, {});
        QVERIFY(!token.isEmpty());
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, LocalStore::save(path, bytes, {}));
        Session session(planCodec(), fixture());
        QVERIFY(session.execute({{"doc", "a", "note", std::string("unsaved")}}, 0));
        QVERIFY_THROWS_EXCEPTION(
            std::runtime_error,
            LocalStore::save(dir.filePath("missing/plan.md"), QByteArray::fromStdString(session.state().source), {}));
        QVERIFY(session.dirty());
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, LocalStore::load(dir.filePath("absent.md")));
    }
};

QTEST_GUILESS_MAIN(StorageTests)
#include "storage_tests.moc"
