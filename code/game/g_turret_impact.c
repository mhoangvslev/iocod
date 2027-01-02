// The stock client traces a map gun's impacts itself, from tag_flash along the
// gun, so they land near: the server's bullet passes over the ground there.
#include "g_local.h"

#ifdef STANDALONE

#include "g_fx.h"
#include "g_hitbox.h"
#include "g_turret_impact.h"

#define	TURRET_IMPACT_RANGE	10000.0f

int G_TurretImpact( gentity_t *gunner, const char *weaponClass, const vec3_t flash,
		const vec3_t angles, vec3_t end, int *surfaceFlags ) {
	vec3_t	start, forward;
	trace_t	tr;

	VectorCopy( flash, start );
	AngleVectors( angles, forward, NULL, NULL );
	VectorMA( start, TURRET_IMPACT_RANGE, forward, end );
	G_BulletTrace( &tr, start, end, gunner );
	*surfaceFlags = 0;
	if ( tr.fraction >= 1.0f ) {
		return ENTITYNUM_NONE;
	}
	VectorCopy( tr.endpos, end );
	*surfaceFlags = tr.surfaceFlags;
	// hits on players are shown where the damage is done
	if ( tr.entityNum < MAX_CLIENTS ) {
		return tr.entityNum;
	}
	G_FxBulletImpact( weaponClass, tr.endpos, tr.plane.normal, tr.surfaceFlags );
	return ENTITYNUM_NONE;
}

#endif // STANDALONE
