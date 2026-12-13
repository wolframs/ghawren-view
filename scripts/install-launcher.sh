#!/bin/sh
set -eu
task_project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)

python3 - "$task_project_dir" <<'PY'
import os
from pathlib import Path
import subprocess
import sys
import tempfile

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


entry = f'''[Desktop Entry]
Type=Application
Name=Ghawren View
GenericName=Media Browser and Video Wall
Comment=Browse folders while independent video panes keep playing
Exec={exec_argument(project / 'run.sh')} %U
Path={desktop_string(project)}
Icon={desktop_string(project / 'app/ghawren-view.svg')}
Terminal=false
StartupNotify=true
StartupWMClass=org.kde.ghawren-view
Categories=Qt;KDE;Graphics;Viewer;
Keywords=Ghawren;Gwenview;Video;Wall;Images;Browse;Sort;
Actions=sort;

[Desktop Action sort]
Name=Sort Folders
Exec={exec_argument(project / 'run.sh')} --sort
'''
with tempfile.NamedTemporaryFile(mode='w', encoding='utf-8', suffix='.desktop', dir=applications, delete=False) as staged:
    staged.write(entry)
    staged_path = Path(staged.name)
try:
    subprocess.run(['desktop-file-validate', str(staged_path)], check=True)
    staged_path.chmod(0o644)
    staged_path.replace(launcher)
finally:
    staged_path.unlink(missing_ok=True)
subprocess.run(['kbuildsycoca6', '--noincremental'], check=True)
print(f'Installed {launcher}')
print('Search for Ghawren View in the KDE app launcher.')
PY
