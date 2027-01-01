pragma ComponentBehavior: Bound
import QtQuick
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import QtMultimedia
import Foluma.Editor

ColumnLayout {
    id: preview

    required property StoryboardModel storyboard
    required property ViewTheme theme
    signal renderRequested
    property string playbackError: ""
    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState
    readonly property bool hasVideo: storyboard.preview.toString() !== ""
    readonly property int frame: Math.min(Math.max(storyboard.frames - 1, 0), Math.round(player.position * storyboard.fps / 1000))
    objectName: "storyPreview"
    spacing: 6

    MediaPlayer {
        id: player
        source: preview.storyboard.preview
        videoOutput: playerSurface
        onSourceChanged: preview.playbackError = ""
        onErrorOccurred: (error, errorString) => preview.playbackError = errorString
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(120, Math.min(315, width * 9 / 16))
        color: preview.theme.dark ? preview.theme.surfaceContainer : preview.theme.contentPrimary
        radius: preview.theme.radiusSmall
        clip: true

        Image {
            id: poster
            anchors.fill: parent
            visible: status === Image.Ready && (!preview.hasVideo || playerSurface.videoSink.videoSize.width === 0)
            source: preview.storyboard.poster
            sourceSize.width: 960
            sourceSize.height: 540
            fillMode: Image.PreserveAspectFit
            asynchronous: true
        }
        VideoOutput {
            id: playerSurface
            anchors.fill: parent
            visible: preview.hasVideo
            fillMode: VideoOutput.PreserveAspectFit
        }
        Text {
            anchors.centerIn: parent
            width: parent.width - 32
            visible: (!preview.hasVideo && !poster.visible) || preview.playbackError.length > 0
            text: preview.playbackError || qsTr("Render a preview to see your film here")
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: preview.theme.dark ? preview.theme.contentSecondary : preview.theme.surfaceCanvas
            font.family: preview.theme.fontFamily
            font.pixelSize: 14
        }
        Rectangle {
            visible: !preview.storyboard.previewCurrent && preview.playbackError.length === 0
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 12
            width: Math.min(parent.width - 24, renderPrompt.implicitWidth + 24)
            height: renderPrompt.implicitHeight + 16
            radius: preview.theme.radius
            color: preview.theme.surfaceCanvas
            border.color: preview.theme.outlineSubtle
            RowLayout {
                id: renderPrompt
                anchors.fill: parent
                anchors.margins: 8
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    text: preview.storyboard.busy ? qsTr("Rendering video…") : preview.hasVideo ? qsTr("Changes need a new preview") : qsTr("Render to play your film")
                    font.family: preview.theme.fontFamily
                    color: preview.theme.contentPrimary
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }
                ViewButton {
                    theme: preview.theme
                    role: ViewButton.Primary
                    text: preview.hasVideo ? qsTr("Update preview") : qsTr("Render preview")
                    objectName: "storyRenderPoster"
                    visible: !preview.storyboard.busy
                    enabled: preview.storyboard.canRender
                    onClicked: preview.renderRequested()
                }
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        ViewButton {
            theme: preview.theme
            text: preview.playing ? qsTr("Pause") : qsTr("Play")
            role: ViewButton.Normal
            Accessible.description: enabled ? qsTr("Play the rendered preview") : qsTr("Render the current video before playing")
            objectName: "storyPlay"
            enabled: preview.storyboard.previewCurrent && preview.playbackError.length === 0
            onClicked: preview.playing ? player.pause() : player.play()
        }
        Text {
            text: qsTr("%1 / %2").arg(preview.frame + (preview.hasVideo ? 1 : 0)).arg(preview.storyboard.frames)
            color: preview.theme.contentBody
            font.family: preview.theme.codeFamily
            font.pixelSize: 11
        }
        SK.Slider {
            id: seek
            Layout.fillWidth: true
            objectName: "storySeek"
            from: 0
            to: Math.max(1, player.duration)
            value: player.position
            enabled: preview.storyboard.previewCurrent && player.seekable
            Accessible.name: qsTr("Seek preview")
            onMoved: player.position = Math.round(value)
        }
        Text {
            visible: preview.hasVideo && !preview.storyboard.previewCurrent
            text: qsTr("Outdated preview")
            color: preview.theme.statusWarning
            font.family: preview.theme.fontFamily
            font.pixelSize: 12
        }
    }
    Connections {
        target: preview.storyboard
        function onRenderChanged(): void {
            if (!preview.storyboard.previewCurrent)
                player.pause();
        }
    }
}
