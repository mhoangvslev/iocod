#!/usr/bin/env python3
"""Scripts' getTime is in milliseconds, as in the stock game.

The stock scripts size the capture bar of an empty jeep or tank from it
("(gettime() - start) / (time * 1000)"); in seconds the bar never grows.
"""

import re
import sys
from pathlib import Path

scr = (Path(__file__).resolve().parent.parent / "code" / "game" / "g_scr.c").read_text(
    encoding="utf-8")
body = re.search(r"^static int GScr_Fn_GetTime\(.*?^}", scr, re.M | re.S).group(0)
if not re.search(r"gsc_add_int\(\s*ctx,\s*level\.time\s*\)", body):
    print("FAIL: gettime does not return level.time in milliseconds")
    sys.exit(1)
