pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor
import Foluma.Text as Rich

// The map of a flow, its player, and what the current step takes and gives.
Column {
    id: root
    required property DocumentSession session
    property FlowPalette colors: FlowPalette {}
    property bool reducedMotion: false
    property bool dark: false
    property var syntaxPalette: ({})
    property color codeBackground: "#e7e8ee"
    property font textFont
    property string codeFamily
    // Id of the step shown; the host can keep it while the view is away.
    property string currentId

    readonly property var steps: model.steps
    readonly property int current: Math.max(0, steps.findIndex(step => step.id === currentId))
    readonly property var step: steps[current] ?? null
    // Indices of the steps that lead to the current one.
    property var trail: []
    property bool playing: false
    readonly property bool hasSamples: steps.some(step => step.inputs.length || step.output.length)
    signal linkRequested(url target)

    // The way playback takes to a step; empty when it does not come there.
    function trailTo(index: int): var {
        const found = [];
        for (let at = 0; at !== undefined && !found.includes(at); at = steps[at]?.links[0]?.to) {
            if (at === index)
                return found;
            found.push(at);
        }
        return [];
    }
    // The next step of playback, or -1 at the end and where the flow returns to a step that ran.
    function following(): int {
        const to = step?.links[0]?.to ?? -1;
        return to === current || trail.includes(to) ? -1 : to;
    }
    function pick(index: int): void {
        stop();
        currentId = steps[index].id;
        trail = trailTo(index);
    }
    function stop(): void {
        playing = false;
        wait.stop();
        travel.stop();
        map.progress = -1;
    }
    function play(): void {
        if (following() < 0)
            pick(0);
        playing = true;
        wait.interval = 700;
        wait.start();
    }
    function send(): void {
        if (reducedMotion)
            land();
        else
            travel.start();
    }
    function land(): void {
        const to = following();
        map.progress = -1;
        if (to < 0) {
            stop();
            return;
        }
        trail = [...trail, current];
        currentId = steps[to].id;
        if (following() < 0) {
            stop();
            return;
        }
        wait.interval = 1600;
        wait.start();
    }

    spacing: 0
    // An edit can remove or reorder steps, so playback cannot go on.
    onStepsChanged: {
        stop();
        trail = trailTo(current);
    }
    FlowMapModel {
        id: model
        session: root.session
    }
    Timer {
        id: wait
        onTriggered: root.send()
    }
    NumberAnimation {
        id: travel
        target: map
        property: "progress"
        from: 0
        to: 1
        duration: 1100
        easing.type: Easing.InOutQuad
        onFinished: root.land()
    }
    FlowMap {
        id: map
        objectName: "flowMap"
        width: root.width
        colors: root.colors
        steps: root.steps
        current: root.current
        trail: root.trail
        fontFamily: root.textFont.family
        onPicked: index => root.pick(index)
    }
    Item {
        width: root.width
        height: 52
        Row {
            id: controls
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            FlowButton {
                objectName: "flowPrevious"
                text: qsTr("Previous step")
                colors: root.colors
                path: "M15.4 7.4 14 6l-6 6 6 6 1.4-1.4L10.8 12z"
                enabled: root.current > 0
                onClicked: root.pick(root.current - 1)
            }
            FlowButton {
                objectName: "flowPlay"
                text: root.playing ? qsTr("Pause") : qsTr("Play")
                colors: root.colors
                filled: true
                path: root.playing ? "M7 5h4v14H7zM13 5h4v14h-4z" : "M8 5v14l11-7z"
                onClicked: root.playing ? root.stop() : root.play()
            }
            FlowButton {
                objectName: "flowNext"
                text: qsTr("Next step")
                colors: root.colors
                path: "M8.6 16.6 13.2 12 8.6 7.4 10 6l6 6-6 6z"
                enabled: root.current < root.steps.length - 1
                onClicked: root.pick(root.current + 1)
            }
        }
        Text {
            id: title
            objectName: "flowTitle"
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: controls.right
            anchors.leftMargin: 12
            width: Math.min(implicitWidth, Math.max(0, count.x - x - 10))
            text: root.step?.title ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: root.textFont.family
            font.pixelSize: 16
            font.weight: Font.DemiBold
            color: root.colors.text
        }
        Text {
            id: count
            objectName: "flowCount"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: (root.hasSamples ? qsTr("Step %1 of %2, sample data") : qsTr("Step %1 of %2")).arg(root.current + 1).arg(root.steps.length)
            font.family: root.textFont.family
            font.pixelSize: 13
            color: root.colors.mutedText
        }
    }
    Rich.MarkdownView {
        objectName: "flowText"
        width: root.width
        visible: !!markdown
        markdown: root.step?.text ?? ""
        font.family: root.textFont.family
        font.pixelSize: 15
        color: root.colors.text
        linkColor: root.colors.active
        codeBackground: root.codeBackground
        dark: root.dark
        syntaxPalette: root.syntaxPalette
        monospaceFamily: root.codeFamily
        onLinkRequested: target => root.linkRequested(target)
    }
    Grid {
        id: panels
        // Side by side while each code block stays readable.
        readonly property bool wide: root.width >= 520
        readonly property real cell: wide ? (root.width - columnSpacing) / 2 : root.width
        visible: root.hasSamples
        topPadding: 10
        columns: wide ? 2 : 1
        columnSpacing: 14
        rowSpacing: 10
        FlowSample {
            objectName: "flowTakes"
            width: panels.cell
            title: {
                const from = (root.step?.inputs ?? []).map(input => input.from).filter(name => name);
                return from.length ? qsTr("Takes, from %1").arg(from.join(", ")) : qsTr("Takes");
            }
            samples: root.step?.inputs ?? []
            colors: root.colors
            syntaxPalette: root.syntaxPalette
            dark: root.dark
            codeBackground: root.codeBackground
            fontFamily: root.textFont.family
            codeFamily: root.codeFamily
        }
        FlowSample {
            objectName: "flowGives"
            width: panels.cell
            title: {
                const to = (root.step?.links ?? []).map(link => root.steps[link.to]?.title);
                return to.length ? qsTr("Gives, to %1").arg(to.join(", ")) : qsTr("Gives");
            }
            samples: root.step?.output ?? []
            colors: root.colors
            syntaxPalette: root.syntaxPalette
            dark: root.dark
            codeBackground: root.codeBackground
            fontFamily: root.textFont.family
            codeFamily: root.codeFamily
        }
    }
}
