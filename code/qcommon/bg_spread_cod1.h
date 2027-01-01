// Hip fire spread, worked out the way the stock game does it
#ifndef BG_SPREAD_COD1_H
#define BG_SPREAD_COD1_H

#include "bg_weapon_cod1.h"

// what the player did during one move
typedef struct {
	float    frametime;	// seconds
	float    turnDelta;	// degrees of pitch plus yaw, both positive
	qboolean moving;	// a move key is held
	qboolean airborne;
	qboolean ducked;
	qboolean prone;
	qboolean ads;		// aiming down the sights
} aimSpread_t;

// The scale runs from 0 (the stance's minimum) to 255 (hipSpreadMax)
float BG_AimSpreadStep( const weaponDef_t *def, float scale, const aimSpread_t *in );
float BG_AimSpreadFire( const weaponDef_t *def, float scale, qboolean ads );
// Half angle of the shot cone in degrees
float BG_AimSpread( const weaponDef_t *def, float scale, qboolean prone, qboolean ducked, qboolean ads );

#endif
