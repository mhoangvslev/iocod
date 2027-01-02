// A map gun's bullet marks the world where a line from its muzzle flash ends,
// as the stock client draws it, not where the damaging bullet does
#include "q_shared.h"
#include "surfaceflags.h"
#include "g_turret_impact.h"
#include "test.h"

static vec3_t	traced[2], marked;
static int		hit, marks;
static float	fraction;

void G_BulletTrace(trace_t *tr, vec3_t start, vec3_t end, struct gentity_s *attacker) {
	memset(tr, 0, sizeof(*tr));
	VectorCopy(start, traced[0]);
	VectorCopy(end, traced[1]);
	tr->fraction = fraction;
	tr->surfaceFlags = fraction < 1 ? SURF_NODAMAGE : 0;
	tr->entityNum = hit;
	VectorSubtract(end, start, tr->endpos);
	VectorMA(start, fraction, tr->endpos, tr->endpos);
}

void G_FxBulletImpact(const char *weaponClass, const vec3_t origin, const vec3_t normal, int surfaceFlags) {
	CHECK(!strcmp(weaponClass, "turret"));
	VectorCopy(origin, marked);
	marks++;
}

int main(void) {
	const vec3_t flash = { 10, 20, 13 }, ahead = { 0, 90, 0 };
	vec3_t end;
	int surface = -1;

	// along the gun from the flash, as far as retail looks
	hit = ENTITYNUM_WORLD;
	fraction = 0.05f;
	CHECK(ENTITYNUM_NONE == G_TurretImpact(NULL, "turret", flash, ahead, end, &surface));
	CHECK(surface == SURF_NODAMAGE);			// what its sound is picked by
	CHECK(fabs(end[1] - 520) < 0.1f);		// where the tracer goes
	CHECK(Distance(traced[0], flash) < 0.01f);
	CHECK(fabs(traced[1][1] - 10020) < 0.1f && fabs(traced[1][2] - 13) < 0.1f);
	CHECK(marks == 1 && fabs(marked[1] - 520) < 0.1f);

	// nothing there, nothing drawn
	fraction = 1;
	hit = ENTITYNUM_NONE;
	CHECK(ENTITYNUM_NONE == G_TurretImpact(NULL, "turret", flash, ahead, end, &surface));
	CHECK(marks == 1);
	CHECK(fabs(end[1] - 10020) < 0.1f);

	// a player's hit is the damaging bullet's to show
	fraction = 0.05f;
	hit = 3;
	CHECK(G_TurretImpact(NULL, "turret", flash, ahead, end, &surface) == 3);
	CHECK(marks == 1);
	return TEST_RESULT();
}
