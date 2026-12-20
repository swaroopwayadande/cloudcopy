# CloudCopy

**A native GTK3 desktop file manager for [rclone](https://rclone.org/) — browse, copy, move, sync, and manage local files and cloud remotes from a clean two-pane window.**

CloudCopy is written in C11 with GTK3, GLib/GIO, and json-glib. It talks to `rclone` only through asynchronous child processes (`GSubprocess` with an argv array — no shell, no `rcd` server, no blocking of the GTK main loop). It works on Linux and Windows (MSYS2).

> Graphical interface for rclone, MIT licensed, not affiliated with rclone.

![CloudCopy main window](reports/screenshots/main-window.png)

## Features

- **Two-pane file manager** — local filesystem on the left, any configured rclone remote on the right.
- **Real remote sidebar** — lists remotes from `rclone listremotes --long`, shows friendly backend labels, and lets you add a new remote with `+ Add remote`.
- **Async everything** — directory listings, remote refreshes, transfers, sync previews, and remote setup all run asynchronously; the UI stays responsive.
- **Copy, Move, Sync, Delete, New folder** from the toolbar.
  - Copy/Move transfer selected files/folders from the active pane to the other pane. Folders keep their name at the destination (`DST/name`); files are copied into the destination directory.
  - Sync shows a **dry-run preview first** (uploads, updates, deletions) and refuses to run without confirmation. Deletions are highlighted in red.
  - Delete asks for confirmation and permanently removes files (`deletefile`) or folders (`purge`) via rclone.
- **Live transfer bar** — progress, percentage, speed, ETA, item counter, and a working **Cancel** button that terminates the rclone child process.
- **Error dialogs with rclone output** — failures show a readable message plus the captured stderr log.
- **Smart rclone lookup** — saved setting → `PATH` → file picker; the chosen path is saved in CloudCopy's config file.
- **Native desktop feel** — custom Cairo logo, clean light theme, header bar, status bar, keyboard-friendly path entry, double-click navigation, multi-select.

## Screenshots

| Sync preview | Delete confirmation |
| --- | --- |
| ![Sync preview](reports/screenshots/sync-preview.png) | ![Delete confirmation](reports/screenshots/delete-confirm.png) |

| Add remote | Error details |
| --- | --- |
| ![Add remote](reports/screenshots/add-remote.png) | ![Error dialog](reports/screenshots/error-dialog.png) |

More screenshots are in [`reports/screenshots/`](reports/screenshots/).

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

Pre-built packages are attached to the [`v0.1.0` release](../../releases/tag/v0.1.0):

- **Linux (Debian/Ubuntu, amd64):** [`cloudcopy_0.1.0_amd64.deb`](../../releases/download/v0.1.0/cloudcopy_0.1.0_amd64.deb) — install with `sudo apt install ./cloudcopy_0.1.0_amd64.deb`.
- **Windows (x64, MSYS2):** [`cloudcopy-windows-x64.zip`](../../releases/download/v0.1.0/cloudcopy-windows-x64.zip) — extract and run `cloudcopy.cmd`.
- **Linux install-tree tarball:** [`cloudcopy-0.1.0.tar.gz`](../../releases/download/v0.1.0/cloudcopy-0.1.0.tar.gz).
- **Checksums:** [`SHA256SUMS`](../../releases/download/v0.1.0/SHA256SUMS).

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

- **Sidebar** — click a remote to browse it in the right pane. `+ Add remote` asks rclone to create a new remote (`rclone config create NAME TYPE`); providers that need an account open your browser for sign-in.
- **Panes** — double-click a folder to open it; use the Up button or type a path in the path bar. The right pane accepts `remote:path` (and switches remotes when the remote name is known). The left pane accepts absolute paths and `~`.
- **Active pane** — the pane you last clicked/typed in is highlighted. Copy/Move use the active pane's selection and the other pane as destination; Sync syncs the active pane's folder to the other pane.
- **Copy / Move** — select one or more items, then click Copy or Move. Directories are transferred to `DST/name` so the folder name is preserved.
- **Sync…** — runs `rclone sync SRC DST --dry-run -v --use-json-log` and checks the destination, then shows a preview listing every Upload, Update, and Delete. Deletions show a red warning. Nothing is synced until you confirm.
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
rclone.c        Asynchronous GSubprocess rclone runner (argv array, pipes, cancel)
parse.c         Parsers for lsjson, listremotes, JSON logs/stats, sync preview
settings.c      rclone path persistence (~/.config/cloudcopy/settings.ini)
cloudcopy.h     Shared types and public interfaces
meson.build     Meson build definition
reports/        Milestone reports, test report, run.txt, screenshots
run.txt         Quick install-and-run guide
```

## Reports

The [`reports/`](reports/) folder contains:

- `README.md` — report index
- `milestone-1-ui-shell.md` … `milestone-7-dialogs-sync-testing.md` — milestone reports
- `test-report.md` — runtime verification results
- `run.txt` — install and run instructions
- `screenshots/` — captured application screens

## License

MIT License — see [`LICENSE`](LICENSE).

CloudCopy is an independent project and is **not affiliated with rclone**. rclone is a separate open-source project by Nick Craig-Wood and contributors.
