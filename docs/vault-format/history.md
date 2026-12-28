# Change history and undo

`.astali/history.jsonl` records every change made to a vault through Astali, with enough data to
reverse it. This document specifies the log's format, when entries are written, merged and removed,
and what undo does. The files it describes are in [vault.md](vault.md), [kanban.md](kanban.md) and
[other-boards.md](other-boards.md).

Sources: Astali 1.x, `src-tauri/src/history.rs`, `src-tauri/src/plan.rs`, `src-tauri/src/notes.rs`,
`src-tauri/src/glossary.rs`, `src-tauri/src/lib.rs`, `src/lib/store.ts`.

## 1. The file

- JSON Lines: one entry per line, compact JSON with sorted keys, each line ending in `\n`. UTF-8, no
  BOM (serialization.md §3).
- **Oldest first.** New entries are appended.
- A missing file is an empty history.
- **Lines that aren't valid JSON are skipped** when reading, and kept when the file is rewritten to
  drop a project (§6).
- Both the app and the MCP server write it, from separate processes and **without a lock**.

Recording is best effort. The data file is written first, the entry after, and a failure to record
never fails the write. So the log can miss a change, and must never be used to rebuild the vault.

## 2. What is recorded

Every write or removal done through Astali, by path relative to the vault:

| Path | Recorded as |
| --- | --- |
| `<dir>/project.json` | project |
| `<dir>/boards/<file>.json` | board, every kind |
| `<dir>/decisions/<file>.json` | decision |
| `<dir>` (removal only) | project deletion |

`<dir>` must not start with `.`. Everything else is not recorded: `.astali/` (vault name,
templates), `.cache/`, `AGENTS.md`, other files. Neither are edits made outside Astali, by hand or by
a git pull.

A write is recorded by comparing the file **before and after** (§4). No difference, no entry. The
fields that never make a difference by themselves are:

| Object | Ignored fields |
| --- | --- |
| Project | `id`, `schemaVersion`, `boardOrder`, `createdAt`, `updatedAt` |
| Board | `id`, `schemaVersion`, `createdAt`, `updatedAt` (`columns`, `tasks`, `archive` have their own ops) |
| Column | `id`, `taskIds` (moves have their own op) |
| Task | `id`, `createdAt`, `updatedAt` |
| Decision | `id`, `schemaVersion`, `createdAt`, `updatedAt` |

So reordering boards in the sidebar is not in the history, while changing `boardGroups` is.

If the old file is missing **or isn't valid JSON**, the write is recorded as a creation.

## 3. Entry

| Field | Type | Present | Notes |
| --- | --- | --- | --- |
| `id` | id | always | |
| `t` | integer | always | Unix time in milliseconds. Used for every time comparison |
| `at` | timestamp | always | The same moment, for people |
| `by` | string | always | `"app"` or `"mcp"` |
| `client` | string | MCP, when known | Client name from `initialize`, e.g. `"claude-code"` |
| `tool` | string | MCP | Tool that made the change, e.g. `"move_task"` |
| `undoes` | entry id | undo only | The entry this one reverses |
| `project` | `{ id, name }` | always | As named after the change |
| `board` | `{ id, name }` | board changes | As named after the change |
| `changes` | Change[] | always | Never empty |

One entry is one write of one file. An action that writes two files makes two entries, and they are
undone separately. 2.x writes the same `by` values: 1.x merges and filters by them.

**Absent optional fields are left out; `null` inside `changes` is not.** See §4.1.

## 4. Changes

Each change has an `op`. In the tables, *place* means `column` (id), `columnName` and `index`. They
are `null`, `null` and `0` when the task was in no column.

### 4.1 Updates and field diffs

| `op` | Other fields |
| --- | --- |
| `project.update` | `id`, `name`, `before`, `after` |
| `board.update` | `name`, `before`, `after`, `summary` (§4.3) |
| `column.update` | `id`, `name`, `before`, `after` |
| `task.update` | `id`, `title`, `before`, `after` |
| `decision.update` | `id`, `number`, `title`, `before`, `after` |

`before` and `after` hold only the top-level fields that changed, whole (a new checklist item stores
both checklists). **Both have the same keys.** A field missing from the file is stored as `null`.

