import QtQuick
import Foluma.Text as Rich
import QtQuick.Controls
import QtQuick.Layouts
import Foluma.Editor
import Foluma.Kanban
import Foluma.Plan

ColumnLayout {
    id: root
    property bool kanbanColumnBorder: false
    property bool kanbanProgress: false
    required property PlanListModel sourceModel
    property string selectedId: sourceModel.firstId()
    property int activeTab: 0
    readonly property int sourceTab: 3
    onSourceModelChanged: selectedId = sourceModel ? sourceModel.firstId() : ""
    signal linkRequested(url target)
    SystemPalette {
        id: sourcePalette
    }
    spacing: 12

    RowLayout {
        TabBar {
            id: tabs
            Layout.fillWidth: true
            currentIndex: root.activeTab
            onCurrentIndexChanged: root.activeTab = currentIndex
            TabButton {
                text: qsTr("Focus")
            }
            TabButton {
                text: qsTr("Kanban")
            }
            TabButton {
                text: qsTr("Plan map")
            }
            TabButton {
                text: qsTr("Source")
            }
        }
        Button {
            text: qsTr("Undo")
            enabled: root.sourceModel.canUndo && !root.sourceModel.hasDrafts
            onClicked: root.sourceModel.undo()
        }
        Button {
            text: qsTr("Redo")
            enabled: root.sourceModel.canRedo && !root.sourceModel.hasDrafts
            onClicked: root.sourceModel.redo()
        }
    }
    Label {
        visible: root.sourceModel.diagnostic.length > 0
        text: root.sourceModel.diagnostic
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }
    Label {
        visible: root.sourceModel.hasDrafts
        text: qsTr("A note draft is not applied yet. Save applies all drafts in one step.")
        textFormat: Text.PlainText
        Layout.fillWidth: true
    }
    StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        currentIndex: root.activeTab
        FocusView {
            objectName: "focusView"
            sourceModel: root.sourceModel
            taskId: root.selectedId
            onSelectTask: id => root.selectedId = id
            onLinkRequested: target => root.linkRequested(target)
        }
        KanbanView {
            showColumnBorder: root.kanbanColumnBorder
            showProgress: root.kanbanProgress
            onColumnBorderChangedByUser: value => root.kanbanColumnBorder = value
            onProgressChangedByUser: value => root.kanbanProgress = value
            objectName: "kanbanView"
            sourceModel: root.sourceModel
            onSelectTask: id => {
                root.selectedId = id;
                root.activeTab = 0;
            }
        }
        Rectangle {
            id: mapPage
            readonly property ViewTheme theme: ViewTheme {}
            color: theme.surfaceCanvas
            radius: theme.radius
            Flickable {
                id: mapPageScroll
                anchors.fill: parent
                contentHeight: map.height + 32
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                PlanNextView {
                    id: map
                    objectName: "planViewMap"
                    x: 16
                    y: 16
                    width: mapPageScroll.width - 32
                    sourceModel: root.sourceModel
                    mapTheme: mapPage.theme
                    Component.onCompleted: selectedId = root.selectedId
                    // Clearing the map shows its suggestions; the other tabs keep their task.
                    onSelectedIdChanged: if (selectedId)
                        root.selectedId = selectedId
                    onSelectTask: id => {
                        root.selectedId = id;
                        root.activeTab = 0;
                    }
                    onLinkRequested: target => root.linkRequested(target)
                    Connections {
                        target: root
                        function onSelectedIdChanged(): void {
                            map.selectedId = root.selectedId;
                        }
                    }
                }
            }
        }
        Flickable {
            id: sourceScroll
            objectName: "sourceScroll"
            implicitWidth: 0
            contentWidth: width
            contentHeight: sourceText.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                id: sourceBar
                policy: ScrollBar.AsNeeded
            }
            function reveal(area: rect): void {
                let target = contentY;
                if (area.y - 8 < contentY)
                    target = area.y - 8;
                else if (area.y + area.height + 8 > contentY + height)
                    target = area.y + area.height + 8 - height;
                contentY = Math.max(0, Math.min(target, Math.max(0, contentHeight - height)));
            }
            Rich.HighlightedSource {
                id: sourceText
                objectName: "sourceText"
                width: sourceScroll.width - sourceBar.implicitWidth - 8
                onEnsureVisibleRequested: area => sourceScroll.reveal(area)
                source: root.sourceModel.source
                color: sourcePalette.text
                dark: sourcePalette.window.hslLightness < 0.5
            }
        }
    }
}
