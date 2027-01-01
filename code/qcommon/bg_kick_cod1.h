// Recoil, worked out the way the stock game does it
#pragma once
#include "bg_weapon_cod1.h"

// angles in degrees, velocities in degrees a second
typedef struct {
	vec3_t	viewAngles;		// added to the player's aim
	vec3_t	viewVel;
	vec3_t	gunAngles;		// turns the weapon model against the view
	vec3_t	gunVel;
} weaponKick_t;

// one shot; rnd is four numbers from 0 to 1: view pitch and yaw, gun pitch and yaw
void BG_WeaponKickFire( weaponKick_t *kick, const weaponDef_t *def, float adsFrac, const float rnd[4] );
void BG_WeaponKickStep( weaponKick_t *kick, const weaponDef_t *def, float adsFrac, int msec );
