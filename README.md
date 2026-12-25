<div align="center">

<img src="app/ghawren-view.svg" width="96" alt="Ghawren View icon">

# Ghawren View

**Up to six videos side by side, right next to your folders.**

A fork of KDE's Gwenview image viewer with a video wall built in: browse on the left,<br>
watch, mix and queue on the right, and keep everything playing while you look around.<br>
A Sort mode puts folders side by side, each with its own player, for clearing out and filing clips.

<img src="docs/screenshots/wall.webp" alt="Six music visualizers playing side by side next to the folder browser">

</div>

---

## Why

Gwenview is a lovely way to browse a folder of media, but it plays one video at a time. Ghawren View keeps Gwenview's browser and viewer and adds a wall of independent players beside them: drop in a handful of clips, or split a whole folder across the wall, and watch them all at once. Each pane has its own playlist, its own position and its own loop; one of them has the sound.

## Highlights

- 🎞️ **Up to six panes**, edge to edge, each playing on its own. Browsing other folders keeps them playing.
- 📂 **Split a folder across the wall.** Right-click a folder and pick 2–6 panes: its videos are dealt out in order, one playlist per pane, all on repeat. Several folders at once split together, or play in a pane each.
- 🎶 **A playlist in every pane.** Drag several videos onto empty space for a new playlist, onto a pane to queue them. Loop, repeat and shuffle per pane; a searchable playlist window for long queues. Videos move from one pane's playlist to another's by dragging or with one key.
- 🔈 **One pane has the sound.** Click a video or press its number to listen to it; the others stay muted.
- ⌨️ **Keys for one hand.** `1`–`6` pick a pane, `Tab` steps through them, `Space` plays or pauses. Press `?` for a list of every key, on top of the videos.
- 🖥️ **Fullscreen that gets out of the way.** The controls appear while the mouse moves and leave after a few seconds. Keys never bring them back.
- ↩️ **Undo** for closing, clearing and replacing panes and for moving videos between them, and a paused wall waiting for you after a restart.
- 🎛️ **Desktop media keys** and MPRIS control the pane you are listening to.
- 🗂️ **Sort mode** for cleaning up: two to four folders side by side, each with a player. Click a clip and it plays; `Alt+2` moves it to the second folder and the next clip starts. Every move, rename and trash can be undone.
- 👯 **Duplicates**: finds the pictures and videos you have twice, also in another size, quality or format, and plays the copies side by side so you can keep the right one.

<table>
<tr>
<td width="50%"><img src="docs/screenshots/fullscreen.webp" alt="Four videos filling the screen with no controls visible"></td>
<td width="50%"><img src="docs/screenshots/shortcut-list.webp" alt="The keyboard shortcut list shown over playing videos"></td>
</tr>
<tr>
<td align="center"><sub>Fullscreen: just the videos.</sub></td>
<td align="center"><sub>Press <code>?</code> for the keys you forgot.</sub></td>
</tr>
</table>

## Getting started

Ghawren View is a Linux desktop app for KDE Plasma 6. It needs Qt 6 with Qt Multimedia (FFmpeg backend), KDE Frameworks 6 and the usual Gwenview build dependencies ([upstream README](README.upstream.md)).

```sh
git clone <this repository> ghawren-view
cd ghawren-view
./scripts/build-local.sh          # builds into build/, no root needed on Kubuntu
./run.sh ~/Videos                 # opens the folder with the wall
./run.sh first.mp4 second.webm    # or put videos straight onto the wall
./run.sh --sort ~/Videos/Inbox ~/Videos/Keep   # or sort between folders
```

Add it to the app launcher with `./scripts/install-launcher.sh`. The launcher always starts the latest build of this checkout in wall mode and opens the last folder you used; its **Sort Folders** entry opens Sort mode as you left it. Ghawren View keeps its own settings and runs alongside an installed Gwenview.

## Using the wall

**Adding videos.** Select videos in the browser and press **Add selected** (`Ctrl+Enter`) or double-click one: each becomes its own pane. Drag a selection into empty wall space to make one playlist pane, or onto a pane to queue behind what is playing. When panes fill the whole wall, a strip appears above them for as long as you drag: drop there for a new pane. It says so when a drop puts several videos into that one pane, where **Add selected** would give each its own. A wall of six panes has no room for another: the status line then points to dropping onto a pane. **Add selected ▾** also offers *New playlist from selected videos* and *Append selected videos to chosen pane*. The same file can play in several panes at once.

