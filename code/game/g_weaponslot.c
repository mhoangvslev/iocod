// Names of the player's weapon slots

#include "../qcommon/q_shared.h"
#include "g_weaponslot.h"

/*
=================
G_WeaponSlotNumber

A slot name or number to its index, -1 if it is neither
=================
*/
int G_WeaponSlotNumber( const char *name ) {
	static const char *names[] = {
		"primary", "primaryb", "pistol", "grenade", "smokegrenade", "satchel", "binocular"
	};
	int i;

	for ( i = 0; i < ARRAY_LEN( names ); i++ ) {
		if ( !Q_stricmp( name, names[i] ) ) {
			return i;
		}
	}
	if ( name[0] >= '0' && name[0] <= '9' ) {
		return atoi( name );
	}
	return -1;
}
