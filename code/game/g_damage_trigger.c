#include "g_damage_trigger.h"
#include "bg_public.h"

// the means of death it sorts are CoD's
#ifdef STANDALONE

static int IgnoredBy( int mod )
{
	switch ( mod ) {
	case MOD_PISTOL_BULLET:     return TRIGGER_DAMAGE_PISTOL_NO;
	case MOD_RIFLE_BULLET:
	case MOD_HEAD_SHOT:         return TRIGGER_DAMAGE_RIFLE_NO;
	case MOD_GRENADE:
	case MOD_PROJECTILE:
	case MOD_MORTAR:
	case MOD_DYNAMITE:          return TRIGGER_DAMAGE_PROJ_NO;
	case MOD_EXPLOSIVE:
	case MOD_AIRSTRIKE:         return TRIGGER_DAMAGE_EXPLOSION_NO;
	case MOD_GRENADE_SPLASH:
	case MOD_PROJECTILE_SPLASH:
	case MOD_MORTAR_SPLASH:
	case MOD_DYNAMITE_SPLASH:   return TRIGGER_DAMAGE_SPLASH_NO;
	case MOD_MELEE:             return TRIGGER_DAMAGE_MELEE_NO;
	default:                    return TRIGGER_DAMAGE_MISC_NO;
	}
}

qboolean G_DamageTriggerHit( int spawnflags, int threshold, int accumulate,
                             int *total, int mod, int damage )
{
	if ( damage <= 0 || damage < threshold || ( spawnflags & IgnoredBy( mod ) ) ) {
		return qfalse;
	}
	if ( accumulate <= 0 ) {
		return qtrue;
	}
	*total += damage;
	if ( *total < accumulate ) {
		return qfalse;
	}
	*total = 0;
	return qtrue;
}

qboolean G_SegmentTouchesBox( const vec3_t start, const vec3_t end,
                              const vec3_t mins, const vec3_t maxs )
{
	float enter = 0.0f, leave = 1.0f;
	int i;

	for ( i = 0; i < 3; i++ ) {
		float delta = end[i] - start[i];
		float a, b;

		if ( delta == 0.0f ) {
			if ( start[i] < mins[i] || start[i] > maxs[i] ) {
				return qfalse;
			}
			continue;
		}
		a = ( mins[i] - start[i] ) / delta;
		b = ( maxs[i] - start[i] ) / delta;
		if ( a > b ) {
			float swap = a;
			a = b;
			b = swap;
		}
		if ( a > enter ) {
			enter = a;
		}
		if ( b < leave ) {
			leave = b;
		}
		if ( enter > leave ) {
			return qfalse;
		}
	}
	return qtrue;
}

#endif
