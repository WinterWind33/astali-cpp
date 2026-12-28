# Plan, notes and glossary boards; decisions; board templates

The rest of a vault's data files. Plan, notes and glossary boards are board files: the fields every
board has are in [kanban.md](kanban.md) §1, and only what each kind adds is here. Decisions and
templates are files of their own. How the files are written is in
[serialization.md](serialization.md).

Sources: Astali 1.x, `src/lib/types.ts`, `src/lib/vault.ts`, `src/lib/plan.ts`, `src/lib/notes.ts`,
`src/lib/glossary.ts`, `src/lib/decisions.ts`, `src/lib/templates.ts`, `src/lib/store.ts`,
`src-tauri/src/plan.rs`, `src-tauri/src/glossary.rs`, `src-tauri/src/mcp.rs`,
`src/lib/vault-guide.md`.

## 1. Rules shared by these entities

- **"Always" with an empty value.** Text fields are `""` and lists are `[]` when empty, never left
  out. The fields marked *nullable* have no value when `null` or missing. 2.x always writes `color` and
  `decision`, as `null` when empty, and leaves an empty `replacedBy` out (serialization.md §4).
- **Lengths** are counted in Unicode **code points**, not bytes or UTF-16 units (Rust
  `chars().count()`, JS `[...s].length`).
- **A length limit never makes a file invalid.** It is checked when text is edited. Text over the
  limit (written under a higher one) loads normally and may stay or shrink, but not grow.
- **`issues`** is a list of IssueRef (kanban.md §5.1). On load, entries without a string `repo` and a
  numeric `number` are dropped.
- **`decision` / `replacedBy`** hold a decision's `number` (§5), not its `id`. A number that names no
  decision is kept.
- **Unknown fields** are kept at every level: plan, step, item, question, note, term, decision.

## 2. Plan boards

`kind: "plan"`. An implementation plan: ordered steps with nested checklists, and open questions.
The board has `columns: []`, `tasks: {}` and a `plan` object.

> **Stray `doneColumn`.** 1.x's MCP `create_plan` starts from a kanban board and empties its
> columns, so the plans it makes carry a `doneColumn` naming a column that never existed. It means
> nothing. 2.x ignores it and keeps it, like an unknown field. Notes boards made with `create_board`
> have it too, and so do glossaries made by the MCP server.

**Plan**

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `goal` | string | always | Markdown. What the plan is for |
| `issues` | IssueRef[] | always | |
| `steps` | Step[] | always | In order. The app numbers them from 1; the number is not stored |
| `questions` | Question[] | always | |
| `notes` | string | always | Markdown. Known limits and anything else |

**Step** `{ id, title, notes, items }`: `notes` is Markdown, `items` is Item[].

**Item**

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `id` | id | always | Unique in the plan |
| `text` | string | always | Inline Markdown |
| `state` | string | always | `"todo"`, `"done"`, `"skipped"` |
| `reason` | string | always | Why it was skipped. The MCP server clears it when the state becomes anything else |
| `decision` | integer or `null` | always | *Nullable.* The decision it led to |
| `children` | Item[] | always | Nested items, to any depth |

**Question**

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `id` | id | always | |
| `text` | string | always | |
| `answer` | string | always | `""` until answered |
| `resolved` | boolean | always | Independent of `answer`: either can be set without the other |
| `decision` | integer or `null` | always | *Nullable* |

Computed, never stored:

- **Progress** counts every item at every depth, parents included. `done` and `skipped` both count
  as resolved. An item's state does not depend on its children's.
- **The current step** is the first one with an unresolved item. A step without items is never
  current.

Plans can be imported from and exported to Markdown (`plan.rs::from_markdown`, `to_markdown`). That
is a feature of the app and its MCP server, not part of the file format, and is specified with it.

### 2.1 Repairs on load

| What | Becomes |
| --- | --- |
| Missing `plan` | an empty plan |
| `goal`, `notes`, `title`, `text`, `reason`, `answer` not a string | `""` |
| `steps`, `questions`, `items`, `children` not an array | `[]` |
| Step, item or question without an `id` (or with `""`) | a new id |
| `state` not `"done"` or `"skipped"` | `"todo"` |
| `resolved` not `true` | `false` |
| `decision` not a number | no value |

