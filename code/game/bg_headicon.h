// The icon over a player's head: self.headicon and self.headiconteam. It
// travels in the player's entityState_t.generic1, which the CoD gametypes do
// not otherwise use: the icon's CS_HEADICONS number in the low five bits, who
// sees it in the two above.
#ifndef BG_HEADICON_H
#define BG_HEADICON_H

#include "../qcommon/q_shared.h"
// include bg_public.h first: it has no include guard

// as retail: the sprite's radius, its height over the head bone, and over the
// player's origin (the feet) when the model has no such bone
#define	HEADICON_RADIUS		6.66f
#define	HEADICON_OVER_HEAD	18
#define	HEADICON_OVER_FEET	72

static ID_INLINE int BG_PackHeadIcon( int icon, const char *team ) {
	int	who = 0;

	if ( icon <= 0 || icon >= MAX_HEADICONS ) {
		return 0;
	}
	if ( !Q_stricmp( team, "allies" ) ) {
		who = TEAM_RED;
	} else if ( !Q_stricmp( team, "axis" ) ) {
		who = TEAM_BLUE;
	}
	return icon | ( who << 5 );
}

// the icon a viewer on this team sees, 0 for none
static ID_INLINE int BG_VisibleHeadIcon( int packed, int viewerTeam ) {
	int	who = ( packed >> 5 ) & 3;

	if ( who && who != viewerTeam && viewerTeam != TEAM_SPECTATOR ) {
		return 0;
	}
	return packed & ( MAX_HEADICONS - 1 );
}

// head is the head bone's position within the posed model, or NULL
static ID_INLINE void BG_HeadIconOrigin( const vec3_t origin, vec3_t axis[3],
		const float *head, vec3_t out ) {
	int	i;

	VectorCopy( origin, out );
	if ( !head ) {
		out[2] += HEADICON_OVER_FEET;
		return;
	}
	for ( i = 0; i < 3; i++ ) {
		VectorMA( out, head[i], axis[i], out );
	}
	out[2] += HEADICON_OVER_HEAD;
}

#endif
