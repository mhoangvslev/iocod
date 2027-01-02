// How the stock game moves the gun against the view at rest and while turning
#pragma once
#include "bg_weapon_cod1.h"

typedef struct {
	float		idleFactor;		// the stance's share of the idle sway
	vec2_t		turn;			// how far the gun lags a turn: pitch, yaw
	vec2_t		shift;			// and is moved by it: right, up
	vec2_t		lastView;		// pitch and yaw at the last step
	qboolean	started;
} gunSway_t;

// Call once a frame with the view's pitch and yaw
void BG_GunSwayStep( gunSway_t *sway, const weaponDef_t *def, float adsFrac,
		qboolean crouched, qboolean prone, const vec3_t viewAngles, int msec );

// What to add to the view's angles for the gun's, and how far to move the gun
void BG_GunSway( const gunSway_t *sway, const weaponDef_t *def, float adsFrac, int time,
		vec3_t angles, float *right, float *up );

// Where a shot goes: along the gun once the sights are on their way up, else along the view
void BG_GunShotAngles( const gunSway_t *sway, const weaponDef_t *def, float adsFrac, int time,
		const vec3_t view, const vec3_t gunKick, vec3_t angles );

// Where the gun's direction is on a screen `width` pixels wide, from its centre
void BG_GunScreenOfs( const vec3_t view, const vec3_t gun, float fovX, float width,
		float *x, float *y );
