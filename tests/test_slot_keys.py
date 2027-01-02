#!/usr/bin/env python3
"""Every slot command must ignore the weapon already selected."""
import pathlib
import sys

source = pathlib.Path(__file__).resolve().parent.parent / "code/game/g_cmds.c"
server = source.read_text(encoding="utf-8")

fail = []
for name in ("Cmd_WeapSlot_f", "Cmd_WeaponSlot_f"):
    start = server.index("static void %s(" % name)
    body = server[start:server.index("\n}\n", start)]
    if "G_SelectsSlot" not in body:
        fail.append(name + " raises the weapon in hand again")
print("\n".join(fail))
sys.exit(bool(fail))
