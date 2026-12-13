#!/bin/sh
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
trap '"$task_project_dir/scripts/reap-test-daemons.sh"' EXIT
cd "$task_project_dir"
cmake --build build --target sortmodetest -j "${GHAWREN_BUILD_JOBS:-6}"
mkdir -p build/sort-test-state/config build/sort-test-state/data build/sort-test-state/cache build/acceptance
# Fixtures, the trash and xvfb-run's files stay under build/, off the
# RAM-backed /tmp. A killed run leaves them behind; the next run clears them.
rm -rf build/sort-test-state/tmp build/sort-test-state/data/Trash
mkdir -p build/sort-test-state/tmp
env QTEST_FUNCTION_TIMEOUT=90000 QT_QPA_PLATFORM=xcb QT_MEDIA_BACKEND=ffmpeg QT_FFMPEG_DECODING_HW_DEVICE_TYPES= \
    XDG_CONFIG_HOME="$task_project_dir/build/sort-test-state/config" \
    XDG_DATA_HOME="$task_project_dir/build/sort-test-state/data" \
    XDG_CACHE_HOME="$task_project_dir/build/sort-test-state/cache" \
    TMPDIR="$task_project_dir/build/sort-test-state/tmp" \
    GHAWREN_TEST_SCREENSHOTS="$task_project_dir/build/acceptance" \
    dbus-run-session -- xvfb-run -a -s '-screen 0 1600x1000x24' \
    build/bin/sortmodetest -o build/sort-mode-tests.txt,txt \
    > build/sort-mode-tests-runtime.log 2>&1 || true
cat build/sort-mode-tests.txt
grep -q '^Totals: .* 0 failed' build/sort-mode-tests.txt
