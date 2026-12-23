import QtQuick
import QtTest
import "qrc:/qt/qml/Foluma/Desktop/changedwords.js" as ChangedWords

TestCase {
    name: "ConversationSuggestion"

    function marked(before: string, after: string): string {
        return ChangedWords.between(before, after).map(part => ({
                    same: "",
                    removed: "-",
                    added: "+"
                })[part.kind] + "[" + part.text + "]").join("");
    }
    function test_changedWords_data() {
        return [
            {
                tag: "equal",
                before: "same text",
                after: "same text",
                result: "[same text]"
            },
            {
                tag: "added",
                before: "a b c",
                after: "a x b c",
                result: "[a ]+[x][ b c]"
            },
            {
                tag: "removed",
                before: "a b c",
                after: "a c",
                result: "[a ]-[b][ c]"
            },
            {
                tag: "run of replaced words",
                before: "read it from start to end.",
                after: "read it one by one.",
                result: "[read it ]-[from start to end.][ ]+[one by one.]"
            },
            {
                tag: "new line",
                before: "a\nb",
                after: "a\nc d",
                result: "[a\n]-[b][ ]+[c d]"
            },
            {
                tag: "from nothing",
                before: "",
                after: "new line",
                result: "+[new line]"
            }
        ];
    }
    function test_changedWords(data) {
        compare(marked(data.before, data.after), data.result);
    }
    // Long texts are shown as replaced instead of blocking the window.
    function test_longTexts() {
        const long = "word ".repeat(1500);
        compare(ChangedWords.between(long + "a", long + "b").map(part => part.kind).join(" "), "removed same added");
    }
}
