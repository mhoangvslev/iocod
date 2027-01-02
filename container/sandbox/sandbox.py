#!/usr/bin/env python3
"""Run iocod, or the stock game, in a Docker container instead of on your desktop.

    python container/sandbox/sandbox.py up NAME --data D:/Games/CoD --map mp_foy
    python container/sandbox/sandbox.py shot NAME shot.png
    python container/sandbox/sandbox.py key NAME Escape
    python container/sandbox/sandbox.py down NAME

See README.md in this folder.
"""

import argparse
import hashlib
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
CONTAINER = HERE.parent
BUILDER = "iocod/builder.24_04"
SANDBOX = "iocod/sandbox"
RETAIL = "iocod/sandbox-retail"
LABEL = "iocod.sandbox"
DATA_LABEL = "iocod.sandbox.data"
BUILD_LABEL = "iocod.sandbox.build"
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


def session_volume(name):
    return f"iocod-sb-{name}-session"


def build_volume(source):
    """One build per checkout, shared by its sandboxes."""
    return "iocod-build-" + hashlib.sha1(os.path.normcase(str(source)).encode()).hexdigest()[:12]


def data_volume(name):
    return f"iocod-data-{name}"


def volume_exists(volume):
    return not docker("volume", "inspect", volume, check=False, capture_output=True).returncode


def volumes_labelled(label):
    return docker("volume", "ls", "-q", "--filter", f"label={label}",
                  capture_output=True, text=True).stdout.split()


def game_data(data):
    """What to mount at /data: a folder, or a volume made by 'import'."""
    if Path(data).is_dir():
        return str(Path(data).resolve())
    if volume_exists(data_volume(data)):
        return data_volume(data)
    sys.exit(f"sandbox: {data} is neither a folder nor an imported volume")


def image_tag(folder):
    """The sandbox image of one checkout, named after what goes into it."""
    parts = sorted(p for p in Path(folder).iterdir() if p.name in ("Dockerfile", "entrypoint.sh", "still.py"))
    digest = hashlib.sha1(b"".join(p.name.encode() + p.read_bytes() for p in parts))
    return f"{SANDBOX}:{digest.hexdigest()[:12]}"


def build_image():
    """Build it, also under the plain name, and return the name that stays this checkout's."""
    tag = image_tag(HERE)
    docker("build", "-q", "-t", SANDBOX, "-t", tag, str(HERE), stdout=subprocess.DEVNULL)
    return tag


def import_data(name, source):
    if not Path(source).is_dir():
        sys.exit(f"sandbox: {source} is not a folder")
    volume = data_volume(name)
    if volume_exists(volume):
        sys.exit(f"sandbox: {name} is already imported; 'forget {name}' first")
    image = build_image()
    docker("volume", "create", "--label", DATA_LABEL, volume, stdout=subprocess.DEVNULL)
    result = docker("run", "--rm", "--network", "none", *mount(str(Path(source).resolve()), "/from", True),
                    *mount(volume, "/data"), "--entrypoint", "cp", image, "-a", "/from/.", "/data/",
                    check=False)
    if result.returncode:
        docker("volume", "rm", "-f", volume, check=False, capture_output=True)
        sys.exit("sandbox: the copy failed")
    print(f"imported: {name} (use --data {name})")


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


def build_iocod(source):
    docker("build", "-q", "-t", BUILDER, str(CONTAINER / "dev" / "x86_64" / "24.04"),
           stdout=subprocess.DEVNULL)
    volume = build_volume(source)
    docker("volume", "create", "--label", BUILD_LABEL, volume, stdout=subprocess.DEVNULL)
    git = []
    if (source / ".git").is_file():
        # A worktree's .git names a folder on the host, which CMake then fails to read.
        git = mount(str(HERE / "nogit"), "/src/.git", True)
    docker("run", "--rm", *mount(str(source), "/src", True), *git, *mount(volume, "/build"),
           # the lock makes two 'up's of one checkout build one after the other
           BUILDER, "flock", "/build/.lock", "sh", "-c",
           "cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release >/build/configure.log "
           "&& cmake --build /build")


def up(args, extra):
    if running(args.name):
        sys.exit(f"sandbox: {args.name} is already running; 'down' it first")
    docker("rm", "-f", container(args.name), check=False, capture_output=True)

    data = args.data or os.environ.get("IOCOD_RETAIL" if args.mode == "retail" else "IOCOD_DATA")
    if not data:
        sys.exit("sandbox: give the game folder with --data (or IOCOD_DATA, IOCOD_RETAIL)")
    data = game_data(data)

    if args.gpu and args.mode != "client":
        sys.exit("sandbox: --gpu is for the client mode only")
    base = build_image()
    options = ["-d", "--name", container(args.name), "--label", f"{LABEL}={args.mode}",
               "--init", "--shm-size", "512m", "-e", f"SANDBOX_RES={args.res}",
               *mount(data, "/data", True),
               *mount(session_volume(args.name), "/session")]

    if args.still:
        options += ["-e", f"SANDBOX_STILL={args.game}"]

    if args.watch:
        options += ["-p", "127.0.0.1::6080", "-e", "SANDBOX_WATCH=1"]
    else:
        options += ["--network", "none"]

    if args.gpu:
        options += GPU

    width, height = args.res.split("x")
    if args.mode == "retail":
        image = f"{RETAIL}:{base.rsplit(':', 1)[1]}"
        docker("build", "-q", "--build-arg", f"BASE={base}", "-t", RETAIL, "-t", image,
               str(HERE / "retail"))
        engine = ["+set", "r_fullscreen", "0", "+set", "r_mode", "-1",
                  "+set", "r_customwidth", width, "+set", "r_customheight", height,
                  "+set", "vid_xpos", "0", "+set", "vid_ypos", "0", "+set", "logfile", "2"]
    else:
        source = Path(args.source).resolve()
        build_iocod(source)
        image = base
        options += mount(build_volume(source), "/build", True)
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


