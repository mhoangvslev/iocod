// Sound alias files (soundaliases/*.csv)
#include <math.h>
#include "q_shared.h"
#include "bg_soundalias.h"
#include "test.h"

#define HEADER "name,sequence,file,vol_min,vol_max,pitch_min,pitch_max,dist_min,dist_max," \
	"channel,type,probability,loop,masterslave,loadspec,lod_min,lod_max,subtitle\r\n"

static float randomValue;

static float Random(void) {
	return randomValue;
}

static void Load(const char *text) {
	SA_Clear();
	SA_AddFile("test.csv", text, "mp_test", "uo");
	SA_Finish();
}

static void ReadsColumnsByTheirHeader(void) {
	const soundAlias_t *a;

	Load("# a comment,,\r\n,name,the name of the alias\r\n\r\n" HEADER
		"# Menu sounds,,,\r\n"
		"shot,2,weapons/shot.wav,0.5,0.7,0.9,1.1,7,3500,weapon,streamed,5,looping,master,,0,1800,\"Bang, \"\"loud\"\"\"\r\n");
	CHECK(SA_Count() == 1);
	a = SA_Find("SHOT", NULL);
	CHECK(a != NULL);
	if (!a)
		return;
	CHECK(!strcmp(a->file, "weapons/shot.wav"));
	CHECK(a->sequence == 2);
	CHECK(a->volMin == 0.5f && a->volMax == 0.7f);
	CHECK(a->pitchMin == 0.9f && a->pitchMax == 1.1f);
	CHECK(a->distMin == 7 && a->distMax == 3500);
	CHECK(a->lodMin == 0 && a->lodMax == 1800);
	CHECK(a->channel == SA_CHANNEL_WEAPON);
	CHECK(a->streamed && a->looping && a->master && !a->slave);
	CHECK(a->probability == 5);
}

static void FillsRetailDefaults(void) {
	const soundAlias_t *a;

	// columns in another order, most of them missing, one unknown
	Load("name,colour,vol_min,file,masterslave\n"
		"step,red,0.4,step.wav,0.3\n");
	a = SA_Find("step", NULL);
	CHECK(a != NULL);
	if (!a)
		return;
	CHECK(a->volMin == 0.4f && a->volMax == 0.4f);
	CHECK(a->pitchMin == 1 && a->pitchMax == 1);
	CHECK(a->distMin == 120 && a->distMax == 600);
	CHECK(a->lodMin < 0);
	CHECK(a->probability == 1);
	CHECK(a->channel == SA_CHANNEL_AUTO);
	CHECK(!a->streamed && !a->looping && !a->master);
	CHECK(a->slave && a->slaveVolume == 0.3f);
}

static void SkipsRowsWithoutNameOrFile(void) {
	Load(HEADER ",,orphan.wav\nnofile,,\nok,,ok.wav\n");
	CHECK(SA_Count() == 1);
}

static void MatchesLoadspecs(void) {
	CHECK(SA_LoadspecMatches("", "mp_foy", "uo"));
	CHECK(SA_LoadspecMatches("mp_kursk mp_foy", "mp_foy", "uo"));
	CHECK(!SA_LoadspecMatches("mp_foy_night", "mp_foy", "uo"));
	CHECK(!SA_LoadspecMatches("menu", "mp_foy", "uo"));
	CHECK(SA_LoadspecMatches("menu", "menu", "uo"));
	CHECK(!SA_LoadspecMatches("credits", "menu", "uo"));
	CHECK(SA_LoadspecMatches("game_uo", "mp_foy", "uo"));
	CHECK(!SA_LoadspecMatches("game_main", "mp_foy", "uo"));
	CHECK(SA_LoadspecMatches("game_main", "mp_carentan", "main"));
	CHECK(SA_LoadspecMatches("all_mp", "mp_foy", "uo"));
	CHECK(!SA_LoadspecMatches("all_sp", "mp_foy", "uo"));
	CHECK(SA_LoadspecMatches("! airfield game_uo", "mp_carentan", "main"));
	CHECK(!SA_LoadspecMatches("! airfield game_uo", "mp_foy", "uo"));
	CHECK(!SA_LoadspecMatches("! airfield mp_foy", "mp_foy", "uo"));
	CHECK(!SA_LoadspecMatches("! all_mp", "mp_foy", "uo"));
	CHECK(SA_LoadspecMatches("MP_Foy", "mp_foy", "uo"));
}

static void LeavesOutOtherMaps(void) {
	Load(HEADER "a,,a.wav,,,,,,,,,,,,mp_other\nb,,b.wav,,,,,,,,,,,,mp_test\n");
	CHECK(SA_Count() == 1);
	CHECK(SA_Find("b", NULL) != NULL);
}

// retail keeps the row of the file whose name sorts last
static void KeepsOneRowPerSequence(void) {
	const soundAlias_t *a;
	int count;

	SA_Clear();
	SA_AddFile("b.csv", HEADER "hit,1,new.wav\nhit,2,two.wav\n", "mp_test", "uo");
	SA_AddFile("a.csv", HEADER "Hit,1,old.wav\n", "mp_test", "uo");
	SA_Finish();
	a = SA_Find("hit", &count);
	CHECK(count == 2);
	if (count != 2)
		return;
	CHECK(!strcmp(a[0].file, "new.wav"));
	CHECK(!strcmp(a[1].file, "two.wav"));
}

