import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import QtQuick.Shapes
import Foluma.Editor

Item {
    id: root
    required property PlanListModel sourceModel
    property bool qanavaEnabled: sourceModel.qanavaAvailable
    readonly property var displayGraph: qanavaLayer.status === Loader.Ready && qanavaLayer.item && qanavaLayer.item.presentation.nodes ? qanavaLayer.item.presentation : graph
    required property var graph
    required property ViewTheme mapTheme
    property string selectedId: ""
    property bool compact: false
    property bool editable: true
    property bool detailToggleVisible: false
    property bool detailsOpen: false
    signal toggleDetails
    readonly property int worldInsetTop: compact ? 56 : 0
    readonly property int footerInset: 44
    readonly property int minimapInset: compact ? 0 : 128
    readonly property real graphBottom: displayGraph.nodes.reduce((bottom, node) => Math.max(bottom, node.y + 126), 0)
    signal statusRequested(string id, string status)
    property real zoom: 1
    property bool autoFit: true
    signal selectTask(string id)
    objectName: "mapViewport"
    readonly property real viewX: viewport.contentX
    readonly property real viewY: viewport.contentY
    function fit(overview = false): void {
        autoFit = true;
        zoom = Math.max(overview ? 0.25 : 0.8, Math.min(1, (viewport.width - 48) / Math.max(1, displayGraph.width), (viewport.height - 8) / Math.max(1, graphBottom)));
        world.recenter();
        viewport.contentX = 0;
        viewport.contentY = 0;
        if (compact && !overview) {
            const node = displayGraph.nodes.find(n => n.id === selectedId);
            if (node)
                Qt.callLater(() => ensureTaskVisible(node));
        }
    }
    function zoomAt(x: real, y: real, factor: real): void {
        autoFit = false;
        const wx = (viewport.contentX + x - world.x) / zoom;
        const wy = (viewport.contentY + y - world.y) / zoom;
        zoom = Math.max(0.25, Math.min(2, zoom * factor));
        viewport.contentX = Math.max(0, Math.min(viewport.contentWidth - viewport.width, wx * zoom + world.x - x));
        viewport.contentY = Math.max(0, Math.min(viewport.contentHeight - viewport.height, wy * zoom + world.y - y));
    }
    function centerAt(x: real, y: real): void {
        viewport.contentX = Math.max(0, Math.min(viewport.contentWidth - viewport.width, x * zoom + world.x - viewport.width / 2));
        viewport.contentY = Math.max(0, Math.min(viewport.contentHeight - viewport.height, y * zoom + world.y - viewport.height / 2));
    }
    function ensureTaskVisible(node): void {
        const left = world.x + node.x * zoom, right = left + 284 * zoom;
        const top = node.y * zoom, bottom = top + 126 * zoom;
        if (left < viewport.contentX + 12)
            viewport.contentX = Math.max(0, left - 12);
        else if (right > viewport.contentX + viewport.width - 12)
            viewport.contentX = Math.min(viewport.contentWidth - viewport.width, right - viewport.width + 12);
        if (top < viewport.contentY + 12)
            viewport.contentY = Math.max(0, top - 12);
        else if (bottom > viewport.contentY + viewport.height - 12)
            viewport.contentY = Math.min(viewport.contentHeight - viewport.height, bottom - viewport.height + 12);
    }
    function focusTask(id: string): void {
        if (qanavaLayer.status === Loader.Ready) {
            const node = qanavaLayer.item.nodeForTask(id);
            if (node && node.item) {
                const data = node.item.taskData;
                if (compact)
                    ensureTaskVisible(data);
                else
                    centerAt(data.x + 142, data.y + 63);
                node.item.children[0].forceActiveFocus(Qt.OtherFocusReason);
            }
            return;
        }
        for (let i = 0; i < cards.count; ++i) {
            const card = cards.itemAt(i);
            if (card && card.node.id === id) {
                if (compact)
                    ensureTaskVisible(card.node);
                else
                    centerAt(card.node.x + 142, card.node.y + 63);
                card.forceActiveFocus(Qt.OtherFocusReason);
                return;
            }
        }
    }
    function navigate(direction: int): void {
        const current = displayGraph.nodes.find(n => n.id === selectedId);
        if (!current)
            return;
        let best = null, bestScore = Infinity;
        for (const node of displayGraph.nodes) {
            const dx = node.x - current.x, dy = node.y - current.y;
            const forward = direction === 0 ? -dy : direction === 1 ? dx : direction === 2 ? dy : -dx;
            const cross = direction === 0 || direction === 2 ? Math.abs(dx) : Math.abs(dy);
            const score = forward + cross * 2;
            if (forward > 0 && score < bestScore) {
                best = node;
                bestScore = score;
            }
        }
        if (best) {
            selectTask(best.id);
            focusTask(best.id);
        }
    }
    onWidthChanged: if (autoFit)
        Qt.callLater(fit)
    onHeightChanged: if (autoFit)
        Qt.callLater(fit)
    onGraphChanged: if (autoFit)
        Qt.callLater(fit)
    Component.onCompleted: Qt.callLater(fit)
    Rectangle {
        anchors.fill: parent
        color: root.mapTheme.surfaceCanvas
        border.color: root.mapTheme.outlineSubtle
        radius: root.mapTheme.radius
    }
    Shape {
        anchors.fill: parent
        Accessible.ignored: true
        ShapePath {
            strokeColor: root.mapTheme.outlineSubtle
            strokeWidth: 1
            fillColor: "transparent"
            PathSvg {
                path: {
                    let lines = "";
                    for (let y = 12; y < root.height; y += 20)
                        for (let x = 12; x < root.width; x += 20)
                            lines += "M" + x + "," + y + "h1 ";
                    return lines;
                }
            }
        }
    }
    Flickable {
        id: viewport
        objectName: "mapScroll"
        anchors.fill: parent
        anchors.topMargin: root.worldInsetTop
        anchors.bottomMargin: root.footerInset
        anchors.rightMargin: root.minimapInset
        clip: true
        contentWidth: Math.max(width, root.displayGraph.width * root.zoom + world.x)
        contentHeight: Math.max(height, root.graphBottom * root.zoom + 16)
        acceptedButtons: Qt.NoButton
        boundsBehavior: Flickable.StopAtBounds
        Controls.ScrollBar.vertical: Controls.ScrollBar {
            objectName: "mapVerticalScrollBar"
            visible: root.compact && viewport.contentHeight > viewport.height + 1
            policy: root.compact ? Controls.ScrollBar.AsNeeded : Controls.ScrollBar.AlwaysOff
            active: true
            Accessible.name: qsTr("Haritayı dikey kaydır")
        }
        Controls.ScrollBar.horizontal: Controls.ScrollBar {
            objectName: "mapHorizontalScrollBar"
            visible: root.compact && viewport.contentWidth > viewport.width + 1
            policy: root.compact ? Controls.ScrollBar.AsNeeded : Controls.ScrollBar.AlwaysOff
            active: true
            Accessible.name: qsTr("Haritayı yatay kaydır")
        }
        Item {
            id: world
            width: root.displayGraph.width
            height: root.displayGraph.height
            // The camera origin stays fixed during manual navigation and node drops.
            function recenter(): void {
                if (root.autoFit)
                    world.x = Math.max(0, (root.width - world.width * root.zoom) / 2);
            }
            onWidthChanged: recenter()
            onScaleChanged: recenter()
            y: 0
            scale: root.zoom
            transformOrigin: Item.TopLeft
            Loader {
                id: qanavaLayer
                anchors.fill: parent
                active: root.qanavaEnabled
                source: active ? Qt.resolvedUrl("PlanMapQanava.qml") : ""
                onLoaded: {
                    item.sourceModel = Qt.binding(() => root.sourceModel);
                    item.mapTheme = Qt.binding(() => root.mapTheme);
                    item.selectedId = Qt.binding(() => root.selectedId);
                    item.selectTask.connect(root.selectTask);
                    item.statusRequested.connect(root.statusRequested);
                    item.navigate.connect(root.navigate);
                    item.moveStarted.connect(() => root.autoFit = false);
                }
            }
            PlanMapEdges {
                visible: !root.qanavaEnabled
                anchors.fill: parent
                edges: root.displayGraph.edges
                mapTheme: root.mapTheme
                selectedId: root.selectedId
            }
            Repeater {
                id: cards
                model: root.qanavaEnabled ? [] : root.displayGraph.nodes
                PlanMapCard {
                    required property var modelData
                    node: modelData
                    mapTheme: root.mapTheme
                    x: modelData.x
                    y: modelData.y
                    selected: root.selectedId === node.id
                    editable: root.editable
                    onStatusRequested: status => root.statusRequested(node.id, status)
                    onClicked: root.selectTask(node.id)
                    onNavigate: direction => root.navigate(direction)
                }
            }
        }
        DragHandler {
            target: null
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
            property vector2d previous
            onActiveChanged: if (active) {
                previous = Qt.vector2d(0, 0);
                root.autoFit = false;
            }
            onActiveTranslationChanged: {
                if (!active)
                    return;
                viewport.contentX = Math.max(0, Math.min(viewport.contentWidth - viewport.width, viewport.contentX - activeTranslation.x + previous.x));
                viewport.contentY = Math.max(0, Math.min(viewport.contentHeight - viewport.height, viewport.contentY - activeTranslation.y + previous.y));
                previous = activeTranslation;
            }
        }
        WheelHandler {
            acceptedModifiers: Qt.ControlModifier
            onWheel: event => {
                root.zoomAt(event.x, event.y, event.angleDelta.y > 0 ? 1.12 : 1 / 1.12);
                event.accepted = true;
            }
        }
        PinchHandler {
            target: null
            property real startZoom: 1
            onActiveChanged: if (active) {
                startZoom = root.zoom;
                root.autoFit = false;
            }
            onActiveScaleChanged: if (active)
                root.zoomAt(centroid.position.x, centroid.position.y, startZoom * activeScale / root.zoom)
        }
    }
    Controls.Control {
        id: mini
        objectName: "mapMinimap"
        anchors.right: parent.right
        anchors.bottom: zoomTools.top
        anchors.margins: 12
        visible: !root.compact
        width: 104
        height: 86
        padding: 8
        readonly property real ratio: Math.min((width - padding * 2) / Math.max(1, root.displayGraph.width), (height - padding * 2) / Math.max(1, root.displayGraph.height))
        background: Rectangle {
            radius: root.mapTheme.radius
            color: root.mapTheme.surfaceContainer
            border.color: root.mapTheme.outlineSubtle
        }
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Harita küçük görünümü; görünür alanı taşı")
        Keys.onLeftPressed: viewport.contentX = Math.max(0, viewport.contentX - 80)
        Keys.onRightPressed: viewport.contentX = Math.min(viewport.contentWidth - viewport.width, viewport.contentX + 80)
        Keys.onUpPressed: viewport.contentY = Math.max(0, viewport.contentY - 80)
        Keys.onDownPressed: viewport.contentY = Math.min(viewport.contentHeight - viewport.height, viewport.contentY + 80)
        contentItem: Item {
            clip: true
            Item {
                width: root.displayGraph.width
                height: root.displayGraph.height
                scale: mini.ratio
                transformOrigin: Item.TopLeft
                PlanMapEdges {
                    anchors.fill: parent
                    edges: root.displayGraph.edges
                    mapTheme: root.mapTheme
                    selectedId: root.selectedId
                }
                Repeater {
                    model: root.displayGraph.nodes
                    Rectangle {
                        required property var modelData
                        x: modelData.x
                        y: modelData.y
                        width: 284
                        height: 126
                        radius: root.mapTheme.radius
                        color: root.selectedId === modelData.id ? root.mapTheme.actionContainer : look.container
                        border.color: look.content
                        border.width: 4
                        Accessible.ignored: true
                        PlanStatus {
                            id: look
                            theme: root.mapTheme
                            status: modelData.status
                        }
                    }
                }
            }
            Rectangle {
                x: Math.max(0, (viewport.contentX - world.x) / root.zoom * mini.ratio)
                y: Math.max(0, (viewport.contentY - world.y) / root.zoom * mini.ratio)
                width: Math.min(parent.width - x, viewport.width / root.zoom * mini.ratio)
                height: Math.min(parent.height - y, viewport.height / root.zoom * mini.ratio)
                color: "transparent"
                border.color: root.mapTheme.actionPrimary
                border.width: mini.activeFocus ? 2 : 1
                Accessible.ignored: true
            }
            TapHandler {
                onTapped: point => root.centerAt(point.position.x / mini.ratio, point.position.y / mini.ratio)
            }
            DragHandler {
                target: null
                onCentroidChanged: if (active)
                    root.centerAt(centroid.position.x / mini.ratio, centroid.position.y / mini.ratio)
            }
        }
    }
    RowLayout {
        id: zoomTools
        objectName: "mapZoomTools"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 12
        anchors.bottomMargin: 6
        spacing: 0
        PlanMapButton {
            mapTheme: root.mapTheme
            objectName: "mapZoomOut"
            Layout.preferredWidth: 38
            text: "−"
            Accessible.name: qsTr("Uzaklaştır")
            onClicked: root.zoomAt(viewport.width / 2, viewport.height / 2, 1 / 1.2)
        }
        PlanMapButton {
            mapTheme: root.mapTheme
            Layout.preferredWidth: 56
            leftPadding: 8
            rightPadding: 8
            text: Math.round(root.zoom * 100) + "%"
            Accessible.name: qsTr("Yüzde yüz yakınlaştırma")
            onClicked: root.zoomAt(viewport.width / 2, viewport.height / 2, 1 / root.zoom)
        }
        PlanMapButton {
            mapTheme: root.mapTheme
            objectName: "mapZoomIn"
            Layout.preferredWidth: 38
            text: "+"
            Accessible.name: qsTr("Yakınlaştır")
            onClicked: root.zoomAt(viewport.width / 2, viewport.height / 2, 1.2)
        }
        PlanMapButton {
            mapTheme: root.mapTheme
            objectName: "mapFit"
            Layout.preferredWidth: 60
            leftPadding: 8
            rightPadding: 8
            text: qsTr("Sığdır")
            onClicked: root.fit(true)
        }
    }
    Controls.ComboBox {
        id: renderer
        objectName: "mapRenderer"
        visible: root.sourceModel.qanavaAvailable && (!root.compact || !root.detailsOpen)
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 12
        anchors.rightMargin: root.compact ? 180 : 12
        width: 144
        height: 30
        background: Rectangle {
            color: root.mapTheme.surfaceContainer
            border.color: renderer.visualFocus ? root.mapTheme.actionPrimary : root.mapTheme.outlineSubtle
            radius: root.mapTheme.radiusSmall
        }
        contentItem: Text {
            text: renderer.displayText
            color: root.mapTheme.contentPrimary
            font.family: root.mapTheme.fontFamily
            font.pixelSize: 13
            leftPadding: 10
            rightPadding: 24
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: Text {
            text: "⌄"
            color: root.mapTheme.contentSecondary
            x: renderer.width - width - 10
            y: (renderer.height - height) / 2
            Accessible.ignored: true
        }
        model: ["QuickQanava", "Shapes"]
        currentIndex: root.qanavaEnabled ? 0 : 1
        onActivated: index => root.qanavaEnabled = index === 0
        Accessible.name: qsTr("Harita çizim katmanı")
    }
    Controls.ComboBox {
        id: stagePicker
        objectName: "mapStagePicker"
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 12
        visible: root.compact
        width: 170
        height: 36
        background: Rectangle {
            color: root.mapTheme.surfaceContainer
            border.color: stagePicker.visualFocus ? root.mapTheme.actionPrimary : root.mapTheme.outlineSubtle
            radius: root.mapTheme.radiusSmall
        }
        contentItem: Text {
            text: stagePicker.displayText || qsTr("Aşama seç")
            color: root.mapTheme.contentPrimary
            font.family: root.mapTheme.fontFamily
            font.pixelSize: 13
            leftPadding: 10
            rightPadding: 24
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: Text {
            text: "⌄"
            color: root.mapTheme.contentSecondary
            x: stagePicker.width - width - 12
            y: (stagePicker.height - height) / 2
            Accessible.ignored: true
        }
        currentIndex: {
            const node = root.displayGraph.nodes.find(n => n.id === root.selectedId);
            return root.displayGraph.stages.findIndex(s => node && s.id === node.stageId);
        }
        model: root.displayGraph.stages
        textRole: "title"
        Accessible.name: qsTr("Aşama seçimi")
        onActivated: index => {
            const stage = root.displayGraph.stages[index];
            const first = root.displayGraph.nodes.find(n => n.stageId === stage.id);
            if (first) {
                root.selectTask(first.id);
                root.focusTask(first.id);
            }
        }
    }
    PlanMapButton {
        objectName: "mapDetailsToggle"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        visible: root.detailToggleVisible
        mapTheme: root.mapTheme
        text: root.detailsOpen ? qsTr("Ayrıntıları kapat") : qsTr("Ayrıntıları aç")
        onClicked: root.toggleDetails()
    }
    RowLayout {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.bottomMargin: 6
        visible: root.compact
        spacing: 10
        PlanMapButton {
            objectName: "mapFocusSelected"
            mapTheme: root.mapTheme
            text: qsTr("Seçiliye git")
            onClicked: root.focusTask(root.selectedId)
        }
        Text {
            text: qsTr("↕ Kaydır")
            color: root.mapTheme.contentSecondary
            font.family: root.mapTheme.fontFamily
            font.pixelSize: 12
        }
    }
    Controls.Pane {
        objectName: "mapLegend"
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.bottomMargin: 6
        visible: !root.compact && root.width >= 620
        padding: 10
        background: Rectangle {
            color: root.mapTheme.surfaceContainer
            radius: root.mapTheme.radius
            border.color: root.mapTheme.outlineSubtle
        }
        contentItem: RowLayout {
            spacing: 14
            Repeater {
                model: [qsTr("Tamamlandı"), qsTr("Yapılıyor"), qsTr("Bekliyor"), qsTr("Engel / Blokaj")]
                RowLayout {
                    required property int index
                    required property string modelData
                    spacing: 6
                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: [root.mapTheme.statusSuccess, root.mapTheme.actionPrimary, root.mapTheme.connector, root.mapTheme.statusWarning][parent.index]
                    }
                    Text {
                        text: parent.modelData
                        color: root.mapTheme.contentSecondary
                        font.family: root.mapTheme.fontFamily
                        font.pixelSize: 12
                    }
                }
            }
        }
    }
    Text {
        anchors.centerIn: parent
        visible: root.displayGraph.nodes.length === 0
        text: qsTr("Bu belgede gösterilecek görev yok.")
        color: root.mapTheme.contentSecondary
    }
}
