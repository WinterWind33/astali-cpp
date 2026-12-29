# Vault serialization rules

How Astali writes the vault's files to disk, so that 1.x and 2.x can share a vault
without churning each other's files in git.

Sources: Astali 1.x, `src/lib/fs.ts`, `src/lib/store.ts`, `src/lib/vault.ts`,
`src/lib/util.ts`, `src-tauri/src/vaultfs.rs`, `src-tauri/src/history.rs`, `src-tauri/src/mcp.rs`.

## 1. Who writes what in 1.x

1.x is a Tauri app with **two independent JSON writers**:

- **The UI (TypeScript).** It keeps the vault in memory, serializes with
  `JSON.stringify(data, null, 2) + "\n"` (`fs.ts::toJson`), debounces 250 ms, and sends the
  *text* to Rust's `write_text` command, which only writes it atomically and records history.
  Key order = **insertion order** of the JS objects.
- **Rust (MCP server, undo, history).** It reads files as an untyped `serde_json::Value`,
  edits them and writes them with `serde_json::to_string_pretty` + `"\n"`
  (`history::write_json`, `vaultfs::write_json`). `serde_json` is built **without
  `preserve_order`**, so objects are `BTreeMap`s: key order = **sorted by UTF-8 bytes**.

The format of a file therefore depends on who wrote it last:

| File | UI writes it | Rust writes it |
| --- | --- | --- |
| `.astali/vault.json` | yes (create, rename vault) | no (read only) |
| `AGENTS.md` (vault root) | yes (regenerated) | no |
| `<project>/project.json` | yes | yes (MCP `create_project`/`update_project`, undo) |
| `<project>/boards/<slug>-<id>.json` (every board kind) | yes | yes (MCP board/task/plan/notes/glossary tools, undo) |
| `<project>/decisions/d<n>-<id>.json` | yes | yes (MCP decision tools, undo) |
| `.astali/templates/*.json` | yes (save as template) | no (read only) |
| issue cache (`.cache/`) | yes | yes |
| `.astali/history.jsonl` | no | yes, only Rust (one compact `serde_json::to_string` line per entry, sorted keys) |

Only `.astali/history.jsonl` has one writer. Every shared file can be in either order.

## 2. Key order

**2.x writes every JSON object with its keys sorted**, recursively, by byte-wise comparison
of the UTF-8 key. This is the same order as 1.x's Rust writer.

- **Reading accepts any order.** A file is never rejected or reported for its key order: JSON
  objects are unordered (RFC 8259), and 1.x's UI legitimately writes insertion order.
- A file 1.x's UI wrote last is re-sorted the first time 2.x writes it. That is a one-time
  reordering diff, not a data change.
- Arrays keep their order. Array order is data (`taskIds`, `boardOrder`, …).

Implementation: `nlohmann::json` (not `ordered_json`). Its default object type is
`std::map<std::string, json>` with `std::less<>`. `std::char_traits<char>` compares as
`unsigned char`, so the order is byte-wise UTF-8: the same as serde's `BTreeMap<String, _>`,
non-ASCII keys (e.g. tag names in `tagColors`) included. `nlohmann::ordered_json` keeps
insertion order instead, and is not used for vault files.

## 3. Text format

Both 1.x writers agree on everything below, and nlohmann's `dump(2)` (v3.12) matches it:

| Rule | Value |
| --- | --- |
| Encoding | UTF-8, no BOM |
| Indent | 2 spaces; nested values on their own lines |
| Key/value separator | `": "` (colon + one space) |
| Empty object / array | `{}` / `[]` on one line |
| End of file | exactly one `\n` after the closing bracket |
| Line endings | `\n` on every OS. Files are written as bytes, never in text mode, so no CRLF on Windows |
| Non-ASCII (U+0080 and up) | written as raw UTF-8 bytes, never as `\uXXXX`: `é` stays `é` (`dump(2, ' ', false)`, i.e. `ensure_ascii = false`) |
| Escapes (ASCII only) | JSON requires escaping `"`, `\` and the ASCII control characters U+0000–U+001F (RFC 8259 §7). Written as `\"` `\\` `\b` `\f` `\n` `\r` `\t`, and every other control character as `\u00xx` with **lowercase** hex. Nothing else is escaped, `/` and U+007F included |
| Numbers | integers only (counts, limits, note `x`/`y` are rounded by the UI). If a float ever appears, flag it: serde, V8 and nlohmann format floats differently |

`history.jsonl` is the exception: one entry per line, compact (`dump()` with no indent,
i.e. no spaces after `:` or `,`), sorted keys, `\n` after each line.

## 4. Optional fields: omitted vs `null`

**2.x leaves an empty optional field out, instead of writing `null`** (D-12), except for the nested
fields below (D-13).

1.x's UI writes these fields as `null` when they're empty (`src/lib/types.ts`):

