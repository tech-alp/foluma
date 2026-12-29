---
name: foluma-plan
description: Write or update a Foluma plan, a Markdown file with tasks, stages, dependencies and optional Kanban and Plan Map views that the Foluma editor opens. Use when the user asks for a Foluma plan or to add tasks to one.
---

Foluma opens ordinary Markdown. A Foluma plan adds task metadata and optional views.

1. Locate the `foluma` executable. Use a known absolute path if it is not on PATH.
   If you cannot find the CLI, stop and say you cannot verify the plan.
2. Run `foluma capabilities --json`. Use only the view types listed in
   `plugins[].blocks[]` of the `foluma.plan` plugin and follow their examples.
3. Write or update the plan. Read [Plan format](references/plan-format.md) for the
   schema and see the [worked website relaunch example](references/website-relaunch-example.md)
   for a complete plan. When editing, preserve existing document, block and task IDs
   and leave unrelated text unchanged.
4. Run `foluma check FILE.md`. Address the reported errors and check again. Do not
   report the plan as validated unless the check passes.

For a new document, choose an ID listed in `capabilities.templates` when a
starter fits. Read `foluma templates skill ID`, and use
`foluma templates new ID` to start an architecture review, implementation plan,
or API flow with a fresh document ID. Run `foluma check` on the finished file.
