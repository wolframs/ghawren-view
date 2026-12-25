# Ghawren View changelog

## 2026-12-26 — a shorter README

- The README is the front page again: what the app is, pictures, how to get it. The manual it had grown into (the wall in detail, Sort mode, every key) moved to [docs/USING.md](docs/USING.md) unchanged.
- A screenshot of Sort mode, made by the new `scripts/capture-sort.sh`: real clips are copied into a home folder of its own, so neither the clips nor the real folders are touched or shown.
- The clone command names the repository.

## 2026-12-25 — after two reviews of the wall changes: Undo for moves, safer drags, clearer words

Two GPT-6.3 Astra reviewers looked at the changes below, one at how they are to use, one at the code. What they found and what was done:

- **A move can be undone.** `Ctrl+Alt+Z` takes back the last move between panes: the videos return to their rows, the one that was playing plays on, a pane the move closed opens again, a pane it opened closes. Before, Undo could even make it worse: after replacing a pane and moving a video into the replacement, Undo deleted that pane and the video with it.
- Fixed: after moving selected videos out of a playlist window, the same row numbers stayed selected, so the next `Alt`+digit sent away videos nobody had chosen. The selection now stays with its videos, and the line under the list says how many are selected.
- Fixed: a pane that was playing when it closed came back paused from Undo.
- Fixed: closing a playlist window, or its pane, while one of its rows was being dragged crashed or hung the program; a move menu left open could act on a pane closed meanwhile.
- Fixed: a menu or a drag begun before the playlist changed could move another video than the one chosen, also with the same video in the list twice. Such a move now does nothing and says so.
- Fixed: on repeat, taking away the last video while it played went back to the one before it instead of on to the first.
- Fixed: `Alt`+digit and `Ctrl+Alt`+digit did nothing while a button of the playlist window had the keyboard.
- Fixed: folders read after you left the wall for Browse started playing there, unseen. *Add selected and advance* moved on although an empty folder had added nothing.
- Fixed: a drag from a file manager with `Shift` held was answered as a move; the wall only plays files and now answers with a copy.
- **Words.** The strip says when several dragged videos become one playlist, is not offered for a pane's whole playlist (which has its pane already), and draws its plus sign in the colour of its text (it was white on light in fullscreen). A full wall says where a drop still goes. The message after a move names the pane by the number you asked for, also when closing the emptied pane renumbers it. The move menus show their keys. What did not fit comes first in the status line. Folders being read are announced until they are read; an unreadable folder is no longer called empty.
- **Add selected** stays usable on a full wall, so its menu with *Append…* opens; pressed, it says the wall is full and names the appending key.
- **Split ▾** follows a selection of several folders (*Split 3 folders*), with the same choices as the right-click menu.
- **A re-check of the above** by a third reviewer was cut short by its provider's safety filter before it wrote a report; its probes and logs were enough to act on. From them: Undo of a move in a shuffled pane put the video back at a random place in the round, where it could come last and leave the others unplayed (the round is now as it was); Undo no longer overrides a video you put on after the move, or a repeat mode chosen since; closing the main window while a playlist row was being dragged crashed (the window now waits for the drop); a wall replaced while a row of the maximized pane was dragged left every new pane hidden; *Add selected and advance* could move the selection on for some other addition, or after you had selected something else; the Split menus called an unreadable folder empty; a move-only drag that nothing accepts no longer brings up the strip. Two older faults turned up as well: Undo of a split that had replaced the wall gave the sound to the last pane instead of the one that had it, and one of two entries of the same video dragged past the other left the row numbers out of order.
- Not taken up: a dialog when `Ctrl+Enter` has more folders than free panes (the status line says what was left out), configurable `Alt`+digit keys in the playlist window, a kept list of past notices, feedback in fullscreen for a move by key.
- Verified: 112 wall checks, 52 Sort mode checks and 8 media-key checks passed on Xvfb (including setup/cleanup; two Sort cases that need named disks were skipped), the wall suite also under `LC_ALL=C.UTF-8`; 27 of the wall's newer cases passed on native Wayland in a headless nested KWin, the four real-drag cases being X11 only. The new cases were also run without the fixes: each failed, the drag cases with the crashes and the hang the reviews had found. Screenshots of the strip (windowed and fullscreen), the move menu, the playlist window's count and the Split menu for folders were looked at. Not tried on the real desktop, with a real mouse, or with a real drag on Wayland.

