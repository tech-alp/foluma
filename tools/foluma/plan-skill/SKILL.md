---
name: foluma-plan
description: Write and review a Foluma Markdown plan with optional Kanban and Plan Map views.
---

Run `foluma capabilities --json`. Use only advertised types and examples.
Keep the existing Markdown task sections and top-level Foluma plan metadata.
For a working document see `tests/fixtures/explicit-plan-views.md`.
Each view is an empty opening/closing pair separated from adjacent Markdown by
blank lines and outside task sections. Use the plan metadata's `blockId` as
the source. Both views read the same tasks; never duplicate task data.
Without a supported view, write ordinary Markdown.
