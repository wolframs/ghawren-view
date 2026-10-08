#!/bin/sh
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ ! -x "$task_project_dir/build/bin/ghawren-view" ]; then
    printf '%s\n' 'Build Ghawren View first with ./scripts/build-local.sh' >&2
    exit 1
fi
exec "$task_project_dir/build/bin/ghawren-view" --wall "$@"