static void PicksByDistance(void) {
	Load(HEADER "fire,1,near.wav,,,,,,,,,,,,,0,1800\nfire,2,far.wav,,,,,,,,,,,,,1800,8500\n");
	randomValue = 0;
	CHECK(!strcmp(SA_Pick("fire", 100, Random)->file, "near.wav"));
	CHECK(!strcmp(SA_Pick("fire", 1800, Random)->file, "far.wav"));
	CHECK(SA_Pick("fire", 9000, Random) == NULL);
	CHECK(SA_Pick("fire", -1, Random) != NULL);
	CHECK(SA_Pick("nothing", 0, Random) == NULL);
}

static void PicksByProbability(void) {
	int i, common = 0;

	Load(HEADER "x,1,rare.wav,,,,,,,,,1\nx,2,common.wav,,,,,,,,,3\n");
	// each draw of the running total sees every value of an even spread
	for (i = 0; i < 100; i++) {
		randomValue = (i + 0.5f) / 100;
		if (!strcmp(SA_Pick("x", 0, Random)->file, "common.wav"))
			common++;
	}
	CHECK(common == 75);
}

// retail does not play the same row twice in a row when there are three or more
static void AvoidsRepeats(void) {
	const soundAlias_t *last, *next;
	int i;

	Load(HEADER "s,1,a.wav\ns,2,b.wav\ns,3,c.wav\n");
	randomValue = 0.99f;
	last = SA_Pick("s", 0, Random);
	for (i = 0; i < 6; i++) {
		next = SA_Pick("s", 0, Random);
		CHECK(next && next != last);
		last = next;
	}
}

// a fake game directory
static const char *fakeSpec;

static char *FakeRead(const char *path) {
	const char *text = NULL;

	if (!strcmp(path, "soundloadspecs/mp/mp_test.csv"))
		text = fakeSpec;
	else if (!strcmp(path, "soundaliases/a.csv"))
		text = HEADER "first,1,a.wav,1,1,1,1,1,2,auto,,1,,,,,,\r\n";
	else if (!strcmp(path, "soundaliases/b.csv"))
		text = HEADER "second,1,b.wav,1,1,1,1,1,2,auto,,1,,,,,,\r\n";
	return text ? strdup(text) : NULL;
}

static void FakeRelease(char *text) {
	free(text);
}

static char **FakeList(const char *dir, const char *ext, int *count) {
	static char a[] = "a.csv", b[] = "b.csv";
	static char *names[] = { a, b };

	*count = !strcmp(dir, "soundaliases") && !strcmp(ext, ".csv") ? 2 : 0;
	return names;
}

static void FakeFreeList(char **files) {
}

static const saFiles_t fakeFiles = { FakeRead, FakeRelease, FakeList, FakeFreeList };

static void LoadsTheFilesOfTheMap(void) {
	fakeSpec = "# spec\r\nb.csv\r\n";
	SA_LoadMap("mp_test", "uo", &fakeFiles);
	CHECK(SA_Count() == 1 && SA_Find("second", NULL));
}

// Call of Duty without United Offensive ships no load specs
static void LoadsEveryFileWithoutASpec(void) {
	fakeSpec = NULL;
	SA_LoadMap("mp_test", "main", &fakeFiles);
	CHECK(SA_Count() == 2 && SA_Find("first", NULL) && SA_Find("second", NULL));
}

static void FadesLinearlyWithDistance(void) {
	CHECK(SA_Falloff(0, 100, 500) == 1);
	CHECK(SA_Falloff(100, 100, 500) == 1);
	CHECK(SA_Falloff(300, 100, 500) == 0.5f);
	CHECK(SA_Falloff(500, 100, 500) == 0);
	CHECK(SA_Falloff(9000, 100, 500) == 0);
	CHECK(SA_Falloff(200, 100, 100) == 0);
}

// retail draws volume and pitch from their ranges and plays at 0.8 of the volume
static void DrawsVolumeAndPitch(void) {
	Load("name,file,vol_min,vol_max,pitch_min,pitch_max\nv,v.wav,0.5,1.5,0.9,1.1\n");
	CHECK(fabs(SA_Volume(SA_Find("v", NULL), 0) - 0.4f) < 0.001f);
	CHECK(fabs(SA_Volume(SA_Find("v", NULL), 0.5f) - 0.8f) < 0.001f);
	CHECK(fabs(SA_Pitch(SA_Find("v", NULL), 0.5f) - 1.0f) < 0.001f);
}

