# Fixture vaults

Small vaults for the `astali-core` tests. The format is described in
[docs/vault-format](../../../docs/vault-format/vault.md).

They were made with the published Astali 1.x app, so their bytes are what it really writes: mostly
with its MCP server, and with its UI for what the server can't make (the view board and the template
in `full/`). None is a copy of a real vault. Don't edit or reformat them by hand, except for the damage
listed under `broken/`. `.gitattributes` turns line ending conversion off for this folder.

Tests must copy a vault to a temporary folder before writing to it.

## `minimal/`

`create_vault`, `create_project`, `create_task`: one project, its `Main` kanban board, one task.

## `full/`

| Where | What it covers |
| --- | --- |
| `everything/project.json` | hex color, GitHub and GitLab repositories, tag colors, both length limits, a board group |
| Board `Main` | a task with every field, checklist, links within and across boards, task archive, WIP limit, label column (closed issues shown), tag column |
| Board `Café board` | file name with an accent dropped by the 1.x Rust slugifier, `autoArchive`, `autoDone`, in a sidebar group |
| Board `Old board` | archived board |
| Board `Example plan` | every item state, nested items, a step without items, open and answered questions, decision references |
| Board `Post-its` | a note with every field and negative `x`, a note without a color |
| Board `Test view only board` | view board with two query columns, one label rule each. **Made in the UI**: keys in insertion order |
| Glossary | a term with every field, a term with only a name |
| Decisions | D-1 replaced by D-2 |
| `.astali/templates/` | `Main` saved as a template with its tasks. **Made in the UI**: keys in insertion order |
| `archived-project/` | archived project |

The label column needed one `sync_issues`. The `.cache/` folder it leaves is git-ignored, and tests
must not depend on it. The GitLab references name a project that does not exist, which is valid: a
reference may point at something that is not in the cache.

## `broken/`

Made as a valid vault, then damaged by hand:

| File | Damage | Expected (docs/vault-format) |
| --- | --- | --- |
| `invalid-project-json/project.json` | cut after 100 bytes | the folder is skipped |
| `missing-project-json/project.json` | deleted | the folder is skipped |
| `broken-files/boards/invalid-json-*.json` | cut after 200 bytes | diagnostic, the other boards load |
| `broken-files/boards/orphan-task-*.json` | the task's id removed from `taskIds` | the task goes to the first ordinary column |
| `broken-files/decisions/d2-*.json` | cut after 80 bytes | diagnostic, D-1 loads |

`broken-files` also holds an intact board (`Main`) and an intact decision (D-1). `boardOrder` still
names the unreadable board.
