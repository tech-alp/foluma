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
#include <live_markdown.hpp>
#include <markdown_renderer.hpp>
#include <markdown_table_model.hpp>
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
    // A TextEdit formatted by LiveMarkdown.
    struct Live
    {
        QQmlEngine engine;
        std::unique_ptr<QObject> root;
        LiveMarkdown *format = nullptr;
        QTextDocument *document = nullptr;
        Live(const QString &kind, const QString &text)
        {
            QQmlComponent component(&engine);
            component.setData("import QtQuick\nimport Foluma.Text\nTextEdit { id: e; width: 4000; wrapMode: "
                              "TextEdit.Wrap; font.pixelSize: 18; "
                              "property alias live: l; LiveMarkdown { id: l; font: e.font; textDocument: "
                              "e.textDocument; monospaceFamily: 'Menlo' } }",
                              {});
            root.reset(component.create());
            format = root->property("live").value<LiveMarkdown *>();
            format->setProperty("kind", kind);
            root->setProperty("text", format->fromSource(text));
            document = root->property("textDocument").value<QQuickTextDocument *>()->textDocument();
        }
        QRectF at(int position) const
        {
            QRectF mark;
            QMetaObject::invokeMethod(root.get(), "positionToRectangle", Q_RETURN_ARG(QRectF, mark),
                                      Q_ARG(int, position));
            return mark;
        }
        // Characters that take up room.
        QString shown() const
        {
            const auto text = document->toPlainText();
            QString out;
            for (int i = 0; i < text.size(); ++i) {
                if (text[i] == '\n' || text[i].isLowSurrogate() || at(i + 1).x() - at(i).x() > 0.5) {
                    out += text[i];
                }
            }
            return out;
        }
    };
