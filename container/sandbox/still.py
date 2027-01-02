#!/usr/bin/env python3
"""Write a pack that stops the first-person weapon's idle sway, for comparing pictures.

    python3 still.py DATA GAME OUT

Both games read the same weapon files, so the same pack stills both. It is made from the
player's own game data when a sandbox starts with --still, and stays inside that sandbox.
"""

import re
import sys
import zipfile
from pathlib import Path

NAME = "zz_parity_still.pk3"  # the later name wins, and stock packs are called pak*
# Not 0: a weapon without sights and with no amount of its own gets a large default.
AMOUNT = re.compile(rb"(\\(?:hipIdleAmount|adsIdleAmount)\\)[^\\]*", re.I)


def quiet(text):
    """A weapon file without idle sway; anything else comes back as it was."""
    if not text.startswith(b"WEAPONFILE"):
        return text
    return AMOUNT.sub(rb"\g<1>0.001", text)


def write(data, game, out):
    """Pack the quietened copy of each weapon the game would load. Returns how many."""
    weapons = {}
    folders = {f.name.lower(): f for f in Path(data).iterdir() if f.is_dir()}
    for folder in dict.fromkeys(("main", game.lower())):
        for pack in sorted(folders.get(folder, Path(data)).glob("*.[pP][kK]3"),
                           key=lambda p: p.name.lower()):
            with zipfile.ZipFile(pack) as z:
                for name in z.namelist():
                    if name.lower().startswith("weapons/") and not name.endswith("/"):
                        weapons[name.lower()] = z.read(name)
    changed = {name: quiet(text) for name, text in weapons.items() if quiet(text) != text}
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, text in sorted(changed.items()):
            z.writestr(name, text)
    return len(changed)


if __name__ == "__main__":
    count = write(*sys.argv[1:])
    print(f"still: {count} weapons")
