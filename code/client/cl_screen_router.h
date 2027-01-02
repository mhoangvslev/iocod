// Which code shows a screen: the stock menus, or an override registered for
// that screen's name.  Stock is always the fallback, so this only ever answers
// "an override took it" or "draw or open it the stock way".
#ifndef CL_SCREEN_ROUTER_H
#define CL_SCREEN_ROUTER_H

#include "../qcommon/q_shared.h"

#define MAX_SCREEN_OVERRIDES	32

typedef struct {
	// open the screen, or draw it for this frame.  qfalse leaves it to stock
	qboolean	(*show)( const char *name );
	// close it, if it is a screen that stays open.  May be NULL
	void		(*hide)( const char *name );
} screenOverride_t;

// override must stay valid; qfalse if the name is taken or the table is full
qboolean	CL_ScreenRegister( const char *name, const screenOverride_t *override );
void		CL_ScreenClear( void );
qboolean	CL_ScreenShow( const char *name );
// the "openmenu" and "closemenu" console commands; qtrue if stock must not run
qboolean	CL_ScreenCommand( const char *cmd, const char *arg );

#endif
