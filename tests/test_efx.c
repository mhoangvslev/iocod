// The effect files are read into primitives. The text below is made up, in the stock layout.
#include "q_shared.h"
#include "bg_efx.h"
#include "test.h"

static const char *spark =
	"// a comment\n"
	"Particle\n"
	"{\n"
	"\tname\t\t\t\tCopy of Unnamed Particle 0\n"
	"\tflags\t\t\t\tusePhysics useAlpha\n"
	"\tspawnFlags\t\t\torgOnSphere axisFromSphere\n"
	"\tcount\t\t\t\t2 5\n"
	"\tlife\t\t\t\t200\n"
	"\tvelocity\t\t\t700 1 2 500 -1 1.5e+002\n"
	"\torigin\t\t\t\t3 4 5\n"
	"\tgravity\t\t\t\t-300\n"
	"\trgb\n"
	"\t{\n"
	"\t\tstart\t\t\t0.5 0.25 0\n"
	"\t\tend\t\t\t\t1 1 1 0 0 0\n"
	"\t\tflags\t\t\trandom linear\n"
	"\t}\n"
	"\trotationAccel\t\t1 2\n"
	"\trotationClamp\t\t3\n"
	"\tnonUniformScale\t\t4\n"
	"\tvelocityClamp\t\t5 6 7\n"
	"\tsize\n"
	"\t{\n"
	"\t\tend\t\t\t\t2 8\n"
	"\t\tparm\t\t\t40\n"
	"\t\tflags\t\t\tnonlinear\n"
	"\t}\n"
	"\tshaders\n"
	"\t[\n"
	"\t\tgfx/a\n"
	"\t\tgfx/b\n"
	"\t]\n"
	"}\n"
	"\n"
	"Emitter\n"
	"{\n"
	"\tflags\t\t\t\temitFx\n"
	"\tdensity\t\t\t\t4\n"
	"\temitfx\n"
	"\t[\n"
	"\t\tfx/smoke\n"
	"\t]\n"
	"}\n";

static efxEffect_t e;

static void TestPrimitives(void) {
	efxPrim_t *p = &e.prims[0];

	CHECK(BG_ParseEfx(spark, &e));
	CHECK(e.numPrims == 2);
	CHECK(e.numSkipped == 0);
	CHECK(p->type == EFX_PARTICLE);
	CHECK(p->flags == (EFXF_USEPHYSICS | EFXF_USEALPHA));
	CHECK(p->spawnFlags == (EFXS_ORGONSPHERE | EFXS_AXISFROMSPHERE));
	CHECK(p->count.set && p->count.min == 2 && p->count.max == 5);
	CHECK(p->life.min == 200 && p->life.max == 200);
	CHECK(!p->delay.set);
	CHECK(p->gravity.min == -300);
	CHECK(p->rotationAccel.max == 2 && p->rotationClamp.min == 3);
	CHECK(p->nonUniformScale.min == 4 && p->velocityClamp.max[2] == 7);
	// three numbers are one vector, six are the two ends of a range
	CHECK(p->origin.min[0] == 3 && p->origin.max[2] == 5);
	CHECK(p->velocity.min[0] == 700 && p->velocity.max[0] == 500);
	CHECK(p->velocity.max[2] == 150);
}

static void TestCurves(void) {
	efxPrim_t *p = &e.prims[0];

	CHECK(p->rgbStart.set && p->rgbStart.min[1] == 0.25f && p->rgbStart.max[1] == 0.25f);
	CHECK(p->rgbEnd.min[0] == 1 && p->rgbEnd.max[0] == 0);
	CHECK(p->rgbFlags == (EFXC_RANDOM | EFXC_LINEAR));
	CHECK(!p->size.start.set);
	CHECK(p->size.end.min == 2 && p->size.end.max == 8);
	CHECK(p->size.parm.min == 40);
	CHECK(p->size.flags == EFXC_NONLINEAR);
	CHECK(!p->alpha.start.set && !p->alpha.end.set);
}

static void TestLists(void) {
	efxList_t *shaders = &e.prims[0].lists[EFXL_SHADERS];
	efxList_t *children = &e.prims[1].lists[EFXL_EMITFX];

	CHECK(shaders->count == 2);
	CHECK(!strcmp(e.items[shaders->first], "gfx/a"));
	CHECK(!strcmp(e.items[shaders->first + 1], "gfx/b"));
	CHECK(e.prims[1].type == EFX_EMITTER);
	CHECK(e.prims[1].density.min == 4);
	CHECK(children->count == 1 && !strcmp(e.items[children->first], "fx/smoke"));
}

// Anything unknown is counted, and what follows it is still read
static void TestUnknown(void) {
	CHECK(BG_ParseEfx(
		"Blob\n{\n size\n {\n  end 1\n }\n}\n"
		"Decal\n{\n shine 3\n glow\n {\n  end 1\n }\n extras\n [\n  x\n ]\n flags sticky\n life 5\n}\n", &e));
	CHECK(e.numPrims == 1);
	CHECK(e.prims[0].type == EFX_DECAL);
	CHECK(e.prims[0].life.min == 5);
	CHECK(e.numSkipped == 5);

	CHECK(!BG_ParseEfx("", &e));
	CHECK(!BG_ParseEfx("Particle\n", &e));
	CHECK(BG_ParseEfx("Light\n{\n life 10\n", &e));		// cut off file: keeps what it has
}

static void TestLimits(void) {
	static char text[32768];
	int i;

	strcpy(text, "Particle\n{\n shaders\n [\n");
	for (i = 0; i < EFX_MAX_ITEMS + 3; i++)
		strcat(text, "  s\n");
	strcat(text, " ]\n}\n");
	for (i = 0; i < EFX_MAX_PRIMS; i++)
		strcat(text, "Line\n{\n}\n");

	CHECK(BG_ParseEfx(text, &e));
	CHECK(e.numPrims == EFX_MAX_PRIMS);
	CHECK(e.numItems == EFX_MAX_ITEMS);
	CHECK(e.prims[0].lists[EFXL_SHADERS].count == EFX_MAX_ITEMS);
	CHECK(e.numSkipped == 4);
}

int main(void) {
	TestPrimitives();
	TestCurves();
	TestLists();
	TestUnknown();
	TestLimits();
	return TEST_RESULT();
}
