// What a bullet goes through: glass and players as the stock game lets it, and
// walls by their material when the server turns that on
#ifndef G_PENETRATE_H
#define G_PENETRATE_H

#include "../qcommon/q_shared.h"

// the CoD maps' bit for breakable glass, which bullets hit but bodies do not
#define CONTENTS_COD_GLASS	0x10

#define BULLET_MAX_SEGMENTS	13	// stock: no more than 12 continuations
#define BULLET_MAX_WALLS	2

typedef struct {
	vec3_t		start;		// of the next trace; the end never moves
	vec3_t		dir;		// unit
	int			damage;		// carried, before range falloff
	int			segments;
	int			walls;
	qboolean	rifle;		// rifleBullet: goes on through players
	float		power;		// through walls, in units of wood; 0 stops at them
} bulletPath_t;

typedef qboolean (*bulletSolid_t)( const vec3_t point );

// Power through walls of a bullet weapon
float G_BulletPower( const char *weaponType, const char *weaponClass, qboolean rifleBullet,
	qboolean scoped );

// After the bullet hit something at tr, dealing dealt (with range falloff, no
// hit location): qtrue if it goes on, with path set up for the next trace
qboolean G_BulletThrough( bulletPath_t *path, const trace_t *tr, qboolean player, int dealt,
	bulletSolid_t solid );

#endif
