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


class Gametypes(unittest.TestCase):
    def test_reads_them_from_the_engine(self):
        source = (scoreboard.ROOT / scoreboard.GAMETYPE_SOURCE).read_text()
        self.assertEqual(scoreboard.known_gametypes(source),
                         {"dm", "tdm", "hq", "sd", "re", "bel", "dom", "ctf", "bas"})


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


SOURCE = """
static int G_Scr_NoopReturn0( gsc_Context *ctx )
{
    (void)ctx;
    return 0;
}
static int G_Scr_NoopNoneString( gsc_Context *ctx )
{
    gsc_add_string( ctx, "none" );
    return 1;
}
static int GScr_PlaySound( gsc_Context *ctx )   { return G_Scr_NoopReturn0( ctx ); }
static int GScr_Offhand( gsc_Context *ctx )     { return G_Scr_NoopNoneString( ctx ); }
static int GScr_Real( gsc_Context *ctx )        { G_Do( ctx ); return G_Scr_NoopReturn0( ctx ); }
static void register_all( void )
{
    gsc_register_function( c, n, "playsound", GScr_PlaySound, 0 );
    gsc_register_function( c, n, "offhand", GScr_Offhand, 0 );
    gsc_register_function( c, n, "direct", G_Scr_NoopNoneString, 0 );
    gsc_register_function( c, n, "real", GScr_Real, 0 );
}
"""


class EngineBuiltins(unittest.TestCase):
    def test_a_call_to_a_noop_helper_is_empty(self):
        have = scoreboard.engine_builtins(SOURCE)
        for name in ("playsound", "offhand", "direct"):
            self.assertEqual(have[("function", name)], "empty", name)
        self.assertEqual(have[("function", "real")], "implemented")


if __name__ == "__main__":
    unittest.main()
