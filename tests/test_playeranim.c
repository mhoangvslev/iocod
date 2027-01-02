// mp/playeranim.script: parsing it and choosing an animation.  The script here
// is made up, in the stock file's format.
#include <math.h>
#include "q_shared.h"
#include "bg_public.h"
#include "bg_playeranim.h"
#include "bg_vehicle_seat.h"
#include "test.h"

static const char *script =
"// a comment\r\n"
"DEFINES\r\n"
"set weapons sticks = stick_mp AND other_stick_mp\r\n"
"set weaponclass autofire = mg AND smg\r\n"
"set movetype crouching = idlecr AND runcr\r\n"
"set movetype moving = walk AND run AND runcr\r\n"
"ANIMATIONS\r\n"
"STATE RELAXED\r\n"
"{\r\n"
"}\r\n"
"STATE COMBAT\r\n"
"{\r\n"
"	idle\r\n"
"	{\r\n"
"		mounted mg42, firing\r\n"
"		{\r\n"
"			both turret_anim turretanim\r\n"
"		}\r\n"
"		weapons none\r\n"
"		{\r\n"
"			both stand_unarmed\r\n"
"		}\r\n"
"		weaponclass pistol AND grenade, weapon_position ads // a comment\r\n"
"		{\r\n"
"			BOTH Stand_Pistol_ADS\r\n"
"		}\r\n"
"		weapons sticks\r\n"
"		{\r\n"
"			both stand_stick\r\n"
"		}\r\n"
"		weaponclass lmg\r\n"
"		{\r\n"
"			legs stand_legs torso lmg_torso\r\n"
"		}\r\n"
"		weaponclass autofire\r\n"
"		{\r\n"
"			both stand_auto\r\n"
"		}\r\n"
"		default // rifles\r\n"
"		{\r\n"
"			both stand\r\n"
"		}\r\n"
"	}\r\n"
"	walk\r\n"
"	{\r\n"
"		strafing left\r\n"
"		{\r\n"
"			both walk_left\r\n"
"		}\r\n"
"		strafing right\r\n"
"		{\r\n"
"			both walk_right\r\n"
"		}\r\n"
"		strafing not\r\n"
"		{\r\n"
"			both walk_forward\r\n"
"		}\r\n"
"	}\r\n"
"	climbup\r\n"
"	{\r\n"
"		default\r\n"
"		{\r\n"
"			both climb\r\n"
"		}\r\n"
"	}\r\n"
"	climbdown\r\n"
"	{\r\n"
"		default\r\n"
"		{\r\n"
"			both climb_down\r\n"
"		}\r\n"
"	}\r\n"
"}\r\n"
"EVENTS\r\n"
"fireweapon\r\n"
"{\r\n"
"	weaponclass autofire, movetype moving\r\n"
"	{\r\n"
"		// nothing to play\r\n"
"	}\r\n"
"	weaponclass autofire\r\n"
"	{\r\n"
"		torso shoot_auto duration 150\r\n"
"	}\r\n"
"	weaponclass grenade, movetype idle\r\n"
"	{\r\n"
"		both throw\r\n"
"	}\r\n"
"	default\r\n"
"	{\r\n"
"		torso shoot\r\n"
"	}\r\n"
"}\r\n"
"meleeattack\r\n"
"{\r\n"
"	default\r\n"
"	{\r\n"
"		torso swing_a duration 400\r\n"
"		torso swing_b duration 300\r\n"
"	}\r\n"
"}\r\n"
"dropweapon\r\n"
"{\r\n"
"	default\r\n"
"	{\r\n"
"		torso put_away\r\n"
"	}\r\n"
"}\r\n"
"raiseweapon\r\n"
"{\r\n"
"}\r\n"
"reload\r\n"
"{\r\n"
"	weaponclass pistol\r\n"
"	{\r\n"
"		torso reload_pistol\r\n"
"	}\r\n"
"	default\r\n"
"	{\r\n"
"		torso reload_rifle\r\n"
"	}\r\n"
"}\r\n"
"jump\r\n"
"{\r\n"
"	movetype run\r\n"
"	{\r\n"
"		legs runjump duration 5 blendtime 100\r\n"
"	}\r\n"
"	default\r\n"
"	{\r\n"
"		legs standjump duration 7\r\n"
"	}\r\n"
"}\r\n"
"/*\r\n"
"jumpbk { default { legs no } }\r\n"
"*/\r\n"
"land\r\n"
"{\r\n"
"	default\r\n"
"	{\r\n"
"		// nothing to play\r\n"
"	}\r\n"
"}\r\n"
"DEATH\r\n"
"{\r\n"
"	movetype crouching\r\n"
"	{\r\n"
"		both crouch_death\r\n"
"	}\r\n"
"	default\r\n"
"	{\r\n"
"		both death_a\r\n"
"		both death_b\r\n"
"		both death_c\r\n"
"	}\r\n"
"}\r\n";

static playerAnimScript_t parsed;

