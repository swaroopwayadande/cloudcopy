# Milestone 6 — Transfer Engine & Toolbar Actions

## Goal
Implement real file operations through rclone with progress, cancel support,
and safe defaults.

## Delivered (`main.c`)
- **Transfer engine** — sequential per-item rclone jobs using
  `cc_rclone_run`. Supports modes `copy`, `move`, `sync`, `delete`, `mkdir`.
  - Copy/Move/Sync arguments:
    `copy|move|sync SRC DST --use-json-log --stats 1s --stats-log-level NOTICE`
  - Delete: `deletefile SRC --use-json-log` for files, `purge SRC
    --use-json-log` for folders.
  - Mkdir: `mkdir SRC --use-json-log`.
- **Transfer bar** — shows title, item detail, overall progress bar, percent,
  speed, ETA, and Cancel. Progress is derived from JSON stats lines. The bar
  is hidden when idle.
- **Cancel** — requests cancellation, updates the button to "Cancelling…",
  and force-exits the running rclone child. Panes refresh after cancellation.
- **Error handling** — first JSON error line or first stderr line becomes the
  dialog message; full stderr is shown in a scrollable monospace details view.
- **Copy/Move** — transfers selected items from the active pane (or the pane
  with a selection) to the other pane. Folders go to `DST/name` so the folder
  name is preserved; files go to the destination directory.
- **Sync…** — runs a dry-run preview first (see milestone 7) and only starts
  the real sync after confirmation. Sync direction is active pane → other pane.
- **Delete** — always requires confirmation; builds file/folder items and
  calls the delete confirmation dialog.
- **New folder** — validates name in dialog and runs `mkdir` in the active
  pane.
- **Refresh** — reloads local pane and remotes, blocking during active
  transfers or previews.
- **Window close** — if a transfer is running, cancels it and closes after the
  child exits; otherwise cancels loads and exits cleanly.

## Result
Verified copy of a file, cancel of a large copy (child killed, status
"Transfer cancelled", panes refreshed), folder creation, and deletion with
confirmation.
