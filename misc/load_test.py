#!/usr/bin/env python3
"""Load stock maps on the dedicated server and fail on script errors or crashes.

Needs a build and your own game data (main/ and, for United Offensive, uo/):

    python misc/load_test.py --data D:/Games/CoD

By default it loads one Call of Duty map and one United Offensive map.

With --players, two server-side test clients also play a dm match on each map (default uo:mp_foy):
they pick teams and weapons, spawn, one shoots the other, the victim respawns, a second kill
reaches the score limit, and both join again after the map restarts. On United Offensive maps the
first shots are fired during a ceasefire, and must do no damage.

With --triggers, a test map script (in a pk3 made for the run) moves a test client into triggers:
on mp_carentan (re) a trigger_multiple and a trigger_use, where it presses use, and on mp_hurtgen
a minefield. Each must raise the "trigger" notify with the player.
"""

import argparse
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

DEFAULT_MAPS = ["main:mp_carentan", "uo:mp_foy"]

FAILURES = [
    r"^error:.*$",                 # script VM errors, which also abort()
    r"^ERROR:.*$",                  # Com_Error
    r"^GSC: (error|compile failed|link failed|no scripts|failed|gametype .* unavailable).*$",
]

# Team menu, then (team response, weapon menu, weapon) per test client, as on mp_foy.
PLAYER_TEAM_MENU = "team_americangerman"
PLAYERS = [("allies", "weapon_american", "m1carbine_mp"),
           ("axis", "weapon_german", "kar98k_mp")]


def player_script(game):
    """Console commands for --players. "wait 1" is one server frame (50 ms)."""
    def join(n):
        team, menu, weapon = PLAYERS[n]
        # One menu response at a time: a second one in the same frame is lost.
        return [f"testclient {n} menu serverinfo_dm close", "wait 10",
                f"testclient {n} menu {PLAYER_TEAM_MENU} {team}", "wait 10",
                f"testclient {n} menu {menu} {weapon}", "wait 30"]

    def status(phase):
        return [f"echo LOADTEST {phase}", "testclient 0 status", "testclient 1 status", "wait 5"]

    def kill(shots=8):
        shot = ["testclient 0 buttons attack", "wait 6", "testclient 0 buttons", "wait 12"]
        return ["testclient 0 goto 1", "testclient 0 aim 1", "wait 20"] + shot * shots

    # the stock dm damage callback drops all shots during a ceasefire
    # (few shots: the clip also has to last for the two kills that follow)
    ceasefire = (["set scr_ceasefire 1", "wait 60"] + kill(3) + status("ceasefire")
                 + ["set scr_ceasefire 0", "wait 60"])

    lines = ["set scr_dm_scorelimit 2"]
    # no rocket launchers lying around: a teleported client picks them up and blows itself up
    lines += [f"set scr_allow_{weapon} 0" for weapon in ("bazooka", "panzerfaust", "panzerschreck")]
    # (a restart in the frame the map loaded is ignored, so wait first)
    lines += ["wait 20", "map_restart 0", "wait 100"]
    for n in range(2):
        lines += ["testclient add", "wait 20"] + join(n)
    # only United Offensive's dm has a ceasefire
    lines += status("spawned") + (ceasefire if game == "uo" else []) + kill() + status("killed")
    # the killcam, then the use button to respawn
    lines += ["wait 100", "testclient 1 buttons use", "wait 10", "testclient 1 buttons", "wait 100"]
    lines += status("respawned") + kill()
    # the score limit: ten seconds of intermission, then the map restarts
    lines += ["wait 300"] + join(0) + join(1) + status("rejoined")
    return "\n".join(lines + ["quit"]) + "\n"


# --triggers replaces the map's script with this; drive() differs per map.
TRIGGER_MAP_SCRIPT = """
main()
{
	level thread watch("trigger_multiple");
	level thread watch("trigger_use");
	level thread watch("trigger_damage");
	level thread drive();
}

watch(class)
{
	triggers = getentarray(class, "classname");
	for(i = 0; i < triggers.size; i++)
		triggers[i] thread report(class);
}

report(class)
{
	for(;;)
	{
		self waittill("trigger", other);
		// a damage trigger may have been set off by no player
		who = "world";
		if(isDefined(other) && isPlayer(other))
			who = other.name;
		if(who != "world" || class == "trigger_damage")
			println("TRIGGERTEST " + class + " " + who);
	}
}

// the first player, once spawned
waitplayer()
{
	for(;;)
	{
		players = getentarray("player", "classname");
		if(players.size && players[0].sessionstate == "playing")
			return players[0];
		wait 0.05;
	}
}

drive()
{
%s}
"""

