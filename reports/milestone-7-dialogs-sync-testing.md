# Milestone 7 — Dialogs, Sync Preview, Testing & Packaging

## Goal
Finish all dialogs, enforce dry-run preview before sync, verify the app at
runtime, and package documentation/reports.

## Delivered (`ui_dialogs.c`)
- **About** — logo, name, version 0.1.0, and exact disclaimer text.
- **Error dialog** — title, message, and scrollable monospace "rclone output"
  details.
- **Add remote** — remote name + type combo (Google Drive, Amazon S3,
  OneDrive, Dropbox, Local folder, WebDAV, SFTP, GCS, B2, Azure Blob, Box,
  pCloud, MEGA), validation (required, no `:`, `/`, `\`, spaces, leading `-`,
  or duplicate names), async `rclone config create NAME TYPE`, spinner/status
  while waiting, cancel kills the child, success refreshes remotes and selects
  the new remote, failure shows inline + error dialog.
- **Sync preview** — counts for Uploads / Updates / Deletes, red warning banner
  when deletions will occur, green info banner when there are no changes,
  TreeView of Action / Path / Size, OK disabled when empty, "Sync now" button
  (red when destructive) starts the real sync, Cancel discards.
- **New folder** — validated name, Enter confirms, calls callback.
- **Delete confirmation** — destructive wording, warning banner, list of
  affected items (up to 12 shown), red Delete button.
- **Locate rclone** — file chooser with validation and Cancel handling.

## Sync safety flow
1. `rclone sync SRC DST --dry-run -v --use-json-log` (logs on stderr).
2. `rclone lsjson DST -R --files-only` to distinguish updates from uploads.
3. `cc_parse_preview` builds the preview.
4. Preview dialog shown; real sync only after user confirms.

## Packaging & docs
- `README.md` with overview, features, build/run instructions (Linux and
  Windows MSYS2), usage, project structure, license.
- `LICENSE` (MIT).
- `run.txt` and `reports/run.txt`.
- `reports/` with milestone reports, test report, and screenshots.

## Result
All dialogs were exercised at runtime; the complete build compiles with
`-Wall -Wextra` (`warning_level=2`) without warnings. See `test-report.md`.

## Screenshots
- [Sync preview](screenshots/sync-preview.png)
- [Add remote](screenshots/add-remote.png)
- [Delete confirmation](screenshots/delete-confirm.png)
- [Error dialog](screenshots/error-dialog.png)
- [About](screenshots/about-dialog.png)
- [New folder](screenshots/new-folder.png)
