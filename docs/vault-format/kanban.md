# Board files: kanban and view boards

The board file shared by every board kind, and in full the two kinds built from columns: kanban
boards and view boards. Plan, notes and glossary boards reuse the common part (§1) and are
described in [other-boards.md](other-boards.md). Project files and the vault layout are in
[vault.md](vault.md). How the files are written is in [serialization.md](serialization.md).

Sources: Astali 1.x, `src/lib/types.ts`, `src/lib/vault.ts`, `src/lib/labelColumns.ts`,
`src/lib/tags.ts`, `src/lib/links.ts`, `src/lib/taskRefs.ts`, `src/lib/viewBoards.ts`,
`src/lib/store.ts`, `src-tauri/src/mcp.rs`, `src/lib/vault-guide.md`.

## 1. The board file

`<project>/boards/<slug>-<id>.json`. The file name comes from the board's name **when the board is
created** and never changes, not even when the board is renamed. Readers use the `id` inside the
file and keep the file name they found (serialization.md §7).

Fields common to every kind:

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `schemaVersion` | integer | always | `1` |
| `id` | id | always | Unique in the project |
| `name` | string | always | |
| `description` | string | always | `""` when none |
| `kind` | string | not for kanban | Absent: kanban. `"plan"`, `"notes"`, `"glossary"`, `"view"` |
| `columns` | Column[] | always | `[]` for plan, notes and glossary boards |
| `tasks` | object | always | Task id → Task. `{}` for every kind but kanban |
| `archivedAt` | timestamp | only while archived | §1.1 |
| `createdAt` | timestamp | always | |
| `updatedAt` | timestamp | always | |

Fields of one kind only:

| Field | Kind | Section |
| --- | --- | --- |
| `doneColumn`, `autoArchive`, `autoDone`, `archive` | kanban | §4 |
| `viewRules`, `viewSort`, `viewFirstMatch` | view | §6 |
| `plan` | plan | [other-boards.md](other-boards.md) §2 |
| `notes`, `noteLimit` | notes | [other-boards.md](other-boards.md) §3 |
| `terms` | glossary | [other-boards.md](other-boards.md) §4 |

A `kind` this version does not know is read as a kanban board by 1.x (it falls through to the
kanban branch of `normalizeBoardBody`). 2.x should instead keep such a board untouched and
read-only, so it is not rewritten in a shape the newer app does not expect.

### 1.1 Archived boards

A board with a string `archivedAt` is in the project's boards archive: hidden from the sidebar,
from task moves and links, and from every MCP tool but `restore_board`. Its file, tasks and task
archive stay as they are, and it is left out of `boardOrder` (vault.md §3.2). Restoring removes
`archivedAt`.

- Anything but a string, `null` included, means not archived.
- **The glossary is never archived**: `archivedAt` on a glossary board is ignored (and dropped on
  load by 1.x's UI).

## 2. Column

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `id` | id | always | Unique in the board |
| `name` | string | always | |
| `color` | Color | always | vault.md §5 |
| `wipLimit` | integer or `null` | always | Most tasks the column should hold. Advisory: shown, never enforced |
| `collapsed` | `true` | only while collapsed | Shown as a narrow strip. Expanding removes the key |
| `taskIds` | id[] | always | The column's cards, top to bottom |
| `source` | ColumnSource or `null` | always | §3. `null`: an ordinary column |

Column order in `columns` is the order on screen, left to right.

## 3. Column sources

A column with a `source` is filled from somewhere other than its `taskIds`. A **computed column**
shows cards it does not hold: its `taskIds` is always `[]`, and it never takes tasks.

| `source.kind` | Computed | Used on |
| --- | --- | --- |
| `"label"` with `deletedAt: null` | yes | kanban |
| `"label"` with `deletedAt` set | no: ordinary column | kanban |
| `"tags"` | yes | kanban |
| `"query"` | yes | view only |
| anything else (from a newer version) | no | kept as it is, nothing acts on it |

### 3.1 LabelSource

A live view of the cached issues carrying a **GitHub** label.

| Field | Type | Notes |
| --- | --- | --- |
| `kind` | `"label"` | |
| `repo` | repository key | `owner/repo` |
| `labelId` | integer | GitHub's label id, which survives renames |
| `name` | string | The label's name at the last sync |
| `showClosed` | boolean | Also show closed issues and merged or closed pull requests |
| `deletedAt` | timestamp or `null` | When the label was found deleted on GitHub |

While live (`deletedAt` is `null`):

- The cards are the cached issues of `repo` carrying the label (by `labelId`; by `name` in old
  caches without label ids), open ones first, then most recently updated first.
- After each sync the column's `name` and `color` follow the label (`color` becomes `#` + the
  label's hex).

When a sync finds the label deleted, the column is **frozen**: each issue it showed becomes an
ordinary task of the board, listed in `taskIds`, the name becomes
`<name> (label deleted on GitHub)`, the color `#8b949e`, and `deletedAt` is set. From then on it
is an ordinary column.

On load, a `"label"` source without a string `repo` and a numeric `labelId` is invalid and becomes
`null` (an ordinary column). Missing `name` → `"label"`, `showClosed` → `false` unless `true`,
`deletedAt` → `null` unless a string.

### 3.2 TagSource

A live view of the board's own tasks carrying some tags. The tasks stay in their own columns.

| Field | Type | Notes |
| --- | --- | --- |
| `kind` | `"tags"` | |
| `tags` | string[] | Trimmed, as typed. Matched case-insensitively (vault.md §6) |
| `match` | `"any"` or `"all"` | `any`: one of the tags is enough. `all`: every one of them |

- Shows the tasks of the board's other ordinary columns that match, in board order (column by
  column, top to bottom). Tasks in the done column, in other tag columns' (empty) lists and in the
  archive are left out. An empty `tags` list shows nothing.
