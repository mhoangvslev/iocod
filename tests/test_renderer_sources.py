#!/usr/bin/env python3
"""Every renderergl2 source file is part of the renderer.

A file left out of cmake/renderer_gl2.cmake still links, as a shared library, and the
client then fails to load the renderer at startup.  Unit tests compile their own copy,
so they pass all the same.
"""

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

cmake = (ROOT / "cmake" / "renderer_gl2.cmake").read_text(encoding="utf-8")
missing = sorted(p.name for p in (ROOT / "code" / "renderergl2").glob("*.c")
                 if f"renderergl2/{p.name}" not in cmake)

for name in missing:
    print(f"FAIL: code/renderergl2/{name} is not in cmake/renderer_gl2.cmake")
sys.exit(1 if missing else 0)