**Folders.** A folder stands for the videos directly inside it, in the browser's order. **Add selected** gives each selected folder one pane that plays them on repeat; a folder dragged onto a pane, or chosen for a new playlist, adds its videos there.

**Splitting a folder.** Right-click a folder in the browser or the folder tree, or use **Split ▾** beside the video count at the bottom of the browser, and choose 2 to 6 panes. Only the folder's own videos count, in browser order, dealt into consecutive runs of near-equal length so a numbered series stays in order within each pane. Split panes start on repeat. If they don't fit beside the open panes, the split replaces the wall and **Undo** brings it back. With several folders selected, and nothing else, **Split ▾** reads *Split 3 folders*: it and the right-click menu offer *One pane per folder*, or all their videos as one run dealt across 2 to 6 panes.

**Moving videos between panes.** `Ctrl+Alt+1` … `Ctrl+Alt+6` send the video playing in the pane you listen to to that pane's playlist, and its own pane goes on with the next one. One past the last pane (`Ctrl+Alt+3` with two panes) opens a new pane for it. The pane's **⋮** menu has the same under *Move this video to*. In a playlist window, select videos and drag them onto another pane, into another pane's playlist window or onto the new-pane strip; or press `Alt+1` … `Alt+6`, as in Sort mode; or use **Move to pane**. The menus show these keys beside each pane. A pane whose last video moved away closes. These keys act once per press, never by holding them down.

**Undo** (`Ctrl+Alt+Z`) takes the last move back: the videos return to the rows they had, the one that was playing plays on from where it was (unless you have put on another since), a pane the move closed opens again and a pane it opened closes. On a full wall there is no room to reopen a closed pane; Undo says so. It is there until one of the two playlists changes.

**Each pane** has previous / play / next, a timeline, and three toggles: **Loop** this video, **Repeat** the playlist, **Shuffle**. Its **⋮** menu (or a right-click) has speed, Fit/Fill, move, replace and *show in browser*. The playlist button (`1/N`) opens a resizable, searchable window where rows can be dragged to reorder, videos dropped in at a position, and entries removed with `Delete`.

**Picking a pane.** `1`–`6` give that pane the keyboard and the sound; `Tab` / `Shift+Tab` (or `PgDown` / `PgUp`) step to the next or previous one. `B` jumps to the browser, `Tab` there comes back. Double-click a video or press `F` to show it alone.

**Fullscreen.** `F11` or the **Fullscreen** button hides the browser and toolbar and gives the screen to the wall. Controls show while the mouse moves; `Escape` returns. **Focus view** (`Ctrl+Alt+Return`) maximizes the chosen pane and goes fullscreen in one step.

**The toolbar row.** In wall mode the wall's controls sit in the window's toolbar. In a narrow window their labels give way to icons so the status line stays readable.

<details>
<summary><b>Every detail</b></summary>

