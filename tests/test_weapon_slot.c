// The slot that "weaponslot <name>" selects
#include "test.h"
#include "q_shared.h"
#include "g_weaponslot.h"

// walking into a weapon takes only the ammo of one already carried, as the
// stock game does; a new one needs the use key
static void PicksUp( void ) {
	const char *held[] = { "kar98k_mp", "", "colt_mp", "", "", "", "" };
	int         slot;

	CHECK( G_WeaponPickup( held, 7, "mp40_mp", qfalse, &slot ) == PICKUP_NONE );
	CHECK( G_WeaponPickup( held, 7, "mp40_mp", qtrue, &slot ) == PICKUP_WEAPON );
	CHECK( G_WeaponPickup( held, 7, "Colt_mp", qfalse, &slot ) == PICKUP_AMMO );
	CHECK( slot == 2 );
	CHECK( G_WeaponPickup( held, 7, "kar98k_mp", qtrue, &slot ) == PICKUP_AMMO );
	CHECK( slot == 0 );

	// ammo up to the maximum
	CHECK( G_TakeAmmo( 10, 20, 60 ) == 30 );
	CHECK( G_TakeAmmo( 50, 20, 60 ) == 60 );
	CHECK( G_TakeAmmo( 60, 20, 60 ) == 60 );
	CHECK( G_TakeAmmo( 5, 5, 0 ) == 10 );
}

// where a new weapon goes, and what makes room for it
static void Swaps( void ) {
	const char *one[] = { "kar98k_mp", "", "colt_mp", "", "", "", "" };
	const char *full[] = { "kar98k_mp", "mp40_mp", "colt_mp", "frag_mp", "", "", "" };
	qboolean    drop;

	CHECK( G_PickupSlot( one, 0, 0, &drop ) == 1 && !drop );
	// both primaries full: the one in hand goes
	CHECK( G_PickupSlot( full, 1, 0, &drop ) == 1 && drop );
	// with something else in hand the stock game keeps both
	CHECK( G_PickupSlot( full, 2, 0, &drop ) == -1 );
	CHECK( G_PickupSlot( full, 0, 2, &drop ) == 2 && drop );
	CHECK( G_PickupSlot( one, 0, 3, &drop ) == 3 && !drop );
}

// after a thrown away weapon: the first with ammunition, in slot order
static void PicksTheNextWeapon( void ) {
	const char *held[] = { "bar_mp", "", "colt_mp", "frag_mp", "", "", "" };
	int         ammo[] = { 0, 0, 8, 2, 0, 0, 0 };
	int         none[] = { 0, 0, 0, 0, 0, 0, 0 };
	const char *empty[] = { "", "", "", "", "", "", "" };

	CHECK( G_NextWeaponSlot( held, ammo, 7 ) == 2 );
	// all dry: still something in the hands
	CHECK( G_NextWeaponSlot( held, none, 7 ) == 0 );
	CHECK( G_NextWeaponSlot( empty, none, 7 ) == -1 );
}

// what looking at a weapon on the ground offers
static void Hints( void ) {
	const char	*held[7] = { "mp40_mp", "", "colt_mp", "", "", "", "" };
	int			other = -1;

	// a free primary slot
	CHECK( G_PickupHint( held, 7, 0, 0, "kar98k_mp", qtrue, &other ) == HINT_TAKE );
	// both taken: the one in hand is swapped
	held[1] = "bar_mp";
	CHECK( G_PickupHint( held, 7, 1, 0, "kar98k_mp", qtrue, &other ) == HINT_SWAP );
	CHECK( other == 1 );
	// already carried: its ammo, if there is room for it
	CHECK( G_PickupHint( held, 7, 0, 0, "bar_mp", qtrue, &other ) == HINT_AMMO );
	CHECK( G_PickupHint( held, 7, 0, 0, "bar_mp", qfalse, &other ) == HINT_NONE );
	// neither primary in hand: nothing to swap it for
	CHECK( G_PickupHint( held, 7, 2, 0, "kar98k_mp", qtrue, &other ) == HINT_NONE );
}

// the client reads every % of a server command as ".", so the places for the
// names are written as the localized strings' &&1
static void HintMessages( void ) {
	char	out[256];

	G_HintMessage( out, sizeof( out ), HINT_TAKE, "WEAPON_MP40", "" );
	CHECK( !strchr( out, '%' ) );
	CHECK( !strcmp( out, "Hold USE [{+activate}] to pick up the &&1\x15WEAPON_MP40" ) );
	G_HintMessage( out, sizeof( out ), HINT_SWAP, "WEAPON_MP40", "WEAPON_BAR" );
	CHECK( !strchr( out, '%' ) );
	CHECK( !strcmp( out,
		"Hold USE [{+activate}] to swap &&1 for &&2\x15WEAPON_BAR\x15WEAPON_MP40" ) );
	G_HintMessage( out, sizeof( out ), HINT_AMMO, "WEAPON_MP40", "" );
	CHECK( !strcmp( out, "Press USE [{+activate}] to pickup the &&1 ammo\x15WEAPON_MP40" ) );
}

