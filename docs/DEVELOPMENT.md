# Developing Ghawren View

Read this before building, testing or capturing screenshots; update it in the same commit as the scripts it describes.
What the app does for its users is in the [README](../README.md) and, in detail, in [USING.md](USING.md).

## Build

```sh
./scripts/build-local.sh
```

The helper uses the installed Qt/KDE runtime libraries. On Ubuntu/Kubuntu it downloads missing development packages into the ignored `build-deps/` directory, without installing packages or requiring root. CMake needs the regular Gwenview development dependencies; see [the upstream README](../README.upstream.md).

The local build disables optional image annotations and the Baloo metadata backend because their development packages are absent. Those options can be enabled with the corresponding dependencies installed.

Sort mode's Duplicates runs czkawka's command line program. `scripts/fetch-czkawka.sh`, called by the build, downloads the pinned release from GitHub into `build-deps/czkawka/`, checks it against the SHA-256 written in the script, and links it as `build/bin/czkawka_cli`. The app takes the one beside itself, then one on `PATH`. To update, change the version and checksums there and run the Sort mode suite, which parses real results.

The executable is `build/bin/ghawren-view`. It uses its own `ghawren-viewrc` settings and runs alongside an installed Gwenview.

## Tests

```sh
./scripts/test-video-wall.sh
./scripts/test-wall-mpris.sh      # needs QtDBus
./scripts/test-sort-mode.sh
```

The Qt integration tests generate real media with FFmpeg and check decoded frames, simultaneous independent playback, pause intent, seek input, audio routing and mute, filter/navigation behavior, retry, Undo and session recovery, temporary layout changes, the fullscreen wall's idle-hidden controls, keys that act without revealing them, picking panes by digit, Tab and the paging keys (wrap-around, empty slots, the maximized pane, controls and text fields keeping their keys, the browser jump), Escape handling, the shortcut list (toggling by `?` on US and German layouts, live shortcuts, a screen grab over playing video, focus and pointer passing through, `?` still typed in text fields, its place in the wall's corner), the controls in the toolbar row (one row, the panes' gained height, the path bar's previous / next, Browse and View toolbars unchanged, labels by width alone with the status line never cut while a label can go, back above the panes in fullscreen or with the toolbar hidden, a toolbar rebuild), and that no two enabled commands share a key. A painting regression checks opaque backgrounds and selected-pane borders using a translucent palette during playback and hover. Folder splitting checks chunk sizes and order, disabled counts, adding beside and replacing the wall with Undo, the context menus, Browse, and a 240-video folder. Playlist checks cover real track endings in all repeat modes, shuffle rounds, reordering and insertion, duplicate entries, grouped drops and full-wall append, paused navigation, shortcuts, Undo and recovery. Moving videos between panes is checked by key, menu, playlist window and dragged rows, with the pane that loses its last video closing; folders as playlists, several folders split together or a pane each, the strip for a new pane, and `Ctrl+A` counting each file once have cases of their own. One case drags with real mouse events through Qt's drag and drop (a row within its list, onto another pane, onto the strip, the last row away, browser videos onto a pane and the strip): it found a crash the sent-event cases could not. A second one closes the playlist window, then the pane, in the middle of such a drag. Further cases cover Undo of a move in every shape (rows apart, a new pane, an emptied pane, a playlist changed since, shuffle, a video chosen since, a full wall), the main window closed and the wall replaced in the middle of a row drag, the selection staying with its videos, stale rows, repeat and shuffle when the last video leaves, the move keys from a button, dropped files never being moved, slow and unreadable folders, add-and-advance, the strip's wording, a full wall, the keys in the move menus and Split for selected folders. The expected order of the numbered series follows the locale as the browser does, so the suite also passes under `LC_ALL=C.UTF-8`. The MPRIS suite checks remote playback, playlist navigation/repeat, stale track IDs, seek, metadata, volume and service lifecycle. Test audio volume is zero.

The Sort mode suite works on real files in a fresh folder per case: clicking and arrow keys play the file they rest on (and pass over the ones in between), the sound follows the pane, moving and copying by `Alt` / `Ctrl+Alt` and a digit with the next file playing, Undo and Redo selecting what came back, trash and its Undo, rename in place resuming the video and refusing a taken name, a folder kept out of itself, KIO's conflict question with Skip, a pane and the wall following moved files, a Shift drop, a new folder, held keys not repeating moves or trash, the last file's removal never selecting a folder, F2 on the selected entry, list keys ahead of the window's shortcuts, Escape twice, players stopped outside the mode, remembered panes, and no shared keys. It also checks that two panes listing one folder show each file once. The duplicates cases run the real czkawka on identical, re-encoded and resized files: which copies are ticked, side-by-side playback, trash and Undo, a group never losing its last file (also while a copy is still on its way to the trash), changed files left alone, links and nested folders seen once, and stopping. With `GHAWREN_SORT_NO_TRASH` naming a writable folder on a disk without a trash, it also deletes a copy there after KDE's question; without it that case is skipped. With `GHAWREN_TEST_SCREENSHOTS` set (the script sets it) it saves `build/acceptance/sort-mode.png`, `sort-mode-menu.png` and `duplicates.png`; results are in `build/sort-mode-tests.txt`.

