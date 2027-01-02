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

static char loaded[512];

void Localize_LoadFile( const char *name ) {
	Q_strcat( loaded, sizeof( loaded ), va( " %s ", name ) );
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

// A script's chat line carries a string key after the sender's name
static const char *Chat( const char *line ) {
	static char text[64];
	Q_strncpyz( text, line, sizeof( text ) );
	CG_TranslateChat( text, sizeof( text ) );
	return text;
}

int main( void ) {
	// the server's own messages, such as picking up ammunition
	CG_LoadScriptMessages();
	CHECK( strstr( loaded, " game.str " ) != NULL );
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
	CHECK( !strcmp( Chat( "Soap: \x15" "WEAPON_BAR" ), "Soap: BAR" ) );
	CHECK( !strcmp( Chat( "Soap: WEAPON_BAR" ), "Soap: WEAPON_BAR" ) );	// typed by a player
	// the files the stock multiplayer scripts' keys are in
	{
		static const char *files[] = { "mpscript", "gmi_mp", "quickmessage",
			"gmi_quickmessage", "sd", "re", "re_obj", "tdm", "dm" };
		int i;

		CG_LoadScriptMessages();
		for ( i = 0; i < ARRAY_LEN( files ); i++ ) {
			CHECK( strstr( loaded, va( " %s.str ", files[i] ) ) != NULL );
		}
	}
	return TEST_RESULT();
}