- A missing field and a `null` one are equal, so going from one to the other is not a change.
- The `null`s here are data. 2.x must **not** apply the omit rule (D-12, serialization.md §4) inside
  `before` and `after`: undo goes through the keys of `before`, and a key left out would never be
  reverted.
- `name`, `title` and `number` are the values after the change.

> **1.x only does this at the top level.** Deeper down, a missing field and `null` are different. The
> nullable fields inside a compared value are `Note.color`, `decision` of plan items and questions, and
> `deletedAt` of a label source. If 2.x left them out, in a shared vault:
>
> 1. 1.x's UI would write the `null`s back at its next save, and its entry would also list every note,
>    step or question that gained one.
> 2. Undo in 1.x could report a **false conflict**: a note recorded with `"color": null` and since
>    saved without it no longer equals the recorded `after` (§7.2).
>
> So **2.x always writes these fields**, as `null` when empty (D-13, serialization.md §4). Files edited
> by hand can still lack them, so 2.x treats missing and `null` as equal **at every depth** when it
> diffs and when it undoes.

### 4.2 Everything else

| `op` | Other fields |
| --- | --- |
| `project.create` | `project`. After restoring a deleted project, also `boards` (as below) |
| `project.delete` | `dir`, `project`, `boards: [{ file, board }]`, `decisions: [{ file, decision }]` |
| `board.create`, `board.delete` | `file`, `board` |
| `decision.create`, `decision.delete` | `file`, `decision` |
| `column.create`, `column.delete` | `column` (without `taskIds`), `index` |
| `column.move` | `id`, `name`, `from`, `to` (indexes) |
| `task.create`, `task.delete` | `task`, *place* |
| `task.move` | `id`, `title`, `from`, `to`: each `{ column, name, index }` |
| `task.archive` | `entry` (ArchivedTask), `archiveIndex`, `onBoard`, *place* it left |
| `task.restore` | `entry`, `archiveIndex`, *place* it went to |
| `task.purge` | `entry`, `archiveIndex` |

- `project`, `board`, `decision`, `task` and `entry` are full copies of the data. `boards` and
  `decisions` are sorted by file name.
- `onBoard` is `true` when the task was on this board before it was archived. It is `false` when it
  arrived already archived, e.g. moved from another board into an auto-archiving done column.
- `task.purge` is a task leaving the archive without coming back to the board.
- 1.x can't undo an `op` it doesn't know (it reports a conflict). 2.x must not add ops to this file;
  2.x-only data has its own files (D-10).

### 4.3 Compact lists and `summary`

In a `board.update`, four lists are stored **by reference**: `notes`, `terms`, `plan.steps` and
`plan.questions`. An element that is equal in `before` and `after` is replaced by its bare id in both:

```json
"before": { "notes": ["k3sbxu42d7", { "id": "ry44kgl56e", "title": "Old", "…": "…" }] },
"after":  { "notes": ["k3sbxu42d7", { "id": "ry44kgl56e", "title": "New", "…": "…" }] }
```

Order is kept, so a reordering is recorded too (then every element is a bare id). Logs from before
this rule hold full elements, and readers must accept both.

`summary` is a line of text saying what changed inside those lists. It is **stored**, because 1.x
shows it as the entry's headline without computing it again; without it the headline is empty. It is
present when:

1. `after` has `plan`; or else
2. every key of `after` is `notes` or `noteLimit`; or else
3. `terms` is the only key of `after`.

The text is the first line of the change's description, plus `and N more change(s)`:

| Board | Lines, in order | When there are none |
| --- | --- | --- |
| Plan | `Edited the goal`, `Edited the notes`, `Changed the linked issues`; steps `Added step “…”`, `Renamed step “…” → “…”`, `Edited the notes of “…”`, `Removed step “…”`; items `Added`, `Checked`, `Skipped`, `Unchecked`, `Edited`, `Removed “…”`; questions `Asked`, `Resolved`, `Reopened “…”`, `Edited the question “…”`, `Removed the question “…”` | `Reordered the plan` |
| Notes | `Set the note length limit to N`; per note `Added`, `Renamed`, `Edited`, `Changed the tags of`, `Changed the linked issues of`, `Changed the color of`, `Moved`, `Deleted note “…”` | `Rearranged the notes` |
| Glossary | Per term `Added`, `Renamed`, `Edited`, `Changed the tags of`, `Changed the source of`, `Deleted term “…”` | `Rearranged the glossary` |