| Entity | Field |
| --- | --- |
| Board | `archivedAt` (undo of an archive leaves `null` behind) |
| Column | `wipLimit`, `source` |
| Task | `dueDate`, `issue`, `mergeRequest`, `milestone`, `epic`, `color` |
| Decision | `replacedBy` |

**Exception: nested fields are always written, as `null` when empty** (D-13):

| Entity | Field |
| --- | --- |
| Column source (label) | `deletedAt` |
| Plan item / question | `decision` |
| Note | `color` |

1.x's history compares the values holding these fields whole, and there a missing field is not equal
to `null`. Leaving them out would add noise to its entries and make its undo report false conflicts
([history.md](history.md) §4.1).

Reading:

- A missing field and `null` mean the same thing: no value.
- 1.x reads files without these fields fine. Its UI loader fills a missing field with `null`
  (`vault.ts::normalizeTask` / `normalizeBoardBody`, `plan.ts`, `notes.ts`,
  `decisions.ts::normalizeDecision`), and its Rust side reads `v["x"].is_null()`, which is
  true for a missing key.
- A file edited by both versions can switch between `null` and a missing field. Like the key
  order (§2), that is a formatting diff, not a data change.

**Unknown fields** (from a newer app version) are kept and written back as they were, `null`
values included. The omit rule only applies to fields 2.x knows about.

## 5. IDs

- 10 characters from `[0-9a-z]`.
- 1.x makes them two ways: the UI uses `crypto.getRandomValues` mod 36 (`util.ts::uid`), and
  Rust hashes a counter plus the current nanoseconds (`vaultfs::new_id`). Readers must not
  assume either generator.
- 2.x: any 10-char `[0-9a-z]` string, from an injectable RNG so tests are deterministic.

## 6. Timestamps

UTC ISO-8601 with exactly 3 fractional digits and `Z`: `2026-12-10T21:49:19.044Z`
(JS `toISOString()`, Rust `vaultfs::now_iso`). 2.x uses an injectable clock.

## 7. File names (`slugify`)

Board files are `<slug>-<id>.json`, decision files `d<number>-<id>.json`.

The two 1.x slugifiers **differ**:

- **TS** (`util.ts`) applies NFKD and strips diacritics first: `Café` → `cafe`.
- **Rust** (`vaultfs.rs`) has no normalization, so non-ASCII letters become `-`: `Café` → `caf`.

So 2.x must **never derive a file name from the content when loading**. It keeps the name it
found and uses the board's `id` as its identity. For new files 2.x follows the TS rule
(NFKD, strip combining marks, lowercase, runs of non-`[a-z0-9]` → `-`, trim `-`, at most
48 chars, empty → `untitled`).

## 8. Atomic writes

Same as `vaultfs::write_atomic`:

1. Create the parent folders.
2. Write the bytes to `<name>.tmp~` (the extension replaced, e.g. `main-abc.tmp~`), then flush
   and fsync.
3. Rename it over the target. On Windows this must replace an existing file
   (`MoveFileExW` with `MOVEFILE_REPLACE_EXISTING`).

The `.tmp~` name is part of the format, not a detail. 1.x's vault watcher skips paths ending in
`.tmp~` (`src-tauri/src/lib.rs`, `src/lib/store.ts`). So a 1.x app open on the same vault does
not react to 2.x's temporaries, and a temporary left behind by a crash is recognisable as one.

The file is opened in **binary** mode. In text mode, Windows would turn every `\n` into `\r\n`
(§3).

`history.jsonl` is appended in place. When it is trimmed or purged it is rewritten with the same
atomic procedure. Merging an entry into the last one is done in place too: the last line is
truncated and the merged one appended ([history.md](history.md) §5).

## 9. What the tests check

Data and formatting are tested apart (D-14): the data on every file, the formatting once, on the
one function that writes JSON.

**Round-trip, on every JSON file of the `minimal` and `full` fixture vaults.** Load the vault, write
every file back, and compare the parsed values:

```text
normalize_nulls(parse(written)) == normalize_nulls(parse(original))
```

`normalize_nulls` removes the `null` fields in the first table of §4, and adds the ones in the
exception table as `null` where they are missing. Nothing else. It is written in the test,
independently of the loader, so the test does not just repeat the code it checks.

- Key order, and `null` vs a missing field for the fields in §4, never fail a file.
- Any other difference fails: a lost, added or changed value, a dropped unknown field (or its
  `null`), a different array order. The test reports the file and the JSON pointers that differ
  (`nlohmann::json::diff`).
- nlohmann compares `1` and `1.0` as equal, so the test also checks that integers stay integers.

**Formatting, in unit tests of `write_json`.** Sorted keys (§2), and the text rules of §3: indent,
raw UTF-8, escapes, `\n` line endings, one newline at the end. For this to cover every file, all the
vault's `.json` files must be written through `write_json`.