// the legs animation chosen, "" if none
static const char *Legs( int list, int strafe, qboolean ads, const char *weapon,
		const char *weaponClass, int variant ) {
	static playerAnimChoice_t	choice;
	playerAnimState_t			state;

	memset( &state, 0, sizeof( state ) );
	state.moveType = list < PAL_NUM_MOVETYPES ? list : PAL_IDLE;
	state.strafe = strafe;
	state.ads = ads;
	state.weapon = weapon;
	state.weaponClass = weaponClass;
	if ( !BG_PlayerAnimSelect( &parsed, list, &state, variant, &choice ) || !choice.legs ) {
		return "";
	}
	return choice.legs;
}

static void CheckMovement( int eFlags, float forward, float right, int moveType, int strafe ) {
	playerAnimState_t state;

	memset( &state, 0, sizeof( state ) );
	BG_PlayerAnimMovement( eFlags, forward, right, &state );
	if ( state.moveType != moveType || state.strafe != strafe ) {
		printf( "movement %i %g %g: got %i %i, want %i %i\n", eFlags, forward, right,
			state.moveType, state.strafe, moveType, strafe );
		testFailures++;
	}
}

// every made up animation lasts half a second, but for a held pose
static int AnimTime( const char *name ) {
	return strcmp( name, "put_away" ) ? 500 : 0;
}

// one snapshot of a player facing north
static playerAnimPose_t Step( playerAnimTrack_t *track, int time, float north, float up,
		qboolean onGround ) {
	playerAnimInput_t	in;
	playerAnimPose_t	pose;

	memset( &in, 0, sizeof( in ) );
	in.yaw = 90;
	in.velocity[1] = north;
	in.velocity[2] = up;
	in.onGround = onGround;
	in.weapon = "kar98k_mp";
	in.weaponClass = "rifle";
	BG_PlayerAnimTrack( &parsed, track, &in, time );
	BG_PlayerAnimPose( &parsed, track, time, AnimTime, &pose );
	return pose;
}

// what the player does over time: movement, jumps and death, for whoever poses them
static void TestTrack( void ) {
	playerAnimTrack_t	track;
	playerAnimPose_t	pose;
	playerAnimChoice_t	choice;

	memset( &track, 0, sizeof( track ) );
	pose = Step( &track, 1000, 0, 0, qtrue );
	CHECK( !strcmp( pose.legs, "stand" ) && !strcmp( pose.torso, "stand" ) );
	CHECK( pose.legsLoop && pose.torsoLoop );

	// a jump from standing: the legs jump, once, and the torso carries on
	pose = Step( &track, 1050, 0, 250, qfalse );
	CHECK( !strcmp( pose.legs, "standjump" ) && !strcmp( pose.torso, "stand" ) );
	CHECK( !pose.legsLoop && pose.torsoLoop && pose.legsStart == 1050 );
	// held until the ground, whatever the speed does on the way
	pose = Step( &track, 1500, 0, -250, qfalse );
	CHECK( !strcmp( pose.legs, "standjump" ) );
	// the script has no landing block here, so movement takes over
	pose = Step( &track, 1650, 0, 0, qtrue );
	CHECK( !strcmp( pose.legs, "stand" ) );

	// stepping off a ledge is not a jump
	pose = Step( &track, 1700, 0, -20, qfalse );
	CHECK( !strcmp( pose.legs, "stand" ) );

	// shot: the death goes by how they moved before the shot pushed them
	memset( &track, 0, sizeof( track ) );
	Step( &track, 2000, 0, 0, qtrue );
	CHECK( BG_PlayerAnimDeath( &parsed, &track.state, 2, 0, &choice ) );
	CHECK( !strcmp( choice.legs, "death_c" ) );

	// was the movement before a death seen?  Times are the server's
	CHECK( BG_PlayerAnimSawDeath( &track, 2050 ) );
	CHECK( !BG_PlayerAnimSawDeath( &track, 5000 ) );	// gone from sight long before
	Step( &track, 6000, 0, 0, qtrue );					// back to life
	CHECK( !BG_PlayerAnimSawDeath( &track, 2050 ) );
	// a second death straight after is a death of its own
	CHECK( BG_PlayerAnimSawDeath( &track, 6050 ) );
}

// an animation's frame at a time, as clients draw it and the server poses it
static void TestFrames( void ) {
	CHECK( BG_PlayerAnimFrame( 1000, 1000, qfalse, 31, 30 ) == 0.0f );
	CHECK( BG_PlayerAnimFrame( 1500, 1000, qfalse, 31, 30 ) == 15.0f );
	CHECK( BG_PlayerAnimFrame( 9000, 1000, qfalse, 31, 30 ) == 30.0f );
	CHECK( BG_PlayerAnimFrame( 2100, 1000, qtrue, 30, 30 ) == 3.0f );
	CHECK( BG_PlayerAnimFrame( 2000, 1000, qtrue, 1, 30 ) == 0.0f );
	CHECK( BG_PlayerAnimLength( 31, 30 ) == 1033 );
	CHECK( BG_PlayerAnimLength( 1, 30 ) == 0 );
	CHECK( BG_PlayerAnimLength( 31, 0 ) == 0 );
}

