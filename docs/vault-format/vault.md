# Vault layout and `project.json`

What a vault folder holds, how Astali recognises one, and the project file. Board files are in
[kanban.md](kanban.md) and [other-boards.md](other-boards.md), which also covers decisions and
templates; the change history is in [history.md](history.md). How the files are written (key order,
formatting, IDs, timestamps, atomic writes) is in [serialization.md](serialization.md).

Sources: Astali 1.x, `src/lib/vault.ts`, `src/lib/types.ts`, `src/lib/store.ts`,
`src/lib/tags.ts`, `src/lib/util.ts`, `src/lib/color.ts`, `src/lib/decisions.ts`,
`src/lib/glossary.ts`, `src/lib/vault-guide.md` (the vault's `AGENTS.md`),
`src-tauri/src/vaultfs.rs`, `src-tauri/src/gitignore.rs`, `src-tauri/src/mcp.rs`.

## 1. Layout

```text
<vault>/
  AGENTS.md                            guide for agents and people editing the files by hand
  .astali/
    vault.json                         marks the folder as a vault
    history.jsonl                      change history (see history.md)
    templates/<slug>-<id>.json         kanban board templates (see other-boards.md)
  <project-folder>/
    project.json
    boards/<slug>-<id>.json            one file per board, every kind
    decisions/d<number>-<id>.json      one file per decision (see other-boards.md)
    .cache/github-issues.json          issue cache, regenerated on sync
```

- **Project folders** are the vault's direct subfolders whose name does not start with `.`
  and that hold a readable `project.json`. The folder name is free: the project's identity is its
  `id`, not its folder. A subfolder without `project.json`, or with one that isn't valid JSON, is
  skipped silently.
- **Board files** are the `*.json` files directly in `boards/`. Subfolders and other extensions
  are ignored, so a leftover `<name>.tmp~` (serialization.md §8) is never read as a board.
- **Folders are created on demand.** A project may have no `boards/` or `decisions/` folder: that
  means no boards or no decisions, not an error.
- `.cache/` is written by the issue sync only. 2.x reads it and must never treat it as part of the
  project's data (it can be deleted at any time and is often git-ignored).

## 2. Vault detection

A folder **is a vault when `.astali/vault.json` exists and is a file** (`vaultfs::is_vault`). Its
contents are not checked: `{}` is enough.

`.astali/vault.json`:

| Field | Type | Notes |
| --- | --- | --- |
| `schemaVersion` | integer | `1` |
| `createdAt` | timestamp | |
| `app` | string | `"Astali"` |
| `name` | string, optional | The vault's display name. Absent or blank: the vault goes by its folder's name. Written trimmed |

Unknown fields are kept: renaming the vault rewrites the file with only `name` changed
(`vault.ts::writeVaultName`). An empty name removes the field.

### Setting a folder up as a vault (`ensureVault` / `vaultfs::ensure_vault`)

When a folder is opened (UI) or created as a vault (MCP `create_vault`):

1. If `.astali/vault.json` is missing, write `{ schemaVersion: 1, createdAt, app: "Astali" }`
   (plus `name` from MCP, if given).
2. Write `AGENTS.md` if it is missing, **or** if it starts with the line `# Astali vault` and its
   text (CRLF folded to LF) differs from the current guide. An `AGENTS.md` that does not start
   with that heading belongs to someone else and is never touched.

2.x must not regenerate `AGENTS.md` with a different text than 1.x: the two would rewrite it back
and forth. Until 2.x changes the format, it ships 1.x's guide byte for byte, or leaves the file
alone. (Open question for when 2.x adds fields: whose guide wins.)

### Finding a vault near a folder (`find_vault_near`)

Used by the CLI / MCP server started inside a repository. From `start`, for each folder going up:

1. The folder itself, if it is a vault.
2. Otherwise its direct subfolders that are vaults, sorted by path; the first one wins.
3. Stop after the repository root: the nearest ancestor holding a `.git` entry (folder **or**
   file, so worktrees and submodules count). Outside any repository only `start` itself is
   searched (steps 1–2 once).

Nearest wins; never above the repository root.

## 3. `project.json`

| Field | Type | Written by 1.x | Notes |
| --- | --- | --- | --- |
| `schemaVersion` | integer | always | `1` |
| `id` | id | always | Identity of the project |
| `name` | string | always | |
| `description` | string | always | `""` when none |
| `color` | Color | always | §5 |
| `repos` | RepoRef[] | always | Linked repositories, in the order the user added them |
| `tagColors` | object | always | Tag (lowercase, trimmed) → Color. `{}` when none |
| `decisionCharLimit` | integer | always | 50–5000, default 500 |
| `glossaryCharLimit` | integer | not by MCP `create_project` | 50–5000, default 300 when missing (§4) |
| `boardOrder` | id[] | always | §3.2 |
| `boardGroups` | BoardGroup[] | only when non-empty | §3.3 |
| `archivedAt` | timestamp | only while archived | §3.4 |
| `createdAt` | timestamp | always | |
| `updatedAt` | timestamp | always | Bumped on every change to the project file |

### 3.1 RepoRef

`{ owner, repo, provider? }`.

- No `provider` (or anything but `"gitlab"`): GitHub. `owner` is the user or organisation.
- `provider: "gitlab"`: `owner` is the group path, which may nest (`"group/sub"`).
- `provider` is written only for GitLab. Vaults from before GitLab support never have it.

The **repository key** used everywhere else (issue refs, label sources, view rules, the issue cache)
is `owner/repo` for GitHub and `gitlab:owner/repo` for GitLab (`util.ts::repoKey`).

### 3.2 `boardOrder`

The sidebar's boards, top to bottom, by id. It lists **only** active, non-glossary boards:

- Archived boards are removed when archived and appended at the end when restored.
- The glossary board is never in it (older 1.x versions put it there; opening the project removes
  it).
- A board found on disk but missing from the list (made by another app or by hand) is appended.

Readers must tolerate a list that breaks these rules: ids of boards that no longer exist, the
glossary, archived boards, duplicates. 1.x sorts boards by their position in the list; boards not
in it go last, ordered by `createdAt` (`store.ts::orderedBoards`). 2.x does the same.

1.x's UI **repairs** the list (drops archived boards and the glossary, appends missing boards) when
a project is opened or its board files change, and writes the result. 2.x should do the same, so
the two never rewrite the list against each other.

### 3.3 `boardGroups`

Sidebar groups of boards, one level deep. Absent when there are none (the key is removed, never
written as `[]`).

`BoardGroup`: `{ id, name, boardIds: id[], collapsed?: true }`

- A group is shown where its first board (in `boardOrder` order) is; its boards are shown in
  `boardOrder` order, not `boardIds` order.
- A board is in at most one group. Adding it to a group removes it from the others.
- Deleting a group keeps its boards, ungrouped.
- `name` is trimmed, `"Group"` when blank.
- `collapsed` is only written while the group is collapsed (`true`); expanding removes it.
- `boardIds` can name archived or deleted boards; readers skip them.

### 3.4 Archived projects

A project with a string `archivedAt` is archived: listed apart, out of reach of every MCP tool
but `restore_project`. Its folder and files stay where they are. Restoring removes `archivedAt`.

Anything but a string, including `null` (an undo of an archive leaves `"archivedAt": null`
behind), means **not archived** (`vault.ts::normalizeProject`).

### 3.5 Making a project

`createProject` (UI): the folder is `slugify(name)` (serialization.md §7), or `<slug>-2`,
`<slug>-3`… if that folder exists. It writes `project.json` and a first kanban board `Main` with
columns `To Do` (slate), `Doing` (blue), `Done` (emerald), and `boardOrder: [<main board id>]`.

## 4. Repairs on load

1.x never rejects a project file it can parse. It fills in or fixes fields
(`normalizeProject`) and keeps every field it does not know. 2.x applies the same rules, so both
versions see the same project:

| Field | Missing or invalid becomes |
| --- | --- |
| `id` | a new id |
| `name` | `"Untitled project"` |
| `description` | `""` |
| `color` | `"violet"` (a hex color is normalized, §5) |
| `repos` | `[]` when not an array |
| `tagColors` | entries with a blank key or an invalid color dropped; keys trimmed and lowercased |
| `decisionCharLimit` | 500 unless an integer in 50–5000 |
| `glossaryCharLimit` | 300 unless an integer in 50–5000 |
| `boardOrder` | `[]` when not an array |
| `archivedAt` | dropped unless a string |
| `createdAt`, `updatedAt` | now |
| `schemaVersion` | `1` |

A repair is in memory only. 1.x writes the file when something changes, not because it was
repaired on load, and 2.x must not either: opening a vault must not touch it.

A missing `glossaryCharLimit` is normal, not damage: projects made by 1.x's MCP server don't have it
until the limit is set. 2.x uses 300 for it, and leaves it out when it saves the project, until the
user sets a limit.

Projects are listed most recently updated first (`updatedAt`, descending).

## 5. Colors

A Color is one of:

- a preset key: `slate`, `violet`, `blue`, `cyan`, `emerald`, `lime`, `amber`, `orange`, `rose`,
  `pink`;
- a hex color written `#rrggbb` in lowercase.

Readers also accept `#rgb`, a missing `#`, uppercase and surrounding spaces, and normalize them to
`#rrggbb` (`color.ts::normalizeHex`). Anything else is invalid and falls back to the field's
default.

Preset values, for display only (the file stores the key):

| Key | Hex |
| --- | --- |
| slate | `#94a3b8` |
| violet | `#a78bfa` |
| blue | `#60a5fa` |
| cyan | `#22d3ee` |
| emerald | `#34d399` |
| lime | `#a3e635` |
| amber | `#fbbf24` |
| orange | `#fb923c` |
| rose | `#fb7185` |
| pink | `#f472b6` |

## 6. Tags

Tags are the project's own labels: `Task.labels`, `Note.tags`, `Term.tags`, `Decision.tags`.
They are not GitHub or GitLab labels.

- Compared **case-insensitively after trimming** (`tagKey(t) = t.trim().toLowerCase()`).
  `toLowerCase` is full Unicode lowercasing.
- Stored as typed. Lists may hold two spellings of the same tag, and readers must tolerate that.
- `tagColors` keys are tag keys. A tag without an entry gets a color derived from its name
  (hue = fold of `h = (h * 31 + code unit) % 360` over the key's UTF-16 code units, then
  HSL(h, 70 %, 58 %)). This color is computed, never stored.

## 7. Invariants

What a well-formed vault satisfies. A reader must not crash or drop data when one is broken; it
repairs on load where 1.x does (§4, kanban.md §7) and otherwise reports a diagnostic and goes on.

1. `.astali/vault.json` exists.
2. Project ids are unique in the vault. Board ids are unique in their project.
3. A project's folder name does not start with `.`.
4. `boardOrder` holds each active, non-glossary board once, and nothing else (§3.2).
5. A board is in at most one `boardGroups` entry.
6. A project has at most one glossary board.
7. `decisionCharLimit` and, when present, `glossaryCharLimit` are integers in 50–5000.
8. Every Color is a preset key or a lowercase `#rrggbb`.
9. `archivedAt`, when present, is a timestamp.
10. `.cache/` is never written except by the issue sync.
