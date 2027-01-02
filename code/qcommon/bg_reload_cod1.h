// Reloading, run the way the stock game does it, on the server and the client
#pragma once
#include "bg_weapon_cod1.h"

typedef enum {
	RELOAD_NONE,
	RELOAD_START,			// getting ready to feed rounds one group at a time
	RELOAD_START_LAST,		// the same, interrupted
	RELOAD_LOOP,			// a magazine, or one group of rounds
	RELOAD_LOOP_LAST,		// the same, interrupted
	RELOAD_END
} reloadState_t;

typedef struct {
	reloadState_t	state;
	int				time;		// msec left in this state
	int				addTime;	// msec until the rounds go in, 0 when they are
} reload_t;

// what happened in a step; more than one bit can be set
#define RELOAD_EV_START		1	// RELOAD_START begins
#define RELOAD_EV_LOOP		2	// a magazine or group begins
#define RELOAD_EV_END		4	// RELOAD_END begins
#define RELOAD_EV_ADD		8	// rounds moved into the weapon
#define RELOAD_EV_DONE		16	// ready again

qboolean BG_WeaponCanReload( const weaponDef_t *def, int clip, int reserve );

// one user command's worth: want is the reload button, interrupt a new press of
// the trigger, ready a weapon with no shot still in progress
int BG_ReloadStep( const weaponDef_t *def, reload_t *reload, int *clip, int *reserve, int msec,
	qboolean want, qboolean interrupt, qboolean ready );

// may the sights be up: no reload, or close enough to its end
qboolean BG_ReloadSightsUp( const weaponDef_t *def, const reload_t *reload );

// what your own weapon is heard doing at these events; "" for nothing
const char *BG_ReloadEventSound( const weaponDef_t *def, int events, int clip );