# map: (gametype, its weapon menu response, triggers that must notify, drive() body)
TRIGGER_MAPS = {
    # a retrieval goal to stand in, then the code book to use
    "mp_carentan": ("re", ("trigger_multiple", "trigger_use"), """
	player = waitplayer();
	touch = getentarray("trigger_multiple", "classname");
	for(i = 0; i < 40; i++)
	{
		player setorigin(touch[0].origin);
		wait 0.05;
	}

	// standing 40 units short of it, for a player looking along +x and down
	use = getentarray("trigger_use", "classname");
	for(;;)
	{
		player setorigin(use[0].origin - (40, 0, -2));
		wait 0.05;
	}
"""),
    # a minefield with spawnflags 7, which has no origin to ask for; the player is held
    # in the air there, so that it never lands
    "mp_hurtgen": ("dm", ("trigger_multiple",), """
	player = waitplayer();
	for(;;)
	{
		player setorigin((6436, 1356, 1000));
		wait 0.05;
	}
"""),
    # the bell tower, which small arms leave alone and a scripted explosion brings down
    "mp_foy": ("dm", ("trigger_damage", "freed_origin"), """
	wait 2;
	radiusDamage((495, -1508, 468), 10, 100, 100);

	// the map's other threads read where it was after one of them deletes it
	wait 2;
	hits = getentarray("trigger_damage", "classname");
	hit = hits[0];
	was = hit.origin;
	hit delete();
	if(hit.origin == was)
		println("TRIGGERTEST freed_origin world");
"""),
}

# maps of --triggers that are not in the base game
TRIGGER_GAMES = {"mp_foy": "uo"}


def trigger_script(gametype):
    """Console commands for --triggers."""
    lines = ["wait 40", "testclient add", "wait 20",
             f"testclient 0 menu serverinfo_{gametype} close", "wait 10",
             f"testclient 0 menu {PLAYER_TEAM_MENU} allies", "wait 10",
             "testclient 0 menu weapon_american m1carbine_mp", "wait 10",
             "testclient 0 look 55 0", "wait 60"]
    lines += ["testclient 0 buttons use", "wait 5", "testclient 0 buttons", "wait 5"] * 20
    return "\n".join(lines + ["testclient 0 status", "quit"]) + "\n"


# --vehicles puts a player short of each parked vehicle in turn, walking at it
VEHICLE_MAP_SCRIPT = """
main()
{
	level thread drive();
}

drive()
{
	for(;;)
	{
		players = getentarray("player", "classname");
		if(players.size && players[0].sessionstate == "playing")
			break;
		wait 0.05;
	}
	player = players[0];

	vehicles = getentarray("script_vehicle", "classname");
	through = 0;
	for(i = 0; i < vehicles.size; i++)
	{
		v = vehicles[i];
		player setorigin(v.origin + (-220, 0, 48));
		// walking along +x at it; a hull stops the player or turns them aside, so that
		// they never come near its origin (sliding past it to one side is not through it)
		inside = false;
		for(t = 0; t < 40; t++)
		{
			wait 0.05;
			dx = player.origin[0] - v.origin[0];
			dy = player.origin[1] - v.origin[1];
			if(dx * dx + dy * dy < 35 * 35)
				inside = true;
		}
		if(inside)
		{
			through++;
			println("VEHICLETEST walked through " + v.origin);
		}
	}
	println("VEHICLETEST through " + through + " of " + vehicles.size);
}
"""


def vehicle_script(game):
    """Console commands for --vehicles."""
    team, menu, weapon = PLAYERS[0]
    lines = ["wait 40", "testclient add", "wait 20",
             "testclient 0 menu serverinfo_dm close", "wait 10",
             f"testclient 0 menu {PLAYER_TEAM_MENU} {team}", "wait 10",
             f"testclient 0 menu {menu} {weapon}", "wait 30",
             "testclient 0 look 0 0", "testclient 0 move 127 0 0",
             "wait 6000", "quit"]
    return "\n".join(lines) + "\n"


