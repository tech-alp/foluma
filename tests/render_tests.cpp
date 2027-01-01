#include <catch2/catch_test_macros.hpp>
#include <foluma/render.hpp>

using namespace foluma;
TEST_CASE("Markdown projection preserves readable structure and code literals")
{
    auto result = renderMarkdown("### Heading\n\nA **bold** and *soft* word with `a < b`.\n\n- first\n- second\n\n1. "
                                 "ordered\n2. next\n\n> quoted\n\n```cpp\nif (a < b) { run(); }\n```\n");
    CHECK(result.html.find("<h3>Heading</h3>") != std::string::npos);
    CHECK(result.html.find("<strong>bold</strong>") != std::string::npos);
    CHECK(result.html.find("<em>soft</em>") != std::string::npos);
    CHECK(result.html.find("<code>a &lt; b</code>") != std::string::npos);
    CHECK(result.html.find("<ul>") != std::string::npos);
    CHECK(result.html.find("<ol start=\"1\">") != std::string::npos);
    CHECK(result.html.find("<blockquote>") != std::string::npos);
    CHECK(result.html.find("<pre><code>if (a &lt; b) { run(); }</code></pre>") != std::string::npos);
}
TEST_CASE("Double tildes strike text and single tildes stay")
{
    const auto html = renderMarkdown("~~old **plan**~~ ~5 min ~10 min\n").html;
    CHECK(html.find("<s>old <strong>plan</strong></s> ~5 min ~10 min") != std::string::npos);
    CHECK(renderMarkdown("~one~\n").html.find("~one~") != std::string::npos);
}
TEST_CASE("Card Markdown preserves typed line spacing without changing standard Markdown")
{
    const auto source = "First\nSecond\n\nThird\n\n\n**Fourth**\n";
    const auto standard = renderMarkdown(source).html;
    CHECK(standard.find("First\nSecond") != std::string::npos);
    CHECK(standard.find("&nbsp;") == std::string::npos);
    const auto card = renderMarkdown(source, true).html;
    CHECK(card.find("First<br/>Second</p><p>&nbsp;</p><p>Third</p>") != std::string::npos);
    CHECK(card.find("<p>&nbsp;<br/>&nbsp;</p><p><strong>Fourth</strong></p>") != std::string::npos);
}
TEST_CASE("Document HTML and images never become markup or resource references")
{
    auto result = renderMarkdown(
        "<script>alert('no')</script>\n\nRaw <b>literal</b>.\n\n![alt "
        "**image**](https://example.invalid/image.png)\n\n<img src=\"file:///tmp/foluma-secret.png\">\n");
    CHECK(result.html.find("<script>") == std::string::npos);
    CHECK(result.html.find("<img") == std::string::npos);
    CHECK(result.html.find("&lt;script&gt;") != std::string::npos);
    CHECK(result.html.find("&lt;b&gt;literal&lt;/b&gt;") != std::string::npos);
    CHECK(result.html.find("alt <strong>image</strong>") != std::string::npos);
    CHECK(result.omittedImages);
    CHECK(result.linkTargets.empty());
}
TEST_CASE("The layout line of an image is not shown and other comments are")
{
    const auto html = renderMarkdown("![A *leaf*](a.png)\n<!-- foluma-image: width=1040 -->\n\nAfter\n", true).html;
    CHECK(html == "<p><em>A <em>leaf</em></em></p><p>&nbsp;</p><p>After</p>");
    CHECK(renderMarkdown("<!-- foluma-image: --> hidden? -->\n").html.find("hidden?") != std::string::npos);
    CHECK(renderMarkdown("<!-- a remark -->\n").html.find("a remark") != std::string::npos);
}
TEST_CASE("Links use generated internal tokens instead of external hrefs")
{
    auto result = renderMarkdown("[Qt](https://doc.qt.io/qt-6/) and [unsafe](javascript:alert%281%29) and "
                                 "[quoted](https://example.com/?a=%22x%22&b=2)\n");
    REQUIRE(result.linkTargets.size() == 3);
    CHECK(result.html.find("href=\"foluma-link:0\"") != std::string::npos);
    CHECK(result.html.find("href=\"https:") == std::string::npos);
    CHECK(result.html.find("javascript:") == std::string::npos);
    CHECK(result.linkTargets[0] == "https://doc.qt.io/qt-6/");
    CHECK(result.linkTargets[1] == "javascript:alert%281%29");
    CHECK(result.linkTargets[2] == "https://example.com/?a=%22x%22&b=2");
}
TEST_CASE("Unicode CRLF nested lists and hostile code remain literal")
{
    auto result = renderMarkdown(
        "### Türkçe 🧪\r\n\r\n- outer\r\n  - inner\r\n\r\n~~~html\r\n<img src=x onerror=run()>\r\n~~~\r\n");
    CHECK(result.html.find("Türkçe 🧪") != std::string::npos);
    CHECK(result.html.find("&lt;img src=x onerror=run()&gt;") != std::string::npos);
    CHECK(result.html.find("<img") == std::string::npos);
    CHECK_FALSE(result.omittedImages);
}

TEST_CASE("GFM table data keeps escaped pipes, alignment and missing cells")
{
    const auto preview = renderMarkdown("| **Metric** | Score |\n| :--- | ---: |\n| A \\| B | 42 |\n| Empty |\n");
    REQUIRE(preview.table);
    REQUIRE(preview.table->rows.size() == 3);
    CHECK(preview.table->rows[0][0] == "Metric");
    CHECK(preview.table->rows[1][0] == "A | B");
    CHECK(preview.table->rows[2][1].empty());
    CHECK(preview.table->alignments == "lr");
    CHECK(preview.html.find("<th><strong>Metric</strong></th>") != std::string::npos);
    CHECK_FALSE(renderMarkdown("This | is not a table").table);
}

TEST_CASE("Attachment titles opt in only on standalone Markdown links")
{
    CHECK(attachmentTarget("[File](assets/notes.txt \"foluma-attachment\")") == "assets/notes.txt");
    CHECK_FALSE(attachmentTarget("[File](assets/notes.txt)"));
    CHECK_FALSE(attachmentTarget("[File](assets/notes.txt \"ordinary title\")"));
    CHECK_FALSE(attachmentTarget("See [File](assets/notes.txt \"foluma-attachment\")"));
    CHECK_FALSE(attachmentTarget("`[File](assets/notes.txt \"foluma-attachment\")`"));
    CHECK_FALSE(attachmentTarget("[File](assets/notes.txt \"foluma-attachment\")\n\nAnother block"));
}
