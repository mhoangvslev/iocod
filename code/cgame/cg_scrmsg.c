/*
The game sends a script message's arguments separated by \x15, as the script
passed them: iprintln(&"MPSCRIPT_CONNECTED", self) is the key and a name.
When the first names a string with "%s" (or "&&1") in it, the others fill
those in; otherwise they are all written one after the other.
*/
#include "../qcommon/q_shared.h"
#include "cg_scrmsg.h"

const char *Localize_GetString( const char *key );
void Localize_LoadFile( const char *name );
int trap_Key_GetKey( const char *binding );

// the string files that the stock scripts' messages come from
void CG_LoadScriptMessages( void ) {
	static const char *files[] = { "mpscript", "gmi_mp", "gmi_ctf", "gmi_dom",
		"gmi_bas", "gmi_rank", "gmi_weapon", "weapon", "mpmenu", "hq", "bel",
		"patch_1_3", "game", "gmi_vehicle", "cgame", "quickmessage", "gmi_quickmessage",
		"sd", "re", "re_obj", "tdm", "dm" };
	int i;

	for ( i = 0; i < ARRAY_LEN( files ); i++ ) {
		Localize_LoadFile( va( "%s.str", files[i] ) );
	}
}

static void Append( char *out, int outSize, const char *text, int length ) {
	int used = strlen( out );

	if ( used + length >= outSize ) {
		length = outSize - 1 - used;
	}
	memcpy( out + used, text, length );
	out[used + length] = '\0';
}

// "[{+activate}]" in a string is the key bound to that command
static void NameKeys( char *text, int size ) {
	char	rest[MAX_STRING_CHARS], name[64];
	char	*start, *end;
	int		key;

	while ( ( start = strstr( text, "[{" ) ) != NULL && ( end = strstr( start, "}]" ) ) != NULL ) {
		*end = '\0';
		Q_strncpyz( name, start + 2, sizeof( name ) );
		Q_strncpyz( rest, end + 2, sizeof( rest ) );
		key = trap_Key_GetKey( name );
		if ( key > ' ' && key < 127 ) {
			Com_sprintf( name, sizeof( name ), "%c", toupper( key ) );
		}
		*start = '\0';
		Q_strcat( text, size, name );
		Q_strcat( text, size, rest );
	}
}

void CG_FormatScriptMessage( const char *msg, char *out, int outSize ) {
	char		args[MAX_STRING_CHARS];
	char		*next, *arg;
	const char	*format, *s;

	Q_strncpyz( args, msg, sizeof( args ) );
	out[0] = '\0';
	next = strchr( args, '\x15' );
	if ( next ) {
		*next++ = '\0';
	}
	format = Localize_GetString( args );

	for ( s = format; *s; s++ ) {
		int skip = !strncmp( s, "%s", 2 ) ? 1 :
			( s[0] == '&' && s[1] == '&' && s[2] >= '1' && s[2] <= '9' ) ? 2 : 0;

		if ( !skip || !next ) {
			Append( out, outSize, s, 1 );
			continue;
		}
		arg = next;
		next = strchr( arg, '\x15' );
		if ( next ) {
			*next++ = '\0';
		}
		arg = (char *)Localize_GetString( arg );
		Append( out, outSize, arg, strlen( arg ) );
		s += skip;
	}

	// what no placeholder took
	while ( next ) {
		arg = next;
		next = strchr( arg, '\x15' );
		if ( next ) {
			*next++ = '\0';
		}
		s = Localize_GetString( arg );
		Append( out, outSize, s, strlen( s ) );
	}
	NameKeys( out, outSize );
}

void CG_TranslateChat( char *text, int size ) {
	char	message[MAX_STRING_CHARS];
	char	*mark = strchr( text, '\x15' );

	if ( !mark ) {
		return;
	}
	CG_FormatScriptMessage( mark + 1, message, sizeof( message ) );
	*mark = '\0';
	Q_strcat( text, size, message );
}
