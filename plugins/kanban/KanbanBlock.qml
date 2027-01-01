pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Plan
import Foluma.Editor

PlanViewBlock {
    id: block
    property var commentTask: null
    property var commentCounts: ({})
    property bool showColumnBorder: false
    property bool showProgress: false
    property real actionSpacing: 4

    readonly property ViewTheme theme: host.viewTheme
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
                visualExport: block.host.visualExport
                commentTask: block.commentTask
                commentCounts: block.commentCounts
                theme: block.theme
                showColumnBorder: block.showColumnBorder
                showProgress: block.showProgress
                onColumnBorderChangedByUser: value => block.showColumnBorder = value
                onProgressChangedByUser: value => block.showProgress = value
                headingFont: block.host.subheadingFont
                actionSpacing: block.actionSpacing
                radius: block.theme.radius
                radiusSmall: block.theme.radiusSmall
                columnSurface: block.theme.surfaceCanvas
                font.family: block.theme.fontFamily
                outline: block.theme.outlineSubtle
                objectName: "documentKanban"
                anchors.fill: parent
                sourceModel: block.host.sourceModel
                palette.window: block.theme.surfaceContainer
                palette.windowText: block.theme.contentPrimary
                palette.base: block.theme.surfaceContainer
                palette.text: block.theme.contentPrimary
                palette.button: block.theme.surfaceContainer
                palette.alternateBase: block.theme.surfaceRaised
                palette.buttonText: block.theme.contentPrimary
                palette.placeholderText: block.theme.contentSecondary
                foreground: block.theme.contentPrimary
                accent: block.theme.actionPrimary
                onSelectTask: taskId => block.host.selectTask(taskId)
            }
        }
    }
}
