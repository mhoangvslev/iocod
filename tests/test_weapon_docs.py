#!/usr/bin/env python3
"""docs/weapon-files.md says of each attribute whether iocod reads and uses it: check it."""
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent
PARSER = root / "code/qcommon/bg_weapon_cod1.c"
DOC = root / "docs/weapon-files.md"

parser = PARSER.read_text(errors="replace")
keys = {k.lower() for k in re.findall(r'Q_stricmp\( key, "(\w+)"', parser)}
keys |= {k.lower() for k in re.findall(r"\bW[A-Z]+\(\s*(\w+)\s*\)", parser)}

code = "".join(p.read_text(errors="replace") for p in sorted((root / "code").rglob("*.c")))
# bg_kick_cod1.c picks the hip or the sights field by name
for name in re.findall(r"\bBLEND\(\s*(\w+)\s*\)", code):
    code += " .hip%s .ads%s" % (name, name)

rows = parsed = used = 0
wrong = []
for line in DOC.read_text().splitlines():
    m = re.match(r"\| `(\w+)` \|([^|]*)\|([^|]*)\|", line)
    if not m:
        continue
    name = m.group(1)
    rows += 1
    is_parsed = name.lower() in keys
    is_used = is_parsed and bool(re.search(r"(\.|->)%s\b" % name, code))
    parsed += is_parsed
    used += is_used
    said = (m.group(2).strip() == "yes", m.group(3).strip() == "yes")
    if said != (is_parsed, is_used):
        wrong.append("%s: parsed %s, used %s" % (name, is_parsed, is_used))

totals = "Totals: %d attributes, %d parsed, %d used." % (rows, parsed, used)
if totals not in DOC.read_text():
    wrong.append("totals should read: " + totals)
print("\n".join(wrong))
sys.exit(1 if wrong else 0)
