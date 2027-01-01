# Foluma × Qraft storyboard

The storyboard is a Markdown block, not a new document format. Foluma edits
the graph, Qraft renders the connected output, and an agent or text editor can
still read and change the same `Launch storyboard.md`.

## Try it

1. Build Foluma with both `FOLUMA_BUILD_DESKTOP=ON` and
   `FOLUMA_BUILD_STORYBOARD=ON`. The optional feature uses the existing Qt
   Multimedia kit and the previously verified QuickQanava revision. The
   default build does not fetch or link either for this feature.
2. Use a locally installed native Qraft executable on `PATH`. If Foluma
   cannot find it, launch the isolated build with an explicit executable:
   ```sh
   FOLUMA_QRAFT_EXECUTABLE=/absolute/path/to/qraft \
     build/user-mac-dev/apps/desktop/Foluma.app/Contents/MacOS/Foluma \
     "examples/qraft-storyboard/Launch storyboard.md"
   ```
3. Select **Zoom transition** and edit the duration or effect. A transition
   overlaps the end of A with the start of B, so changing that overlap also
   changes the total length. **Timeline** shows the editable ordered placements.
   Drag a scene from the library onto an insertion marker to link it again without
   duplicating its source node. Move clips by dragging, Shift-select a range or use
   Ctrl/Command to select multiple clips. A transition and its two scenes move
   together. Keyboard-accessible arrow buttons move a selection, and + appends a
   library scene. Shared Sequence subgraphs are read-only in Timeline; edit
   their connections in Graph instead.
4. To change a link, disconnect its input in the inspector and drag the
   source's output to the new input. Clicking an output then an input also
   works. The inspector also offers compatible source choices directly and can
   replace an existing input atomically. Add a local QML scene from the Add node
   menu, then connect its output or link it from the timeline library. A scene's
   QML source may be replaced without changing the scene identity. Save and Undo
   use the normal Foluma document history.
5. **Render preview** produces a local playable MP4 with the same Qraft frame
   plan used by **Export MP4**. A changed graph marks the old preview as stale.
   Select a new output path; neither tool overwrites an existing file.

Work on a copy of the example folder when editing. Its three QML scenes and
poster images are original, silent fixtures, not captures from another product.
No online service or voice credit is used.

## Contract

One `foluma-storyboard` fence contains versioned JSON with even dimensions, an
integer frame rate, stable node IDs, positions, settings and explicit
`from: {node, port}` / `to: {node, port}` connections. Port IDs are stable:

| Node | Inputs | Output | Settings |
| --- | --- | --- | --- |
| `source` | none | `video` (scene) | `scene` (relative QML), `frames`, optional `poster` (relative raster image) |
| `transition` | `a`, `b` (direct scenes) | `video` (sequence) | `frames`, `style`: fade/slide/wipe/zoom, `easing`: linear/smooth/out-cubic |
| `sequence` | `main`, `end` (scenes or sequences) | `video` (sequence) | none; main before end |
| `output` | `input` (scene or sequence) | none | none |

Scene nodes retain their own identity and file paths even when used more than
once or left unconnected, like a scene catalog separate from screenplay order.
Only the path feeding Output is scheduled, so disconnected ideas can stay on
the board without being rendered.

There is one Output. Each input accepts one connection. Wrong types,
self-links and cycles are rejected; disconnecting leaves an editable draft,
but an incomplete path to Output cannot render. A source is a Qt Quick
`Item` with writable `int frame` and `int fps` properties, not a window.
Transitions operate on two direct QML scenes; to make a longer film, join
scenes or transition outputs with Sequence. This first version is visual-only:
it does not import arbitrary media, edit keyframes, mix audio or add a second
Qraft format.

Foluma starts Qraft only on an explicit render action. A story graph can point
only to local project-relative scene paths; symlinks outside the folder and
network paths are rejected. QML is still executable, not sandboxed: only
render projects and imported code you trust. Qraft availability is a separate
local runtime requirement, not data from the Markdown.

`libs/graph` validates nodes and typed edges without QML or a video dependency.
`Foluma.Storyboard` registers the fenced block and adapts it to the Qraft native
composition and Qt Quick view. The Foluma editor, Plan Map and Qraft itself
do not depend on the storyboard.
