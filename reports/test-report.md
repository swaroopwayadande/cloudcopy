# CloudCopy Runtime Test Report

## Environment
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
- `screenshots/rclone-picker.png`
