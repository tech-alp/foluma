import QtQuick
import QtTest
import Qavsi.Material3.Style
import Qt.labs.StyleKit as SK
import Foluma.Desktop

Item {
    id: root
    width: 640
    height: 420
    SK.StyleKit.style: materialStyle
    DesktopTheme {
        id: desktopTheme
    }
    Material3Style {
        id: materialStyle
    }
    Component {
        id: component
        EditorToolbar {
            x: 100
            y: 330
            theme: desktopTheme
            reducedMotion: true
            blockEntries: [
                {
                    label: "Image",
                    symbol: "image"
                },
                {
                    label: "Code block",
                    symbol: "code"
                }
            ]
        }
    }
    SignalSpy {
        id: spy
    }
    TestCase {
        name: "EditorToolbar"
        when: windowShown

        function create(properties: var): var {
            const toolbar = createTemporaryObject(component, root, properties);
            verify(!!toolbar, "Component exists");
            return toolbar;
        }
        function part(toolbar: var, name: string): var {
            const item = findChild(toolbar, name);
            verify(!!item, "Object exists");
            return item;
        }
        function test_readingShowsOnlyThePen() {
            const toolbar = create({});
            compare(part(toolbar, "editorToolbarSurface").visible, false);
            spy.target = toolbar;
            spy.signalName = "editRequested";
            spy.clear();
            const pen = part(toolbar, "toolbarEdit");
            compare(pen.Accessible.name, qsTr("Edit"));
            mouseClick(pen);
            tryCompare(spy, "count", 1);
            // The bar takes the place of the pen.
            toolbar.editing = true;
            compare(pen.visible, false);
            compare(part(toolbar, "editorToolbarSurface").visible, true);
        }
        function test_mainButtonStaysInTheMiddle() {
            const toolbar = create({
                editing: true
            });
            const main = part(toolbar, "toolbarMain");
            const done = part(toolbar, "toolbarDone");
            const undo = part(toolbar, "toolbarUndo");
            waitForRendering(toolbar);
            const middle = main.mapToItem(toolbar, main.width / 2, 0).x;
            const left = undo.mapToItem(toolbar, 0, 0).x;
            const right = done.mapToItem(toolbar, done.width, 0).x;
            fuzzyCompare(middle - left, right - middle, 1);
            compare(toolbar.height, main.height + 8);
        }
        function test_tools_data() {
            return ["undo", "redo", "headings", "checklist", "lists", "done"].map(tag => ({
                        tag,
                        item: "toolbar" + ({
                                headings: "Heading"
                            }[tag] ?? tag[0].toUpperCase() + tag.slice(1))
                    }));
        }
        function test_tools(data) {
            const toolbar = create({
                editing: true,
                canUndo: true,
                canRedo: true
            });
            spy.target = toolbar;
            spy.signalName = data.tag + "Requested";
            spy.clear();
            mouseClick(part(toolbar, data.item));
            tryCompare(spy, "count", 1);
        }
        function test_undoNeedsAStep() {
            const toolbar = create({
                editing: true
            });
            compare(part(toolbar, "toolbarUndo").enabled, false);
            toolbar.canUndo = true;
            compare(part(toolbar, "toolbarUndo").enabled, true);
        }
        function test_blockMenu() {
            const toolbar = create({
                editing: true
            });
            const main = part(toolbar, "toolbarMain");
            mouseClick(main);
            tryCompare(toolbar, "menuOpen", true);
            mouseClick(main);
            tryCompare(toolbar, "menuOpen", false);
            mouseClick(main);
            tryCompare(toolbar, "menuOpen", true);
            keyClick(Qt.Key_Escape);
            tryCompare(toolbar, "menuOpen", false);
            // Another tool closes it, and so does the end of editing.
            mouseClick(main);
            tryCompare(toolbar, "menuOpen", true);
            mouseClick(part(toolbar, "toolbarChecklist"));
            tryCompare(toolbar, "menuOpen", false);
            mouseClick(main);
            tryCompare(toolbar, "menuOpen", true);
            toolbar.editing = false;
            tryCompare(toolbar, "menuOpen", false);
        }
        function test_chosenBlockIsReported() {
            const toolbar = create({
                editing: true
            });
            mouseClick(part(toolbar, "toolbarMain"));
            tryCompare(toolbar, "menuOpen", true);
            const entry = part(part(toolbar, "toolbarBlockMenu").contentItem, "toolbarBlock_1");
            waitForRendering(entry);
            spy.target = toolbar;
            spy.signalName = "insertRequested";
            spy.clear();
            mouseClick(entry);
            tryCompare(spy, "count", 1);
            compare(spy.signalArguments[0][0].label, "Code block");
            tryCompare(toolbar, "menuOpen", false);
        }
    }
}