Names are cut to 40 characters (60 in plans) with `…`. All other headlines are computed when shown
and are not part of the format: 2.x is free to word them its own way.

### 4.4 Order of changes in a board entry

Undo goes through the changes backwards, so their order matters:

1. `board.update`
2. `column.create`, `column.update`, `column.move`
3. `task.create`, `task.update`, `task.move`
4. `task.archive`, `task.restore`, `task.purge`, `task.delete`
5. `column.delete`

Columns are created before tasks land in them and deleted after tasks leave them.

**Moves are minimal.** For columns, and for the tasks that stayed in a column, a longest common
subsequence of the old and new order is taken as unmoved, and only the others get a move. Dragging
one card therefore records one `task.move`, not one per card it shifted. Creations, deletions and
archiving don't produce moves of their neighbours.

## 5. Merging with the last entry

Typing in a description saves every fraction of a second. A new entry **replaces the last one** when
all of these hold:

- both are `by: "app"`, with the same `project` (id and name) and the same `board` id;
- neither has `undoes`;
- the new `t` is at most **2 minutes** after the last one's;
- every change in both is an update (`….update`), and both have the same set of (`op`, `id`).

The merged entry:

- keeps the last entry's `id`, and takes everything else from the new one, `t` included. So a long
  typing session stays one entry as long as no pause exceeds 2 minutes;
- for each change, the older `before` wins and the newer `after` wins, field by field. Bare ids
  (§4.3) are first resolved against the other entry, and the lists compacted again at the end;
- drops fields that are now equal in `before` and `after`, then changes with no fields left;
- has its `summary` computed again.

If no changes are left (a title changed and changed back), the last entry is removed and nothing is
written.

1.x only looks for the last entry in the final 1 MiB of the file: a longer last line is never merged
into.

> **1.x inconsistencies.**
>
> - To merge, it **truncates the file in place** and then appends, unlike every other rewrite. A
>   crash in between loses the last entry.
> - If the file doesn't end in `\n` (a crash while appending), the next entry is glued to the broken
>   line, and both are lost. **2.x writes a `\n` first** when the last byte isn't one.
> - Without a lock, an entry appended by another process between reading the last line and truncating
>   is lost. 2.x reads the last line and writes in one go, holding the file open, to keep that window
>   as small as it can.

## 6. Trimming and purging

**Trimming** keeps the log bounded. After an append that leaves the file over **4 MiB**:

1. Set aside the *restorable* lines: `project.delete` entries less than **30 days** old. If the rest
   is at most 4 MiB, stop.
2. Keep the newest **2 MiB** of the file, starting at the first whole line.
3. Keep the restorable lines from the part cut off, before it, in order.
4. Rewrite the file atomically (serialization.md §8).

So an entry can outlive the one it `undoes`. Readers ignore a reference to a missing entry.

**Purging** removes deleted projects for good once their 30 days are over. 1.x does it when its UI
opens a vault. A project is purged when all of these hold:

