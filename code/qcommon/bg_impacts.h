// fx/*_impacts.csv: which effect an impact plays on which surface
#ifndef BG_IMPACTS_H
#define BG_IMPACTS_H

#include "q_shared.h"

#define MAX_IMPACTS		1024	// the two stock UO tables hold about 500

typedef struct {
	char	type[32];		// grenade_explode, rocket_explode, ...
	char	surface[16];
	char	effect[MAX_QPATH];	// empty: nothing plays
} impact_t;

typedef struct {
	impact_t	entries[MAX_IMPACTS];
	int			count;
} impactTable_t;

// the rows a missile's projExplosionType plays: "grenade" gives "grenade_explode"
void BG_ImpactExplodeType( char *out, int size, const char *projExplosionType );
// adds the rows of one file; a row for a type and surface already there replaces it
void BG_ParseImpacts( const char *text, impactTable_t *table );
// surfaceFlags as the map has them. NULL when nothing plays.
const char *BG_ImpactEffect( const impactTable_t *table, const char *type, int surfaceFlags );

// "default" where the map names none
const char *BG_SurfaceName( int surfaceFlags );
// the same as a sound alias spells it: the stock tables have "asphault"
const char *BG_SoundSurfaceName( int surfaceFlags );
// the alias to play instead of a blast's that a surface does not have
qboolean BG_BlastFallback( char *out, int size, const char *alias );

// what an EV_BULLET says of its hit, with BULLET_HEAVY still to be added by
// the caller; ammoType is the weapon file's
int BG_BulletImpactParm( const char *ammoType, int rifleBullet, int surfaceFlags,
	qboolean flesh );
// the sound of that hit, as the player hit hears it if "victim". qfalse: silent
qboolean BG_BulletImpactAlias( char *out, int size, int parm, qboolean victim );

#endif