## 3. Notes boards

`kind: "notes"`. Post-its placed freely on an endless board. `columns: []`, `tasks: {}`, plus:

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `notes` | Note[] | always | **Bottom to top**: a later note is drawn over an earlier one |
| `noteLimit` | integer | always | 20–5000, default 280. Most characters of a note's `title` + `description` |

**Note**

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `id` | id | always | Unique in the board |
| `title` | string | always | |
| `description` | string | always | Markdown |
| `tags` | string[] | always | The project's tags (vault.md §6) |
| `issues` | IssueRef[] | always | |
| `color` | Color or `null` | always | *Nullable.* No value: §3.1 |
| `x`, `y` | integer | always | Top-left corner in pixels at 100 % zoom. **May be negative** |
| `createdAt`, `updatedAt` | timestamp | always | |

- The size of a note is not stored: the width is fixed (220 px in 1.x) and the height follows the
  content.
- Array order is data. 1.x's UI moves a dragged note to the end, on top of the others. The MCP
  server changes `x`/`y` in place and leaves the order alone.
- 1.x's UI does not bump a note's `updatedAt` when it is only moved. The MCP server bumps it on
  every edit. 2.x follows the UI.

### 3.1 Color

A note without a color is shown in the color of its **first tag** (vault.md §6), or in plain yellow
(`#f2c94c`) when it has no tags. That color is computed and never written into `color`: the note has
to follow its tag when the tag's color changes.

### 3.2 Repairs on load

| What | Becomes |
| --- | --- |
| `notes` not an array | `[]` |
| `noteLimit` not an integer in 20–5000 | 280 |
| `id` missing or `""` | a new id |
| `title`, `description` not a string | `""` |
| `tags` | entries that aren't strings, or are blank, dropped |
| `color` invalid | no value |
| `x`, `y` | rounded to an integer; `0` when not a finite number |
| Missing timestamps | now |

## 4. Glossary

`kind: "glossary"`. The terms, acronyms and names a project uses. `columns: []`, `tasks: {}`, plus
`terms: Term[]`, **in the order they were added** (the app sorts them when showing them).

**Term**

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `id` | id | always | |
| `term` | string | always | Trimmed, one line. Unique in the glossary (§4.1) |
| `definition` | string | always | Markdown. Limited by the project's `glossaryCharLimit` |
| `tags` | string[] | always | The project's tags |
| `source` | string | always | A URL, or any text such as a book and page. `""` when none |
| `createdAt`, `updatedAt` | timestamp | always | |

- **A project has at most one glossary.** Its file is made with the first term; until then the
  project has none, which is not an error. If a vault holds several (two people each made one before
  syncing), 2.x loads them all, uses the first in the order of vault.md §3.2 and reports a
  diagnostic for the others.
- It is never in `boardOrder` (vault.md §3.2) and never archived (kanban.md §1.1).

Repairs on load: `terms` not an array → `[]`; `id`, tags and timestamps as for notes; `term`,
`definition`, `source` not a string → `""`.

### 4.1 Comparing terms

Two terms are the same when their keys are equal. The two 1.x implementations **differ**:

- **TS** (`glossary.ts::termKey`): NFKD, drop U+0300–U+036F, trim, lowercase.
- **Rust** (`glossary.rs::term_key`): trim, lowercase, then a fixed table of accented Latin letters.
  It does no normalization, so it takes `é` typed as `e` + U+0301, or the ligature `ﬁ`, as different
  from `é` and `fi`.

2.x follows the TS rule. Duplicates can still be found in a file (two people adding the same term
before syncing). Readers keep both and report a diagnostic; they never merge or drop one.

## 5. Decisions

