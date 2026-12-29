# Agent feedback protocol, version 1

Keep using `foluma poll SESSION` for feedback and `foluma reply SESSION` for
JSON on stdin. Old clients can still reply without a version. Echo the
`protocolVersion`, `planId`, `sessionId` and `requestId` when available.
Resend the same version 1 reply if its acknowledgement was lost; Foluma does
not create a second proposal. Legacy replies still reject repeats.

Use `foluma events SESSION --after 0` to read recent events. Save the
returned string `cursor` and use it in the next read. A read is non-blocking
and can safely be retried. Each event has a string `sequence`, routing IDs,
the Markdown document ID (empty for plain Markdown), and a revision:

- `feedback.submitted`: the user sent the feedback for the specified revision.
- `feedback.answered`: the agent answered without proposing an edit.
- `proposal.received`: validation passed and the proposal is available for review.
- `proposal.approved`: the user applied the edit; the revision now identifies
  the resulting in-memory document.
- `proposal.rejected` or `proposal.stale`: the edit was refused or the
  revision changed while the proposal/request was still pending.
- `document.saved`: the exact approved revision was written successfully to
  disk. Saving a different document or failed write does not emit the event.

The journal keeps up to 256 entries for each live agent session, even with
no client connected. If the cursor is older, the response includes
`historyLost: true`; do not infer missing events. Reloading the document or
closing the host ends the socket session and its journal.

## Mixed text and task edits

Instead of legacy `edits`, send a `changeSet` with version 1 in a protocol
version 1 reply. For example, put the requested text replacement first and
then move its task to the end of the in-progress column:

```json
{"protocolVersion":1,"planId":"…","sessionId":"…","requestId":"…","changeSet":{"version":1,"operations":[{"kind":"text","blockId":"b3","markdown":"New detail."},{"kind":"place","taskId":"a","status":"doing","beforeTaskId":""}]}}
```

- Text replacements may only use blocks supplied with the request and must
  come before task operations.
- `status` sets a task's status without moving the task. `place` sets its
  status and places it before an existing task of the target status, or
  at the end of that status column with an empty `beforeTaskId`.
- Change only tasks marked `editable` in the request's `taskOrder`. A target
  position may refer to another existing task, but cannot edit that task.
- Foluma validates the entire set at the request revision before showing
  it; Accept applies all changes or none, and Undo reverts the whole set.
  The approval and save events remain separate.
