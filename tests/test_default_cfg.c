// The config run at startup: the multiplayer one when the game data has it
#include "test.h"
#include "q_shared.h"
#include "qcommon.h"

int main( void ) {
	// Call of Duty ships single player binds in default.cfg and multiplayer ones in default_mp.cfg
	Stub_SetFile( "default_mp.cfg", "bind SHIFT \"+sprint\"\n" );
	CHECK( !strcmp( Com_DefaultConfigName(), "default_mp.cfg" ) );

	// data without one, such as a Quake 3 mod
	Stub_SetFile( "default.cfg", "bind SHIFT \"+speed\"\n" );
	CHECK( !strcmp( Com_DefaultConfigName(), "default.cfg" ) );

	return TEST_RESULT();
}