def click(name, x, y):
    """Click at a point of a menu; without one, click where the mouse is (in game: fire)."""
    press = "xdotool mousedown 1; sleep 0.1; xdotool mouseup 1"
    if x is None:
        in_box(name, "sh", "-c", press)
        return
    if y is None:
        sys.exit("sandbox: give both x and y, or neither")
    # The games keep their own menu cursor and only add mouse movement to it, so push it into
    # the top left corner first, then walk to the target.
    if mode_of(name) == "retail":
        # The stock game puts the pointer back to the middle after each frame, and counts in a
        # 640x480 screen stretched to the window.
        move = ('set -- "$1" "$2" $(xdotool getdisplaygeometry); cx=$(($3 / 2)); cy=$(($4 / 2)); '
                'for i in 1 2 3; do xdotool mousemove $((cx - 300)) $((cy - 300)); sleep 0.4; done; '
                'xdotool mousemove $((cx + $1 * 640 / $3)) $((cy + $2 * 480 / $4)); sleep 0.4; ')
    else:
        # iocod counts in a screen 480 high and as wide as the window's shape.
        move = ('set -- "$1" "$2" $(xdotool getdisplaygeometry); '
                'xdotool mousemove "$3" "$4"; sleep 0.2; xdotool mousemove 0 0; sleep 0.2; '
                'xdotool mousemove $(($1 * 480 / $4)) $(($2 * 480 / $4)); sleep 0.2; ')
    in_box(name, "sh", "-c", move + press, "sh", str(x), str(y))


def shot_list(name):
    """Where 'shot' notes the files it saved, for 'down' to delete."""
    return Path(tempfile.gettempdir()) / f"{container(name)}.shots"


def down(name, keep=False):
    mounted = docker("inspect", "-f", "{{range .Mounts}}{{.Name}} {{end}}", container(name),
                     check=False, capture_output=True, text=True).stdout.split()
    docker("rm", "-f", container(name), check=False, capture_output=True)
    docker("volume", "rm", "-f", session_volume(name), check=False, capture_output=True)
    shots = shot_list(name)
    if not keep:
        for volume in mounted:
            if volume.startswith("iocod-build-"):
                # not forced: Docker keeps a build that another sandbox is using
                docker("volume", "rm", volume, check=False, capture_output=True)
        if shots.exists():
            for file in shots.read_text(encoding="utf-8").splitlines():
                Path(file).unlink(missing_ok=True)
    shots.unlink(missing_ok=True)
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
    sub.add_argument("--still", action="store_true",
                     help="stop the weapon's idle sway, for comparing pictures (see parity.py)")
    sub.add_argument("--settle", type=float, default=5, help="seconds to wait before checking it runs")

    add("down", "remove the sandbox, its screenshots and its build").add_argument(
        "--keep", action="store_true", help="leave the screenshots and the build")
    add("list", "list sandboxes and imported game data", named=False)
    add("import", "copy a game folder into a volume, to use as --data NAME").add_argument(
        "--from", dest="source", required=True)
    add("forget", "delete an imported game data volume")
    add("clean", "delete the compiled builds that no sandbox is using", named=False)
    add("logs", "print the game's output").add_argument("--tail", default="200")
    add("cmd", "run a console command (iocod only)").add_argument("text")
    add("shot", "save a screenshot").add_argument("file")
    add("key", "press keys, e.g. Escape or w").add_argument("keys", nargs="+")
    sub = add("hold", "hold a key down for some seconds")
    sub.add_argument("key")
    sub.add_argument("seconds", type=float)
    add("type", "type text").add_argument("text")
    sub = add("click", "click a point of a menu, or with no point just click")
    sub.add_argument("x", type=int, nargs="?")
    sub.add_argument("y", type=int, nargs="?")
    sub = add("look", "move the mouse by an offset")
    sub.add_argument("dx", type=int)
    sub.add_argument("dy", type=int)

    args, extra = parser.parse_known_args()
    if extra and args.command != "up":
        parser.error(f"unknown arguments: {' '.join(extra)}")

    if args.command == "up":
        up(args, extra)
    elif args.command == "down":
        down(args.name, args.keep)
    elif args.command == "list":
        docker("ps", "-a", "--filter", f"label={LABEL}", "--format",
               "table {{.Names}}\t{{.Status}}")
        for volume in volumes_labelled(DATA_LABEL):
            print(f"data: {volume[len(data_volume('')):]}")
    elif args.command == "import":
        import_data(args.name, args.source)
    elif args.command == "forget":
        docker("volume", "rm", data_volume(args.name))
    elif args.command == "clean":
        for volume in volumes_labelled(BUILD_LABEL):
            docker("volume", "rm", volume, check=False)
    elif args.command == "logs":
        docker("logs", "--tail", args.tail, container(args.name))
        if mode_of(args.name) == "retail":
            # the stock game prints nothing; 'logfile' writes it next to the game
            in_box(args.name, "sh", "-c",
                   'find /session/game -name console_mp.log -exec tail -n "$1" {} +', "sh", args.tail)
    elif args.command == "cmd":
        console(args.name, args.text)
    elif args.command == "shot":
        with open(args.file, "wb") as out:
            in_box(args.name, "import", "-window", "root", "png:-", stdout=out)
        with open(shot_list(args.name), "a", encoding="utf-8") as shots:
            shots.write(f"{Path(args.file).resolve()}\n")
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
        click(args.name, args.x, args.y)
    elif args.command == "look":
        in_box(args.name, "xdotool", "mousemove_relative", "--", str(args.dx), str(args.dy))


if __name__ == "__main__":
    main()
