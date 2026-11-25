# Picking wall panes with one hand

Read before changing how the wall's keys choose a pane; update in the same commit.
The key tables themselves live in the README ("Wall shortcuts"); this note keeps the reasons.

## The request

Operator, 2026-11-25, looking at `Alt+1 … Alt+6` (choose sound), `Ctrl+Alt+F` (focus browser) and
`Ctrl+Alt+N` (focus next pane) in the wall's shortcut list:
"i find these hotkeys rather one-hand unfriendly, and kinda like they're complicated to remember.
something more intuitive to switch between panes and to quick select panes would be appreciated"

His case: watching a wall, switching which pane he listens to and controls, right hand on the mouse.

## What was chosen

| Key | Effect | Where |
| --- | --- | --- |
| `1` … `6` (and keypad) | Pick that pane: keyboard focus and sound | focus anywhere on the wall |
| `Tab` / `Shift+Tab` | Pick the next / previous pane, wrapping; on a control, the next / previous control | on a video, the wall background or the page |
| `PgDown` / `PgUp` | Same, for the right hand | same |
| `B` | Go to the browser's file list (runs Focus browser) | focus anywhere on the wall |
| `Tab` | Back to the picked pane | in the browser's file list |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Show the controls, move focus onto them (what plain Tab did) | on the wall |
| `Ctrl+Alt+N` | Now the same step as `Tab`; from outside the wall, back to the picked pane | window-wide, configurable |
| `Alt+1` … `Alt+6` | Unchanged: sound only | window-wide, configurable |

## Why

- **One "picked pane" for the new keys.** Focus and sound stay separate concepts inside the wall (the
  speaker button, `M`, `Alt+N`, clicking a seek slider can still split them), but every new key moves
  both together. The operator's case is "this one now": hear it and control it. Keeping them apart on
  the new keys would add a second thing to remember for no gain in that case. The split stays where it
  earns its keep: `Alt+1 … Alt+6` change the sound from anywhere, the browser included, without moving
  the keyboard (MPRIS-style use).
- **Fixed keys, handled by the wall (`VideoWallPage::wallKey`), not QActions.** They only mean
  something while focus is on the wall, they must win over any single-key command of the window (a
  Baloo build binds plain `0`–`5` to ratings; the wall accepts the shortcut override first, as the
  pane keys do), and Tab's meaning depends on what holds focus (a control or a video), which a
  shortcut context cannot express. The chords stay configurable alternatives.
- **Tab.** It is the key for "next thing" everywhere, sits under the left hand on US and German
  layouts, and with the controls hidden there is nothing else on the wall it could reasonably move to.
  The old rule "Tab reveals the controls so focus never lands on a hidden one" still holds: plain Tab
  never lands on a control, and the old behaviour moved to `Ctrl+Tab` (Qt's own key for leaving a
  widget that uses Tab). On a control, Tab moves on through the controls only, never onto a video (that
  would move the keyboard without the sound); a digit goes back to a pane.
- **PgDown / PgUp** as the right-hand pair: free on the video surface, present on both layouts, and
  read as forward / back. `[` `]` need AltGr on a German keyboard and the backtick is a dead key
  there, so they were ruled out. Arrows stay seeking; Up/Down were left free (volume would be the
  expected meaning). On the seek and volume sliders the paging keys keep paging.
- **Digits in the browser stay type-ahead.** File names often start with digits ("01 intro.mp4"), and
  the file list's type-ahead search is the quickest way to them. The browser → wall jump got `Tab`
  instead, which in the file list otherwise only moved to the next widget.
- **B** for browser: mnemonic, left hand, unused by the pane keys and by Gwenview.
- **Empty slot:** a digit past the last pane changes nothing (focus, sound and layout stay) and says
  "There is no pane N; the wall has M panes." in the header. In fullscreen the header is hidden and
  the unchanged highlight is the answer; revealing the header for it would break "keys never bring
  controls back". Digits 7–9 and 0 are not wall keys.
- **Maximized:** picking another pane switches the maximized view to it. A hidden pane can take
  neither focus nor attention, and flipping through panes full-size with Tab is the useful reading.
- **Seeing the pick without chrome:** the picked pane has the highlighted 2-px border (sound) and the
  dashed focus outline (keyboard); both are painted by the pane itself and stay with the controls
  hidden. A test checks the border colours in fullscreen; the screenshot is
  `build/acceptance/video-wall-fullscreen-picked-pane-2.png` after `./scripts/test-video-wall.sh`.

## Left open

- The highlight is a thin border; on a busy six-pane wall a brief, larger cue (the pane number flashing)
  might read better. Anything drawn over a video must be a native window of its own (see the shortcut
  list), so that is a separate change.
