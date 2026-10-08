# Per-pane playlists — 2026-10-08

The original menu described here was subsequently replaced after testing real-sized queues: see [large playlist panel delivery](PLAYLIST_PANEL.md). The original acceptance evidence remains below.

Each video pane now owns an ordered queue, backed by one player and one audio output. The wall still has a maximum of six panes; queued items do not allocate additional players.

## Interaction

- Drop multiple videos into empty wall space: create one new playlist pane, retaining drop order and duplicate entries.
- Drop onto any existing pane, including its video surface or controls: append supported videos without restarting the current track. This works at six-pane capacity.
- **Add selected** and double-click retain the separate-pane behavior. **New playlist from selected videos** uses visible browser order; **Append selected videos to chosen pane** uses the same order.
- The **1/N** button shows the current queue position and opens track selection, previous/next, repeat and removal commands. Long labels are middle-elided; their tooltips retain full locations. Narrow panes keep navigation in the menu and shortcuts.
- **Don't loop** advances through the queue and stops at the last track. **Loop current video** repeats that track. **Loop playlist** wraps from the last track to the first. New panes default to Don't loop; old saved loop settings migrate.
- Selecting or skipping a track preserves paused/suspended intent, speed and audio routing. Appending does not resume an ended or paused pane. Failed entries remain visible for Retry or explicit Next rather than silently skipping files.
- Closing, clearing or replacing a pane captures the entire queue, current index, position and repeat mode for the existing one-level Undo. Individual queue edits do not create a wall Undo snapshot. Restoring a saved session remains an explicit, paused operation.
- Browser membership badges include queued files and list each containing pane only once, even when its queue contains duplicates.

## Keyboard and desktop controls

Choose a sound source with **Alt+1…6**. The following commands target that pane regardless of keyboard focus; menu/buttons on another pane still act locally without changing audio selection.

| Shortcut | Action |
| --- | --- |
| Ctrl+Alt+Space | Play/pause chosen pane |
| Ctrl+Alt+Left / Right | Previous/next track |
| Ctrl+Alt+R | Cycle Don't loop → Loop current video → Loop playlist |
| Ctrl+Alt+Q | Open playlist |
| Ctrl+Shift+L | New playlist from browser selection |
| Ctrl+Alt+L | Append browser selection to chosen pane |

All are KDE actions configurable through Settings → Configure Keyboard Shortcuts. The installed KDE global shortcut configuration had no exact conflicts with these defaults. A disabled Next/Previous at a queue boundary does not turn into a seek on a different focused pane.

MPRIS Next/Previous and LoopStatus target the same pane. Relative seeks beyond the end delegate to Next, following the [MPRIS player specification](https://specifications.freedesktop.org/mpris/latest/Player_Interface.html#Method:Seek). Duplicate queue entries produce distinct track identities so stale SetPosition requests cannot seek a later visit.

## Acceptance

Final results and screenshot hashes accompany this document. The checks use decoded synthetic media and actual end-of-media transitions, not fabricated end signals. Native Wayland checks use Qt-delivered input on the live compositor; physical cross-application drag sources and recording-sensitive flicker remain manual acceptance items as described in [QA.md](QA.md).

| Final run | Result |
| --- | --- |
| Full wall suite, Xvfb | 37 passed, 0 failed |
| MPRIS suite, isolated D-Bus | 8 passed, 0 failed |
| Playlist subset, native Wayland/Kvantum | 13 passed, 0 failed |
| Screenshot helper | 3 passed, 0 failed; thirteen rendered states |

Qt counts include setup/cleanup. [Pass/fail receipts](playlist-verification.txt) retain the test names. Coverage includes actual end-of-media behavior, paused navigation, duplicate IDs, append without interruption, grouped drops at pane capacity, queue Undo/session recovery, queue-menu edits and actual configurable shortcut delivery while focus is elsewhere.

[Two playlist panes](playlist-screenshots/12-playlists.png) · [Queue menu](playlist-screenshots/13-playlist-menu.png) · [Four narrow panes](playlist-screenshots/14-narrow-playlists.png) · [Screenshot hashes](playlist-screenshots/manifest.json)

The final application binary was rebuilt. Existing running instances retain the old build until reopened through the launcher.