Moves between disks take long enough to see what happens meanwhile:

```sh
./scripts/test-sort-disks.sh "/run/media/$USER/First Disk" "/run/media/$USER/Second Disk" [MEGABYTES]
```

It writes a playable video padded to 4 GB (or MEGABYTES) into a temporary folder on the first disk, plays it on the wall and in a pane, and moves it to the second: the next file plays at once, the moving file is greyed out and cannot be picked, played, moved, renamed or trashed, the folder it goes to cannot be moved or trashed, Undo waits with a notice; afterwards the wall's video plays on from its new place, Undo moves it back, Stop halfway leaves it whole with nothing behind at the other end, and a trashed file there comes back. It removes what it made; results are in `build/sort-disk-tests.txt`.

All these scripts run in an isolated Xvfb display and D-Bus session with their own settings and temporary directory under `build/`. The rendered window screenshot is saved to `build/acceptance/video-wall.png`, with the split menus and their result in `build/acceptance/split-folder-*.png`; logs are in `build/video-wall-tests.txt` and `build/video-wall-tests-runtime.log`. Do not pipe a running test script through `grep`: D-Bus-activated daemons inherit the pipe and keep it open; read the result files afterwards.

## Screenshots

Rendered UI states with synthetic media, under Xvfb:

```sh
./scripts/capture-video-wall.sh
```

It uses isolated settings and writes nineteen screenshots plus its validation log to `build/acceptance/ux`. `QT_STYLE_OVERRIDE` and `QT_SCALE_FACTOR` select a style and scaling; copy any custom theme configuration into `build/capture-state/config` first.

The wall on native Wayland, without opening anything on the desktop:

```sh
./scripts/capture-wayland.sh --shortcut-help
```

It runs the app on a headless nested KWin with its own D-Bus session and settings and saves a Spectacle screenshot to `build/acceptance/wayland/wall.png` (or the path given). Options:

- `--media DIR` opens every video in DIR as its own pane instead of two synthetic clips.
- `--shortcut-help` starts with the shortcut list shown.
- `--screen WxH`, `--window WxH` size the virtual screen and the window; `--settle N` waits N seconds before the shot.
- `--desktop-look` copies the desktop's `kdeglobals` and Kvantum settings into the isolated settings (global-theme defaults already come through `XDG_CONFIG_DIRS`).
- `--kwin-scale 1.25` scales on the compositor side, as a fractionally scaled desktop does; `QT_SCALE_FACTOR=1.25` scales inside the app instead. The shortcut list's native window is clipped under `QT_SCALE_FACTOR` but not under compositor scaling.
- App arguments follow `--`, for example `-- -f` for fullscreen.

It is a separate compositor, not the running session: KWin settings and Kvantum's timing-dependent translucency can differ. Native video surfaces stack differently on Wayland than on Xvfb, so this is the check for anything drawn over the videos.

Sort mode, with real clips and without touching them:

```sh
QT_SCALE_FACTOR=1.2 ./scripts/capture-sort.sh --desktop-look --media DIR [output.png]
```

It copies the videos of DIR into `Inbox` and `Keep` under the `Videos` of a home folder of its own, opens them beside an empty `Maybe` on Xvfb, moves one file there by key, lets a file play in every pane and saves the window to `build/acceptance/sort-capture.png` (or the path given). `--move`, `--play-inbox` and `--play-keep` name the files, `--seek` the second shown. The path bars show that home, never the real one; the copies are removed afterwards. `tests/manual/sortmodecapture.cpp` does the clicking.

The README's screenshots in `docs/screenshots/` were made this way with the author's music-visualizer clips and the desktop's look: the three of the wall with `capture-wayland.sh`, `sort.webp` with `capture-sort.sh`.

## Responsiveness

```sh
./scripts/measure-navigation.sh ~/Videos/some-folder ~/Videos
```

It visits the folders in order on the current desktop, with your settings and an empty thumbnail cache, and prints each stall. Set `GHAWREN_STALL_STACKS=/tmp/stacks.log` to keep the main thread's stack for every stall. The app itself does the same when started with `GHAWREN_STALL_LOG=80` (threshold in milliseconds).

## Implementation notes

