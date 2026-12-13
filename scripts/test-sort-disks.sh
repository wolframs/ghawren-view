#!/bin/sh
# Sort mode moving a large file between two disks: what greys out, what is
# refused meanwhile, Stop, Undo, the trash there, and the wall following.
# Usage: scripts/test-sort-disks.sh FROM_FOLDER TO_FOLDER [MEGABYTES]
# Both folders must be on different file systems. The check writes a file of
# MEGABYTES (4096) into a temporary folder in FROM_FOLDER and removes all it
# made; a file it trashes comes back by Undo. Trashing on a disk without a
# .Trash-1000 folder makes one there, as any KDE app would.
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "$#" -lt 2 ] || [ ! -d "$1" ] || [ ! -d "$2" ]; then
    printf '%s\n' "Usage: $0 FROM_FOLDER TO_FOLDER [MEGABYTES]" >&2
    exit 1
fi
if [ "$(stat -c %d "$1")" = "$(stat -c %d "$2")" ]; then
    printf '%s\n' "$1 and $2 are on the same file system; the move would be a rename." >&2
    exit 1
fi
trap '"$task_project_dir/scripts/reap-test-daemons.sh"' EXIT
cd "$task_project_dir"
cmake --build build --target sortmodetest -j "${GHAWREN_BUILD_JOBS:-6}"
mkdir -p build/sort-test-state/config build/sort-test-state/data build/sort-test-state/cache
rm -rf build/sort-test-state/tmp
mkdir -p build/sort-test-state/tmp
env QTEST_FUNCTION_TIMEOUT=900000 QT_QPA_PLATFORM=xcb QT_MEDIA_BACKEND=ffmpeg QT_FFMPEG_DECODING_HW_DEVICE_TYPES= \
    XDG_CONFIG_HOME="$task_project_dir/build/sort-test-state/config" \
    XDG_DATA_HOME="$task_project_dir/build/sort-test-state/data" \
    XDG_CACHE_HOME="$task_project_dir/build/sort-test-state/cache" \
    TMPDIR="$task_project_dir/build/sort-test-state/tmp" \
    GHAWREN_SORT_SLOW_FROM="$1" GHAWREN_SORT_SLOW_TO="$2" GHAWREN_SORT_SLOW_MB="${3:-4096}" \
    dbus-run-session -- xvfb-run -a -s '-screen 0 1600x1000x24' \
    build/bin/sortmodetest slowMoveBetweenDisks -o build/sort-disk-tests.txt,txt \
    > build/sort-disk-tests-runtime.log 2>&1 || true
cat build/sort-disk-tests.txt
grep -q '^Totals: .* 0 failed' build/sort-disk-tests.txt