private slots:
    void toggleFormatEditsOnlyTheMarkup_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<QString>("raw");
        QTest::addColumn<QString>("quote");
        QTest::addColumn<QString>("format");
        QTest::addColumn<QString>("result");
        const auto row = [](const char *name, const char *kind, const char *raw, const char *quote, const char *format,
                            const char *result) {
            QTest::newRow(name) << kind << QString::fromUtf8(raw) << QString::fromUtf8(quote) << format
                                << QString::fromUtf8(result);
        };
        row("add", "paragraph", "bir iki üç", "iki", "**", "bir **iki** üç");
        row("spaces stay outside", "paragraph", "bir iki üç", " iki ", "**", "bir **iki** üç");
        row("remove", "paragraph", "bir **iki** üç", "iki", "**", "bir iki üç");
        row("remove underscores", "paragraph", "bir __iki__ üç", "iki", "**", "bir iki üç");
        row("remove a middle part", "paragraph", "**bir iki üç**", "iki", "**", "**bir** iki **üç**");
        row("remove in a nested part", "paragraph", "**bir *iki üç***", "iki", "**", "bir *iki üç*");
        row("take in smaller parts", "paragraph", "**bir** iki", "bir** iki", "**", "**bir iki**");
        row("join a neighbour", "paragraph", "**bir**iki", "iki", "**", "**biriki**");
        row("cut through another format", "paragraph", "*bir iki* üç", "iki* üç", "**", "***bir iki* üç**");
        row("around code", "paragraph", "a `b c` d", "b", "**", "a **`b c`** d");
        row("code drops markup", "paragraph", "a **b** c", "a **b** c", "`", "`a b c`");
        row("code with a backtick", "paragraph", "a \\` b", "\\` b", "`", "a `` ` b ``");
        row("list items one by one", "list", "- bir\n- iki", "bir\n- iki", "**", "- **bir**\n- **iki**");
        row("list items off", "list", "- **bir**\n- **iki**", "bir**\n- **iki", "**", "- bir\n- iki");
        row("heading", "heading", "Bir iki", "iki", "~~", "Bir ~~iki~~");
        row("wrapped line", "paragraph", "bir\niki üç", "bir\niki", "*", "*bir\niki* üç");
        row("link", "paragraph", "bir iki", "iki", "link", "bir [iki](https://x.y/a)");
        row("unlink", "paragraph", "bir [iki üç](https://x.y)", "iki", "link", "bir iki üç");
        row("impossible", "paragraph", "a(b)c", "(b)", "**", "a(b)c");
    }
    void toggleFormatEditsOnlyTheMarkup()
    {
        QFETCH(QString, kind);
        QFETCH(QString, raw);
        QFETCH(QString, quote);
        QFETCH(QString, format);
        QFETCH(QString, result);
        Live live(kind, raw);
        const auto shown = live.shown();
        const int start = int(raw.indexOf(quote)), end = start + int(quote.size());
        const auto selected = live.format->toggleFormat(start, end, format, "https://x.y/a");
        QCOMPARE(live.format->source(), result);
        QCOMPARE(live.shown(), shown);
        if (result != raw) {
            QCOMPARE(live.format->formats(selected.x(), selected.y()).contains(format),
                     !Live(kind, raw).format->formats(start, end).contains(format));
            live.document->undo();
            QCOMPARE(live.format->source(), raw);
        }
    }
    void formatSourceWorksWithoutAnEditor()
    {
        using foluma::quick::LiveMarkdown;
        const auto bold = LiveMarkdown::formatSource("paragraph", "one two\nthree", 4, -1, "**");
        QCOMPARE(bold["text"].toString(), QString("one **two\nthree**"));
        QVERIFY(bold["shown"].toBool() && bold["formats"].toStringList().isEmpty());
        const auto plain =
            LiveMarkdown::formatSource("paragraph", bold["text"].toString(), bold["start"].toInt(), -1, "**");
        QCOMPARE(plain["text"].toString(), QString("one two\nthree"));
        QCOMPARE(plain["formats"].toStringList(), QStringList{"**"});
        QCOMPARE(LiveMarkdown::formatSource("list", "- a\n- b", 0, -1, "*")["text"].toString(),
                 QString("- *a*\n- *b*"));
        // Nothing is written into a block that is not plain text.
        const auto code = LiveMarkdown::formatSource("list", "```\nx\n```", 0, -1, "**");
        QVERIFY(!code["shown"].toBool());
        QCOMPARE(code["text"].toString(), QString("```\nx\n```"));
    }
    void liveMarkdownHidesOnlyMarkup_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<QString>("raw");
        QTest::addColumn<QString>("shown");
        QTest::addColumn<bool>("exact");
        const auto row = [](const char *name, const char *kind, const char *raw, const char *shown, bool exact = true) {
            QTest::newRow(name) << QString(kind) << QString::fromUtf8(raw) << QString::fromUtf8(shown) << exact;
        };
        row("plain", "paragraph", "Türkçe metin 🧪 a_b*", "Türkçe metin 🧪 a_b*");
        row("inline", "paragraph", "ö **kalın** *i* `k` [ad](http://x.y/z-1)", "ö kalın i k ad");
        row("nested", "paragraph", "***both*** **a *b* c** **x***y*", "both a b c xy");
        row("code", "paragraph", "``x ` y`` `` `z` `` `**q**`", "x ` y `z` **q**");
        row("escape", "paragraph", "\\*e\\* **\\_b**", "*e* _b");
        row("autolink", "paragraph", "<http://a.b> z", "http://a.b z");
        row("struck", "paragraph", "a ~~eski **karar**~~ ~5 dk ~10 ~~x", "a eski karar ~5 dk ~10 ~~x");
        row("typing", "paragraph", "**a** ", "a ");
        row("unclosed", "paragraph", "**a", "**a");
        row("heading", "heading", "1. Setup `x`", "1. Setup x");
        row("bullets", "list", "- a **b**\n  - c\n- [x] d", "a b\nc\nd");
        row("numbers", "list", "9. a\n10. b", "a\nb");
        row("empty nested item", "list", "- a\n  - b\n    - ", "a\nb\n");
        row("empty nested number", "list", "- a\n  1. \n- b", "a\n\nb");
        row("item below an empty one", "list", "- a\n  - \n    - b", "a\n\nb");
        // Shown by the rendered view instead; nothing the reader needs may disappear here.
        row("entity", "paragraph", "a &amp; b", "a &amp; b", false);
        row("last entity", "paragraph", "a &amp;", "a &amp;", false);
        row("html", "paragraph", "a <b>c</b>", "a <b>c</b>", false);
        row("image", "paragraph", "a ![alt](u.png)", "a ![alt](u.png)", false);
        row("soft break", "paragraph", "a **b\nc** d \n  `e\nf`", "a b\u2005c d\u2005e\u2005f");
        row("hard break", "paragraph", "a\\\nb  \n*c*", "a\nb\nc");
        row("escaped backslash", "paragraph", "a\\\\\nb", "a\\\u2005b");
        row("break in code", "paragraph", "`a  \nb`", "a\nb", false);
        row("loose list", "list", "- a\n\n  **b**\n  - c", "a\n\nb\nc");
        row("wrapped item", "list", "- a\n  b", "a\n  b", false);
        row("code block", "table", "| **a** |", "| **a** |", false);
    }
    void liveMarkdownHidesOnlyMarkup()
    {
        QFETCH(QString, kind);
        QFETCH(QString, raw);
        QFETCH(QString, shown);
        QFETCH(bool, exact);
        Live live(kind, raw);
        QVERIFY(live.format);
        QCOMPARE(live.shown(), shown);
        QCOMPARE(live.format->exact(), exact);
        QCOMPARE(live.format->source(), raw);
        // Walking the shown text visits every shown character once, in both directions.
        QString walked;
        for (int at = 0, next; (next = live.format->step(at, 1)) >= 0; at = next) {
            walked +=
                live.document->toPlainText().mid(live.format->snap(at, false), next - live.format->snap(at, false));
        }
        QCOMPARE(walked, shown);
        for (int at = int(raw.size()), next; (next = live.format->step(at, -1)) >= 0; at = next) {
            QVERIFY(next < at);
        }
    }
    void liveMarkdownFlowsWrappedLinesLikeSpaces()
    {
        const QString raw("one two three\nfour five six\nseven **eight\nnine** ten eleven twelve");
        Live wrapped("paragraph", raw), flat("paragraph", QString(raw).replace('\n', ' '));
        for (int width = 60; width < 700; width += 7) {
            wrapped.root->setProperty("width", width);
            flat.root->setProperty("width", width);
            QCOMPARE(wrapped.root->property("contentHeight"), flat.root->property("contentHeight"));
            for (int i = 0; i <= raw.size(); ++i) {
                QVERIFY(std::abs(wrapped.at(i).x() - flat.at(i).x()) < 2);
                QCOMPARE(wrapped.at(i).y(), flat.at(i).y());
            }
        }
        // Typing that would turn a line into a list or a heading joins the lines instead.
        QMetaObject::invokeMethod(wrapped.root.get(), "insert", Q_ARG(int, 14), Q_ARG(QString, "- "));
        QCOMPARE(wrapped.format->source(), QString(raw).replace('\n', ' ').insert(14, "- "));
    }
    void liveMarkdownShowsTheMarkupAtTheCaret()
    {
        Live live("paragraph", "a **b** c *d*");
        const auto height = live.root->property("contentHeight");
        live.format->setCaret(5);
        QCOMPARE(live.shown(), QString("a **b** c d"));
        live.format->setCaret(12);
        QCOMPARE(live.shown(), QString("a b c *d*"));
        QCOMPARE(live.root->property("contentHeight"), height);
        live.format->setCaret(-1);
        QCOMPARE(live.shown(), QString("a b c d"));
        QCOMPARE(live.format->snap(2, false), 4);
        QCOMPARE(live.format->snap(7, true), 5);
    }
    void liveMarkdownIndentIsUndoneWithItsTyping()
    {
        Live live("list", "- a");
        const auto margin = [&](int line) { return live.document->findBlockByNumber(line).blockFormat().leftMargin(); };
        QVERIFY(margin(0) > 0);
        QVERIFY(!live.document->isUndoAvailable());
        QCOMPARE(live.format->markers().size(), 1);
        QMetaObject::invokeMethod(live.root.get(), "insert", Q_ARG(int, 3), Q_ARG(QString, "\n  - b"));
        QCOMPARE(live.format->markers().size(), 2);
        QVERIFY(margin(1) > margin(0));
        QMetaObject::invokeMethod(live.root.get(), "undo");
        QCOMPARE(live.document->toPlainText(), QString("- a"));
        QVERIFY(!live.document->isUndoAvailable() && live.document->isRedoAvailable());
        QMetaObject::invokeMethod(live.root.get(), "redo");
        QCOMPARE(live.document->toPlainText(), QString("- a\n  - b"));
        QVERIFY(margin(1) > margin(0));
    }
    void liveMarkdownGuidesRunOverTheNestedItems()
    {
        Live live("list", "- a\n  - b\n    - c\n  - d\n- e\n  - f");
        const auto guides = live.format->guides();
        const auto is = [&](int index, int level, int start, int end) {
            const auto guide = guides[index].toMap();
            return guide["level"].toInt() == level && guide["start"].toInt() == start && guide["end"].toInt() == end;
        };
        QCOMPARE(guides.size(), 3);
        QVERIFY(is(0, 1, 4, 23));
        QVERIFY(is(1, 2, 10, 17));
        QVERIFY(is(2, 1, 28, 33));
    }
    void tableChangesKeepTheRestOfTheMarkdown()
    {
        MarkdownTableModel table;
        table.setSource("| Key   | V |\n|:------|--:|\n| `a\\|b` | 1 |\n| short |\n");
        QCOMPARE(table.columnCount(), 2);
        QCOMPARE(table.cellSource(1, 0), "`a|b`");
        QCOMPARE(table.cellSource(2, 1), "");
        QCOMPARE(table.withCell(1, 1, " 2|3\n4 "), "| Key   | V |\n|:------|--:|\n| `a\\|b` | 2\\|3 4 |\n| short |\n");
        QCOMPARE(table.withCell(2, 1, "x"), "| Key   | V |\n|:------|--:|\n| `a\\|b` | 1 |\n| short | x |\n");
        QCOMPARE(table.withCell(9, 0, "x"), table.source());
        QCOMPARE(table.withRowAfter(0), "| Key   | V |\n|:------|--:|\n|  |  |\n| `a\\|b` | 1 |\n| short |\n");
        // Only the rule of that column changes, and it keeps its width.
        QCOMPARE(table.withAlignment(0, Qt::AlignRight), "| Key   | V |\n|------:|--:|\n| `a\\|b` | 1 |\n| short |\n");
        QCOMPARE(table.withAlignment(1, Qt::AlignHCenter),
                 "| Key   | V |\n|:------|:-:|\n| `a\\|b` | 1 |\n| short |\n");
        QCOMPARE(table.withAlignment(2, Qt::AlignRight), table.source());
        QCOMPARE(table.alignment(1), int(Qt::AlignRight));
        QVERIFY(table.withoutEmpty(1, 1).isEmpty());
        // What was added can be taken away, and the alignment of the other columns stays.
        table.setSource(table.withColumnAfter(0));
        QCOMPARE(table.columnCount(), 3);
        QCOMPARE(table.data(table.index(0, 2), Qt::UserRole + 1).toInt(), int(Qt::AlignRight));
        table.setSource(table.withoutEmpty(0, 1));
        QCOMPARE(table.columnCount(), 2);
        QCOMPARE(table.cellSource(1, 0), "`a|b`");
        table.setSource("Key | V\n--- | ---\na | 1");
        QCOMPARE(table.withCell(1, 0, "b"), "Key | V\n--- | ---\nb | 1");
        QCOMPARE(table.withAlignment(1, Qt::AlignLeft), "Key | V\n--- | :--\na | 1");
    }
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
        // Only code inside a sentence is marked; a code block stands on its own.
        const auto fence = at(document, "<img src=x>").background();
        QVERIFY(fence.style() == Qt::NoBrush || fence.color().alpha() == 0);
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