// one snapshot of a player standing or running with a weapon
static playerAnimPose_t Hold( playerAnimTrack_t *track, int time, float north,
		const char *weapon, const char *weaponClass, int action ) {
	playerAnimInput_t	in;
	playerAnimPose_t	pose;

	memset( &in, 0, sizeof( in ) );
	in.yaw = 90;
	in.velocity[1] = north;
	in.onGround = qtrue;
	in.weapon = weapon;
	in.weaponClass = weaponClass;
	BG_PlayerAnimTrack( &parsed, track, &in, time );
	if ( action ) {
		BG_PlayerAnimAction( &parsed, track, action, time );
	}
	BG_PlayerAnimPose( &parsed, track, time, AnimTime, &pose );
	return pose;
}

#define RIFLE( t, action )	Hold( &track, t, 0, "kar98k_mp", "rifle", action )
#define SMG( t, v, action )	Hold( &track, t, v, "mp40_mp", "smg", action )

// firing, reloading, melee and switching weapons
static void TestActions( void ) {
	playerAnimTrack_t	track;
	playerAnimPose_t	pose;

	memset( &track, 0, sizeof( track ) );
	RIFLE( 1000, PAA_NONE );

	// a shot moves the torso, once, while the legs carry on
	pose = RIFLE( 1050, PAA_FIRE );
	CHECK( !strcmp( pose.torso, "shoot" ) && !strcmp( pose.legs, "stand" ) );
	CHECK( pose.torsoStart == 1050 && !pose.torsoLoop && pose.legsLoop );
	// the next shot starts it again
	pose = RIFLE( 1400, PAA_FIRE );
	CHECK( pose.torsoStart == 1400 );
	// without a duration in the script it lasts as long as the animation
	pose = RIFLE( 1890, PAA_NONE );
	CHECK( !strcmp( pose.torso, "shoot" ) );
	pose = RIFLE( 1900, PAA_NONE );
	CHECK( !strcmp( pose.torso, "stand" ) && pose.torsoLoop );

	// with one it lasts that long
	memset( &track, 0, sizeof( track ) );
	pose = SMG( 1000, 0, PAA_FIRE );
	CHECK( !strcmp( pose.torso, "shoot_auto" ) );
	pose = SMG( 1149, 0, PAA_NONE );
	CHECK( !strcmp( pose.torso, "shoot_auto" ) );
	pose = SMG( 1150, 0, PAA_NONE );
	CHECK( !strcmp( pose.torso, "stand_auto" ) );
	// the script plays nothing for this one on the move
	pose = SMG( 1200, 190, PAA_FIRE );
	CHECK( !strcmp( pose.torso, pose.legs ) );

	// "both" takes the legs too
	memset( &track, 0, sizeof( track ) );
	pose = Hold( &track, 1000, 0, "frag_mp", "grenade", PAA_FIRE );
	CHECK( !strcmp( pose.legs, "throw" ) && !strcmp( pose.torso, "throw" ) );
	CHECK( !pose.legsLoop && pose.legsStart == 1000 );

	// a reload goes by the weapon, and ends when the server says
	memset( &track, 0, sizeof( track ) );
	pose = Hold( &track, 1000, 0, "colt_mp", "pistol", PAA_RELOAD_START );
	CHECK( !strcmp( pose.torso, "reload_pistol" ) );
	pose = Hold( &track, 1100, 0, "colt_mp", "pistol", PAA_RELOAD_END );
	CHECK( !strcmp( pose.torso, "stand" ) );
	// the end of a reload does not cut a shot short
	RIFLE( 1200, PAA_FIRE );
	pose = RIFLE( 1250, PAA_RELOAD_END );
	CHECK( !strcmp( pose.torso, "shoot" ) && pose.torsoStart == 1200 );

	// melee takes the next line of its block each time, each with its length
	memset( &track, 0, sizeof( track ) );
	pose = RIFLE( 1000, PAA_MELEE );
	CHECK( !strcmp( pose.torso, "swing_a" ) );
	pose = RIFLE( 1399, PAA_NONE );
	CHECK( !strcmp( pose.torso, "swing_a" ) );
	pose = RIFLE( 1500, PAA_MELEE );
	CHECK( !strcmp( pose.torso, "swing_b" ) );
	pose = RIFLE( 1800, PAA_NONE );
	CHECK( !strcmp( pose.torso, "stand" ) );

	// switching drops whatever was going on; a pose with no length is held a while
	RIFLE( 2000, PAA_RELOAD_START );
	pose = SMG( 2100, 0, PAA_SWITCH );
	CHECK( !strcmp( pose.torso, "put_away" ) );
	pose = SMG( 2100 + PA_POSE_TIME - 1, 0, PAA_NONE );
	CHECK( !strcmp( pose.torso, "put_away" ) );
	pose = SMG( 2100 + PA_POSE_TIME, 0, PAA_NONE );
	CHECK( !strcmp( pose.torso, "stand_auto" ) );

	// out of sight for a while: what they were doing is over
	RIFLE( 4000, PAA_RELOAD_START );
	pose = RIFLE( 6000, PAA_NONE );
	CHECK( !strcmp( pose.torso, "stand" ) );

	// no player seen yet, nothing to act with
	memset( &track, 0, sizeof( track ) );
	BG_PlayerAnimAction( &parsed, &track, PAA_FIRE, 1000 );
	pose = RIFLE( 1050, PAA_NONE );
	CHECK( !strcmp( pose.torso, "stand" ) );
}

