# Implementation QA — 2026-10-08

The implementation prioritizes browsing while two to four independent videos play. The original review is retained unchanged except for links to delivery status. These checks describe observed results, not an assertion that every possible desktop/backend combination is covered.

For the later playlist implementation and its updated test totals, see [PLAYLISTS.md](PLAYLISTS.md). This page preserves the preceding UX checkpoint.

## Automated results

| Run | Result | Scope |
| --- | --- | --- |
| `scripts/test-video-wall.sh` | 26 passed, 0 failed | Real decoded media, independent progress, audio exclusivity, pointer buttons, opaque paint, browser/filter continuity, bulk/hidden pause, errors/retry, Undo/resource counts, paused recovery, focus view, seeking, accessible names and drag acceptance. |
| `scripts/test-wall-mpris.sh` | 7 passed, 0 failed | Actual asynchronous D-Bus requests: chosen-source transport/metadata/rate/seek/volume, stale track IDs, target disposal, registration and simulated lock notifications. |
| Layan/Kvantum, Xvfb, 125% | 25 passed, 0 failed | Full wall suite before the final HTTP drag case was added. |
| Layan/Kvantum, native Wayland | 11 passed, 0 failed | Final selected painting, mouse-button/menu, enlargement/fresh-frame, focus-view, seeking, filtering, accessibility and drag-acceptance cases. |
| Actual executable through `run.sh` | 3 passed | Remembered folder, explicit-path precedence, missing-folder fallback; `/proc/PID/exe` matched the current build. |

Qt totals include setup and cleanup. Wall and MPRIS tests use generated MPEG-4/AAC and silent clips; output volume starts at zero. Test configuration is now a unique temporary KConfig file per process, avoiding shared `~/.qttest` application settings during concurrent runs. Raw pass/fail receipts are in [verification-results.txt](verification-results.txt).

The final native subset was run with `QT_QPA_PLATFORM=wayland`, `QT_STYLE_OVERRIDE=kvantum`, `QT_MEDIA_BACKEND=ffmpeg`, software decoding, and an isolated D-Bus session. It exercises Qt input events on the live compositor. It does not reproduce every physical input device or cross-application drag source.

## Rendered states

[Implementation screenshots](implementation-screenshots/) were produced by the checked-in `videowallcapture` target through `scripts/capture-video-wall.sh`, with Layan/Kvantum configuration and `QT_SCALE_FACTOR=1.25`. They use synthetic landscape/portrait fixtures, a long filename, duplicates and an intentionally invalid MP4. The helper checks decoded frames/progress and expected error state before saving.

- `02` empty, `03` single pane, `04` two panes, `05` browser selection.
- `06` four mixed-aspect panes, `07` six panes, `08` narrow four-pane window.
- `09` recoverable error, `10` explicit fullscreen focus view, `11` muted wall with an individually paused pane.

Review found and corrected clipped status/count text and excessive header width. The narrow capture keeps the filename suffix, numbered source cue, close button, time and useful seek width. Fullscreen focus view retains a visible exit. The manifest records screenshot hashes; the capture log is retained alongside the images.

## Verification limits and follow-up

- Recording/screenshot capture previously suppressed the user's flicker. Opaque-paint and native tests pass, but **absence of flicker still needs an unrecorded visual check**, including cursor motion and enlargement/restoration.
- One native visibility assertion failed during overlapping test runs. An immediate targeted rerun passed; after isolating test configuration, the final sequential native subset passed. The original failure's cause was not established; watch surface visibility during longer desktop use.
- Qt accessibility interfaces expose distinct contextual names for duplicate panes. Orca is installed, but a complete spoken keyboard workflow has not been performed. Light/dark Breeze, high-contrast palettes and translated-font sizing remain acceptance work.
- Native tests observe fresh frame signals after showing hidden surfaces. Physical cross-application drag/drop, perceptual audio/pitch checks at different rates and extended resource/thermal use remain manual checks.
- MPRIS retains the inherited same-process multiple-window registration limit: a single object path is owned by the first registered window. Normal separate-process launcher instances use the service-name fallback. Simulated lock signals establish policy behavior, not a physical lockscreen UX check.
- Undo is one level. A later Close/Clear/Replace replaces the snapshot; if restoration would exceed six current players, it explains the capacity conflict. Closed players are released immediately.
- HTTP URLs with unknown media type may be tried by the backend; this is not a claim of live-stream/reconnection support.
