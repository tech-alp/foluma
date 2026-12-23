import QtQuick
import QtQuick.Controls.Basic as Controls

// A bar along the edge of a table that adds a row or a column there.
Controls.AbstractButton {
    id: root
    required property DocumentView view
    // The caret stays in its cell until the new one opens.
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    Accessible.name: text
    background: Rectangle {
        radius: root.view.viewTheme.radiusSmall
        color: root.hovered ? root.view.viewTheme.surfaceRaised : root.view.viewTheme.surfaceContainer
        Rectangle {
            anchors.centerIn: parent
            width: 10
            height: 1.5
            color: root.view.accent
        }
        Rectangle {
            anchors.centerIn: parent
            width: 1.5
            height: 10
            color: root.view.accent
        }
    }
}
