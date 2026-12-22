#!/bin/sh
# Puts czkawka's command line program beside the built app, where Sort mode's
# Duplicates looks for it. The version and its checksums are pinned here; the
# download is kept in build-deps/.
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$task_project_dir"
task_version=12.0.2
if [ "$(uname -m)" != x86_64 ]; then
    printf '%s\n' "No pinned czkawka build for $(uname -m): put a czkawka_cli $task_version on PATH to search for duplicates" >&2
    exit 1
fi
mkdir -p "build-deps/czkawka/$task_version" build/bin

# fetch NAME SHA256: leaves build-deps/czkawka/VERSION/NAME, verified.
fetch() {
    task_file="build-deps/czkawka/$task_version/$1"
    if [ ! -f "$task_file" ]; then
        curl -fL --retry 3 --silent --show-error -o "$task_file.part" \
            "https://github.com/qarmin/czkawka/releases/download/$task_version/$1"
        mv "$task_file.part" "$task_file"
    fi
    if ! printf '%s  %s\n' "$2" "$task_file" | sha256sum --check --status; then
        rm -f "$task_file"
        printf '%s\n' "$1 does not match its checksum; removed" >&2
        exit 1
    fi
    chmod +x "$task_file"
}

# The full build also reads HEIC and AVIF, given libheif and dav1d.
fetch linux_czkawka_cli_heif_raw_avif_x86_64 b62cf139ba6e0331e4a279d75d0caf5bfa81f16c645fdf0008dc7a830573e05f
if ! "$task_file" --version >/dev/null 2>&1; then
    printf '%s\n' 'libheif or dav1d is missing: using the czkawka build without HEIC and AVIF' >&2
    fetch linux_czkawka_cli_x86_64 61e7e8ac3f42338957ddc0739df653b9df6ff2958cab3b4cce14663b39c40843
    "$task_file" --version >/dev/null
fi
ln -sf "$task_project_dir/$task_file" build/bin/czkawka_cli
printf '%s\n' "czkawka $task_version is ready in build/bin"
