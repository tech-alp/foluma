import QtQuick
import Foluma.Editor

// How a task status looks and reads.
QtObject {
    required property ViewTheme theme
    required property string status
    readonly property string label: status === "done" ? qsTr("Tamamlandı") : status === "doing" ? qsTr("Yapılıyor") : qsTr("Bekliyor")
    readonly property color content: status === "done" ? theme.statusSuccessContent : status === "doing" ? theme.actionContent : theme.contentSecondary
    readonly property color container: status === "done" ? theme.statusSuccessContainer : status === "doing" ? theme.actionContainer : theme.surfaceRaised
}
