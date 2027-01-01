#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
#include <viewer_controller.hpp>
#include <viewer_engine.hpp>

using namespace foluma::desktop;
namespace
{
QQuickItem *named(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name) {
        return root;
    }
    for (auto child : root->childItems()) {
        if (auto found = named(child, name)) {
            return found;
        }
    }
    return nullptr;
}
bool click(QQuickWindow *window, const QString &name)
{
    // Click the actual displayed frame, not provisional menu or dialog geometry.
    QTest::qWait(100);
    if (window->grabWindow().isNull()) {
        return false;
    }
    auto *item = named(window->contentItem(), name);
    if (!item || !item->isVisible() || !item->isEnabled() || item->width() <= 0 || item->height() <= 0) {
        return false;
    }
    const auto index = item->metaObject()->indexOfSignal("clicked()");
    std::unique_ptr<QSignalSpy> clicked;
    if (index >= 0) {
        clicked = std::make_unique<QSignalSpy>(item, item->metaObject()->method(index));
    }
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
    return !clicked || clicked->size() == 1;
}
bool write(const QString &path, const QByteArray &bytes, QIODevice::OpenMode mode = QIODevice::NewOnly)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | mode) && file.write(bytes) == bytes.size();
}
QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}
QString dictionary(ViewerController &host, bool turkish)
{
    const QStringList variants =
        turkish ? QStringList{"tr", "tr_TR", "tr-TR"} : QStringList{"en_US", "en-US", "en", "en_GB", "en-GB"};
    const auto codes = host.spellingDictionaries();
    for (const auto &code : variants) {
        if (codes.contains(code)) {
            return code;
        }
    }
    return {};
}
} // namespace

