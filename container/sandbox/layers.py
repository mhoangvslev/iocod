#!/usr/bin/env python3
"""Cut one recorded frame of the stock game and of iocod into its layers, and compare them.

Both sandboxes must have been started with --trace, which records every drawing call with
apitrace. One frame is replayed up to each layer in turn, and a layer is what that step changed, so
nothing moves between the layers.

    python container/sandbox/layers.py STOCK IOCOD OUT

See README.md in this folder.
"""

import argparse
import re
import sys
from pathlib import Path

import parity

LAYERS = ("world", "weapon", "hud")
TRACE = "/session/game.trace"
APITRACE = "/opt/apitrace/linux/bin"
DRAWS = r"glDraw(?!Buffer)\w*|glMultiDraw\w*|glBegin|glEnd|glCallLists?"
CALL = re.compile(r"^(\d+) (\w+)\((.*)", re.MULTILINE)


def ortho(args):
    """Whether a uniform is the 2D projection: a renderer with shaders has no glOrtho."""
    values = re.findall(r"[-\d.e+]+", args.split("{")[-1])
    if "{" not in args or len(values) != 16:
        return False
    m = [float(v) for v in values]
    flat = all(m[i] == 0 for i in (1, 2, 3, 4, 6, 7, 8, 9, 11))
    return flat and m[5] < 0 and (m[12], m[13], m[15]) == (-1, 1, 1)


def split(text):
    """{call: layer} for the calls of one frame that draw, from 'apitrace dump' output.

    The weapon is drawn into a narrowed depth range, to keep it out of walls, and what follows the
    switch to a 2D projection is the HUD and the menus."""
    found, weapon, flat, offscreen = {}, False, False, False
    for match in CALL.finditer(text):
        number, name, args = int(match[1]), match[2], match[3]
        if name.startswith("glBindFramebuffer"):
            offscreen = not re.search(r"framebuffer = 0\b", args)
        elif name == "glDepthRange":
            near, far = (float(v) for v in re.findall(r"= ([-\d.e]+)", args)[:2])
            weapon = near == 0 and far < 1
        elif name == "glOrtho" or (name == "glUniformMatrix4fv" and ortho(args)):
            flat = True
        elif name == "glClear" and "GL_DEPTH_BUFFER_BIT" in args and "GL_COLOR" not in args:
            flat = False  # a 3D view begins
        elif name == "glLoadMatrixf":
            values = re.findall(r"[-\d.e+]+", args.split("{")[-1])
            if len(values) == 16 and float(values[11]) == -1:  # a perspective projection
                flat = False
        elif offscreen:
            continue  # it makes a texture, which every layer needs
        elif re.fullmatch(DRAWS, name) or (name == "glClear" and "GL_COLOR_BUFFER_BIT" in args):
            found[number] = "hud" if flat else "weapon" if weapon else "world"
    return found


def dropped(frame, layer):
    """The calls of the chosen frame to leave out, to see it as it was once the layer was drawn."""
    later = LAYERS[LAYERS.index(layer) + 1:]
    return {call for call, drawn in frame.items() if drawn in later}


def callset(last, drop):
    """apitrace's notation for the calls 0..last without the dropped ones."""
    ranges, start = [], 0
    for call in sorted(c for c in drop if c <= last) + [last + 1]:
        if call > start:
            ranges.append(f"{start}-{call - 1}" if call - 1 > start else f"{start}")
        start = call + 1
    return ",".join(ranges)


def read_pnm(data):
    header = re.search(rb"P6\s+(?:#[^\n]*\n)*(\d+)\s+(\d+)\s+255\s", data)
    if not header:
        sys.exit("layers: the replay gave no picture")
    width, height = int(header[1]), int(header[2])
    return parity.Image(width, height, data[header.end():header.end() + width * height * 3])


def added(pairs):
    """What a layer put on screen in either game, from (picture without it, picture with it)."""
    return parity.union(*(parity.changed(below, above, 0) for below, above in pairs))


