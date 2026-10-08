# Large playlist panel — 2026-10-08

The initial playlist menu did not scale to the user's 100-video queue. It created one menu action per track and closed on track changes. It has been replaced with a nonmodal, resizable tool window containing a bounded, scrolling list.

## Behavior

- The 1/N button and Ctrl+Alt+Q open or raise the pane's existing playlist window, initially at the current track. Its default size is 620×560 logical pixels, limited by the screen; filenames elide within rows rather than widening the window.
- Search filters filenames and full locations without changing playback. A clear button and Show current make recovery from an empty result straightforward. Show current also selects and reveals the current entry.
- A single click only selects. Double-click, Enter in the list, or Switch to selected activates a track while preserving the pane's playing/paused intent. Selection and current playback have distinct visual roles.
- Repeat and Previous/Next stay visible above the list. The panel remains open during track/queue updates and retains its filter and scroll position.
- Ctrl/Shift selection supports batch removal. Only visible selected entries are removed, in their original queue order. Files remain on disk. Removing the entire queue closes the pane in one operation, allowing wall Undo to restore the complete queue; partial queue edits retain the prior documented Undo limitation.
- Ctrl+F focuses search. Escape closes this window, overriding the main window's Escape-to-Browse command. It leaves the video wall active.

## Verification

The large-queue regression uses 120 long-named links to actual decoded media. It checks bounded geometry, scrolling, search/no results, current-track reveal, filter and scroll preservation, repeat controls, explicit keyboard activation, singleton reuse, filtered batch removal, and local Ctrl+F/Escape behavior. A second test covers ordinary selection/removal and last-entry close/Undo with paused-position preservation.

The rendered captures use Layan/Kvantum at 125% on Xvfb. Native Wayland checks use Qt-delivered input on the live compositor. As with previous captures, these screenshots do not settle the recording-sensitive flicker question.

Final runs: **38 wall checks, 8 MPRIS checks, and 5 selected native Wayland checks passed** (including setup/cleanup). The capture helper's 3 checks passed and produced fifteen rendered states. [Verification receipts](playlist-panel-verification.txt).

[120-entry playlist](playlist-panel-screenshots/15-large-playlist.png) · [Filtered results](playlist-panel-screenshots/16-filtered-playlist.png) · [Small playlist](playlist-panel-screenshotshots/13-playlist-panel.png)

The app was rebuilt and is available through the existing launcher on the next start. Running instances retain their previous build.
