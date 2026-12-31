#!/usr/bin/env python3
"""Load stock maps on the dedicated server and fail on script errors or crashes.

Needs a build and your own game data (main/ and, for United Offensive, uo/):

    python misc/load_test.py --data D:/Games/CoD

By default it loads one Call of Duty map and one United Offensive map.
"""

import argparse
import re
import shutil
import socket
import subprocess
import sys
import tempfile
from pathlib import Path

DEFAULT_MAPS = ["main:mp_carentan", "uo:mp_foy"]

FAILURES = [
    r"^error:.*$",                 # script VM errors, which also abort()
    r"^ERROR:.*$",                  # Com_Error
    r"^GSC: (error|compile failed|link failed|no scripts|failed|gametype .* unavailable).*$",
]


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

        command = [
            str(server),
            "+set", "dedicated", "1",
            "+set", "net_ip", "127.0.0.1",
            "+set", "net_port", str(free_udp_port()),
            "+set", "fs_basepath", Path(args.data).resolve().as_posix(),
            "+set", "fs_homepath", Path(home).as_posix(),
            "+set", "vm_game", "0",
            "+set", "g_gametype", args.gametype,
        ]
        if game != "main":
            command += ["+set", "fs_game", game]
        command += ["+map", mapname, "+wait", str(args.wait), "+quit"]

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
    frames = re.search(r"^Frames run: (\d+)$", output, re.M)
    if not frames:
        problems.append("game module never shut down cleanly")
    elif int(frames.group(1)) < args.min_frames:
        problems.append(f"only {frames.group(1)} server frames, wanted {args.min_frames}")
    return problems, output


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--data", required=True, help="folder holding main/ and uo/")
    parser.add_argument("--build", default="build/Release", help="folder with iocod-ded")
    parser.add_argument("--gametype", default="dm")
    parser.add_argument("--wait", type=int, default=600, help="engine frames to wait before quit")
    parser.add_argument("--min-frames", type=int, default=200, help="server game frames required")
    parser.add_argument("--timeout", type=int, default=180, help="seconds per map")
    parser.add_argument("--logs", help="folder to keep each map's output in")
    parser.add_argument("maps", nargs="*", default=DEFAULT_MAPS, help="game:map, e.g. uo:mp_foy")
    args = parser.parse_args()

    sys.stdout.reconfigure(errors="replace")
    failed = 0
    for entry in args.maps:
        game, _, mapname = entry.rpartition(":")
        game = game or "main"
        problems, output = load(args, game, mapname)
        if args.logs:
            Path(args.logs).mkdir(parents=True, exist_ok=True)
            (Path(args.logs) / f"{game}_{mapname}_{args.gametype}.log").write_text(output, encoding="utf-8")

        frames = re.search(r"^Frames run: (\d+)$", output, re.M)
        missing = len(re.findall(r"^GSC: builtin ", output, re.M))
        print(f"{'FAIL' if problems else 'PASS'} {game}:{mapname}  "
              f"frames={frames.group(1) if frames else '?'} missing_builtins={missing}")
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
