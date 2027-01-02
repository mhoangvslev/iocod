// Putting a player somewhere, without the shove of a teleporter.
#ifndef G_PLACE_H
#define G_PLACE_H

#include "../qcommon/q_shared.h"

struct gentity_s;

/* Moves the player to origin, facing angles, and leaves them standing still. */
void G_PlacePlayer( struct gentity_s *player, vec3_t origin, vec3_t angles );

#endif