// a looping sound is added again every frame and must not be drawn again
static void KeepsALoop(void) {
	soundLoop_t loop;
	const soundAlias_t *a;

	memset(&loop, 0, sizeof(loop));
	Load(HEADER
		"hum,1,one.wav,0.2,0.8,1,1,10,100,auto,,1,looping,,,,,\r\n"
		"hum,2,two.wav,0.2,0.8,1,1,10,100,auto,,1,looping,,,,,\r\n"
		"drip,1,drip.wav,0.5,0.5,1,1,10,100,auto,,1,looping,,,,,\r\n");
	randomValue = 0;
	a = SA_Loop(&loop, "hum", Random);
	CHECK(a && !strcmp(a->file, "two.wav"));	// a roll of 0 draws the last row
	CHECK(fabsf(loop.volume - SA_Volume(a, 0)) < 0.001f);
	randomValue = 0.99f;
	CHECK(SA_Loop(&loop, "HUM", Random) == a);
	CHECK(fabsf(loop.volume - SA_Volume(a, 0)) < 0.001f);
	CHECK(!strcmp(SA_Loop(&loop, "drip", Random)->file, "drip.wav"));
	CHECK(SA_Loop(&loop, "nothing", Random) == NULL);

	// the aliases of the next map replace these rows
	Load(HEADER "drip,1,other.wav,0.5,0.5,1,1,10,100,auto,,1,looping,,,,,\r\n");
	CHECK(!strcmp(SA_Loop(&loop, "drip", Random)->file, "other.wav"));
}

// Call of Duty alone has no sprint step aliases: the running ones stand in
static void SprintStepsFallBackToRunning(void) {
	Load(HEADER "step_run_dirt,1,run.wav,0.5,0.5,1,1,10,100,auto,,,,,,,,\r\n"
		"step_sprint_snow,1,sprint.wav,0.5,0.5,1,1,10,100,auto,,,,,,,,\r\n"
		"step_run_snow,1,runsnow.wav,0.5,0.5,1,1,10,100,auto,,,,,,,,\r\n");
	CHECK(SA_Pick("step_sprint_dirt", 0, Random) != NULL);
	CHECK(!strcmp(SA_Pick("step_sprint_dirt", 0, Random)->file, "run.wav"));
	CHECK(!strcmp(SA_Pick("step_sprint_snow", 0, Random)->file, "sprint.wav"));
	CHECK(SA_Pick("step_sprint_wood", 0, Random) == NULL);
	CHECK(SA_Pick("gear_rattle_sprint", 0, Random) == NULL);
}

// Call of Duty's own rows, and one of United Offensive's files beneath them
static char underlayOwn[] = HEADER "step_run_dirt,1,run.wav,1,1,1,1,10,100,auto,,,,,,,,\n";
static char underlayUO[] = HEADER
	"step_sprint_dirt,1,uosprint.wav,1,1,1,1,10,100,auto,,,,,,,,\n"
	"gear_rattle_sprint,1,rattle.wav,1,1,1,1,10,100,auto,,,,,,,,\n"
	"fatigue_breath,1,breath.wav,1,1,1,1,10,100,auto,,,,,,,,\n"
	"step_run_dirt,2,uorun.wav,1,1,1,1,10,100,auto,,,,,,,,\n"
	"weap_uo_only,1,gun.wav,1,1,1,1,10,100,auto,,,,,,,,\n";

static char *UnderlayRead(const char *path) {
	if (!strcmp(path, "soundaliases/iw_sound.csv")) return underlayOwn;
	if (!strcmp(path, "soundaliases/generic_mp_sound.csv")) return underlayUO;
	return NULL;
}

static void UnderlayRelease(char *text) {
	(void)text;
}

static char **UnderlayList(const char *dir, const char *ext, int *count) {
	static char *names[] = { "iw_sound.csv" };
	(void)dir;
	(void)ext;
	*count = 1;
	return names;
}

static void UnderlayFreeList(char **names) {
	(void)names;
}

static const saFiles_t underlayFiles = { UnderlayRead, UnderlayRelease, UnderlayList, UnderlayFreeList };

// under Call of Duty, United Offensive's files give only what it lacks
static void TakesTheSprintSoundsOnly(void) {
	SA_LoadMap("mp_carentan", "main", &underlayFiles);
	CHECK(!strcmp(SA_Find("step_sprint_dirt", NULL)->file, "uosprint.wav"));
	CHECK(SA_Find("gear_rattle_sprint", NULL) != NULL);
	CHECK(SA_Find("fatigue_breath", NULL) != NULL);
	CHECK(!strcmp(SA_Find("step_run_dirt", NULL)->file, "run.wav"));
	CHECK(SA_Find("weap_uo_only", NULL) == NULL);
}

int main(void) {
	TakesTheSprintSoundsOnly();
	SprintStepsFallBackToRunning();
	FadesLinearlyWithDistance();
	DrawsVolumeAndPitch();
	ReadsColumnsByTheirHeader();
	FillsRetailDefaults();
	SkipsRowsWithoutNameOrFile();
	MatchesLoadspecs();
	LeavesOutOtherMaps();
	KeepsOneRowPerSequence();
	PicksByDistance();
	PicksByProbability();
	AvoidsRepeats();
	LoadsTheFilesOfTheMap();
	LoadsEveryFileWithoutASpec();
	KeepsALoop();
	return TEST_RESULT();
}
