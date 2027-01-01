#include "g_sound.h"

qboolean G_SoundCommand( char *out, int size, const char *alias, int entnum, const float *origin ) {
	if ( !alias[0] || strpbrk( alias, "\"\n\r;" ) ) {
		return qfalse;
	}
	if ( origin ) {
		Com_sprintf( out, size, "snd \"%s\" %d %.0f %.0f %.0f", alias, entnum,
			origin[0], origin[1], origin[2] );
	} else {
		Com_sprintf( out, size, "snd \"%s\"", alias );
	}
	return qtrue;
}