class Recording:
    """The trace of a running sandbox."""

    def __init__(self, name):
        import sandbox
        self.sandbox, self.name = sandbox, name
        if not sandbox.running(name):
            sys.exit(f"layers: {name} is not running")
        if sandbox.in_box(name, "test", "-f", TRACE, check=False).returncode:
            sys.exit(f"layers: {name} has no recording; start it with --trace")

    def run(self, command, **kwargs):
        return self.sandbox.in_box(self.name, "sh", "-c", command, capture_output=True,
                                   **kwargs).stdout

    def dump(self, options):
        return self.run(f"{APITRACE}/apitrace dump --color=never {options} {TRACE}").decode(
            errors="replace")

    def frame(self, back):
        """(first, last) call of the frame so many before the newest one."""
        swaps = [int(m[1]) for m in CALL.finditer(self.dump("--grep='SwapBuffers'"))]
        if len(swaps) < back + 2:
            sys.exit(f"layers: {self.name} has recorded only {len(swaps)} frames")
        return swaps[-2 - back] + 1, swaps[-1 - back]

    def pictures(self, back):
        """{layer: picture}. The game is held still meanwhile, or the recording keeps growing."""
        game = r"'^(iocod|CoDUOMP\.exe)$'"
        self.run(f"pkill -STOP {game} || true")
        try:
            return self.replay(back)
        finally:
            self.run(f"pkill -CONT {game}; rm -f /tmp/keep /tmp/layer.trace")

    def replay(self, back):
        first, last = self.frame(back)
        # state set before this frame carries into it, so start the split one frame earlier
        frame = split(self.dump(f"--calls={self.frame(back + 1)[0]}-{last}"))
        frame = {call: layer for call, layer in frame.items() if call >= first}
        # one Xvfb of our own, so the replay does not appear on the game's screen
        self.run("[ -e /tmp/.X98-lock ] || (Xvfb :98 -screen 0 1920x1200x24 -nolisten tcp "
                 ">/dev/null 2>&1 &); for i in $(seq 40); do DISPLAY=:98 xdotool getdisplaygeometry "
                 ">/dev/null 2>&1 && break; sleep 0.25; done")
        found = {}
        for layer in LAYERS:
            drop = dropped(frame, layer)
            self.sandbox.docker("exec", "-i", self.sandbox.container(self.name), "sh", "-c",
                                "cat >/tmp/keep", input=callset(last, drop).encode())
            self.run(f"{APITRACE}/apitrace trim --calls=@/tmp/keep -o /tmp/layer.trace {TRACE}")
            # the calls are numbered anew, so ask the cut recording where the frame ends
            end = self.run(f"{APITRACE}/apitrace dump --color=never --grep=SwapBuffers "
                           "/tmp/layer.trace").decode(errors="replace")
            end = int(CALL.findall(end)[-1][0])
            found[layer] = read_pnm(self.run(
                f"DISPLAY=:98 {APITRACE}/glretrace --snapshot-format=PNM -s - "
                f"--snapshot={end} /tmp/layer.trace"))
        return found


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("stock", help="name of a running retail sandbox started with --trace")
    parser.add_argument("iocod", help="name of a running client sandbox started with --trace")
    parser.add_argument("out", type=Path, help="folder for the pictures")
    parser.add_argument("--back", type=int, default=0, help="frames before the newest one")
    args = parser.parse_args()

    sys.path.insert(0, str(Path(__file__).resolve().parent))
    stock = Recording(args.stock).pictures(args.back)
    iocod = Recording(args.iocod).pictures(args.back)
    args.out.mkdir(parents=True, exist_ok=True)
    if (stock["world"].width, stock["world"].height) != (
            iocod["world"].width, iocod["world"].height):
        sys.exit("layers: the two games have different window sizes")
    for i, name in enumerate(LAYERS):
        a, b, mask = stock[name], iocod[name], None
        if i:
            below = LAYERS[i - 1]
            mask = added([(stock[below], a), (iocod[below], b)])
            a, b = parity.isolate(a, mask), parity.isolate(b, mask)
        result = parity.compare((a, a), (b, b), mask)
        (args.out / f"{name}.png").write_bytes(parity.png(parity.sheet(a, b, result)))
        (args.out / f"{name}_stock.png").write_bytes(parity.png(a))
        (args.out / f"{name}_iocod.png").write_bytes(parity.png(b))
        size = max(sum(mask), 1) if mask else a.width * a.height
        print(f"{name:7s} {size:7d} pixels  areas {100 * sum(result.areas) / size:5.1f}%  "
              f"detail {100 * sum(result.detail) / size:5.1f}%")


if __name__ == "__main__":
    main()
