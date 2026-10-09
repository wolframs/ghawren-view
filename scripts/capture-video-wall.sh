#!/bin/sh
set -eu

task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
trap '"$task_project_dir/scripts/reap-test-daemons.sh"' EXIT
if [ "$#" -gt 1 ]; then
    printf '%s\n' "Usage: $0 [output-directory]" >&2
    exit 2
fi

if [ "$#" -eq 1 ]; then
    task_output_dir=$1
    case "$task_output_dir" in
        /*) ;;
        *) task_output_dir=$PWD/$task_output_dir ;;
    esac
else
    task_output_dir=$task_project_dir/build/acceptance/ux
fi
task_state_dir=$task_project_dir/build/capture-state
task_fixture_dir=$task_state_dir/fixtures
mkdir -p "$task_output_dir" "$task_fixture_dir" \
    "$task_state_dir/config" "$task_state_dir/data" "$task_state_dir/cache"

if ! command -v ffmpeg >/dev/null 2>&1; then
    printf '%s\n' 'ffmpeg is required to generate capture fixtures.' >&2
    exit 1
fi

ffmpeg -hide_banner -loglevel error -f lavfi -i 'testsrc2=size=640x360:rate=15' \
    -t 10 -c:v mpeg4 -q:v 6 -pix_fmt yuv420p -y "$task_fixture_dir/landscape-reference.mp4"
ffmpeg -hide_banner -loglevel error -f lavfi -i 'testsrc2=size=360x640:rate=15' \
    -t 10 -c:v mpeg4 -q:v 6 -pix_fmt yuv420p -y "$task_fixture_dir/portrait-reference.mp4"
cp "$task_fixture_dir/landscape-reference.mp4" \
    "$task_fixture_dir/2026-10-08-comparison-take-02-landscape-reference-with-a-long-descriptive-filename.mp4"
printf '%s\n' 'This is deliberately not valid video data.' > "$task_fixture_dir/unreadable-reference.mp4"

cmake --build "$task_project_dir/build" --target videowallcapture -j "${GHAWREN_BUILD_JOBS:-6}"

cd "$task_project_dir"
if env QT_QPA_PLATFORM=xcb QT_MEDIA_BACKEND=ffmpeg QT_FFMPEG_DECODING_HW_DEVICE_TYPES= \
    XDG_CONFIG_HOME="$task_state_dir/config" \
    XDG_DATA_HOME="$task_state_dir/data" \
    XDG_CACHE_HOME="$task_state_dir/cache" \
    dbus-run-session -- xvfb-run -a -s '-screen 0 1920x1200x24' \
    build/bin/videowallcapture --fixtures "$task_fixture_dir" --output "$task_output_dir" \
    > "$task_output_dir/capture.log" 2>&1; then
    cat "$task_output_dir/capture.log"
else
    task_capture_status=$?
    cat "$task_output_dir/capture.log"
    exit "$task_capture_status"
fi
