// Which config sets the defaults at startup

#include "q_shared.h"
#include "qcommon.h"

/*
=================
Com_DefaultConfigName

Call of Duty keeps the single player binds in default.cfg and the multiplayer
ones in default_mp.cfg
=================
*/
const char *Com_DefaultConfigName( void ) {
	if ( FS_ReadFile( "default_mp.cfg", NULL ) > 0 ) {
		return "default_mp.cfg";
	}
	return "default.cfg";
}
