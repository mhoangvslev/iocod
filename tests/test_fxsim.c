// Particles of an effect: how many, where, and how they change
#include "q_shared.h"
#include "cg_fxsim.h"
#include "test.h"

static float randomValue;

static float Random(void) {
	return randomValue;
}

static vec3_t up[3] = { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } };
static vec3_t origin = { 10, 20, 30 };
static efxEffect_t e;

static qboolean Near(float a, float b) {
	return fabs(a - b) < 0.01f;
}

static efxPrim_t *Parse(const char *body) {
	static char text[1024];

	Com_sprintf(text, sizeof(text), "Particle\n{\n%s\n}\n", body);
	CHECK(BG_ParseEfx(text, &e));
	return &e.prims[0];
}

static void TestCountAndLife(void) {
	fxParticle_t p;
	fxState_t s;
	efxPrim_t *prim = Parse("count 2 6\nlife 100 300\ndelay 50");

	randomValue = 0.5f;
	CHECK(FX_SpawnCount(prim, Random) == 4);
	FX_SpawnParticle(&p, prim, origin, up, 1000, Random);
	CHECK(p.born == 1050 && p.life == 200);
	CHECK(!FX_Evaluate(&p, 1049, &s));
	CHECK(FX_Evaluate(&p, 1050, &s));
	CHECK(FX_Evaluate(&p, 1249, &s));
	CHECK(!FX_Evaluate(&p, 1250, &s));

	prim = Parse("life 10");
	CHECK(FX_SpawnCount(prim, Random) == 1);
}

// x of the file runs along the effect's direction, unless the flag says world space
static void TestMotion(void) {
	fxParticle_t p;
	fxState_t s;

	randomValue = 0;
	FX_SpawnParticle(&p, Parse("life 2000\norigin 5 0 0\nvelocity 100 10 0\ngravity -300"),
		origin, up, 0, Random);
	CHECK(FX_Evaluate(&p, 0, &s));
	CHECK(Near(s.origin[0], 10) && Near(s.origin[1], 20) && Near(s.origin[2], 35));
	CHECK(FX_Evaluate(&p, 1000, &s));
	CHECK(Near(s.origin[1], 30));
	CHECK(Near(s.origin[2], 35 + 100 - 150));
	CHECK(Near(s.velocity[2], -200));

	FX_SpawnParticle(&p, Parse("life 2000\nspawnFlags absoluteVel\nvelocity 100 0 0"),
		origin, up, 0, Random);
	CHECK(FX_Evaluate(&p, 1000, &s));
	CHECK(Near(s.origin[0], 110) && Near(s.origin[2], 30));
}

static void TestSphere(void) {
	fxParticle_t p;
	vec3_t d;

	randomValue = 0.75f;
	FX_SpawnParticle(&p, Parse("life 10\nspawnFlags orgOnSphere\nradius 8"), origin, up, 0, Random);
	VectorSubtract(p.origin, origin, d);
	CHECK(Near(VectorLength(d), 8));
}

static void TestCurves(void) {
	fxParticle_t p;
	fxState_t s;
	efxPrim_t *prim;

	randomValue = 0;
	// nothing given: white, opaque, and no change
	FX_SpawnParticle(&p, Parse("life 100"), origin, up, 0, Random);
	CHECK(FX_Evaluate(&p, 50, &s));
	CHECK(s.alpha == 1 && s.size == 1 && s.rgb[0] == 1 && s.rgb[2] == 1);

	prim = Parse("flags useAlpha\nlife 100\nrotation 90\nrotationDelta 100\n"
		"alpha\n{\nstart 1\nend 0\nflags linear\n}\n"
		"size\n{\nstart 4\nend 8\n}\n"
		"length\n{\nstart 10\nend 20\nparm 50\nflags nonlinear\n}\n"
		"rgb\n{\nstart 1 0 0\nend 0 1 0\nflags linear\n}");
	FX_SpawnParticle(&p, prim, origin, up, 0, Random);
	CHECK(FX_Evaluate(&p, 25, &s));
	CHECK(Near(s.alpha, 0.75f));
	CHECK(Near(s.size, 4));				// no flags: stays at the start
	CHECK(Near(s.length, 10));			// nonlinear: holds until parm percent of the life
	CHECK(Near(s.rgb[0], 0.75f) && Near(s.rgb[1], 0.25f));
	CHECK(Near(s.rotation, 92.5f));
	CHECK(FX_Evaluate(&p, 75, &s));
	CHECK(Near(s.length, 15));

	FX_SpawnParticle(&p, Parse("life 100\nsize\n{\nstart 2\nend 6\nparm 50\nflags clamp\n}"),
		origin, up, 0, Random);
	CHECK(FX_Evaluate(&p, 25, &s));
	CHECK(Near(s.size, 4));				// clamp: gets there by parm percent, then holds
	CHECK(FX_Evaluate(&p, 75, &s));
	CHECK(Near(s.size, 6));
}

