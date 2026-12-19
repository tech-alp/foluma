pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Text as Rich
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root
    required property PlanListModel sourceModel
    property string taskId: ""
    property var currentTask: ({})
    function refreshTask(): void {
        currentTask = sourceModel ? sourceModel.task(taskId) : ({});
    }
    onTaskIdChanged: {
        refreshTask();
        if (details)
            details.contentY = 0;
    }
    onSourceModelChanged: refreshTask()
    Component.onCompleted: refreshTask()
    Connections {
        target: root.sourceModel
        function onSessionChanged(): void {
            root.refreshTask();
        }
        function onDraftsChanged(): void {
            root.refreshTask();
        }
    }
    signal linkRequested(url target)
    signal selectTask(string id)
    function chooseStatus(value: string): bool {
        return sourceModel.setStatus(taskId, value, sourceModel.revision);
    }
    SystemPalette {
        id: sourcePalette
    }
    spacing: 16

    ListView {
        id: taskList
        objectName: "taskList"
        Layout.preferredWidth: root.width < 850 ? 180 : 220
        Layout.fillHeight: true
        clip: true
        model: root.sourceModel
        activeFocusOnTab: true
        keyNavigationEnabled: false
        currentIndex: root.sourceModel.indexOfTask(root.taskId)
        onCurrentIndexChanged: if (currentIndex >= 0)
            positionViewAtIndex(currentIndex, ListView.Contain)
        Keys.onDownPressed: root.selectTask(root.sourceModel.idAt(Math.min(count - 1, currentIndex + 1)))
        Keys.onUpPressed: root.selectTask(root.sourceModel.idAt(Math.max(0, currentIndex - 1)))
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Görevler; ok tuşlarıyla seçin")
        delegate: TaskButton {
            id: taskButton
            required property string taskId
            required property string title
            required property string status
            objectName: "taskButton-" + taskId
            focusPolicy: Qt.NoFocus
            keyboardFocused: taskList.activeFocus && highlighted
            taskStatus: status
            width: ListView.view.width
            text: title
            highlighted: taskId === root.taskId
            onClicked: {
                root.selectTask(taskId);
                taskList.forceActiveFocus();
            }
            Accessible.name: title
        }
    }
    Flickable {
        id: details
        objectName: "detailsScroll"
        function reveal(item: Item, area: rect): void {
            const top = item.mapToItem(detailColumn, area.x, area.y).y - 8;
            const bottom = top + area.height + 16;
            let target = contentY;
            if (top < contentY)
                target = top;
            else if (bottom > contentY + height)
                target = bottom - height;
            contentY = Math.max(0, Math.min(target, Math.max(0, contentHeight - height)));
        }
        contentWidth: width
        contentHeight: detailColumn.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            id: detailBar
            policy: ScrollBar.AsNeeded
        }
        Layout.fillWidth: true
        Layout.fillHeight: true
        ColumnLayout {
            id: detailColumn
            width: details.width - detailBar.implicitWidth - 8
            spacing: 12
            Label {
                text: root.currentTask.title || qsTr("Bir görev seçin")
                textFormat: Text.PlainText
                font.pixelSize: 24
                font.bold: true
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            RowLayout {
                enabled: root.sourceModel.editable && root.taskId.length > 0
                ComboBox {
                    id: statusPicker
                    onActiveFocusChanged: if (activeFocus)
                        details.reveal(statusPicker, Qt.rect(0, 0, width, height))
                    model: [qsTr("○ Açık"), qsTr("◐ Yapılıyor"), qsTr("✓ Tamamlandı")]
                    currentIndex: ["todo", "doing", "done"].indexOf(root.currentTask.status)
                    onActivated: index => root.chooseStatus(["todo", "doing", "done"][index])
                    Accessible.name: qsTr("Görev durumu")
                }
                CheckBox {
                    id: reviewedCheck
                    onActiveFocusChanged: if (activeFocus)
                        details.reveal(reviewedCheck, Qt.rect(0, 0, width, height))
                    text: qsTr("İnceledim")
                    checked: root.currentTask.reviewed || false
                    onClicked: root.sourceModel.setReviewed(root.taskId, checked, root.sourceModel.revision)
                }
            }
            Rich.MarkdownView {
                id: description
                objectName: "descriptionPreview"
                Layout.fillWidth: true
                markdown: root.currentTask.description || ""
                color: sourcePalette.text
                linkColor: sourcePalette.highlight
                codeBackground: sourcePalette.alternateBase
                onLinkRequested: target => root.linkRequested(target)
                onEnsureVisibleRequested: area => details.reveal(description, area)
            }
            Label {
                visible: description.omittedImages
                text: qsTr("Görseller bu önizlemede yüklenmez.")
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }

            Label {
                text: qsTr("Not")
                font.bold: true
            }
            TextArea {
                id: noteEditor
                objectName: "noteEditor"
                onActiveFocusChanged: if (activeFocus)
                    details.reveal(noteEditor, cursorRectangle)
                onCursorRectangleChanged: if (activeFocus)
                    details.reveal(noteEditor, cursorRectangle)
                Layout.fillWidth: true
                Layout.minimumHeight: 100
                text: root.currentTask.draftNote || ""
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                enabled: root.sourceModel.editable && root.taskId.length > 0
                placeholderText: qsTr("Kararınızı veya bulgunuzu yazın…")
                onTextChanged: if (activeFocus)
                    root.sourceModel.setNoteDraft(root.taskId, text)
                Accessible.name: qsTr("Kullanıcı notu")
            }
            Button {
                id: applyNoteButton
                onActiveFocusChanged: if (activeFocus)
                    details.reveal(applyNoteButton, Qt.rect(0, 0, width, height))
                text: qsTr("Notu uygula")
                enabled: root.sourceModel.hasDrafts
                onClicked: root.sourceModel.applyNote(root.taskId, root.sourceModel.revision)
            }
        }
    }
}
