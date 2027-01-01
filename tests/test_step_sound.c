// Footstep aliases by surface
#include "../code/cgame/cg_stepsound.h"
#include "test.h"

int main(void) {
	char name[64];

	CG_StepAlias(name, sizeof(name), "step_run", 19 << 20);
	CHECK(!strcmp(name, "step_run_snow"));
	// other surface flags do not matter
	CG_StepAlias(name, sizeof(name), "land", (1 << 20) | 0x2001);
	CHECK(!strcmp(name, "land_bark"));
	// the stock alias files spell it this way
	CG_StepAlias(name, sizeof(name), "step_run", 22 << 20);
	CHECK(!strcmp(name, "step_run_asphault"));
	// no type, or one that does not exist
	CG_StepAlias(name, sizeof(name), "step_run", 0);
	CHECK(!strcmp(name, "step_run_dirt"));
	CG_StepAlias(name, sizeof(name), "step_run", 31 << 20);
	CHECK(!strcmp(name, "step_run_dirt"));
	return TEST_RESULT();
}
