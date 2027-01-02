// The stance figure, the stamina gauge and the heavy breathing of a sprint
#include <math.h>
#include "../code/cgame/cg_sprint.h"
#include "bg_public.h"
#include "test.h"

static void TheStanceShowsTheSprint(void) {
	CHECK(CG_Stance(0) == CG_STANCE_STAND);
	CHECK(CG_Stance(PMF_DUCKED) == CG_STANCE_CROUCH);
	CHECK(CG_Stance(PMF_PRONE) == CG_STANCE_PRONE);
	CHECK(CG_Stance(PMF_SPRINTING) == CG_STANCE_SPRINT);
}

// the names the stock hud shaders have, without a folder
static void TheFiguresAreTheStockShaders(void) {
	CHECK(!strcmp(CG_StanceShader(CG_STANCE_STAND, qfalse), "hudStanceStand"));
	CHECK(!strcmp(CG_StanceShader(CG_STANCE_SPRINT, qfalse), "hudStanceSprint"));
	CHECK(!strcmp(CG_StanceShader(CG_STANCE_PRONE, qtrue), "hudFatigueProne"));
}

// Call of Duty alone has no sprint figure: the standing one stays up
static void AMissingFigureFallsBackToStanding(void) {
	int figures[CG_NUM_STANCES] = { 11, 12, 13, 0 };

	CG_StanceFallback(figures);
	CHECK(figures[CG_STANCE_SPRINT] == 11);
	CHECK(figures[CG_STANCE_CROUCH] == 12);

	figures[CG_STANCE_SPRINT] = 14;
	CG_StanceFallback(figures);
	CHECK(figures[CG_STANCE_SPRINT] == 14);
}

static void TheGaugeDrainsFromTheTop(void) {
	float y = 400, h = 40, t1 = -1;

	CG_FatigueGauge(0.0f, &y, &h, &t1);
	CHECK(y == 400 && h == 40 && t1 == 0);

	y = 400, h = 40;
	CG_FatigueGauge(0.75f, &y, &h, &t1);
	CHECK(y == 430 && h == 10 && t1 == 0.75f);

	y = 400, h = 40;
	CG_FatigueGauge(1.0f, &y, &h, &t1);
	CHECK(h == 0);
}

// Breathes every 1.7 s once less than half is left, until fully rested
static void BreathingStartsBelowHalfAndLastsUntilRested(void) {
	cgBreath_t breath = { qfalse, 0 };

	CHECK(!CG_BreathDue(&breath, PMF_SPRINTING, 0.4f, 10000));
	CHECK(CG_BreathDue(&breath, PMF_SPRINTING, 0.6f, 10600));
	CHECK(!CG_BreathDue(&breath, PMF_SPRINTING, 0.7f, 12200));
	CHECK(CG_BreathDue(&breath, PMF_SPRINTING, 0.9f, 12300));
	// still winded after stopping, with more than half back
	CHECK(CG_BreathDue(&breath, 0, 0.2f, 14000));
	CHECK(!CG_BreathDue(&breath, 0, 0.0f, 15700));
	CHECK(!CG_BreathDue(&breath, 0, 0.2f, 20000));
}

// getting tired without sprinting, or a clock that starts again
static void OnlyASprintWinds(void) {
	cgBreath_t breath = { qfalse, 0 };

	CHECK(!CG_BreathDue(&breath, 0, 0.9f, 10000));
	CHECK(CG_BreathDue(&breath, PMF_SPRINTING, 0.9f, 10000));
	CHECK(CG_BreathDue(&breath, PMF_SPRINTING, 0.9f, 500));
}

int main(void) {
	TheStanceShowsTheSprint();
	TheFiguresAreTheStockShaders();
	AMissingFigureFallsBackToStanding();
	TheGaugeDrainsFromTheTop();
	BreathingStartsBelowHalfAndLastsUntilRested();
	OnlyASprintWinds();
	return TEST_RESULT();
}
