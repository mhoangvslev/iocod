#!/usr/bin/env python3
"""How far we are between two snapshots is known before the view is placed.

A view that sits on an entity (a Flak 88, a map's machine gun) blends its aim by
cg.frameInterpolation.  Set after the view, it is the last frame's, and the view
jumps against the gun at every snapshot.
"""

import sys
from pathlib import Path

view = (Path(__file__).resolve().parent.parent / "code" / "cgame" / "cg_view.c").read_text(
    encoding="utf-8")
frame = view[view.index("void CG_DrawActiveFrame("):]
set_at = frame.find("CG_SetFrameInterpolation();")
if set_at < 0 or set_at > frame.index("CG_CalcViewValues();"):
    print("FAIL: cg.frameInterpolation is not set before CG_CalcViewValues")
    sys.exit(1)
