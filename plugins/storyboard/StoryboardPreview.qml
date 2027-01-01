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
    property string playbackError: ""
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
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        ViewIconButton {
            theme: preview.theme
            symbol: player.playbackState === MediaPlayer.PlayingState ? "pause-fill" : "play-fill"
            hint: player.playbackState === MediaPlayer.PlayingState ? qsTr("Pause preview") : qsTr("Play preview")
            objectName: "storyPlay"
            enabled: preview.storyboard.previewCurrent && preview.playbackError.length === 0
            onClicked: player.playbackState === MediaPlayer.PlayingState ? player.pause() : player.play()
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