- The wall's controls share one row with the window's toolbar: the mode buttons, then **Add selected ▾**, **Pause all**, **Mute wall**, the volume, the status line, **Undo**, **Fullscreen**, **More ⋮** and the menu. They carry labels while the row has room beside a readable status line; in a narrower window they become icons with tooltips, **Add selected** last. The width alone decides, so resizing never makes them flicker. The previous / next file arrows move to the browser's path bar meanwhile; Browse and View keep their toolbar as it was. Hiding the toolbar, or removing **Video Wall Controls** from it in Configure Toolbars, puts the controls back in a row above the panes.
- Loop and Repeat exclude each other; Shuffle combines with either, plays each video once per round and keeps the video that is playing. New playlists play through once by default. A video added as its own pane starts with **Loop** on; switch that off under **More ⋮ → Loop videos added as their own pane**. Queueing more videos behind a looping one turns the loop into **Repeat**.
- In the playlist window, arrow buttons or **Alt+Up** / **Alt+Down** also reorder. Single-click selects entries; double-click, Enter or **Switch to selected** changes tracks. **Show current** clears the filter and reveals the current entry. The window stays open across track changes; **Ctrl+F** focuses its search and **Escape** closes it. Track changes keep a paused pane paused; a failed track stays visible for Retry or Next.
- Playlist order, current track, repeat mode, shuffle and position survive Undo and paused session recovery. Browser badges show which panes hold a file, queued entries included.
- Playback, seek position, loop/repeat/shuffle, speed and Fit/Fill are per pane.
- Folders are not searched deeper than their own videos. A folder without videos is named in the status line and left out; one that cannot be read is named as that. While folders are being read the status line says so, for as long as it takes; a wall you have left for another mode meanwhile gets their panes paused.
- In a playlist window the line under the list says how many videos are selected. Videos that move to another pane take their selection along, so the next key never acts on rows nobody chose. A move asked for on a playlist that has changed since (a menu left open, a drag under way) moves nothing and says so.
- Dropped files are only ever played: the wall answers a drag with a copy, also when `Shift` proposes a move.
- Rows dragged out of a playlist window are playlist entries, not files: a file manager does not take them, and no file moves. Dropped among the browser's files or back on their own pane, they stay where they are. A new pane made from moved videos plays through once, a single video on a loop as other new panes do.
- Click the **speaker** button or left-click a video's surface to choose its sound. Other panes stay muted; the wall can also be muted or have its volume changed.
- **Pause all** and **Resume wall** keep each pane's own pause intent. Pressing play on one pane of a paused wall starts just that pane. Closing, clearing or replacing panes and moving videos between panes offer single-level **Undo**; each new such step replaces the previous one. A pane that was playing when it closed plays again when Undo brings it back. On a full wall **Add selected** says that the wall is full and names the key that appends the selection to the chosen pane instead.
- Leaving wall mode pauses the wall; coming back offers **Resume wall**. **Escape** leaves the wall only when pressed twice within three seconds.
- In fullscreen (also `--wall -f` on the command line) keys act without bringing the controls back; only moving the mouse, clicking or scrolling does, and **Ctrl+Tab** shows them so keyboard focus can move onto a control. **More ⋮ → Hide pane controls until the mouse moves** does the same for the windowed wall.
- The shortcut list (**?** or **More ⋮ → Show keyboard shortcuts**) shows the current keys, including ones changed in Configure Keyboard Shortcuts, stays up in fullscreen and is remembered across restarts. Keys and clicks still reach the panes beneath it.
- A maximized pane switches to the pane you pick. A digit for an empty slot changes nothing and says so in the status line.
- **Videos only** hides other files but keeps folders; **Find filename** (`Ctrl+F`) focuses the browser's name filter. **Split ▾** appears once the folder holds two videos; from Browse, splitting switches to the wall.
- **View** opens images with Gwenview's normal viewing and editing tools. **Ctrl+Shift+W** returns to the wall.
- Media keys and MPRIS control the pane with the sound; they do not advance Gwenview's slideshow in wall mode.
- On restart, the last wall can be restored, paused. Live-stream URLs and named walls are not part of this interface.

</details>

## Sorting videos

**Sort** (`Ctrl+Shift+O`) shows two to four folders side by side, each with a small player under its file list. Click a file, or step onto it with the arrow keys, and it plays in that pane, on a loop. Only the pane you work in plays and has the sound; the others wait where they were and play on when you come back. **All panes play** keeps every pane going. Clicking another pane's video brings that pane forward without pausing it, and its speaker button gives you its sound (in the pane you hear, the speaker mutes). `[` and `]` change the speed, `Shift+Enter` or a double-click lets the player fill its pane, `Esc` brings the list back. Images show as pictures, other files as their icon and details.

**Moving files.** `Alt+1` … `Alt+4` move the selected files into that pane's folder; `Ctrl+Alt+1` … `4` copy them. The next file in the list becomes current and starts playing, so a folder can be sorted one key per clip. The right-click menu has the same under **Move to** and **Copy to**, plus *Choose folder…*. Dragging works between panes, onto folders and onto the path bar; hold `Shift` to move without being asked.

**Trash, rename, new folder.** `Del` moves the selection to the trash; `Shift+Del` deletes it after asking. `F2` renames in place with the extension left out of the selection, and several selected files open KDE's batch rename. `F10` makes a new folder and selects it.

