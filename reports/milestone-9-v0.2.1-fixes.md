# Milestone 9 — Symlink Warnings, Disabled-API Recovery & v0.2.1

This maintenance milestone addresses issues reported after the 0.2.0 Google
Drive release and prepares version **0.2.1**.

## Fixes

- **Symlink warning suppression** — every listing, sync preview, and
  transfer command now includes `--skip-links`:
  - pane load: `rclone lsjson TARGET --skip-links`
  - sync preview stage 1: `rclone sync SRC DST --dry-run -v --use-json-log --skip-links`
  - sync preview stage 2: `rclone lsjson DST -R --files-only --skip-links`
  - transfer stage: copy/move/sync with `--skip-links`
  rclone keeps its default safe behavior of skipping symlinks without
  following them, and no longer writes `Can't follow symlink without
  -L/--copy-links` warnings into command output or preview details.
- **Disabled Google API detection** — `cc_google_api_disabled_message()` in
  `parse.c` detects messages such as `Google Drive API has not been used in
  project PROJECT before or it is disabled` and disabled Photos Library API
  messages, extracts or builds the Cloud Console API URL, and returns a
  friendly explanation.
  - `ui_dialogs.c` uses it in generic error dialogs and adds an **Open API
    page** button.
  - `gdrive_wizard.c` keeps a newly signed-in remote when `rclone lsd`
    fails only because the API is disabled, shows the API button and note,
    and **Retry** re-runs verification without another browser sign-in.
- **Broader sign-in error detection** — `cc_is_auth_error()` also matches
  `error 401`, `invalid credentials`, and `autherror`.
- **Screenshot removal** — `reports/screenshots/rclone-picker.png` and all
  references to it were removed because the picker showed personal files.

## Verification

- Clean Meson/Ninja build of version **0.2.1** (`warning_level=2`) with zero
  warnings.
- Helper tests passed, including new coverage for disabled Drive/Photos API
  messages, project extraction, console URL handling, and additional 401
  detection.
- Direct rclone 1.60.1-DEV checks confirmed `--skip-links` is accepted by
  `lsjson`, `copy`, `move`, and `sync`; local symlinks are skipped with zero
  symlink warnings.
- `appstreamcli validate --no-net` and `desktop-file-validate` passed.
