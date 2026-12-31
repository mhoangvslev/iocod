#!/usr/bin/env python3
"""Run iocod, or the stock game, in a Docker container instead of on your desktop.

    python container/sandbox/sandbox.py up NAME --data D:/Games/CoD --map mp_foy
    python container/sandbox/sandbox.py shot NAME shot.png
    python container/sandbox/sandbox.py key NAME Escape
    python container/sandbox/sandbox.py down NAME

See README.md in this folder.
"""

import argparse
import os
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
CONTAINER = HERE.parent
BUILDER = "iocod/builder.24_04"
SANDBOX = "iocod/sandbox"
RETAIL = "iocod/sandbox-retail"
LABEL = "iocod.sandbox"
PIPE = "sandbox.pipe"
# The host GPU as Docker Desktop's WSL2 machine shows it, drawn with Mesa's Direct3D 12 driver.
GPU = ["--device", "/dev/dxg", "-v", "/usr/lib/wsl:/usr/lib/wsl:ro",
       "-e", "LD_LIBRARY_PATH=/usr/lib/wsl/lib", "-e", "GALLIUM_DRIVER=d3d12"]


def docker(*args, check=True, **kwargs):
    result = subprocess.run(["docker", *args], **kwargs)
    if check and result.returncode:
        sys.exit(f"sandbox: docker {args[0]} failed ({result.returncode})")
    return result


def container(name):
    return f"iocod-sb-{name}"


def volumes(name):
    return f"iocod-sb-{name}-build", f"iocod-sb-{name}-session"


def mount(source, target, readonly=False):
    spec = f"type={'bind' if os.path.isabs(source) else 'volume'},src={source},dst={target}"
    return ["--mount", spec + (",readonly" if readonly else "")]


def in_box(name, *command, **kwargs):
    return docker("exec", "-e", "DISPLAY=:99", container(name), *command, **kwargs)


def running(name):
    result = docker("inspect", "-f", "{{.State.Running}}", container(name),
                    check=False, capture_output=True, text=True)
    return result.stdout.strip() == "true"


def mode_of(name):
    fmt = '{{index .Config.Labels "%s"}}' % LABEL
    return docker("inspect", "-f", fmt, container(name), capture_output=True, text=True).stdout.strip()


def build_iocod(name, source):
    docker("build", "-q", "-t", BUILDER, str(CONTAINER / "dev" / "x86_64" / "24.04"))
    docker("run", "--rm", *mount(str(source), "/src", True), *mount(volumes(name)[0], "/build"),
           BUILDER, "sh", "-c",
           "cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release >/build/configure.log "
           "&& cmake --build /build")


def up(args, extra):
    if running(args.name):
        sys.exit(f"sandbox: {args.name} is already running; 'down' it first")
    docker("rm", "-f", container(args.name), check=False, capture_output=True)

    data = args.data or os.environ.get("IOCOD_RETAIL" if args.mode == "retail" else "IOCOD_DATA")
    if not data or not Path(data).is_dir():
        sys.exit("sandbox: give the game folder with --data (or IOCOD_DATA, IOCOD_RETAIL)")

    if args.gpu and args.mode != "client":
        sys.exit("sandbox: --gpu is for the client mode only")
    docker("build", "-q", "-t", SANDBOX, str(HERE))
    options = ["-d", "--name", container(args.name), "--label", f"{LABEL}={args.mode}",
               "--init", "--shm-size", "512m", "-e", f"SANDBOX_RES={args.res}",
               *mount(str(Path(data).resolve()), "/data", True),
               *mount(volumes(args.name)[1], "/session")]

    if args.watch:
        options += ["-p", "127.0.0.1::6080", "-e", "SANDBOX_WATCH=1"]
    else:
        options += ["--network", "none"]

    if args.gpu:
        options += GPU

    width, height = args.res.split("x")
    if args.mode == "retail":
        docker("build", "-q", "-t", RETAIL, str(HERE / "retail"))
        image = RETAIL
        engine = ["+set", "r_fullscreen", "0", "+set", "r_mode", "-1",
                  "+set", "r_customwidth", width, "+set", "r_customheight", height,
                  "+set", "logfile", "2"]
    else:
        build_iocod(args.name, Path(args.source).resolve())
        image = SANDBOX
        options += mount(volumes(args.name)[0], "/build", True)
        engine = ["+set", "com_pipefile", PIPE, "+set", "vm_game", "0",
                  "+set", "logfile", "2"]
        if args.mode == "client":
            engine += ["+set", "vm_cgame", "0", "+set", "vm_ui", "0",
                       "+set", "r_fullscreen", "0", "+set", "r_mode", "-1",
                       "+set", "r_customwidth", width, "+set", "r_customheight", height,
                       "+set", "in_nograb", "1", "+set", "com_maxfps", "60"]
        else:
            engine += ["+set", "dedicated", "1"]

    if args.game != "main":
        engine += ["+set", "fs_game", args.game]
    engine += ["+set", "g_gametype", args.gametype]
    engine += extra
    if args.map:
        engine += ["+devmap", args.map]

    docker("run", *options, image, args.mode, *engine, stdout=subprocess.DEVNULL)
    time.sleep(args.settle)
    if not running(args.name):
        docker("logs", "--tail", "40", container(args.name), check=False)
        sys.exit("sandbox: the game exited")
    print(f"up: {args.name} ({args.mode})")
    if args.watch:
        port = docker("port", container(args.name), "6080", capture_output=True, text=True).stdout
        print(f"watch: http://{port.strip().splitlines()[0]}/vnc.html")


