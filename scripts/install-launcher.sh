#!/bin/sh
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)

python3 - "$task_project_dir" <<'PY'
import os
from pathlib import Path
import subprocess
import sys

project = Path(sys.argv[1])
applications = Path(os.environ.get('XDG_DATA_HOME') or Path.home() / '.local/share') / 'applications'
applications.mkdir(parents=True, exist_ok=True)
launcher = applications / 'org.kde.ghawren-view.desktop'


def desktop_string(value):
    return str(value).replace('\\', '\\\\').replace('\n', '\\n').replace('\r', '\\r').replace('\t', '\\t')


def exec_argument(value):
    # Exec quoting is interpreted after desktop-entry string escaping.
    value = str(value).replace('%', '%%')
    for character in ('\\', '"', '`', '$'):
        value = value.replace(character, '\\' + character)
    return desktop_string('"' + value + '"')


launcher.write_text(f'''[Desktop Entry]
Type=Application
Name=Ghawren View
GenericName=Media Browser and Video Wall
Comment=Browse folders while independent video panes keep playing
Exec={exec_argument(project / 'run.sh')} %U
Path={desktop_string(project)}
Icon=gwenview
Terminal=false
StartupNotify=true
StartupWMClass=org.kde.ghawren-view
Categories=Qt;KDE;Graphics;Viewer;
Keywords=Ghawren;Gwenview;Video;Wall;Images;Browse;
''', encoding='utf-8')
subprocess.run(['desktop-file-validate', str(launcher)], check=True)
subprocess.run(['kbuildsycoca6', '--noincremental'], check=True)
print(f'Installed {launcher}')
print('Search for Ghawren View in the KDE app launcher.')
PY
