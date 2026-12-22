import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts

Controls.Button {
    id: root
    required property var node
    required property PlanMapPalette mapTheme
    property bool selected: false
    property bool editable: true
    signal statusRequested(string status)
    signal navigate(int direction)
    objectName: "map-task-" + node.id
    width: 284
    height: 126
    padding: 14
    hoverEnabled: true
    font.family: mapTheme.fontFamily
    font.weight: Font.Normal
    Accessible.name: node.title + ", " + mapTheme.statusLabel(node.status)
    Accessible.description: node.description
    Accessible.selected: selected
    readonly property string iconName: {
        const title = node.title.toLocaleLowerCase();
        if (title.includes("klavye"))
            return "keyboard";
        if (title.includes("sürük"))
            return "drag";
        if (title.includes("test"))
            return "tests";
        if (title.includes("teslim") || title.includes("handoff"))
            return "handoff";
        return title.includes("kart") ? "card" : "document";
    }
    Keys.onUpPressed: navigate(0)
    Keys.onRightPressed: navigate(1)
    Keys.onDownPressed: navigate(2)
    Keys.onLeftPressed: navigate(3)
    background: Item {
        Rectangle {
            x: -1
            y: 2
            width: parent.width + 2
            height: parent.height + 1
            radius: root.mapTheme.radius + 1
            color: "#0b1e2c45"
        }
        Rectangle {
            x: 0
            y: 1
            width: parent.width
            height: parent.height
            radius: root.mapTheme.radius
            color: "#101e2c45"
        }
        Rectangle {
            anchors.fill: parent
            radius: root.mapTheme.radius
            color: root.mapTheme.surfaceContainer
            border.width: root.selected ? 2 : 1
            border.color: root.selected ? root.mapTheme.actionPrimary : root.mapTheme.outlineSubtle
        }
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -4
        visible: root.visualFocus
        radius: root.mapTheme.radius + 3
        color: "transparent"
        border.color: root.mapTheme.contentSecondary
        border.width: 1
        Accessible.ignored: true
    }
    contentItem: RowLayout {
        spacing: 32
        ColumnLayout {
            Layout.preferredWidth: 28
            Layout.alignment: Qt.AlignTop
            spacing: 14
            Rectangle {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                radius: 14
                color: root.mapTheme.surfaceRaised
                Text {
                    anchors.centerIn: parent
                    text: root.node.number
                    color: root.mapTheme.contentPrimary
                    font.pixelSize: 13
                    Accessible.ignored: true
                }
            }
            PlanMapIcon {
                name: root.iconName
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                color: root.mapTheme.contentSecondary
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6
            Text {
                objectName: "map-title-" + root.node.id
                Layout.fillWidth: true
                Layout.rightMargin: 12
                text: root.node.title
                textFormat: Text.PlainText
                color: root.mapTheme.contentPrimary
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Accessible.ignored: true
            }
            RowLayout {
                spacing: 6
                Rectangle {
                    implicitWidth: badge.implicitWidth + 14
                    implicitHeight: 26
                    radius: 13
                    color: root.mapTheme.statusContainer(root.node.status)
                    Text {
                        id: badge
                        anchors.centerIn: parent
                        text: (root.node.status === "done" ? "✓  " : root.node.status === "doing" ? "◔  " : "◷  ") + root.mapTheme.statusLabel(root.node.status)
                        color: root.mapTheme.statusColor(root.node.status)
                        font.family: root.mapTheme.fontFamily
                        font.pixelSize: 13
                        font.weight: Font.Normal
                        Accessible.ignored: true
                    }
                }
                Rectangle {
                    visible: root.node.blocked > 0
                    implicitWidth: warning.implicitWidth + 10
                    implicitHeight: 21
                    radius: 6
                    color: root.mapTheme.statusWarningContainer
                    Text {
                        id: warning
                        anchors.centerIn: parent
                        text: qsTr("▲ %1 adım bekliyor").arg(root.node.blocked)
                        color: root.mapTheme.statusWarning
                        font.family: root.mapTheme.fontFamily
                        font.pixelSize: 11
                        font.weight: Font.Normal
                        Accessible.ignored: true
                    }
                }
            }
            Rectangle {
                visible: root.node.status === "doing"
                implicitWidth: nowLabel.implicitWidth + 12
                implicitHeight: 20
                radius: 5
                color: root.mapTheme.actionContainer
                Text {
                    id: nowLabel
                    anchors.centerIn: parent
                    text: qsTr("Şimdi burada")
                    color: root.mapTheme.actionContent
                    font.family: root.mapTheme.fontFamily
                    font.pixelSize: 11
                    Accessible.ignored: true
                }
            }
            Text {
                objectName: "map-description-" + root.node.id
                Layout.fillWidth: true
                Layout.fillHeight: true
                text: root.node.description
                textFormat: Text.PlainText
                color: root.mapTheme.contentSecondary
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 14
                font.weight: Font.Normal
                wrapMode: Text.Wrap
                maximumLineCount: root.node.status === "doing" ? 1 : 2
                elide: Text.ElideRight
                Accessible.ignored: true
            }
        }
    }
    Controls.ToolButton {
        id: more
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8
        width: 24
        height: 28
        padding: 5
        Accessible.name: qsTr("%1 işlemleri").arg(root.node.title)
        contentItem: PlanMapIcon {
            name: "more"
            color: root.mapTheme.contentSecondary
        }
        background: Rectangle {
            color: more.hovered ? root.mapTheme.surfaceRaised : "transparent"
            radius: 5
            border.color: more.visualFocus ? root.mapTheme.actionPrimary : "transparent"
        }
        onClicked: menu.open()
        Controls.Menu {
            id: menu
            y: more.height
            Controls.MenuItem {
                text: qsTr("Ayrıntıları göster")
                onTriggered: root.clicked()
            }
            Controls.MenuSeparator {}
            Controls.MenuItem {
                text: qsTr("Bekliyor")
                enabled: root.editable
                onTriggered: root.statusRequested("todo")
            }
            Controls.MenuItem {
                text: qsTr("Yapılıyor")
                enabled: root.editable
                onTriggered: root.statusRequested("doing")
            }
            Controls.MenuItem {
                text: qsTr("Tamamlandı")
                enabled: root.editable
                onTriggered: root.statusRequested("done")
            }
        }
    }
}
