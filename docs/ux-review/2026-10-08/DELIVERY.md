# UX delivery ledger

The review is a candidate backlog; this file records delivered behavior separately from proposals. The priority remains browsing folders while two to four videos keep playing.

## Working sequence

1. **Checkpoint the existing launcher.** Commit the reviewed local launcher and establish this ledger.
2. **Pane foundations.** Readable numbered titles, compact transport, honest media states, safe seeking, accessible controls, and correct pointer routing.
3. **Wall state and recovery.** Remembered browser width, stable messages, volume/mute, intent-preserving pause/resume, pane menus, and snapshot Undo.
4. **Browser integration.** Configurable actions, videos-only and quick name filtering, membership markers, and last-folder launch.
5. **Integration acceptance.** Real decoded-media tests, layout screenshots, native Wayland checks, review of pause/audio/resource invariants, and checkpoint publication.
6. **Remaining comfort work.** Assess session restoration, keyboard traversal, focus view, desktop media controls, and remaining backlog candidates against the integrated result.

## Ownership and checkpoint policy

- Astra integrates and reviews. Sol agents own pane and wall implementation separately; Luna audits shortcuts and contributes focused regression checks.
- Checkpoints use named-file staging and Forgejo `origin`, branch `feat/video-wall`. No upstream pushes.
- Each published implementation checkpoint records verification and known limitations here. Screenshots do not establish absence of the recording-sensitive flicker; that needs an unrecorded desktop observation.

## Checkpoints

### Launcher and delivery baseline

- Existing user-local launcher calls `run.sh`, reaching the most recent compiled binary.
- Prior validation: desktop entry validator and launch through KDE succeeded. Build-on-launch is not enabled.
- Implementation slices above are in progress; no completion claim is made for the 52 candidates.

### Pane controls

- Implemented numbered titles, middle elision, compact transport, contextual accessible labels, reliable initial controls, silent-media details and error retry.
- Added coalesced drag seeks, time-based keyboard seeking and unfocused-wheel protection. Native-surface right/middle clicks no longer select sound.
- Added playback-intent/suspension and asynchronous restoration APIs for the wall controller. Pending restoration respects seek readiness.
- Validation: app and test targets compile; the first seven real-playback regression cases passed before an outdated Clear-button test stopped the initial run. The updated full suite and native acceptance are still in progress.

### Desktop media control foundation

- Added a library API for selecting the wall's media player and intent-aware commands. The main-window integration follows in the next checkpoint.
- MPRIS exposes chosen-source metadata, transport, seeking, rate and volume; video navigation does not invoke the slideshow. Source deletion disconnects the old target.
- Validation on the integrated working tree: **7 MPRIS checks passed** using actual D-Bus requests and generated media in an isolated session. These include source switching, stale track IDs, remote Play during bulk pause, hidden/empty service lifetime, volume/mute and simulated lockscreen notifications.
- The inherited single-process/multiple-main-window D-Bus object-path limitation remains: the first registered window owns the service.

### Integrated daily-use wall

- Integrated browser persistence/filtering/membership, shared KDE commands, truthful sound/mute/volume, explicit bulk resume, menus/replacement/Undo, paused session recovery, last-folder launch, enlarge/Fit/Fill and reversible focus view.
- Fixed source-slot restoration after Undo, action availability outside wall mode, queued filter acceptance, decoder readiness during restoration, and narrow header/count clipping found during review.
- **25 wall checks passed** on Xvfb, including decoded media, fresh frames after enlargement, accessibility identity, filter continuity, error retry, snapshot resource counts, recovery, focus view and seek input. **10 selected native Wayland checks passed** under Kvantum for painting, native pointer/context-menu delivery, surface hide/show, focus view, seek, filtering, replacement and accessible controls.
- **7 MPRIS checks passed** on an isolated session bus. Simulated lock notifications test policy; they do not constitute a physical lockscreen test.
- Next: final 125% Layan captures, theme checks, reproducible capture helper, and final status/limitations documentation. The user-recording-sensitive flicker still needs an unrecorded visual observation; tests cannot certify its absence.

### Final polish and acceptance checkpoint

- Added a distinct keyboard-focus outline, configured-shortcut guidance in the vacant cell, clearer add feedback, and remote-video drag type handling. Known image extensions are rejected; unknown HTTP media can be tried by the backend.
- Final sequential verification: **26 wall checks, 7 MPRIS checks, and 11 selected native Wayland checks passed**, including setup/cleanup. The earlier 25-case wall suite also passed under Layan/Kvantum at 125%.
- Added separate MPRIS and screenshot helper scripts. Saved ten inspected Layan captures with hashes and capture assertions, plus durable [verification receipts](verification-results.txt).
- Verified the actual executable's remembered-folder, explicit-folder and missing-folder launch paths. Reinstalled the desktop entry and launched the current build through KDE; left that instance open for the user.
- [Implementation status](IMPLEMENTATION_STATUS.md) maps all 52 candidates to present behavior and remaining acceptance. [QA.md](QA.md) records unrecorded flicker, Orca, theme/font, physical drag/drop, backend and long-session limits. This checkpoint completes the implementation pass, without declaring those manual quality gates closed.


### Per-pane playlists

- Delivered the requested grouped-drop/append semantics, per-pane queues, three repeat modes, chosen-pane configurable transport shortcuts, and media-key playlist routing.
- Extended Undo and paused session recovery with queue/index/repeat; queued-file browser badges refresh after edits. Added compact queue controls and bounded long menu labels.
- Integration checks caught and fixed replacement URL reentrancy, loss of Ended state when pausing at end-of-media, and modified arrows falling through to a different pane's seek slider. The final chosen-pane play/pause key is registered and tested.
- Final validation: **37 wall checks, 8 MPRIS checks, and 13 native Wayland playlist checks passed**, including setup/cleanup. Rendered capture assertions passed for thirteen states; three new playlist states are retained with hashes.
- See [playlist behavior, shortcuts and acceptance](PLAYLISTS.md). Physical cross-application drag/drop and unrecorded flicker acceptance remain distinct from synthetic/native Qt event tests.


### Large playlist correction

- User's 100-video example exposed the action-per-track menu as unsuitable. Replaced it with a bounded, resizable, modeless playlist window and a uniform-row scrolling list.
- Added live filtering, Show current, explicit activation, batch removal and stable open-panel updates. Removed the destructive Keep only current shortcut from this interface.
- Checked actual 120-entry and filtered captures. Search starts at the first result; ordinary playback/queue updates retain browsing position. Escape is scoped to the panel, keeping the wall active.
- Validation: **38 wall, 8 MPRIS, 5 native Wayland checks passed**, including setup/cleanup; capture assertions passed. [Panel guide and evidence](PLAYLIST_PANEL.md).
