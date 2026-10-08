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
- Select videos and click **Add selected**, press **Ctrl+Enter**, double-click a video, or drag videos onto the wall.
- Each pane has its own play/pause button, timeline, and looping playback.
- Click **Listen** or click a video's surface to select its sound. All other panes stay muted.
- The same file can be added more than once and played at different positions.
- **Pause all** pauses every pane. The close button removes one pane; **Clear** removes them all.
- Browsing another directory keeps the playing panes. Switching to **Browse**, **View**, or Home pauses the wall and retains its panes for your return.
- **View** opens images with Gwenview's normal viewing and editing tools. **Ctrl+Shift+W** returns to the wall.

This first version uses Qt Multimedia, Gwenview's existing playback backend. Haruna/libmpv controls and live-stream URL entry have not been integrated. The wall is retained within the current window, not saved across application restarts.

The executable is `build/bin/ghawren-view`. It uses its own `ghawren-viewrc` settings and runs alongside the installed Gwenview.

Add **Ghawren View** to KDE's app launcher:

```sh
./scripts/install-launcher.sh
```

The user-local launcher calls this checkout's `run.sh`, so it always opens the latest binary in `build/bin/ghawren-view` in wall mode. Rebuilding needs no launcher update. Run the installer again if you move the checkout. Without file arguments it opens your Pictures folder, matching `run.sh`.

The wall's gaps and pane borders paint with opaque theme colours, avoiding reliance on translucent parent painting around Qt's native video surfaces. The rest of the interface continues to use the desktop's widget style.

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

The Qt integration tests generate two actual MPEG-4/AAC clips with FFmpeg and check decoded video frames, simultaneous progress, independent pause and seek, exclusive audio routing, browser navigation, pane closure, the six-pane limit, clearing, and returning from Browse mode. A painting regression checks opaque backgrounds and selected-pane border colours with a translucent palette during playback and mouse hover. Test audio volume is zero; mute state is checked without emitting tones on the speakers.

Tests run in an isolated Xvfb display and D-Bus session with their own settings. The rendered window screenshot is saved to `build/acceptance/video-wall.png`; logs are in `build/video-wall-tests.txt` and `build/video-wall-tests-runtime.log`.

The original Gwenview documentation and license notices are retained. This fork remains GPL-2.0-or-later.

## UX improvement backlog

The [2026-10-08 UX review](docs/ux-review/2026-10-08/README.md) contains a prioritized [52-item backlog](docs/ux-review/2026-10-08/UX_BACKLOG.md), screenshot evidence, and three critique rounds with `claude-opus-5-5`. It prioritizes browsing files while two to four videos keep playing, with effort estimates, dependencies, and acceptance checks.
