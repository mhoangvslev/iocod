// The strings the stock game's messages and hints come from
#include <string.h>
#include "q_shared.h"
#include "cg_scrmsg.h"
#include "test.h"

static qboolean	vehicles;

void Localize_LoadFile( const char *name ) {
	vehicles |= !strcmp( name, "gmi_vehicle.str" );
}
const char *Localize_GetString( const char *key ) {
	return !strcmp( key, "GMI_VEHICLE_FLAK88_HINT" ) ?
		"Press [{+activate}] to use the Flak88" : key;
}
int trap_Key_GetKey( const char *binding ) {
	return !strcmp( binding, "+activate" ) ? 'f' : 0;
}

int main( void ) {
	char	text[MAX_STRING_CHARS];

	CG_LoadScriptMessages();
	CHECK( vehicles );
	CG_FormatScriptMessage( "GMI_VEHICLE_FLAK88_HINT", text, sizeof( text ) );
	CHECK( !strcmp( text, "Press F to use the Flak88" ) );
	return TEST_RESULT();
}
