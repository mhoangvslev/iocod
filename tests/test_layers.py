"""Tests for container/sandbox/layers.py. They need no Docker and no game."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "container" / "sandbox"))
import layers  # noqa: E402

PERSPECTIVE = "glLoadMatrixf(m = {1.19, 0, 0, 0, 0, 1.58, 0, 0, 0, 0, -1, -1, 0, 0, -8, 0})"


def dump(*calls, first=100):
    """apitrace dump output, numbered from 'first', with its blank lines."""
    return "".join(f"{first + i} {call}\n\n" for i, call in enumerate(calls))


class Layers(unittest.TestCase):
    def test_depth_range_marks_the_weapon_and_ortho_the_hud(self):
        found = layers.split(dump(
            PERSPECTIVE,
            "glClear(mask = GL_DEPTH_BUFFER_BIT)",
            "glDrawElements(mode = GL_TRIANGLES, count = 6)",                   # 102 world
            "glDepthRange(zNear = 0, zFar = 0.2000000029802322)",
            "glDrawRangeElements(mode = GL_TRIANGLES, count = 6)",              # 104 weapon
            "glDepthRange(zNear = 0, zFar = 1)",
            "glDepthRange(zNear = 1, zFar = 1)",
            "glDrawArrays(mode = GL_QUADS, first = 0, count = 4)",              # 107 sky
            "glDepthRange(zNear = 0, zFar = 1)",
            "glOrtho(left = 0, right = 1024, bottom = 768, top = 0, zNear = 0, zFar = 1)",
            "glBegin(mode = GL_QUADS)",                                         # 110 hud
            "glVertex2f(x = 0, y = 0)",
            "glEnd()",                                                          # 112 hud
            "wglSwapBuffers(hdc = 0x1) = TRUE"))
        self.assertEqual(found, {102: "world", 104: "weapon", 107: "world", 110: "hud", 112: "hud"})

    def test_a_new_3d_view_after_2d_is_world_again(self):
        found = layers.split(dump(
            "glOrtho(left = 0, right = 1024, bottom = 768, top = 0, zNear = 0, zFar = 1)",
            PERSPECTIVE,
            "glDrawElements(mode = GL_TRIANGLES, count = 6)"))
        self.assertEqual(found, {102: "world"})

    def test_only_a_colour_clear_is_something_drawn(self):
        found = layers.split(dump(
            "glClear(mask = GL_DEPTH_BUFFER_BIT)",
            "glClear(mask = GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT)"))
        self.assertEqual(found, {101: "world"})


    def test_iocod_goes_2d_by_setting_an_orthographic_matrix(self):
        # the default renderer has shaders, so there is no glOrtho
        ortho = ("glUniformMatrix4fv(location = 0, count = 1, transpose = GL_FALSE, value = "
                 "{0.001953125, 0, 0, 0, 0, -0.002604167, 0, 0, 0, 0, 2, 0, -1, 1, -1, 1})")
        view = ("glUniformMatrix4fv(location = 0, count = 1, transpose = GL_FALSE, value = "
                "{1.4e-07, -2.7e-07, 1.000098, 1, -1.19, 7.4e-07, 1.1e-07, 1.2e-07, 5.6e-07, "
                "1.58, -1e-07, -1e-07, 0, 0, -8, 0})")
        found = layers.split(dump(view, "glDrawElements(count = 6)", ortho,
                                  "glDrawElements(count = 6)",
                                  "glClear(mask = GL_DEPTH_BUFFER_BIT)",
                                  "glDrawElements(count = 6)"))
        self.assertEqual(found, {101: "world", 103: "hud", 105: "world"})


    def test_drawing_off_screen_belongs_to_no_layer(self):
        # iocod makes lighting textures this way at start: dropping that leaves the world black
        found = layers.split(dump(
            "glBindFramebuffer(target = GL_FRAMEBUFFER, framebuffer = 3)",
            "glDrawElements(count = 6)",
            "glBindFramebuffer(target = GL_FRAMEBUFFER, framebuffer = 0)",
            "glDrawElements(count = 6)"))
        self.assertEqual(found, {103: "world"})


    def test_choosing_the_draw_buffer_draws_nothing(self):
        self.assertEqual(layers.split(dump("glDrawBuffer(mode = GL_BACK)")), {})


class Callset(unittest.TestCase):
    def test_keeps_every_call_up_to_the_frame_end_but_the_dropped_ones(self):
        self.assertEqual(layers.callset(9, {0, 3, 4, 9, 12}), "1-2,5-8")
        self.assertEqual(layers.callset(3, set()), "0-3")

    def test_leaves_out_only_what_the_chosen_frame_draws_after_the_shot(self):
        # earlier frames stay whole: iocod's textures made by drawing at start are lost otherwise
        frame = {102: "world", 104: "weapon", 110: "hud"}
        self.assertEqual(layers.dropped(frame, "world"), {104, 110})
        self.assertEqual(layers.dropped(frame, "weapon"), {110})
        self.assertEqual(layers.dropped(frame, "hud"), set())


class Pictures(unittest.TestCase):
    def test_reads_what_glretrace_writes(self):
        image = layers.read_pnm(b"P6\n2 1\n255\n\x01\x02\x03\x0a\x0b\x0c")
        self.assertEqual((image.width, image.height, image.data), (2, 1, b"\x01\x02\x03\x0a\x0b\x0c"))

    def test_skips_the_comment_glretrace_puts_in_the_header(self):
        image = layers.read_pnm(b"P6\n#2242683\n1 1\n255\n\x01\x02\x03")
        self.assertEqual((image.width, image.height, image.data), (1, 1, b"\x01\x02\x03"))

    def test_a_layer_is_every_pixel_its_step_changed_however_little(self):
        # one frame replayed twice has no noise, and a weapon is often close to what is behind it
        below = layers.read_pnm(b"P6\n2 1\n255\n\x50\x50\x50\x50\x50\x50")
        above = layers.read_pnm(b"P6\n2 1\n255\n\x51\x50\x50\x50\x50\x50")
        self.assertEqual(layers.added([(below, above)]), bytes([1, 0]))


if __name__ == "__main__":
    unittest.main()
