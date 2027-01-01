"""Tests for misc/scoreboard.py. They need no game data and no server."""

import argparse
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "misc"))
import load_test  # noqa: E402
import scoreboard  # noqa: E402


class LoadOne(unittest.TestCase):
    def test_passes_every_option_the_load_test_reads(self):
        output = b"GSC: scripting active\nFrames run: 500\n"
        run = subprocess.CompletedProcess([], 0, stdout=output)
        with tempfile.TemporaryDirectory() as folder:
            options = argparse.Namespace(build=folder, data=folder, wait=1,
                                         min_frames=1, timeout=1, logs=None)
            with mock.patch.object(load_test, "find_one", return_value=Path(folder) / "server"), \
                    mock.patch.object(load_test.subprocess, "run", return_value=run):
                result = scoreboard.load_one(options, "main", "mp_carentan", "dm")
        self.assertEqual([], result["problems"])


if __name__ == "__main__":
    unittest.main()
