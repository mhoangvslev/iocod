// Shellshock presets, scripts/<name>.shock, and what they do while a shock lasts
#ifndef CG_SHOCK_H
#define CG_SHOCK_H

#include "../qcommon/q_shared.h"

typedef struct {
	int			kickPeriod;			// ms between points of the view's sway
	float		kickRadius;			// how far it sways, as a slope
	int			kickFade;			// ms over which the sway dies down at the end
	qboolean	sound;
	int			loopEndDelay;		// ms from the end of the shock to the end of the ringing
	qboolean	mouse;
	float		sensitivity;
	int			mouseFade;			// ms over which the mouse comes back
} cgShock_t;

void CG_ShockParse( const char *text, cgShock_t *shock );

// elapsed and duration in ms. kick: how far the view leans left and up.
void CG_ShockKick( const cgShock_t *shock, int elapsed, int duration, float kick[2] );
float CG_ShockSensitivity( const cgShock_t *shock, int elapsed, int duration );
// whether the ringing plays
qboolean CG_ShockLoop( const cgShock_t *shock, int elapsed, int duration );

#endif
