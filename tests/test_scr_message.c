// iprintln's arguments become a sentence in the player's language
#include "test.h"
#include "q_shared.h"
#include "../cgame/cg_scrmsg.h"

const char *Localize_GetString( const char *key ) {
	if ( !strcmp( key, "MPSCRIPT_CONNECTED" ) ) {
		return "%s Connected";
	}
	if ( !strcmp( key, "TWO" ) ) {
		return "&&1 and &&2.";
	}
	if ( !strcmp( key, "WEAPON_BAR" ) ) {
		return "BAR";
	}
	return key;
}

static int loadedGame;

void Localize_LoadFile( const char *name ) {
	loadedGame |= !strcmp( name, "game.str" );
}

// F is bound to use; nothing is bound to +jump
int trap_Key_GetKey( const char *binding ) {
	return !strcmp( binding, "+activate" ) ? 'f' : -1;
}

static char out[32];

static const char *Format( const char *msg ) {
	CG_FormatScriptMessage( msg, out, sizeof( out ) );
	return out;
}

int main( void ) {
	// the server's own messages, such as picking up ammunition
	CG_LoadScriptMessages();
	CHECK( loadedGame );
	CHECK( !strcmp( Format( "MPSCRIPT_CONNECTED\x15" "Soap" ), "Soap Connected" ) );
	// an argument is translated too, and extra ones follow
	CHECK( !strcmp( Format( "TWO\x15" "WEAPON_BAR\x15" "x\x15" "!" ), "BAR and x.!" ) );
	// plain text and numbers are just joined
	CHECK( !strcmp( Format( "Score: \x15" "12" ), "Score: 12" ) );
	// a missing argument leaves the placeholder, and the result is cut to fit
	CHECK( !strcmp( Format( "MPSCRIPT_CONNECTED" ), "%s Connected" ) );
	CHECK( strlen( Format( "MPSCRIPT_CONNECTED\x15" "a very long player name indeed, longer" ) ) == sizeof( out ) - 1 );
	// [{command}] is the key bound to it
	CHECK( !strcmp( Format( "Press [{+activate}] now" ), "Press F now" ) );
	CHECK( !strcmp( Format( "[{+jump}]!" ), "+jump!" ) );
	return TEST_RESULT();
}
