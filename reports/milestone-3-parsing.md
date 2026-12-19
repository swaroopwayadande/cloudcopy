# Milestone 3 — Parsing Layer

## Goal
Turn rclone output into structured data for the panes, sidebar, transfer bar,
and sync preview.

## Delivered (`parse.c`, using json-glib)
- **`cc_parse_lsjson`** — parses `rclone lsjson TARGET` into a `GPtrArray` of
  `FileEntry` (name, size, modification time, directory flag). Handles empty
  output and reports invalid JSON through `GError`.
- **`cc_parse_remotes`** — parses `rclone listremotes --long` lines of the form
  `name: type` into `Remote` objects; also provides friendly backend labels
  through `cc_backend_label` (e.g. `local` → "Local folder", `drive` →
  "Google Drive").
- **`cc_parse_log_line`** — parses `--use-json-log` JSON lines, extracting log
  level, message, and the `stats` object (`bytes`, `totalBytes`, `speed`,
  `eta`, `transfers`, `totalTransfers`, `has_eta`).
- **`cc_parse_preview`** — parses dry-run sync JSON logs:
  - `skipped: "copy"` → **Update** if the path exists in the destination
    `lsjson -R --files-only` listing, otherwise **Upload**.
  - `skipped: "delete"` → **Delete** for a file.
  - `skipped: "remove directory"` → **Delete** for a directory.
  - Sorts each list (uploads, updates, deletes) and builds a `PreviewResult`
    with counts and item kinds.
- **`cc_preview_free`** and **`cc_preview_kind_label`** manage preview memory
  and labels ("Upload", "Update", "Delete").

## Result
Verified against real rclone 1.60.1-DEV output for lsjson, listremotes,
JSON stats lines, and dry-run sync logs (copy/delete/remove directory).
