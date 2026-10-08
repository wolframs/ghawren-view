# Ghawren View changelog

## 2026-10-08 — everyday-use improvements

- Added a KDE launcher installer that follows the current checkout's latest build.
- Added numbered, middle-elided pane titles, a single transport row, explicit loading/paused/error states, Retry, media details, and safer seek controls. Audio selection now responds only to the left mouse button.
- Routed MPRIS/media keys to the chosen wall source, including state, metadata, seeking, speed, and shared volume. Hidden/locked desktop states retain the existing service privacy policy.
- Started delivery of the [UX review](docs/ux-review/2026-10-08/README.md). Implementation and validation progress is recorded in [DELIVERY.md](docs/ux-review/2026-10-08/DELIVERY.md).

## 2026-10-08 — independent video wall

- Added up to six independent video panes alongside Gwenview's folder browser, with one selected audio source.
- Kept playback running during folder navigation and retained paused panes when changing viewing modes.
- Fixed translucent-theme flicker around native video surfaces with opaque wall and pane painting. The user confirmed the fix on their Plasma Wayland desktop.
- Saved the three-round Opus review, screenshots, decisions, and 52-item UX backlog.
