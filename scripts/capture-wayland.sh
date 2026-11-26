#!/bin/sh
# Screenshot the wall on native Wayland without touching the desktop: a headless
# nested KWin (virtual framebuffer), its own D-Bus session and settings, two
# synthetic videos, and Spectacle for the capture.
#
# Usage: scripts/capture-wayland.sh [--shortcut-help] [--desktop-look] [--screen WxH] [--window WxH]
#                                   [--settle SECONDS] [--media DIR] [output.png] [-- app arguments]
# --desktop-look copies the desktop's kdeglobals (icon theme, colours, fonts) into
# the isolated settings; QT_SCALE_FACTOR passes through to the app. --screen sizes the
# virtual screen in pixels (1600x1000), --window the window in the app's own units
# (1500x900; KWin keeps it on screen), --settle the wait before the shot (8 seconds).
# --kwin-scale sets the compositor's output scale (fractional scaling as on a
# desktop) instead of QT_SCALE_FACTOR in the app.
# --media opens every .mp4/.webm/.mkv in DIR as its own pane instead of the two synthetic
# videos. App arguments such as -f (fullscreen) follow --.
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
trap '"$task_project_dir/scripts/reap-test-daemons.sh"' EXIT
task_help=false
task_look=false
task_screen=1600x1000
task_window=1500x900
task_settle=8
task_media=
task_kwin_scale=1
while :; do
    case "${1:-}" in
        --shortcut-help) task_help=true ;;
        --desktop-look) task_look=true ;;
        --screen) task_screen=$2; shift ;;
        --window) task_window=$2; shift ;;
        --settle) task_settle=$2; shift ;;
        --kwin-scale) task_kwin_scale=$2; shift ;;
        --media) task_media=$(CDPATH= cd -- "$2" && pwd); shift ;;
        *) break ;;
    esac
    shift
done
for task_size in "$task_screen" "$task_window"; do
    case "$task_size" in
        [1-9]*x[1-9]*) ;;
        *) printf '%s\n' "Sizes are WIDTHxHEIGHT, not $task_size." >&2; exit 1 ;;
    esac
done
case "$task_settle" in
    ''|*[!0-9]*) printf '%s\n' "--settle takes whole seconds." >&2; exit 1 ;;
esac
task_output=$task_project_dir/build/acceptance/wayland/wall.png
if [ "$#" -gt 0 ] && [ "$1" != -- ]; then
    task_output=$1
    shift
fi
[ "${1:-}" = -- ] && shift
case "$task_output" in
    /*) ;;
    *) task_output=$PWD/$task_output ;;
esac
for task_tool in kwin_wayland spectacle ffmpeg; do
    if ! command -v "$task_tool" >/dev/null 2>&1; then
        printf '%s\n' "$task_tool is required." >&2
        exit 1
    fi
done
task_state=$task_project_dir/build/wayland-capture-state
rm -rf "$task_state"
mkdir -p "$task_state/config" "$task_state/data" "$task_state/cache" "$task_state/media" "$(dirname -- "$task_output")"
if $task_look && [ -f "${XDG_CONFIG_HOME:-$HOME/.config}/kdeglobals" ]; then
    cp "${XDG_CONFIG_HOME:-$HOME/.config}/kdeglobals" "$task_state/config/kdeglobals"
    # Kvantum keeps its theme choice in its own config directory, so a copied
    # kdeglobals alone renders Kvantum flat grey. Global-theme values come from
    # ~/.config/kdedefaults through the inherited XDG_CONFIG_DIRS.
    # KDE resolves its look from several layers (kdedefaults, kdeglobals, Kvantum).
    if [ -d "${XDG_CONFIG_HOME:-$HOME/.config}/Kvantum" ]; then
        cp -r "${XDG_CONFIG_HOME:-$HOME/.config}/Kvantum" "$task_state/config/Kvantum"
    fi
    # Icon themes installed per user live in the desktop's data directory.
    export XDG_DATA_DIRS="${HOME}/.local/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
fi
if $task_help; then
    printf '[VideoWall]\nShowShortcutHelp=true\n' > "$task_state/config/ghawren-viewrc"
fi
if [ -z "$task_media" ]; then
    ffmpeg -hide_banner -loglevel error -f lavfi -i 'testsrc2=size=640x360:rate=15' -t 30 -c:v mpeg4 -q:v 6 -pix_fmt yuv420p -y "$task_state/media/a.mp4"
    ffmpeg -hide_banner -loglevel error -f lavfi -i 'mandelbrot=size=640x360:rate=15' -t 30 -c:v mpeg4 -q:v 6 -pix_fmt yuv420p -y "$task_state/media/b.mp4"
    task_media=$task_state/media
fi

export XDG_CONFIG_HOME="$task_state/config" XDG_DATA_HOME="$task_state/data" XDG_CACHE_HOME="$task_state/cache"
export KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
export TASK_SOCKET="ghawren-capture-$$" TASK_STATE="$task_state" TASK_OUTPUT="$task_output" TASK_MEDIA="$task_media"
export TASK_BINARY="$task_project_dir/build/bin/ghawren-view"
export TASK_SCREEN_WIDTH="${task_screen%x*}" TASK_SCREEN_HEIGHT="${task_screen#*x}" TASK_WINDOW="$task_window" TASK_SETTLE="$task_settle" TASK_KWIN_SCALE="$task_kwin_scale"
# Services that D-Bus starts must not reach the desktop's own display.
env -u WAYLAND_DISPLAY -u DISPLAY dbus-run-session -- sh -c '
kwin_wayland --virtual --scale "$TASK_KWIN_SCALE" --width "$TASK_SCREEN_WIDTH" --height "$TASK_SCREEN_HEIGHT" --socket "$TASK_SOCKET" > "$TASK_STATE/kwin.log" 2>&1 &
task_kwin=$!
sleep 3
export WAYLAND_DISPLAY="$TASK_SOCKET" QT_QPA_PLATFORM=wayland QT_MEDIA_BACKEND=ffmpeg QT_FFMPEG_DECODING_HW_DEVICE_TYPES=
for task_file in "$TASK_MEDIA"/*.mp4 "$TASK_MEDIA"/*.webm "$TASK_MEDIA"/*.mkv; do
    [ -e "$task_file" ] && set -- "$@" "$task_file"
done
"$TASK_BINARY" -qwindowgeometry "$TASK_WINDOW+20+20" --wall "$@" > "$TASK_STATE/app.log" 2>&1 &
task_app=$!
sleep "$TASK_SETTLE"
spectacle --background --nonotify --fullscreen --output "$TASK_OUTPUT" > "$TASK_STATE/spectacle.log" 2>&1
kill "$task_app" 2>/dev/null || true
sleep 1
kill "$task_kwin" 2>/dev/null || true
wait
' sh "$@" 2> "$task_state/dbus.log"
if [ -s "$task_output" ]; then
    printf '%s\n' "$task_output"
else
    printf '%s\n' "No screenshot; see $task_state/*.log" >&2
    exit 1
fi
