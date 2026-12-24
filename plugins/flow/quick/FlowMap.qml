pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor

// The boxes and arrows of a flow. A map wider than the page is scaled down to fit.
Rectangle {
    id: root
    required property ViewTheme theme
    required property var steps
    required property int current
    // Indices of the steps before the current one, in the order they ran.
    property var trail: []
    // Place of the data on arrow `way` of the current step, from 0 to 1; negative hides it.
    property real progress: -1
    property int way: 0
    // The user has to choose an arrow of the current step.
    property bool choosing: false
    // Ids of the steps that the agent wants to change.
    property var suggested: []
    signal picked(int index)
    signal wayPicked(int way)

    readonly property int cardWidth: 196
    readonly property int cardHeight: 56
    readonly property int margin: 24
    readonly property var bounds: {
        const xs = steps.map(step => step.x), ys = steps.map(step => step.y);
        const left = Math.min(...xs) - margin, top = Math.min(...ys) - 36;
        return {
            left,
            top,
            width: Math.max(...xs) + cardWidth + margin - left,
            height: Math.max(...ys) + cardHeight + 36 - top
        };
    }
    readonly property var links: {
        const found = [];
        steps.forEach((step, from) => step.links.forEach((link, at) => found.push({
                    from,
                    to: link.to,
                    label: link.label,
                    at,
                    curve: curveBetween(from, link.to)
                })));
        return found;
    }
    function curveBetween(from: int, to: int): var {
        const a = steps[from], b = steps[to], dx = b.x - a.x, dy = b.y - a.y;
        const middle = cardWidth / 2;
        if (Math.abs(dy) < cardHeight && (to <= from || Math.abs(dx) <= cardWidth || steps.some((step, at) => at !== from && at !== to && Math.abs(step.y - a.y) < cardHeight && (step.x - a.x) * (step.x - b.x) < 0))) {
            // Below the row: the straight way back is taken, or another box is in the way.
            const x1 = a.x + middle + (from === to ? -30 : 0), x2 = b.x + middle + (from === to ? 30 : 0);
            const y1 = a.y + cardHeight, y2 = b.y + cardHeight + 2, low = Math.max(y1, y2) + 36;
            return {
                x1,
                y1,
                cx1: x1,
                cy1: low,
                cx2: x2,
                cy2: low,
                x2,
                y2,
                dx: 0,
                dy: -1
            };
        }
        if (Math.abs(dx) > cardWidth && to > from) {
            const right = dx > 0;
            const x1 = a.x + (right ? cardWidth : 0), x2 = b.x + (right ? -2 : cardWidth + 2), half = (x2 - x1) / 2;
            const y1 = a.y + cardHeight / 2, y2 = b.y + cardHeight / 2;
            return {
                x1,
                y1,
                cx1: x1 + half,
                cy1: y1,
                cx2: x2 - half,
                cy2: y2,
                x2,
                y2,
                dx: right ? 1 : -1,
                dy: 0,
                // Above the boxes: the space between them is narrower than most labels.
                label: Qt.point((x1 + x2) / 2, Math.min(a.y, b.y) - 14)
            };
        }
        const down = dy > 0;
        if (steps.some((step, at) => at !== from && at !== to && Math.abs(step.x - a.x) < cardWidth && Math.abs(dx) < cardWidth && (step.y - a.y) * (step.y - b.y) < 0)) {
            // Past the boxes between them, in the space on the left.
            const y1 = a.y + cardHeight / 2, y2 = b.y + cardHeight / 2, side = Math.min(a.x, b.x) - 24;
            return {
                x1: a.x,
                y1,
                cx1: side,
                cy1: y1,
                cx2: side,
                cy2: y2,
                x2: b.x - 2,
                y2,
                dx: 1,
                dy: 0,
                label: Qt.point(a.x + 24, down ? a.y + cardHeight + 28 : a.y - 28)
            };
        }
        // An arrow back keeps clear of the arrow forward between the same boxes.
        const aside = to < from && Math.abs(dx) <= cardWidth ? 32 : 0;
        const x1 = a.x + middle + aside, x2 = b.x + middle + aside;
        const y1 = a.y + (down ? cardHeight : 0), y2 = b.y + (down ? -2 : cardHeight + 2), half = (y2 - y1) / 2;
        return {
            x1,
            y1,
            cx1: x1,
            cy1: y1 + half,
            cx2: x2,
            cy2: y2 - half,
            x2,
            y2,
            dx: 0,
            dy: down ? 1 : -1
        };
    }
    function pointOn(c: var, t: real): point {
        const u = 1 - t;
        const mix = (a, b, d, e) => u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * d + t * t * t * e;
        return Qt.point(mix(c.x1, c.cx1, c.cx2, c.x2), mix(c.y1, c.cy1, c.cy2, c.y2));
    }
    function ran(from: int, to: int): bool {
        const at = trail.indexOf(from);
        return at >= 0 && (at + 1 < trail.length ? trail[at + 1] : current) === to;
    }

    implicitHeight: bounds.height * map.scale
    radius: theme.radius
    color: theme.surfaceContainer
    Item {
        id: map
        width: root.bounds.width
        height: root.bounds.height
        x: Math.max(0, (root.width - width * scale) / 2)
        transformOrigin: Item.TopLeft
        scale: Math.min(1, root.width / width)
        Item {
            x: -root.bounds.left
            y: -root.bounds.top
            Repeater {
                model: root.links
                FlowLink {
                    required property var modelData
                    theme: root.theme
                    leftEdge: root.bounds.left + 4
                    curve: modelData.curve
                    middle: modelData.curve.label ?? root.pointOn(modelData.curve, 0.5)
                    open: root.choosing && modelData.from === root.current
                    onClicked: root.wayPicked(modelData.at)
                    label: modelData.label
                    back: modelData.to <= modelData.from
                    passed: root.ran(modelData.from, modelData.to)
                }
            }
            Repeater {
                model: root.steps
                FlowCard {
                    required property int index
                    required property var modelData
                    objectName: "flowStep_" + modelData.id
                    x: modelData.x
                    y: modelData.y
                    width: root.cardWidth
                    height: root.cardHeight
                    theme: root.theme
                    step: modelData
                    number: index + 1
                    current: root.current === index
                    passed: root.trail.includes(index)
                    suggested: root.suggested.includes(modelData.id)
                    font.family: root.theme.fontFamily
                    onClicked: root.picked(index)
                }
            }
            Rectangle {
                id: data
                objectName: "flowData"
                readonly property var arrow: root.links.find(link => link.at === root.way && link.from === root.current)
                readonly property point place: arrow ? root.pointOn(arrow.curve, Math.max(0, root.progress)) : Qt.point(0, 0)
                visible: root.progress >= 0
                x: Math.max(root.bounds.left + 4, place.x - width / 2)
                y: place.y - height / 2
                width: Math.min(name.implicitWidth, 170) + 24
                height: 24
                radius: root.theme.radiusSmall
                color: root.theme.actionPrimary
                Accessible.ignored: true
                Text {
                    id: name
                    anchors.fill: parent
                    anchors.margins: 4
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: root.steps[root.current]?.gives ?? ""
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: root.theme.fontFamily
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    color: root.theme.actionForeground
                }
            }
        }
    }
}
