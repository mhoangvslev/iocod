#include "../qcommon/q_shared.h"
#include "bg_public.h"
#include "g_corpse.h"

int G_CorpseRemovalDelay( void ) {
#ifdef STANDALONE
	return 0;		// no sinking into the ground, as Quake 3 does
#else
	return 5000;
#endif
}

qboolean G_CorpseTakesDamage( int health ) {
#ifdef STANDALONE
	return qfalse;
#else
	return health > GIB_HEALTH;
#endif
}
