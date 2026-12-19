import QtQuick

QtObject {
    property string fontFamily: Qt.platform.os === "osx" ? "Helvetica Neue" : Qt.application.font.family
    property int radius: 16
    readonly property color surfaceCanvas: "#f7f9fc"
    readonly property color surfaceContainer: "#ffffff"
    readonly property color surfaceRaised: "#eef3fa"
    readonly property color outlineSubtle: "#dfe5ee"
    readonly property color contentPrimary: "#1e2c45"
    readonly property color contentSecondary: "#5f6e85"
    readonly property color actionPrimary: "#0866ff"
    readonly property color actionContent: "#005be8"
    readonly property color actionContainer: "#eaf2ff"
    readonly property color statusSuccess: "#218b59"
    readonly property color statusSuccessContent: "#176b43"
    readonly property color statusSuccessContainer: "#e2f3ea"
    readonly property color statusWarning: "#a65c00"
    readonly property color statusWarningContainer: "#fff0d5"
    readonly property color connector: "#9ca9bd"
    function statusLabel(status: string): string {
        return status === "done" ? qsTr("Tamamlandı") : status === "doing" ? qsTr("Yapılıyor") : qsTr("Bekliyor");
    }
    function statusColor(status: string): color {
        return status === "done" ? statusSuccessContent : status === "doing" ? actionContent : contentSecondary;
    }
    function statusContainer(status: string): color {
        return status === "done" ? statusSuccessContainer : status === "doing" ? actionContainer : surfaceRaised;
    }
}
