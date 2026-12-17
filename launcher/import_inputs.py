"""Import launcher inputs without overwriting a player's existing archives."""
import filecmp
import os
from pathlib import Path
import shutil
import tempfile
import zipfile

Path("roms").mkdir(exist_ok=True)
for key, name in {'game': 'rungun2.zip', 'bios': 'konamigx.zip'}.items():
    source = os.environ.get("RG_" + key.upper())
    if not source:
        continue
    target = Path("roms") / name
    if not zipfile.is_zipfile(source):
        raise SystemExit(f"Invalid ZIP for {name}")
    if target.exists():
        if filecmp.cmp(source, target, shallow=False):
            continue
        raise SystemExit(f"Move {target} aside before changing archives")
    with tempfile.TemporaryDirectory(dir="roms") as folder:
        staged = Path(folder) / name
        shutil.copyfile(source, staged)
        os.link(staged, target)
