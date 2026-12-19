# CloudCopy Reports

This folder collects the milestone reports, verification report, run guide,
and screenshots for CloudCopy.

## Contents

| File | Description |
| --- | --- |
| [`milestone-1-ui-shell.md`](milestone-1-ui-shell.md) | Application shell, styling, logo, toolbar, status bar |
| [`milestone-2-rclone-process-layer.md`](milestone-2-rclone-process-layer.md) | Async rclone child-process runner |
| [`milestone-3-parsing.md`](milestone-3-parsing.md) | lsjson, remotes, JSON logs/stats, sync preview parsing |
| [`milestone-4-settings-rclone-discovery.md`](milestone-4-settings-rclone-discovery.md) | Settings persistence and rclone lookup/picker |
| [`milestone-5-panes-and-navigation.md`](milestone-5-panes-and-navigation.md) | Real file panes, sidebar remotes, navigation |
| [`milestone-6-transfers-and-actions.md`](milestone-6-transfers-and-actions.md) | Transfer engine and toolbar actions |
| [`milestone-7-dialogs-sync-testing.md`](milestone-7-dialogs-sync-testing.md) | Dialogs, sync preview, runtime testing, packaging |
| [`test-report.md`](test-report.md) | Runtime verification results and screenshots |
| [`run.txt`](run.txt) | Install and run instructions (plain text) |
| [`screenshots/`](screenshots/) | Captured application screens |

## Summary

CloudCopy is complete for the planned scope: a native C11 + GTK3 two-pane
rclone file manager with async directory browsing, real remote listing,
remote creation, copy/move/sync/delete/mkdir operations, a transfer bar with
cancel support, a dry-run sync preview with deletion warnings, settings-backed
rclone discovery, and error dialogs that display rclone output.

All seven milestones were built and the application was compiled and tested
at runtime on Linux with rclone 1.60.1-DEV (local-backend remotes) and GTK
3.24. The final build completes without compiler warnings.
