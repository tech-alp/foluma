#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextLayout>
#include <QTextList>
#include <QtTest>
#include <markdown_renderer.hpp>
#include <source_highlighter.hpp>

using namespace foluma::quick;
class TextTests : public QObject
{
    Q_OBJECT
    static QTextCharFormat at(QTextDocument &document, const QString &text)
    {
        auto cursor = document.find(text);
        return cursor.charFormat();
    }
    static QColor syntaxAt(const QTextBlock &block, int pos)
    {
        for (const auto &range : block.layout()->formats()) {
            if (range.start <= pos && range.start + range.length > pos) {
                return range.format.foreground().color();
            }
        }
        return {};
    }
private slots:
    void previewHasReadableFormatsAndLiteralHostileContent()
    {
        MarkdownRenderer renderer;
        renderer.setCodeBackground(QColor("#203040"));
        renderer.setSource("### Heading\n\n**Bold** and *soft* with `a < b`.\n\n- first\n- second\n\n```cpp\n<img "
                           "src=x>\n```\n\nRaw <b>literal</b>.\n\n![alt](https://example.invalid/a.png)");
        QTextDocument document;
        document.setHtml(renderer.html());
        QVERIFY(!document.toPlainText().contains("###"));
        QVERIFY(document.toPlainText().contains("<img src=x>"));
        QVERIFY(document.toPlainText().contains("<b>literal</b>"));
        QVERIFY(at(document, "Bold").fontWeight() >= QFont::Bold);
        QVERIFY(at(document, "soft").fontItalic());
        QCOMPARE(at(document, "a < b").background().color(), QColor("#203040"));
        QCOMPARE(at(document, "<img src=x>").background().color(), QColor("#203040"));
        QVERIFY(document.find("first").block().textList());
        QVERIFY(renderer.omittedImages());
        for (auto block = document.begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                QVERIFY(!it.fragment().charFormat().isImageFormat());
            }
        }
    }
#ifdef FOLUMA_WITH_KDE_SYNTAX
    void fencedCppUsesKdeColorsWithoutChangingSourceOrInterpretingHtml()
    {
        MarkdownRenderer renderer;
        const QString source = QStringLiteral("```cpp\nint count = 42; // <tag>\n```");
        renderer.setSource(source);
        QTextDocument document;
        document.setHtml(renderer.html());
        QVERIFY(document.toPlainText().contains("// <tag>"));
        auto keyword = at(document, "int").foreground();
        const auto comment = at(document, "// <tag>").foreground();
        QVERIFY(keyword.style() != Qt::NoBrush);
        QVERIFY(comment.style() != Qt::NoBrush);
        QVERIFY(keyword != comment);
        renderer.setDark(true);
        document.setHtml(renderer.html());
        QVERIFY(at(document, "int").foreground() != keyword);
        QCOMPARE(renderer.source(), source);
        renderer.setSource("```unknown_language_xxx\n<tag>\n```");
        QVERIFY(renderer.html().contains("&lt;tag&gt;"));
        QVERIFY(!renderer.html().contains("<span"));
    }
    void syntaxPaletteReplacesThemeColoursByTextStyle()
    {
        MarkdownRenderer renderer;
        // The KDE colours per style are the base the host fits to its theme; they follow `dark`.
        const auto light = renderer.themeSyntaxColors();
        QVERIFY(light.value("DataType").value<QColor>().isValid());
        QVERIFY(light.value("Comment").value<QColor>().isValid());
        renderer.setDark(true);
        QVERIFY(renderer.themeSyntaxColors().value("DataType") != light.value("DataType"));
        renderer.setDark(false);
        renderer.setSource(QStringLiteral("```cpp\nint count = 42; // note\n```"));
        QTextDocument document;
        document.setHtml(renderer.html());
        const auto comment = at(document, "// note").foreground();
        // `int` is a DataType: the palette colour wins; styles missing from the palette keep KDE's colour.
        renderer.setSyntaxPalette({{"DataType", QColor("#123456")}});
        document.setHtml(renderer.html());
        QCOMPARE(at(document, "int").foreground().color(), QColor("#123456"));
        QCOMPARE(at(document, "// note").foreground(), comment);
    }
