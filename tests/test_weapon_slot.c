// The slot that "weaponslot <name>" selects
#include "test.h"
#include "q_shared.h"
#include "g_weaponslot.h"

int main( void ) {
	CHECK( G_WeaponSlotNumber( "primary" ) == 0 );
	CHECK( G_WeaponSlotNumber( "primaryb" ) == 1 );
	CHECK( G_WeaponSlotNumber( "pistol" ) == 2 );
	CHECK( G_WeaponSlotNumber( "grenade" ) == 3 );
	CHECK( G_WeaponSlotNumber( "smokegrenade" ) == 4 );
	// keys 6 and 7 of the multiplayer config
	CHECK( G_WeaponSlotNumber( "satchel" ) == 5 );
	CHECK( G_WeaponSlotNumber( "binocular" ) == 6 );
	CHECK( G_WeaponSlotNumber( "3" ) == 3 );
	// an unknown name selects nothing rather than the primary weapon
	CHECK( G_WeaponSlotNumber( "knife" ) == -1 );
	CHECK( G_WeaponSlotNumber( "" ) == -1 );
	return TEST_RESULT();
}
