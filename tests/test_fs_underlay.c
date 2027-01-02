// What Call of Duty takes from United Offensive's packs when both are installed
#include "q_shared.h"
#include "fs_underlay.h"
#include "test.h"

int main(void) {
	// the sprint figure, its gauge and the sounds
	CHECK(FS_UnderlayServes("gfx/hud/stance_sprint.dds", qfalse));
	CHECK(FS_UnderlayServes("scripts/gmi_hud.shader", qfalse));
	CHECK(FS_UnderlayServes("scripts/gmi_hud.shader", qtrue));
	CHECK(FS_UnderlayServes("Sound/player/breath.wav", qfalse));
	CHECK(FS_UnderlayServes("soundaliases/generic_mp_sound.csv", qfalse));
	// listing it would load every United Offensive alias into Call of Duty
	CHECK(!FS_UnderlayServes("soundaliases/generic_mp_sound.csv", qtrue));
	// nothing else: these would change Call of Duty's rules, sounds and menus
	CHECK(!FS_UnderlayServes("soundloadspecs/mp/default.csv", qfalse));
	CHECK(!FS_UnderlayServes("animscripts/squadmate.gsc", qfalse));
	CHECK(!FS_UnderlayServes("weapons/mp/mg34_mp", qtrue));
	CHECK(!FS_UnderlayServes("maps/mp/mp_kursk.bsp", qtrue));
	CHECK(!FS_UnderlayServes("default_mp.cfg", qfalse));
	CHECK(!FS_UnderlayServes("scripts/other.shader", qfalse));

	// only under Call of Duty itself
	CHECK(FS_UnderlayWanted("main", "", ""));
	CHECK(!FS_UnderlayWanted("main", "", "uo"));
	CHECK(!FS_UnderlayWanted("main", "uo", ""));
	CHECK(!FS_UnderlayWanted("main", "", "mymod"));
	CHECK(!FS_UnderlayWanted("baseq3", "", ""));
	return TEST_RESULT();
}