// The stock flashes are added to the picture, where vertex alpha does nothing:
// without useAlpha the colour itself fades, and stock's is a third as bright
static void TestAlphaDimsColour(void) {
	fxParticle_t p;
	fxState_t s;

	randomValue = 0;
	FX_SpawnParticle(&p, Parse("life 100\nalpha\n{\nstart 0.5\nend 0\nflags linear\n}"),
		origin, up, 0, Random);
	CHECK(FX_Evaluate(&p, 50, &s));
	CHECK(Near(s.alpha, 0.25f));
	CHECK(Near(s.rgb[0], 0.25f) && Near(s.rgb[2], 0.25f));

	// a light's colour is not faded by alpha, only weakened as retail's looks
	CHECK(BG_ParseEfx("Light\n{\nlife 100\nalpha\n{\nstart 0.5\n}\n}\n", &e));
	FX_SpawnParticle(&p, &e.prims[0], origin, up, 0, Random);
	CHECK(FX_Evaluate(&p, 50, &s));
	CHECK(Near(s.rgb[0], 0.25f) && Near(s.rgb[2], 0.25f));
}

static void TestShaderChoice(void) {
	fxParticle_t p;

	randomValue = 0.99f;
	FX_SpawnParticle(&p, Parse("life 10\nshaders\n[\na\nb\nc\n]"), origin, up, 0, Random);
	CHECK(p.item == 2);
}

static const char *knownShader;
static char registered[64];

// as the renderer does: 0 for a name it has neither a script nor an image for
static int Register(const char *name) {
	Q_strncpyz(registered, name, sizeof(registered));
	return !strcmp(name, knownShader);
}

static void TestNames(void) {
	char out[64];

	FX_EffectPath("fx/fire/a", out, sizeof(out));
	CHECK(!strcmp(out, "fx/fire/a.efx"));
	FX_EffectPath("fire/a.efx", out, sizeof(out));
	CHECK(!strcmp(out, "fx/fire/a.efx"));
	// some stock weapon files name it twice over
	FX_EffectPath("fx/fire/a.efx.efx", out, sizeof(out));
	CHECK(!strcmp(out, "fx/fire/a.efx"));

	// the effect's name is a shader script's name, whatever image that draws
	knownShader = "debree/debree_gib_brick_a";
	CHECK(FX_RegisterShader(knownShader, 0, Register) == 1);
	CHECK(!strcmp(registered, "debree/debree_gib_brick_a"));

	// without a script, the image is drawn: blended by its alpha, or added
	knownShader = "$b/gfx/efx_assets/smoke/puff";
	CHECK(FX_RegisterShader("smoke/puff", EFXF_USEALPHA, Register) == 1);
	knownShader = "$a/gfx/effects/spark";
	CHECK(FX_RegisterShader("gfx/effects/spark", 0, Register) == 1);
}

// evenDistribution: the delays of one play are spread over the range, not picked at random
static void TestEvenDistribution(void) {
	fxParticle_t p;
	efxPrim_t *prim = Parse("count 5\nlife 10\ndelay 100 600\nspawnFlags evenDistribution");
	int i;

	randomValue = 0.99f;
	for (i = 0; i < 5; i++) {
		FX_SpawnParticle(&p, prim, origin, up, 0, Random);
		FX_SpreadDelay(&p, prim, 0, i, 5);
		CHECK(p.born == 100 + i * 100);
	}

	prim = Parse("life 10\ndelay 100 600");		// without the flag the random delay stays
	FX_SpawnParticle(&p, prim, origin, up, 0, Random);
	FX_SpreadDelay(&p, prim, 0, 0, 5);
	CHECK(p.born == 595);
}

