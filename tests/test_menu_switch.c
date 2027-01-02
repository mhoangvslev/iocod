// Every stock menu is drawn and given keys through ui_shared, so that is where
// an override takes one over, by name.
#include "test.h"
#include "../code/ui/ui_shared.h"

int trap_PC_ReadToken(int handle, pc_token_t *token) { return 0; }
int trap_PC_SourceFileAndLine(int handle, char *filename, int *line) { return 0; }

static int		backgrounds, scripts, draws, keys;
static char		asked[64];

static void DrawHandlePic(float x, float y, float w, float h, qhandle_t asset) { backgrounds++; }
static void SetColor(const vec4_t v) {}
static void RunScript(char **p) { scripts++; }
static void StartSound(sfxHandle_t sfx, int channel) {}

static qboolean ScreenDraw(const char *name) {
	draws++;
	Q_strncpyz(asked, name, sizeof(asked));
	return !strcmp(name, "team_americangerman");
}

static qboolean ScreenKey(const char *name, int key, qboolean down) {
	keys++;
	return !strcmp(name, "team_americangerman");
}

int main(void) {
	static displayContextDef_t	dc;
	static menuDef_t			menu;
	static char					ours[] = "team_americangerman", theirs[] = "main";
	static char					onAnyKey[] = "custom";

	dc.drawHandlePic = DrawHandlePic;
	dc.setColor = SetColor;
	dc.runScript = RunScript;
	dc.startLocalSound = StartSound;
	String_Init();
	Init_Display(&dc);

	menu.window.flags = WINDOW_VISIBLE;
	menu.fullScreen = qtrue;
	menu.onAnyKey = onAnyKey;
	menu.window.name = ours;

	// no switch set: stock does everything
	Menu_Paint(&menu, qfalse);
	Menu_HandleKey(&menu, 'a', qtrue);
	CHECK(backgrounds == 1 && scripts == 1);

	dc.screenDraw = ScreenDraw;
	dc.screenKey = ScreenKey;

	// a menu that is taken over gets neither stock drawing nor stock keys
	Menu_Paint(&menu, qfalse);
	Menu_HandleKey(&menu, 'a', qtrue);
	CHECK(draws == 1 && keys == 1 && !strcmp(asked, ours));
	CHECK(backgrounds == 1 && scripts == 1);

	// any other menu is still stock's
	menu.window.name = theirs;
	Menu_Paint(&menu, qfalse);
	Menu_HandleKey(&menu, 'a', qtrue);
	CHECK(draws == 2 && keys == 2);
	CHECK(backgrounds == 2 && scripts == 2);

	// a closed menu is not drawn by anyone
	menu.window.flags = 0;
	menu.window.name = ours;
	Menu_Paint(&menu, qfalse);
	CHECK(draws == 2 && backgrounds == 2);

	return TEST_RESULT();
}
