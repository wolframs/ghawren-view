#!/bin/sh
# Session daemons that D-Bus starts for a test run (ksecretd and friends)
# outlive dbus-run-session. Stop the ones whose environment points into this
# checkout's build directory; anything belonging to the desktop is untouched.
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
for task_pid in $(pgrep -u "$(id -u)" -x 'ksecretd|kwalletd6|kded6|kiod6|kioworker' 2>/dev/null || true); do
    if tr '\0' '\n' < "/proc/$task_pid/environ" 2>/dev/null | grep -q "^XDG_[A-Z]*_HOME=$task_project_dir/build/"; then
        kill "$task_pid" 2>/dev/null || true
    fi
done
