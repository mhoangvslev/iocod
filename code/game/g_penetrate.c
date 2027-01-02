#include "g_penetrate.h"

#define WALL_DAMAGE		0.7f	// on top of what the wall costs

typedef struct {
	float	resist;		// per unit of depth, in units of wood
	float	depth;		// deeper walls are never passed
} material_t;

// by the surface type in bits 20 to 24 of the surface flags; none: never passed
static const material_t	materials[32] = {
	{ 1.0f, 12 },		// no material: thin wood
	{ 1.0f, 24 },		// bark
	{ 3.0f, 18 },		// brick
	{ 0.5f, 12 },		// carpet
	{ 0.2f, 40 },		// cloth
	{ 6.0f, 12 },		// concrete
	{ 3.0f, 30 },		// dirt and sandbags
	{ 0, 0 },			// flesh
	{ 0, 0 },			// foliage
	{ 0, 0 },			// glass that does not break
	{ 0, 0 },			// grass
	{ 3.0f, 24 },		// gravel
	{ 0, 0 },			// ice
	{ 5.0f, 8 },		// metal
	{ 3.0f, 30 },		// mud
	{ 0.2f, 40 },		// paper
	{ 1.5f, 24 },		// plaster
	{ 6.0f, 12 },		// rock
	{ 3.0f, 30 },		// sand
	{ 3.0f, 30 },		// snow
	{ 0, 0 },			// water
	{ 1.0f, 24 },		// wood
};

float G_BulletPower( const char *weaponType, const char *weaponClass, qboolean rifleBullet,
		qboolean scoped ) {
	if ( Q_stricmp( weaponType, "bullet" ) ) {
		return 0;
	}
	if ( !Q_stricmp( weaponClass, "pistol" ) ) {
		return 5;
	}
	if ( !Q_stricmp( weaponClass, "smg" ) ) {
		return 6;
	}
	if ( !Q_stricmp( weaponClass, "rifle" ) ) {
		return scoped ? 28 : rifleBullet ? 21 : 14;
	}
	if ( !Q_stricmp( weaponClass, "lmg" ) || !Q_stricmp( weaponClass, "mg" ) ||
			!Q_stricmp( weaponClass, "turret" ) ) {
		return 18;
	}
	return 0;
}

static qboolean ThroughWall( bulletPath_t *path, const trace_t *tr, bulletSolid_t solid ) {
	const material_t	*m = &materials[( tr->surfaceFlags >> 20 ) & 31];
	vec3_t				p;
	float				depth;

	if ( path->walls >= BULLET_MAX_WALLS || m->resist <= 0 ||
			( tr->surfaceFlags & ( SURF_SKY | SURF_NOIMPACT ) ) ) {
		return qfalse;
	}
	// ground and other surfaces with no inside are not walls
	VectorMA( tr->endpos, 0.25f, path->dir, p );
	if ( !solid( p ) ) {
		return qfalse;
	}
	for ( depth = 1; ; depth++ ) {
		if ( depth > m->depth ) {
			return qfalse;
		}
		VectorMA( tr->endpos, depth, path->dir, p );
		if ( !solid( p ) ) {
			break;
		}
	}
	// the far face lies between the last two points: close in on it
	{
		float	in = depth - 1;
		int		i;

		for ( i = 0; i < 3; i++ ) {
			float	mid = ( in + depth ) * 0.5f;

			VectorMA( tr->endpos, mid, path->dir, p );
			if ( solid( p ) ) {
				in = mid;
			} else {
				depth = mid;
			}
		}
		VectorMA( tr->endpos, depth, path->dir, p );
	}
	if ( depth * m->resist >= path->power ) {
		return qfalse;
	}
	path->damage = (int)( path->damage * ( 1.0f - depth * m->resist / path->power ) *
		WALL_DAMAGE + 0.001f );
	path->walls++;
	VectorMA( p, 0.25f, path->dir, path->start );
	return path->damage > 0;
}

qboolean G_BulletThrough( bulletPath_t *path, const trace_t *tr, qboolean player, int dealt,
		bulletSolid_t solid ) {
	if ( path->segments >= BULLET_MAX_SEGMENTS - 1 ) {
		return qfalse;
	}
	if ( player ) {
		if ( !path->rifle ) {
			return qfalse;
		}
		path->damage = dealt / 2;
		VectorCopy( tr->endpos, path->start );
	} else if ( tr->contents & CONTENTS_COD_GLASS ) {
		float	facing = -DotProduct( path->dir, tr->plane.normal );

		// stock: no step at all at a very shallow angle
		VectorMA( tr->endpos, facing > 0.125f ? 0.25f / facing : 0, path->dir, path->start );
	} else if ( tr->entityNum != ENTITYNUM_WORLD || path->power <= 0 ||
			!ThroughWall( path, tr, solid ) ) {
		return qfalse;
	}
	path->segments++;
	return path->damage > 0;
}
