#!/bin/sh
# Walk the wall's browser through folders on the current desktop and report
# every stretch in which the window stopped responding.
# Usage: scripts/measure-navigation.sh FOLDER... (visited in order, 8 s each)
# Uses your real settings and an empty thumbnail cache, removed afterwards.
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "$#" -lt 1 ]; then
    printf '%s\n' "Usage: $0 FOLDER..." >&2
    exit 2
fi
cmake --build "$task_project_dir/build" --target wallnavstall -j "${GHAWREN_BUILD_JOBS:-6}" >/dev/null
task_cache_dir=$(mktemp -d)
task_log=$(mktemp)
trap 'rm -rf "$task_cache_dir" "$task_log"' EXIT
env GHAWREN_STALL_LOG="${GHAWREN_STALL_LOG:-80}" XDG_CACHE_HOME="$task_cache_dir" \
    "$task_project_dir/build/bin/wallnavstall" "${GHAWREN_DWELL_SECONDS:-8}" "$@" 2>"$task_log" || true
grep -E '^\[nav\]|ms without events' "$task_log" || true
if [ -n "${GHAWREN_STALL_STACKS:-}" ]; then
    cp "$task_log" "$GHAWREN_STALL_STACKS"
    printf '%s\n' "Full log with stacks: $GHAWREN_STALL_STACKS"
fi
