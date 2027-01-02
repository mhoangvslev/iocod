"""Tests for container/sandbox/still.py. They need no Docker and no game data."""

import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "container" / "sandbox"))
import sandbox  # noqa: E402
import still  # noqa: E402

GUN = b"WEAPONFILE\\damage\\50\\hipIdleAmount\\30\\adsIdleAmount\\2\\idleCrouchFactor\\0.75"
STILL = b"WEAPONFILE\\damage\\50\\hipIdleAmount\\0.001\\adsIdleAmount\\0.001\\idleCrouchFactor\\0.75"


def pk3(path, **files):
    path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(path, "w") as z:
        for name, data in files.items():
            z.writestr(name.replace("__", "/"), data)


class Still(unittest.TestCase):
    def test_only_the_idle_amounts_change(self):
        # not 0: a weapon without sights and with no amount gets a large default
        self.assertEqual(still.quiet(GUN), STILL)

    def test_other_files_are_left_alone(self):
        text = b"xmodel\\hipIdleAmount\\30"
        self.assertEqual(still.quiet(text), text)

    def test_the_pack_holds_the_newest_copy_of_each_weapon(self):
        with tempfile.TemporaryDirectory() as folder:
            data = Path(folder)
            pk3(data / "Main" / "pak0.pk3", weapons__mp__rifle=GUN.replace(b"50", b"1"),
                weapons__mp__pistol=GUN, maps__a=b"x")
            pk3(data / "uo" / "pakuo00.pk3", Weapons__MP__Rifle=GUN)
            out = data / "home" / "uo" / still.NAME
            self.assertEqual(still.write(data, "uo", out), 2)
            with zipfile.ZipFile(out) as z:
                files = {n.lower(): z.read(n) for n in z.namelist()}
            self.assertEqual(files, {"weapons/mp/rifle": STILL, "weapons/mp/pistol": STILL})

    def test_the_base_game_does_not_read_the_expansion(self):
        with tempfile.TemporaryDirectory() as folder:
            data = Path(folder)
            pk3(data / "main" / "pak0.pk3", weapons__mp__rifle=GUN)
            pk3(data / "uo" / "pakuo00.pk3", weapons__mp__tank=GUN)
            self.assertEqual(still.write(data, "main", data / still.NAME), 1)

    def test_its_name_sorts_after_the_stock_packs(self):
        self.assertGreater(still.NAME, "pakuo99.pk3")


class Images(unittest.TestCase):
    def test_a_checkout_runs_its_own_image(self):
        # checkouts share Docker: the plain name is whatever was built last, by anyone
        with tempfile.TemporaryDirectory() as folder:
            here = Path(folder)
            (here / "Dockerfile").write_bytes(b"FROM x")
            (here / "entrypoint.sh").write_bytes(b"old")
            old = sandbox.image_tag(here)
            (here / "entrypoint.sh").write_bytes(b"new")
            self.assertNotEqual(sandbox.image_tag(here), old)
            self.assertTrue(old.startswith(sandbox.SANDBOX + ":"))


if __name__ == "__main__":
    unittest.main()
