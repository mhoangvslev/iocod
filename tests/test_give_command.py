#!/usr/bin/env python3
"""`give <weapon>` must fill a server slot: the client must not take the command."""
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent / "code"
client = (root / "client/cl_weapon_cod1.c").read_text(encoding="utf-8")
server = (root / "game/g_cmds.c").read_text(encoding="utf-8")
cod = server[server.index("Cmd_Give_f — CoD1"):server.index("Cmd_Take_f — CoD1")]

fail = []
if re.search(r'Cmd_AddCommand\(\s*"give"', client):
    fail.append("the client takes `give` before the server sees it")
if "G_Scr_GiveWeaponInHand" not in cod:
    fail.append("the server's `give` does not fill a weapon slot")
print("\n".join(fail))
sys.exit(bool(fail))