- Dropping a task on the column adds tags to it: the missing ones for `all`, the first one for
  `any` (when it doesn't already match).
- On load: blank and duplicate tags (by tag key) are dropped, the rest trimmed; `match` is `"any"`
  unless `"all"`. A `"tags"` source whose `tags` is not an array becomes `null`.

### 3.3 QuerySource

`{ kind: "query", rules: Rules }`. Only on view boards (§6).

## 4. Kanban boards

### 4.1 Kanban-only fields

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `doneColumn` | column id | whenever the board has an ordinary column | §4.2 |
| `autoArchive` | `true` | only when on | A task moved into the done column is archived at once (`from` = the done column) |
| `autoDone` | `true` | only when on | A task whose linked issue closes moves to the done column by itself, at the next sync |
| `archive` | ArchivedTask[] | only when non-empty | §4.3 |

`autoArchive` and `autoDone` are only ever written as `true`; turning one off removes the key.
Readers treat anything but `true` as off.

### 4.2 The done column

The column where finished work ends up: the progress bar counts its tasks, a task in it does not
block anything (§5.4), and `autoArchive` / `autoDone` act on it.

```text
own   = columns that are not computed (§3)
done  = the column of `own` whose id is doneColumn, else the last column of `own`, else none
```

So an absent `doneColumn`, one naming a column that is gone, or one naming a computed column, all
fall back to the last ordinary column.

1.x's UI **writes `doneColumn` explicitly** on every save (its D-3), so adding or moving columns
can't change which one is done. A file that has no `doneColumn` gets one the next time 1.x's UI
saves it. 2.x does the same.

> **1.x inconsistency.** The UI counts `"query"` columns as computed, the MCP server
> (`mcp.rs::view_column`) does not. It only matters on a kanban board holding a query column,
> which neither writer creates. 2.x follows the UI.

### 4.3 Task archive

Finished tasks put away from the board, **newest first**.

`ArchivedTask`: `{ task: Task, from: column id, at: timestamp }`

- An archived task is in no column and not in `tasks`. It still counts as done.
- `from` is the column it left. Restoring puts it back there if that column still exists
  (otherwise in the first ordinary column), at the top. Restoring is refused when that column is
  an auto-archiving done column, since the task would be archived again at once.
- Links to an archived task are kept (§5.4), so restoring brings them back.
- The key is removed when the archive becomes empty.

## 5. Task

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `id` | id | always | Same as its key in `tasks` |
| `title` | string | always | |
| `description` | string | always | Markdown. `""` when none |
| `priority` | string | always | `none`, `low`, `medium`, `high`, `urgent` |
| `labels` | string[] | always | The task's tags (vault.md §6). Not GitHub labels |
| `dueDate` | `YYYY-MM-DD` or `null` | always | A local date, no time or zone |
| `issue` | IssueRef or `null` | always | §5.1 |
| `mergeRequest` | IssueRef or `null` | when set (UI may write `null`) | GitLab MR or GitHub PR |
| `milestone` | IssueRef or `null` | when set (UI may write `null`) | |
| `epic` | EpicRef or `null` | when set (UI may write `null`) | GitLab only |
| `moreIssues` | IssueRef[] | only when non-empty | §5.2 |
| `moreMergeRequests` | IssueRef[] | only when non-empty | |
| `moreMilestones` | IssueRef[] | only when non-empty | |
| `moreEpics` | EpicRef[] | only when non-empty | |
| `color` | Color | only when set | Card background. Absent (or `null`): plain card |
| `checklist` | ChecklistItem[] | always | `{ id, text, done }`, in display order |
| `links` | TaskLink[] | only when non-empty | §5.4 |
| `createdAt` | timestamp | always | |
| `updatedAt` | timestamp | always | Bumped on every change to the task |

Which of these 2.x writes as `null` vs leaves out is decided in serialization.md §4.

### 5.1 References to GitHub and GitLab

- **IssueRef** `{ repo, number }`: `repo` is a repository key (vault.md §3.1), `number` the issue
  or MR number (GitLab: the per-project iid). The same shape is used for merge requests and
  milestones (`number` = the milestone number).
- **EpicRef** `{ group, iid }`: `group` is `gitlab:<group path>`, `iid` the epic's iid in that
  group.

A ref is a pointer: its title, state and labels come from the issue cache, never from the task.
A ref whose item is not in the cache stays valid.

### 5.2 Several links of one kind

A task can link several issues, MRs, milestones and epics. **The first one stays in its own field**
(`issue`, `mergeRequest`, `milestone`, `epic`) and the others go to the matching `more…` list, so
a reader that knows only the single field (older 1.x versions) still finds the first (1.x D-24).

- Read a kind as `[first, ...more]`, skipping a `null` or non-object first.
- No duplicates within a kind. Milestones: at most one per repository (`repo`). Epics: at most one
  per group (`group`).
- When the first is removed, the next one moves up into the single field.
- When none is left: `issue` becomes `null`; the other single fields are removed (the UI may write
  `null`). A `more…` list is removed when it would be empty.

### 5.3 Task placement

Every task in `tasks` is listed in **exactly one** ordinary column's `taskIds`, and every id in a
`taskIds` names a task in `tasks`. The order of `taskIds` is the card order.

### 5.4 Links between tasks

`TaskLink`: `{ type: "blocks" | "relates", board: board id, task: task id }`

- A link is **stored once**, on the task it starts from. `blocks` is stored on the blocker;
  "blocked by" is read back from the other task. `relates` is stored on either side and read from
  both.
- `board` is the other task's board, the task's own board for a link within it. Links can cross
  boards of the same project, never projects.
- **A pair of tasks has at most one link.** Linking two tasks replaces whatever link they had,
  in either direction.
- A task never links to itself.
- `links` is removed when empty.
- A link whose other task no longer exists is **skipped when read**, not an error. Links to other
  boards are left in the file even when broken, so undoing a deletion there brings them back.
  Links within the board to a task that is gone (and not archived) are dropped when the board is
  saved (`links.ts::pruneLinks`).
- When a task moves to another board, links pointing at it are updated to the new board id.
- A task is **blocked** while one of its blockers is not finished. A blocker is finished when it
  is in its board's done column, or archived (an archived task is not in `tasks`, so it is skipped
  like a missing one).

