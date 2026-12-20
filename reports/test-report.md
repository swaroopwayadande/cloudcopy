# CloudCopy Runtime Test Report

## Version 0.2.1 update (2026-12-21)
- Clean Meson/Ninja build of version **0.2.1** (`warning_level=2`) succeeded
  with zero warnings.
- Helper tests passed for existing coverage plus:
  - disabled Google Drive API and Photos Library API message detection,
    Google Cloud project extraction, and console enable-URL handling;
  - additional auth-error detection (`Error 401`, `invalid credentials`).
- Direct rclone 1.60.1-DEV checks confirmed `--skip-links` is accepted by
  `lsjson`, `copy`, `move`, and `sync`; local symlinks are skipped with zero
  symlink warnings in listing, dry-run preview, and transfer commands.
- `appstreamcli validate --no-net io.github.swaroopwayadande.cloudcopy.metainfo.xml`
  and `desktop-file-validate cloudcopy.desktop` passed.
- Removed `reports/screenshots/rclone-picker.png` and its references because
  the picker showed personal files.
- Still not interactively re-tested here: GUI click-through for the API
  disabled dialog/wizard Retry path and live Google OAuth sign-in.

## Version 0.2.0 update (2026-12-21)
- Clean Meson/Ninja build of version **0.2.0** (`warning_level=2`) succeeded
  with zero warnings.
- Helper tests passed for:
  - `rclone config dump` parsing, sorting, and shared-key detection;
  - Google client ID/secret validation and `installed` JSON import;
  - auth-error detection (`invalid_grant`, expired tokens, etc.);
  - token/client-secret redaction;
  - settings credential save/load/forget with `settings.ini` mode `0600`
    and settings directory mode `0700`, preserving `rclone_path`.
- rclone 1.60.1-DEV was tested directly: `RCLONE_DRIVE_CLIENT_ID` and
  `RCLONE_DRIVE_CLIENT_SECRET` act as runtime overrides but are not persisted
  by `config create`/`config update`; `config update … config_refresh_token=false`
  persists credentials without starting OAuth.
- New in 0.2.0: guided Google Drive/Google Photos wizard, JSON/manual OAuth
  credential entry, port 53682 pre-flight, cancellable sign-in, partial
  remote cleanup, friendly OAuth errors with redacted **Show details**,
  `rclone lsd` verification, optional `0600` saved credentials and Forget
  button, sidebar **Shared key** warning badge with **Use my own Google key**,
  **Reconnect** dialog for invalid/expired listings, and `config dump`-based
  remote discovery.
- Not yet interactively re-tested in this environment: GUI click-through
  (no display/Xvfb), live Google OAuth sign-in, and new screenshots for the
  Google Drive dialogs. See `milestone-8-google-drive-wizard.md`.

## Environment (original v0.1.0 runtime session)
- OS: Linux (x86_64), X11 display `:1`
- GTK: 3.24.49
- json-glib: 1.10.6
- rclone: 1.60.1-DEV (`/usr/bin/rclone`)
- Build: Meson + Ninja, C11, warning level 2
- Test config: `RCLONE_CONFIG=/tmp/opencode/testcfg/rclone.conf` with
  `local`-type remotes (`localtest`, `localtest2`, and later `mynew`)
- Test data: `/tmp/opencode/rc/psrc` and `/tmp/opencode/rc/pdst`

## Build verification
- Clean rebuild of all sources (`main.c`, `ui_panes.c`, `ui_dialogs.c`,
  `rclone.c`, `parse.c`, `settings.c`) succeeded with zero compiler warnings.
- Output binary: `build/cloudcopy`.

## Test matrix

| Area | Test | Result |
| --- | --- | --- |
| Startup | Launch with rclone on PATH and remotes configured | PASS — local home listed, sidebar shows remotes with count badge, status shows `rclone: /usr/bin/rclone` |
| Sidebar | Click remote `localtest` | PASS — remote pane loads `localtest:` contents, status "Showing localtest:" |
| Remote navigation | Double-click folder `psrc` in remote pane | PASS — path becomes `localtest:psrc`, contents listed, status "Opened localtest:psrc" |
| Local navigation | Type `/tmp/opencode/rc/psrc` in local path entry + Enter | PASS — listing updates to `psrc`, status "Opened /tmp/opencode/rc/psrc" |
| Remote path entry | Type `localtest:pdst` in remote path entry | PASS — path becomes `localtest:pdst` |
| Remote absolute path | Type `localtest:/tmp/opencode/ro` | PASS — leading slash preserved for local-backend remote |
| Refresh | Click Refresh | PASS — both panes and remotes reload, paths preserved, status "Refreshed" |
| Copy | Select local `hello.txt`, click Copy to `localtest:pdst` | PASS — destination file created (16 B), remote pane refreshed, status "Copied 1 item to localtest:pdst" |
| Transfer bar | Copy 1.2 GB file | PASS — bar shows title, item detail, progress, percent, speed/ETA area, Cancel |
| Cancel | Click Cancel during large copy | PASS — rclone child terminated, status "Transfer cancelled", bar hidden, panes refreshed |
| Sync preview | Sync `localtest:pdst` → `/tmp/opencode/rc/psrc` with differing files | PASS — dialog shows 1 Upload, 2 Updates, 3 Deletes; red banner "3 items will be permanently deleted from /tmp/opencode/rc/psrc."; tree lists olddir/f.txt, same.txt, upd.txt, emptydir/, newdir/, newdir/f.txt |
| Sync execution | Click "Sync now" in preview | PASS — files synced (olddir added, newdir/emptydir removed, changed files updated), panes refreshed, status "Synced to /tmp/opencode/rc/psrc" |
| New folder | New folder → `newfolder` on `localtest:pdst` | PASS — directory created, dialog closes, pane refreshes |
| Delete | Select `newfolder`, click Delete → confirm | PASS — confirmation dialog lists item with red warning; folder removed, status "Deleted 1 item" |
| Add remote | Add remote name `mynew`, type Local folder, "Sign in and save" | PASS — rclone.conf gains `[mynew] type = local`, sidebar shows 3 remotes, `mynew` selected, status "Added remote mynew" |
| About | Click About | PASS — logo, version 0.1.0, exact required disclaimer text |
| Error dialog | Copy file to read-only `/tmp/opencode/ro` | PASS — "Copy failed" dialog shows "Failed to copy: ... permission denied" and scrollable rclone JSON output |
| rclone lookup | Launch with PATH lacking rclone and empty config | PASS — "Locate rclone" picker opens; Cancel closes cleanly |
| Backdrop styling | Screenshot unfocused window | PASS — custom colours remain readable (backdrop CSS rules) |

## Known behavior notes
- Cancelling a transfer kills the rclone process; a partially written
  destination file may remain on disk (rclone behavior when terminated
  mid-copy). The panes refresh to show the actual state.
- The Add remote dialog for OAuth providers starts `rclone config create`,
  which opens the system browser; CloudCopy waits asynchronously and can be
  cancelled.
- A locally built `local`-type rclone remote without a root resolves relative
  paths against the process working directory; absolute paths after the colon
  (e.g. `remote:/tmp/...`) are supported and preserved by CloudCopy.

## Screenshots
- `screenshots/main-window.png`
- `screenshots/sync-preview.png`
- `screenshots/delete-confirm.png`
- `screenshots/add-remote.png`
- `screenshots/error-dialog.png`
- `screenshots/about-dialog.png`
- `screenshots/new-folder.png`