def check_vehicles(output):
    """Return what went wrong in a --vehicles run."""
    result = re.search(r"^VEHICLETEST through (\d+) of (\d+)", output, re.M)
    if not result or result.group(2) == "0":
        return ["no vehicle was walked at"]
    return [] if result.group(1) == "0" else [f"walked through {result.group(1)} of {result.group(2)} vehicles"]


def check_triggers(mapname, output):
    """Return what went wrong in a --triggers run."""
    return [f"no trigger notify from a {name}"
            for name in TRIGGER_MAPS[mapname][1]
            if f"TRIGGERTEST {name} testclient0" not in output
            and not (name in ("trigger_damage", "freed_origin") and f"TRIGGERTEST {name} world" in output)]


def check_players(game, output):
    """Return what went wrong in a --players run."""
    phases = {}
    parts = re.split(r"LOADTEST (\w+) *$", output, flags=re.M)
    for name, text in zip(parts[1::2], parts[2::2]):
        phases[name] = text

    def armed(phase, n):
        # after the first kill a client may hold a weapon it picked up
        weapon = PLAYERS[n][2] if phase == "spawned" else "(?!none )\\S+"
        return re.search(rf"testclient {n}: team \d+ pm_type 0 health [1-9]\d* "
                         rf"weapon {weapon} ", phases.get(phase, ""))

    problems = []
    # a client can lose health to a fall as it spawns, so compare with what it had then
    def health(phase):
        status = re.search(r"testclient 1: team \d+ pm_type 0 health (\d+) ", phases.get(phase, ""))
        return status and int(status.group(1))

    if game == "uo" and (health("ceasefire") is None or health("ceasefire") != health("spawned")):
        problems.append("shots hurt during a ceasefire: the damage callback was not obeyed")
    for phase in ("spawned", "respawned", "rejoined"):
        problems += [f"test client {n} not alive with a weapon when {phase}"
                     for n in range(2) if not armed(phase, n)]
    kills = len(re.findall(r"^Kill: \d+ \d+ \d+: testclient0 killed testclient1 ", output, re.M))
    if kills < 2:
        problems.append(f"{kills} kills, wanted 2")
    # one start, one for the weapon cvars, one for the score limit
    if len(re.findall(r"^\W*InitGame: ", output, re.M)) < 3:
        problems.append("the score limit did not restart the map")
    return problems


def free_udp_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def find_one(directory, pattern):
    matches = sorted(directory.glob(pattern))
    if not matches:
        sys.exit(f"load_test: no {pattern} in {directory}; build first")
    return matches[0]


def load(args, game, mapname):
    """Run one map and return (list of problems, full output)."""
    build = Path(args.build).resolve()
    server = find_one(build, "iocod-ded*")
    with tempfile.TemporaryDirectory(prefix="iocod-load-") as home:
        for folder in {"main", game}:
            (Path(home) / folder).mkdir(exist_ok=True)
            for module in (build / "main").glob("qagame*"):
                if module.suffix in (".dll", ".so", ".dylib"):
                    shutil.copy(module, Path(home) / folder)

        gametype = TRIGGER_MAPS[mapname][0] if args.triggers else args.gametype
        command = [
            str(server),
            "+set", "dedicated", "1",
            "+set", "net_ip", "127.0.0.1",
            "+set", "net_port", str(free_udp_port()),
            "+set", "fs_basepath", Path(args.data).resolve().as_posix(),
            "+set", "fs_homepath", Path(home).as_posix(),
            "+set", "vm_game", "0",
            "+set", "g_gametype", gametype,
        ]
        if game != "main":
            command += ["+set", "fs_game", game]
        command += ["+map", mapname]
        if args.triggers:
            with zipfile.ZipFile(Path(home) / game / "zz_triggertest.pk3", "w") as pk3:
                pk3.writestr(f"maps/mp/{mapname}.gsc",
                             TRIGGER_MAP_SCRIPT % TRIGGER_MAPS[mapname][2].lstrip("\n"))
            (Path(home) / game / "loadtest_triggers.cfg").write_text(trigger_script(gametype), encoding="ascii")
            command += ["+exec", "loadtest_triggers.cfg"]
        elif args.vehicles:
            with zipfile.ZipFile(Path(home) / game / "zz_vehicletest.pk3", "w") as pk3:
                pk3.writestr(f"maps/mp/{mapname}.gsc", VEHICLE_MAP_SCRIPT)
            (Path(home) / game / "loadtest_vehicles.cfg").write_text(vehicle_script(game), encoding="ascii")
            command += ["+exec", "loadtest_vehicles.cfg"]
        elif args.players:
            (Path(home) / game / "loadtest_players.cfg").write_text(player_script(game), encoding="ascii")
            command += ["+exec", "loadtest_players.cfg"]
        else:
            command += ["+wait", str(args.wait), "+quit"]

        try:
            result = subprocess.run(
                command, cwd=build, timeout=args.timeout,
                stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT)
        except subprocess.TimeoutExpired as expired:
            output = (expired.stdout or b"").decode("utf-8", "replace")
            return [f"timed out after {args.timeout}s"], output

    output = result.stdout.decode("utf-8", "replace").replace("\r\n", "\n")
    output = re.sub(r"\x1b\[[0-9;]*m", "", output)  # the script VM colours its errors
    problems = []
    if result.returncode != 0:
        problems.append(f"server exited with code {result.returncode}")
    for pattern in FAILURES:
        problems += [m.group(0) for m in re.finditer(pattern, output, re.M)]
    if "GSC: scripting active" not in output:
        problems.append("scripting never started")
    frames = server_frames(output)
    if frames is None:
        problems.append("game module never shut down cleanly")
    elif frames < args.min_frames:
        problems.append(f"only {frames} server frames, wanted {args.min_frames}")
    if args.players:
        problems += check_players(game, output)
    if args.triggers:
        problems += check_triggers(mapname, output)
    if args.vehicles:
        problems += check_vehicles(output)
    return problems, output


