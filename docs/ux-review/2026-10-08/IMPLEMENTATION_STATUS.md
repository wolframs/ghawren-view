# UX implementation status — 2026-10-08

This is a handoff snapshot of the current implementation against the [52 candidate improvements](UX_BACKLOG.md). “Baseline present” means the corresponding behavior exists in this checkout; it does not mean every acceptance condition has passed. Open work is listed per item and in the quality gates below. The priority remains browsing folders while two to four videos keep playing.

The subsequent [per-pane playlist delivery](PLAYLISTS.md) adds grouped drops, appending, track navigation and three repeat modes, with its own updated verification receipts. The original baseline results below are retained for provenance.

## Candidate status

| ID | Current baseline | Remaining acceptance or limitation |
| --- | --- | --- |
| 01 | Splitter state is saved and restored across wall attachment and restart. | Verify sensible minimum widths at narrow sizes and across translated layouts. |
| 02 | Browser visibility is a wall action and can be restored without rebuilding panes. | Confirm browser selection and scroll position through hide/show on native Wayland. |
| 03 | Notices occupy a bounded header area with tooltip/accessibility text. | Check clipping and expiry for long and repeated partial-add messages. |
| 04 | Wall mode hides image-editing actions and labels the navigation arrows as media selection. | Review toolbar behavior in all page transitions and translated layouts. |
| 05 | Videos-only filtering retains folders and restores the prior kind filter outside wall mode. | Exercise sorting, archive navigation, and every supported video type. |
| 06 | Find filename focuses the existing name filter; Escape clears it locally. | Complete shortcut conflict and text-input checks across the full application. |
| 07 | Leaving the wall suspends playback; returning exposes explicit Resume and retains per-pane pause intent. | Test overlapping hide, bulk-pause, ended, failed, and pane-removal cases on native backends. |
| 08 | Browser thumbnails show wall membership pane numbers, including duplicates. | Verify repaint after all mutations and navigation at different thumbnail sizes. |
| 09 | Add-and-advance is a wall command and selects the next eligible video. | Validate multi-selection, capacity boundary, and navigation with sorting/filtering. |
| 10 | Add action reports selection count and available spaces, and disables at capacity. | Check partial adds and translated/compact feedback. |
| 11 | The vacant grid cell accepts video drops and gives add guidance. | Validate delivery and hit testing over native video surfaces on Wayland. |
| 12 | Drop feedback reports remaining capacity and rejects unsupported content. | Test drag source variations, remote URLs, and full-wall behavior on Wayland. |
| 13 | Pane menu replacement preserves the slot and supports snapshot Undo. | Expand replacement recovery tests for unreadable sources and newer pause/layout choices. |
| 14 | Pane menu provides browser, copy, restart, close, close-others, replacement, loop, speed, and fit/fill actions. | Verify keyboard access and context-menu delivery on native surfaces. |
| 15 | Pane menus show the full parent-folder location above the commands; full-path title tooltips remain. | Check long and remote folder locations in narrow menus. |
| 16 | Empty state offers explicit restore when a saved wall is available. | Verify behavior with missing files and a full or nonempty wall. |
| 17 | Pane titles middle-elide long filenames and keep full paths available through tooltips. | Review long translated names and very narrow panes. |
| 18 | Pane numbers follow visual order and are used by commands and membership badges. | Confirm number contrast and accessibility at all themes/scales. |
| 19 | Narrow headers compact optional button text to icons with tooltips. | Six-pane minimum widths and translated fonts still need review. |
| 20 | Play, seek, and time share one transport row. | Validate readable seek width in six-pane and high-DPI layouts. |
| 21 | Paused, loading, playing, ended, failed, and suspended states have distinct labels. | Review visual prominence and screen-reader announcement cadence. |
| 22 | Chosen source has a status label and distinct opaque border treatment. | Verify grayscale, high-contrast, and keyboard-focus distinction under G1. |
| 23 | Wall volume control is persisted and applied to the selected source. | Validate the perceptual curve and device/backend behavior. |
| 24 | Wall mute is explicit, persistent, and respected when changing source. | Extend invariant checks through all undo, session, and source transitions. |
| 25 | Status separates source identity, muted state, and media state including no-audio/failure. | Review wording and accessible announcements with translated strings. |
| 26 | Header reports pane count, chosen source, state, mute, and resume availability. | Check optional labels and clipping across widths/translations. |
| 27 | Closing the selected pane transfers sound to the nearest surviving visual slot. | Verify failed, silent, and paused successors through all removal paths. |
| 28 | Left-click selects sound; right/middle clicks do not. | Native Wayland Qt event-path tests pass; physical device/cross-application input remains a separate check. |
| 29 | Alt+1…6 choose numbered sound sources without changing pane order. | Complete conflict checks against user-configured KDE and application shortcuts. |
| 30 | Wall commands are KDE actions with configurable, wall-scoped defaults. | Complete the shortcut/input/dialog/Escape conflict matrix. |
| 31 | Bulk pause remembers playback intent and does not resume individually paused panes. | Broaden overlapping pause-reason and ended/failed-source acceptance. |
| 32 | Controls initialize immediately and reflect loading, seekability, and playback state. | Validate long, short, non-seekable, and backend-specific media. |
| 33 | Failed media has a useful panel with Retry and Show in browser. | Check all backend error strings and retry transitions on Wayland. |
| 34 | Silent media is identified after capability information arrives. | Validate optional format metadata across codecs and backends. |
| 35 | Unfocused wheel input does not seek; focused keyboard arrows seek by five seconds; drag seeks are coalesced. | Complete native input/fractional-scale checks and short/long media coverage. |
| 36 | Seek pointer/focus feedback displays the target time without thumbnail extraction. | Check tooltip placement at fractional scaling and screen edges. |
| 37 | Browser and next-pane focus commands exist; play/source/menu/close/undo controls are keyboard reachable. | Complete an end-to-end keyboard-only traversal with text fields and sliders. |
| 38 | Pane menu can move a pane left/right while retaining its player. | Verify source identity, focus, and visual numbering after repeated moves. |
| 39 | Clear is explicitly named and Undo is available; it is separate from Pause. | Verify translated menu/button proximity and avoid accidental activation. |
| 40 | Close uses a snapshot, releases the player, and restores position and intent through Undo. | Test missing source, capacity conflicts, and broader asynchronous seek tolerances. |
| 41 | Clear snapshots the wall and Undo restores the entries and ordering. | Stress repeated clear/add/undo cycles and newer user decisions. |
| 42 | Session entries, positions, order, loop/rate/fill, and audio source are saved; restore is explicit and paused. | Validate corrupt/partial config, missing files, and crash/interrupted writes. |
| 43 | Explicit enlargement hides other pane widgets while their players continue; grid restoration reuses them. | Native Wayland tests observe fresh frame signals after restoring hidden surfaces; unrecorded visual repaint acceptance remains. |
| 44 | Focus view combines fullscreen, hidden browser, and enlargement, then restores prior state. | Verify visible exit path and state restoration with the desktop window manager. |
| 45 | Per-pane Fit/Fill is explicit and persisted in session state. | Inspect cropping and opaque boundaries for portrait and mixed-aspect sources. |
| 46 | Per-pane Loop can be disabled; ended panes expose Replay. | Verify interaction with bulk resume and restored ended media. |
| 47 | Pane menu provides 0.5×, 1×, 1.5×, and 2× playback rate. | Confirm actual video/audio pitch and behavior on supported backends. |
| 48 | User-local desktop entry has its own icon and matching `StartupWMClass`; launcher points to this checkout. | Recheck menu, taskbar, portal, and pinned-launcher identity after packaging changes. |
| 49 | A no-argument wall launch uses the last valid folder; explicit paths take precedence. | Test removed/unavailable folders and argument combinations in an installed launcher. |
| 50 | MPRIS targets the selected wall source for metadata, play/pause, seek, and volume; it unregisters outside active wall mode and while locked. | Same-process multiple-window service/object-path registration is a known limitation; verify actual desktop media keys and lock-screen behavior. |
| 51 | Play, seek, source, close, pane, and error controls carry contextual accessible names. | Orca and other assistive-technology review has not been performed. |
| 52 | Browser status count and thumbnail-size controls remain present, with a narrower wall-mode slider minimum. | Count readability was inspected at 1000×700 and 125% scaling. Check arbitrary translations and user font sizes. |