// an effect kept on a bone (a muzzle flash on the gun) is moved to where the bone is now
static void TestPlace(void) {
	vec3_t at = { 10, 20, 30 };
	vec3_t turned[3] = { { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } };	// facing +y
	fxState_t state = { { 4, 1, 2 }, { 5, 0, 0 } };

	FX_Place(&state, at, turned);
	CHECK(state.origin[0] == 9 && state.origin[1] == 24 && state.origin[2] == 32);
	CHECK(state.velocity[0] == 0 && state.velocity[1] == 5 && state.velocity[2] == 0);
}

// another player's muzzle: a bone of the posed weapon, in that player's frame
static void TestTagPlace(void) {
	vec3_t at = { 100, 200, 30 };
	vec3_t turned[3] = { { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } };	// facing +y
	vec3_t tag = { 20, 2, 40 };
	vec3_t tagAxis[3] = { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } };	// muzzle up
	vec3_t origin, axis[3];

	FX_TagPlace(at, turned, tag, tagAxis, origin, axis);
	CHECK(origin[0] == 98 && origin[1] == 220 && origin[2] == 70);
	CHECK(axis[0][0] == 0 && axis[0][1] == 0 && axis[0][2] == 1);
	CHECK(axis[1][0] == -1 && axis[1][1] == 0 && axis[1][2] == 0);
}

