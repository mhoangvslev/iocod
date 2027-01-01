"""Tests for misc/testmap.py. They need no game data and no map compiler."""

import re
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "misc"))
import testmap  # noqa: E402

FACE = re.compile(r"\( (\S+) (\S+) (\S+) \) \( (\S+) (\S+) (\S+) \) \( (\S+) (\S+) (\S+) \) (\S+) (.*)")


def brushes(text):
    """[(face points, texture, trailing numbers), ...] for every brush."""
    out = []
    for body in re.findall(r"^\{\n((?:\(.*\n)+)\}$", text, re.M):
        faces = []
        for line in body.splitlines():
            m = FACE.fullmatch(line)
            v = [float(x) for x in m.groups()[:9]]
            faces.append(((v[0:3], v[3:6], v[6:9]), m.group(10), m.group(11).split()))
        out.append(faces)
    return out


def bounds(faces):
    points = [p for face, _, _ in faces for p in face]
    return [min(p[i] for p in points) for i in range(3)], [max(p[i] for p in points) for i in range(3)]


def normal(a, b, c):
    """The direction q3map takes as out of the brush."""
    u = [a[i] - b[i] for i in range(3)]
    v = [c[i] - b[i] for i in range(3)]
    return [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]


class Brushes(unittest.TestCase):
    def test_every_face_points_out_of_its_brush(self):
        (faces,) = brushes(testmap.brush((-8, -16, 0), (8, 16, 32), "a/b"))
        self.assertEqual(len(faces), 6)
        centre = (0, 0, 16)
        for (a, b, c), _, tail in faces:
            n = normal(a, b, c)
            self.assertGreater(sum(n[i] * (a[i] - centre[i]) for i in range(3)), 0)
            # Call of Duty has one number more after the scale than Quake 3
            self.assertEqual(len(tail), 9)


class SnowMap(unittest.TestCase):
    def test_sun_is_what_was_asked_for(self):
        text = testmap.snow_map(sunlight=1.5, sun_pitch=-30, sun_yaw=90, ambient=0.25)
        for key, value in (("sunlight", "1.5"), ("sundirection", "-30 90 0"), ("ambient", "0.25"),
                           ("diffusefraction", "0"), ("minlight", "0")):
            self.assertIn(f'"{key}" "{value}"', text)

    def test_ground_is_snow_at_height_zero(self):
        ground = [b for b in brushes(testmap.snow_map()) if b[0][1] == testmap.SNOW]
        self.assertEqual(len(ground), 1)
        self.assertEqual(bounds(ground[0])[1][2], 0)

    def test_shell_is_sealed(self):
        boxes = [bounds(b) for b in brushes(testmap.snow_map())]
        low = [min(b[0][i] for b in boxes) for i in range(3)]
        high = [max(b[1][i] for b in boxes) for i in range(3)]
        # sample just outside the room on every side: each point must be inside a brush
        inside = [low[i] + testmap.WALL for i in range(3)], [high[i] - testmap.WALL for i in range(3)]
        for axis in range(3):
            for edge in (inside[0][axis] - 1, inside[1][axis] + 1):
                for s in (0, 0.01, 0.5, 0.99, 1):
                    for t in (0, 0.01, 0.5, 0.99, 1):
                        p = [0, 0, 0]
                        u, v = [i for i in range(3) if i != axis]
                        p[axis] = edge
                        p[u] = inside[0][u] + s * (inside[1][u] - inside[0][u])
                        p[v] = inside[0][v] + t * (inside[1][v] - inside[0][v])
                        self.assertTrue(any(all(b[0][i] <= p[i] <= b[1][i] for i in range(3)) for b in boxes), p)

    def test_has_spawns_for_dm_and_tdm(self):
        text = testmap.snow_map()
        for name in ("mp_deathmatch_spawn", "mp_teamdeathmatch_spawn",
                     "mp_deathmatch_intermission", "mp_teamdeathmatch_intermission"):
            self.assertIn(f'"classname" "{name}"', text)