- The wall's pane borders paint with opaque theme colours, avoiding reliance on translucent parent painting around Qt's native video surfaces.
- Each pane's video is a native child window (Qt's `QVideoWidget` embeds a `QVideoWindow`), so the shortcut list is an opaque native window of its own, recreated above any video window that appears after it; a plain widget would stay hidden behind playing video.
- Wall icons are drawn in the palette's text colour, so they stay legible when the icon theme and the widget theme disagree about light and dark. The rest of the interface uses the desktop's widget style.
- `Delete` typed on a pane or in a playlist window never reaches the browser's file-deletion command.
- `QListView::selectAll()` selects every column of the model, and KDirModel has seven: `Ctrl+A` in the browser made each file count seven times in the selection, in drags and on the wall. `ThumbnailView::selectAll()` selects the name column only, and what reads the selection takes one index per file.
- What can be dropped on the wall is decided in one place, `WallDrag` (`app/videopane.*`). Rows of a playlist travel as `application/x-ghawren-wall-entries` (pane, rows, and the urls as a check), deliberately without `text/uri-list`. A drag that the widget under it refuses climbs to `VideoWallPage`, which is why it checks where such rows are dropped.
- A pane emptied by a move is deleted by `VideoPane::retire()`, not by `deleteLater()` alone: inside a drop, `deleteLater()` is honoured by the drag's own event loop, before the `startDrag()` of the playlist list the drag began in has returned.
- Every structural change of a playlist raises `VideoPane::playlistRevision()` and records where each row went. A drag, an open menu and a queued key carry the revision they saw; a move for an older one is refused, since comparing urls cannot tell two entries of the same video apart. The playlist window uses the same record to keep its selection on the videos rather than on row numbers.
- Panes leave through `VideoWallPage::discard()`, which waits for a row drag out of the pane's playlist window to return; the window itself defers its close the same way (`PlaylistDialog::deferClose`), and so does the main window (`MainWindow::queryClose` through `VideoWallPage::afterRowDrag`): it deletes itself on close, the playlist windows with it. What waits for the drag is chained onto `PlaylistList::afterDrag`, never put in its place.
- A move between panes is its own kind of Undo step (`MoveUndo`): it puts rows back and takes them out again rather than restoring snapshots, so the panes keep playing. It stands while both playlists have the revisions the move left. The playing video is resumed, and the shuffled round put back, only while the source is still on the video that followed it.
- `VideoPane::applyRestore()` asks for play once more after the player's notifications have returned: a pause requested while the video was loading is carried out by Qt's FFmpeg backend after `mediaStatusChanged`, and stopped what had just been started.
- `KCoreDirLister` hands out a folder that failed to list once as an empty one from then on, without an error; `FolderVideoLister` therefore also asks up front whether the folder can be read.
- The strip for a new pane has its own room above the grid, since nothing can be drawn over the videos' native windows. The wall's application-wide event filter shows it on the first `DragEnter` over the wall page, browser included, that carries videos, and hides it shortly after a `DragLeave` or a `Drop`. Rows dragged about inside a playlist window do not show it, nor does anything while a pane is maximized.
- The wall's controls share the main toolbar row through a `wall_header` toolbar entry; fullscreen, a hidden toolbar or a removed entry put them back above the panes.
- Sort mode (`app/sort*.cpp`) has its own `KDirModel` per pane and does every file operation through `SortOperations`, which records it with KIO's `FileUndoManager`, marks moving files busy and tells the players, the panes and the wall what moved. Gwenview's own file, image and navigation commands act on the hidden browser's selection, so they are switched off as a group while Sort mode shows.
- Renames are `KIO::moveAs`, not `KIO::rename`: KIO 6.24 records a plain rename job without its steps, and its Undo then does nothing.
- Duplicates (`app/duplicatefinder.*`, `app/duplicatesview.*`) runs `czkawka_cli` three times (identical, videos, pictures), reads its JSON and joins groups that share a file. It never passes a delete option: files leave only through `SortOperations`. czkawka prints progress only to a terminal, so its stderr is a pseudo-terminal. Its cache is `czkawka/` in the app's cache folder.
- The likeness settings were measured with czkawka 12.0.2. Pictures use the Lanczos3 filter at difference 10: of 37 wallpapers with three smaller versions each, 33 sets came out complete, against 3 with czkawka's default filter, neither mixing pictures. Videos use tolerance 10: 12 of 12 re-encoded, halved clips found among 198 real ones and nothing else. Higher values start grouping the originals with each other: 6 groups at 12 (the loose setting), 33 at 15. Nobody has watched those to say how alike they are.
- KIO 6.24 keeps no trash on a share that systemd mounts on first use (`x-systemd.automount`): its mount lookup finds the autofs entry at the same path and takes the share for a pseudo file system. The same share mounted directly works. `SortOperations::hasTrash` goes through the same lookup beforehand.
- KIO 6.24 can list a folder twice into one model when another lister in the process lists it at the same moment, and a moved file can leave its twin behind. Sort panes show only the entry the model finds by its url; the suite fails without that.

## History

The [2026-10-08 UX review](ux-review/2026-10-08/README.md) contains the prioritized [52-item backlog](ux-review/2026-10-08/UX_BACKLOG.md), screenshot evidence, and three critique rounds. The [implementation status](ux-review/2026-10-08/IMPLEMENTATION_STATUS.md) records delivered behavior and open acceptance work. Release notes are in the [changelog](../CHANGELOG.md).
