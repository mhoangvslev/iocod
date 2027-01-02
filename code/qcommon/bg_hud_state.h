// What a HUD shows about the local player, filled by the client and read by
// whatever draws the HUD.  Values only: how they are written and where is the
// drawer's business.
#ifndef BG_HUD_STATE_H
#define BG_HUD_STATE_H

#include "q_shared.h"

typedef struct hudState_s {
	int			health;
	qboolean	hasAmmo;	// a living player with a weapon in hand
	qboolean	clipOnly;	// the weapon keeps all its ammunition in the clip
	int			clip, reserve;
	char		modeIcon[MAX_QPATH];	// fire mode, with the ammo; may be empty
} hudState_t;

// ps is NULL when there is no snapshot yet.  Include bg_public.h first, which
// has no include guard.
static ID_INLINE void BG_HudState( hudState_t *out, const playerState_t *ps,
		qboolean weaponActive, qboolean clipOnly, int clip, int reserve,
		const char *modeIcon ) {
	Com_Memset( out, 0, sizeof( *out ) );
	if ( !ps ) {
		return;
	}
	out->health = ps->stats[STAT_HEALTH];
	if ( ps->pm_type == PM_NORMAL && weaponActive ) {
		out->hasAmmo = qtrue;
		out->clipOnly = clipOnly;
		out->clip = clip;
		out->reserve = reserve;
		Q_strncpyz( out->modeIcon, modeIcon, sizeof( out->modeIcon ) );
	}
}

#endif