class NativeToolsDesktopTests : public QObject
{
    Q_OBJECT
private slots:
    void spellingThroughActualDialog_data()
    {
        QTest::addColumn<bool>("turkish");
        QTest::newRow("English") << false;
        QTest::newRow("Turkish") << true;
    }
    void spellingThroughActualDialog()
    {
        QFETCH(bool, turkish);
        ViewerController host;
        if (!host.spellingAvailable()) {
            QSKIP("Sonnet support disabled");
        }
        const auto language = dictionary(host, turkish);
        if (language.isEmpty()) {
            QSKIP("The requested dictionary is not installed");
        }
        const auto word = turkish ? QStringLiteral("Teşekür") : QStringLiteral("recieve");
        const auto corrected = turkish ? QStringLiteral("Teşekkür") : QStringLiteral("receive");
        const auto plain = turkish ? QStringLiteral("Teşekür ederim.") : QStringLiteral("Please recieve this.");
        const auto fixture = turkish ? QStringLiteral("# İnceleme\n\n%1_identifier kalır.\n\n%2\n\n**%1**\n\n"
                                                      "`%1`\n\n[Bağlantı](https://%1.example)\n\n```text\n%1\n```\n")
                                     : QStringLiteral("# Review\n\n%1_identifier stays.\n\n%2\n\n**%1**\n\n"
                                                      "`%1`\n\n[Link](https://%1.example)\n\n```text\n%1\n```\n");
        const auto source = fixture.arg(word, plain).toUtf8();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto file = dir.filePath("review.md");
        QVERIFY(write(file, source));
        QVERIFY(host.openPath(file));
        const auto rev = host.model()->revision();
        auto *document = host.model()->document();
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        window->resize(1360, 850);
        QVERIFY(window->setProperty("darkTheme", false));
        QVERIFY(window->setProperty("language", turkish ? "tr" : "en"));
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *popup = window->findChild<QObject *>("documentSpellingDialog");
        QVERIFY(popup);
        QVERIFY(click(window, "openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "spellingAction"));
        QVERIFY(click(window, "spellingAction"));
        QTRY_VERIFY(popup->property("opened").toBool());
        auto *languageChoice = named(window->contentItem(), "spellingLanguage");
        QVERIFY(languageChoice);
        const int languageIndex = turkish ? 0 : 1;
        QVERIFY(languageChoice->setProperty("currentIndex", languageIndex));
        QVERIFY(QMetaObject::invokeMethod(languageChoice, "activated", Q_ARG(int, languageIndex)));
        QTRY_COMPARE(popup->property("dictionary").toString(), language);
        const auto result = host.checkSpelling(language);
        QVERIFY2(result.value("error").toString().isEmpty(), qPrintable(result.value("error").toString()));
        const auto items = result.value("items").toList();
        int issueIndex = -1;
        QVariantMap issue;
        for (int i = 0; i < items.size(); ++i) {
            const auto candidate = items.at(i).toMap();
            if (candidate.value("word").toString() == word) {
                issueIndex = i;
                issue = candidate;
                break;
            }
        }
        QVERIFY(issueIndex >= 0);
        QVERIFY(issue.value("rawOffset").toInt() >= 0);
        QVERIFY(issue.value("context").toString().contains(plain));
        QVERIFY(issue.value("suggestions").toStringList().contains(corrected));
        QCOMPARE(host.model()->revision(), rev);
        QCOMPARE(read(file), source);
        auto *list = named(window->contentItem(), "spellingIssues");
        QVERIFY(list && list->setProperty("currentIndex", issueIndex));
        auto *choice = named(window->contentItem(), "spellingSuggestion");
        QVERIFY(choice);
        const int suggestionIndex = int(issue.value("suggestions").toStringList().indexOf(corrected));
        QVERIFY(choice->setProperty("currentIndex", suggestionIndex));
        QTRY_COMPARE(choice->property("currentText").toString(), corrected);
        const auto evidence = qEnvironmentVariable("FOLUMA_NATIVE_TOOLS_QA");
        if (!evidence.isEmpty()) {
            QTest::qWait(120);
            QVERIFY(window->grabWindow().save(
                QDir(evidence).filePath(turkish ? "Spelling-Turkish.png" : "Spelling-English.png")));
        }
        QVERIFY(click(window, "spellingApply"));
        QTRY_VERIFY(host.model()->source().contains(QString(plain).replace(word, corrected)));
        QVERIFY(host.model()->source().contains(word + "_identifier"));
        QVERIFY(host.model()->source().contains("**" + word + "**"));
        QVERIFY(host.model()->source().contains("`" + word + "`"));
        QVERIFY(host.model()->source().contains("https://" + word + ".example"));
        QCOMPARE(read(file), source);
        QVERIFY(host.model()->dirty());
        // The old revision and a technical-identifier substring cannot be edited through this API.
        const auto after = host.model()->source();
        QVERIFY(!host.applySpellingSuggestion(document, rev, language, issue.value("blockId").toString(),
                                              issue.value("rawOffset").toInt(), word, corrected));
        QCOMPARE(host.model()->source(), after);
        const auto technical = host.model()->blocks()->blockAt(1);
        const auto offset = technical.value("markdown").toString().indexOf(word);
        QVERIFY(offset >= 0);
        QVERIFY(!host.applySpellingSuggestion(document, host.model()->revision(), language,
                                              technical.value("blockId").toString(), int(offset), word, corrected));
        QCOMPARE(host.model()->source(), after);
        QVERIFY(host.model()->undo());
        QCOMPARE(host.model()->source().toUtf8(), source);
        QVERIFY(!host.model()->dirty());
        QVERIFY(popup->property("opened").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(popup->property("currentSnapshot").toBool(), 3000);
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
    }
    void packageThroughActualDialog()
    {
        ViewerController host;
        if (!host.archiveAvailable()) {
            QSKIP("QuaZip support disabled");
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir(dir.path()).mkdir("project"));
        QVERIFY(QDir(dir.filePath("project")).mkdir("assets"));
        const auto path = dir.filePath("project/plan.md");
        const auto asset = dir.filePath("project/assets/notes.txt");
        const QByteArray source = "# Local project\n\n[Notes](assets/notes.txt)\n";
        QVERIFY(write(path, source));
        QVERIFY(write(asset, "Explicit asset.\n"));
        QVERIFY(write(dir.filePath("project/ignored.txt"), "Must not be included."));
        QVERIFY(write(dir.filePath("outside.txt"), "Outside."));
        QVERIFY(QFile::link(dir.filePath("outside.txt"), dir.filePath("project/assets/link.txt")));
        QVERIFY(host.openPath(path));
        QVERIFY(host.archiveAssetPath(QUrl::fromLocalFile(dir.filePath("outside.txt"))).isEmpty());
        QVERIFY(host.archiveAssetPath(QUrl::fromLocalFile(dir.filePath("project/assets/link.txt"))).isEmpty());
        QVERIFY(host.archiveAssetPath(QUrl::fromLocalFile(path)).isEmpty());
        QCOMPARE(host.archiveAssetPath(QUrl::fromLocalFile(asset)), QStringLiteral("assets/notes.txt"));

        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        window->resize(1360, 850);
        QVERIFY(window->setProperty("darkTheme", false));
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *popup = window->findChild<QObject *>("projectPackageDialog");
        auto *assetChooser = window->findChild<QObject *>("packageAssetChooser");
        auto *destination = window->findChild<QObject *>("packageDestination");
        QVERIFY(popup && assetChooser && destination);
        QVERIFY(click(window, "openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "packageAction"));
        QVERIFY(click(window, "packageAction"));
        QTRY_VERIFY(popup->property("opened").toBool());
        // selectedFiles is read-only; selectedFile preselects the one synthetic fixture.
        QVERIFY(assetChooser->setProperty("selectedFile", QUrl::fromLocalFile(asset)));
        QCOMPARE(assetChooser->property("selectedFiles").value<QList<QUrl>>(), QList<QUrl>{QUrl::fromLocalFile(asset)});
        QVERIFY(QMetaObject::invokeMethod(assetChooser, "accepted"));
        auto *assetList = named(window->contentItem(), "packageAssets");
        QVERIFY(assetList);
        QTRY_COMPARE(assetList->property("count").toInt(), 1);
        const auto evidence = qEnvironmentVariable("FOLUMA_NATIVE_TOOLS_QA");
        if (!evidence.isEmpty()) {
            QTest::qWait(120);
            QVERIFY(window->grabWindow().save(QDir(evidence).filePath("Package-Project.png")));
        }
        const auto zip = dir.filePath("packed.zip");
        QVERIFY(destination->setProperty("selectedFile", QUrl::fromLocalFile(zip)));
        QVERIFY(QMetaObject::invokeMethod(destination, "accepted"));
        QTRY_VERIFY(QFileInfo(zip).size() > 100);
        QVERIFY(!popup->property("completed").toString().isEmpty());
        QCOMPARE(read(path), source);
        const auto zipBytes = read(zip);
        auto *document = host.model()->document();
        QVERIFY(!host.packProject(document, document->revision(), host.archiveDocumentPath(), {"assets/notes.txt"},
                                  QUrl::fromLocalFile(zip)));
        QCOMPARE(read(zip), zipBytes);
        const auto unsafe = dir.filePath("unsafe.zip");
        QVERIFY(!host.packProject(document, document->revision(), host.archiveDocumentPath(), {"../outside.txt"},
                                  QUrl::fromLocalFile(unsafe)));
        QVERIFY(!QFileInfo::exists(unsafe));
        QVERIFY(!host.packProject(document, document->revision(), host.archiveDocumentPath(), {"assets/link.txt"},
                                  QUrl::fromLocalFile(unsafe)));
        QVERIFY(!QFileInfo::exists(unsafe));
        QVERIFY(!host.model()
                     ->blocks()
                     ->insertAfter(host.model()->blocks()->idAt(0), "Dirty text.", document->revision())
                     .isEmpty());
        QVERIFY(!host.packProject(document, document->revision(), host.archiveDocumentPath(), {},
                                  QUrl::fromLocalFile(unsafe)));
        QVERIFY(host.model()->undo());
        QVERIFY(write(path, "# Changed externally\n", QIODevice::Truncate));
        QVERIFY(!host.packProject(document, document->revision(), host.archiveDocumentPath(), {},
                                  QUrl::fromLocalFile(unsafe)));
        QVERIFY(write(path, source, QIODevice::Truncate));
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        QTRY_VERIFY(!popup->property("opened").toBool());
        QVERIFY(click(window, "openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "unpackAction"));
        QVERIFY(click(window, "unpackAction"));
        QTRY_VERIFY(popup->property("opened").toBool());
        auto *archive = window->findChild<QObject *>("unpackArchiveChooser");
        auto *parent = window->findChild<QObject *>("unpackParentChooser");
        auto *folderName = named(window->contentItem(), "unpackFolderName");
        QVERIFY(archive && parent && folderName);
        QVERIFY(archive->setProperty("selectedFile", QUrl::fromLocalFile(zip)));
        QVERIFY(QMetaObject::invokeMethod(archive, "accepted"));
        // In Cocoa, invoking accept() in a synthetic test does not deliver the native panel's
        // selection event. Use the actual Qt Quick picker only for this test; production keeps
        // the native FolderDialog and its normal user-driven selection.
        const auto optionIndex = parent->metaObject()->indexOfProperty("options");
        QVERIFY(optionIndex >= 0);
        const auto options = parent->metaObject()->property(optionIndex);
        bool found = false;
        const int nonNative = options.enumerator().keyToValue("DontUseNativeDialog", &found);
        QVERIFY(found);
        QVERIFY(parent->setProperty("options", nonNative));
        QVERIFY(parent->setProperty("currentFolder", QUrl::fromLocalFile(dir.path())));
        QVERIFY(QMetaObject::invokeMethod(parent, "open"));
        QTRY_VERIFY(parent->property("visible").toBool());
        QVERIFY(parent->setProperty("selectedFolder", QUrl::fromLocalFile(dir.path())));
        QTRY_COMPARE_WITH_TIMEOUT(
            QFileInfo(parent->property("selectedFolder").toUrl().toLocalFile()).canonicalFilePath(),
            QDir(dir.path()).canonicalPath(), 2000);
        QVERIFY(QMetaObject::invokeMethod(parent, "accept"));
        QVERIFY(folderName->setProperty("text", "extracted"));
        QTRY_COMPARE(popup->property("zipFile").toUrl(), QUrl::fromLocalFile(zip));
        QTRY_COMPARE(QFileInfo(popup->property("parentFolder").toUrl().toLocalFile()).canonicalFilePath(),
                     QDir(dir.path()).canonicalPath());
        QTRY_COMPARE(folderName->property("text").toString(), QStringLiteral("extracted"));
        QTRY_VERIFY(named(window->contentItem(), "packageSubmit") &&
                    named(window->contentItem(), "packageSubmit")->isEnabled());
        QVERIFY(click(window, "packageSubmit"));
        QTRY_VERIFY(QFileInfo::exists(dir.filePath("extracted/plan.md")));
        QCOMPARE(read(dir.filePath("extracted/plan.md")), source);
        QCOMPARE(read(dir.filePath("extracted/assets/notes.txt")), read(asset));
        QVERIFY(!QFileInfo::exists(dir.filePath("extracted/ignored.txt")));
        QVERIFY(!QFileInfo::exists(dir.filePath("extracted/assets/link.txt")));
        QVERIFY(host.unpackProject(QUrl::fromLocalFile(zip), QUrl::fromLocalFile(dir.path()), "extracted").isEmpty());
        QVERIFY(host.unpackProject(QUrl::fromLocalFile(zip), QUrl::fromLocalFile(dir.path()), "../escape").isEmpty());
        QCOMPARE(read(dir.filePath("extracted/plan.md")), source);
        QCOMPARE(host.path(), path);
        if (!evidence.isEmpty()) {
            QTest::qWait(120);
            QVERIFY(window->grabWindow().save(QDir(evidence).filePath("Unpack-Project.png")));
            QVERIFY(QFile::copy(zip, QDir(evidence).filePath("Sample-Project.zip")));
        }
    }
    void packageSnapshotCannotFollowSaveAs()
    {
        ViewerController host;
        if (!host.archiveAvailable()) {
            QSKIP("Archive support disabled.");
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir(dir.path()).mkpath("first/assets"));
        QVERIFY(QDir(dir.path()).mkpath("second/assets"));
        const auto original = dir.filePath("first/plan.md");
        const auto moved = dir.filePath("second/plan.md");
        const auto asset = dir.filePath("first/assets/notes.txt");
        QVERIFY(write(original, "# Plan\n"));
        QVERIFY(write(asset, "first asset"));
        QVERIFY(write(dir.filePath("second/assets/notes.txt"), "second asset"));
        QVERIFY(host.openPath(original));
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        window->resize(1100, 750);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(click(window, "openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "packageAction"));
        QVERIFY(click(window, "packageAction"));
        auto *popup = window->findChild<QObject *>("projectPackageDialog");
        auto *chooser = window->findChild<QObject *>("packageAssetChooser");
        auto *destination = window->findChild<QObject *>("packageDestination");
        QVERIFY(popup && chooser && destination);
        QTRY_VERIFY(popup->property("opened").toBool());
        QTRY_VERIFY(popup->property("currentSnapshot").toBool());
        const auto expected = host.archiveDocumentPath();
        QVERIFY(!expected.isEmpty());
        QVERIFY(chooser->setProperty("selectedFile", QUrl::fromLocalFile(asset)));
        QCOMPARE(chooser->property("selectedFiles").value<QList<QUrl>>(), QList<QUrl>{QUrl::fromLocalFile(asset)});
        QVERIFY(QMetaObject::invokeMethod(chooser, "accepted"));
        auto *assets = named(window->contentItem(), "packageAssets");
        QVERIFY(assets);
        QTRY_COMPARE(assets->property("count").toInt(), 1);
        auto *document = host.model()->document();
        const auto revision = document->revision();
        QVERIFY(host.saveAs(QUrl::fromLocalFile(moved)));
        QCOMPARE(host.model()->document(), document);
        QCOMPARE(document->revision(), revision);
        QVERIFY(host.archiveDocumentPath() != expected);
        QTRY_VERIFY(!popup->property("currentSnapshot").toBool());
        const auto zip = dir.filePath("wrong-root.zip");
        QVERIFY(destination->setProperty("selectedFile", QUrl::fromLocalFile(zip)));
        QVERIFY(QMetaObject::invokeMethod(destination, "accepted"));
        QVERIFY(!popup->property("failure").toString().isEmpty());
        QVERIFY(!host.packProject(document, revision, expected, {"assets/notes.txt"}, QUrl::fromLocalFile(zip)));
        QVERIFY(!QFileInfo::exists(zip));
        QCOMPARE(read(asset), QByteArray("first asset"));
        QCOMPARE(read(dir.filePath("second/assets/notes.txt")), QByteArray("second asset"));
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        QTRY_VERIFY(!popup->property("opened").toBool());
        const auto longExtension = dir.filePath("second/plan.markdown");
        QVERIFY(write(longExtension, "# Markdown note\n"));
        QVERIFY(host.openPath(longExtension));
        QVERIFY(host.archiveDocumentPath().isEmpty());
        QVERIFY(click(window, "openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "packageAction"));
        QVERIFY(!named(window->contentItem(), "packageAction")->isEnabled());
    }
    void optionalActionsMatchBuild()
    {
        ViewerController host;
        QQmlApplicationEngine engine;
        QVERIFY(configureViewerEngine(engine));
        engine.setInitialProperties({{"controller", QVariant::fromValue(&host)}});
        engine.loadFromModule("Foluma.Desktop", "DesktopMain");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(click(window, "openDocumentMenu"));
        QTRY_VERIFY(named(window->contentItem(), "spellingAction"));
        QCOMPARE(named(window->contentItem(), "spellingAction")->isVisible(), host.spellingAvailable());
        QCOMPARE(named(window->contentItem(), "packageAction")->isVisible(), host.archiveAvailable());
        QCOMPARE(named(window->contentItem(), "unpackAction")->isVisible(), host.archiveAvailable());
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    const QTemporaryDir settings;
    if (!settings.isValid()) {
        return 1;
    }
    QCoreApplication::setOrganizationName("FolumaNativeToolsTests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, settings.path());
    NativeToolsDesktopTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "native_tools_desktop_tests.moc"
