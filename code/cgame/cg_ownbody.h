// Whether cgame shows a player's body and what it does with their weapon
#ifndef CG_OWNBODY_H
#define CG_OWNBODY_H

#include "../qcommon/q_shared.h"

// your own only from outside, where it is drawn as anyone else's
static ID_INLINE qboolean CG_BodyShown( int number, int ownNumber, qboolean thirdPerson ) {
	return number != ownNumber || thirdPerson;
}

#endif