// the events which say what a player does with their weapon, read alike by the
// client which draws them and the server which poses them
static void TestEventActions( void ) {
	CHECK( BG_PlayerAnimEventAction( EV_FIRE_WEAPON ) == PAA_FIRE );
	CHECK( BG_PlayerAnimEventAction( EV_RELOAD_START ) == PAA_RELOAD_START );
	CHECK( BG_PlayerAnimEventAction( EV_RELOAD_END ) == PAA_RELOAD_END );
	CHECK( BG_PlayerAnimEventAction( EV_MELEE ) == PAA_MELEE );
	CHECK( BG_PlayerAnimEventAction( EV_CHANGE_WEAPON ) == PAA_SWITCH );
	CHECK( BG_PlayerAnimEventAction( EV_JUMP ) == PAA_NONE );
	CHECK( BG_PlayerAnimEventAction( EV_NONE ) == PAA_NONE );
}

// the speed the "run" animation was made for; others do not travel
static float MoveSpeed( const char *name ) {
	return strcmp( name, "run" ) && strcmp( name, "run_b" ) ? 0.0f : 100.0f;
}

// a player moving at speed, paced one step; returns how far legs and torso got
static playerAnimPose_t Paced( playerAnimTrack_t *track, int time, float speed,
		const char *anim ) {
	playerAnimPose_t pose;

	memset( &pose, 0, sizeof( pose ) );
	pose.legs = pose.torso = anim;
	pose.legsLoop = pose.torsoLoop = qtrue;
	track->speed = speed;
	BG_PlayerAnimPace( track, &pose, time, MoveSpeed );
	return pose;
}

// playback follows the speed over the ground, as retail's does
static void TestPace( void ) {
	playerAnimTrack_t	track;
	playerAnimPose_t	pose;

	// units a second, from the distance and the length
	CHECK( BG_PlayerAnimSpeed( 49.9f, 31, 30 ) == 49.0f );
	CHECK( BG_PlayerAnimSpeed( 100.0f, 16, 30 ) == 200.0f );
	CHECK( BG_PlayerAnimSpeed( 0.0f, 31, 30 ) == 0.0f );
	CHECK( BG_PlayerAnimSpeed( 10.0f, 1, 30 ) == 0.0f );

	CHECK( BG_PlayerAnimRate( 98.0f, 49.0f ) == 2.0f );
	CHECK( BG_PlayerAnimRate( 190.0f, 0.0f ) == 1.0f );		// made standing still
	CHECK( BG_PlayerAnimRate( 0.0f, 100.0f ) == 0.1f );
	CHECK( BG_PlayerAnimRate( 900.0f, 232.0f ) == 2.0f );	// fast ones, at most double
	CHECK( BG_PlayerAnimRate( 900.0f, 19.0f ) == 3.0f );	// very slow ones, triple
	CHECK( fabs( BG_PlayerAnimRate( 900.0f, 85.0f ) - 2.5f ) < 0.001f );

	memset( &track, 0, sizeof( track ) );
	pose = Paced( &track, 1000, 150, "run" );
	CHECK( pose.legsStart == 0 && pose.torsoStart == 0 );
	// half as fast again as the animation: 300 msec of it in 200
	pose = Paced( &track, 1200, 150, "run" );
	CHECK( 1200 - pose.legsStart == 1300 && 1200 - pose.torsoStart == 1300 );
	// posing twice at one time moves nothing on
	pose = Paced( &track, 1200, 150, "run" );
	CHECK( 1200 - pose.legsStart == 1300 );
	// another movement animation carries on from the same place in the cycle
	pose = Paced( &track, 1300, 100, "run_b" );
	CHECK( 1300 - pose.legsStart == 1400 );
	// standing plays at its own rate
	pose = Paced( &track, 1400, 0, "stand" );
	CHECK( 1400 - pose.legsStart == 1500 );
	// one not seen for a while starts over
	pose = Paced( &track, 9000, 150, "run" );
	CHECK( pose.legsStart == 0 );

	// what plays once keeps its own start and rate
	memset( &pose, 0, sizeof( pose ) );
	pose.legs = pose.torso = "run";
	pose.legsStart = pose.torsoStart = 8800;
	BG_PlayerAnimPace( &track, &pose, 9100, MoveSpeed );
	CHECK( pose.legsStart == 8800 && pose.torsoStart == 8800 );
}

// one snapshot's blend: the torso follows the legs
static playerAnimPose_t Blended( playerAnimTrack_t *track, int time, const char *anim,
		int stance ) {
	playerAnimPose_t pose;

	memset( &pose, 0, sizeof( pose ) );
	pose.legs = pose.torso = anim;
	pose.legsLoop = pose.torsoLoop = qtrue;
	track->stance = stance;
	BG_PlayerAnimBlend( track, &pose, time, MoveSpeed );
	return pose;
}