## 6. View boards

`kind: "view"`. A view-only board: it stores rules, and the app computes its cards from the
project's cached GitHub and GitLab items. It never holds tasks.

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `viewRules` | Rules | always | Every card passes these, on top of its column's |
| `viewSort` | `"updated"`, `"created"`, `"title"` | always | Default `"updated"` |
| `viewFirstMatch` | `true` | only when on | A card shows only in the first column it matches. Absent: in every one |
| `columns` | Column[] | always | Each with a QuerySource; `taskIds: []` |
| `tasks` | `{}` | always | |

`doneColumn`, `autoArchive`, `autoDone` and `archive` are not used on view boards.

### 6.1 Rules

| Field | Type | Notes |
| --- | --- | --- |
| `repos` | repository key[] | Empty: every repository of the project |
| `type` | `"issues"`, `"merge"`, `"both"` | `merge`: merge requests and pull requests |
| `state` | `"open"`, `"closed"`, `"all"` | |
| `githubLabels` | LabelRule | Only GitHub items |
| `gitlabLabels` | LabelRule | Only GitLab items |
| `milestone` | PresenceRule | |
| `epic` | PresenceRule | Only GitLab items: GitHub has no epics |
| `assignees` | string[] | One of them must be assigned. Empty: no requirement |
| `authors` | string[] | One of them must be the author. Empty: no requirement |

