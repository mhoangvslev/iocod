#!/usr/bin/env python3
"""A loop sound added before cgame's frame is never heard.

CG_DrawActiveFrame starts by clearing the looping sounds, so the client has to add
your machine gun's loop after it has run.  The MG34 was silent when it did not.
"""

import re
import sys
from pathlib import Path

CLIENT = Path(__file__).resolve().parent.parent / "code" / "client"


def body(file, name):
    text = (CLIENT / file).read_text(encoding="utf-8")
    found = re.search(rf"^[a-zA-Z][^\n]*\b{name}\(.*?^}}", text, re.M | re.S)
    return found.group(0) if found else ""


frame = body("cl_cgame.c", "CL_CGameRendering")
cgame = frame.find("CG_DRAW_ACTIVE_FRAME")
loop = frame.find("CL_WeaponLoopSound()")
failures = []
if not 0 <= cgame < loop:
    failures.append("CL_CGameRendering does not add the weapon's loop after cgame's frame")
for name in ("CL_WeaponThink", "CL_WeaponSetViewFov"):
    if "CL_AddLoopAlias" in body("cl_weapon_cod1.c", name):
        failures.append(f"{name} runs before cgame's frame and adds a loop sound")

for failure in failures:
    print("FAIL:", failure)
sys.exit(1 if failures else 0)
