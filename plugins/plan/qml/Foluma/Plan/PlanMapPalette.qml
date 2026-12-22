import QtQuick

QtObject {
    property string fontFamily: Qt.platform.os === "osx" ? "Helvetica Neue" : Qt.application.font.family
    property int radius: 16
    // Defaults for a light host; a themed host sets every role.
    property color surfaceCanvas: "#f7f9fc"
    property color surfaceContainer: "#ffffff"
    property color surfaceRaised: "#eef3fa"
    property color outlineSubtle: "#dfe5ee"
    property color contentPrimary: "#1e2c45"
    property color contentSecondary: "#5f6e85"
    property color actionPrimary: "#0866ff"
    // Text and marks on actionPrimary and statusSuccess.
    property color actionForeground: "#ffffff"
    property color actionContent: "#005be8"
    property color actionContainer: "#eaf2ff"
    property color statusSuccess: "#218b59"
    property color statusSuccessContent: "#176b43"
    property color statusSuccessContainer: "#e2f3ea"
    property color statusWarning: "#a65c00"
    property color statusWarningContainer: "#fff0d5"
    property color connector: "#9ca9bd"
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
