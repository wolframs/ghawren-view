# Ghawren View UX review — 2026-10-08

The intended daily workflow is **browse files while two to four videos keep playing**, inside a native Gwenview explorer. Videos remain independent; one chosen pane supplies sound. This review turns that working prototype into a concrete improvement backlog.

[Large playlist panel](PLAYLIST_PANEL.md) · [Per-pane playlists and acceptance](PLAYLISTS.md) · [Prioritized backlog](UX_BACKLOG.md) · [Decision record](DECISIONS.md) · [Conversation and provenance](conversation/)

## Evidence

The primary captures show the current application, including the opaque wall/background fix that Wolfram confirmed removed the flicker. The application uses Qt Multimedia and the existing KDE widget style. This review did not implement the proposed UX changes.

| Capture | What it establishes |
| --- | --- |
| [01 — Live desktop](screenshots/01-live-desktop.png) | Three real videos in Wolfram's Wayland/Kvantum window; narrow browser, long names, transport controls, and the vacant fourth grid slot. |
| [02 — Empty wall](screenshots/02-empty-wall.png) | Initial instructions, placement of Add selected, and available browsing space. |
| [03 — Single pane](screenshots/03-single-pane.png) | Baseline frame area and control density. |
| [04 — Two panes](screenshots/04-two-panes.png) | Two landscape sources and a deliberately long filename. |
| [05 — Browser selection scenario](screenshots/05-browser-selection.png) | Folder browser beside running panes after requesting selection of the portrait source; it does not establish keyboard or selection usability on its own. |
| [06 — Four mixed-aspect panes](screenshots/06-four-mixed-aspect.png) | Landscape/portrait fit, header density, and repeated sources. |
| [07 — Six mixed-aspect panes](screenshots/07-six-mixed-aspect.png) | Crowded headers, duplicate-source identity, and the maximum supported grid. |
| [08 — Narrow four-pane window](screenshots/08-narrow-four-panes.png) | A 1000×700 logical-pixel window at 125% scaling; visible title clipping and browser/wall space allocation. |
| [09 — Failed video](screenshots/09-error-pane.png) | Deliberately invalid MP4: a black surface, inline error, blank transport button, and zero-duration display. |

The [older two-pane](screenshots/baseline-two-test-feeds.png) and [six-pane](screenshots/baseline-six-test-feeds.png) acceptance captures were used in round one. Their isolated icon/browser setup differs from the later captures; they are not evidence of a defect in the user's desktop theme.

## How the review was run

- Codex inspected the running window and the relevant implementation, then held three sequential critique rounds with `claude -p --model claude-opus-5-5`, resuming the same conversation.
- Claude was given the built-in `Read` tool only, with explicit Read permission, no MCP tools, no browser integration, and no edit or command tools. The session metadata verifies the requested Opus model returned the review responses.
- Claude's image Read results were checked in the local session transcript. [The receipt](conversation/read-receipt.json) records the paths and image-result count without duplicating base64 image payloads.
- The live screenshot used Spectacle on the targeted application after briefly activating it. A temporary KWin script restored the previously active window and was unloaded.
- Controlled captures used a separate Qt application linked to the current Gwenview application library, on Xvfb/xcb with copied Layan/Kvantum configuration, the KDE icon setup, and 125% scaling. Synthetic landscape and portrait clips were generated with FFmpeg; a long filename and invalid-file fixture exercised specific states. Fixture audio was absent and output volume was zero.
- The controlled-capture log verified decoded frames for valid sources and a format error for the deliberately invalid source. It is in `build/ux-review/capture-runtime.log`; the temporary capture source and build helper are in `build/ux-review/`.
- Image dimensions, hashes, and provenance are recorded in [the screenshot manifest](conversation/screenshot-manifest.json).

These are real rendered-state captures, not mockups. Static screenshots do not prove seek performance, screen-reader quality, drag delivery over Wayland child surfaces, or long-session GPU stability. The backlog distinguishes screenshot observations, source findings, and interaction hypotheses. The earlier native Wayland playback/painting checks and user-confirmed flicker fix are separate evidence.

## Discussion

Each prompt records Codex's corrections and the user's constraints, rather than accepting every first-round suggestion.

| Round | Purpose | Codex | Claude |
| --- | --- | --- | --- |
| 1 | Critique the live window and initial two/six-pane captures | [Prompt](conversation/01-codex-prompt.txt) | [Reply](conversation/01-claude-response.md) |
| 2 | Examine empty, narrow, mixed-aspect and error states; challenge estimates and interaction rules | [Prompt](conversation/02-codex-prompt.txt) | [Reply](conversation/02-claude-response.md) |
| 3 | Consolidate around browsing with two to four playing videos; settle recovery, audio and integration boundaries | [Prompt](conversation/03-codex-prompt.txt) | [Reply](conversation/03-claude-response.md) |

Raw result JSON files retain CLI model, session, timing, usage, and permission-denial metadata. [Session metadata](conversation/session.json) identifies the invocation and round results. No product feature has been represented as implemented merely because it was recommended here.

## Implementation

The review is preserved above. See the [delivery ledger](DELIVERY.md), [52-item implementation status](IMPLEMENTATION_STATUS.md), [QA notes](QA.md), and [current screenshots](implementation-screenshots/) for the resulting software.
