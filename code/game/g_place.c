#include "g_local.h"
#include "g_place.h"

void G_PlacePlayer( gentity_t *player, vec3_t origin, vec3_t angles ) {
	TeleportPlayer( player, origin, angles );
	VectorClear( player->client->ps.velocity );
	player->client->ps.pm_time = 0;
	player->client->ps.pm_flags &= ~PMF_TIME_KNOCKBACK;
	VectorClear( player->s.pos.trDelta );
}