## Verification evidence

- The current automated run reports **26 video-wall checks and 7 MPRIS checks passing** on the final default-style run. Counts include setup/cleanup. A 25-check earlier wall suite also passed under Layan/Kvantum at 125%. The suites use generated local media and include decoded-frame/progress checks, opaque-paint regression coverage, audio routing, pause/seek behavior, filter and navigation stability, Undo/session recovery, and MPRIS properties/commands.
- The implementation screenshot set includes rendered application states at 125% scaling with Kvantum. Narrow headers, readable counts, long titles, error recovery, focus view and paused/muted state were inspected after the header correction.
- The final selected native Wayland run reports **11 checks passing**, including setup/cleanup. The installed KDE launcher started the current build; remembered-folder, explicit-folder and fallback launch checks also passed.
- Automated tests verify opaque wall and pane backgrounds against a translucent palette. This does not prove flicker-free native Wayland playback or correct repaint after every native-surface hide/show cycle.
- See [QA notes](QA.md) for exact commands, captured states, and the remaining verification limits.
- A prior runtime check confirmed the desktop entry's `StartupWMClass` matches the running `org.kde.ghawren-view` window class.

## Quality gates

| Gate | Status | Evidence and remaining work |
| --- | --- | --- |
| G1 — palettes and contrast | **Pending** | Layan/Kvantum captures were inspected at 125%. Keyboard focus has an inner dashed outline separate from the chosen-source border. Light/dark Breeze and high-contrast/translated-font acceptance remain open. |
| G2 — accessibility | **Pending** | Qt accessibility interfaces expose distinct names for duplicate-pane play/source/close controls; the regression checks these directly. No Orca pass or complete assistive-technology workflow has been performed. |
| G3 — opaque rendering and native surfaces | **Partial** | Automated opaque-paint regression and decoded-media tests pass. Native Wayland tests check fresh frames after hide/show and opaque paint. Unrecorded visual flicker acceptance remains. |
| G4 — exclusive audio | **Automated baseline** | Video-wall and MPRIS tests cover source selection, mute, volume, and recovery paths. Continue checking one-unmuted-output through all combined transitions. |
| G5 — shortcuts | **Partial** | Wall-scoped defaults and action availability are tested. Full conflict checks across KDE custom bindings, dialogs, text fields, sliders, fullscreen, and Escape remain. |
| G6 — browser changes preserve playback | **Partial** | Filter/navigation tests check stable pane/player identity and progress. Sorting, thumbnail-size, and membership repaint combinations remain. |
| G7 — player resource bound | **Automated baseline** | Close/Clear/Undo tests compare player count with current pane count. Long repeated add/remove/undo stress remains. |
| G8 — native Wayland input and drag | **Partial** | Native Wayland Qt tests cover pointer-button routing, menu replacement, focus/seek/filtering and fresh frames after surface restoration. Synthetic drag acceptance checks capacity and types; cross-application physical drag/drop still needs a manual pass. |

## Known limitations

- The service currently uses a single MPRIS well-known name and object path. Multiple `MainWindow` instances in one process can conflict; the single-window app path and isolated-bus tests pass.
- Translated-font sizing and Orca operation remain unverified. The six-pane/default and four-pane/narrow Layan layouts were inspected; the browser count clipping is fixed. Arbitrary translations and font sizes remain open.
- Backend-specific playback-rate, non-seekable restoration, and native Wayland rendering require runtime checks beyond the Xvfb/FFmpeg suite.

The original review dialogue and screenshots are preserved in the review bundle. This status document records the implementation handoff without rewriting that evidence or changing the candidate backlog.
