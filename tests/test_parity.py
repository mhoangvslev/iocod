"""Tests for container/sandbox/parity.py. They need no Docker and no game."""

import struct
import sys
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "container" / "sandbox"))
import parity  # noqa: E402

W, H = 32, 24


def picture(colour=(100, 100, 100), **dots):
    """A flat picture with boxes painted on it: name=((x, y, width, height), colour)."""
    data = bytearray(bytes(colour) * (W * H))
    for (x, y, w, h), paint in dots.values():
        for row in range(y, y + h):
            data[(row * W + x) * 3:(row * W + x + w) * 3] = bytes(paint) * w
    return parity.Image(W, H, bytes(data))


def points(mask):
    return {(i % W, i // W) for i, on in enumerate(mask) if on}


def box(x, y, w, h):
    return {(i, j) for i in range(x, x + w) for j in range(y, y + h)}


WHITE = (255, 255, 255)


class Masks(unittest.TestCase):
    def test_changed_pixels_are_those_past_the_threshold(self):
        a = picture()
        b = picture(loud=((2, 3, 1, 1), (100, 140, 100)), quiet=((5, 5, 1, 1), (110, 100, 100)))
        self.assertEqual(points(parity.changed(a, b)), {(2, 3)})

    def test_grow_does_not_wrap_over_the_edge(self):
        mask = bytearray(W * H)
        mask[5 * W] = 1  # left edge
        self.assertEqual(points(parity.grow(bytes(mask), W, H, 2)), box(0, 3, 3, 5))

    def test_a_layer_is_what_either_game_added(self):
        below = picture()
        stock = picture(gun=((4, 4, 2, 2), WHITE))
        iocod = picture(gun=((10, 4, 2, 2), WHITE))
        mask = parity.layer_mask([(below, stock), (below, iocod)])
        self.assertEqual(points(mask), box(4, 4, 2, 2) | box(10, 4, 2, 2))


class Compare(unittest.TestCase):
    def test_movement_in_one_game_is_not_a_difference(self):
        still = picture()
        moved = picture(leaf=((20, 10, 2, 2), WHITE))
        result = parity.compare((still, moved), (still, still))
        self.assertEqual(points(result.areas) | points(result.detail), set())
        self.assertLessEqual(box(20, 10, 2, 2), points(result.noise))

    def test_a_missing_block_is_an_area(self):
        with_line = picture(line=((8, 8, 16, 8), WHITE))
        without = picture()
        result = parity.compare((with_line, with_line), (without, without))
        self.assertEqual(points(result.areas), box(8, 8, 16, 8))

    def test_grain_is_detail_not_an_area(self):
        grain = {f"d{x}_{y}": ((x, y, 1, 1), WHITE) for x in range(0, W, 8) for y in range(0, H, 8)}
        grainy = picture(**grain)
        result = parity.compare((grainy, grainy), (picture(), picture()))
        self.assertEqual(points(result.areas), set())
        self.assertEqual(len(points(result.detail)), len(grain))

    def test_only_the_layer_is_compared(self):
        below_differs = picture(sky=((0, 0, 16, 8), WHITE))
        layer = bytearray(W * H)
        layer[20 * W + 20] = 1
        result = parity.compare((below_differs, below_differs), (picture(), picture()), bytes(layer))
        self.assertEqual(points(result.areas) | points(result.detail), set())


class Output(unittest.TestCase):
    def test_sheet_is_stock_iocod_and_difference_side_by_side(self):
        blank = picture()
        result = parity.compare((blank, blank), (blank, blank))
        sheet = parity.sheet(blank, blank, result)
        self.assertEqual((sheet.width, sheet.height), (W * 3 + 2 * parity.GAP, H))

    def test_a_captured_layer_has_nothing_else_on_it(self):
        shot = picture((10, 20, 30))
        layer = bytearray(W * H)
        layer[1] = 1
        alone = parity.isolate(shot, bytes(layer))
        self.assertEqual(alone.data[:9], bytes(parity.KEY) + bytes((10, 20, 30)) + bytes(parity.KEY))

    def test_png_holds_the_pixels(self):
        image = picture(dot=((1, 0, 1, 1), WHITE))
        png = parity.png(image)
        self.assertEqual(png[:8], b"\x89PNG\r\n\x1a\n")
        self.assertEqual(struct.unpack(">II", png[16:24]), (W, H))
        length = struct.unpack(">I", png[33:37])[0]
        rows = zlib.decompress(png[41:41 + length])
        self.assertEqual(rows[:7], b"\0" + bytes((100, 100, 100)) + bytes(WHITE))


class FakeGame:
    """Records what it is told, and shows a picture that depends on it."""

    def __init__(self):
        self.mode, self.log = "client", []

    def console(self, *commands):
        self.log += commands

    def key(self, name):
        self.log.append(name)

    def picture(self):
        return picture()


class Shooting(unittest.TestCase):
    def test_each_layer_is_shot_after_the_plate_it_is_cut_from(self):
        shots = parity.shoot([FakeGame(), FakeGame()], pause=0)
        self.assertEqual(list(shots), ["world", "blank", "weapon", "empty", "hud"])
        self.assertEqual(parity.PLATES, {"weapon": "blank", "hud": "empty", "menu": "hud"})

    def test_the_menu_is_one_more_layer_and_is_closed_again(self):
        games = [FakeGame(), FakeGame()]
        shots = parity.shoot(games, menu=True, pause=0)
        self.assertEqual(list(shots)[-1], "menu")
        self.assertEqual(games[0].log.count("Escape"), 2)


class Games(unittest.TestCase):
    def test_each_game_has_its_own_weapon_switch(self):
        self.assertIn("cg_drawGun 1", parity.layer_commands("retail", "weapon"))
        self.assertIn("cl_drawGun 1", parity.layer_commands("client", "weapon"))
        self.assertIn("cl_drawGun 0", parity.layer_commands("client", "hud"))

    def test_only_the_world_shot_has_a_world_behind_it(self):
        self.assertIn("r_drawworld 1", parity.layer_commands("client", "world"))
        for shot in ("blank", "weapon", "empty", "hud"):
            commands = parity.layer_commands("retail", shot)
            self.assertLessEqual({"r_drawworld 0", "r_clear 1"}, set(commands), shot)

    def test_the_hud_is_shot_without_entities_and_the_weapon_without_hud(self):
        self.assertIn("r_drawentities 0", parity.layer_commands("client", "hud"))
        self.assertLessEqual({"cg_draw2D 0", "cg_drawCrosshair 0", "r_drawentities 1"},
                             set(parity.layer_commands("client", "weapon")))

    def test_the_largest_window_is_the_game(self):
        text = ("Window 1\n  Position: 0,0 (screen: 0)\n  Geometry: 1x1\n"
                "Window 2\n  Position: 3,29 (screen: 0)\n  Geometry: 1024x768\n")
        self.assertEqual(parity.largest_window(text), (3, 29, 1024, 768))


if __name__ == "__main__":
    unittest.main()
