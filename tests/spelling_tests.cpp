#include "spellcheck_model.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTemporaryFile>
#include <QtTest>

using namespace foluma::spelling;

namespace
{
QString english()
{
    const auto codes = dictionaries();
    for (const auto &code : {"en_US", "en-US", "en", "en_GB", "en-GB"}) {
        if (codes.contains(QLatin1StringView(code))) {
            return QString::fromLatin1(code);
        }
    }
    return {};
}
} // namespace

class SpellingTests : public QObject
{
    Q_OBJECT

private slots:
    void qmlModuleReportsMissingDictionary()
    {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import Foluma.Spelling\nMarkdownSpellcheck {}", {});
        const std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto *model = qobject_cast<MarkdownSpellcheck *>(object.get());
        QVERIFY(model);
        QSignalSpy result(model, &MarkdownSpellcheck::resultChanged);
        model->check(QStringLiteral("recieve"), QStringLiteral("zz_missing"));
        QCOMPARE(result.size(), 1);
        QVERIFY(!model->error().isEmpty());
        QCOMPARE(model->rowCount(), 0);
        QVERIFY(!model->truncated());
    }

    void dictionaryChecksOnlyProse()
    {
        const auto language = english();
        if (language.isEmpty()) {
            QSKIP("Sonnet has no English dictionary in this test environment");
        }
        MarkdownSpellcheck model;
        model.check(QStringLiteral("# Heading\n\nPlease **recieve** this.\n\n"
                                   "Avoid `zzinlineword`, zzz_method and camelzzWord.\n\n"
                                   "[Link](https://zzurlword.example)\n\n"
                                   "```text\nzzfencedword\n```\n\n<!-- zzcommentword -->\n"),
                    language);
        QVERIFY2(model.error().isEmpty(), qPrintable(model.error()));
        QCOMPARE(model.rowCount(), 1);
        const auto issue = model.index(0, 0);
        QCOMPARE(model.data(issue, MarkdownSpellcheck::WordRole).toString(), QStringLiteral("recieve"));
        QVERIFY(
            model.data(issue, MarkdownSpellcheck::SuggestionsRole).toStringList().contains(QStringLiteral("receive")));
        model.check(QStringLiteral("Please receive this."), language);
        QCOMPARE(model.rowCount(), 0);
    }

    void turkishDictionarySuggestsCorrection()
    {
        const auto codes = dictionaries();
        const auto language = codes.contains(QStringLiteral("tr")) ? QStringLiteral("tr") : QStringLiteral("tr_TR");
        if (!codes.contains(language)) {
            QSKIP("Sonnet has no Turkish dictionary in this test environment");
        }
        const auto report = checkMarkdown(QStringLiteral("Teşekür ederim."), language);
        QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
        QCOMPARE(report.issues.size(), 1);
        QCOMPARE(report.issues.front().word, QStringLiteral("Teşekür"));
        QVERIFY(report.issues.front().suggestions.contains(QStringLiteral("Teşekkür")));
    }

    void exactWordRangesSkipTechnicalTokens()
    {
        const QString source =
            QStringLiteral("recieve_word https://recieve.example (recieve), Teşekür. camelCase NASA");
        const auto spans = wordsInProse(source);
        QCOMPARE(spans.size(), 2);
        QCOMPARE(spans.at(0).word, QStringLiteral("recieve"));
        QCOMPARE(spans.at(1).word, QStringLiteral("Teşekür"));
        for (const auto &span : spans) {
            QCOMPARE(source.mid(span.offset, span.length), span.word);
        }
    }

    void boundsAreExplicit()
    {
        const auto report = checkMarkdown(QString(maxMarkdownBytes / 2 + 1, QChar{u'ş'}), QStringLiteral("zz_missing"));
        QVERIFY2(report.error.contains(QStringLiteral("128 KiB")), qPrintable(report.error));
        QVERIFY(report.issues.isEmpty());
    }

    void cliLeavesDocumentUntouched()
    {
        const auto language = english();
        if (language.isEmpty()) {
            QSKIP("Sonnet has no English dictionary in this test environment");
        }
        QTemporaryFile document;
        QVERIFY(document.open());
        const QByteArray markdown = "# Spelling\r\n\r\nPlease recieve.\r\n";
        QCOMPARE(document.write(markdown), markdown.size());
        QVERIFY(document.flush());
        QProcess cli;
        cli.start(QStringLiteral(FOLUMA_CLI), {QStringLiteral("spell"), language, document.fileName()});
        QVERIFY(cli.waitForFinished());
        QCOMPARE(cli.exitStatus(), QProcess::NormalExit);
        QVERIFY2(cli.exitCode() == 0, cli.readAllStandardError().constData());
        const auto json = QJsonDocument::fromJson(cli.readAllStandardOutput());
        QVERIFY(json.isObject());
        const auto result = json.object();
        QCOMPARE(result["issues"].toArray().size(), 1);
        QCOMPARE(result["issues"].toArray().first().toObject()["word"].toString(), QStringLiteral("recieve"));
        QVERIFY(document.seek(0));
        QCOMPARE(document.readAll(), markdown);
    }
};

QTEST_GUILESS_MAIN(SpellingTests)
#include "spelling_tests.moc"