def server_frames(output):
    """Server frames run, over all restarts of the game module, or None."""
    counts = re.findall(r"^Frames run: (\d+)$", output, re.M)
    return sum(map(int, counts)) if counts else None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--data", required=True, help="folder holding main/ and uo/")
    parser.add_argument("--build", default="build/Release", help="folder with iocod-ded")
    parser.add_argument("--gametype", default="dm")
    parser.add_argument("--wait", type=int, default=600, help="engine frames to wait before quit")
    parser.add_argument("--min-frames", type=int, default=200, help="server game frames required")
    parser.add_argument("--timeout", type=int, help="seconds per map (180, or 600 with --vehicles)")
    parser.add_argument("--logs", help="folder to keep each map's output in")
    parser.add_argument("--players", action="store_true", help="play a dm match with two test clients")
    parser.add_argument("--triggers", action="store_true", help="check the trigger notify on mp_carentan, mp_hurtgen and uo mp_foy")
    parser.add_argument("--vehicles", action="store_true", help="walk a test client into each parked vehicle (uo mp_foy)")
    parser.add_argument("maps", nargs="*", help="game:map, e.g. uo:mp_foy")
    args = parser.parse_args()
    if args.timeout is None:
        # the vehicle walks alone take five minutes
        args.timeout = 600 if args.vehicles else 180
    if args.players and args.gametype != "dm":
        parser.error("--players only knows the dm menus")
    if args.triggers:
        args.maps = [f"{TRIGGER_GAMES.get(name, 'main')}:{name}" for name in TRIGGER_MAPS]
    if not args.maps:
        args.maps = ["uo:mp_foy"] if args.players or args.vehicles else DEFAULT_MAPS

    sys.stdout.reconfigure(errors="replace")
    failed = 0
    for entry in args.maps:
        game, _, mapname = entry.rpartition(":")
        game = game or "main"
        problems, output = load(args, game, mapname)
        if args.logs:
            Path(args.logs).mkdir(parents=True, exist_ok=True)
            (Path(args.logs) / f"{game}_{mapname}_{args.gametype}.log").write_text(output, encoding="utf-8")

        frames = server_frames(output)
        missing = len(re.findall(r"^GSC: builtin ", output, re.M))
        print(f"{'FAIL' if problems else 'PASS'} {game}:{mapname}  "
              f"frames={'?' if frames is None else frames} missing_builtins={missing}")
        for problem in problems[:10]:
            print(f"    {problem}")
        if problems:
            failed += 1
            print("    --- last output ---")
            for line in output.splitlines()[-25:]:
                print(f"    {line}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
