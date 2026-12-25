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
- 🔈 **One pane has the sound.** Click a video or press its number to listen to it; the others stay muted. Desktop media keys and MPRIS control that pane.
- ⌨️ **Keys for one hand.** `1`–`6` pick a pane, `Tab` steps through them, `Space` plays or pauses. Press `?` for a list of every key, on top of the videos.
- 🖥️ **Fullscreen that gets out of the way.** The controls appear while the mouse moves and leave after a few seconds. Keys never bring them back.
- ↩️ **Undo** for closing, clearing and replacing panes and for moving videos between them, and a paused wall waiting for you after a restart.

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

## Sort mode

<img src="docs/screenshots/sort.webp" alt="Three folders side by side in Sort mode, each with a file list and a video playing under it">

- 🗂️ **Sort** for cleaning up: two to four folders side by side, each with a player. Click a clip and it plays; `Alt+2` moves it to the second folder and the next clip starts, so a folder can be filed one key per clip. Every move, rename and trash can be undone.
- 👯 **Duplicates** finds the pictures and videos you have twice, also in another size, quality or format, and plays the copies side by side so you can keep the right one.

## Getting started

Ghawren View is a Linux desktop app for KDE Plasma 6. It needs Qt 6 with Qt Multimedia (FFmpeg backend), KDE Frameworks 6 and the usual Gwenview build dependencies ([upstream README](README.upstream.md)).

```sh
git clone https://github.com/wolframs/ghawren-view.git
cd ghawren-view
./scripts/build-local.sh          # builds into build/, no root needed on Kubuntu
./run.sh ~/Videos                 # opens the folder with the wall
./run.sh first.mp4 second.webm    # or put videos straight onto the wall
./run.sh --sort ~/Videos/Inbox ~/Videos/Keep   # or sort between folders
```

Add it to the app launcher with `./scripts/install-launcher.sh`. The launcher always starts the latest build of this checkout in wall mode and opens the last folder you used; its **Sort Folders** entry opens Sort mode as you left it. Ghawren View keeps its own settings and runs alongside an installed Gwenview.

## Using it

Most of it is drag, drop and a handful of keys. The rest is written down in [docs/USING.md](docs/USING.md):

- [Using the wall](docs/USING.md#using-the-wall): adding videos and folders, splitting, playlists, moving videos between panes, fullscreen.
- [Sorting videos](docs/USING.md#sorting-videos): moving, renaming and trashing with Undo, and finding duplicates.
- [Keyboard](docs/USING.md#keyboard): every key, by mode.

| Key | On the wall |
| --- | --- |
| `Ctrl+Enter` | Add the selected videos or folders |
| `1` … `6` | Pick that pane: it gets the keyboard and the sound |
| `Space` | Play or pause |
| `F` | Show the picked pane alone |
| `F11` | Fullscreen |
| `Ctrl+Alt+Z` | Undo the latest wall change |
| `?` | Show every key |

## Status

Ghawren View is a personal project, used daily on Kubuntu with Plasma 6 on Wayland. Sort mode is new and so far tested by its automated checks, not yet by daily use. It is based on Gwenview 25.12.3 (upstream commit [`8ba67980`](https://invent.kde.org/graphics/gwenview/-/commit/8ba679805fc516ccfb3363db83e973092e632fdd)) and is not affiliated with KDE. How to use it in detail is in [docs/USING.md](docs/USING.md); building, tests and screenshot tools are in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md); changes are listed in the [changelog](CHANGELOG.md).

## Credits and licence

Built on [Gwenview](https://invent.kde.org/graphics/gwenview) by the KDE community; its documentation and licence notices are kept in this repository. Ghawren View is free software under the GNU General Public License, version 2 or later ([COPYING](COPYING)). Duplicates are found by [czkawka](https://github.com/qarmin/czkawka) by Rafał Mikrut (MIT), which the build script downloads as a separate program.

The videos in the screenshots are the author's own music visualizers.
