# Milestone 4 — Settings & rclone Discovery

## Goal
Find rclone reliably on Linux and Windows and remember a user-selected path.

## Delivered
- **`settings.c`** — stores the rclone executable path in
  `~/.config/cloudcopy/settings.ini` (GLib user config directory; group
  `cloudcopy`, key `rclone_path`) using `GKeyFile`.
  - `cc_settings_load_rclone()`
  - `cc_settings_save_rclone()`
- **Discovery order** (`main.c`):
  1. Saved setting from the config file (if still usable).
  2. `rclone` found on `PATH` via `g_find_program_in_path`.
  3. File picker dialog (`cc_rclone_picker_show`) when rclone cannot be found.
- On Linux, executability is checked; on Windows, the file is checked as a
  regular file.
- The chosen path is saved and the application immediately loads local files
  and remotes.
- The status bar right side shows `rclone: <path>` or `rclone not found`.
- Refresh re-runs discovery if rclone has gone missing.

## Delivered in `ui_dialogs.c`
- **Locate rclone** dialog: explanatory text, `GtkFileChooserWidget`, inline
  validation message ("Choose the rclone executable."), Cancel and "Use this
  file" actions. Cancel reports `NULL` so the app stays usable with a clear
  status message.

## Result
Tested with `PATH` stripped of rclone: the picker appeared on startup.
With rclone on `PATH`, `/usr/bin/rclone` was detected and displayed in the
status bar.

## Screenshot
The rclone picker screenshot was removed because it exposed personal files from the author's home directory.
