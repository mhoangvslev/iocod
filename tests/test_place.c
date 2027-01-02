// A script's spawn() and setviewpos put a player down standing still, as the
// stock game does; only a teleporter spits them out
#include "g_local.h"
#include "g_place.h"
#include "test.h"

// as the teleporter does: thrown forward, with the controls held for a moment
void TeleportPlayer( gentity_t *player, vec3_t origin, vec3_t angles ) {
	(void)angles;
	VectorCopy( origin, player->client->ps.origin );
	VectorSet( player->client->ps.velocity, 400, 0, 0 );
	player->client->ps.pm_time = 160;
	player->client->ps.pm_flags |= PMF_TIME_KNOCKBACK | PMF_DUCKED;
}

int main( void ) {
	static gentity_t	ent;
	static gclient_t	client;
	vec3_t				origin = { 1, 2, 3 }, angles = { 0, 90, 0 };

	ent.client = &client;
	G_PlacePlayer( &ent, origin, angles );
	CHECK( client.ps.origin[1] == 2 );
	CHECK( VectorLength( client.ps.velocity ) == 0 );
	CHECK( client.ps.pm_time == 0 && client.ps.pm_flags == PMF_DUCKED );
	return TEST_RESULT();
}
