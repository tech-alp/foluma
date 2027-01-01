pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import QuickQanava as Qan
import Foluma.Editor

Qan.AbstractGraphView {
    id: canvas

    required property StoryboardModel storyboard
    required property ViewTheme theme
    required property bool editable
    property string selectedId: ""
    property StoryboardPort sourcePort: null
    property bool draggingPort: false
    property point dragPoint
    readonly property point wireOrigin: sourcePort ? mapFromItem(sourcePort, sourcePort.width / 2, sourcePort.height / 2) : Qt.point(0, 0)
    readonly property int visibleEdges: visuals.edges.length
    objectName: "storyGraph"
    clip: true
    navigable: true
    selectionRectEnabled: false
    zoomMin: 0.20
    zoomMax: 2
    zoomIncrement: 0.1
    focus: true
    Keys.onEscapePressed: {
        sourcePort = null;
        draggingPort = false;
    }

    QtObject {
        id: visuals
        property var nodes: Object.create(null)
        property var ports: Object.create(null)
        property var edges: []
        property string signature: ""
        property bool populated: false
    }

    function fitNodes(): void {
        const items = Object.values(visuals.nodes).map(node => node.item);
        if (!items.length || width < 70 || height < 60)
            return;
        // QuickQanava's default fit includes its large virtual scroll region.
        // Fit only the actual cards, keeping the directional ports readable.
        const left = Math.min(...items.map(item => item.x));
        const top = Math.min(...items.map(item => item.y));
        const right = Math.max(...items.map(item => item.x + item.width));
        const bottom = Math.max(...items.map(item => item.y + item.height));
        zoom = Math.max(zoomMin + 0.01, Math.min(1.15, (width - 44) / (right - left), (height - 32) / (bottom - top)));
        centerOnPosition(Qt.point((left + right) / 2, (top + bottom) / 2));
    }
    onWidthChanged: Qt.callLater(fitNodes)
    onHeightChanged: Qt.callLater(fitNodes)

    function usePort(port: StoryboardPort): void {
        if (!editable || !port)
            return;
        if (port.output) {
            sourcePort = port;
        } else if (sourcePort) {
            if (storyboard.connectPorts(sourcePort.sceneId, sourcePort.portId, port.sceneId, port.portId))
                sourcePort = null;
        } else {
            selectedId = port.sceneId;
        }
    }

    function dropAt(point: point): void {
        if (!sourcePort)
            return;
        for (const target of Object.values(visuals.ports)) {
            if (target.output)
                continue;
            const local = target.mapFromItem(null, point);
            if (local.x >= -6 && local.y >= -6 && local.x <= target.width + 6 && local.y <= target.height + 6) {
                usePort(target);
                return;
            }
        }
        sourcePort = null;
    }

    function addPorts(record: var, node: var, output: bool): void {
        const values = output ? record.outputs : record.inputs;
        for (const spec of values) {
            const port = topology.insertPort(node, output ? Qan.NodeItem.Right : Qan.NodeItem.Left, output ? Qan.PortItem.Out : Qan.PortItem.In, spec.label, spec.id);
            if (port) {
                port.sceneId = record.id;
                port.portId = spec.id;
                port.output = output;
                // The persisted graph, not the visual library, enforces input multiplicity.
                visuals.ports[record.id + ":" + spec.id] = port;
            }
        }
    }

    function synchronize(): void {
        const records = storyboard.nodes;
        const links = storyboard.edges;
        const signature = JSON.stringify([records.map(node => [node.id, node.kind]), links]);
        if (visuals.signature !== signature) {
            sourcePort = null;
            draggingPort = false;
            topology.clearGraph();
            visuals.nodes = Object.create(null);
            visuals.ports = Object.create(null);
            const boundEdges = [];
            for (const record of records) {
                const node = topology.insertNode();
                if (!node)
                    continue;
                visuals.nodes[record.id] = node;
                node.item.record = record;
                addPorts(record, node, false);
                addPorts(record, node, true);
            }
            for (const link of links) {
                const out = visuals.ports[link.from + ":" + link.output];
                const input = visuals.ports[link.to + ":" + link.input];
                if (!out || !input)
                    continue;
                const edge = topology.insertEdge(visuals.nodes[link.from], visuals.nodes[link.to], topology.edgeDelegate);
                if (edge) {
                    topology.bindEdge(edge, out, input);
                    edge.item.z = -1;
                    boundEdges.push(edge);
                    out.connected = true;
                    input.connected = true;
                }
            }
            visuals.edges = boundEdges;
            visuals.signature = signature;
        }
        for (const record of records) {
            const item = visuals.nodes[record.id]?.item;
            if (item) {
                item.record = record;
                item.x = record.x;
                item.y = record.y;
            }
        }
        if (!visuals.nodes[selectedId])
            selectedId = records.find(node => node.kind === "transition")?.id ?? records[0]?.id ?? "";
        if (!visuals.populated && records.length > 0) {
            visuals.populated = true;
            Qt.callLater(canvas.fitNodes);
        }
    }

    Connections {
        target: canvas.storyboard
        function onChanged(): void {
            // Qanava objects must not be destroyed on their own click/drag stack.
            Qt.callLater(canvas.synchronize);
        }
    }
    Component.onCompleted: Qt.callLater(synchronize)

    Rectangle {
        anchors.fill: parent
        color: canvas.theme.surfaceContainer
        z: -2
        Canvas {
            id: dots
            anchors.fill: parent
            readonly property color dotColor: canvas.theme.outlineSubtle
            onDotColorChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const context = getContext("2d");
                context.clearRect(0, 0, width, height);
                context.fillStyle = dotColor;
                for (let y = 8; y < height; y += 16) {
                    for (let x = 8; x < width; x += 16)
                        context.fillRect(x, y, 1.2, 1.2);
                }
            }
        }
    }
    graph: PortGraph {
        id: topology

        connectorEnabled: false
        connectorCreateDefaultEdge: false
        selectionPolicy: Qan.Graph.NoSelection

        nodeDelegate: Component {
            StoryboardNode {
                theme: canvas.theme
                canvas: canvas
            }
        }
        portDelegate: Component {
            StoryboardPort {
                theme: canvas.theme
                canvas: canvas
            }
        }
        verticalDockDelegate: Component {
            ColumnLayout {
                id: dock
                property Qan.NodeItem hostNodeItem: null
                property int dockType: Qan.NodeItem.Left
                x: dockType === Qan.NodeItem.Left ? -width / 2 : (hostNodeItem?.width ?? 0) - width / 2
                y: ((hostNodeItem?.height ?? 0) - height) / 2 + ((hostNodeItem?.height ?? 0) >= 90 ? 8 : 0)
                width: implicitWidth
                height: implicitHeight
                spacing: 3
                z: 2
                onXChanged: hostNodeItem?.updatePortsEdges()
                onYChanged: hostNodeItem?.updatePortsEdges()
            }
        }
        edgeDelegate: Component {
            Qan.EdgeItem {
                id: wire
                readonly property point sourceCenter: {
                    const endpoint = p1;
                    return sourceItem ? mapFromItem(sourceItem, sourceItem.width / 2, sourceItem.height / 2) : endpoint;
                }
                readonly property point targetCenter: {
                    const endpoint = p2;
                    return destinationItem ? mapFromItem(destinationItem, destinationItem.width / 2, destinationItem.height / 2) : endpoint;
                }
                srcShape: Qan.EdgeStyle.None
                dstShape: Qan.EdgeStyle.None
                draggable: false
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: canvas.theme.actionPrimary
                        strokeWidth: 1.6
                        fillColor: "transparent"
                        startX: wire.sourceCenter.x
                        startY: wire.sourceCenter.y
                        PathCubic {
                            readonly property real bend: Math.max(26, Math.abs(wire.targetCenter.x - wire.sourceCenter.x) * 0.52)
                            control1X: wire.sourceCenter.x + bend
                            control1Y: wire.sourceCenter.y
                            control2X: wire.targetCenter.x - bend
                            control2Y: wire.targetCenter.y
                            x: wire.targetCenter.x
                            y: wire.targetCenter.y
                        }
                    }
                }
            }
        }
    }
    Shape {
        id: draggingWire
        visible: canvas.draggingPort && canvas.sourcePort !== null
        anchors.fill: parent
        z: 3
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: canvas.theme.actionPrimary
            strokeWidth: 1.5
            fillColor: "transparent"
            startX: canvas.wireOrigin.x
            startY: canvas.wireOrigin.y
            PathCubic {
                control1X: canvas.wireOrigin.x + 45
                control1Y: canvas.wireOrigin.y
                control2X: canvas.dragPoint.x - 45
                control2Y: canvas.dragPoint.y
                x: canvas.dragPoint.x
                y: canvas.dragPoint.y
            }
        }
    }
}
