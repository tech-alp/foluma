pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import Foluma.Editor

// The tasks from top to bottom in the order they can run. It fits the page: a level with more tasks than
// columns goes on in the next row, so the map needs no scrolling or zoom of its own.
Rectangle {
    id: root
    required property ViewTheme theme
    // See PlanNextView.tasks.
    required property var tasks
    // Index of the selected task; -1 for none.
    property int current: -1
    // Indices of the selected task and of every task before and after it.
    property var chain: []
    signal picked(int index)
    signal cleared

    readonly property int margin: 24
    readonly property int cardHeight: 56
    readonly property int rowGap: 40
    readonly property int smallestGap: 24
    readonly property int columns: {
        const levels = [];
        for (const task of tasks)
            levels[task.depth] = (levels[task.depth] ?? 0) + 1;
        const fit = Math.floor((width - margin * 2 + smallestGap) / (180 + smallestGap));
        return Math.max(1, Math.min(4, fit, Math.max(1, ...levels)));
    }
    readonly property real cardWidth: Math.max(0, Math.min(220, (width - margin * 2 - (columns - 1) * smallestGap) / columns))
    readonly property real columnGap: columns > 1 ? Math.min(78, (width - margin * 2 - columns * cardWidth) / (columns - 1)) : 40
    readonly property real firstX: (width - columns * cardWidth - (columns - 1) * columnGap) / 2
    // The { row, column } of every task.
    readonly property var places: {
        const found = [], levels = [];
        tasks.forEach((task, at) => levels[task.depth] = [...(levels[task.depth] ?? []), at]);
        let row = 0;
        for (const level of levels) {
            // Tasks with a predecessor choose first, so that they stand below it.
            const waiting = level.filter(at => tasks[at].before.length).concat(level.filter(at => !tasks[at].before.length));
            for (let first = 0; first < waiting.length; first += columns, ++row) {
                const free = Array.from({
                    length: columns
                }, (_, column) => column);
                for (const at of waiting.slice(first, first + columns)) {
                    const before = tasks[at].before;
                    const wanted = before.reduce((sum, task) => sum + found[task].column, 0) / Math.max(1, before.length);
                    const column = free.reduce((best, next) => Math.abs(next - wanted) < Math.abs(best - wanted) ? next : best);
                    free.splice(free.indexOf(column), 1);
                    found[at] = {
                        row,
                        column
                    };
                }
            }
        }
        return found;
    }
    readonly property var links: {
        const lines = ["", ""], heads = ["", ""];
        tasks.forEach((task, to) => task.before.forEach(from => {
                const lit = chain.includes(from) && chain.includes(to) ? 1 : 0;
                const x = cardX(to) + cardWidth / 2, y = cardY(to) - 2;
                lines[lit] += line(from, to);
                heads[lit] += `M${x - 4} ${y - 8}L${x + 4} ${y - 8}L${x} ${y}Z`;
            }));
        return {
            lines,
            heads
        };
    }
    function cardX(index: int): real {
        return firstX + (places[index]?.column ?? 0) * (cardWidth + columnGap);
    }
    function cardY(index: int): real {
        return margin + (places[index]?.row ?? 0) * (cardHeight + rowGap);
    }
    function line(from: int, to: int): string {
        const a = places[from], b = places[to];
        // The places follow the tasks a moment later.
        if (!a || !b)
            return "";
        const x1 = cardX(from) + cardWidth / 2, y1 = cardY(from) + cardHeight;
        // The line ends inside the head, so its blunt end does not show at the tip.
        const x2 = cardX(to) + cardWidth / 2, y2 = cardY(to) - 8;
        const half = rowGap / 2;
        if (b.row - a.row === 1)
            return `M${x1} ${y1}C${x1} ${y1 + half} ${x2} ${y2 - half} ${x2} ${y2}`;
        if (a.column === b.column && !places.some(place => place.column === a.column && place.row > a.row && place.row < b.row))
            return `M${x1} ${y1}V${y2}`;
        // Past the rows between them in the gap beside the target, so that no card hides the line.
        const right = columns > 1 && (b.column === 0 || a.column > b.column);
        const side = columns === 1 ? firstX - 12 : cardX(to) + (right ? cardWidth + columnGap / 2 : -columnGap / 2);
        return `M${x1} ${y1}C${x1} ${y1 + half} ${side} ${y1 + half} ${side} ${y1 + rowGap}V${y2 - rowGap}C${side} ${y2 - half} ${x2} ${y2 - half} ${x2} ${y2}`;
    }
    function focusTask(index: int): void {
        cards.itemAt(index)?.forceActiveFocus(Qt.OtherFocusReason);
    }
    function navigate(from: int, dx: int, dy: int): void {
        const here = places[from];
        let best = -1, shortest = Infinity;
        places.forEach((place, at) => {
            const along = (place.column - here.column) * dx + (place.row - here.row) * dy;
            const across = Math.abs(dx ? place.row - here.row : place.column - here.column);
            // Sideways stays in the row.
            if (along > 0 && !(dx && across) && along * 8 + across < shortest) {
                best = at;
                shortest = along * 8 + across;
            }
        });
        if (best >= 0)
            cards.itemAt(best).forceActiveFocus(dy < 0 || dx < 0 ? Qt.BacktabFocusReason : Qt.TabFocusReason);
    }

    implicitHeight: margin * 2 + places.reduce((rows, place) => Math.max(rows, place.row + 1), 0) * (cardHeight + rowGap) - rowGap
    radius: theme.radius
    color: theme.surfaceContainer
    TapHandler {
        onTapped: root.cleared()
    }
    Links {
        lines: root.links.lines[0]
        heads: root.links.heads[0]
        ink: root.theme.connector
        stroke: 1.5
        opacity: root.current >= 0 ? 0.25 : 1
    }
    Links {
        lines: root.links.lines[1]
        heads: root.links.heads[1]
        ink: root.theme.actionPrimary
        stroke: 2
    }
    // What a card shows until the repeater removes it, when another document has fewer tasks.
    readonly property var gone: ({
            id: "",
            title: "",
            status: "",
            waits: [],
            unlocks: 0,
            ready: false
        })
    Repeater {
        id: cards
        // A count: the cards keep the focus when a status changes.
        model: root.tasks.length
        PlanNextCard {
            required property int index
            x: root.cardX(index)
            y: root.cardY(index)
            width: root.cardWidth
            height: root.cardHeight
            theme: root.theme
            task: root.tasks[index] ?? root.gone
            selected: root.current === index
            dimmed: root.current >= 0 && !root.chain.includes(index)
            onClicked: root.picked(index)
            onNavigate: (dx, dy) => root.navigate(index, dx, dy)
        }
    }
    component Links: Shape {
        id: links
        required property string lines
        required property string heads
        required property color ink
        required property real stroke
        anchors.fill: parent
        visible: !!lines
        preferredRendererType: Shape.CurveRenderer
        Accessible.ignored: true
        ShapePath {
            strokeColor: links.ink
            strokeWidth: links.stroke
            capStyle: ShapePath.FlatCap
            fillColor: "transparent"
            PathSvg {
                path: links.lines
            }
        }
        ShapePath {
            strokeWidth: -1
            fillColor: links.ink
            // Arrows that end at one card share their head.
            fillRule: ShapePath.WindingFill
            PathSvg {
                path: links.heads
            }
        }
    }
}