**Undo.** `Ctrl+Z` takes back the last move, copy, rename, trash or new folder; `Ctrl+Shift+Z` does it again. The Undo button names the step it would take back. Undo waits while files are still being moved.

**Nothing gets tangled.** Everything goes through KDE's file operations. A name that is already taken asks before anything is overwritten; a folder cannot go into itself; moving a file to the folder it is in does nothing. Files still on their way are greyed out, and neither they, files being copied, nor a folder being filled or on its way can be moved, renamed, trashed or dropped into until the job ends, Undo included; **Stop** cancels what is running, and quitting asks first. Moving and trashing keys act once per press, never by holding them down, and after the last file of a folder is gone nothing is selected, so the next press cannot reach a subfolder. A player lets go of a file before it moves, and a renamed video carries on where it was. Videos on the wall follow their files when they are moved or renamed, here or by any KDE program (Dolphin, KDE's batch rename); one moved to another disk is reopened there, so the old disk's space is freed, and one trashed or deleted is let go of. A pane showing a folder that moved follows it, and the free space shown is updated after each job.

`Ctrl+A` selects the files of a folder; a second `Ctrl+A` adds the subfolders, so a filtered list never sweeps folders into a move by accident.

**Duplicates** (`Ctrl+D`) searches the panes' folders, and any you add, for pictures and videos you have more than once: files with the same bytes, and, unless switched off, similar videos and similar pictures in another size, quality or format. [czkawka](https://github.com/qarmin/czkawka) does the comparing. The first search looks into every video and takes a while (about three minutes for 200 clips on a network share); later ones only look into new files. **Likeness** sets how alike similar files must look.

The copies are listed in groups, the most space to gain first, and those of the current group play side by side below. Ticked files go when you press `Ctrl+Enter`. Only byte-identical copies come ticked, keeping the one without a "(1)" in its name, then the older one; similar files are yours to judge, with `K` to keep only the current one, or by a rule under **Tick**: best quality, biggest, newest, oldest, or what another folder has too. The rules leave a file alone when its length differs from the one that stays.

One file of every group always stays, and a file that changed since the search is left alone. Trashed copies come back with `Ctrl+Z`. A disk where KDE keeps no trash, such as a network share mounted on first use, says so in the list: files there are deleted for good, always after asking.

| Key | In Duplicates |
| --- | --- |
| `↑` `↓` / `N` `P` | Next file / next and previous group |
| `K` / `X` | Keep only this one / tick or untick |
| `Ctrl+Enter` / `Del` | Trash all ticked / the selected now |
| `Space` / `←` `→` / `[` `]` | Play or pause, seek, change the speed of all copies together |
| `Enter` | Show the file in its folder |
| `F5` | Search again |
| `Esc` or `Ctrl+D` | Back to the folders |

Each pane has back, forward and up, a path bar with the places menu for other disks, a name filter (`Ctrl+F`) and a line with the number of files, the selection's size and the free space on that disk. The number of panes, their folders, the column widths and the player sizes are remembered. Press `?` for the keys along the bottom.

| Key | In Sort mode |
| --- | --- |
| Click, `↑` `↓` | Play the file |
| `Space` / `←` `→` | Play or pause / seek 5 s (`Shift`: 30 s) |
| `[` / `]` | Slower / faster (0.5× … 3×) |
| `Shift+Enter`, double-click the video | Let the player fill its pane; `Esc` brings the list back |
| `Ctrl+A` | Select the files; again for the folders too |
| `Alt+1` … `Alt+4` | Move the selection to that pane's folder |
| `Ctrl+Alt+1` … `Ctrl+Alt+4` | Copy it there |
| `Del` / `Shift+Del` | Move to the trash / delete after asking |
| `F2` / `F10` | Rename / new folder |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo |
| `Ctrl+X` `Ctrl+C` `Ctrl+V` | Cut, copy, paste files |
| `Tab` / `Ctrl+1` … `Ctrl+4` | Next pane / that pane |
| `Enter` / `Backspace` / `Alt+←` `Alt+→` | Open a folder / go up / back and forward |
| `Ctrl+F` / `Ctrl+L` | Filter names / type a location |
| `Ctrl+D` | Find duplicates |
| `Ctrl+Enter` | Play the selected videos on the wall |
| `Ctrl+H` | Show hidden files |
| `Esc` twice | Back to Browse |

