// The server command for a script sound
#include "g_sound.h"
#include "test.h"

int main(void) {
	char out[128];
	float origin[3] = { 10.4f, -20, 30 };

	CHECK(G_SoundCommand(out, sizeof(out), "MP_announcer_allies_win", 0, NULL));
	CHECK(!strcmp(out, "snd \"MP_announcer_allies_win\""));
	CHECK(G_SoundCommand(out, sizeof(out), "bomb_tick", 7, origin));
	CHECK(!strcmp(out, "snd \"bomb_tick\" 7 10 -20 30"));
	// a name that would end the quoting or the command
	CHECK(!G_SoundCommand(out, sizeof(out), "", 0, NULL));
	CHECK(!G_SoundCommand(out, sizeof(out), "a\"b", 0, NULL));
	CHECK(!G_SoundCommand(out, sizeof(out), "a\nb", 0, NULL));
	return TEST_RESULT();
}
