#!/usr/bin/env python3
"""Compare the stock game with iocod on screen, one layer at a time.

Only for work that aims at parity with the stock game; nothing else needs it. Start a retail and
a client sandbox on one map, join both with the same team and weapon, then:

    python container/sandbox/parity.py STOCK IOCOD OUT --at 671 -1128 16 90

See README.md in this folder.
"""

import argparse
import collections
import re
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
Image = collections.namedtuple("Image", "width height data")  # data: 8-bit RGB, row by row
Result = collections.namedtuple("Result", "noise areas detail")  # masks: one byte a pixel, 0 or 1

THRESHOLD = 24  # a channel must differ by more than this
BLOCK = 8       # side of the squares whose mean colour tells an area from grain
NOISE_GROW = 2  # pixels added around whatever moves
GAP = 8         # between the pictures of a sheet

# The flat colour both games clear the screen to (r_clear 1) once the world is off.
KEY = (255, 0, 128)
# What is on screen in each shot: (world, entities, first-person weapon, 2D). 'blank' and 'empty'
# are plates: a layer is what differs from its plate.
SHOTS = {"world": (1, 1, 0, 0), "blank": (0, 1, 0, 0), "weapon": (0, 1, 1, 0),
         "empty": (0, 0, 0, 0), "hud": (0, 0, 0, 1)}
PLATES = {"weapon": "blank", "hud": "empty", "menu": "hud"}
GUN_CVAR = {"retail": "cg_drawGun", "client": "cl_drawGun"}


def changed(a, b, threshold=THRESHOLD):
    """The pixels where two pictures differ."""
    x, y = a.data, b.data
    return bytes(abs(r - s) > threshold or abs(g - h) > threshold or abs(u - v) > threshold
                 for r, g, u, s, h, v in zip(x[0::3], x[1::3], x[2::3], y[0::3], y[1::3], y[2::3]))


def union(*masks):
    total = 0
    for mask in masks:
        total |= int.from_bytes(mask, "little")
    return total.to_bytes(len(masks[0]), "little")


def grow(mask, width, height, by):
    """Widen every set pixel by so many pixels in each direction."""
    full = (1 << 8 * width) - 1
    rows = []
    for y in range(height):
        row = wide = int.from_bytes(mask[y * width:(y + 1) * width], "little")
        for step in range(1, by + 1):
            wide |= row << 8 * step | row >> 8 * step
        rows.append(wide & full)
    out = bytearray()
    for y in range(height):
        total = 0
        for row in rows[max(y - by, 0):y + by + 1]:
            total |= row
        out += total.to_bytes(width, "little")
    return bytes(out)


def layer_mask(pairs):
    """What a layer put on screen in either game, from (picture without it, picture with it)."""
    return union(*(changed(below, above) for below, above in pairs))


def compare(stock, iocod, layer=None):
    """Compare the games, each given as two pictures taken a moment apart.

    What changes between the two pictures of one game is noise. The rest of what differs between
    the games is an area where the mean colour of a square differs, and detail where only single
    pixels do. With a layer mask, nothing outside it counts."""
    width, height = stock[0].width, stock[0].height
    noise = grow(union(changed(*stock), changed(*iocod)), width, height, NOISE_GROW)
    valid = bytearray(not n for n in noise)
    if layer is not None:
        valid = bytearray(v and on for v, on in zip(valid, layer))
    differs = changed(stock[0], iocod[0])
    areas, detail = bytearray(width * height), bytearray(width * height)
    a, b = stock[0].data, iocod[0].data
    for top in range(0, height, BLOCK):
        for left in range(0, width, BLOCK):
            pixels = [y * width + x for y in range(top, min(top + BLOCK, height))
                      for x in range(left, min(left + BLOCK, width)) if valid[y * width + x]]
            if not pixels:
                continue
            apart = max(abs(sum(a[i * 3 + c] - b[i * 3 + c] for i in pixels)) for c in range(3))
            for i in pixels:
                if apart > THRESHOLD * len(pixels):
                    areas[i] = 1
                elif differs[i]:
                    detail[i] = 1
    return Result(noise, bytes(areas), bytes(detail))


def isolate(image, layer):
    """The picture with everything but the layer painted over in the key colour."""
    out = bytearray(bytes(KEY) * (image.width * image.height))
    for i, on in enumerate(layer):
        if on:
            out[i * 3:i * 3 + 3] = image.data[i * 3:i * 3 + 3]
    return Image(image.width, image.height, bytes(out))