`<project>/decisions/d<number>-<id>.json`, one file each. Why something in the code is the way it is.

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `schemaVersion` | integer | always | `1` |
| `id` | id | always | |
| `number` | integer | always | From 1. Shown as `D-<number>` |
| `title` | string | always | One line |
| `why` | string | always | Markdown |
| `rejected` | string | always | The alternative not taken, and why not. `""` when none |
| `about` | string[] | always | The code it explains: classes, functions, paths |
| `tags` | string[] | always | The project's tags |
| `issues` | IssueRef[] | always | |
| `replacedBy` | integer or `null` | always | *Nullable.* Number of the decision that replaced this one |
| `createdAt`, `updatedAt` | timestamp | always | |

- **`why` + `rejected` together** are limited by the project's `decisionCharLimit`.
- **Numbering.** A new decision gets the highest number in the project + 1. So deleting the newest
  decision frees its number, and references to it (`D-12` in code, `decision`, `replacedBy`) may
  come to mean another one.
- **Numbers can collide.** Two people adding a decision before syncing both get the same number; the
  files don't conflict, because their names also hold the `id`. Readers load both, tell them apart by
  `id`, and report a diagnostic. 2.x never renumbers by itself.
- A decision never replaces itself. The MCP server refuses it.
- The file name is made when the decision is created. As with boards, the content is the authority
  and the name found on disk is kept (serialization.md §7).

Repairs on load:

| What | Becomes |
| --- | --- |
| Missing `id` | a new id |
| `number` not a number above 0 | `0` (shown as `D-0`) |
| Missing `title` / `why` / `rejected` | `"Untitled decision"` / `""` / `""` |
| `about`, `tags` | entries that aren't strings dropped; `[]` when not an array |
| `replacedBy` not a number | no value |
| Missing timestamps | now |

## 6. Board templates

`.astali/templates/<slug>-<id>.json`: a kanban board's columns, settings and optionally its tasks,
usable by every project of the vault. Only kanban boards can be saved as templates.

| Field | Type | Notes |
| --- | --- | --- |
| `schemaVersion` | integer | `1` |
| `id` | id | Of the template |
| `name` | string | Trimmed. Unique in the vault, ignoring case |
| `board` | object | `description`, `columns`, `tasks` always; `doneColumn`, `autoArchive`, `autoDone` when the board has them. Same types as kanban.md §2–§5 |
| `createdAt`, `updatedAt` | timestamp | |

`board` has no `id`, `name`, `kind`, `archive` or timestamps of its own.

**Saving.** Column and task ids are copied from the board. Without tasks, `tasks` is `{}` and every
`taskIds` is `[]`. With tasks, each one loses `links`, `mergeRequest`, `milestone`, `epic` and every
`more…` list; `issue` and `dueDate` have no value; checklist items become unchecked. Saving under a
name that exists (ignoring case) **replaces** that template: same `id`, file name and `createdAt`.

**Using.** The new board gets a new `id`, and new ids for its columns and tasks. `taskIds` and
`doneColumn` are mapped to them. Tasks get new timestamps and are cleaned again as above, since the
file may have been edited by hand. Checklist item ids are copied as they are.

**Loading.** A file without a non-empty `name`, or whose `board.columns` is not an array, is skipped.
1.x's UI also skips one without an `id`, the MCP server does not; 2.x follows the UI. The contents
are not repaired on load: the board made from the template is (kanban.md §7).

Templates are not recorded in the history ([history.md](history.md) §2), so saving over one or
deleting it can't be undone.

## 7. Invariants

What well-formed files satisfy. As in kanban.md §8, a reader repairs what the sections above cover,
and otherwise reports a diagnostic and goes on.

1. Plan, notes and glossary boards have `columns: []` and `tasks: {}`.
2. Step ids, item ids (at any depth) and question ids are unique in their plan; note ids in their
   board; term ids in their glossary.
3. `state` is `"todo"`, `"done"` or `"skipped"`. `reason` is `""` unless the item is skipped.
4. `noteLimit` is an integer in 20–5000. `x` and `y` are integers.
5. A project has at most one glossary, and no two of its terms have the same key (§4.1).
6. Decision ids and numbers are unique in the project, and numbers start at 1.
7. `replacedBy` names another decision of the project.
8. A decision's file is `d<number>-<id>.json`, with the `number` and `id` it holds.
9. Template names are unique in the vault, ignoring case. A template's tasks have no `links`,
   references, due date or checked items.
