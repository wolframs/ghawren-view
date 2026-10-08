#!/bin/sh
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ ! -x "$task_project_dir/build/bin/ghawren-view" ]; then
    printf '%s\n' 'Build Ghawren View first with ./scripts/build-local.sh' >&2
    exit 1
fi
if [ "$#" -eq 0 ]; then
    if command -v xdg-user-dir >/dev/null 2>&1; then
        set -- "$(xdg-user-dir PICTURES)"
    else
        set -- "$HOME/Pictures"
    fi
fi
exec "$task_project_dir/build/bin/ghawren-view" --wall "$@"