// what picking up ammunition says, as the stock game does
static void PickupMessages( void ) {
	char	out[128];

	G_PickupMessage( out, sizeof( out ), qtrue, qfalse, qfalse, "WEAPON_MP40" );
	CHECK( !strcmp( out, "GAME_PICKUP_AMMO\x15WEAPON_MP40" ) );
	// grenades and other weapons that are their own ammunition
	G_PickupMessage( out, sizeof( out ), qtrue, qtrue, qtrue, "WEAPON_M2FRAGGRENADE" );
	CHECK( !strcmp( out, "GAME_PICKUP_CLIPONLY_AMMO\x15WEAPON_M2FRAGGRENADE" ) );
	// full: only the use key is answered
	G_PickupMessage( out, sizeof( out ), qfalse, qtrue, qfalse, "WEAPON_MP40" );
	CHECK( !strcmp( out, "GAME_PICKUP_CANTCARRYMOREAMMO\x15WEAPON_MP40" ) );
	G_PickupMessage( out, sizeof( out ), qfalse, qfalse, qfalse, "WEAPON_MP40" );
	CHECK( !out[0] );
}

// grenades of every side count against one limit, as the stock game does
static void SharedCap( void ) {
	// one German and now two American frags would be 4 of at most 3
	CHECK( G_CappedAmmo( 1, 3, 1, 3 ) == 2 );
	CHECK( G_CappedAmmo( 0, 3, 0, 3 ) == 3 );
	// others already fill it: nothing is added, and nothing taken away
	CHECK( G_CappedAmmo( 0, 2, 3, 3 ) == 0 );
	CHECK( G_CappedAmmo( 2, 3, 2, 3 ) == 2 );
	// no shared limit
	CHECK( G_CappedAmmo( 0, 8, 5, 0 ) == 8 );
}

// pulling a dry trigger brings up the next weapon that can fire, as stock does
static void DrySwitch( void ) {
	const char	*held[] = { "bar_mp", "", "colt_mp", "frag_mp", "", "", "" };
	int			ammo[] = { 0, 0, 8, 2, 0, 0, 0 };
	int			none[] = { 0, 0, 0, 0, 0, 0, 0 };

	CHECK( G_DrySwitchSlot( held, ammo, 7 ) == 2 );
	// nothing to shoot with: it stays in the hands
	CHECK( G_DrySwitchSlot( held, none, 7 ) == -1 );
}

// a wall across x = 50
static void WallTrace( trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int pass, int mask ) {
	memset( tr, 0, sizeof( *tr ) );
	tr->fraction = 1;
	tr->entityNum = ENTITYNUM_NONE;
	if ( start[0] < 50 && end[0] > 50 ) {
		tr->fraction = ( 50 - start[0] ) / ( end[0] - start[0] );
		tr->entityNum = ENTITYNUM_WORLD;
	}
}

int main( void ) {
	DrySwitch();
	SharedCap();
	HintMessages();
	PickupMessages();
	Hints();
	PicksTheNextWeapon();
	PicksUp();
	Swaps();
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
	// which thing USE would take: near and looked at beats near alone
	{
		vec3_t	eye = { 0, 0, 0 }, ahead = { 1, 0, 0 };
		vec3_t	far_ = { 100, 0, 0 }, aside = { 60, 45, 0 }, behind = { -30, 0, 0 };
		vec3_t	away = { 129, 0, 0 };

		CHECK( G_UseScore( eye, ahead, far_ ) == 100 );
		CHECK( G_UseScore( eye, ahead, aside ) > 200 );	// 75 away, 0.8 off
		CHECK( G_UseScore( eye, ahead, behind ) < 0 );
		CHECK( G_UseScore( eye, ahead, away ) < 0 );
	}
	// where that is measured to: a thing on the floor keeps a walk-in box that
	// reaches far below it, which must not be what is looked at
	{
		vec3_t	origin = { 10, 20, 100 }, point;
		vec3_t	mins = { -26, -16, 12 }, maxs = { 46, 56, 118 };

		G_UsePoint( qfalse, origin, mins, maxs, point );
		CHECK( point[0] == 10 && point[1] == 20 && point[2] == 108 );
		G_UsePoint( qtrue, origin, mins, maxs, point );
		CHECK( point[0] == 10 && point[1] == 20 && point[2] == 65 );
	}
	// nothing is taken through the map's walls
	{
		vec3_t	eye = { 0, 0, 0 }, near_ = { 40, 0, 0 }, beyond = { 60, 0, 0 };

		CHECK( G_UseSeen( eye, near_, 0, WallTrace ) );
		CHECK( !G_UseSeen( eye, beyond, 0, WallTrace ) );
	}
	// what a script's setHintString puts on screen
	{
		char	cmd[64];

		G_ScriptHintCommand( cmd, sizeof( cmd ), "RE_PRESS_TO_PICKUP\x15" "a \"bomb\"" );
		CHECK( !strcmp( cmd, "hint \"hintActivate\" 0 \"RE_PRESS_TO_PICKUP\x15" "a 'bomb'\"" ) );
	}
	// a health pack heals a share of full health, and only the hurt take one
	CHECK( G_HealthGain( 50, 100, 25 ) == 75 );
	CHECK( G_HealthGain( 90, 100, 25 ) == 100 );
	CHECK( G_HealthGain( 100, 200, 25 ) == 150 );
	CHECK( G_HealthGain( 100, 100, 25 ) == 0 );
	CHECK( G_HealthGain( 0, 100, 25 ) == 0 );
	// a slot key does nothing for the weapon already selected, or an empty slot
	CHECK( G_SelectsSlot( 0, 1, "colt_mp" ) );
	CHECK( !G_SelectsSlot( 1, 1, "colt_mp" ) );
	CHECK( !G_SelectsSlot( 0, 1, "" ) );
	CHECK( G_SelectsSlot( -1, 0, "kar98k_mp" ) );
	return TEST_RESULT();
}