- **LabelRule** `{ names: string[], match: "any" | "all", exclude: string[] }`. Empty `names`: no
  requirement. An item carrying any of `exclude` fails.
- **PresenceRule** `{ mode: "any" | "has" | "none" | "is", names: string[] }`. `any`: no
  requirement; `has`: has one; `none`: has none; `is`: its title is one of `names`.
- All string comparisons are case-insensitive.

The matching itself (which items pass, the host-side queries for repositories past the sync cap)
belongs to the view-board feature, not to the file format, and is specified with it.

### 6.2 Repairs on load

1.x rebuilds rules field by field (`viewBoards.ts::normalizeRules`): string lists are trimmed,
blanks and duplicates dropped; an unknown enum value becomes its default (`type` `"both"`, `state`
`"all"`, `match` `"any"`, `mode` `"any"`, `viewSort` `"updated"`). Columns without a query source
are dropped from a view board.

> **1.x loses data here.** Rebuilding the rules drops any field 1.x does not know, so a rule added
> by a newer version is lost when 1.x saves the board. 2.x keeps unknown fields in rules like
> everywhere else (serialization.md §4).

## 7. Repairs on load

Like the project (vault.md §4), 1.x never rejects a board it can parse. In memory, it repairs
(`vault.ts::normalizeBoard`). 2.x applies the same rules, and keeps unknown fields:

| What | Becomes |
| --- | --- |
| Missing `id` / `name` / `description` | new id / `"Board"` (`"View"`, `"Plan"`, `"Notes"`, `"Glossary"` by kind) / `""` |
| Missing timestamps | now |
| Column: missing `id`, `name`, `wipLimit` | new id, `"Column"`, `null` |
| Column: invalid `color` | `"slate"` |
| Column: `collapsed` not truthy | key removed |
| Column: invalid source | `null` (§3) |
| Computed column with tasks in `taskIds` | `taskIds` emptied (the tasks then count as orphans, below) |
| `taskIds` entry naming no task, or a task already listed in an earlier column | dropped |
| Task in `tasks` but in no column (orphan) | appended to the first ordinary column (or the first column if there is none) |
| Task both in `tasks` and in `archive` | stays on the board; the archive entry is dropped |
| Archive entry without `task.id` | dropped |
| Archive entry: missing `from` / `at` | `""` / now |
| Task: key of `tasks` differs from its `id` | the key wins |
| Task: missing `title`, `description`, `priority`, `labels`, `dueDate`, `issue`, `checklist` | `"Untitled"`, `""`, `"none"`, `[]`, `null`, `null`, `[]` |
| Task: `links` entry without a valid `type`, string `board` and string `task` | dropped |
| Task: invalid `color` | removed |
| Plan, notes, glossary, view board | `columns` → `[]` (view: only query columns kept), `tasks` → `{}` |
| `archivedAt` not a string, or on a glossary | removed |

As for projects, repairs stay in memory until the board is saved for another reason. Loading
never writes.

## 8. Invariants

What a well-formed board file satisfies. A reader repairs what §7 covers and otherwise reports a
diagnostic and goes on.

1. The file is `<slug>-<id>.json` in `boards/`, and holds that `id`. (The slug is free: never
   recomputed, serialization.md §7.)
2. Column ids are unique in the board; task ids are unique in the project.
3. Each key of `tasks` equals its task's `id`.
4. Every task is in exactly one ordinary column's `taskIds`, once; every `taskIds` entry names a
   task in `tasks` (§5.3).
5. Computed columns (§3) have `taskIds: []`.
6. An archived task is in no column and not in `tasks`. `archive` is newest first.
7. `doneColumn`, when present, names an ordinary column (else it falls back, §4.2).
8. A link is stored once, on the task it starts from; a pair of tasks has at most one link; no task
   links to itself; links stay within the project (§5.4).
9. The first link of each kind is in the single field; `more…` lists hold only the rest, with no
   duplicates, one milestone per repository and one epic per group (§5.2).
10. Empty optional lists (`links`, `archive`, `more…`, `boardGroups`) are left out, never `[]`.
    Flags (`autoArchive`, `autoDone`, `viewFirstMatch`, `collapsed`) are `true` or absent.
11. Plan, notes and glossary boards have `columns: []` and `tasks: {}`. View boards have
    `tasks: {}` and only query columns.
12. A glossary board never has `archivedAt`, and a project has at most one glossary.
13. `dueDate` is `YYYY-MM-DD`. Timestamps follow serialization.md §6.