#endif
    void linkClicksEmitIntentOnlyForValidatedInternalTokens()
    {
        MarkdownRenderer renderer;
        QSignalSpy intent(&renderer, &MarkdownRenderer::linkRequested);
        renderer.setSource("[safe](https://doc.qt.io/qt-6/) [script](javascript:alert%281%29) "
                           "[file](file:///tmp/secret) [auth](https://name:pass@example.com/)");
        QCOMPARE(intent.size(), 0);
        QVERIFY(!renderer.requestLink("https://doc.qt.io/qt-6/"));
        QVERIFY(!renderer.requestLink("foluma-link:99"));
        QVERIFY(!renderer.requestLink("foluma-link:1"));
        QVERIFY(!renderer.requestLink("foluma-link:2"));
        QVERIFY(!renderer.requestLink("foluma-link:3"));
        QCOMPARE(intent.size(), 0);
        QVERIFY(renderer.requestLink("foluma-link:0"));
        QCOMPARE(intent.size(), 1);
        QCOMPARE(intent.first().first().toUrl(), QUrl("https://doc.qt.io/qt-6/"));
        renderer.setSource("No link now");
        QVERIFY(!renderer.requestLink("foluma-link:0"));
        QCOMPARE(intent.size(), 1);
    }
    void sourceColorsMarkdownAndFolumaJsonWithoutChangingText()
    {
        QTextDocument document;
        const QString source = "# Heading\r\n\r\n```foluma\r\n{\"note\": \"value \\\"quoted\\\"\", \"reviewed\": true, "
                               "\"n\": 12}\r\n```\r\n`inline` and **bold**\r\n";
        document.setPlainText(source);
        const auto original = document.toPlainText();
        SourceHighlighter highlighter;
        highlighter.setDocument(&document);
        highlighter.rehighlight();
        const auto heading = document.firstBlock();
        const auto json = document.findBlockByNumber(3);
        QVERIFY(syntaxAt(heading, 2).isValid());
        const auto key = syntaxAt(json, json.text().indexOf("note"));
        const auto string = syntaxAt(json, json.text().indexOf("value"));
        const auto keyword = syntaxAt(json, json.text().indexOf("true"));
        QVERIFY(key.isValid());
        QVERIFY(string.isValid());
        QVERIFY(keyword.isValid());
        QVERIFY(key != string);
        QVERIFY(keyword != string);
        const auto before = key;
        highlighter.setDark(true);
        QVERIFY(syntaxAt(json, json.text().indexOf("note")) != before);
        QCOMPARE(document.toPlainText(), original);
    }
    void longerTildeFenceCannotCloseEarlyOrColorOrdinaryCodeAsJson()
    {
        QTextDocument document;
        document.setPlainText("~~~~foluma\n{\"note\": \"one\"}\n~~~\n{\"note\": \"two\"}\n~~~~\n~~~cpp\n{\"note\": "
                              "\"code\"}\n~~~\n# After");
        SourceHighlighter highlighter;
        highlighter.setDocument(&document);
        highlighter.rehighlight();
        const auto first = document.findBlockByNumber(1);
        const auto second = document.findBlockByNumber(3);
        const auto code = document.findBlockByNumber(6);
        QCOMPARE(syntaxAt(first, 3), syntaxAt(second, 3));
        QVERIFY(syntaxAt(code, 3) != syntaxAt(first, 3));
        QVERIFY(document.findBlockByNumber(8).layout()->formats().first().format.fontWeight() >= QFont::Bold);
    }
    void containerFencesDoNotPoisonFollowingMarkdownOrJson()
    {
        for (const auto &prefix : {QStringLiteral("- "), QStringLiteral("> ")}) {
            const auto continuation = prefix.startsWith('-') ? QStringLiteral("  ") : prefix;
            QTextDocument document;
            document.setPlainText(prefix + "```cpp\n" + continuation + "code\n" + continuation +
                                  "```\n\n# After\n\n```foluma\n{\"note\":\"value\",\"reviewed\":true}\n```");
            SourceHighlighter highlighter;
            highlighter.setDocument(&document);
            highlighter.rehighlight();
            const auto heading = document.findBlockByNumber(4), json = document.findBlockByNumber(7);
            QVERIFY2(heading.layout()->formats().first().format.fontWeight() >= QFont::Bold,
                     qPrintable(prefix + "container leaked into heading"));
            QVERIFY(syntaxAt(json, json.text().indexOf("note")) != syntaxAt(json, json.text().indexOf("value")));
            QVERIFY(syntaxAt(json, json.text().indexOf("true")) != syntaxAt(json, json.text().indexOf("value")));
        }
    }
    void incrementalFenceEditsRehighlightFollowingBlocks()
    {
        QTextDocument document;
        document.setPlainText("# Heading\n\n```foluma\n{\"note\":\"value\"}\n```");
        document.documentLayout(); // Enable QTextDocument incremental contentsChange delivery.
        SourceHighlighter highlighter;
        highlighter.setDocument(&document);
        highlighter.rehighlight();
        QTextCursor cursor(&document);
        cursor.insertText("```\n");
        QTRY_VERIFY(!document.findBlockByNumber(1).layout()->formats().isEmpty() &&
                    document.findBlockByNumber(1).layout()->formats().first().format.fontWeight() < QFont::Bold);
        cursor.setPosition(0);
        cursor.setPosition(4, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
        QTRY_VERIFY(!document.firstBlock().layout()->formats().isEmpty() &&
                    document.firstBlock().layout()->formats().first().format.fontWeight() >= QFont::Bold);
        const auto json = document.findBlockByNumber(3);
        QTRY_VERIFY(syntaxAt(json, 3) != syntaxAt(json, 10));
    }
    void sourceFirstLoadColorsJsonWithoutThemeChange()
    {
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"source", "# Heading\n\n```foluma\n{\"note\":\"value\"}\n```"}, {"dark", true}});
        engine.loadFromModule("Foluma.Text", "HighlightedSource");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto item = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(item);
        auto document = item->property("textDocument").value<QQuickTextDocument *>();
        QVERIFY(document);
        QTest::qWait(50);
        const auto json = document->textDocument()->findBlockByNumber(3);
        const auto key = syntaxAt(json, 3), value = syntaxAt(json, 10);
        QVERIFY2(key.isValid() && value.isValid() && key != value,
                 "Initial QML document must color JSON before any theme change");
    }
    void reusableQmlTypesLoadWithoutPlanOrMerce()
    {
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"markdown", "### Heading\n\n**Bold**"}});
        engine.loadFromModule("Foluma.Text", "MarkdownView");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto item = qobject_cast<QQuickItem *>(engine.rootObjects().first());
        QVERIFY(item);
        auto document = item->property("textDocument").value<QQuickTextDocument *>();
        QVERIFY(document);
        QVERIFY(document->textDocument()->toPlainText().contains("Heading"));
        QVERIFY(!document->textDocument()->toPlainText().contains("###"));
    }
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    TextTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "text_tests.moc"
