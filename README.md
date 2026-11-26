# Ghawren View

A native Gwenview fork with a persistent video wall beside its folder browser.
Based on KDE Gwenview 25.12.3, upstream commit `8ba679805fc516ccfb3363db83e973092e632fdd`.

## Try it

The local build is ready to run:

```sh
./run.sh ~/Pictures
```

Open videos directly into the wall:

```sh
./run.sh /path/to/first.mp4 /path/to/second.webm
```

- Browse folders on the left while up to six video panes play on the right.
- The wall's controls share one row with the window's toolbar: the mode buttons, then **Add selected ▾**, **Pause all**, **Mute wall**, the volume, the status line, **Undo**, **Fullscreen**, **More ⋮** and the menu. They carry labels while the row has room beside a readable status line; in a narrower window they become icons with tooltips, **Add selected** last, so the status line keeps its room. The width alone decides, so resizing never makes them flicker. The previous / next file arrows move to the browser's path bar meanwhile; Browse and View keep their toolbar as it was. Hiding the toolbar, or removing **Video Wall Controls** from it in Configure Toolbars, puts the controls back in a row above the panes.
- Select videos and click **Add selected**, press **Ctrl+Enter**, or double-click a video to create separate panes.
- Drag a selection into empty wall space to create **one playlist pane**. Drop onto an existing pane to **append** without interrupting it, even when all six panes are occupied.
- **Add selected ▾** in the wall's controls also offers **New playlist from selected videos** and **Append selected videos to chosen pane**.
- **Split a folder's videos across panes**: right-click a folder in the browser or the folder tree, or use **Split ▾** next to the video count at the bottom of the browser (also under **Add selected ▾**) for the folder you are in; the button appears once the folder holds two videos. Choose 2 to 6 panes. The folder's own videos (not its subfolders, images or other files) are dealt in browser order into consecutive runs of near-equal length, one playlist per pane, so a numbered series stays in order within each pane. Split panes start with **Repeat** on, so none goes dark before the others. If the new panes fit beside the open ones they are added; otherwise the entry says **replaces wall** and **Undo** brings the previous wall back. From Browse, splitting switches to the wall.
- Every pane carries its own transport bar: previous / play / next, timeline, and three toggles — **Loop** this video, **Repeat** the playlist, **Shuffle** the playlist. Loop and Repeat exclude each other; Shuffle combines with either, plays each video once per round and keeps the video that is playing. New playlists play through once by default. A video added as its own pane starts with **Loop** on; switch that off under **More ⋮ → Loop videos added as their own pane**. Queueing more videos behind a looping one turns the loop into **Repeat**.
- The **playlist button** (list icon, `1/N` once a pane has several videos) opens a resizable, searchable playlist window with the same toggles. **Drag rows to reorder**, or use the arrow buttons / **Alt+Up** / **Alt+Down**; **drop videos from the browser** at the position you want; **Delete** removes the selection. Track selection and navigation preserve paused state; a failed track stays visible for Retry or Next.
- Single-click selects queue entries; double-click, Enter or **Switch to selected** changes tracks. **Show current** clears the filter and reveals the current entry. The playlist stays open across track changes; **Ctrl+F** focuses its search and **Escape** closes it.
- Playlist order, current track, repeat mode, shuffle and position survive Undo and paused session recovery. Browser badges include queued videos, not just the current track.
- Playback, seek position, loop/repeat/shuffle, speed, and Fit/Fill are per pane. The pane's **⋮** button opens the same menu as a right-click: speed, fill, move, replace, show in browser.
- **Pick a pane** with one key: **1** … **6** give that pane the keyboard and the sound at once; **Tab** / **Shift+Tab** (or **PgDown** / **PgUp**) step to the next / previous pane, wrapping around. They work wherever focus is on the wall, in fullscreen too, without bringing hidden controls back; the picked pane shows by its highlighted border. A maximized pane switches to the one you pick. **B** goes to the browser, and **Tab** in its file list comes back to the picked pane.
- Click the **speaker** button or left-click a video's surface to choose its sound. Other panes stay muted; the wall can also be muted or have its volume changed.
- Panes sit edge to edge, separated only by their 2-pixel borders. **Fullscreen** (the controls' button, **F11**, or `--wall -f` on the command line) hides the browser and the toolbar and gives the screen to the wall; the wall's controls move to the top of the wall and, with the pane controls, appear while the mouse moves and leave after a few seconds. Keys act without bringing them back; only moving the mouse, clicking or scrolling does, and **Ctrl+Tab** shows them so keyboard focus can move onto a control. **Escape** returns. **More ⋮ → Hide pane controls until the mouse moves** applies the same behaviour to the windowed wall.
- **Double-click** a video, press **F**, or use the pane's maximize button to show that pane alone; repeat or press **Escape** for the grid.
- Press **?** (or **More ⋮ → Show keyboard shortcuts**) to keep a list of the wall's keys in its bottom-right corner. It lists the current keys, including ones changed in Configure Keyboard Shortcuts, stays up in fullscreen while the other controls hide, and is remembered across restarts. Keys and clicks still go to the panes beneath it; press **?** again to hide it.
- The same file can be added more than once and played at different positions.
- **Pause all** and **Resume wall** preserve individual pause intent. Pressing play on one pane of a paused wall starts just that pane. Closing, clearing, or replacing panes offers single-level **Undo** and releases removed players immediately. Each new removal/replacement replaces the previous Undo snapshot.
- Browsing another directory keeps playback. Leaving wall mode pauses it; returning offers explicit **Resume wall**. **Escape** leaves the wall only when pressed twice within three seconds; the first press shows the hint in the status line.
- **Videos only** keeps folders available, and **Find filename** focuses Gwenview's existing name filter. Browser membership badges show pane numbers.
- **Focus view** maximizes the chosen pane and goes fullscreen in one step. It restores the previous browser, layout, and fullscreen state when exited.
- Desktop media keys/MPRIS control the chosen sound source; they do not advance the slideshow while in wall mode.
- **View** opens images with Gwenview's normal viewing and editing tools. **Ctrl+Shift+W** returns to the wall.

The wall uses Qt Multimedia and Gwenview's playback backend. On restart, the last wall can be restored explicitly in a paused state. Live-stream URL entry and named walls are not part of this interface.

The executable is `build/bin/ghawren-view`. It uses its own `ghawren-viewrc` settings and runs alongside the installed Gwenview.

Add **Ghawren View** to KDE's app launcher:

```sh
./scripts/install-launcher.sh
```

The user-local launcher calls this checkout's `run.sh`, so it always opens the latest binary in `build/bin/ghawren-view` in wall mode. Rebuilding needs no launcher update. Run the installer again if you move the checkout. With no arguments it opens the last valid folder, falling back to Pictures (or Home if Pictures is unavailable). Explicit file and folder arguments take precedence.

## Wall shortcuts

These plain keys pick a pane. They act wherever keyboard focus is on the wall (a pane, its controls, the wall's controls in the toolbar row or the background) and are fixed, like the pane keys below:

| Key | Action |
| --- | --- |
| `1` … `6` | Pick that pane: it gets the keyboard and the sound |
| `Tab` / `PgDown` | Pick the next pane, wrapping around |
| `Shift+Tab` / `PgUp` | Pick the previous pane, wrapping around |
| `B` | Go to the browser's file list, showing a hidden browser; `Tab` there comes back to the picked pane |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Show the controls and move keyboard focus onto them |

A digit for an empty slot changes nothing and says so in the status line. On a control (a slider, a button) `Tab` and `Shift+Tab` move on through the controls only, `PgUp` and `PgDown` still page the sliders, and a digit goes back to a pane. Text fields — the browser's name filter, the playlist window's search — type digits and letters as text, and the browser's file list keeps them for its type-ahead search.

Configure these commands in the app’s **Settings → Configure Keyboard Shortcuts** dialog. New wall controls are active in wall mode; Add selected also works from Browse.

| Shortcut | Action |
| --- | --- |
| `Alt+1` … `Alt+6` | Choose the numbered pane as the sound source only; keyboard focus stays, also in the browser |
| `Ctrl+F` | Find a filename in the browser |
| `Ctrl+Alt+B` | Hide or show the browser |
| `Ctrl+Alt+P` | Pause or resume the wall |
| `Ctrl+Alt+M` | Mute or unmute the wall |
| `Ctrl+Alt+Z` | Undo the latest wall change |
| `Ctrl+Alt+E` | Enlarge the selected pane or restore the grid |
| `Ctrl+Alt+Return` | Enter or exit Focus view |
| `Ctrl+Alt+N` | Pick the next pane, like `Tab`; from the browser, back to the picked pane |
| `Ctrl+Alt+F` | Focus the browser, like `B` |
| `Ctrl+Shift+Return` | Add selected videos and advance to the next video |
| `Ctrl+Return` | Add selected videos as separate panes |
| `Ctrl+Shift+L` | Create one playlist from selected videos, in browser order |
| `Ctrl+Alt+L` | Append selected videos to the chosen audio pane |
| (none; assign one) | Open the pane-count menu to split the current folder's videos |
| `Ctrl+Alt+Space` | Play or pause the chosen audio pane |
| `Ctrl+Alt+Left` / `Ctrl+Alt+Right` | Previous / next track in the chosen audio pane |
| `Ctrl+Alt+R` | Cycle Don’t loop → Loop current video → Repeat playlist |
| `Ctrl+Alt+S` | Shuffle the chosen audio pane’s playlist on or off |
| `F11` | Fullscreen wall with auto-hiding controls |
| `Ctrl+Alt+Q` | Open the chosen audio pane’s playlist |
| `?` | Show or hide the keyboard shortcut list on the wall (a text field still types `?`) |

Click a video, or pick its pane with `1` … `6` or `Tab`, to give that pane the keyboard. These plain keys then act on it alone and are fixed:

| Key | Action on the focused pane |
| --- | --- |
| `Space` / `K` | Play or pause |
| `Left` / `Right` | Seek 5 seconds |
| `Home` | Back to the start |
| `L` | Loop this video |
| `R` | Repeat the playlist |
| `S` | Shuffle the playlist |
| `N` / `P` | Next / previous video |
| `Q` | Open the playlist |
| `M` | Listen to this pane |
| `F` / `Enter` / double-click | Maximize the pane, or return to the grid |
| `Escape` | Leave fullscreen, then leave a maximized pane; twice to return to Browse |

The button tooltips name the same keys. The chord commands above target the chosen **audio source**, independent of keyboard focus; picking a pane makes it the source, and `Alt+1` … `Alt+6` change only the source. Desktop media Next/Previous and repeat controls use that same pane. Queue buttons and menus act on their own pane without changing the sound source.

The wall's pane borders paint with opaque theme colours, avoiding reliance on translucent parent painting around Qt's native video surfaces. Each pane's video is a native child window (Qt's `QVideoWidget` embeds a `QVideoWindow`), so the shortcut list is an opaque native window of its own, recreated above any video window that appears after it; a plain widget would stay hidden behind playing video. Wall icons are drawn in the palette's text colour, so they stay legible when the icon theme and the widget theme disagree about light and dark. The rest of the interface continues to use the desktop's widget style.

`Delete` typed on a pane or in a playlist window never reaches the browser's file-deletion command.

## Build locally

```sh
./scripts/build-local.sh
```

The helper uses the installed Qt/KDE runtime libraries. On this Ubuntu checkout it downloads missing development packages into the ignored `build-deps/` directory, without installing packages or requiring root. CMake needs the regular Gwenview development dependencies; see [the upstream README](README.upstream.md).

The local build disables optional image annotations and the Baloo metadata backend because their development packages are absent. Those options can be enabled with the corresponding dependencies installed.

## Verification

```sh
./scripts/test-video-wall.sh
```

Run the separate MPRIS integration target when QtDBus is available:

```sh
./scripts/test-wall-mpris.sh
```

The Qt integration tests generate real media with FFmpeg and check decoded frames, simultaneous independent playback, pause intent, seek input, audio routing and mute, filter/navigation behavior, retry, Undo and session recovery, temporary layout changes, the fullscreen wall's idle-hidden controls, keys that act without revealing them, picking panes by digit, Tab and the paging keys (wrap-around, empty slots, the maximized pane, controls and text fields keeping their keys, the browser jump), Escape handling, the shortcut list (toggling by `?` on US and German layouts, live shortcuts, a screen grab over playing video, focus and pointer passing through, `?` still typed in text fields, its place in the wall's corner), the controls in the toolbar row (one row, the panes' gained height, the path bar's previous / next, Browse and View toolbars unchanged, labels by width alone with the status line never cut while a label can go, back above the panes in fullscreen or with the toolbar hidden, a toolbar rebuild), and that no two enabled commands share a key. A painting regression checks opaque backgrounds and selected-pane borders using a translucent palette during playback and hover. Folder splitting checks chunk sizes and order, disabled counts, adding beside and replacing the wall with Undo, the context menus, Browse, and a 240-video folder. Playlist checks cover real track endings in all repeat modes, shuffle rounds, reordering and insertion, duplicate entries, grouped drops and full-wall append, paused navigation, shortcuts, Undo and recovery. The MPRIS suite checks remote playback, playlist navigation/repeat, stale track IDs, seek, metadata, volume and service lifecycle. Test audio volume is zero.