// how long a change of animation takes, as retail's
static void TestBlend( void ) {
	playerAnimTrack_t	track;
	playerAnimPose_t	pose;

	memset( &track, 0, sizeof( track ) );
	pose = Blended( &track, 1000, "stand", 0 );
	CHECK( pose.legsBlend == 1.0f && pose.torsoBlend == 1.0f );

	// setting off takes 120 msec, from where the last animation was
	Blended( &track, 1300, "stand", 0 );
	pose = Blended( &track, 1400, "run", 0 );
	CHECK( pose.legsBlend == 0.0f && !strcmp( pose.fromLegs, "stand" ) );
	CHECK( pose.fromLegsTime == 1300 );
	pose = Blended( &track, 1460, "run", 0 );
	CHECK( pose.legsBlend == 0.5f && pose.torsoBlend == 0.5f );
	pose = Blended( &track, 1520, "run", 0 );
	CHECK( pose.legsBlend == 1.0f );

	// stopping takes 250
	Blended( &track, 2000, "stand", 0 );
	pose = Blended( &track, 2125, "stand", 0 );
	CHECK( pose.legsBlend == 0.5f );
	// one standing pose to another 170
	Blended( &track, 2500, "stand_ads", 0 );
	pose = Blended( &track, 2585, "stand_ads", 0 );
	CHECK( pose.legsBlend == 0.5f );

	// going down takes 400, and what changes meanwhile ends with it
	Blended( &track, 3000, "crouch", EF_CROUCHING );
	pose = Blended( &track, 3200, "crouch", EF_CROUCHING );
	CHECK( pose.legsBlend == 0.5f );
	Blended( &track, 3300, "run", EF_CROUCHING );
	pose = Blended( &track, 3350, "run", EF_CROUCHING );
	CHECK( pose.legsBlend == 0.5f );
	// and so does getting up
	Blended( &track, 4000, "stand", 0 );
	pose = Blended( &track, 4100, "stand", 0 );
	CHECK( pose.legsBlend == 0.25f );

	// not seen for a while: nothing to come from
	pose = Blended( &track, 9000, "run", 0 );
	CHECK( pose.legsBlend == 1.0f );

	// a shot starts at once; the way back from it is blended
	memset( &pose, 0, sizeof( pose ) );
	pose.legs = "run";
	pose.torso = "shoot";
	pose.legsLoop = qtrue;
	pose.torsoStart = 9100;
	BG_PlayerAnimBlend( &track, &pose, 9100, MoveSpeed );
	CHECK( pose.torsoBlend == 1.0f && pose.legsBlend == 1.0f );
	pose = Blended( &track, 9200, "run", 0 );
	CHECK( pose.torsoBlend == 0.0f && !strcmp( pose.fromTorso, "shoot" ) );
	CHECK( pose.legsBlend == 1.0f );
}

static qboolean Near( float a, float b ) {
	return fabs( a - b ) < 0.01f;
}

static qboolean Bends( const float *angles, float pitch, float yaw ) {
	return Near( angles[PITCH], pitch ) && Near( angles[YAW], yaw ) && angles[ROLL] == 0;
}

// how far each bone turns, from the retail game module's numbers
static void TestBones( void ) {
	playerAnimTrack_t	track;
	playerAnimBones_t	bones;

	memset( &track, 0, sizeof( track ) );
	track.legsYaw = 10;
	track.torsoYaw = 20;
	track.torsoPitch = 15;
	BG_PlayerAnimBones( &track, 0, 30, 40, 0, &bones );
	CHECK( Bends( bones.angles[PAB_BACK_LOW], 3, 4 ) );
	CHECK( Bends( bones.angles[PAB_BACK_MID], 4.5f, 4 ) );
	CHECK( Bends( bones.angles[PAB_BACK_UP], 7.5f, 2 ) );
	CHECK( Bends( bones.angles[PAB_NECK], 7.5f, 3 ) );
	CHECK( Bends( bones.angles[PAB_HEAD], 17.5f, 7 ) );
	CHECK( bones.offset[0] == 0 && bones.offset[1] == 0 );

	// lying down the chest takes the turn, and half the pitch
	track.legsYaw = 30;
	track.torsoYaw = 90;
	BG_PlayerAnimBones( &track, EF_PRONE, 30, 40, 0, &bones );
	CHECK( Bends( bones.angles[PAB_BACK_LOW], 0, 0 ) );
	CHECK( Bends( bones.angles[PAB_BACK_MID], 0, 6 ) );
	CHECK( Bends( bones.angles[PAB_BACK_UP], 7.5f, 48 ) );
	CHECK( Near( bones.offset[0], -12 ) && Near( bones.offset[1], -10.392f ) );
}

// one snapshot of a player turning and aiming
static void Turn( playerAnimTrack_t *track, int time, int eFlags, float north, float east,
		float yaw, float pitch ) {
	playerAnimInput_t in;

	memset( &in, 0, sizeof( in ) );
	in.eFlags = eFlags;
	in.velocity[0] = east;
	in.velocity[1] = north;
	in.yaw = yaw;
	in.onGround = qtrue;
	BG_PlayerAnimTrack( &parsed, track, &in, time );
	BG_PlayerAnimTurn( track, &in, pitch, time );
}

