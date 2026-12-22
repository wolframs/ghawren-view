#!/bin/sh
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$task_project_dir"

# Unpack only missing headers/import definitions. Keep package state untouched.
task_missing_packages=
for task_package in qt6-multimedia-dev libkf6parts-dev libkf6itemmodels-dev libkf6crash-dev libexiv2-dev; do
    task_status=$(dpkg-query -W -f='${db:Status-Status}' "$task_package" 2>/dev/null || true)
    if [ "$task_status" != installed ]; then
        task_missing_packages="$task_missing_packages $task_package"
    fi
done
if [ -n "$task_missing_packages" ]; then
    mkdir -p build-deps/debs
    (
        cd build-deps/debs
        # The words come exclusively from the fixed package list above.
        apt-get download $task_missing_packages
    )
    python3 - <<'PY'
from pathlib import Path
import subprocess

root = Path('build-deps').resolve()
for package in sorted((root / 'debs').glob('*.deb')):
    subprocess.run(['dpkg-deb', '-x', str(package), str(root)], check=True)

# Relocatable CMake imports expect the corresponding runtime libraries here.
# Link to the installed libraries rather than copying or replacing them.
libdir = root / 'usr/lib/x86_64-linux-gnu'
libdir.mkdir(parents=True, exist_ok=True)
for source in Path('/usr/lib/x86_64-linux-gnu').glob('*.so*'):
    target = libdir / source.name
    if not target.exists() and not target.is_symlink():
        target.symlink_to(source)
PY
fi

set -- -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DGWENVIEW_IMAGEANNOTATOR=OFF -DGWENVIEW_SEMANTICINFO_BACKEND=None
if [ -d build-deps/usr ]; then
    set -- "$@" "-DCMAKE_PREFIX_PATH=$task_project_dir/build-deps/usr"
    for task_component in Qt6Multimedia Qt6MultimediaWidgets; do
        task_config_dir="$task_project_dir/build-deps/usr/lib/x86_64-linux-gnu/cmake/$task_component"
        if [ -d "$task_config_dir" ]; then
            set -- "$@" "-D${task_component}_DIR=$task_config_dir"
        fi
    done
fi
cmake "$@"
cmake --build build --target gwenview videowalltest sortmodetest -j "${GHAWREN_BUILD_JOBS:-6}"
# Only Sort mode's Duplicates needs it, so a failed download is no failed build.
./scripts/fetch-czkawka.sh || printf '%s\n' 'Searching for duplicates will not work until scripts/fetch-czkawka.sh succeeds' >&2
