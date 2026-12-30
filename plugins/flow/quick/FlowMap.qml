pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import Foluma.Editor

// The boxes and arrows of a flow. A map wider than the page is scaled down to fit.
// The user drags a box, or moves it with Alt and an arrow key.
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
    property var commentCounts: ({})
    property var commentStep: null
    // Boxes can be moved.
    property bool movable: false
    property bool reducedMotion: false
    // The user put a box somewhere; the host writes it or calls settle() to put it back.
    signal moved(int index, int x, int y)
    signal picked(int index)
    signal wayPicked(int way)

    readonly property int cardWidth: 196
    readonly property int cardHeight: 56
    readonly property int margin: 24
    readonly property var bounds: {
        // The view stands still under a moving box; it only grows down with it.
        if (frame)
            return {
                left: frame.left,
                top: frame.top,
                width: frame.width,
                height: Math.max(frame.height, at(held).y + cardHeight + 36 - frame.top)
            };
        const xs = steps.map((step, index) => at(index).x), ys = steps.map((step, index) => at(index).y);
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
                    at
                })));
        return found;
    }

    // Where the boxes are now: {x, y} of every step, also while one moves or all glide to new places.
    property var places: []
    property var origin: []
    property var goal: []
    property var shownIds: []
    // The box that the user is moving, or -1, and the bounds and place from before.
    property int held: -1
    property var frame: null
    property var home: null
    // Lines through the boxes that the moving one is level with; NaN hides them.
    property real guideX: NaN
    property real guideY: NaN

    function at(index: int): var {
        return places[index] ?? steps[index] ?? {
            x: 0,
            y: 0
        };
    }
    // Brings every box to its place in the document.
    function settle(): void {
        glide.stop();
        release();
        goal = steps.map(step => ({
                    x: step.x,
                    y: step.y
                }));
        const ids = steps.map(step => step.id);
        const known = ids.length === shownIds.length && ids.every((id, index) => id === shownIds[index]);
        shownIds = ids;
        if (reducedMotion || !known || goal.every((place, index) => place.x === places[index].x && place.y === places[index].y)) {
            places = goal;
            return;
        }
        origin = places;
        glide.start();
    }
    function release(): void {
        held = -1;
        frame = home = null;
        guideX = guideY = NaN;
    }
    function lift(index: int): void {
        glide.complete();
        home = at(index);
        frame = bounds;
        held = index;
    }
    function carry(x: real, y: real, snap: bool): void {
        // Inside what the map shows; down it can go on.
        const left = frame.left - map.x / map.scale;
        x = Math.max(left + 12, Math.min(left + width / map.scale - cardWidth - 12, x));
        y = Math.max(frame.top + 12, y);
        guideX = guideY = NaN;
        if (snap) {
            const near = (value, key) => {
                let best = NaN;
                places.forEach((place, index) => {
                    if (index !== held && Math.abs(place[key] - value) <= 8 && !(Math.abs(best - value) <= Math.abs(place[key] - value)))
                        best = place[key];
                });
                return best;
            };
            guideX = near(x, "x");
            guideY = near(y, "y");
            x = isNaN(guideX) ? x : guideX;
            y = isNaN(guideY) ? y : guideY;
        }
        const next = places.slice();
        next[held] = {
            x: Math.round(x),
            y: Math.round(y)
        };
        places = next;
    }
    function drop(): void {
        const index = held, place = at(index), from = home;
        release();
        if (place.x !== from.x || place.y !== from.y)
            moved(index, place.x, place.y);
    }
    function nudge(index: int, dx: int, dy: int): void {
        if (held < 0)
            lift(index);
        if (held === index)
            carry(at(index).x + dx * 12, at(index).y + dy * 12, false);
    }

    // The arrow in its usual shape, or the first other way round that keeps clear of the boxes.
    function curveBetween(from: int, to: int): var {
        const usual = usualCurve(from, to);
        const hit = boxesUnder(usual, from, to);
        if (!hit.length)
            return usual;
        const a = at(from), b = at(to), all = [a, b, ...hit.map(index => at(index))];
        const middle = cardWidth / 2, half = cardHeight / 2;
        // The control point that takes the middle of the curve to `edge`.
        const pull = (edge, start, end) => (edge - (start + end) / 8) / 0.75;
        const upright = (y1, y2, edge, dy) => ({
                    x1: a.x + middle,
                    y1,
                    cx1: a.x + middle,
                    cy1: pull(edge, y1, y2),
                    cx2: b.x + middle,
                    cy2: pull(edge, y1, y2),
                    x2: b.x + middle,
                    y2,
                    dx: 0,
                    dy
                });
        const flat = (x1, x2, edge, dx) => ({
                    x1,
                    y1: a.y + half,
                    cx1: pull(edge, x1, x2),
                    cy1: a.y + half,
                    cx2: pull(edge, x1, x2),
                    cy2: b.y + half,
                    x2,
                    y2: b.y + half,
                    dx,
                    dy: 0
                });
        const lowest = Math.max(...all.map(box => box.y)) + cardHeight + 16, highest = Math.min(...all.map(box => box.y)) - 16;
        const leftmost = Math.min(...all.map(box => box.x)) - 16, rightmost = Math.max(...all.map(box => box.x)) + cardWidth + 16;
        // Round one corner: out of one side of a box and into the next side of the other.
        const right = b.x > a.x, down = b.y > a.y;
        const corner = (x1, y1, x2, y2, level) => ({
                    x1,
                    y1,
                    cx1: level ? x1 + (x2 - x1) * 0.7 : x1,
                    cy1: level ? y1 : y1 + (y2 - y1) * 0.7,
                    cx2: level ? x2 : x2 - (x2 - x1) * 0.7,
                    cy2: level ? y2 - (y2 - y1) * 0.7 : y2,
                    x2,
                    y2,
                    dx: level ? 0 : right ? 1 : -1,
                    dy: level ? down ? 1 : -1 : 0
                });
        const ways = [];
        if (Math.abs(b.x - a.x) > middle && Math.abs(b.y - a.y) > half) {
            ways.push(corner(a.x + (right ? cardWidth : 0), a.y + half, b.x + middle, b.y + (down ? -2 : cardHeight + 2), true));
            ways.push(corner(a.x + middle, a.y + (down ? cardHeight : 0), b.x + (right ? -2 : cardWidth + 2), b.y + half, false));
        }
        ways.push(upright(a.y + cardHeight, b.y + cardHeight + 2, lowest, -1), upright(a.y, b.y - 2, highest, 1), flat(a.x + cardWidth, b.x + cardWidth + 2, rightmost, -1), flat(a.x, b.x - 2, leftmost, 1));
        const inside = way => [0.2, 0.35, 0.5, 0.65, 0.8].every(t => {
                const point = pointOn(way, t);
                return point.x > bounds.left + 4 && point.x < bounds.left + bounds.width - 4 && point.y > bounds.top + 4 && point.y < bounds.top + bounds.height - 4;
            });
        return ways.find(way => inside(way) && !boxesUnder(way, from, to).length) ?? usual;
    }
    function boxesUnder(curve: var, from: int, to: int): var {
        const found = [];
        for (let t = 0.06; t < 1; t += 0.055) {
            const point = pointOn(curve, t);
            for (let index = 0; index < steps.length; ++index) {
                // The curve may leave and reach its own boxes only at their edge.
                const box = at(index), gap = index === from || index === to ? -3 : 6;
                if (point.x > box.x - gap && point.x < box.x + cardWidth + gap && point.y > box.y - gap && point.y < box.y + cardHeight + gap && !found.includes(index))
                    found.push(index);
            }
        }
        return found;
    }
    // A place for a label on its arrow, else beside it, where no box covers it.
    function labelPlace(curve: var, labelWidth: real): point {
        const clear = point => !steps.some((step, index) => {
                const box = at(index);
                return point.x + labelWidth / 2 - 6 > box.x && point.x - labelWidth / 2 + 6 < box.x + cardWidth && point.y + 9 > box.y && point.y - 9 < box.y + cardHeight;
            });
        const spots = [0.5, 0.4, 0.6, 0.3, 0.7].map(t => pointOn(curve, t));
        // A short level arrow would vanish under its label.
        if (curve.label)
            spots.splice(Math.abs(curve.y2 - curve.y1) < 24 ? 0 : spots.length, 0, curve.label);
        return spots.find(clear) ?? curve.label ?? spots[0];
    }
    function usualCurve(from: int, to: int): var {
        const a = at(from), b = at(to), dx = b.x - a.x, dy = b.y - a.y;
        const middle = cardWidth / 2;
        if (Math.abs(dy) < cardHeight && (to <= from || Math.abs(dx) <= cardWidth || steps.some((step, index) => index !== from && index !== to && Math.abs(at(index).y - a.y) < cardHeight && (at(index).x - a.x) * (at(index).x - b.x) < 0))) {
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
        // Boxes that stand one above the other with little room between them get an upright arrow.
        if (Math.abs(dx) > cardWidth && to > from && (Math.abs(dx) >= cardWidth + 40 || Math.abs(dy) < cardHeight + 40)) {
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
        if (steps.some((step, index) => index !== from && index !== to && Math.abs(at(index).x - a.x) < cardWidth && Math.abs(dx) < cardWidth && (at(index).y - a.y) * (at(index).y - b.y) < 0)) {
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
        const place = trail.indexOf(from);
        return place >= 0 && (place + 1 < trail.length ? trail[place + 1] : current) === to;
    }

    implicitHeight: bounds.height * map.scale
    radius: theme.radius
    color: theme.surfaceContainer
    onStepsChanged: settle()
    NumberAnimation {
        id: glide
        property real progress: 1
        target: glide
        property: "progress"
        from: 0
        to: 1
        duration: 260
        easing.type: Easing.OutCubic
        onProgressChanged: root.places = root.goal.map((place, index) => ({
                    x: root.origin[index].x + (place.x - root.origin[index].x) * progress,
                    y: root.origin[index].y + (place.y - root.origin[index].y) * progress
                }))
    }
    Item {
        id: map
        width: root.bounds.width
        height: root.bounds.height
        x: Math.max(0, (root.width - width * scale) / 2)
        transformOrigin: Item.TopLeft
        scale: Math.min(1, root.width / width)
        Item {
            id: canvas
            x: -root.bounds.left
            y: -root.bounds.top
            Shape {
                objectName: "flowHome"
                visible: root.held >= 0
                x: root.home?.x ?? 0
                y: root.home?.y ?? 0
                preferredRendererType: Shape.CurveRenderer
                Accessible.ignored: true
                ShapePath {
                    strokeColor: root.theme.connector
                    strokeWidth: 1.5
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [3.5, 3.5]
                    fillColor: "transparent"
                    PathRectangle {
                        width: root.cardWidth
                        height: root.cardHeight
                        radius: root.theme.radius
                    }
                }
            }
            Rectangle {
                objectName: "flowGuideX"
                visible: !isNaN(root.guideX)
                x: visible ? root.guideX + root.cardWidth / 2 : 0
                y: root.bounds.top
                width: 1
                height: root.bounds.height
                color: root.theme.actionPrimary
                Accessible.ignored: true
            }
            Rectangle {
                objectName: "flowGuideY"
                visible: !isNaN(root.guideY)
                x: root.bounds.left
                y: visible ? root.guideY + root.cardHeight / 2 : 0
                width: root.bounds.width
                height: 1
                color: root.theme.actionPrimary
                Accessible.ignored: true
            }
            Repeater {
                // Counts, not lists: the items stay when a box moves, and with them focus and drag.
                model: root.links.length
                FlowLink {
                    id: arrow
                    required property int index
                    readonly property var link: root.links[index] ?? {
                        from: 0,
                        to: 0,
                        label: "",
                        at: 0
                    }
                    theme: root.theme
                    leftEdge: root.bounds.left + 4
                    curve: root.curveBetween(link.from, link.to)
                    middle: root.labelPlace(curve, labelWidth)
                    open: root.choosing && link.from === root.current
                    onClicked: root.wayPicked(link.at)
                    label: link.label
                    back: link.to <= link.from
                    passed: root.ran(link.from, link.to)
                }
            }
            Repeater {
                model: root.steps.length
                FlowCard {
                    id: card
                    required property int index
                    readonly property bool carried: root.held === index
                    objectName: "flowStep_" + step.id
                    x: root.at(index).x
                    y: root.at(index).y
                    z: carried ? 1 : 0
                    width: root.cardWidth
                    height: root.cardHeight
                    theme: root.theme
                    step: root.steps[index] ?? {
                        id: "",
                        title: "",
                        by: "",
                        gives: ""
                    }
                    number: index + 1
                    current: root.current === index
                    passed: root.trail.includes(index)
                    lifted: carried
                    suggested: root.suggested.includes(step.id)
                    commentCount: root.commentCounts[step.id] || 0
                    commentsAvailable: !!root.commentStep
                    onCommentsRequested: point => root.commentStep?.(step.id, point)
                    font.family: root.theme.fontFamily
                    Accessible.description: root.movable ? qsTr("Drag to move, or press Alt and an arrow key") : ""
                    onClicked: root.picked(index)
                    onActiveFocusChanged: if (!activeFocus && carried && !pointer.active)
                        root.drop()
                    Keys.onShortcutOverride: event => event.accepted = carried && event.key === Qt.Key_Escape
                    Keys.onEscapePressed: event => {
                        event.accepted = carried;
                        if (carried)
                            root.settle();
                    }
                    Keys.onPressed: event => {
                        const way = {
                            [Qt.Key_Left]: [-1, 0],
                            [Qt.Key_Right]: [1, 0],
                            [Qt.Key_Up]: [0, -1],
                            [Qt.Key_Down]: [0, 1]
                        }[event.key];
                        if (!root.movable || !way || !(event.modifiers & Qt.AltModifier) || pointer.active)
                            return;
                        event.accepted = true;
                        root.nudge(index, way[0], way[1]);
                    }
                    // A held key moves the box on; the document takes one change when it is let go.
                    Keys.onReleased: event => {
                        if (!carried || pointer.active || event.isAutoRepeat)
                            return;
                        event.accepted = true;
                        root.drop();
                    }
                    DragHandler {
                        id: pointer
                        property point grip
                        enabled: root.movable && !card.commentPressed
                        target: null
                        cursorShape: active ? Qt.ClosedHandCursor : Qt.PointingHandCursor
                        onActiveChanged: {
                            if (active) {
                                const press = canvas.mapFromItem(null, centroid.scenePressPosition);
                                grip = Qt.point(press.x - card.x, press.y - card.y);
                                card.forceActiveFocus(Qt.MouseFocusReason);
                                root.lift(card.index);
                                follow();
                            } else if (card.carried) {
                                root.drop();
                            }
                        }
                        onCentroidChanged: follow()
                        function follow(): void {
                            // Escape puts the box back while the button is still down.
                            if (!active || !card.carried)
                                return;
                            const point = canvas.mapFromItem(null, centroid.scenePosition);
                            root.carry(point.x - grip.x, point.y - grip.y, true);
                        }
                    }
                }
            }
            Rectangle {
                id: data
                objectName: "flowData"
                readonly property var arrow: root.links.find(link => link.at === root.way && link.from === root.current)
                readonly property point place: arrow && root.progress >= 0 ? root.pointOn(root.curveBetween(arrow.from, arrow.to), root.progress) : Qt.point(0, 0)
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
