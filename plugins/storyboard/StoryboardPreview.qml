pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Basic
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import QtMultimedia
import Foluma.Editor

ColumnLayout {
    id: preview

    required property StoryboardModel storyboard
    required property ViewTheme theme
    signal renderRequested
    property int viewportHeight: 0
    property bool fillPreview: false
    function seekFrame(target: int): void {
        if (!storyboard.previewCurrent || !player.seekable)
            return;
        player.pause();
        player.position = Math.max(0, Math.min(player.duration, Math.round(target * 1000 / Math.max(1, storyboard.fps))));
    }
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
        Layout.preferredHeight: preview.viewportHeight > 0 ? preview.viewportHeight : Math.max(120, Math.min(315, width * 9 / 16))
        color: preview.theme.mediaMatte
        radius: preview.theme.radiusSmall
        objectName: "storyPreviewViewport"
        clip: true

        Image {
            id: poster
            anchors.fill: parent
            visible: status === Image.Ready && (!preview.hasVideo || playerSurface.videoSink.videoSize.width === 0)
            source: preview.storyboard.poster
            sourceSize.width: 960
            sourceSize.height: 540
            fillMode: preview.fillPreview ? Image.PreserveAspectCrop : Image.PreserveAspectFit
            asynchronous: true
        }
        VideoOutput {
            id: playerSurface
            anchors.fill: parent
            visible: preview.hasVideo
            fillMode: preview.fillPreview ? VideoOutput.PreserveAspectCrop : VideoOutput.PreserveAspectFit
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
            anchors.right: parent.right
            anchors.rightMargin: 12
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
                StoryboardAccentButton {
                    theme: preview.theme
                    symbol: "play-fill"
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
        Layout.preferredHeight: 36
        spacing: 9

        ViewIconButton {
            theme: preview.theme
            size: 30
            symbol: "caret-left"
            hint: qsTr("Previous frame")
            enabled: preview.storyboard.previewCurrent && player.seekable && preview.frame > 0
            onClicked: preview.seekFrame(preview.frame - 1)
        }
        ViewIconButton {
            theme: preview.theme
            size: 32
            iconSize: 20
            symbol: preview.playing ? "pause-fill" : "play-fill"
            hint: enabled ? (preview.playing ? qsTr("Pause preview") : qsTr("Play preview")) : qsTr("Render a preview first")
            objectName: "storyPlay"
            enabled: preview.storyboard.previewCurrent && preview.playbackError.length === 0
            onClicked: preview.playing ? player.pause() : player.play()
        }
        ViewIconButton {
            theme: preview.theme
            size: 30
            symbol: "caret-right"
            hint: qsTr("Next frame")
            enabled: preview.storyboard.previewCurrent && player.seekable && preview.frame + 1 < preview.storyboard.frames
            onClicked: preview.seekFrame(preview.frame + 1)
        }
        Rectangle {
            implicitWidth: 60
            implicitHeight: 28
            radius: preview.theme.radiusExtraSmall
            border.color: preview.theme.outlineSubtle
            color: preview.theme.surfaceContainer
            Text {
                anchors.centerIn: parent
                text: String(preview.frame).padStart(5, "0")
                color: preview.theme.contentPrimary
                font.family: preview.theme.codeFamily
                font.pixelSize: 12
            }
        }
        Basic.Slider {
            id: seek
            Layout.fillWidth: true
            Layout.minimumWidth: 70
            Layout.preferredHeight: 30
            objectName: "storySeek"
            from: 0
            to: Math.max(1, player.duration)
            value: player.position
            enabled: preview.storyboard.previewCurrent && player.seekable
            Accessible.name: qsTr("Seek preview")
            onMoved: player.position = Math.round(value)
            background: Rectangle {
                x: seek.leftPadding
                y: seek.topPadding + (seek.availableHeight - height) / 2
                width: seek.availableWidth
                height: 4
                radius: 2
                color: preview.theme.surfaceRaised
                Rectangle {
                    width: seek.visualPosition * parent.width
                    height: parent.height
                    radius: 2
                    color: preview.theme.actionPrimary
                    opacity: seek.enabled ? 1 : 0.4
                }
            }
            handle: Rectangle {
                x: seek.leftPadding + seek.visualPosition * (seek.availableWidth - width)
                y: seek.topPadding + (seek.availableHeight - height) / 2
                width: 15
                height: 15
                radius: 8
                color: preview.theme.surfaceCanvas
                border.width: seek.visualFocus ? 2 : 1
                border.color: seek.enabled ? preview.theme.actionPrimary : preview.theme.outlineSubtle
            }
        }
        Text {
            text: String(preview.storyboard.frames).padStart(5, "0")
            color: preview.theme.contentSecondary
            font.family: preview.theme.codeFamily
            font.pixelSize: 12
        }
        ViewIconButton {
            theme: preview.theme
            symbol: "arrows-out-simple"
            hint: preview.fillPreview ? qsTr("Fit entire video") : qsTr("Fill preview (crop display only)")
            objectName: "storyPreviewFit"
            onClicked: preview.fillPreview = !preview.fillPreview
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
