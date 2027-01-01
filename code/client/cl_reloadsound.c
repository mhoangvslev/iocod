#include "cl_reloadsound.h"
#include "../qcommon/bg_weapon_cod1.h"

// the sound system's, kept to itself so that the tests can stand in for it
void S_StopShapedSound( int entnum, int sfx, qboolean local );

static struct {
	int			sfx;		// 0 when no reload is being heard
	qboolean	local;
} reloading_[MAX_GENTITIES];

// at most one waiting bolt a player; an empty alias is a free slot
static boltSound_t bolts[MAX_CLIENTS];

static loopFire_t loops[MAX_CLIENTS];

static void DropBolt( int entnum ) {
	if ( entnum >= 0 && entnum < MAX_CLIENTS ) {
		bolts[entnum].alias[0] = 0;
	}
}

void CL_ReloadSoundStarted( int entnum, int sfx, qboolean local ) {
	if ( entnum < 0 || entnum >= MAX_GENTITIES ) {
		return;
	}
	reloading_[entnum].sfx = sfx;
	reloading_[entnum].local = local;
}

static void Cut( int entnum ) {
	DropBolt( entnum );
	if ( entnum >= 0 && entnum < MAX_CLIENTS ) {
		loops[entnum].loop[0] = 0;
	}
	if ( entnum >= 0 && entnum < MAX_GENTITIES && reloading_[entnum].sfx ) {
		S_StopShapedSound( entnum, reloading_[entnum].sfx, reloading_[entnum].local );
		reloading_[entnum].sfx = 0;
	}
}

// a finished reload is left to ring out
static void Forget( int entnum ) {
	if ( entnum >= 0 && entnum < MAX_GENTITIES ) {
		reloading_[entnum].sfx = 0;
	}
}

void CL_ReloadSoundUpdate( int entnum, qboolean reloading, qboolean done ) {
	if ( done ) {
		Forget( entnum );
	} else if ( !reloading ) {
		Cut( entnum );
	}
}

void CL_ReloadSoundAct( int entnum, int act ) {
	if ( act == WEAPON_ACT_SWITCH || act == WEAPON_ACT_MELEE || act == WEAPON_ACT_NONE ) {
		Cut( entnum );
	} else if ( act == WEAPON_ACT_RELOAD_END ) {
		Forget( entnum );
	}
}

void CL_BoltSoundQueue( int entnum, const char *alias, const float *origin, int at ) {
	boltSound_t	*b;

	if ( entnum < 0 || entnum >= MAX_CLIENTS ) {
		return;
	}
	b = &bolts[entnum];
	b->entnum = entnum;
	b->at = at;
	b->local = origin == NULL;
	if ( origin ) {
		VectorCopy( origin, b->origin );
	}
	Q_strncpyz( b->alias, alias, sizeof( b->alias ) );
}

qboolean CL_BoltSoundNext( int now, boltSound_t *out ) {
	int	i;

	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		if ( bolts[i].alias[0] && now >= bolts[i].at ) {
			*out = bolts[i];
			DropBolt( i );
			return qtrue;
		}
	}
	return qfalse;
}

void CL_LoopFireShot( int entnum, const char *loop, const char *stop, const float *origin, int until ) {
	loopFire_t	*l;

	if ( entnum < 0 || entnum >= MAX_CLIENTS ) {
		return;
	}
	l = &loops[entnum];
	l->until = until;
	VectorCopy( origin, l->origin );
	Q_strncpyz( l->loop, loop, sizeof( l->loop ) );
	Q_strncpyz( l->stop, stop, sizeof( l->stop ) );
}

loopFireState_t CL_LoopFireFrame( int entnum, int now, loopFire_t *out ) {
	loopFire_t	*l;

	if ( entnum < 0 || entnum >= MAX_CLIENTS || !loops[entnum].loop[0] ) {
		return LOOPFIRE_SILENT;
	}
	l = &loops[entnum];
	*out = *l;
	if ( now < l->until ) {
		return LOOPFIRE_PLAYING;
	}
	l->loop[0] = 0;
	return LOOPFIRE_ENDED;
}
