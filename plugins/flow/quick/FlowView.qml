pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor
import Foluma.Text as Rich

// The map of a flow, its player, and what the current step takes and gives.
Column {
    id: root
    required property DocumentSession session
    property ViewTheme theme: ViewTheme {}
    property bool reducedMotion: false
    // Id of the step shown; the host can keep it while the view is away.
    property string currentId
    property var commentCounts: ({})
    property var commentStep: null

    readonly property var steps: model.steps
    readonly property int current: Math.max(0, steps.findIndex(step => step.id === currentId))
    readonly property var step: steps[current] ?? null
    // Indices of the steps that lead to the current one.
    property var trail: []
    property bool playing: false
    readonly property bool hasSamples: steps.some(step => step.inputs.length || step.output.length)
    signal linkRequested(url target)

    // Open suggestions of the agent: {id, changes: [{step, before, after}]}, with step ids.
    property var suggestions: []
    // The only way on from the current step, or -1 when it ends here, must be chosen or was taken before.
    readonly property int onward: step?.links.length === 1 && step.links[0].to !== current && !trail.includes(step.links[0].to) ? 0 : -1
    readonly property bool choosing: (step?.links.length ?? 0) > 1 && map.progress < 0
    signal askRequested(string stepId, point scenePoint)
    signal suggestionDecided(string id, bool accepted)

    // The shortest way to a step; empty when no arrow leads there.
    function trailTo(index: int): var {
        const before = {
            0: -1
        };
        const found = [0];
        for (const at of found) {
            if (at === index) {
                const way = [];
                for (let step = before[at]; step >= 0; step = before[step])
                    way.unshift(step);
                return way;
            }
            for (const link of steps[at]?.links ?? []) {
                if (!(link.to in before)) {
                    before[link.to] = at;
                    found.push(link.to);
                }
            }
        }
        return [];
    }
    function titleOf(id: string): string {
        return steps.find(step => step.id === id)?.title ?? "";
    }
    function wayName(at: int): string {
        const link = step?.links[at];
        const to = steps[link?.to]?.title ?? "";
        return link?.label ? qsTr("%1, to %2").arg(link.label).arg(to) : qsTr("To %1").arg(to);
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
        if (onward < 0)
            pick(0);
        if (onward < 0)
            return;
        playing = true;
        wait.interval = 700;
        wait.start();
    }
    // Sends the data along an arrow of the current step and plays on from there.
    function take(way: int): void {
        stop();
        playing = true;
        map.way = way;
        if (reducedMotion)
            land();
        else
            travel.start();
    }
    function advance(): void {
        const to = step.links[map.way].to;
        const seen = trail.indexOf(to);
        if (to !== current)
            trail = seen < 0 ? [...trail, current] : trail.slice(0, seen);
        currentId = steps[to].id;
    }
    function land(): void {
        map.progress = -1;
        advance();
        if (onward < 0) {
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
        // As many as stay readable: a wider map is scaled down.
        columns: root.width >= 658 ? 3 : root.width >= 436 ? 2 : 1
    }
    Timer {
        id: wait
        onTriggered: root.take(0)
    }
    NumberAnimation {
        id: travel
        target: map
        property: "progress"
        from: 0
        to: 1
        duration: 900
        easing.type: Easing.InOutQuad
        onFinished: root.land()
    }
    FlowMap {
        id: map
        objectName: "flowMap"
        width: root.width
        theme: root.theme
        steps: root.steps
        current: root.current
        trail: root.trail
        choosing: root.choosing
        commentCounts: root.commentCounts
        commentStep: root.commentStep
        suggested: root.suggestions.reduce((found, suggestion) => found.concat(suggestion.changes.map(change => change.step)), [])
        movable: root.session.editable
        reducedMotion: root.reducedMotion
        onMoved: (index, x, y) => {
            if (!model.place(root.steps[index].id, x, y))
                settle();
        }
        onPicked: index => root.pick(index)
        onWayPicked: way => root.take(way)
    }
    Item {
        width: root.width
        height: 56
        Row {
            id: controls
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            ViewIconButton {
                size: 32
                objectName: "flowPrevious"
                hint: qsTr("Previous step")
                theme: root.theme
                symbol: "caret-left"
                ink: root.theme.contentSecondary
                enabled: root.trail.length > 0
                onClicked: {
                    root.stop();
                    const last = root.trail[root.trail.length - 1];
                    root.trail = root.trail.slice(0, -1);
                    root.currentId = root.steps[last].id;
                }
            }
            ViewIconButton {
                size: 32
                objectName: "flowPlay"
                hint: root.playing ? qsTr("Pause") : qsTr("Play")
                theme: root.theme
                filled: true
                symbol: root.playing ? "pause-fill" : "play-fill"
                onClicked: root.playing ? root.stop() : root.play()
            }
            ViewIconButton {
                size: 32
                objectName: "flowNext"
                hint: qsTr("Next step")
                theme: root.theme
                symbol: "caret-right"
                ink: root.theme.contentSecondary
                enabled: root.onward >= 0
                onClicked: {
                    root.stop();
                    map.way = 0;
                    root.advance();
                }
            }
        }
        Text {
            id: title
            objectName: "flowTitle"
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: controls.right
            anchors.leftMargin: 12
            width: Math.min(implicitWidth, Math.max(0, actions.x - x - count.implicitWidth - 16))
            text: root.step?.title ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: root.theme.fontFamily
            font.pixelSize: 16
            font.weight: Font.DemiBold
            color: root.theme.contentPrimary
        }
        Text {
            id: count
            objectName: "flowCount"
            anchors.left: title.right
            anchors.leftMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: x + implicitWidth <= actions.x
            text: qsTr("Step %1 of %2").arg(root.current + 1).arg(root.steps.length)
            font.family: root.theme.fontFamily
            font.pixelSize: 13
            color: root.theme.contentSecondary
        }
        Row {
            id: actions
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            ViewButton {
                objectName: "flowTidy"
                visible: model.placed && root.session.editable
                theme: root.theme
                role: ViewButton.Quiet
                text: qsTr("Tidy up")
                Accessible.description: qsTr("Lets Foluma lay out the map again")
                onClicked: model.tidy()
            }
            ViewButton {
                objectName: "flowAsk"
                theme: root.theme
                role: ViewButton.Quiet
                text: root.width >= (model.placed ? 760 : 640) ? qsTr("Ask the agent about this step") : qsTr("Ask the agent")
                Accessible.name: qsTr("Ask the agent about this step")
                onClicked: root.askRequested(root.step.id, mapToItem(null, 0, height))
            }
        }
    }
    Rectangle {
        objectName: "flowChoice"
        visible: root.choosing
        width: root.width
        height: ways.height + 24
        radius: root.theme.radius
        color: root.theme.currentContainer
        Accessible.role: Accessible.Grouping
        Accessible.name: question.text
        Column {
            id: ways
            x: 16
            y: 12
            width: parent.width - 32
            spacing: 8
            Text {
                id: question
                width: parent.width
                text: qsTr("Which way should it go?")
                wrapMode: Text.Wrap
                font.family: root.theme.fontFamily
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: root.theme.currentContent
            }
            Flow {
                width: parent.width
                spacing: 8
                Repeater {
                    model: root.step?.links.length ?? 0
                    ViewButton {
                        required property int index
                        objectName: "flowWay_" + index
                        width: Math.min(implicitWidth, ways.width)
                        theme: root.theme
                        role: ViewButton.Normal
                        text: root.wayName(index)
                        onClicked: root.take(index)
                    }
                }
            }
        }
    }
    Item {
        visible: root.choosing
        width: 1
        height: 12
    }
    Rich.MarkdownView {
        objectName: "flowText"
        width: root.width
        visible: !!markdown
        markdown: root.step?.text ?? ""
        font.family: root.theme.fontFamily
        font.pixelSize: 15
        color: root.theme.contentPrimary
        linkColor: root.theme.actionPrimary
        codeBackground: root.theme.surfaceContainer
        dark: root.theme.dark
        syntaxPalette: root.theme.syntaxPalette
        monospaceFamily: root.theme.codeFamily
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
            theme: root.theme
        }
        FlowSample {
            objectName: "flowGives"
            width: panels.cell
            title: {
                const to = (root.step?.links ?? []).map(link => root.steps[link.to]?.title);
                return to.length ? qsTr("Gives, to %1").arg(to.join(", ")) : qsTr("Gives");
            }
            samples: root.step?.output ?? []
            theme: root.theme
        }
    }
    Repeater {
        model: root.suggestions.length
        Item {
            id: suggestion
            required property int index
            readonly property var entry: root.suggestions[index] ?? ({
                    id: "",
                    changes: []
                })
            objectName: "flowSuggestion_" + index
            width: root.width
            height: card.height + 16
            Rectangle {
                id: card
                y: 16
                width: parent.width
                height: words.height + 24
                radius: root.theme.radius
                color: root.theme.surfaceContainer
                Column {
                    id: words
                    x: 16
                    y: 12
                    width: parent.width - 32
                    spacing: 4
                    Repeater {
                        model: suggestion.entry.changes
                        Column {
                            id: change
                            required property var modelData
                            readonly property string place: root.titleOf(modelData.step)
                            width: words.width
                            spacing: 4
                            Words {
                                text: change.place ? qsTr("The agent suggests a change in %1").arg(change.place) : qsTr("The agent suggests a change in the document")
                                font.weight: Font.DemiBold
                                color: root.theme.contentPrimary
                            }
                            Words {
                                text: change.modelData.before.trim()
                                font.strikeout: true
                                color: root.theme.contentSecondary
                                Accessible.name: qsTr("Removed: %1").arg(text)
                            }
                            Words {
                                text: change.modelData.after.trim()
                                color: root.theme.actionPrimary
                                Accessible.name: qsTr("Added: %1").arg(text)
                            }
                        }
                    }
                    Row {
                        topPadding: 8
                        spacing: 8
                        ViewButton {
                            objectName: "flowAccept_" + suggestion.index
                            theme: root.theme
                            role: ViewButton.Primary
                            text: qsTr("Accept")
                            onClicked: root.suggestionDecided(suggestion.entry.id, true)
                        }
                        ViewButton {
                            objectName: "flowReject_" + suggestion.index
                            theme: root.theme
                            role: ViewButton.Quiet
                            text: qsTr("Reject")
                            onClicked: root.suggestionDecided(suggestion.entry.id, false)
                        }
                    }
                }
            }
        }
    }
    component Words: Text {
        width: parent.width
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font.family: root.theme.fontFamily
        font.pixelSize: 14
    }
}
