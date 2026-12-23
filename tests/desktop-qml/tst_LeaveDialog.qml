import QtQuick
import QtTest
import Qavsi.Material3.Style
import Qt.labs.StyleKit as SK
import Foluma.Desktop

Item {
    id: root
    width: 720
    height: 600
    SK.StyleKit.style: materialStyle
    Material3Style {
        id: materialStyle
    }
    Component {
        id: component
        LeaveDialog {
            theme: materialStyle.tokens
            file: "document.md"
        }
    }
    SignalSpy {
        id: acceptedSpy
        signalName: "accepted"
    }
    TestCase {
        name: "LeaveDialog"
        when: windowShown

        function openDialog(values: var): var {
            const dialog = createTemporaryObject(component, root, values);
            verify(!!dialog, "Component exists");
            acceptedSpy.target = dialog;
            acceptedSpy.clear();
            dialog.open();
            tryCompare(dialog, "opened", true);
            return dialog;
        }
        function part(dialog: var, name: string): var {
            const item = findChild(dialog.contentItem, name);
            verify(!!item, "Object exists");
            return item;
        }
        function test_words_data(): var {
            return [
                {
                    tag: "one document",
                    values: {
                        unsaved: ["document.md"]
                    },
                    question: "Save changes to document.md?",
                    explanation: "If you don’t save, your changes are lost.",
                    action: "Save"
                },
                {
                    tag: "documents and a conversation",
                    values: {
                        unsaved: ["a.md", "b.md", "c.md"],
                        conversation: true
                    },
                    question: "Save changes to 3 documents?",
                    explanation: "a.md, b.md and c.md have unsaved changes. Conversations are cleared when you close.",
                    action: "Save all"
                },
                {
                    tag: "only a conversation",
                    values: {
                        conversation: true
                    },
                    question: "Close and clear conversations?",
                    explanation: "Your documents are saved. Messages and unsent notes will be cleared.",
                    action: "Close"
                },
                {
                    tag: "reload with a conversation",
                    values: {
                        closing: false,
                        conversation: true
                    },
                    question: "Reload document.md?",
                    explanation: "Messages and unsent notes will be cleared.",
                    action: "Reload"
                }
            ];
        }
        function test_words(data: var): void {
            const dialog = openDialog(data.values);
            compare(part(dialog, "leaveQuestion").text, data.question);
            compare(part(dialog, "leaveExplanation").text, data.explanation);
            compare(part(dialog, "leaveProceed").text, data.action);
            const saves = (data.values.unsaved ?? []).length > 0;
            compare(part(dialog, "leaveDontSave").visible, saves);
            compare(part(dialog, "leaveDiscard").visible, false);
            // Enter takes the main action.
            tryCompare(part(dialog, "leaveProceed"), "activeFocus", true);
            keyClick(Qt.Key_Return);
            tryCompare(acceptedSpy, "count", 1);
            compare(acceptedSpy.signalArguments[0][0], saves);
            tryCompare(dialog, "visible", false);
        }
        function test_dontSave(): void {
            const dialog = openDialog({
                unsaved: ["document.md"]
            });
            mouseClick(part(dialog, "leaveDontSave"));
            tryCompare(acceptedSpy, "count", 1);
            compare(acceptedSpy.signalArguments[0][0], false);
        }
        function test_enterKeepsChangesBeforeReload(): void {
            const dialog = openDialog({
                closing: false,
                unsaved: ["document.md"]
            });
            compare(part(dialog, "leaveProceed").visible, false);
            tryCompare(part(dialog, "leaveCancel"), "activeFocus", true);
            keyClick(Qt.Key_Return);
            tryCompare(dialog, "visible", false);
            compare(acceptedSpy.count, 0);
            dialog.open();
            tryCompare(dialog, "opened", true);
            mouseClick(part(dialog, "leaveDiscard"));
            tryCompare(acceptedSpy, "count", 1);
        }
        function test_escapeStays(): void {
            const dialog = openDialog({
                unsaved: ["document.md"]
            });
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(acceptedSpy.count, 0);
        }
    }
}
