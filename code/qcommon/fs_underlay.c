// Call of Duty takes United Offensive's upgrades when both are installed
#include "fs_underlay.h"

qboolean FS_UnderlayWanted( const char *game, const char *basegame, const char *mod ) {
	return !Q_stricmp( game, "main" ) && !basegame[0] && !mod[0];
}

static qboolean Starts( const char *name, const char *start ) {
	return !Q_stricmpn( name, start, strlen( start ) );
}

qboolean FS_UnderlayServes( const char *name, qboolean listing ) {
	// only what an upgrade needs: the rest would change Call of Duty itself
	if ( Starts( name, "gfx/hud/" ) || Starts( name, "sound/" )
			|| !Q_stricmp( name, "scripts/gmi_hud.shader" ) ) {
		return qtrue;
	}
	// opened by name only: every listed alias file is loaded whole
	return !listing && ( !Q_stricmp( name, "soundaliases/generic_mp_sound.csv" )
		|| !Q_stricmp( name, "soundaliases/surface_gmi_sound.csv" )
		|| !Q_stricmp( name, "soundaliases/gmi_sound.csv" ) );
}
