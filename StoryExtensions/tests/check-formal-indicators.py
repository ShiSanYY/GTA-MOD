"""Read-only check of the launcher's AutoIndicators installation. Use --log after starting the game."""
import configparser
import hashlib
import json
import os
from pathlib import Path
import sys

config = Path(os.environ['APPDATA']) / 'app.skuza.vodka/launcher-config.json'
exe = Path(json.loads(config.read_text('utf-8-sig'))['paths']['larpExe'])
root = exe.parent
if exe != Path(r'E:\GTA\VODKA\vodka.exe') or not exe.is_file():
    sys.exit(f'Check launcher path: {exe}')
plugin = root / 'plugins/AutoIndicators.asi'
ini = root / 'plugins/AutoIndicators/AutoIndicators.ini'
for path in (root / 'vise_core.dll', plugin, ini):
    if not path.is_file():
        sys.exit(f'Missing from launcher runtime: {path}')
if hashlib.sha256(plugin.read_bytes()).hexdigest() != 'fae1687c270fabb74a4e531986cdc0abed006964f4de57a055e0c2083464d4cd':
    sys.exit('AutoIndicators build changed. Review the new version before updating this check.')
cfg = configparser.ConfigParser(interpolation=None)
cfg.read(ini, encoding='utf-8-sig')
if not cfg.getboolean('AutoIndicators', 'Enabled', fallback=False):
    sys.exit(f'Disabled in {ini}')
print(f'PASS installed and enabled in {root}')
if '--log' in sys.argv:
    log = root / 'vise.log'
    # Windows file copies preserve source modification time. Include creation time at destination.
    file_info = plugin.stat()
    installed = max(file_info.st_mtime, getattr(file_info, 'st_birthtime', file_info.st_ctime))
    if not log.exists() or log.stat().st_mtime < installed:
        print('PENDING: no formal launch logged since installation.')
        sys.exit(2)
    latest = log.read_text('utf8', errors='replace').rsplit('vise_core bootstrap started', 1)[-1]
    lines = [s for s in latest.splitlines() if 'AutoIndicators' in s]
    print(*lines, sep='\n')
    if not any('AutoIndicators 1.0.2 loaded' in s for s in lines) or any('turned off:' in s for s in lines):
        sys.exit('Initialization missing or native call failed.')
    print('PASS startup log. Driving behavior requires an in-game check.')
