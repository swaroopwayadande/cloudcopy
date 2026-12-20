# Milestone 8 — Google Drive Wizard, Credential UX & Version 0.2.0

## Goal
Add a guided Google Drive setup flow and make existing Google Drive remotes
safe and recoverable when rclone's shared OAuth key is rate-limited or a
sign-in expires. Bump the application to version 0.2.0 and document the new
features in reports and release metadata.

## Delivered

### Guided setup wizard (`gdrive_wizard.c`)
- Added Google Photos to the remote type list alongside Google Drive; both
  open the wizard from **+ Add remote**.
- Six wizard pages with Back/Next/Cancel/Retry/Done controls:
  1. **Why a personal client:** explains that rclone's shared
     `oauth@rclone.com` OAuth client is rate-limited and being retired.
  2. **Steps:** numbered Google Cloud Console steps with **Open page** buttons
     (project, Drive/Photos API, Google Auth Platform audience + test user,
     Desktop app OAuth client).
  3. **Credentials:** **Import JSON…** chooser for
     `client_secret_*.json` (`installed.client_id` /
     `installed.client_secret`) with validation, plus manual paste fallback.
     Optional **Remember** checkbox (off by default, preloaded when saved
     credentials exist) and **Forget saved credentials** button.
  4. **Name and port:** remote name validation and a `GSocket` bind
     pre-flight on `127.0.0.1:53682`. If busy, shows
     **"Another rclone sign-in is still running…"** with **Retry**.
  5. **Sign-in:** runs
     `rclone config create NAME drive client_id=… client_secret=… scope=drive`
     asynchronously (Google Photos omits `scope`), shows
     **"Waiting for browser sign-in…"**, and **Cancel** terminates the child.
     Failures delete partial remotes with `rclone config delete NAME` and map
     stderr to friendly messages for `access_denied`, `invalid_client`,
     `redirect_uri_mismatch`, `rate_limit_exceeded`, `invalid_grant`, and
     port-in-use errors. A **Show details** expander shows redacted stderr.
  6. **Verify:** runs `rclone lsd NAME:`, shows success or a redacted error
     with Retry, and refreshes/selects the remote in the sidebar on success.
- Failed verification also removes the new remote with `config delete` so
  rclone's config stays clean.

### Existing remotes and reconnect
- `rclone config dump` JSON parsing in `parse.c` records `has_client_id` per
  remote; drive remotes without a client ID are flagged by
  `cc_remote_needs_google_key`.
- Main remote discovery switched from `rclone listremotes --long` to
  `rclone config dump`; raw dump stdout is never shown in error dialogs.
- Sidebar rows for shared-key Drive remotes show a **Shared key** warning
  badge and a right-click **Use my own Google key** menu item. The dialog runs
  `rclone config update NAME client_id=… client_secret=… config_refresh_token=false`
  followed by `rclone config reconnect NAME:`.
- Remote listing auth failures (`invalid_grant`, `invalid_client`, expired
  tokens, 401, etc.) open a **Reconnect** dialog with redacted details and a
  Reconnect button running `rclone config reconnect NAME:`.

### Security and async process handling
- All rclone calls remain asynchronous `GSubprocess` invocations with argv
  arrays and no shell.
- Added `cc_rclone_run_env()` using `GSubprocessLauncher` for environment
  support. Testing with rclone 1.60.1-DEV showed
  `RCLONE_DRIVE_CLIENT_ID`/`RCLONE_DRIVE_CLIENT_SECRET` work only as runtime
  overrides and are not persisted by `config create`/`config update`; remote
  commands therefore pass config arguments, and all stderr/details pass
  through `cc_redact_text()` (including the saved secret where available).
- Settings saves create the config directory as `0700` and write
  `settings.ini` with `0600` permissions on Linux/macOS, preserving the
  configured rclone path. **Forget saved credentials** removes only the
  Google credential keys.

### Version and release metadata
- `cloudcopy.h` and `meson.build` bumped to **0.2.0**.
- AppStream `<releases>` adds a 0.2.0 entry listing the new functions.
- GitHub release workflow uses `reports/releases/<tag>.md` when present;
  added `reports/releases/v0.2.0.md`.
- README Features, FAQ, screenshot notes, project structure, and install/release
  links updated for 0.2.0.

## Verification
- Clean out-of-tree build (`warning_level=2`) completed with zero warnings.
- Helper tests passed for `config dump` parsing and shared-key detection,
  credential/JSON validation, auth-error detection, token/secret redaction,
  and settings round-trip with `0600` file / `0700` directory permissions.
- Tested rclone 1.60.1-DEV environment-variable behavior and
  `config update … config_refresh_token=false` persistence.
- `git diff --check` clean.

## Not yet verified in this environment
- Interactive GUI click-through of the wizard and dialogs (no display/Xvfb).
- Live Google OAuth sign-in with real credentials.
- New screenshots for the Google Drive dialogs (capture notes added to README).
