# Native block documents in the desktop

Markdown is still the default document format. For an explicitly native
document, choose **New from template → Native milestone document**, or open
`examples/editor-gallery/native-milestones.foluma.json` with the **Native
blocks (*.foluma.json)** file filter. Generic JSON files are not opened as
Foluma documents.

The desktop shows a distinct native document mode. The milestone module
supports toggling its boolean `done` property and renaming its string
`title` through a revision-bound Apply action. Unknown block types display
their original JSON properties, including their ID and type, as read-only
source. The existing link preview view supports its explicit native URL
property; no Markdown storyboard/plan plugin is silently interpreted as a
native graph. No native block insertion, deletion, reordering, graph editing,
Markdown text formatting, agent review/comments, attachment import or
Markdown/visual export is advertised in this first desktop version.

The `foluma.blocks` v1 envelope is a flat ordered array of blocks, each with
a stable id, qualified type and JSON property object. One `JsonBlockCodec`
owns the authoritative immutable model and serialized source for each
document's existing `Session`. Qt views do not maintain a second durable
store. The codec checks the envelope, version, duplicate IDs and JSON keys,
typed known block properties, bounds and nesting. Unknown types and property
values survive edits to other fields. An unmodified native file saves exactly
the original bytes; an edited file has canonical JSON whitespace. Markdown
continues through its distinct codec, byte-preserving workflow and existing
undo history.

Save As requires the same format (native: `.foluma.json`, Markdown: not JSON).
The existing atomic local file store refuses existing destinations and stale
external bytes. Native files are bounded to 2 MiB both when opened and when
checking external write conflicts. A malformed external native file cannot
replace the current session even on confirmed reload. No automatic format
conversion or new database is introduced.

## Reusing native views

```qml
import Foluma.Editor
import Foluma.Milestone

DocumentView {
    views: [MilestoneBlock {}]
}
```

Register `foluma::milestone::milestoneValidators()` in the host's
`JsonBlockCodec`. The same `MilestoneBlock` renders an optional Markdown
fence when the host registers `foluma::milestone::milestoneBlock()`. A
`ViewBlock` must explicitly set `supportsNativeBlocks: true` if it knows
how to render and edit typed JSON properties. Old Markdown-only registrations
and legacy property maps cannot accidentally claim a native block.
