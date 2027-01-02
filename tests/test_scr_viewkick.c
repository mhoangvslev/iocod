// self viewkick(force, source)
#include "g_local.h"
#include "test.h"
#include "g_scr_viewkick.h"

int main( void ) {
	gentity_t	ent;
	gclient_t	client;
	vec3_t		source = { 100, 0, 0 };

	memset( &ent, 0, sizeof( ent ) );
	memset( &client, 0, sizeof( client ) );
	ent.client = &client;
	client.ps.stats[STAT_MAX_HEALTH] = 200;
	ent.health = 150;

	// the force is a percentage of full health, rounded
	G_ScrViewKick( &ent, 63, source );
	CHECK( client.damage_blood == 126 );
	// the direction runs from the source to the player, as for a real hit
	CHECK( client.damage_from[0] == -100 && client.damage_from[1] == 0 );
	CHECK( !client.damage_fromWorld );
	// no health is lost
	CHECK( ent.health == 150 );
	// a negative force does nothing
	client.damage_blood = 0;
	G_ScrViewKick( &ent, -1, source );
	CHECK( client.damage_blood == 0 );
	return TEST_RESULT();
}