// a casing tumbles as it flies, bounces off what it hits and comes to lie there
static void TestCasing(void) {
	vec3_t at = { 0, 0, 50 }, up = { 0, 0, 1 }, hit = { 10, 0, 0 };
	vec3_t axis[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	static efxEffect_t effect;
	fxParticle_t particle;
	fxState_t state;

	CHECK(BG_ParseEfx("Emitter\n{\nflags useModel usePhysics\nlife 5000\nbounce 0.5\n"
		"angle 10 20 30\nangleDelta 100 0 -100\nvelocity 100 0 0\ngravity -800\n}\n", &effect));
	FX_SpawnParticle(&particle, &effect.prims[0], at, axis, 1000, Random);
	CHECK(FX_Evaluate(&particle, 1500, &state));
	CHECK(state.angles[0] == 60 && state.angles[1] == 20 && state.angles[2] == -20);
	CHECK(state.origin[0] == 50 && state.origin[2] == -50);

	// the file's size scales the model: the stock casing model is several times too big
	{
		vec3_t scaled[3];
		fxState_t small = state;

		small.size = 0.5f;
		VectorClear(small.angles);
		FX_ModelAxis(&small, scaled);
		CHECK(scaled[0][0] == 0.5f && scaled[1][1] == 0.5f && scaled[2][2] == 0.5f && scaled[0][1] == 0);
	}

	// it hits a floor at 1500, coming down at 400
	FX_Bounce(&particle, 1500, hit, up);
	CHECK(FX_Evaluate(&particle, 1500, &state));
	CHECK(state.origin[0] == 10 && state.origin[2] == 0);
	CHECK(state.velocity[0] == 50 && state.velocity[2] == 200);
	CHECK(state.angles[0] == 60);					// it keeps turning from where it was
	CHECK(FX_Evaluate(&particle, 1600, &state) && state.origin[2] > 0);
	CHECK(!FX_Evaluate(&particle, 6000, &state));	// and dies when it would have

	// too slow to hop again, it lies still
	particle.velocity[0] = 5; particle.velocity[2] = -20; particle.acceleration[2] = 0;
	FX_Bounce(&particle, 2000, hit, up);
	CHECK(FX_Evaluate(&particle, 4000, &state));
	CHECK(state.origin[0] == 10 && state.origin[2] == 0 && state.velocity[2] == 0);
	CHECK(state.angles[0] == particle.angles[0]);
}

// a muzzle flash file often only names the effect that draws it
static efxEffect_t runner, sprites;
static int spawned, spawnedAt;

static const efxEffect_t *Load(const char *path) {
	return !strcmp(path, "fx/flash.efx") ? &runner : !strcmp(path, "fx/sprites.efx") ? &sprites : NULL;
}

static void Spawn(const efxEffect_t *effect, const efxPrim_t *prim, int time) {
	CHECK(effect == &sprites && prim == &sprites.prims[0]);
	spawned++;
	spawnedAt = time;
}

static void TestRunner(void) {
	CHECK(BG_ParseEfx("FxRunner\n{\ndelay 50\nplayfx\n[\nsprites\n]\n}\n", &runner));
	CHECK(BG_ParseEfx("Particle\n{\nlife 10\n}\n", &sprites));
	FX_Walk("fx/flash.efx", 100, Load, Spawn, Random);
	CHECK(spawned == 1 && spawnedAt == 150);

	// an effect that plays itself ends
	CHECK(BG_ParseEfx("FxRunner\n{\nplayfx\n[\nflash\n]\n}\n", &runner));
	FX_Walk("fx/flash.efx", 100, Load, Spawn, Random);
	CHECK(spawned == 1);
}

// a tail has to face the viewer as a sprite does, or it is culled: stock shaders
// draw one side only. A sprite's first three corners, as cg_fx orders them, turn
// so that their normal points away from the eye.
static void TestTailFacesViewer(void) {
	static const vec3_t	eyes[] = { { -100, 0, 0 }, { 100, 0, 0 }, { 0, 100, 20 }, { -30, -80, 200 } };
	fxState_t			state;
	vec3_t				corner[4], a, b, normal, away;
	int					i;

	memset(&state, 0, sizeof(state));
	VectorSet(state.velocity, 0, 0, 600);
	state.size = 5;
	state.length = 50;
	for (i = 0; i < 4; i++) {
		FX_TailCorners(&state, eyes[i], corner);
		VectorSubtract(corner[1], corner[0], a);
		VectorSubtract(corner[2], corner[0], b);
		CrossProduct(a, b, normal);
		VectorSubtract(state.origin, eyes[i], away);
		CHECK(DotProduct(normal, away) > 0);
		// as wide as its size each way, trailing back its length
		CHECK(fabs(Distance(corner[0], corner[1]) - 10) < 0.01f);
		CHECK(fabs(corner[2][2] + 50) < 0.01f);
	}
}

// the puffs of a smoke grenade make up its cloud; its embers and other smoke do not
static void TestSmokeCloud(void) {
	efxPrim_t *prim = Parse("life 100\nflags useAlpha\nsize\n{\nstart 20\nend 150\n}");
	const char *grenade = "fx/explosions/grenadesmoke_generic.efx";

	CHECK(FX_IsSmokeCloudPuff(grenade, prim));
	CHECK(!FX_IsSmokeCloudPuff("fx/smoke/chimney.efx", prim));
	CHECK(!FX_IsSmokeCloudPuff("fx/explosions/grenade_generic.efx", prim));

	prim = Parse("life 100\nsize\n{\nstart 20\nend 150\n}");
	CHECK(!FX_IsSmokeCloudPuff(grenade, prim));		// added light: fire, not smoke
	prim = Parse("life 100\nflags useAlpha\nsize\n{\nstart 2\n}");
	CHECK(!FX_IsSmokeCloudPuff(grenade, prim));		// an ember
}

// retail adds a rocket's smoke every 12 ms of flight, all due ones at once
static void TestTrail(void) {
	int last = 1000;

	CHECK(FX_TrailDue(&last, 1000) == 0);	// the frame it appears
	CHECK(FX_TrailDue(&last, 1016) == 2);
	CHECK(last == 1024);
	CHECK(FX_TrailDue(&last, 1020) == 0);
	CHECK(FX_TrailDue(&last, 1120) == 8);
	// a long stall does not flood the effect pool
	CHECK(FX_TrailDue(&last, 60000) == 64);
	CHECK(last >= 60000);
}

int main(void) {
	TestTrail();
	TestTailFacesViewer();
	TestSmokeCloud();
	TestRunner();
	TestPlace();
	TestTagPlace();
	TestCasing();
	TestEvenDistribution();
	TestNames();
	TestCountAndLife();
	TestMotion();
	TestSphere();
	TestCurves();
	TestAlphaDimsColour();
	TestShaderChoice();
	return TEST_RESULT();
}
