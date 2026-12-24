pragma ComponentBehavior: Bound
import QtQuick

// The surface of a menu or a small window that a view opens over the page. The host draws it through ViewTheme.card.
Item {
    id: root
    required property ViewTheme theme
    Loader {
        anchors.fill: parent
        sourceComponent: root.theme.card ?? plain
    }
    Component {
        id: plain
        Rectangle {
            color: root.theme.surfaceContainer
            border.color: root.theme.outlineSubtle
            radius: root.theme.radius
        }
    }
}