def sheet(stock, iocod, result):
    """Stock, iocod and their difference side by side.

    In the difference, yellow is an area, pink is detail and blue was ignored as noise."""
    width, height = stock.width, stock.height
    difference = bytearray(stock.data.translate(bytes(v // 3 for v in range(256))))
    for mask, colour in ((result.noise, (40, 60, 160)), (result.detail, (255, 40, 200)),
                         (result.areas, (255, 220, 0))):
        for i, on in enumerate(mask):
            if on:
                difference[i * 3:i * 3 + 3] = bytes(colour)
    gap = b"\xff" * (GAP * 3)
    data = b"".join(gap.join(bytes(p[y * width * 3:(y + 1) * width * 3])
                             for p in (stock.data, iocod.data, difference))
                    for y in range(height))
    return Image(width * 3 + 2 * GAP, height, data)


def png(image):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    stride = image.width * 3
    rows = b"".join(b"\0" + image.data[y * stride:(y + 1) * stride] for y in range(image.height))
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", image.width, image.height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))


def layer_commands(mode, shot):
    world, entities, gun, flat = SHOTS[shot]
    return [f"r_drawworld {world}", f"r_drawentities {entities}", f"r_clear {1 - world}",
            f"{GUN_CVAR[mode]} {gun}", f"cg_draw2D {flat}",
            "reset cg_drawCrosshair" if flat else "cg_drawCrosshair 0"]


def largest_window(text):
    """(x, y, width, height) of the biggest window in xdotool's getwindowgeometry output."""
    found = re.findall(r"Position: (-?\d+),(-?\d+).*\n\s*Geometry: (\d+)x(\d+)", text)
    return max((tuple(map(int, f)) for f in found), key=lambda w: w[2] * w[3])


class Game:
    """A running sandbox."""

    def __init__(self, name, mode):
        import sandbox
        self.sandbox, self.name, self.mode = sandbox, name, mode
        if not sandbox.running(name) or sandbox.mode_of(name) != mode:
            sys.exit(f"parity: {name} is not a running {mode} sandbox")
        self.window = largest_window(self.output(
            "sh", "-c", "for w in $(xdotool search --name .); do xdotool getwindowgeometry $w; done"))
        x, y, width, height = self.window
        screen = tuple(map(int, self.output("xdotool", "getdisplaygeometry").split()))
        if x + width > screen[0] or y + height > screen[1]:
            sys.exit(f"parity: {name}'s window does not fit its screen, which cuts the picture; "
                     f"start it with --res {x + width}x{y + height} or larger and "
                     f"+set r_customwidth {width} +set r_customheight {height}")

    def output(self, *command):
        return self.sandbox.in_box(self.name, *command, capture_output=True, text=True).stdout

    def sandbox_command(self, *args):
        subprocess.run([sys.executable, "-B", str(HERE / "sandbox.py"), *args], check=True)

    def console(self, *commands):
        if self.mode == "client":
            for command in commands:
                self.sandbox_command("cmd", self.name, command)
            return
        self.sandbox_command("key", self.name, "grave")
        time.sleep(0.5)
        for command in commands:
            self.sandbox_command("type", self.name, "/" + command)
            self.sandbox_command("key", self.name, "Return")
            time.sleep(0.4)
        self.sandbox_command("key", self.name, "grave")

    def key(self, name):
        self.sandbox_command("key", self.name, name)

    def picture(self):
        x, y, width, height = self.window
        data = self.sandbox.in_box(self.name, "import", "-window", "root", "-crop",
                                   f"{width}x{height}+{x}+{y}", "+repage", "-depth", "8", "rgb:-",
                                   capture_output=True).stdout
        return Image(width, height, data)


def shoot(games, menu=False, pause=2):
    """{layer: [(first, second) for each game]}"""
    def pair():
        time.sleep(pause)
        first = [game.picture() for game in games]
        time.sleep(pause)
        return [(a, game.picture()) for a, game in zip(first, games)]

    shots = {}
    for name in SHOTS:
        for game in games:
            game.console(*layer_commands(game.mode, name))
        shots[name] = pair()
    if menu:
        for game in games:
            game.key("Escape")
        shots["menu"] = pair()
        for game in games:
            game.key("Escape")
    return shots


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("stock", help="name of a running retail sandbox")
    parser.add_argument("iocod", help="name of a running client sandbox")
    parser.add_argument("out", type=Path, help="folder for the pictures")
    parser.add_argument("--at", nargs=4, metavar=("X", "Y", "Z", "YAW"), help="setviewpos first")
    parser.add_argument("--menu", action="store_true", help="also open the in-game menu, as a layer")
    args = parser.parse_args()

    sys.path.insert(0, str(HERE))
    games = [Game(args.stock, "retail"), Game(args.iocod, "client")]
    if games[0].window[2:] != games[1].window[2:]:
        sys.exit("parity: the two games have different window sizes")

    for game in games:
        # messages would stay on screen once the clock is slowed
        # the clock must run while the player lands
        game.console("timescale 1", *([f"setviewpos {' '.join(args.at)}"] if args.at else []))
    time.sleep(6)  # land, and let messages fade
    for game in games:
        game.console("timescale 0.001")  # stops sway and idle movement; needs devmap
    try:
        shots = shoot(games, args.menu)
    finally:
        for game in games:
            game.console("timescale 1", "r_drawworld 1", "r_drawentities 1", "r_clear 0",
                         f"{GUN_CVAR[game.mode]} 1", "cg_draw2D 1", "reset cg_drawCrosshair")

    args.out.mkdir(parents=True, exist_ok=True)
    for name in ("world", "weapon", "hud", "menu"):
        if name not in shots:
            continue
        stock, iocod = shots[name]
        layer, alone = None, (stock, iocod)
        if name in PLATES:
            plates = shots[PLATES[name]]
            layer = layer_mask([(plate[0], shot[0]) for plate, shot in zip(plates, shots[name])])
            alone = [tuple(isolate(picture, layer) for picture in pair) for pair in shots[name]]
        result = compare(alone[0], alone[1], layer)
        (args.out / f"{name}.png").write_bytes(png(sheet(alone[0][0], alone[1][0], result)))
        (args.out / f"{name}_stock.png").write_bytes(png(alone[0][0]))
        (args.out / f"{name}_iocod.png").write_bytes(png(alone[1][0]))
        size = sum(layer) if layer is not None else len(result.noise)
        share = lambda mask: 100 * sum(mask) / max(size, 1)
        print(f"{name:7s} {size:7d} pixels  areas {share(result.areas):5.1f}%  "
              f"detail {share(result.detail):5.1f}%")


if __name__ == "__main__":
    main()
