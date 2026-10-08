# Decisions from the review

The user chose **browse files while two to four videos keep playing** as the priority. Features for detailed comparison and dashboard operation can follow the everyday browsing improvements.

| Topic | Working decision | Why |
| --- | --- | --- |
| Playback | Keep independent players and positions. Navigating folders within the wall continues playback, as it already does. | This is the core workflow, not a new feature to promise. |
| Audio | One chosen source, at most one audible output, plus explicit wall mute and volume. | Users need silence without losing positions. Focus, a paused source, and a globally muted source must not be described as actual audible playback. |
| Focus | Ordinary keyboard focus is separate from the chosen audio source; use a modest focus cue. | Moving focus or opening a menu must not unexpectedly change sound. |
| Pointer buttons | Keep left-click-to-listen; right/middle clicks must not select sound. | The current event filter accepts every mouse button. A context menu needs predictable audio. |
| Layout | Sound selection does not move or enlarge panes. Enlarging, moving, fitting or cropping is an explicit action. | Stable positions matter while browsing and monitoring several videos. |
| Mixed bulk pause | Remember the panes running before a bulk pause; Resume restores that set only. | Individually paused panes retain the user's intent. Multiple pause reasons need explicit state handling. |
| Leaving wall mode | Preserve the current pause-on-leaving policy. Remember the pre-hide running set and offer an explicit Resume on return. | Auto-resuming sound is a separate product choice. Folder navigation inside the wall does not require leaving it. |
| Close and Clear | Offer undo from lightweight playback snapshots; stop/release closed players immediately. Recreate and seek asynchronously. | Keeping hidden players alive can exceed the six-player resource envelope during repeated close/add operations. Undo is medium effort, not just a message and timer. |
| Restart recovery | Restore the wall paused, with explicit missing-file recovery. | Reopening the app should recover work without surprise audio. |
| Duplicate files | Keep duplicates allowed; identify them with pane numbers and browser membership counts. | Comparing different positions in the same file is already supported. |
| Dragging | Start with honest add feedback and menu/keyboard replacement and move actions. | Native video surfaces make complex drop targeting uncertain; accidental replacement must not become the default. |
| Toolbar arrows | Keep them and clarify that they select previous/next media; hide image-editing controls in wall mode. | The arrows still serve browsing. They are not folder-history controls. |
| Existing Gwenview features | Reuse native filename filtering, tooltips, sorting, thumbnail size/details, folder navigation, sidebar and fullscreen. | Improve access and context instead of building a second browser feature set. |
| Desktop media keys | Treat wall-player MPRIS routing as medium effort. | The current adaptor targets the slideshow and initially registers in fullscreen; renaming the service alone did not integrate the wall. |
| Visual style | Use KDE actions/widgets, palette colours and restrained chrome. Keep the opaque wall paint path. | The user's theme and rendering constraints are part of the product environment. |

Effort estimates are rough implementation judgments for this checkout. They are not measured schedules. Every recommendation needs a concrete acceptance check; hypotheses need interaction validation before they become claims about a defect.