## Keyboard

Plain keys that pick a pane, wherever keyboard focus is on the wall:

| Key | Action |
| --- | --- |
| `1` … `6` | Pick that pane: it gets the keyboard and the sound |
| `Tab` / `PgDown` | Pick the next pane, wrapping around |
| `Shift+Tab` / `PgUp` | Pick the previous pane, wrapping around |
| `B` | Go to the browser's file list, showing a hidden browser; `Tab` there comes back |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Show the controls and move keyboard focus onto them |

On a control, `Tab` moves through the controls and `PgUp` / `PgDown` page the sliders. Text fields keep typing digits and letters, and the browser's file list keeps them for type-ahead search.

Keys for the focused pane:

| Key | Action |
| --- | --- |
| `Space` / `K` | Play or pause |
| `Left` / `Right` | Seek 5 seconds |
| `Home` | Back to the start |
| `L` / `R` / `S` | Loop this video / Repeat the playlist / Shuffle |
| `N` / `P` | Next / previous video |
| `Q` | Open the playlist |
| `M` | Listen to this pane |
| `F` / `Enter` / double-click | Maximize the pane, or back to the grid |
| `Escape` | Leave fullscreen, then a maximized pane; twice to return to Browse |

Wall commands, changeable in **Settings → Configure Keyboard Shortcuts**. The playback chords act on the pane with the sound, wherever keyboard focus is:

| Shortcut | Action |
| --- | --- |
| `?` | Show or hide the shortcut list |
| `F11` | Fullscreen wall |
| `Ctrl+Return` | Add selected videos as separate panes |
| `Ctrl+Shift+Return` | Add selected videos and advance to the next video |
| `Ctrl+Shift+L` | One playlist from the selected videos, in browser order |
| `Ctrl+Alt+L` | Append selected videos to the pane with the sound |
| `Ctrl+Alt+Space` | Play or pause the pane with the sound |
| `Ctrl+Alt+Left` / `Ctrl+Alt+Right` | Previous / next track there |
| `Ctrl+Alt+R` | Cycle Don't loop → Loop video → Repeat playlist |
| `Ctrl+Alt+S` | Shuffle on or off |
| `Ctrl+Alt+Q` | Open its playlist |
| `Ctrl+Alt+1` … `Ctrl+Alt+6` | Move its playing video to that pane's playlist; one past the last pane makes a new pane |
| `Alt+1` … `Alt+6` | Move only the sound to that pane, also from the browser |
| `Ctrl+Alt+P` | Pause or resume the wall |
| `Ctrl+Alt+M` | Mute or unmute the wall |
| `Ctrl+Alt+Z` | Undo the latest wall change |
| `Ctrl+Alt+E` | Enlarge the pane or restore the grid |
| `Ctrl+Alt+Return` | Focus view |
| `Ctrl+Alt+N` | Pick the next pane; from the browser, back to the wall |
| `Ctrl+Alt+F` | Focus the browser |
| `Ctrl+Alt+B` | Hide or show the browser |
| `Ctrl+F` | Find a filename in the browser |
| (assign one) | Split the current folder's videos |

The buttons' tooltips name the same keys.

## Status

Ghawren View is a personal project, used daily on Kubuntu with Plasma 6 on Wayland. Sort mode is new and so far tested by its automated checks, not yet by daily use. It is based on Gwenview 25.12.3 (upstream commit `8ba679805fc516ccfb3363db83e973092e632fdd`) and is not affiliated with KDE. Building, tests and screenshot tools are described in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md); changes are listed in the [changelog](CHANGELOG.md).

## Credits and licence

Built on [Gwenview](https://invent.kde.org/graphics/gwenview) by the KDE community; its documentation and licence notices are kept in this repository. Ghawren View is free software under the GNU General Public License, version 2 or later ([COPYING](COPYING)). Duplicates are found by [czkawka](https://github.com/qarmin/czkawka) by Rafał Mikrut (MIT), which the build script downloads as a separate program.

The videos in the screenshots are the author's own music visualizers.