## 2026-12-25 — folders on the wall, videos between panes, a place for a new pane

- **A place to drop a new pane.** With panes in every cell of the wall, dragged videos could only join an existing playlist. A strip now appears above the panes while a drag is under way: dropped there, the videos play in a pane of their own.
- **Folders.** A selected or dragged folder stands for the videos directly inside it, in the browser's order. Add selected (`Ctrl+Enter`) gives each folder one pane on repeat; dropped on a pane or made a new playlist, its videos join that playlist. With several folders selected, the right-click menu offers *One pane per folder* or all their videos dealt across 2 to 6 panes.
- **Videos move between panes.** `Ctrl+Alt+1`…`6` send the playing video of the pane you listen to to that pane's playlist (one past the last pane opens a new one); the pane menu has *Move this video to*. In a playlist window, drag the selected videos onto another pane, another playlist window or the new-pane strip, press `Alt+1`…`6`, or use **Move to pane**. A pane left without a video closes.
- Fixed: `Ctrl+A` in the browser selected every file seven times, once per column of the file model. The bar read "Selected 315 of 45", the size was seven times too big, and dragging the selection to the wall queued each video seven times. Files are now counted, dragged and added once.
- Fixed while testing with real mouse drags: moving a pane's last video away by dragging it out of its playlist window crashed, because the pane was deleted while the drag was still returning.
- After an independent review of the code: `Ctrl+Alt`+digit no longer repeats while held (it would have sent video after video); `Alt`+digit in a playlist window moves the selection also while the keyboard is in the search field, where it used to type the digit; several folders on a network location (sftp, smb) are no longer offered as if they were videos; moving many videos redraws the playlist window once instead of once per video; under shuffle the pane goes on with the next video of the shuffled order; the strip stays away while rows are reordered inside a playlist window and while a pane is maximized.
- Verified: 94 wall checks, 52 Sort mode checks and 8 media-key checks passed on Xvfb (including setup/cleanup); the ten new cases that send events directly also passed on native Wayland in a headless nested KWin; screenshots of the strip and the two new menus looked at. Not yet tried on the real desktop, with a real mouse, or on Wayland; the drags were driven by synthesized mouse events on Xvfb.

## 2026-12-22 — find duplicates in Sort mode

