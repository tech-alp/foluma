# Foluma plan format

See the [worked website relaunch example](website-relaunch-example.md).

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
7. To ask the user to choose, write a [question](question-format.md). It may stand in a task
   section, with a `###` heading, or outside the fence.
8. Other Markdown (paragraphs, lists, tables, code, images) may go anywhere outside the fence.
