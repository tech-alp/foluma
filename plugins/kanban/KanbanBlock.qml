pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Plan

PlanViewBlock {
    id: block
    property bool showColumnBorder: false
    property bool showProgress: false
    property real actionSpacing: 4
    property color columnSurface: host.codeBackground

    type: "kanban"
    title: qsTr("Kanban")
    view: Component {
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: kanban.implicitHeight
            KanbanView {
                id: kanban
                fitContents: true
                showColumnBorder: block.showColumnBorder
                showProgress: block.showProgress
                onColumnBorderChangedByUser: value => block.showColumnBorder = value
                onProgressChangedByUser: value => block.showProgress = value
                headingFont: block.host.subheadingFont
                actionSpacing: block.actionSpacing
                columnSurface: block.columnSurface
                outline: block.host.ruleColor
                objectName: "documentKanban"
                anchors.fill: parent
                sourceModel: block.host.sourceModel
                palette.window: block.host.codeBackground
                palette.windowText: block.host.foreground
                palette.base: block.host.codeBackground
                palette.text: block.host.foreground
                palette.button: block.host.codeBackground
                palette.buttonText: block.host.foreground
                palette.placeholderText: block.host.muted
                palette.highlight: block.host.selectionColor
                palette.highlightedText: block.host.selectedTextColor
                foreground: block.host.foreground
                accent: block.host.accent
                onSelectTask: taskId => block.host.selectTask(taskId)
            }
        }
    }
}
