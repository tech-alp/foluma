pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Foluma.Editor

Item {
    id: workspaceTimeline

    required property StoryboardModel storyboard
    required property ViewTheme theme
    required property bool editable
    signal select(string id)

    readonly property bool canEdit: editable && storyboard.timelineEditable
    readonly property var placements: storyboard.placements
    property var selection: []
    property int selectionAnchor: -1
    property int insertion: -1
    property int dragGeneration: -1
    property string dragScene: ""
    property var dragSelection: []
    property var dragRecord: ({})
    property bool dragging: false
    objectName: "storyTimeline"
    implicitHeight: content.implicitHeight

    function choose(index: int, modifiers: int): void {
        const extend = modifiers & Qt.ShiftModifier;
        const toggle = modifiers & (Qt.ControlModifier | Qt.MetaModifier);
        if (extend && selectionAnchor >= 0) {
            const first = Math.min(selectionAnchor, index);
            const last = Math.max(selectionAnchor, index);
            selection = Array.from({
                length: last - first + 1
            }, (_, i) => first + i);
        } else if (toggle) {
            selection = selection.includes(index) ? selection.filter(i => i !== index) : [...selection, index];
            selectionAnchor = index;
        } else {
            selection = [index];
            selectionAnchor = index;
        }
        select(placements[index].id);
    }

    function clearDrag(): void {
        if (dragging)
            proxy.Drag.cancel();
        dragging = false;
        insertion = -1;
    }

    function startDrag(record: var, catalog: bool, index: int, point: point): void {
        if (!canEdit)
            return;
        if (!catalog && !selection.includes(index))
            choose(index, Qt.NoModifier);
        dragRecord = record;
        dragScene = catalog ? record.id : "";
        dragSelection = catalog ? [] : selection.slice();
        dragGeneration = storyboard.generation;
        moveDrag(point);
        dragging = true;
        proxy.Drag.start(dragScene ? Qt.LinkAction : Qt.MoveAction);
    }

    function moveDrag(point: point): void {
        proxy.x = point.x + 12;
        proxy.y = point.y + 12;
    }

    function finishDrag(point: point): void {
        if (!dragging)
            return;
        moveDrag(point);
        proxy.Drag.drop();
        dragging = false;
        insertion = -1;
    }

    function boundaryAt(x: real): int {
        for (let i = 0; i < placementRepeater.count; ++i) {
            const card = placementRepeater.itemAt(i);
            if (card && x < card.x + card.width / 2)
                return i;
        }
        return placementRepeater.count;
    }

    function boundaryX(index: int): real {
        if (index <= 0)
            return 2;
        const previous = placementRepeater.itemAt(index - 1);
        const next = placementRepeater.itemAt(index);
        return previous ? previous.x + previous.width + (next ? track.spacing / 2 : 2) : 2;
    }

    function moveSelection(direction: int): void {
        if (!canEdit || selection.length === 0)
            return;
        const boundary = direction < 0 ? Math.min(...selection) - 1 : Math.max(...selection) + 2;
        if (boundary >= 0 && boundary <= placements.length)
            storyboard.movePlacements(selection, boundary, storyboard.generation);
    }

    Connections {
        target: workspaceTimeline.storyboard
        function onChanged() {
            workspaceTimeline.clearDrag();
            workspaceTimeline.selection = [];
            workspaceTimeline.selectionAnchor = -1;
        }
    }
    onVisibleChanged: if (!visible)
        clearDrag()
    Keys.onEscapePressed: clearDrag()

    ColumnLayout {
        id: content
        anchors.fill: parent
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Scene library")
                color: workspaceTimeline.theme.contentPrimary
                font.family: workspaceTimeline.theme.fontFamily
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
            Item {
                Layout.fillWidth: true
            }
            Text {
                text: qsTr("Drag to link · + adds to end")
                color: workspaceTimeline.theme.contentSecondary
                font.family: workspaceTimeline.theme.fontFamily
                font.pixelSize: 11
                visible: workspaceTimeline.canEdit
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.preferredHeight: 84
            contentWidth: catalogRow.width
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.horizontal: ScrollBar {
                policy: ScrollBar.AsNeeded
            }
            Row {
                id: catalogRow
                spacing: 6
                Repeater {
                    model: workspaceTimeline.storyboard.sceneCatalog
                    StoryboardTimelineCard {
                        timeline: workspaceTimeline
                        required property var modelData
                        required property int index
                        record: modelData
                        catalog: true
                        placementIndex: index
                        width: 190
                        height: 72
                        objectName: "storyCatalog-" + record.id
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: workspaceTimeline.theme.outlineSubtle
        }

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Timeline")
                color: workspaceTimeline.theme.contentPrimary
                font.family: workspaceTimeline.theme.fontFamily
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
            Text {
                text: qsTr("%1 s · %2 frames").arg((workspaceTimeline.storyboard.frames / Math.max(1, workspaceTimeline.storyboard.fps)).toFixed(2)).arg(workspaceTimeline.storyboard.frames)
                font.family: workspaceTimeline.theme.codeFamily
                font.pixelSize: 11
                color: workspaceTimeline.theme.contentSecondary
            }
            Item {
                Layout.fillWidth: true
            }
            ViewButton {
                theme: workspaceTimeline.theme
                role: ViewButton.Quiet
                text: "←"
                Accessible.name: qsTr("Move selection earlier")
                enabled: workspaceTimeline.canEdit && workspaceTimeline.selection.length > 0 && Math.min(...workspaceTimeline.selection) > 0
                onClicked: workspaceTimeline.moveSelection(-1)
            }
            ViewButton {
                theme: workspaceTimeline.theme
                role: ViewButton.Quiet
                text: "→"
                Accessible.name: qsTr("Move selection later")
                enabled: workspaceTimeline.canEdit && workspaceTimeline.selection.length > 0 && Math.max(...workspaceTimeline.selection) + 1 < workspaceTimeline.placements.length
                onClicked: workspaceTimeline.moveSelection(1)
            }
        }

        Flickable {
            id: strip
            objectName: "storyTimelineTrack"
            Layout.fillWidth: true
            Layout.preferredHeight: 114
            contentWidth: Math.max(width, track.width + 8)
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.horizontal: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            Row {
                id: track
                x: 4
                y: 5
                height: 96
                spacing: 6
                Repeater {
                    id: placementRepeater
                    model: workspaceTimeline.placements
                    StoryboardTimelineCard {
                        timeline: workspaceTimeline
                        required property var modelData
                        required property int index
                        record: modelData
                        catalog: false
                        placementIndex: index
                        selected: workspaceTimeline.selection.includes(index)
                        objectName: "storyPlacement-" + index
                        width: Math.max(152, (strip.width - 8 - Math.max(0, workspaceTimeline.placements.length - 1) * track.spacing) * record.frames / Math.max(1, workspaceTimeline.storyboard.frames))
                        height: 92
                    }
                }
                Text {
                    visible: workspaceTimeline.placements.length === 0
                    text: qsTr("Connect the graph to create a timeline.")
                    color: workspaceTimeline.theme.contentSecondary
                    font.family: workspaceTimeline.theme.fontFamily
                    font.pixelSize: 12
                }
            }

            DropArea {
                id: target
                objectName: "storyTimelineDrop"
                anchors.fill: parent
                z: 5
                keys: ["Foluma.Storyboard.Timeline"]
                enabled: workspaceTimeline.canEdit
                onEntered: drag => {
                    if (drag.source !== proxy || workspaceTimeline.dragGeneration !== workspaceTimeline.storyboard.generation) {
                        drag.accepted = false;
                        return;
                    }
                    workspaceTimeline.insertion = workspaceTimeline.boundaryAt(drag.x - track.x);
                }
                onPositionChanged: drag => workspaceTimeline.insertion = workspaceTimeline.boundaryAt(drag.x - track.x)
                onExited: workspaceTimeline.insertion = -1
                onDropped: drop => {
                    if (drop.source !== proxy || workspaceTimeline.dragGeneration !== workspaceTimeline.storyboard.generation) {
                        drop.accepted = false;
                        return;
                    }
                    const boundary = workspaceTimeline.boundaryAt(drop.x - track.x);
                    const scene = workspaceTimeline.dragScene;
                    const indices = workspaceTimeline.dragSelection.slice();
                    const generation = workspaceTimeline.dragGeneration;
                    const action = scene ? Qt.LinkAction : Qt.MoveAction;
                    if (!(drop.supportedActions & action)) {
                        drop.accepted = false;
                        return;
                    }
                    drop.accept(action);
                    // The edit can rebuild the delegates. Finish the Qt drag event first.
                    Qt.callLater(() => {
                        if (scene)
                            workspaceTimeline.storyboard.insertScene(scene, boundary, generation);
                        else
                            workspaceTimeline.storyboard.movePlacements(indices, boundary, generation);
                    });
                }
            }
            Rectangle {
                objectName: "storyTimelineInsertion"
                x: track.x + workspaceTimeline.boundaryX(workspaceTimeline.insertion) - 1
                y: 2
                width: 3
                height: 100
                radius: 1.5
                color: workspaceTimeline.theme.actionPrimary
                visible: target.containsDrag && workspaceTimeline.insertion >= 0
                z: 10
                Accessible.ignored: true
            }
        }

        Text {
            Layout.fillWidth: true
            text: !workspaceTimeline.storyboard.timelineEditable ? qsTr("Incomplete or shared sequences can be edited in Graph.") : qsTr("Drag clips to reorder · Shift/Ctrl/⌘ selects more · transitions stay together")
            color: workspaceTimeline.theme.contentSecondary
            font.family: workspaceTimeline.theme.fontFamily
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        Item {
            Layout.fillHeight: true
        }
    }

    // A scene-local drag image: no reparenting live cards. Qt rejects a DropArea
    // below its drag source, so the source must be the proxy, not the timeline.
    Rectangle {
        id: proxy
        objectName: "storyTimelineProxy"
        parent: workspaceTimeline
        width: 158
        height: 50
        z: 100
        radius: workspaceTimeline.theme.radiusSmall
        color: workspaceTimeline.theme.surfaceRaised
        border.color: workspaceTimeline.theme.actionPrimary
        border.width: 1
        opacity: 0.95
        visible: workspaceTimeline.dragging
        Drag.dragType: Drag.Internal
        Drag.keys: ["Foluma.Storyboard.Timeline"]
        Drag.source: proxy
        Drag.supportedActions: workspaceTimeline.dragScene ? Qt.LinkAction : Qt.MoveAction
        Drag.proposedAction: workspaceTimeline.dragScene ? Qt.LinkAction : Qt.MoveAction
        Drag.hotSpot: Qt.point(-12, -12)

        RowLayout {
            anchors.fill: parent
            anchors.margins: 6
            Image {
                Layout.preferredWidth: 48
                Layout.fillHeight: true
                source: workspaceTimeline.dragRecord.poster ?? ""
                sourceSize.width: 100
                sourceSize.height: 60
                fillMode: Image.PreserveAspectFit
                asynchronous: true
            }
            Text {
                Layout.fillWidth: true
                text: workspaceTimeline.dragSelection.length > 1 ? qsTr("%1 clips").arg(workspaceTimeline.dragSelection.length) : workspaceTimeline.dragRecord.title ?? ""
                textFormat: Text.PlainText
                color: workspaceTimeline.theme.contentPrimary
                font.family: workspaceTimeline.theme.fontFamily
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
    }
}