def console(name, command):
    """Run an engine console command through com_pipefile."""
    if mode_of(name) == "retail":
        sys.exit("sandbox: the stock game has no console pipe; open its console with 'key' and 'type'")
    in_box(name, "sh", "-c",
           'pipe=$(find /session/home -name "$1" -type p | head -n1); '
           '[ -n "$pipe" ] || exit 1; printf "%s\\n" "$2" > "$pipe"',
           "sh", PIPE, command)


def down(name):
    docker("rm", "-f", container(name), check=False, capture_output=True)
    docker("volume", "rm", "-f", *volumes(name), check=False, capture_output=True)
    print(f"down: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)

    def add(command, help_text, named=True):
        sub = commands.add_parser(command, help=help_text)
        if named:
            sub.add_argument("name")
        return sub

    sub = add("up", "start a sandbox; further +set arguments go to the engine")
    sub.add_argument("--mode", choices=("client", "server", "retail"), default="client")
    sub.add_argument("--data", help="folder holding main/ and uo/; for retail, the stock install")
    sub.add_argument("--source", default=str(CONTAINER.parent), help="iocod checkout to build")
    sub.add_argument("--game", default="uo", choices=("main", "uo"))
    sub.add_argument("--map", help="map to load with devmap; without it you get the menu")
    sub.add_argument("--gametype", default="dm")
    sub.add_argument("--res", default="1280x720")
    sub.add_argument("--watch", action="store_true", help="view it in a browser (noVNC on localhost)")
    sub.add_argument("--gpu", action="store_true", help="draw on the host GPU (Docker Desktop with WSL2)")
    sub.add_argument("--settle", type=float, default=5, help="seconds to wait before checking it runs")

    add("down", "remove the sandbox and everything it wrote")
    add("list", "list sandboxes", named=False)
    add("logs", "print the game's output").add_argument("--tail", default="200")
    add("cmd", "run a console command (iocod only)").add_argument("text")
    add("shot", "save a screenshot").add_argument("file")
    add("key", "press keys, e.g. Escape or w").add_argument("keys", nargs="+")
    sub = add("hold", "hold a key down for some seconds")
    sub.add_argument("key")
    sub.add_argument("seconds", type=float)
    add("type", "type text").add_argument("text")
    sub = add("click", "click at a position")
    sub.add_argument("x", type=int)
    sub.add_argument("y", type=int)
    sub = add("look", "move the mouse by an offset")
    sub.add_argument("dx", type=int)
    sub.add_argument("dy", type=int)

    args, extra = parser.parse_known_args()
    if extra and args.command != "up":
        parser.error(f"unknown arguments: {' '.join(extra)}")

    if args.command == "up":
        up(args, extra)
    elif args.command == "down":
        down(args.name)
    elif args.command == "list":
        docker("ps", "-a", "--filter", f"label={LABEL}", "--format",
               "table {{.Names}}\t{{.Status}}")
    elif args.command == "logs":
        docker("logs", "--tail", args.tail, container(args.name))
    elif args.command == "cmd":
        console(args.name, args.text)
    elif args.command == "shot":
        with open(args.file, "wb") as out:
            in_box(args.name, "import", "-window", "root", "png:-", stdout=out)
        print(args.file)
    elif args.command == "key":
        for key in args.keys:
            in_box(args.name, "sh", "-c", 'xdotool keydown "$1"; sleep 0.1; xdotool keyup "$1"', "sh", key)
    elif args.command == "hold":
        in_box(args.name, "sh", "-c", 'xdotool keydown "$1"; sleep "$2"; xdotool keyup "$1"',
               "sh", args.key, str(args.seconds))
    elif args.command == "type":
        in_box(args.name, "xdotool", "type", "--delay", "50", "--", args.text)
    elif args.command == "click":
        in_box(args.name, "sh", "-c",
               'xdotool mousemove "$1" "$2"; sleep 0.1; xdotool mousedown 1; sleep 0.1; xdotool mouseup 1',
               "sh", str(args.x), str(args.y))
    elif args.command == "look":
        in_box(args.name, "xdotool", "mousemove_relative", "--", str(args.dx), str(args.dy))


if __name__ == "__main__":
    main()