// legs and chest swing after the view, each at their own pace
static void TestTurn( void ) {
	playerAnimTrack_t	track;
	int					t;

	memset( &track, 0, sizeof( track ) );
	Turn( &track, 1000, 0, 0, 0, 90, 0 );
	CHECK( track.legsYaw == 90 && track.torsoYaw == 90 && track.torsoPitch == 0 );

	// standing, a small turn leaves the feet where they are
	for ( t = 1050; t <= 2000; t += 50 ) {
		Turn( &track, t, 0, 0, 0, 120, 0 );
	}
	CHECK( track.legsYaw == 90 );
	CHECK( Near( track.torsoYaw, 120 ) );
	// a big one brings them round
	for ( ; t <= 4000; t += 50 ) {
		Turn( &track, t, 0, 0, 0, 170, 0 );
	}
	CHECK( Near( track.legsYaw, 170 ) );
	// the step: the distance, a twentieth of it, at a fifth of that a msec
	Turn( &track, t, 0, 0, 0, 270, 0 );
	CHECK( Near( track.torsoYaw, 220 ) );
	// never more than 90 behind
	Turn( &track, t + 1, 0, 0, 0, 390, 0 );
	CHECK( Near( track.torsoYaw, 300 ) );

	// the chest takes three fifths of the pitch, 45 degrees at most
	memset( &track, 0, sizeof( track ) );
	Turn( &track, 1000, 0, 0, 0, 90, 50 );
	CHECK( Near( track.torsoPitch, 30 ) );
	memset( &track, 0, sizeof( track ) );
	Turn( &track, 1000, 0, 0, 0, 90, -85 );
	CHECK( Near( track.torsoPitch, -45 ) );

	// running at an angle turns the legs that way and the chest a little
	memset( &track, 0, sizeof( track ) );
	Turn( &track, 1000, 0, 100, -100, 90, 0 );
	CHECK( Near( track.legsYaw, 135 ) );
	CHECK( Near( track.torsoYaw, 103.5f ) );
	// backing away they face away from it
	memset( &track, 0, sizeof( track ) );
	Turn( &track, 1000, 0, -100, 100, 90, 0 );
	CHECK( Near( track.legsYaw, 135 ) );
	// a strafe has its own animation
	memset( &track, 0, sizeof( track ) );
	Turn( &track, 1000, 0, 0, 100, 90, 0 );
	CHECK( Near( track.legsYaw, 90 ) );
}

// on a ladder the script climbs, as fast as the height changes, facing the view
static void TestClimb( void ) {
	playerAnimTrack_t	track;
	playerAnimInput_t	in;
	playerAnimPose_t	pose;

	memset( &track, 0, sizeof( track ) );
	memset( &in, 0, sizeof( in ) );
	in.yaw = 90;
	in.eFlags = EF_LADDER;
	in.velocity[0] = 50;	// pressed into the ladder
	in.velocity[2] = 80;
	in.weapon = "kar98k_mp";
	in.weaponClass = "rifle";
	BG_PlayerAnimTrack( &parsed, &track, &in, 1000 );
	BG_PlayerAnimTurn( &track, &in, -60, 1000 );
	BG_PlayerAnimPose( &parsed, &track, 1000, AnimTime, &pose );
	CHECK( !strcmp( pose.legs, "climb" ) );
	CHECK( track.speed == 80 );
	CHECK( track.legsYaw == 90 && track.torsoYaw == 90 && track.torsoPitch == 0 );

	in.velocity[2] = -80;
	BG_PlayerAnimTrack( &parsed, &track, &in, 1050 );
	BG_PlayerAnimPose( &parsed, &track, 1050, AnimTime, &pose );
	CHECK( !strcmp( pose.legs, "climb_down" ) );

	// retail lets a climb play up to four times as fast
	memset( &track, 0, sizeof( track ) );
	track.climbing = qtrue;
	Paced( &track, 1000, 0, "run" );
	pose = Paced( &track, 1100, 600, "run" );
	CHECK( 1100 - pose.legsStart == 1000 + 400 );
}

