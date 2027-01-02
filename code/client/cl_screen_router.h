// Which code shows a screen: the stock menus, or an override registered for
// that screen's name.  Stock is always the fallback, so this only ever answers
// "an override took it" or "draw or open it the stock way".
#ifndef CL_SCREEN_ROUTER_H
#define CL_SCREEN_ROUTER_H

#include "../qcommon/q_shared.h"

#define MAX_SCREEN_OVERRIDES	128

// A screen is a stock menu, by the name in its menuDef, or "scoreboard".
// Either member may be NULL, which leaves that part to stock.
typedef struct {
	// draw the screen for this frame
	qboolean	(*draw)( const char *name );
	// a key pressed or released while it has the keys
	qboolean	(*key)( const char *name, int key, qboolean down );
} screenOverride_t;

// override must stay valid; qfalse if the name is taken or the table is full
qboolean	CL_ScreenRegister( const char *name, const screenOverride_t *override );
void		CL_ScreenClear( void );
qboolean	CL_ScreenDraw( const char *name );
qboolean	CL_ScreenKey( const char *name, int key, qboolean down );

#endif
