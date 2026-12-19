# Milestone 5 — Real Panes, Sidebar & Navigation

## Goal
Replace demo data with real asynchronous directory listings and live rclone
remotes.

## Delivered (`ui_panes.c`)
- **Async loading** — `cc_pane_navigate` runs `rclone lsjson TARGET`
  asynchronously. Stale loads are cancelled and ignored via a sequence number.
  Results are parsed with `cc_parse_lsjson`, sorted (folders first, then
  name), and rendered with icons, name, size, and friendly modified time.
- **Loading and error states** — summary shows "Loading…", errors show a
  dialog with the first error line plus full rclone output, and the pane
  summary reports "Could not load folder".
- **Navigation** — double-click opens folders; Up goes to the parent; typing a
  path and pressing Enter works. Local paths support absolute paths and `~`.
  Remote paths accept `remote:path` and switch remotes when the prefix is
  known. Remote path normalisation preserves absolute paths (important for
  local-backend remotes) while collapsing `.`/`..` and duplicate slashes.
- **Selection** — multi-select supported; the pane footer shows folder/file
  counts and total size; selecting items updates the status bar and active
  pane unless a transfer/preview is running.
- **Sidebar** — real remotes from `rclone listremotes --long`, friendly type
  labels, icon per backend kind, count badge, empty/loading placeholders, and
  selection handling that preserves the current remote path on reload.
  Clicking a remote selects it as the active pane and shows "Showing X:".
- `+ Add remote` opens the Add remote dialog.

## Result
Verified browsing local directories, navigating by path entry, double-click
navigation into remote folders, remote selection, refresh preserving paths,
and error reporting for invalid remote paths.

## Screenshot
![Main window](screenshots/main-window.png)