// the lines for the seats of a jeep or tank: mounted, vehicle, vehicle_motion
static void TestSeats( void ) {
	static const char	*seats =
		"ANIMATIONS\r\nSTATE COMBAT\r\n{\r\n idle\r\n {\r\n"
		"  mounted vehDriver, vehicle jeep, vehicle_motion idle\r\n  {\r\n   both jeepDriverIdle turretanim\r\n  }\r\n"
		"  mounted vehGunner, vehicle jeep, firing\r\n  {\r\n   both jeepGunnerFire turretanim\r\n  }\r\n"
		"  mounted vehGunner, vehicle jeep\r\n  {\r\n   both jeepGunnerAim turretanim\r\n  }\r\n"
		"  mounted vehGunner, vehicle tank\r\n  {\r\n   both tankAim turretanim\r\n  }\r\n"
		"  mounted vehPassenger1, vehicle jeep, weapons none\r\n  {\r\n   both passenger_idle\r\n  }\r\n"
		"  mounted vehPassenger1, vehicle jeep\r\n  {\r\n   legs passenger_idle torso passenger_rifle\r\n  }\r\n"
		"  default\r\n  {\r\n   both stand\r\n  }\r\n"
		" }\r\n}\r\n";
	playerAnimState_t	state;
	playerAnimChoice_t	choice;

	CHECK( BG_ParsePlayerAnimScript( &parsed, seats ) );
	memset( &state, 0, sizeof( state ) );
	state.weapon = "kar98k_mp";
	state.weaponClass = "rifle";

	// on foot no seat line holds
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_IDLE, &state, 0, &choice ) );
	CHECK( !Q_stricmp( choice.legs, "stand" ) );

	BG_PlayerAnimSeat( SEAT_DRIVER, qfalse, &state );
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_IDLE, &state, 0, &choice ) );
	CHECK( !Q_stricmp( choice.legs, "jeepDriverIdle" ) );

	BG_PlayerAnimSeat( SEAT_GUNNER, qfalse, &state );
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_IDLE, &state, 0, &choice ) );
	CHECK( !Q_stricmp( choice.legs, "jeepGunnerAim" ) );

	BG_PlayerAnimSeat( SEAT_GUNNER, qtrue, &state );
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_IDLE, &state, 0, &choice ) );
	CHECK( !Q_stricmp( choice.legs, "tankAim" ) );

	BG_PlayerAnimSeat( SEAT_PASSENGER, qfalse, &state );
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_IDLE, &state, 0, &choice ) );
	CHECK( !Q_stricmp( choice.torso, "passenger_rifle" ) );
}

// leaning rolls the spine, further crouched and to the left, and shifts the body
static void TestLean( void ) {
	playerAnimTrack_t	track;
	playerAnimBones_t	bones;
	playerState_t		ps;
	entityState_t		es;

	memset( &track, 0, sizeof( track ) );
	BG_PlayerAnimBones( &track, 0, 0, 0, 0.5f, &bones );
	CHECK( Near( bones.angles[PAB_BACK_LOW][ROLL], 13.875f ) );
	CHECK( Near( bones.angles[PAB_BACK_MID][ROLL], 13.875f ) );
	CHECK( Near( bones.angles[PAB_BACK_UP][ROLL], -16.65f ) );
	CHECK( Near( bones.angles[PAB_HEAD][ROLL], -8.325f ) );
	CHECK( Near( bones.angles[PAB_ORIGIN][ROLL], 2.8125f ) );
	CHECK( Near( bones.offset[1], -1.875f ) );

	BG_PlayerAnimBones( &track, EF_CROUCHING, 0, 0, 0.5f, &bones );
	CHECK( Near( bones.angles[PAB_BACK_LOW][ROLL], 26.016f ) );
	BG_PlayerAnimBones( &track, 0, 0, 0, -0.5f, &bones );
	CHECK( Near( bones.angles[PAB_BACK_LOW][ROLL], -21.68f ) );

	// others learn of it from the entity
	memset( &ps, 0, sizeof( ps ) );
	memset( &es, 0, sizeof( es ) );
	ps.leanf = -0.25f;
	BG_PlayerStateToEntityState( &ps, &es, qfalse );
	CHECK( es.angles2[ROLL] == -0.25f );
}

