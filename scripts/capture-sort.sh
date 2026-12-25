#!/bin/sh
# Screenshot Sort mode with real clips, without opening anything on the desktop
# and without touching the clips: an Xvfb display, its own D-Bus session,
# settings and home folder, and copies of the clips laid out as the folders
# Inbox, Keep and Maybe under that home's Videos.
#
# Usage: scripts/capture-sort.sh [--desktop-look] [--window WxH] [--seek SECONDS]
#                                [--play-inbox NAME] [--play-keep NAME] [--move NAME]
#                                --media DIR [output.png]
# --media DIR holds at least four videos (.mp4, .webm, .mkv). All but the last
# two, by name, go to Inbox, the last two to Keep. One Inbox file is moved to
# Maybe with Alt+3 before the shot (--move, by default the last one), so the
# header shows what Undo would take back; a file plays in every pane
# (--play-inbox, --play-keep; by default the first of each).
# --desktop-look copies the desktop's kdeglobals and Kvantum settings into the
# isolated settings, as scripts/capture-wayland.sh does. --seek shows each
# video that many seconds in (8). QT_SCALE_FACTOR passes through to the app and
# enlarges the screenshot with it: 1.2 makes a 1500x900 window 1800x1080 pixels.
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
task_look=false
task_window=1500x900
task_seek=8
task_media=
task_play_inbox=
task_play_keep=
task_move=
while :; do
    case "${1:-}" in
        --desktop-look) task_look=true ;;
        --window) task_window=$2; shift ;;
        --seek) task_seek=$2; shift ;;
        --media) task_media=$(CDPATH= cd -- "$2" && pwd); shift ;;
        --play-inbox) task_play_inbox=$2; shift ;;
        --play-keep) task_play_keep=$2; shift ;;
        --move) task_move=$2; shift ;;
        *) break ;;
    esac
    shift
done
case "$task_window" in
    [1-9]*x[1-9]*) ;;
    *) printf '%s\n' "--window takes WIDTHxHEIGHT, not $task_window." >&2; exit 1 ;;
esac
if [ -z "$task_media" ]; then
    printf '%s\n' "Usage: $0 [--desktop-look] [--window WxH] [--seek SECONDS] --media DIR [output.png]" >&2
    exit 2
fi
task_output=${1:-$task_project_dir/build/acceptance/sort-capture.png}
case "$task_output" in
    /*) ;;
    *) task_output=$PWD/$task_output ;;
esac

task_state=$task_project_dir/build/sort-capture-state
task_home=$task_state/home
task_videos=$task_home/Videos
trap '"$task_project_dir/scripts/reap-test-daemons.sh"; rm -rf "$task_project_dir/build/sort-capture-state"' EXIT
rm -rf "$task_project_dir/build/sort-capture-state"
mkdir -p "$task_videos/Inbox" "$task_videos/Keep" "$task_videos/Maybe" \
    "$task_home/.config" "$task_home/.local/share" "$task_home/.local/state" "$task_home/.cache" "$(dirname -- "$task_output")"

# Copies, never the clips themselves: Sort mode moves files.
task_count=$(find "$task_media" -maxdepth 1 -type f \( -name '*.mp4' -o -name '*.webm' -o -name '*.mkv' \) | wc -l)
if [ "$task_count" -lt 4 ]; then
    printf '%s\n' "$task_media holds $task_count videos; four are needed." >&2
    exit 1
fi
task_index=0
find "$task_media" -maxdepth 1 -type f \( -name '*.mp4' -o -name '*.webm' -o -name '*.mkv' \) | LC_ALL=C sort | while IFS= read -r task_file; do
    task_index=$((task_index + 1))
    if [ "$task_index" -le $((task_count - 2)) ]; then
        cp -p -- "$task_file" "$task_videos/Inbox/"
    else
        cp -p -- "$task_file" "$task_videos/Keep/"
    fi
done
task_first() {
    find "$1" -maxdepth 1 -type f | LC_ALL=C sort | head -n 1 | sed 's|.*/||'
}
task_last() {
    find "$1" -maxdepth 1 -type f | LC_ALL=C sort | tail -n 1 | sed 's|.*/||'
}
[ -n "$task_move" ] || task_move=$(task_last "$task_videos/Inbox")
[ -n "$task_play_inbox" ] || task_play_inbox=$(task_first "$task_videos/Inbox")
[ -n "$task_play_keep" ] || task_play_keep=$(task_first "$task_videos/Keep")
for task_name in "$task_videos/Inbox/$task_move" "$task_videos/Inbox/$task_play_inbox" "$task_videos/Keep/$task_play_keep"; do
    if [ ! -f "$task_name" ]; then
        printf '%s\n' "No such copy: ${task_name#"$task_videos"/}" >&2
        exit 1
    fi
done
if [ "$task_move" = "$task_play_inbox" ]; then
    printf '%s\n' "$task_move cannot both be moved away and play in Inbox." >&2
    exit 1
fi

task_real_config=${XDG_CONFIG_HOME:-$HOME/.config}
task_real_data=${XDG_DATA_HOME:-$HOME/.local/share}
if $task_look && [ -f "$task_real_config/kdeglobals" ]; then
    cp "$task_real_config/kdeglobals" "$task_home/.config/kdeglobals"
    if [ -d "$task_real_config/Kvantum" ]; then
        cp -r "$task_real_config/Kvantum" "$task_home/.config/Kvantum"
    fi
    # Icon themes and colour schemes installed per user.
    export XDG_DATA_DIRS="$task_real_data:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
fi

# The virtual screen is as large as the window comes out in pixels.
task_screen=$(awk -v size="$task_window" -v scale="${QT_SCALE_FACTOR:-1}" 'BEGIN { split(size, part, "x"); printf "%dx%d", int(part[1] * scale + 0.999), int(part[2] * scale + 0.999) }')

cmake --build "$task_project_dir/build" --target sortmodecapture -j "${GHAWREN_BUILD_JOBS:-6}"

cd "$task_project_dir"
if env HOME="$task_home" XDG_CONFIG_HOME="$task_home/.config" XDG_DATA_HOME="$task_home/.local/share" \
    XDG_STATE_HOME="$task_home/.local/state" XDG_CACHE_HOME="$task_home/.cache" \
    QT_QPA_PLATFORM=xcb QT_MEDIA_BACKEND=ffmpeg QT_FFMPEG_DECODING_HW_DEVICE_TYPES= \
    dbus-run-session -- xvfb-run -a -s "-screen 0 ${task_screen}x24" \
    build/bin/sortmodecapture --output "$task_output" --window "$task_window" --seek "$task_seek" --move "$task_move" \
    "$task_videos/Inbox=$task_play_inbox" "$task_videos/Keep=$task_play_keep" "$task_videos/Maybe=$task_move" \
    > "$task_project_dir/build/sort-capture.log" 2>&1; then
    printf '%s\n' "$task_output"
else
    printf '%s\n' "No screenshot; see build/sort-capture.log" >&2
    exit 1
fi
