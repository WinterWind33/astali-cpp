# Documentation

## Vault format

Astali 2.x reads and writes the same vaults as Astali 1.x, so the two versions can share a
vault. These documents specify that format: what is on disk, and how Astali writes it.

| Document | Contents |
| --- | --- |
| [Vault layout and `project.json`](vault-format/vault.md) | Folder layout, vault detection, `.astali/vault.json`, `AGENTS.md`, the project file (board order, groups, archive), colors, tags, repairs on load, invariants |
| [Board files: kanban and view boards](vault-format/kanban.md) | Fields every board has, columns and their sources (label, tags, query), the done column, the task archive, tasks, multi-links, links between tasks, view boards, repairs on load, invariants |
| [Plan, notes and glossary boards; decisions; templates](vault-format/other-boards.md) | Plan steps, items and questions, notes, glossary terms and how they are compared, decision files and numbering, board templates, length limits, repairs on load, invariants |
| [Change history and undo](vault-format/history.md) | The `history.jsonl` log: what is recorded, entries and changes, merging, trimming, purging deleted projects, undo and its conflicts, invariants |
| [Serialization rules](vault-format/serialization.md) | Who writes each file in 1.x, key order, text format, optional fields, IDs, timestamps, file names, atomic writes, and what the round-trip test checks |
