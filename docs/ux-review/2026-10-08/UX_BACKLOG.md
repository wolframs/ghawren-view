# Ghawren View: 52 improvements for everyday use

**Priority: browse files while two to four videos keep playing.** This backlog follows three critique rounds between Codex and `claude-opus-5-5`, using eleven screenshots and the current implementation. This preserves the original review and delivery plan. See [implementation status](IMPLEMENTATION_STATUS.md) and the [delivery ledger](DELIVERY.md) for current behavior and verification; the acceptance criteria below are not automatic completion claims.

The biggest opportunities are readable file identity, a browser that remembers its space, controls that tell the truth, confident audio control, and recovery from accidental actions. The existing independent playback, folder navigation and opaque wall painting are foundations to preserve.

**L:** hours to roughly a day in this checkout. **M:** several days, or meaningful state, integration or verification work. These are rough judgments, not measured estimates. **First / Next / Later** are priority bands, not promises to implement every item. Dependencies can pull a Next item forward.

Evidence: **S01–S09** refer to the [screenshot index](README.md#evidence); **B6** is the older six-pane baseline; **C** means inspected source; **I** means an interaction hypothesis or proposal. Screenshot evidence establishes appearance, not performance. Acceptance checks describe what a future implementation must demonstrate.

## Interaction rules

- Folder navigation, filtering and selection inside the wall continue playback without seeking, replacing, or reordering panes.
- Choose one audio source; permit global silence; never unmute two outputs. Audio choice, actual sound, and keyboard focus are distinct states.
- Keep left-click-to-listen. Right/middle clicks and opening menus do not change sound. Keyboard focus alone does not change sound.
- Pane locations stay stable when sound changes. Moving, enlarging, cropping or replacing a pane is an explicit command.
- Bulk Resume restores only playback stopped by the corresponding bulk action. It respects individually paused, ended, failed and removed panes.
- Leaving wall mode retains today's pause policy. Returning offers explicit Resume; navigating folders within the wall does not leave wall mode.
- Close/Clear offer Undo and release players immediately. Undo restores the original playback intent, subject to any current bulk or hidden-mode pause. It does not overwrite a subsequently chosen audio source or undo a newer wall mute.
- Restart/session recovery comes up paused. Duplicate sources remain intentional and supported. Six entries remain the player limit.

## Suggested first twelve delivery slices

These slices group related candidates; they are not twelve tiny commits or a fixed schedule. The sequence puts visible improvements early while respecting state dependencies.

| Order | Deliverable | Candidate IDs |
| --- | --- | --- |
| 1 | Register configurable wall commands and correct mouse-button routing. | 30, 28 |
| 2 | Make titles identifiable: middle elision and pane numbers. | 17, 18 |
| 3 | Reclaim video space with one transport row and a narrow-header variant. | 20, 19; include paused-state wording from 21 |
| 4 | Preserve browser width across mode changes/restarts; offer Hide browser. | 1, 2 |
| 5 | Give messages and compact state information a stable header region. | 3, 26 |
| 6 | Initialize transport correctly and provide loading, silent-video and useful error states. | 32, 34, 33 |
| 7 | Add wall volume and mute with accurate source wording. | 23, 24, 25 |
| 8 | Make file discovery faster using Videos only and the existing name filter. | 5, 6 |
| 9 | Show wall membership in the browser and explain add/capacity results. | 8, 10 |
| 10 | Make bulk pause/resume and return-from-Browse behavior reliable; protect seeking from stray scrolling. | 31, 7, 35 |
| 11 | Connect pane menus to the browser and support deliberate replacement. | 14, 15, 13 |
| 12 | Add lightweight snapshot-based Undo for Close/Clear and make Clear less easy to misclick. | 40, 41, 39 |

Then prioritize keyboard traversal (37), desktop entry/launcher (48–49), and paused session recovery (42). Those three medium-sized areas make the prototype substantially easier to use every day. An implementation can ship useful slices independently; it need not wait for the full list.

## Browse without disturbing playback

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 01 | First · L | **Remember browser/wall width.** Save splitter state instead of resetting to `{350, 850}` on every attachment. Width survives a Browse/View round trip and restart, with bounds appropriate to the current window. | C: `attachBrowser()`; S08. |
| 02 | Next · L | **Hide browser without losing it.** A discoverable action gives the wall more space and restores the previous browser width, selection and scroll position. It does not pause or recreate players. | S08, I; depends on 01. |
| 03 | First · L | **Messages do not move videos.** Put notices in an existing, bounded header region; provide a details action when text will not fit. Overflow/partial-add notices clear without leaving stale text. Pane geometry stays identical. | C: `mMessage`; B6. |
| 04 | Next · L | **Wall-appropriate toolbar.** Hide image-editing tools in wall mode; clarify arrows as previous/next media selection. Keep folder navigation and preserve normal image-mode actions. Selection arrows do not leave the wall. | C: `goTo()`/`goToPrevious()`; S02–S09. |
| 05 | First · L | **Videos-only toggle.** Reuse the existing kind filter, retaining directories and supported archives needed for navigation. Restore mixed browsing appropriately outside wall mode. Sorting/filtering leave players running. | C: `SortedDirModel::setKindFilter()`. |
| 06 | First · L | **Quick find close to the browser.** A nearby control and configurable shortcut focus the existing debounced Name contains filter. Clear/escape behavior is local to the filter and does not unexpectedly invoke Browse mode. No second search backend. | C: `NameFilterWidget`; G5. |
| 07 | First · L after 31 | **Explicit Resume when returning.** Retain the pre-hide running set and offer one Resume action when the wall returns. User-paused panes remain paused; newer pause reasons are respected. Folder navigation inside the wall continues uninterrupted as today. | C: wall-mode transitions; depends on 31. |

## Find and add the right files

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 08 | Next · M | **On-the-wall browser markers.** Add a small thumbnail marker carrying pane numbers or a count for duplicates. Add/close/clear updates the marker immediately; navigation shows membership for files in other directories when they become visible again. | S01/S07, C: thumbnail delegate; depends on 18. |
| 09 | Next · L | **Add and advance.** A configurable alternate add command adds selected video(s), then selects the next eligible video. Repeated use fills the wall without mouse travel; full capacity stops the sequence with clear feedback. | C: existing addition and media navigation; depends on 10, 30. |
| 10 | First · L | **Honest add and capacity feedback.** Show selected-video count and room left where useful. Disable or explain Add at six. Partial operations report how many were added and why others were skipped; intentional duplicates remain allowed. | B6, C: selection/action enablement and `addUrls()`; depends on 03. |
| 11 | Later · L | **Useful vacant grid cell.** A restrained Drop video here target makes the empty cell at three/five panes useful. It is a normal widget outside video surfaces, accepts valid additions, and disappears when full. | S01, I; depends on 12. |
| 12 | Next · L | **Honest drag feedback.** Show Drop to add and available space only for supported video URLs. Unsupported drops are refused or explicitly explained; a full wall does not imply a successful drop. Avoid blocking remote/unknown-type URLs through speculative MIME guessing. | C: current any-URL acceptance; G8 remains necessary. |
| 13 | Next · M | **Replace deliberately from the menu.** Replace this pane with the single selected browser video. Keep the slot and chosen-source identity, release the old decoder, initialize new loading/error state, and define playback intent explicitly. Duplicates remain supported; recovery can reuse the Undo snapshot machinery. | C, I; depends on 14, 32–33; reuse 40 when available. |
| 14 | Next · L | **Pane context menu.** Show in browser, Copy location, Restart, Close and Close others are available by pointer and keyboard. An explicitly labelled Open in View follows the existing pause-on-leaving policy. Menus never switch audio merely by opening. | C: no pane menu; depends on 28, 30. |
| 15 | Next · L | **Keep folder context visible.** When the browser navigates elsewhere, show a quiet parent-folder hint on a pane or in its menu. It yields before the filename in narrow headers; the existing full-path tooltip remains. | C: title uses basename; S01, I. |
| 16 | Later · L | **Actionable empty state.** Keep the current instructions, add a useful shortcut hint, and offer Restore last wall when a valid saved wall exists. The action restores paused and handles missing sources. | S02; restoration depends on 42. |

## Identify panes and reclaim video space

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 17 | First · L | **Middle-elided pane names.** Replace hard clipping with visible elision preserving useful filename endings. Two files differing at the tail remain distinguishable in narrow panes, and full paths remain available on hover. | S04/S07/S08, C: title `QLabel`. |
| 18 | First · L | **Pane numbers.** Small numbers identify duplicates and keyboard targets. They follow visual grid order after deliberate moves/add/remove; internal pane identity remains stable for playback and recovery. | S07, C. |
| 19 | Next · L | **Compact narrow headers.** At limited width, optional folder text yields first and secondary controls may become icons with full tooltips/accessibility. Filename suffix, audio cue and Close remain usable; test real fonts/translations rather than promising a fixed character count. | S08; depends on 17, 51. |
| 20 | First · L | **One transport row.** Put time beside play/seek instead of on a separate row. Reserve stable time width so digit changes do not shift the slider; expand video space while preserving usable seek width. | All pane captures. |
| 21 | Next · L | **Readable paused state.** Indicate Paused in existing control text or a quiet state treatment, rather than relying only on a small play glyph. It differs visibly from loading, playing and ended states without a new permanent row. | S03–S07, I; coordinate with 20, 32. |
| 22 | Next · L | **Stronger chosen-source cue.** Use a modest header treatment and a textual/shape cue in the opaque paint path. It remains identifiable in grayscale and does not compete with transient keyboard focus. Switching source never changes layout. | S07; G1/G3. |

## Control sound confidently

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 23 | First · L | **Wall volume control.** Replace fixed 0.6 with one perceptually mapped control applied to the chosen source and retained across source changes/restarts. Other outputs stay muted. Optional short ramps must not weaken exclusive routing. | C: hard-coded volume; G4. |
| 24 | First · L | **Wall mute.** Permit silence while videos keep playing. A persistent visible mute state does not change the chosen source, positions or per-pane play intent. Choosing another source respects wall mute. | C: current mandatory source unmute; coordinate with 25. |
| 25 | First · L | **Truthful sound wording.** Report chosen source separately from whether it is playing, globally muted, missing audio, loading or failed. Do not call a paused/silent/failed clip Listening. State changes update text and accessibility together. | C, S09; depends on media-state information in 32/34. |
| 26 | First · L | **Compact wall status.** Use the header for pane count and an elided chosen-source hint, replacing redundant Video Wall text where useful. Optional text yields before essential controls on narrow windows; details remain accessible. | S08, I; coordinate with 03, 25. |
| 27 | Next · L | **Predictable source handoff on close.** Select the nearest surviving pane in visual order rather than always the first; preserve current wall mute and make the handoff evident. Failed or audio-less successors must not be represented as audible playback. | C: first-pane handoff; depends on 24–25. |
| 28 | First · L | **Only left click selects sound.** Limit the existing surface-click handler to the intended mouse button. Right/middle clicks and keyboard context menus leave sound unchanged. Verify event delivery on the native surface. | C: unguarded MouseButtonPress; G8. |
| 29 | Next · L | **Numbered source shortcuts.** Register configurable local Alt+1…6 defaults if conflict-free. They work while the browser has focus, preserve wall mute, and never reorder panes. | C, I; depends on 18, 30 and G5. |

## Make controls predictable

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 30 | First · L | **Configurable wall commands.** Put wall operations into the KDE action collection so menus/buttons share behavior and users can configure shortcuts. Resolve defaults against Gwenview actions; keep normal editing keys and file operations intact. | C: most wall commands are bare buttons; G5. |
| 31 | First · M | **Bulk pause remembers intent.** Resume restarts only panes stopped by that bulk operation, not already-paused clips. Individual changes, close, new panes, ended/error states, and overlapping bulk/hidden-mode pauses update pending resume correctly. A second action must not overwrite a still-needed snapshot. | C; medium effort reflects interacting state, not merely swapping a button label. |
| 32 | First · L | **Valid loading and transport states.** Initialize button icon/text before signals arrive. Use Loading or unavailable time while unresolved, elapsed-only for valid non-seekable media, and disabled/hideable seek controls where appropriate. A failed load never leaves a blank play button. | S09, C: icon set only on playback-state change. |
| 33 | First · M | **Useful error pane.** Replace the dead black surface with filename, comprehensible cause and Retry/Show in browser/Close. Transport and sound controls reflect failure. Retry clears stale errors and recovers after the source becomes readable, without disturbing neighbors. | S09, C; hiding native surfaces requires G3/G8. |
| 34 | Next · L | **Silent-video and format information.** Use loaded media capabilities to distinguish no audio from metadata still arriving. Offer available resolution/rate/format in existing tooltip/details, tolerating absent metadata. Silent clips stay playable. | C: no capability-driven cue; supports 25. |
| 35 | First · L | **Safe, useful seeking.** Reject accidental wheel seeking on unfocused sliders, provide meaningful time-based keyboard steps, and coalesce drag seeks with a final seek on release. Long/short/non-seekable sources behave sensibly; neighboring playback keeps progressing. | C, I: wheel impact needs interaction validation. |
| 36 | Later · L | **Seek-time preview.** A tooltip shows the time under the pointer/focused slider target, without extracting preview thumbnails. Its position agrees with the actual seek; it works at fractional scaling. | C: no preview; depends on 35. |
| 37 | Next · M | **Keyboard traversal of browser and panes.** Provide a conflict-checked browser/wall focus command and pane navigation; make play, source selection, menu, close and Undo reachable. Keep arrows/typing/Space in text fields and sliders meaningful. Do not globally repurpose file-deletion Delete as pane close. | C; depends on 30/40/51, G5/G8. |
| 38 | Later · L | **Move pane by command.** Move left/right through explicit menu/actions, reusing existing widgets. URL, position, play intent, chosen-source identity and focus travel with the pane; numbering reflects new visual order. | C: current re-grid preserves players; G3. |
| 39 | Next · L | **Clear wall is distinct from Pause.** Label scope clearly and separate/move it from the adjacent transport command. Users do not mistake it for deleting files; Undo is available instead of a routine confirmation dialog. | S01/S03; depends on 41 for safe recovery. |

## Recover work and mistakes

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 40 | Next · M | **Undo Close from snapshots.** Store URL, position, play intent, loop/rate, slot and source choice; release the old player immediately. Rebuild and seek only when ready. Restore within an appropriate seek tolerance; respect newer source/mute/pause decisions and explain full-wall or missing-file conflicts. | C; 32–33, G4/G7. |
| 41 | Next · M; L after 40 | **Undo Clear.** Reuse snapshots to restore the full wall in order with independent state. Preserve newer decisions or explain conflicts if the user added panes meanwhile. Repeated Clear/Undo releases resources and never mixes sound. | C; depends on 40, G4/G7. |
| 42 | Later · M | **Paused session recovery.** Persist wall entries, positions, order, loop/rate and appropriate layout/audio settings. Restore paused; missing files become recoverable placeholders. Use coherent snapshots and bounded writes so a restart does not lose the entire session. | C: no current restart persistence; depends on 33/40. |

## Viewing comfort

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 43 | Later · M | **Enlarge one pane explicitly.** Temporarily fill the wall with a chosen pane; restore order/geometry afterward. Audio choice does not change and other wall entries keep their intended playback. Hidden native surfaces must resume rendering correctly. | C, I; G3/G8. |
| 44 | Later · L after 02/43 | **Reversible focus view.** Combine existing fullscreen with browser hidden and one enlarged pane. Exit restores previous fullscreen, browser and layout states, rather than imposing defaults; retain a visible exit path. | I; depends on 02/43 and checking existing fullscreen integration. |
| 45 | Later · L | **Explicit Fit/Fill.** Keep Fit as default; offer per-pane Fill with clear cropping semantics. Position/play state stay intact, and no pixels escape into neighboring panes. Portrait content is never automatically cropped. | S06/S07, I; G3. |
| 46 | Later · L | **Per-pane loop choice.** Keep today's looping default; permit stop-at-end with a clear Replay action. Bulk Resume does not silently restart ended panes; replay starts from the beginning. | C: unconditional infinite loops; coordinate with 31. |
| 47 | Later · L plus backend checks | **Per-pane speed choice.** Offer a small native menu, showing non-1× rate without adding a row. Rate survives loops; replacement behavior is explicit. Check actual decoding/audio/pitch behavior rather than promising backend-independent results. | C, I; coordinate with 20/40/46. |

## Fit the desktop and daily routine

| ID | Priority · effort | Concrete improvement and acceptance | Evidence / dependencies |
| --- | --- | --- | --- |
| 48 | Next · L | **Proper desktop launcher and identity.** Add a matching Ghawren View desktop entry/icon identity for menu/taskbar/portal use, without replacing installed Gwenview. Launching and pinning use the correct executable and distinguish the two apps. | C/runtime: current run.sh entrypoint and missing desktop-entry portal warning; no packaging overhaul. |
| 49 | Next · L | **Launcher returns to the last folder.** A normal launch opens wall mode at the last valid directory, with fallback when unavailable. Explicit command-line paths still take precedence; persisted videos are restored paused only if session recovery is chosen. | I; depends on 48 and settings handling. |
| 50 | Later · M | **Media keys control the chosen source.** Integrate wall players with MPRIS, including correct state/metadata and supported transport. Hardware play/pause targets that source, not the slideshow; service presence and lockscreen behavior are deliberate. | C: existing adaptor targets slideshow; requires wall routing, not just a service rename. |
| 51 | Next · L | **Contextual accessible names.** Extend existing labels with pane number/filename and meaningful state so six seek/play/source controls are distinguishable. Icon-only variants remain discoverable and operable; announcements do not chatter on every frame. | C: generic labels already present; G2. |
| 52 | Later · L | **Readable browser status count.** Prevent counts such as 4 videos from clipping behind adjacent controls. Preserve useful count and thumbnail-size access at default/narrow widths without widening the browser by force. | S02–S09. |

## Eight verification gates — separate from feature count

| Gate | What to verify |
| --- | --- |
| G1 | Light/dark Breeze, the user's Layan, and an available high-contrast palette. Source choice and keyboard focus remain distinguishable through text/shape in grayscale; disabled controls remain legible. |
| G2 | Accessibility inspection and an Orca pass where available: identify panes and operate the full browse/add/play/source/close/undo loop. No claim that this review has already performed that pass. |
| G3 | Re-run opaque painting checks after layout/surface visibility changes, then inspect real Wayland playback without recording. Capturing the app is not proof that flicker is absent. |
| G4 | Assert at most one unmuted output through source switches, mute changes, close, replacement, undo, and recovery. Every player begins muted until routing is settled. |
| G5 | Check shortcuts against actual Gwenview/file actions, input fields, sliders, dialogs, menus, fullscreen and Escape behavior. Scope pane actions so browsing text and file deletion remain safe. |
| G6 | Folder navigation, filters, sort, thumbnail-size changes and membership repaint preserve player identities and positions continuing normally. They do not re-grid the wall. |
| G7 | After repeated close/add/clear/undo, player count equals **current wall entries**, bounded by six. Temporarily hidden focus-view entries still count; closed entries must not retain decoders. |
| G8 | Real Wayland checks for pointer/context-menu delivery, drag feedback, focus transfer and hiding/restoring native video surfaces. Xvfb screenshots alone are insufficient. |

## Defer these until everyday browsing is comfortable

- Haruna/libmpv/backend replacement, accurate frame stepping, synchronized duplicate comparison, and audio meters.
- Reordering/replacing through drops directly onto native video surfaces, and complex three/five-pane span layouts.
- Named walls, persistent per-file resume history, frame capture into View, and a Dolphin service menu.
- Automatic resume on returning to the wall and background playback outside it. Both change today's pause policy.
- Remote/live-feed entry and reconnection handling need a separately scoped design; these captures evaluate local video files, not stream reliability.

## Existing behavior to preserve

Independent players and positions; duplicate sources; the six-entry limit; GPU/native video rendering and opaque wall gaps/borders; playback across folder navigation; retained paused panes when leaving the wall; double-click/drop/Ctrl+Enter additions; Ctrl+Shift+W return; left-click sound choice; focused-video Space; existing full filename/path tooltips; native filtering/sorting/thumbnail size/details/hidden files/sidebar/folder navigation/fullscreen; separate `ghawren-viewrc` alongside installed Gwenview.

Relevant implementation: [pane controls](../../../app/videopane.cpp), [wall layout/controller](../../../app/videowallpage.cpp), [window integration](../../../app/mainwindow.cpp), [name filtering](../../../app/filtercontroller.cpp), [thumbnail delegate](../../../lib/thumbnailview/previewitemdelegate.cpp), [kind-filter model](../../../lib/semanticinfo/sorteddirmodel.cpp), and [MPRIS adaptor](../../../lib/mpris2/mprismediaplayer2player.cpp).

The [decision record](DECISIONS.md) explains the choices and corrections; the [review index](README.md) records how the review was run and what each screenshot shows. Where Codex's final synthesis differs from Opus's suggested order or estimate, this backlog is the working recommendation.
