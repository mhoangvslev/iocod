#ifdef STANDALONE
#include "g_local.h"
#include "g_scr_viewkick.h"

void G_ScrViewKick( gentity_t *ent, float force, const vec3_t source ) {
	gclient_t	*client = ent->client;

	if ( force < 0 ) {
		return;
	}
	// P_DamageFeedback turns these into the kick at the end of the frame
	client->damage_blood = ( (int)force * client->ps.stats[STAT_MAX_HEALTH] + 50 ) / 100;
	VectorSubtract( client->ps.origin, source, client->damage_from );
	client->damage_fromWorld = qfalse;
}
#endif
