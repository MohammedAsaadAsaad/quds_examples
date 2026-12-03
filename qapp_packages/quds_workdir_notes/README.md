# Quds WorkDir Notes (`quds_workdir_notes.qapp`)

Light-mode sandboxed WorkDir file browser & notes editor showcasing:
- **`quds:workdir`**: Browse directories, read, write, append, copy, rename, and delete files strictly inside the app's `<workDir>`.
- **`quds:storage`**: Persist language & last opened file.
- **Full Lifecycle Hooks**: `onCreate`, `onPause` (auto-save), `onDestroy` (logged into `<workDir>/lifecycle.log`).
- **`ui.transition`**: Smooth Flutter transitions across Files, Editor, and Settings screens.
