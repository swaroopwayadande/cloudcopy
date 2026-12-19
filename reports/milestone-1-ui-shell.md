# Milestone 1 — Application Shell & Visual Design

## Goal
Create the GTK3 application shell for CloudCopy: header bar, logo, toolbar,
sidebar, two-pane layout, transfer bar, status bar, and a cohesive light theme.

## Delivered
- `main.c` sets up a `GtkApplication` window (`CC_APP_ID`, `CC_APP_NAME`) with a
  custom header bar containing a Cairo-drawn cloud logo, title, and subtitle.
- Toolbar with buttons: **Copy** (primary), **Sync…**, **Move**, **Delete**,
  **New folder**, **Refresh**, and **About** (right-aligned).
- Three-region layout: remote sidebar on the left, split pane area in the
  centre (`GtkPaned`), transfer bar and status bar at the bottom.
- CSS provider (`app_css`) styling the window, header bar, toolbar buttons,
  sidebar rows, pane cards, path entries, file tree views, transfer bar,
  progress bar, status bar, dialogs, banners, and detail views.
- Backdrop-state rules ensure custom colours remain readable when the window
  is not focused.
- Status helpers `cc_set_status` and `cc_set_active_pane` highlight the active
  pane card with a blue ring.
- About dialog exact required text: "Graphical interface for rclone, MIT
  licensed, not affiliated with rclone."

## Result
The shell compiled and displayed correctly under GTK 3.24 on Linux. This
layout is preserved in the final application.

## Screenshot
![Main window](screenshots/main-window.png)
