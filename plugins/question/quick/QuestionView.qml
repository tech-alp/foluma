pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Foluma.Editor
import Foluma.Text as Rich

// A question of the document: cards to pick from and a note. A sent answer folds to one line.
// Nothing goes to the agent from here; the host sends all answers together.
Item {
    id: root
    required property DocumentView host
    required property QuestionModel questions
    // Set by the document block that shows this view.
    property DocumentBlock block: null
    readonly property ViewTheme theme: host.viewTheme
    readonly property var question: questions.read(block?.markdown ?? "")
    readonly property var options: question.options ?? []
    readonly property int choice: question.choice ?? -1
    readonly property bool folded: question.answered ?? false
    readonly property bool editable: host.blocks.editable
    // Cards need pictures to compare and room to stand side by side.
    readonly property bool cards: width >= 560 && options.some(option => option.image)
    readonly property real firstLineCenter: folded ? 24 : 32
    // The document commits this one when it saves, as it does with the text of a block.
    readonly property Item editor: folded ? null : note
    signal linkRequested(url target)

    function pick(index: int): void {
        if (editable && index >= 0 && index < options.length)
            questions.answer(block.blockId, index, note.text, false);
    }
    function enlarge(index: int): void {
        const shown = [];
        options.forEach((option, at) => {
            const picture = option.image ? host.resolveImage(option.image) : "";
            if (!String(picture))
                return;
            shown.push({
                index: at,
                name: option.name,
                text: option.text,
                picture: picture,
                size: host.imageSize(picture)
            });
        });
        stage.setSource("QuestionStage.qml", {
            theme: theme,
            title: question.title,
            options: shown,
            current: Math.max(0, shown.findIndex(option => option.index === index)),
            choice: choice,
            editable: editable
        });
    }
    function focusOption(index: int): void {
        const count = options.length;
        const next = (index + count) % count;
        cardsOf.itemAt(next).forceActiveFocus(Qt.TabFocusReason);
        pick(next);
    }

    objectName: "question_" + (question.id ?? "")
    height: folded ? summary.height : body.height + 40
    Accessible.role: Accessible.Grouping
    Accessible.name: question.title ?? ""

    Rectangle {
        anchors.fill: parent
        radius: root.theme.radius
        color: root.theme.surfaceContainer
    }
    RowLayout {
        id: summary
        visible: root.folded
        x: 16
        width: parent.width - 24
        height: Math.max(48, summaryText.implicitHeight + 20)
        spacing: 12
        Rectangle {
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            radius: 10
            color: root.theme.statusSuccess
            Text {
                anchors.centerIn: parent
                text: "✓"
                font.pixelSize: 13
                font.weight: Font.Bold
                color: root.theme.actionForeground
                Accessible.ignored: true
            }
        }
        Flow {
            id: summaryText
            Layout.fillWidth: true
            spacing: 8
            Text {
                width: Math.min(implicitWidth, summaryText.width)
                text: root.question.title ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.family: root.theme.fontFamily
                font.pixelSize: 15
                color: root.theme.contentBody
            }
            Text {
                objectName: "questionSummary"
                width: Math.min(implicitWidth, summaryText.width)
                text: [root.options[root.choice]?.name, root.question.note].filter(part => part).join(". ")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                font.family: root.theme.fontFamily
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: root.theme.contentPrimary
            }
        }
        ViewButton {
            objectName: "questionChange"
            theme: root.theme
            role: ViewButton.Quiet
            enabled: root.editable
            text: qsTr("Change")
            onClicked: root.questions.answer(root.block.blockId, root.choice, root.question.note, false)
        }
    }
    Column {
        id: body
        visible: !root.folded
        x: 20
        y: 20
        width: parent.width - 40
        Text {
            width: parent.width
            bottomPadding: 4
            text: root.question.title ?? ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font: root.host.subheadingFont
            color: root.theme.contentPrimary
            Accessible.role: Accessible.Heading
        }
        Rich.MarkdownView {
            visible: !!root.question.text
            width: parent.width
            height: visible ? implicitHeight : 0
            markdown: root.question.text ?? ""
            font: root.host.bodyFont
            color: root.theme.contentBody
            linkColor: root.theme.actionPrimary
            codeBackground: root.theme.surfaceRaised
            monospaceFamily: root.theme.codeFamily
            dark: root.theme.dark
            syntaxPalette: root.theme.syntaxPalette
            onLinkRequested: target => root.linkRequested(target)
        }
        Item {
            width: 1
            height: 16
        }
        GridLayout {
            width: parent.width
            // Four cards make two rows of two instead of three and one.
            columns: !root.cards ? 1 : root.options.length === 4 ? 2 : Math.min(3, root.options.length)
            columnSpacing: 12
            rowSpacing: root.cards ? 12 : 8
            uniformCellWidths: true
            Repeater {
                id: cardsOf
                // The number of options, so a card keeps the focus when the answer changes.
                model: root.options.length
                delegate: QuestionOption {
                    required property int index
                    readonly property var option: root.options[index] ?? ({})
                    objectName: "questionOption_" + root.question.id + "_" + index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    theme: root.theme
                    row: !root.cards
                    name: option.name ?? ""
                    detail: option.text ?? ""
                    picture: option.image ? root.host.resolveImage(option.image) : ""
                    pictureSize: option.image ? root.host.imageSize(picture) : Qt.size(0, 0)
                    suggested: root.question.suggested === index
                    checked: root.choice === index
                    enabled: root.editable
                    // One Tab stop, as in any group of radio buttons.
                    focusPolicy: index === Math.max(0, root.choice) ? Qt.StrongFocus : Qt.ClickFocus
                    onClicked: root.pick(index)
                    onEnlargeRequested: root.enlarge(index)
                    Keys.onPressed: event => {
                        const digit = event.key - Qt.Key_1;
                        if (event.modifiers & ~Qt.KeypadModifier)
                            return;
                        if (event.key === Qt.Key_Left || event.key === Qt.Key_Up)
                            root.focusOption(index - 1);
                        else if (event.key === Qt.Key_Right || event.key === Qt.Key_Down)
                            root.focusOption(index + 1);
                        else if (digit >= 0 && digit < Math.min(9, root.options.length))
                            root.focusOption(digit);
                        else
                            return;
                        event.accepted = true;
                    }
                }
            }
        }
        Item {
            width: 1
            height: 12
        }
        Rectangle {
            width: parent.width
            height: note.implicitHeight
            radius: root.theme.radiusSmall
            color: root.theme.surfaceCanvas
            border.width: note.activeFocus ? 2 : 1
            border.color: note.activeFocus ? root.theme.actionPrimary : root.theme.outlineSubtle
            TextEdit {
                id: note
                objectName: "questionNote_" + (root.question.id ?? "")
                // Typing is unsaved while the text differs from this.
                property string base
                // Tells the host that its tools for text do not apply here.
                readonly property bool plainField: true
                function commit(): bool {
                    if (text.trim() === base.trim())
                        return true;
                    return root.questions.answer(root.block.blockId, root.choice, text, false);
                }
                function load(): void {
                    const saved = root.question.note ?? "";
                    if (activeFocus && text !== base && text.trim() !== saved)
                        return;
                    if (text.trim() !== saved)
                        text = saved;
                    base = text;
                }
                width: parent.width
                padding: 12
                topPadding: 10
                bottomPadding: 10
                readOnly: !root.editable
                activeFocusOnTab: true
                selectByMouse: true
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                font.family: root.theme.fontFamily
                font.pixelSize: 14
                color: root.theme.contentPrimary
                selectionColor: root.host.selectionColor
                selectedTextColor: root.host.selectedTextColor
                Accessible.name: placeholder.text
                onActiveFocusChanged: {
                    if (activeFocus)
                        root.host.activeBlockId = root.block.blockId;
                    else
                        commit();
                }
                onCursorRectangleChanged: if (activeFocus)
                    root.host.showCaret(note)
                Keys.onEscapePressed: {
                    commit();
                    root.host.takeFocus();
                }
                Component.onCompleted: load()
                Connections {
                    target: root
                    function onQuestionChanged(): void {
                        note.load();
                    }
                }
                Text {
                    id: placeholder
                    x: 12
                    y: 10
                    visible: !note.text && !note.inputMethodComposing
                    text: qsTr("Add a note, or suggest something else")
                    font: note.font
                    color: root.theme.contentSecondary
                    Accessible.ignored: true
                }
            }
        }
    }
    Loader {
        id: stage
        onLoaded: item.open()
        Connections {
            target: stage.item
            function onPicked(index: int): void {
                root.pick(index);
            }
            function onClosed(): void {
                const option = cardsOf.itemAt(stage.item.option.index);
                stage.source = "";
                option?.forceActiveFocus(Qt.PopupFocusReason);
            }
        }
    }
}
