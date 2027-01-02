// The icon over a player's head: self.headicon and self.headiconteam. It
// travels in the player's entityState_t.generic1, which the CoD gametypes do
// not otherwise use: the icon's CS_HEADICONS number in the low five bits, who
// sees it in the two above.
#ifndef BG_HEADICON_H
#define BG_HEADICON_H

#include "../qcommon/q_shared.h"
// include bg_public.h first: it has no include guard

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

#endif