The video-wall script runs in an isolated Xvfb display and D-Bus session with its own settings. The rendered window screenshot is saved to `build/acceptance/video-wall.png`, with the split menus and their result in `build/acceptance/split-folder-*.png`; logs are in `build/video-wall-tests.txt` and `build/video-wall-tests-runtime.log`.

Reproduce rendered UI states with synthetic media:

```sh
./scripts/capture-video-wall.sh
```

The capture helper uses isolated settings and writes nineteen screenshots plus its validation log to `build/acceptance/ux`. `QT_STYLE_OVERRIDE` and `QT_SCALE_FACTOR` can select a style and scaling; copy any custom theme configuration into `build/capture-state/config` first. The checked-in [implementation screenshots](docs/ux-review/2026-10-08/implementation-screenshots/) use Layan/Kvantum at 125%.

See the wall on native Wayland without opening anything on the desktop:

```sh
./scripts/capture-wayland.sh --shortcut-help
```

It runs the app with two synthetic videos on a headless nested KWin, with its own D-Bus session and settings, and saves a Spectacle screenshot to `build/acceptance/wayland/wall.png` (or the path given). `--shortcut-help` starts with the shortcut list shown; `--screen 2400x1100` and `--window 760x700` size the virtual screen and the window (to see the controls with and without labels), `--settle 2` shoots sooner, and app arguments follow `--` (`-- -f` for fullscreen, where the controls show only in the first seconds); `--desktop-look` copies the desktop's `kdeglobals` and Kvantum settings into the isolated settings (global-theme defaults already come through `XDG_CONFIG_DIRS`), and `QT_SCALE_FACTOR=1.25` approximates a 125% desktop. It is a separate compositor, not the running session: KWin settings, compositor-side fractional scaling and Kvantum's timing-dependent translucency can differ. KDE's look is a cascade with several traps; `~/Projects/lol-kde/docs/kde-notes.md` records them. Native video surfaces stack differently on Wayland than on Xvfb, so this is the check for anything drawn over the videos.

Find out where the window stops responding:

```sh
./scripts/measure-navigation.sh ~/Videos/some-folder ~/Videos
```

It visits the folders in order on the current desktop, with your settings and an empty thumbnail cache, and prints each stall. Set `GHAWREN_STALL_STACKS=/tmp/stacks.log` to keep the main thread's stack for every stall. The app itself does the same when started with `GHAWREN_STALL_LOG=80` (threshold in milliseconds).

The original Gwenview documentation and license notices are retained. This fork remains GPL-2.0-or-later.

## UX improvement backlog

The [2026-10-08 UX review](docs/ux-review/2026-10-08/README.md) contains the prioritized [52-item backlog](docs/ux-review/2026-10-08/UX_BACKLOG.md), screenshot evidence, and three critique rounds. The [implementation status](docs/ux-review/2026-10-08/IMPLEMENTATION_STATUS.md) records delivered behavior and open acceptance work; it does not treat all 52 candidates as fully accepted.