int main( void ) {
	playerAnimChoice_t	choice;
	playerAnimState_t	state;

	CHECK( BG_ParsePlayerAnimScript( &parsed, script ) );

	// the first matching block wins, and the weapon decides which one that is
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qfalse, "kar98k_mp", "rifle", 0 ), "stand" ) );
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qfalse, "", "", 0 ), "stand" ) == 0 );
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qfalse, "", "", 0 ), "stand_unarmed" ) );
	// values joined by AND are alternatives; conditions split by commas all hold
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qtrue, "colt_mp", "pistol", 0 ), "stand_pistol_ads" ) );
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qtrue, "frag_mp", "grenade", 0 ), "stand_pistol_ads" ) );
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qfalse, "colt_mp", "pistol", 0 ), "stand" ) );
	// sets from DEFINES, and names whatever their case
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qfalse, "Other_Stick_mp", "grenade", 0 ), "stand_stick" ) );
	CHECK( !strcmp( Legs( PAL_IDLE, PAS_NOT, qfalse, "mp40_mp", "SMG", 0 ), "stand_auto" ) );

	// legs and torso named apart
	memset( &state, 0, sizeof( state ) );
	state.weapon = "mg34_mp";
	state.weaponClass = "lmg";
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_IDLE, &state, 0, &choice ) );
	CHECK( choice.legs && !strcmp( choice.legs, "stand_legs" ) );
	CHECK( choice.torso && !strcmp( choice.torso, "lmg_torso" ) );
	// "both" is legs and torso
	state.weaponClass = "rifle";
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_IDLE, &state, 0, &choice ) );
	CHECK( choice.torso && !strcmp( choice.torso, "stand" ) );

	CHECK( !strcmp( Legs( PAL_WALK, PAS_LEFT, qtrue, "x", "rifle", 0 ), "walk_left" ) );
	CHECK( !strcmp( Legs( PAL_WALK, PAS_RIGHT, qtrue, "x", "rifle", 0 ), "walk_right" ) );
	CHECK( !strcmp( Legs( PAL_WALK, PAS_NOT, qtrue, "x", "rifle", 0 ), "walk_forward" ) );
	// a movement the script says nothing about
	CHECK( !Legs( PAL_RUN, PAS_NOT, qfalse, "x", "rifle", 0 )[0] );

	// events: legs alone leaves the torso to the movement
	memset( &state, 0, sizeof( state ) );
	state.moveType = PAL_RUN;
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_JUMP, &state, 0, &choice ) );
	CHECK( choice.legs && !strcmp( choice.legs, "runjump" ) );
	CHECK( !choice.torso );
	CHECK( choice.duration == 5 );
	state.moveType = PAL_IDLE;
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_JUMP, &state, 0, &choice ) );
	CHECK( !strcmp( choice.legs, "standjump" ) && choice.duration == 7 );
	// commented out, and an empty block
	CHECK( !Legs( PAL_JUMPBK, PAS_NOT, qfalse, "x", "rifle", 0 )[0] );
	CHECK( !BG_PlayerAnimSelect( &parsed, PAL_LAND, &state, 0, &choice ) );

	// the variant picks among a block's lines, round and round
	CHECK( !strcmp( Legs( PAL_DEATH, PAS_NOT, qfalse, "x", "rifle", 0 ), "death_a" ) );
	CHECK( !strcmp( Legs( PAL_DEATH, PAS_NOT, qfalse, "x", "rifle", 2 ), "death_c" ) );
	CHECK( !strcmp( Legs( PAL_DEATH, PAS_NOT, qfalse, "x", "rifle", 4 ), "death_b" ) );
	// a movetype condition naming a set
	state.moveType = PAL_RUNCR;
	CHECK( BG_PlayerAnimSelect( &parsed, PAL_DEATH, &state, 0, &choice ) );
	CHECK( !strcmp( choice.legs, "crouch_death" ) );

	// standing still, running and walking (a player aiming walks)
	CheckMovement( 0, 0, 0, PAL_IDLE, PAS_NOT );
	CheckMovement( 0, 4, 3, PAL_IDLE, PAS_NOT );
	CheckMovement( 0, 190, 0, PAL_RUN, PAS_NOT );
	CheckMovement( EF_ADS, 80, 0, PAL_WALK, PAS_NOT );
	CheckMovement( 0, 0, -190, PAL_RUN, PAS_LEFT );
	CheckMovement( 0, 0, 190, PAL_RUN, PAS_RIGHT );
	CheckMovement( 0, 134, 134, PAL_RUN, PAS_NOT );
	CheckMovement( 0, -190, 0, PAL_RUNBK, PAS_NOT );
	// never strafing while moving backwards
	CheckMovement( 0, -134, -134, PAL_RUNBK, PAS_NOT );
	CheckMovement( EF_ADS, -80, 10, PAL_WALKBK, PAS_NOT );
	// crouched
	CheckMovement( EF_CROUCHING, 0, 0, PAL_IDLECR, PAS_NOT );
	CheckMovement( EF_CROUCHING, 120, 0, PAL_RUNCR, PAS_NOT );
	CheckMovement( EF_CROUCHING, -120, 0, PAL_RUNCRBK, PAS_NOT );
	CheckMovement( EF_CROUCHING | EF_ADS, 60, 0, PAL_WALKCR, PAS_NOT );
	CheckMovement( EF_CROUCHING | EF_ADS, -60, 0, PAL_WALKCRBK, PAS_NOT );
	// prone has no running
	CheckMovement( EF_PRONE, 0, 0, PAL_IDLEPRONE, PAS_NOT );
	CheckMovement( EF_PRONE, 40, 0, PAL_WALKPRONE, PAS_NOT );
	CheckMovement( EF_PRONE, 0, 40, PAL_WALKPRONE, PAS_RIGHT );
	CheckMovement( EF_PRONE, -40, 0, PAL_WALKPRONEBK, PAS_NOT );
	// aiming is reported for the conditions
	memset( &state, 0, sizeof( state ) );
	BG_PlayerAnimMovement( EF_ADS, 0, 0, &state );
	CHECK( state.ads );

	// the bits the server puts in eFlags; prone is also ducked
	CHECK( BG_PlayerStanceFlags( 0, 0 ) == 0 );
	CHECK( BG_PlayerStanceFlags( PMF_DUCKED, 0 ) == EF_CROUCHING );
	CHECK( BG_PlayerStanceFlags( PMF_DUCKED | PMF_PRONE, 0 ) == EF_PRONE );
	CHECK( BG_PlayerStanceFlags( 0, BUTTON_ADS ) == EF_ADS );
	CHECK( BG_PlayerStanceFlags( PMF_DUCKED, BUTTON_WALKING ) == ( EF_CROUCHING | EF_ADS ) );

	TestTrack();
	TestActions();
	TestEventActions();
	TestFrames();
	TestPace();
	TestBlend();
	TestBones();
	TestTurn();
	TestClimb();
	TestSeats();
	TestLean();

	return TEST_RESULT();
}
