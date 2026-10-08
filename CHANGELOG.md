# Ghawren View changelog

## 2026-10-08 — playlists that scale beyond a few videos

- Replaced the track-per-menu-action popup with a bounded, resizable, nonmodal playlist window. Large queues scroll in a list instead of expanding the menu across the screen.
- Added live filtering, a current-track marker and Show current, explicit track activation, and multi-selection removal. Track changes preserve the open window, search and browsing position.
- Kept repeat and previous/next controls visible above the list. Ctrl+F focuses search; Escape closes the playlist without switching the wall to Browse.
- Removing all selected entries closes the pane in one operation so wall Undo retains the complete queue.
- Verified with a 120-entry queue: 38 wall checks, 8 MPRIS checks and 5 selected native Wayland checks passed (including setup/cleanup). [Rendered states and acceptance](docs/ux-review/2026-10-08/PLAYLIST_PANEL.md).

## 2026-10-08 — a playlist in every pane

- Multi-video drops into wall space create one ordered playlist; drops onto a pane append without restarting it. Explicit Add selected still creates separate panes.
- Added per-pane queue counters, track selection/removal, previous/next, and Don't loop / Loop current video / Loop playlist. Navigation preserves pause intent and audio routing.
- Added configurable chosen-pane playlist shortcuts, desktop media Next/Previous and repeat control, including distinct track IDs for duplicate queue entries.
- Extended Undo and paused session recovery to retain complete playlists, current index and repeat mode. Existing one-video sessions migrate.
- Browser badges now include every queued video. Playlist actions update immediately when the chosen source or track changes.
- Verified 37 wall checks, 8 MPRIS checks and 13 native Wayland playlist checks, including setup/cleanup. [Playlist guide and acceptance evidence](docs/ux-review/2026-10-08/PLAYLISTS.md).

## 2026-10-08 — everyday-use improvements

- Added a KDE launcher installer that follows the current checkout's latest build.
- Added numbered, middle-elided pane titles, a single transport row, explicit loading/paused/error states, Retry, media details, and safer seek controls. Audio selection now responds only to the left mouse button.
- Routed MPRIS/media keys to the chosen wall source, including state, metadata, seeking, speed, and shared volume. Hidden/locked desktop states retain the existing service privacy policy.
- Added remembered browser width/visibility, videos-only and quick name filtering, pane membership badges, add-and-advance, and a launcher that returns to the last valid folder.
- Added exclusive wall mute/volume, intent-preserving bulk pause and explicit Resume, source shortcuts, pane menus, replacement, and single-level Undo for Close/Clear/Replace.
- Added explicit paused session recovery, error retry, loop/speed/Fit/Fill, pane moves, enlargement, and reversible fullscreen focus view.
- Added a distinct app icon, configurable wall actions, stable notice space and contextual accessible control names.
- Added a separate keyboard-focus outline, shortcut-aware empty-state guidance, concise add feedback, and HTTP video-drop handling.
- Added repeatable wall/MPRIS checks and a rendered screenshot helper. Final runs: 26 wall checks, 7 MPRIS checks, and 11 selected native Wayland checks passing (including setup/cleanup).
- Delivered an implementation baseline for the [52-item UX review](docs/ux-review/2026-10-08/IMPLEMENTATION_STATUS.md). [QA evidence and remaining manual acceptance](docs/ux-review/2026-10-08/QA.md) distinguish implemented behavior from fully verified quality gates.

## 2026-10-08 — independent video wall

- Added up to six independent video panes alongside Gwenview's folder browser, with one selected audio source.
- Kept playback running during folder navigation and retained paused panes when changing viewing modes.
- Fixed translucent-theme flicker around native video surfaces with opaque wall and pane painting. The user confirmed the fix on their Plasma Wayland desktop.
- Saved the three-round Opus review, screenshots, decisions, and 52-item UX backlog.