- **Duplicates** (`Ctrl+D`, a button in Sort mode's header, or the right-click menu) finds pictures and videos you have more than once in the panes' folders: identical files, and similar videos and pictures in another size, quality or format. czkawka 12.0.2 does the comparing; the build script downloads it.
- Copies are listed in groups and the current group's files play side by side. Identical copies come ticked, similar ones are yours to judge: `K` keeps only the current file, **Tick** applies a rule to every group, `Ctrl+Enter` trashes what is ticked and `Ctrl+Z` brings it back.
- One file of every group always stays, files changed since the search are left alone, and the rules never tick a cut or a longer version.
- On a disk where KDE keeps no trash (network shares mounted on first use) ticked files are deleted, always after asking, and the list says so.
- Verified: 53 Sort mode checks and 83 wall checks (including setup/cleanup) passed on Xvfb, including deleting a test copy on the real network share. Not yet used on the real desktop, or on Wayland.

## 2026-12-13 — Sort mode: folders side by side, a player in each

- New **Sort** mode (`Ctrl+Shift+O`, `--sort DIR…`, or the launcher's *Sort Folders*): two to four folders side by side, each with back / forward / up, an editable path bar, a name filter, file sizes and dates, the free space on its disk, and a player under the list.
- Clicking a file plays it in its pane, on a loop; the arrow keys play the file they rest on without opening every one on the way. Images show as pictures. The pane you work in has the sound; the others keep playing quietly. `Space` pauses, `←` / `→` seek.
- `Alt+1`…`4` move the selection into that pane's folder and the next file starts playing; `Ctrl+Alt+1`…`4` copy. `Del` trashes, `Shift+Del` deletes after asking, `F2` renames in place (or several at once with KDE's batch rename), `F10` makes a folder, `Ctrl+X` / `C` / `V` cut, copy and paste, dragging moves or copies between panes.
- Everything goes through KDE's file operations and can be undone (`Ctrl+Z`, redo `Ctrl+Shift+Z`); the Undo button names the step. Taken names ask before overwriting, a folder cannot go into itself, files on their way are greyed out and left out of further moves, and **Stop** cancels. Players let go of a file before it moves; a renamed video continues where it was; panes and wall playlists follow moved files and folders, also through Undo.
- Safety: moving and trashing keys act once per press, not while held; when the last file of a folder is gone nothing is selected, so the next key cannot reach a subfolder; folders being written into and files on their way cannot be moved, renamed or trashed meanwhile; paste goes through the same checks; Undo waits for running jobs; quitting asks while files are moving. A rename reports where the file really went if KIO asked about a taken name. 
- Browse's file, image and navigation commands are off while Sort mode shows, so nothing acts on the hidden browser's files. `Esc` twice returns to Browse.
- Worked around two KIO 6.24 problems: a folder listed twice when two views open it at once, and Undo of a plain rename doing nothing.
- Notices (why a key did nothing) now show for a few seconds over a running job's progress instead of being hidden by it. Coming back to Sort mode from the wall no longer moves the first pane to the browser's folder.
- After a second review (Gemini): copies keep their sources out of reach until done; nothing moves into a folder that is itself on its way; drops and batch renames go through the same checks; Undo and Redo show progress and keep their files out of reach; Redo of a trash or rename and Undo of a copy keep players, panes and selection in step; the wall reopens a video moved to another disk (freeing the old disk's space) and lets go of trashed or deleted ones; players follow files moved under them and drop deleted ones; a selection arriving in several batches stays whole and gives up after 5 s; dropped files are selected once; clicks on the path bar or player hand the keyboard back to the list; the right-click menu acts on the selected entry; Ctrl+L no longer reaches the hidden browser.
- UX after that review: only the pane you work in plays unless **All panes play** is on; a click on another pane's video brings it forward without pausing; the speaker mutes the pane you hear or brings another pane's sound; `[` / `]` change the speed; `Shift+Enter` or a double-click lets the player fill its pane; `Ctrl+A` selects files first; the places menu is in each path bar; free space refreshes after each job; the active pane has a filled band on top; the header separates its toggles from the status line.
- The wall and Sort mode now follow renames and moves made by any KDE program, Dolphin and the batch rename of several files included: KIO announces each on the session bus. A move to the trash is not followed.
- Verified: 34 Sort mode checks, 83 wall checks and 8 media-key checks passed on Xvfb; screenshots looked at. The disk check passed again after the second review (NVMe → HDD, including a 4 GB copy whose original stayed out of reach). An independent code review found nine problems, all fixed. `scripts/test-sort-disks.sh` moved a 4 GB video between real disks on this machine (NVMe NTFS → HDD NTFS, NVMe → NVMe NTFS, ext4 home → NTFS) and passed each time: moves took 3–6 s, Undo 2–3 s, Stop left the file whole. Not yet used on the real desktop with real input, or on Wayland.

## 2026-11-26 — pick panes with one key

- In windowed wall mode the wall's controls share the toolbar row: one row instead of two, about a row more height for the videos. Buttons keep their labels while there is room, then Add selected alone, then icons only; the choice depends on width alone, so it does not flicker. Fullscreen puts the header back above the panes with the same auto-hide. The previous/next-file arrows move to the browser's path bar on the wall; Browse and View keep their toolbar. The toolbar entry can be moved or removed in Configure Toolbars (without it, the wall falls back to two rows).
- Previous / play / next draw their icons at 24 px. Ringed theme icons broke up into grey steps at 16 px on a 125% screen; at 24 px the ring stays whole, and the bar keeps its height.
- KDE no longer adds Alt accelerators to wall buttons. It had underlined a digit in the playlist count ("1/11_0_") and given only the first pane Alt+L, Alt+R, Alt+H and Alt+X.
- On the wall, **1**–**6** pick a pane: it gets the keys and the sound at once. **Tab** / **Shift+Tab** (or **PgDown** / **PgUp**) pick the next / previous pane, wrapping around; a maximized wall flips to the picked pane. **B** goes to the browser and **Tab** in its file list comes back. None of these bring hidden controls back.
- **Ctrl+Tab** now does what plain Tab did: show the controls and move onto them. **Ctrl+Alt+N** picks the next pane; **Alt+1**–**Alt+6** still change only the sound, from anywhere.
- Digits typed in the browser stay type-ahead search; text fields keep typing. The shortcut list leads with the new keys. Reasons: [pane-keys.md](docs/ux-review/2026-11-25/pane-keys.md).
- Verified: 76 wall checks and 8 MPRIS checks passed on Xvfb. Keys were sent by Qt's test tooling only, not typed on a real keyboard or on Wayland.

## 2026-11-25 — quiet keys in fullscreen, a shortcut list, splitting a folder

- Keys no longer bring the header, pane controls or cursor back in fullscreen or on a windowed wall that hides its controls; only the mouse does. Tab still shows them, so keyboard focus never lands on a hidden control.
- **?** (or More ⋮ → Show keyboard shortcuts) keeps a list of the wall's keys in its bottom-right corner until switched off, also across restarts. It shows the current keys, including changed ones, stays up in fullscreen and lets keys and clicks through to the panes. It draws in its own native window because each video is one; checked over playing video on X11 and on a nested KWin Wayland session.
- Split a folder's videos across 2–6 panes: right-click a folder in the browser or folder tree, or use **Split ▾** beside the video count when the folder holds two or more videos. Consecutive runs in browser order, one playlist per pane, Repeat on. If the panes do not fit beside the open ones, the split replaces the wall and Undo brings it back.
- Find filename moved from Ctrl+Shift+F to **Ctrl+F**. Ctrl+Shift+F is also KDE's fullscreen key, and with both enabled on the wall Qt fired neither. A test now fails when two enabled commands share a key.
- Fixed: closing the main window could write into freed memory through its focus-change handler; glibc aborted test runs with a second window.
- Test runs also stop the portal services and Dolphin daemon they start.
- `scripts/capture-wayland.sh` screenshots the wall on a headless nested KWin, so native Wayland rendering can be checked without touching the desktop.
- Verified: 67 wall checks and 8 MPRIS checks passed on Xvfb; the shortcut list over two playing videos on native Wayland: [screenshot](docs/ux-review/2026-11-25/wayland-shortcut-list.png). Not tried on the real desktop with real input.

## 2026-10-09 — visible pane controls, shuffle, edge-to-edge fullscreen

- Every pane now shows Loop, Repeat and Shuffle as three toggle buttons beside its timeline, with previous/next, a maximize button and a menu button for what used to be right-click only. Tooltips name the keys.
- Added shuffle per pane: each video once per round, the playing video kept, new videos joining the rest of the round, a fresh order when Repeat wraps. It survives Undo and session recovery and is exposed to desktop media controls.
- A focused pane takes plain keys: Space, arrows, L, R, S, N, P, Q, M, F. `Ctrl+Alt+S` shuffles the chosen audio pane.
- The playlist window reorders by drag, arrow buttons or Alt+Up/Down, accepts videos dropped from the browser at a position, and removes with Delete. Its repeat drop-down became the same three toggles.
- Panes sit edge to edge; the notice row merged into the header. Fullscreen (header button or F11) hides the browser, and the header and pane controls leave after a few seconds without pointer movement. Escape leaves fullscreen, then a maximized pane. Double-click maximizes a pane.
- Add selected gained a drop-down for creating a playlist pane or appending to the chosen pane.
- Play on one pane of a paused wall starts that pane instead of only changing what Resume will do.
- Wall icons are tinted with the palette's text colour; they were near-invisible with a dark widget theme over a light icon theme.
- Fixed: Delete pressed in a playlist window or on a pane could reach the browser's delete-file command, because tool windows share their parent's shortcuts.
- Escape no longer drops out of the wall on one press: the first shows "Press Esc again to return to browsing" for three seconds.
- Videos added as their own pane loop by default, with a switch in the wall's More menu. Queueing behind a looping video turns the loop into Repeat so the queue is reached.
- Fixed a freeze of many seconds when entering a folder of large videos sorted by date: sorting asked Exiv2 for an EXIF date in every video, on the main thread. Videos now use their file date directly. `scripts/measure-navigation.sh` and `GHAWREN_STALL_LOG=80` report such stalls with a stack.
- Verified: 46 wall checks, 8 MPRIS checks and 9 selected native Wayland checks passed (including setup/cleanup). [Screenshots](docs/ux-review/2026-10-09/).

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