class Writing(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name) / "Call of Duty"

    def test_writes_map_script_and_stand_ins(self):
        testmap.write(self.root, "iot_snow", testmap.snow_map(), stand_ins=True)
        for path in ("uo/maps/mp/iot_snow.map", "uo/maps/mp/iot_snow.gsc", "uo/scripts/shaderlist.txt",
                     "uo/default.cfg", "main/default.cfg"):
            self.assertTrue((self.root / path).is_file(), path)

    def test_snow_stand_in_is_an_image_not_a_shader(self):
        # q3map rejects '@' in a shader script, so such a material is only its image
        testmap.write(self.root, "iot_snow", testmap.snow_map(), stand_ins=True)
        for script in (self.root / "uo/scripts").glob("*.shader"):
            self.assertNotIn("@", script.read_text())
        image = (self.root / "uo/textures" / (testmap.SNOW + ".tga")).read_bytes()
        self.assertEqual(struct.unpack_from("<HH", image, 12), (64, 64))

    def test_no_stand_ins_over_real_data(self):
        testmap.write(self.root, "iot_snow", testmap.snow_map(), stand_ins=False)
        self.assertFalse((self.root / "uo/scripts").exists())

    def test_map_name_cannot_replace_a_stock_map(self):
        with self.assertRaises(testmap.Error):
            testmap.write(self.root, "mp_foy", testmap.snow_map())

    def test_refuses_a_folder_the_compiler_cannot_use(self):
        with self.assertRaises(testmap.Error):
            testmap.write(Path(self.tmp.name) / "work", "iot_snow", testmap.snow_map())

    def test_refuses_to_write_into_a_game_install(self):
        self.root.mkdir()
        (self.root / "CoDUOMP.exe").write_bytes(b"")
        with self.assertRaises(testmap.Error):
            testmap.write(self.root, "iot_snow", testmap.snow_map())


class Compiling(unittest.TestCase):
    def test_flare_runs_on_a_copy_under_a_folder_named_game(self):
        # flare finds the game data through the "game" folder in the path of the map it is given
        with tempfile.TemporaryDirectory() as tmp:
            work, tools = Path(tmp) / "Call of Duty", Path(tmp) / "bin"
            testmap.write(work, "iot_snow", testmap.snow_map(), stand_ins=True)
            tools.mkdir()
            (tools / "flare.exe").write_bytes(b"")
            lit = []

            def fake(command, cwd, wine):
                if command[0].endswith("flare.exe"):
                    target = Path(command[-1])
                    lit.append(target)
                    target.with_suffix(".bsp").write_bytes(b"lit")
                elif "-vis" not in command:
                    (Path(cwd) / "iot_snow.bsp").write_bytes(b"unlit")
                return subprocess.CompletedProcess(command, 0, "", "")

            real, testmap.run = testmap.run, fake
            try:
                testmap.compile_map(work, "iot_snow", tools, wine="wine")
            finally:
                testmap.run = real
            flare = work.resolve() / "flaretool"
            self.assertEqual(lit, [flare / "game" / "uo" / "maps" / "mp" / "iot_snow"])
            self.assertEqual((work / "uo/maps/mp/iot_snow.bsp").read_bytes(), b"lit")


def fake_bsp(lightmap_rgb, uv, material="textures/x/snow", pages=1):
    """A version 59 BSP holding one lit triangle."""
    lumps = [b""] * 33
    lumps[0] = struct.pack("<64sii", material.encode(), 0, 1)
    page = bytearray(512 * 512 * 3)
    x, y = int(uv[0] * 512), int(uv[1] * 512)
    page[(y * 512 + x) * 3:(y * 512 + x) * 3 + 3] = bytes(lightmap_rgb)
    lumps[1] = bytes(page) * pages
    lumps[6] = struct.pack("<HHIHHI", 0, 0, 0, 3, 3, 0)
    vertex = struct.pack("<3f2f2f3f4B", 0, 0, 0, 0, 0, uv[0], uv[1], 0, 0, 1, 255, 255, 255, 255)
    lumps[7] = vertex * 3
    lumps[8] = struct.pack("<3H", 0, 1, 2)
    offset = 8 + 33 * 8
    table, data = b"", b""
    for lump in lumps:
        table += struct.pack("<ii", len(lump), offset + len(data))
        data += lump
    return b"IBSP" + struct.pack("<i", 59) + table + data


class Lightmap(unittest.TestCase):
    def test_reads_the_light_baked_onto_a_material(self):
        data = fake_bsp((100, 110, 120), (0.25, 0.5))
        self.assertEqual(testmap.baked_light(data, "textures/x/snow"), (100, 110, 120))

    def test_a_map_that_was_never_lit_has_none(self):
        data = fake_bsp((100, 110, 120), (0.25, 0.5), pages=0)
        self.assertIsNone(testmap.baked_light(data, "textures/x/snow"))

    def test_an_unlit_material_has_none(self):
        data = fake_bsp((100, 110, 120), (0.25, 0.5))
        self.assertIsNone(testmap.baked_light(data, "textures/x/other"))


if __name__ == "__main__":
    unittest.main()
