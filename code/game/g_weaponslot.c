// Names of the player's weapon slots

#include "../qcommon/q_shared.h"
#include "g_weaponslot.h"
#include "../qcommon/surfaceflags.h"

/*
=================
G_WeaponSlotNumber

A slot name or number to its index, -1 if it is neither
=================
*/
int G_WeaponSlotNumber( const char *name ) {
	static const char *names[] = {
		"primary", "primaryb", "pistol", "grenade", "smokegrenade", "satchel", "binocular"
	};
	int i;

	for ( i = 0; i < ARRAY_LEN( names ); i++ ) {
		if ( !Q_stricmp( name, names[i] ) ) {
			return i;
		}
	}
	if ( name[0] >= '0' && name[0] <= '9' ) {
		return atoi( name );
	}
	return -1;
}

/*
=================
G_WeaponPickup

What a weapon lying there gives. As in United Offensive, walking into one takes
only the ammunition of a weapon already carried; a new one needs the use key.
=================
*/
pickup_t G_WeaponPickup( const char *const *held, int numSlots, const char *name,
	qboolean used, int *slot ) {
	int i;

	for ( i = 0; i < numSlots; i++ ) {
		if ( !Q_stricmp( held[i], name ) ) {
			*slot = i;
			return PICKUP_AMMO;
		}
	}
	return used ? PICKUP_WEAPON : PICKUP_NONE;
}

pickupHint_t G_PickupHint( const char *const *held, int numSlots, int current, int slot,
	const char *name, qboolean roomForAmmo, int *other ) {
	qboolean	drop;
	int			at;

	if ( G_WeaponPickup( held, numSlots, name, qfalse, &at ) == PICKUP_AMMO ) {
		return roomForAmmo ? HINT_AMMO : HINT_NONE;
	}
	at = G_PickupSlot( held, current, slot, &drop );
	if ( at < 0 ) {
		return HINT_NONE;
	}
	*other = at;
	return drop ? HINT_SWAP : HINT_TAKE;
}

int G_CappedAmmo( int have, int now, int others, int cap ) {
	if ( cap <= 0 || now + others <= cap ) {
		return now;
	}
	return cap - others > have ? cap - others : have;
}

// the stock game's words for it; walking over what fits no more says nothing
void G_PickupMessage( char *out, int size, qboolean added, qboolean used,
	qboolean clipOnly, const char *name ) {
	const char	*key = NULL;

	out[0] = '\0';
	if ( added ) {
		key = clipOnly ? "GAME_PICKUP_CLIPONLY_AMMO" : "GAME_PICKUP_AMMO";
	} else if ( used ) {
		key = "GAME_PICKUP_CANTCARRYMOREAMMO";
	}
	if ( key ) {
		Com_sprintf( out, size, "%s\x15%s", key, name );
	}
}

// the localized-string message of a hint; current is what a swap gives up
void G_HintMessage( char *out, int size, pickupHint_t hint, const char *name,
	const char *current ) {
	out[0] = '\0';
	switch ( hint ) {
	case HINT_TAKE:
		Com_sprintf( out, size, "Hold USE [{+activate}] to pick up the &&1\x15%s", name );
		break;
	case HINT_SWAP:
		Com_sprintf( out, size, "Hold USE [{+activate}] to swap &&1 for &&2\x15%s\x15%s",
			current, name );
		break;
	case HINT_AMMO:
		Com_sprintf( out, size, "Press USE [{+activate}] to pickup the &&1 ammo\x15%s", name );
		break;
	default:
		break;
	}
}

// the first weapon with ammunition, else the first one, else -1
int G_NextWeaponSlot( const char *const *held, const int *ammo, int numSlots ) {
	int i, any = -1;

	for ( i = 0; i < numSlots; i++ ) {
		if ( !held[i][0] ) {
			continue;
		}
		if ( ammo[i] > 0 ) {
			return i;
		}
		if ( any < 0 ) {
			any = i;
		}
	}
	return any;
}

int G_DrySwitchSlot( const char *const *held, const int *ammo, int numSlots ) {
	int i = G_NextWeaponSlot( held, ammo, numSlots );

	return i >= 0 && ammo[i] > 0 ? i : -1;
}

// a maximum of 0 is no maximum
int G_TakeAmmo( int have, int offered, int max ) {
	if ( max > 0 && have + offered > max ) {
		return have > max ? have : max;
	}
	return have + offered;
}

/*
=================
G_PickupSlot

The slot for a new weapon that belongs in "slot", -1 if there is no room.
"drop" says that what is in it has to be thrown down. The two primary slots are
0 and 1, and with both full only the one in hand is given up.
=================
*/
int G_PickupSlot( const char *const *held, int current, int slot, qboolean *drop ) {
	*drop = qfalse;
	if ( slot > 1 ) {
		*drop = held[slot][0] != '\0';
		return slot;
	}
	if ( !held[0][0] ) {
		return 0;
	}
	if ( !held[1][0] ) {
		return 1;
	}
	if ( current != 0 && current != 1 ) {
		return -1;
	}
	*drop = qtrue;
	return current;
}

#define USE_RANGE	128.0f
#define USE_DOT		0.76f
#define USE_OFF		256.0f	// what looking at the edge of the cone costs

float G_UseScore( const vec3_t eye, const vec3_t forward, const vec3_t point ) {
	vec3_t	dir;
	float	dist, dot;

	VectorSubtract( point, eye, dir );
	dist = VectorNormalize( dir );
	dot = DotProduct( forward, dir );
	if ( dist > USE_RANGE || dist < 1.0f || dot < USE_DOT ) {
		return -1;
	}
	return dist + USE_OFF * ( 1.0f - dot ) / ( 1.0f - USE_DOT );
}

void G_UsePoint( qboolean brush, const vec3_t origin, const vec3_t absmin,
		const vec3_t absmax, vec3_t point ) {
	if ( brush ) {
		VectorAdd( absmin, absmax, point );
		VectorScale( point, 0.5f, point );
		return;
	}
	VectorCopy( origin, point );
	point[2] += 8;
}

qboolean G_UseSeen( const vec3_t eye, const vec3_t point, int passEntity,
		void ( *trace )( trace_t *results, const vec3_t start, const vec3_t mins,
			const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask ) ) {
	trace_t	tr;

	trace( &tr, eye, NULL, NULL, point, passEntity, CONTENTS_SOLID );
	return tr.fraction >= 1 || tr.entityNum != ENTITYNUM_WORLD;
}

void G_ScriptHintCommand( char *out, int size, const char *message ) {
	char	safe[256], *c;

	Q_strncpyz( safe, message, sizeof( safe ) );
	// a quote would end the command's argument
	for ( c = safe; *c; c++ ) {
		if ( *c == '"' ) {
			*c = '\'';
		}
	}
	Com_sprintf( out, size, "hint \"hintActivate\" 0 \"%s\"", safe );
}

int G_HealthGain( int health, int max, int percent ) {
	if ( health <= 0 || health >= max ) {
		return 0;
	}
	health += max * percent / 100;
	return health > max ? max : health;
}

qboolean G_SelectsSlot( int current, int slot, const char *name ) {
	return name[0] && slot != current;
}
