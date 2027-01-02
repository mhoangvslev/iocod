"""'down' must take a sandbox's temporary files with it. Runs without Docker."""

import contextlib
import io
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "container" / "sandbox"))
import sandbox  # noqa: E402


class Down(unittest.TestCase):
    def setUp(self):
        self.calls = []
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        for patch in (mock.patch.object(sandbox, "docker", self.docker),
                      mock.patch.object(tempfile, "tempdir", folder.name)):
            patch.start()
            self.addCleanup(patch.stop)

    def docker(self, *args, **kwargs):
        self.calls.append(args)
        out = "iocod-sb-one-session iocod-build-abc123 " if args[0] == "inspect" else ""
        return subprocess.CompletedProcess(args, 0, stdout=out)

    def run_sandbox(self, *argv):
        with mock.patch.object(sys, "argv", ["sandbox.py", *argv]), \
                contextlib.redirect_stdout(io.StringIO()):
            sandbox.main()

    def removed_volumes(self):
        return [call[-1] for call in self.calls if call[:2] == ("volume", "rm")]

    def test_down_deletes_screenshots_and_build(self):
        shot = self.folder / "shot.png"
        self.run_sandbox("shot", "one", str(shot))
        self.assertTrue(shot.exists())
        self.run_sandbox("down", "one")
        self.assertFalse(shot.exists())
        self.assertIn("iocod-sb-one-session", self.removed_volumes())
        self.assertIn("iocod-build-abc123", self.removed_volumes())
        # a build another sandbox uses must survive, so its removal is not forced
        self.assertNotIn(("volume", "rm", "-f", "iocod-build-abc123"), self.calls)
        self.assertEqual(list(self.folder.iterdir()), [])

    def test_keep_leaves_them(self):
        shot = self.folder / "shot.png"
        self.run_sandbox("shot", "one", str(shot))
        self.run_sandbox("down", "one", "--keep")
        self.assertTrue(shot.exists())
        self.assertNotIn("iocod-build-abc123", self.removed_volumes())

    def test_other_sandboxes_screenshots_stay(self):
        other = self.folder / "other.png"
        self.run_sandbox("shot", "two", str(other))
        self.run_sandbox("down", "one")
        self.assertTrue(other.exists())


if __name__ == "__main__":
    unittest.main()
