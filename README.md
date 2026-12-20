# CloudCopy — a native GTK3 GUI for rclone

CloudCopy is a native GTK3 rclone GUI and two-pane file manager for Linux and Windows (MSYS2), written in C.

**A native GTK3 desktop file manager for [rclone](https://rclone.org/) — browse, copy, move, sync, and manage local files and cloud remotes from a clean two-pane window.**

CloudCopy is written in C11 with GTK3, GLib/GIO, and json-glib. It talks to `rclone` only through asynchronous child processes (`GSubprocess` with an argv array — no shell, no `rcd` server, no blocking of the GTK main loop). It works on Linux and Windows (MSYS2).

> Graphical interface for rclone, MIT licensed, not affiliated with rclone.

![CloudCopy main window with a remote sidebar and two file panes: local files in the left pane and the localtest:pdst remote in the right pane](reports/screenshots/main-window.png)

## Features

- **Two-pane file manager** — local filesystem on the left, any configured rclone remote on the right.
- **Real remote sidebar** — reads remotes and their config from `rclone config dump`, shows friendly backend labels, and lets you add a new remote with `+ Add remote`.
- **Guided Google Drive setup** — choosing Google Drive (or Google Photos) in `+ Add remote` opens a wizard that explains why a personal OAuth client is needed, links to the Google Cloud Console pages, imports the downloaded `client_secret_*.json` (or accepts manual paste), checks port 53682, runs the sign-in, maps common OAuth errors to friendly messages, deletes partial remotes on failure, and verifies the new remote with `rclone lsd`. Credentials can optionally be remembered in CloudCopy's owner-only (`0600`) settings file and forgotten later.
- **Shared-key warning and reconnect** — existing Google Drive remotes without their own `client_id` show a **Shared key** warning badge and a right-click **Use my own Google key** action (`rclone config update …` then `rclone config reconnect`). Expired or revoked sign-ins during browsing open a **Reconnect** dialog that reruns `rclone config reconnect NAME:`.
- **Async everything** — directory listings, remote refreshes, transfers, sync previews, and remote setup all run asynchronously; the UI stays responsive.
- **Copy, Move, Sync, Delete, New folder** from the toolbar.
  - Copy/Move transfer selected files/folders from the active pane to the other pane. Folders keep their name at the destination (`DST/name`); files are copied into the destination directory.
  - Sync shows a **dry-run preview first** (uploads, updates, deletions) and refuses to run without confirmation. Deletions are highlighted in red.
  - Delete asks for confirmation and permanently removes files (`deletefile`) or folders (`purge`) via rclone.
- **Live transfer bar** — progress, percentage, speed, ETA, item counter, and a working **Cancel** button that terminates the rclone child process.
- **Error dialogs with redacted rclone output** — failures show a readable message plus captured stderr with OAuth tokens and client secrets redacted.
- **Smart rclone lookup** — saved setting → `PATH` → file picker; the chosen path is saved in CloudCopy's config file.
- **Native desktop feel** — custom Cairo logo, clean light theme, header bar, status bar, keyboard-friendly path entry, double-click navigation, multi-select.

## Why CloudCopy?

CloudCopy is a focused, native desktop front end for rclone. It is not the only rclone GUI: the table below compares it with three other tools, based on their official GitHub repositories and READMEs.

| | CloudCopy | [Rclone Browser](https://github.com/kapitainsky/RcloneBrowser) | [Rclone UI](https://github.com/rclone/rclone-ui) | [RClone Manager](https://github.com/Zarestia-Dev/rclone-manager) |
| --- | --- | --- | --- | --- |
| Language / toolkit | C11, GTK3 | C++, Qt 5 | Go + Wails v3, React/TypeScript UI | Angular + Tauri (Rust) |
| License | MIT | MIT | Apache-2.0 | GPL-3.0 |
| Platforms | Linux, Windows (MSYS2) | Linux, Windows, macOS, BSD family | Linux, Windows, macOS | Linux, Windows, macOS, Android (Beta) |
| Talks to rclone via | `GSubprocess` argv array (CLI child process; no shell, no `rcd`) | rclone CLI subprocesses (`QProcess`) | Embedded rclone library (in-process) | `rclone rcd` daemon (RC API) |
| Dry-run sync preview | Preview dialog from `sync --dry-run`; deletions highlighted, confirmation required | Dry-run option (`--dry-run`); no separate preview dialog | Preview (dry run) option; results shown in History | Dry-run toggle; wizard preview reports what would change |
| Mounting | — | Yes (`rclone mount`) | Yes | Yes (mount and serve) |
| Scheduling / automation | — | Saved tasks (run manually) | Schedules (cron) and folder watchers | Visual workflows with cron triggers and folder watchers |
| File preview | — | Media streaming in an external player | Yes (photos, videos, PDFs, documents, text) | Yes (videos, images, PDFs, audio, text) |

### Where other tools are stronger

CloudCopy does not mount remotes, schedule or automate jobs, or preview files inside the window, and it does not support macOS. Rclone Browser, Rclone UI and RClone Manager all support mounting and run on macOS; Rclone Browser also covers the BSD family. Rclone Browser offers saved tasks, multiple tabs and drag-and-drop. Rclone UI adds cron schedules, folder watchers and in-app file previews. RClone Manager adds node-based workflows, mount-and-serve controls, inline file previews and an Android beta. CloudCopy's scope is deliberately narrower: two panes, copy/move/sync/delete/new folder, and a required sync preview before anything is changed.

### Which one should I use?

- **Choose CloudCopy if** you want a small MIT-licensed C11/GTK3 two-pane file manager for Linux or Windows, and you value a sync flow that always previews uploads, updates and deletions before running.
- **Choose Rclone Browser if** you want a Qt GUI with macOS and BSD support, saved tasks, tabs, drag-and-drop and mounting.
- **Choose Rclone UI or RClone Manager if** you need mounting, schedules or workflows, and in-app file previews (Rclone UI is Apache-2.0, built with Go/Wails; RClone Manager is GPL-3.0, built with Angular/Tauri, with an Android beta).

## Screenshots

| Sync preview | Delete confirmation |
| --- | --- |
| ![Sync preview dialog listing 1 upload, 2 updates and 3 deletes from localtest:pdst to /tmp/opencode/rc/psrc, with a red warning that 3 items will be permanently deleted](reports/screenshots/sync-preview.png) | ![Delete confirmation dialog asking to permanently delete the folder newfolder from localtest:pdst, with a red warning that the action cannot be undone](reports/screenshots/delete-confirm.png) |

| Add remote | Error details |
| --- | --- |
| ![Add a remote dialog with the remote name mynew, the type Local folder, and a note that credentials are saved by rclone](reports/screenshots/add-remote.png) | ![Copy failed error dialog showing a permission denied message and the captured rclone output in JSON](reports/screenshots/error-dialog.png) |

| About dialog | New folder |
| --- | --- |
| ![About CloudCopy dialog showing version 0.1.0 and the MIT license note](reports/screenshots/about-dialog.png) | ![New folder dialog with a folder name field for localtest:pdst](reports/screenshots/new-folder.png) |

More screenshots are in [`reports/screenshots/`](reports/screenshots/).

**Screenshot notes:** the captures above predate the Google Drive credential flow and the 0.2.x version bump (for example, the About screenshot shows 0.1.0). New screenshots should be captured on a desktop with rclone and a test Google account — never with real credentials visible: `gdrive-wizard-why.png`, `gdrive-wizard-steps.png`, `gdrive-wizard-credentials.png`, `gdrive-wizard-port.png`, `gdrive-wizard-signin.png`, `gdrive-wizard-verify.png`, `gdrive-use-key.png`, and `gdrive-reconnect.png`. Use dummy client IDs/secrets and blur or replace account details in the sign-in screenshots.

## Requirements

- C11 compiler (GCC or Clang)
- Meson + Ninja
- GTK 3.22 or newer
- json-glib 1.4 or newer
- rclone installed (or selectable through the built-in picker)

### Debian / Ubuntu

```bash
sudo apt install build-essential meson ninja-build libgtk-3-dev libjson-glib-dev rclone
```

### Fedora

```bash
sudo dnf install gcc meson ninja-build gtk3-devel json-glib-devel rclone
```

### Arch Linux

```bash
sudo pacman -S base-devel meson ninja gtk3 json-glib rclone
```

### Windows (MSYS2 / MINGW64)

Open an **MSYS2 MINGW64** shell:

```bash
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-meson \
  mingw-w64-x86_64-ninja mingw-w64-x86_64-gtk3 \
  mingw-w64-x86_64-json-glib mingw-w64-x86_64-rclone
```

## Install

Pre-built packages are attached to the [`v0.2.1` release](../../releases/tag/v0.2.1); see [`reports/releases/v0.2.1.md`](reports/releases/v0.2.1.md) for the fixes in this update and [`reports/releases/v0.2.0.md`](reports/releases/v0.2.0.md) for the Google Drive setup wizard introduced in 0.2.0:

- **Linux (Debian/Ubuntu, amd64):** [`cloudcopy_0.2.1_amd64.deb`](../../releases/download/v0.2.1/cloudcopy_0.2.1_amd64.deb) — install with `sudo apt install ./cloudcopy_0.2.1_amd64.deb`.
- **Windows (x64, MSYS2):** [`cloudcopy-windows-x64.zip`](../../releases/download/v0.2.1/cloudcopy-windows-x64.zip) — extract and run `cloudcopy.cmd`.
- **Linux install-tree tarball:** [`cloudcopy-0.2.1.tar.gz`](../../releases/download/v0.2.1/cloudcopy-0.2.1.tar.gz).
- **Checksums:** [`SHA256SUMS`](../../releases/download/v0.2.1/SHA256SUMS).

rclone must be installed separately. Make sure it is on your `PATH`, or select its executable in CloudCopy's file picker. The `.deb` package recommends rclone.

## Build

From the project directory:

```bash
meson setup build
ninja -C build
```

The executable is `build/cloudcopy` (or `build/cloudcopy.exe` on Windows).

## Run

```bash
./build/cloudcopy
```

On Windows (MINGW64):

```bash
./build/cloudcopy.exe
```

See [`run.txt`](run.txt) for a plain-text install-and-run guide, and [`reports/run.txt`](reports/run.txt) for the same guide inside the reports folder.

### How CloudCopy finds rclone

1. The path saved in CloudCopy's settings file.
2. `rclone` on your `PATH`.
3. If neither is available, CloudCopy opens a file picker to locate the rclone executable and saves your choice.

Settings file:

- Linux: `~/.config/cloudcopy/settings.ini`
- Windows: the GLib user config directory (typically `%APPDATA%\cloudcopy\settings.ini`)

## Using CloudCopy

- **Sidebar** — click a remote to browse it in the right pane. `+ Add remote` asks rclone to create a new remote (`rclone config create NAME TYPE`); Google Drive and Google Photos open the guided setup wizard instead, and other providers that need an account open your browser for sign-in. Google Drive remotes using rclone's shared key show a **Shared key** warning badge; right-click one and choose **Use my own Google key** to reconnect with your own OAuth client.
- **Panes** — double-click a folder to open it; use the Up button or type a path in the path bar. The right pane accepts `remote:path` (and switches remotes when the remote name is known). The left pane accepts absolute paths and `~`.
- **Active pane** — the pane you last clicked/typed in is highlighted. Copy/Move use the active pane's selection and the other pane as destination; Sync syncs the active pane's folder to the other pane.
- **Copy / Move** — select one or more items, then click Copy or Move. Directories are transferred to `DST/name` so the folder name is preserved.
- **Sync…** — runs `rclone sync SRC DST --dry-run -v --use-json-log --skip-links` and checks the destination, then shows a preview listing every Upload, Update, and Delete. Deletions show a red warning. Nothing is synced until you confirm. Symlinks are skipped (not followed) by default without warning noise.
- **Delete** — always asks for confirmation; lists the affected items and warns that deletion cannot be undone.
- **New folder** — creates a folder in the active pane with `rclone mkdir`.
- **Refresh** — reloads the local pane, remote list, and selected remote; also re-runs rclone discovery if rclone went missing.
- **Cancel** — stops the running rclone child process and refreshes both panes.
- **Closing during a transfer** — CloudCopy cancels the running transfer before exiting.

## Project structure

```text
main.c          Application window, CSS, toolbar, transfer bar, actions, transfer engine
ui_panes.c      Two-pane file browser, navigation, async lsjson loading, sidebar
ui_dialogs.c    About, error, add remote, sync preview, new folder, delete confirm, rclone picker
gdrive_wizard.c Guided Google Drive/Photos wizard, own-key dialog, reconnect dialog
rclone.c        Asynchronous GSubprocess rclone runner (argv array, optional env, pipes, cancel)
parse.c         Parsers for lsjson, config dump, JSON logs/stats, sync preview; credential validation/redaction
settings.c      rclone path and optional Google OAuth credential persistence (~/.config/cloudcopy/settings.ini)
cloudcopy.h     Shared types and public interfaces
meson.build     Meson build definition
reports/        Milestone reports, release notes, test report, run.txt, screenshots
run.txt         Quick install-and-run guide
```

## Reports

The [`reports/`](reports/) folder contains:

- `README.md` — report index
- `milestone-1-ui-shell.md` … `milestone-9-v0.2.1-fixes.md` — milestone reports
- `releases/v0.2.1.md` — release notes for the version 0.2.1 update (used by the release workflow)
- `releases/v0.2.0.md` — release notes for version 0.2.0
- `test-report.md` — runtime verification results and 0.2.1 helper-test notes
- `run.txt` — install and run instructions
- `screenshots/` — captured application screens

## FAQ

### Is CloudCopy an official rclone GUI?

No. CloudCopy is an independent, MIT-licensed project and is not affiliated with rclone. rclone is a separate open-source project by Nick Craig-Wood and contributors.

### Do I need rclone installed, and how does CloudCopy find it?

Yes. CloudCopy looks for rclone in this order: the path saved in its settings file, then `rclone` on your `PATH`, and finally a file picker if neither works. The chosen path is saved to `~/.config/cloudcopy/settings.ini` on Linux (the GLib user config directory on Windows, typically `%APPDATA%\cloudcopy\settings.ini`).

### Does it work on Windows?

Yes, through MSYS2 / MINGW64. The Requirements and Build sections include the MSYS2 package command, and the executable is `build/cloudcopy.exe`.

### Which cloud providers does it support?

Any remote configured in rclone. The sidebar is built from `rclone config dump`, and `+ Add remote` runs `rclone config create NAME TYPE`; Google Drive and Google Photos open the guided OAuth setup wizard, and other providers that need an account open your browser for sign-in.

### Why do I get `oauth@rclone.com` `rate_limit_exceeded`?

rclone's built-in Google Drive sign-in uses rclone's shared OAuth client (`oauth@rclone.com`). That shared key is heavily rate-limited and Google is retiring it, so Google Drive sign-ins can fail with `rate_limit_exceeded`, `access_denied`, or similar OAuth errors.

Create your own free Google OAuth client instead:

1. Click **+ Add remote**, enter a name, choose **Google Drive**, and click **Continue**.
2. Follow the wizard: create a Google Cloud project, enable the Google Drive API, configure **Google Auth Platform → Audience** as External and add your Google account as a test user, then create a **Desktop app** client under **Clients** and download its JSON file.
3. Import the JSON (or paste the client ID and secret) in the wizard, keep port 53682 free, and finish the browser sign-in.
4. For an existing Google Drive remote using the shared key: look for the **Shared key** warning badge in the sidebar, right-click the remote, and choose **Use my own Google key**. CloudCopy updates the remote with `config_refresh_token=false` and then runs `rclone config reconnect NAME:`.

Your OAuth client ID and secret are not your Google account password. CloudCopy passes them directly to rclone and never logs the client secret; optional saved copies live in `~/.config/cloudcopy/settings.ini` with owner-only permissions (`0600`) and can be removed with **Forget saved credentials**.

If a remote's sign-in expires later (`invalid_grant` or token refresh failures), open the remote again and click **Reconnect** in the dialog to run `rclone config reconnect NAME:`.

### Is Sync safe?

CloudCopy runs `rclone sync SRC DST --dry-run -v --use-json-log --skip-links` first and shows every Upload, Update and Delete; symlinks are skipped safely without warning noise; deletions are highlighted in red and nothing syncs until you confirm. Delete actions always ask for confirmation, and deleted files and folders are permanently removed (`deletefile` / `purge`) and cannot be undone. A running transfer can be cancelled, which terminates the rclone child process.

### Does it support mounting remotes?

No. CloudCopy has no mount or unmount feature; it browses remotes in the right pane and supports copy, move, sync, delete and new folder.

### How do I build it?

Install the dependencies listed under Requirements, then run:

```bash
meson setup build
ninja -C build
```

The executable is `build/cloudcopy` (`build/cloudcopy.exe` on Windows).

### How do I report a bug?

Open an issue on the [issue tracker](../../issues). Include your OS, the CloudCopy version (shown in the About dialog), your rclone version, and the rclone output from any error dialog.

## License

MIT License — see [`LICENSE`](LICENSE).

CloudCopy is an independent project and is **not affiliated with rclone**. rclone is a separate open-source project by Nick Craig-Wood and contributors.