- its latest `project.delete` that wasn't undone is at least 30 days old. The time counts from
  `max(t, since)`, where `since` is when **this machine** first opened the vault with a version that
  purges (`deletedProjectsSince` in the app's config, not in the vault);
- no project in the vault has its id.

**Every** entry of that project is removed, not only the deletion, and the file rewritten atomically.
The user can also purge one deleted project right away: same rules, without the wait.

## 7. Undo

Undo applies the reverse of an entry to the **current** files, as a new change. It never rewinds the
log: the result is recorded as a new entry with `undoes` set. Undoing that entry is redo.

### 7.1 Which entries are undone

Going from the newest entry to the oldest: an entry not itself marked as undone marks the entry it
`undoes` as undone. So undoing an undo makes the original active again, and it can be undone again.

An entry that is undone, or no longer in the log, can't be undone.

### 7.2 Conflicts

An entry can be undone at any time, not only when it is the last. What was changed again since is a
**conflict**:

- By default any conflict stops the undo. Nothing is written, and the conflicts are returned.
- With *skip conflicts*, those parts are left as they are and the rest is undone. If nothing is left
  to undo, it fails.

Reversing an update sets each field of `before` back **only if the field's current value equals
`after`**; otherwise that field is a conflict. A `null` in `before` means the field had no value:
1.x writes `null` back, 2.x removes the field
(these are top-level fields, so D-12 applies).

For the compact lists (§4.3), bare ids on both sides are first replaced by the elements as they are
**now**. So editing note A, then note B, leaves the edit of A undoable, and B's edit is kept. The
list is still compared as a whole: a note added or removed since is a conflict.

### 7.3 Reversing each board change

Changes are reversed last to first. A run of consecutive `task.move`s is reversed together: all its
tasks leave their columns first, then go back at their old indexes, lowest first. One at a time, the
old indexes would point past tasks still out of place (e.g. after sorting a column). Indexes past
the end mean the end.

| `op` | Undo | Conflict when |
| --- | --- | --- |
| `column.create` | removes the column | it is gone, or has tasks |
| `column.delete` | puts it back at `index`, empty | a column with that id exists |
| `column.move` | moves it to `from` | it is gone |
| `task.create` | removes the task, **even if it was edited since** | it is gone from the board |
| `task.delete` | puts it back in its place, or in the first column if its column is gone | it is on the board, or the board has no columns |
| `task.move` | moves it to `from` | it is gone, is no longer in the `to` column, or the `from` column is gone |
| `task.archive` | takes it out of the archive, as it is there now; if `onBoard`, puts it back like `task.delete` | it is not in the archive, or already on the board |
| `task.restore` | puts it back in the archive at `archiveIndex`, with the edits made since | it is in the archive, or gone from the board |
| `task.purge` | puts it back in the archive at `archiveIndex` | it is in the archive or on the board |

**Auto-archiving done column.** No task is put back into the done column while the board has
`autoArchive`, since it would be archived again at once: that is a conflict. If the entry itself
changed `autoArchive`, the value it is being set back to is the one that counts.

> **1.x inconsistency.** "The first column" may be a computed column (kanban.md §3), which never
> holds tasks: the task would then disappear from view until the next load repairs it. 2.x uses the
> first **ordinary** column.

The file's `updatedAt` is set to now, as is that of each task whose fields were reverted.

### 7.4 Creations and deletions

These are alone in their entry, and succeed or fail as a whole. There is nothing to skip.

| `op` | Undo | Fails when |
| --- | --- | --- |
| `project.create` | deletes the project's folder | it is gone |
| `project.delete` | writes `project.json`, boards and decisions back into `dir`, or `<dir>-2`, `<dir>-3`… if that folder exists | a project with that id exists |
| `board.create` | deletes the board, and takes it out of `boardOrder` | it is gone |
| `board.delete` | writes the board back and adds it at the end of `boardOrder` | the project is gone, or a board with that id exists |
| `decision.create` | deletes the decision | it is gone |
| `decision.delete` | writes the decision back | the project is gone, or a decision with that id exists |

- Deletions made by undo are recorded with full copies too, so redo works.
- Projects, boards and decisions are found by the `id` **inside** their files, never by the recorded
  name.
- Only what the entry holds comes back with a project: the issue cache and any other file in its
  folder are lost.
- The change to `boardOrder` is not recorded. 1.x also adds a restored **glossary or archived board**
  to it, against vault.md §3.2 (its UI repairs that when the project is opened). 2.x doesn't.

### 7.5 Names read from the log are untrusted

A vault can come from someone else, and the log names the files undo writes. `dir` and every `file`
must be **one plain name**: not empty, not `.` or `..`, without `/`, `\`, `:` or NUL, and for files
ending in `.json`. All names of an entry are checked before anything is written. If one fails, undo
fails and nothing changes.

## 8. Invariants

1. Each line is one JSON object and ends in `\n`.
2. Entry ids are unique. Entries are in the order they were written; `t` can go backwards, when
   clocks differ or git merged two logs.
3. `changes` is never empty. Creations and deletions of files are alone in their entry.
4. `before` and `after` have the same, non-empty set of keys, and no field is equal in both.
5. A bare id in a compact list is in both `before` and `after`.
6. An entry with `undoes` is never merged into, or with, another.
7. No operation other than trimming, purging and merging changes a line already written.
