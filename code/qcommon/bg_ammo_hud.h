// The ammo counter, as the stock cgame writes and places it: the rounds in the
// magazine at the left of its box, a bar in the middle and the spare ones
// against the right.  A weapon that keeps its ammunition in the clip, a grenade
// or a Panzerfaust, shows one number in the middle.
#ifndef BG_AMMO_HUD_H
#define BG_AMMO_HUD_H

#include "q_shared.h"

#define	AMMO_COUNT_MAX	999

typedef struct {
	char	clip[8];	// empty when there is only one number to show
	char	spare[8];
} ammoCounter_t;

static ID_INLINE void BG_AmmoCounter( qboolean clipOnly, int clip, int reserve,
		ammoCounter_t *out ) {
	if ( clipOnly ) {
		out->clip[0] = '\0';
		reserve = clip;
	} else {
		// always two characters wide
		Com_sprintf( out->clip, sizeof( out->clip ), "%2i",
			clip < AMMO_COUNT_MAX ? clip : AMMO_COUNT_MAX );
	}
	Com_sprintf( out->spare, sizeof( out->spare ), "%i",
		reserve < AMMO_COUNT_MAX ? reserve : AMMO_COUNT_MAX );
}

// x of each part in the counter's box; width is that of the text
static ID_INLINE float BG_AmmoClipX( float x, float w ) {
	return x;
}

static ID_INLINE float BG_AmmoBarX( float x, float w, float width ) {
	return x + ( w - width ) * 0.5f;
}

static ID_INLINE float BG_AmmoSpareX( float x, float w, float width, qboolean besideClip ) {
	return x + ( w - width ) * ( besideClip ? 1.0f : 0.5f );
}

#endif
