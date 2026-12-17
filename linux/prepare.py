"""Rebuild private GX data from the local player archives."""
from pathlib import Path
from build_native import assemble, PRIVATE
from prepare_graphics import prepare

PRIVATE.mkdir(exist_ok=True)
assemble(Path('roms'))
prepare(Path('roms'))
