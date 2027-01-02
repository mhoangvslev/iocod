// self.headicon and self.headiconteam, as they travel in entityState_t.generic1
#include "q_shared.h"
#include "bg_public.h"
#include "bg_headicon.h"
#include "test.h"

// where the icon goes for a player at (100,200,30) turned to face +y
static void position( void ) {
	vec3_t	origin = { 100, 200, 30 };
	vec3_t	axis[3] = { { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } };
	vec3_t	head = { 4, 1, 60 };	// the head bone in the model
	vec3_t	out;

	// retail: 18 above the head bone, wherever the pose put it
	BG_HeadIconOrigin( origin, axis, head, out );
	CHECK( out[0] == 99 && out[1] == 204 && out[2] == 108 );

	// no head bone: 72 above the feet
	BG_HeadIconOrigin( origin, axis, NULL, out );
	CHECK( out[0] == 100 && out[1] == 200 && out[2] == 102 );
}

int main( void ) {
	int	all = BG_PackHeadIcon( 31, "none" );
	int	allies = BG_PackHeadIcon( 3, "allies" );
	int	axis = BG_PackHeadIcon( 1, "axis" );

	position();

	// fits the 8 bits the field has on the wire
	CHECK( all >= 0 && all < 256 && allies < 256 && axis < 256 );

	// no team: everyone sees it
	CHECK( BG_VisibleHeadIcon( all, TEAM_RED ) == 31 );
	CHECK( BG_VisibleHeadIcon( all, TEAM_BLUE ) == 31 );
	CHECK( BG_VisibleHeadIcon( BG_PackHeadIcon( 2, "" ), TEAM_FREE ) == 2 );

	// a team's icon is for that team and for spectators
	CHECK( BG_VisibleHeadIcon( allies, TEAM_RED ) == 3 );
	CHECK( BG_VisibleHeadIcon( allies, TEAM_BLUE ) == 0 );
	CHECK( BG_VisibleHeadIcon( axis, TEAM_BLUE ) == 1 );
	CHECK( BG_VisibleHeadIcon( axis, TEAM_RED ) == 0 );
	CHECK( BG_VisibleHeadIcon( axis, TEAM_SPECTATOR ) == 1 );

	// no icon, or one that was never precached
	CHECK( BG_PackHeadIcon( 0, "allies" ) == 0 );
	CHECK( BG_VisibleHeadIcon( 0, TEAM_RED ) == 0 );
	return TEST_RESULT();
}
