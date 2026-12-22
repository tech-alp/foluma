import QtQuick
import Foluma.Text as Rich
import QtQuick.Controls
import QtQuick.Layouts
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
    spacing: root.activeTab === 2 ? 0 : 12

    RowLayout {
        visible: root.activeTab !== 2
        TabBar {
            id: tabs
            Layout.fillWidth: true
            currentIndex: root.activeTab
            onCurrentIndexChanged: root.activeTab = currentIndex
            TabButton {
                text: qsTr("Odak")
            }
            TabButton {
                text: qsTr("Kanban")
            }
            TabButton {
                text: qsTr("Plan Haritası")
            }
            TabButton {
                text: qsTr("Kaynak")
            }
        }
        Button {
            text: qsTr("Geri al")
            enabled: root.sourceModel.canUndo && !root.sourceModel.hasDrafts
            onClicked: root.sourceModel.undo()
        }
        Button {
            text: qsTr("Yinele")
            enabled: root.sourceModel.canRedo && !root.sourceModel.hasDrafts
            onClicked: root.sourceModel.redo()
        }
    }
    PlanMapNavigation {
        Layout.fillWidth: true
        visible: root.activeTab === 2
        sourceModel: root.sourceModel
        onTabRequested: index => root.activeTab = index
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
        text: qsTr("Uygulanmamış not taslağı var. Kaydet, taslakları tek işlemde uygular.")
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
        PlanMapView {
            sourceModel: root.sourceModel
            selectedId: root.selectedId
            onSelectTask: id => root.selectedId = id
            onLinkRequested: target => root.linkRequested(target)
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
