// The reload or bolt sound each player is hearing, so that it can be stopped
// when the reload or the bolt is interrupted.  The stock game lets it play on.
#pragma once
#include "../qcommon/q_shared.h"

void CL_ReloadSoundStarted( int entnum, int sfx, qboolean local );
// this frame of a weapon run by the client: stops the sound of a reload that
// ended without being done
void CL_ReloadSoundUpdate( int entnum, qboolean reloading, qboolean done );
// what another player did, a weaponAct_t; WEAPON_ACT_NONE is their death
void CL_ReloadSoundAct( int entnum, int act );

// A bolt is worked a while after its shot, so its sound waits its turn.  The
// cuts above drop it too.
typedef struct {
	int			entnum, at;
	qboolean	local;
	vec3_t		origin;
	char		alias[MAX_QPATH];
} boltSound_t;

// origin NULL for the player's own weapon
void CL_BoltSoundQueue( int entnum, const char *alias, const float *origin, int at );
// takes one sound that is due
qboolean CL_BoltSoundNext( int now, boltSound_t *out );
