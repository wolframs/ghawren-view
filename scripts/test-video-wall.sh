#!/bin/sh
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
trap '"$task_project_dir/scripts/reap-test-daemons.sh"' EXIT
cd "$task_project_dir"
cmake --build build --target videowalltest -j "${GHAWREN_BUILD_JOBS:-6}"
mkdir -p build/test-state/config build/test-state/data build/test-state/cache build/acceptance
# Test fixtures and xvfb-run's files go here rather than to the RAM-backed
# /tmp. A killed run leaves them behind; the next run clears them.
rm -rf build/test-state/tmp
mkdir -p build/test-state/tmp
env QTEST_FUNCTION_TIMEOUT=60000 QT_QPA_PLATFORM=xcb QT_MEDIA_BACKEND=ffmpeg QT_FFMPEG_DECODING_HW_DEVICE_TYPES= \
    XDG_CONFIG_HOME="$task_project_dir/build/test-state/config" \
    XDG_DATA_HOME="$task_project_dir/build/test-state/data" \
    XDG_CACHE_HOME="$task_project_dir/build/test-state/cache" \
    TMPDIR="$task_project_dir/build/test-state/tmp" \
    GHAWREN_TEST_SCREENSHOTS="$task_project_dir/build/acceptance" \
    dbus-run-session -- xvfb-run -a -s '-screen 0 1600x1000x24' \
    build/bin/videowalltest -o build/video-wall-tests.txt,txt \
    > build/video-wall-tests-runtime.log 2>&1
cat build/video-wall-tests.txt
