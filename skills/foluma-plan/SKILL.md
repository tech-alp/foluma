---
name: foluma-plan
description: Write or update a Foluma plan, a Markdown file with tasks, stages, dependencies and optional Kanban and Plan Map views that the Foluma editor opens. Use when the user asks for a Foluma plan or to add tasks to one.
---

Foluma opens ordinary Markdown. A plan adds one JSON fence and one marked section per task.
The `foluma` CLI checks a file exactly as the editor reads it.

## Before you start

Run `command -v foluma`. If it fails, stop and tell the user to build Foluma or put the
`foluma` CLI on PATH. Do not guess the format without the checker.

Run `foluma capabilities --json`. Use only the view types it lists, with the `example` it gives.

## Format

Copy the structure of [references/example.md](references/example.md). Rules:

1. One fence that opens with ` ```foluma ` and holds the plan JSON. Put it before the first task
   section. Required keys: `schemaVersion` (1), `documentId`, `blockId`, `type` (`foluma.plan`),
   `title`, `tasks`.
2. IDs (`documentId`, `blockId`, task, stage and subtask IDs) match `[A-Za-z0-9_-]{1,64}`.
3. Each task in JSON has `id`, `status` (`todo`, `doing` or `done`), `note` (string, may be empty)
   and `reviewed` (boolean). Optional: `stage` (an ID from `stages`), `dependsOn` (task IDs, no
   cycles), `subtasks` (`id`, `title`, `done`).
4. Each task also has exactly one section in the Markdown: a `#` or `##` heading with the task
   title, and on the very next line `<!-- foluma-task:ID -->`. The text below it, up to the next
   `#` or `##` heading, is the task description. Use `###` or deeper for headings inside a task.
5. JSON tasks and Markdown sections must match one to one. The title lives only in the heading.
6. A view is an opening and closing line pair with nothing between them, for example
   `{{kanban source="main"}}` then `{{/kanban}}`. `source` is the plan's `blockId`. Put views
   outside task sections, separated from other text by blank lines. Views read the same tasks;
   never repeat task data in them.
7. Other Markdown (paragraphs, lists, tables, code, images) may go anywhere outside the fence.

## Check

After every write, run `foluma check FILE.md`. It prints `FILE.md: ok, N tasks, M views` or one
error per line, with a line number when it has one. Fix each error and run it again until the
file passes. Do not report the plan as done before it passes.

When you update an existing plan, keep its `documentId`, `blockId` and task IDs, and keep the
user's text that you were not asked to change.
