# Milestone 2 — Asynchronous rclone Process Layer

## Goal
Run rclone safely from the GUI without a shell, a server, or blocking the GTK
main loop.

## Delivered (`rclone.c`)
- `RcRun` wraps a `GSubprocess` launched with an argv array via
  `g_subprocess_launcher_spawnv` — never through a shell.
- stdin is a closed pipe (`STDIN_PIPE`, closed immediately after spawn) so
  commands such as `config create` do not hang on prompts.
- stdout and stderr are read asynchronously line-by-line through
  `GDataInputStream` (`G_DATA_STREAM_NEWLINE_TYPE_ANY`), invoking a callback
  per line with the stream flag.
- Process exit is observed with `g_subprocess_wait_async`.
- All stderr lines are accumulated into a buffer and passed to the exit
  callback so error dialogs can show the full rclone output.
- `cc_rclone_cancel` sends `force_exit` to the child process; cancellation is
  reported distinctly from failure.
- Spawn failures (e.g. missing executable) are handled gracefully without
  crashing.
- `cc_rclone_run(app, argv, on_line, on_exit, user_data)` is the single entry
  point used for every rclone command.

## Result
All rclone operations (lsjson, listremotes, copy/move/sync, deletefile/purge,
mkdir, config create, dry-run sync) run asynchronously and can be cancelled.
