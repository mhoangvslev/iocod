// The gun's idle sway and its lag behind a turn, as read from the stock game
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "q_shared.h"
#include "../code/qcommon/bg_gunsway_cod1.h"

static int failed;
#define CHECK( x ) do { if ( !( x ) ) { printf( "line %d: %s\n", __LINE__, #x ); failed = 1; } } while ( 0 )
#define NEAR( a, b ) CHECK( fabs( ( a ) - ( b ) ) < 0.001 )

static void Idles( void ) {
	weaponDef_t	def;
	gunSway_t	s;
	vec3_t		view = { 0, 0, 0 }, a;
	float		right, up;
	int		i;

	memset( &def, 0, sizeof( def ) );
	memset( &s, 0, sizeof( s ) );
	def.aimDownSight = 1;
	def.hipIdleAmount = 30;
	def.adsIdleAmount = 2;
	def.idleCrouchFactor = 0.5f;

	BG_GunSwayStep( &s, &def, 0, qfalse, qfalse, view, 10 );
	BG_GunSway( &s, &def, 0, 1000, a, &right, &up );
	NEAR( a[PITCH], 0.01 * 30 * sin( 1.0 ) );
	NEAR( a[YAW], 0.01 * 30 * sin( 0.7 ) );
	NEAR( a[ROLL], 0.04 * 30 * sin( 0.5 ) );
	BG_GunSway( &s, &def, 1, 1000, a, &right, &up );
	NEAR( a[PITCH], 0.01 * 2 * sin( 1.0 ) );

	// crouching settles towards its factor at a half a second
	BG_GunSwayStep( &s, &def, 0, qtrue, qfalse, view, 500 );
	NEAR( s.idleFactor, 0.75f );
	for ( i = 0; i < 4; i++ ) {
		BG_GunSwayStep( &s, &def, 0, qtrue, qfalse, view, 500 );
	}
	NEAR( s.idleFactor, 0.5f );

	// without sights and without an amount of its own
	def.aimDownSight = 0;
	def.hipIdleAmount = 0;
	BG_GunSway( &s, &def, 0, 1000, a, &right, &up );
	NEAR( a[PITCH], 0.01 * 80 * 0.5 * sin( 1.0 ) );
}

static void LagsATurn( void ) {
	weaponDef_t	def;
	gunSway_t	s;
	vec3_t		view = { 0, 0, 0 }, a;
	float		right, up;

	memset( &def, 0, sizeof( def ) );
	memset( &s, 0, sizeof( s ) );
	def.swayMaxAngle = 4;
	def.swayLerpSpeed = 5;
	def.swayPitchScale = 0.5f;
	def.swayYawScale = 0.5f;
	def.swayHorizScale = 0.2f;
	def.swayVertScale = 0.1f;

	BG_GunSwayStep( &s, &def, 0, qfalse, qfalse, view, 100 );
	view[YAW] = 10;		// clamped to swayMaxAngle
	view[PITCH] = -2;
	BG_GunSwayStep( &s, &def, 0, qfalse, qfalse, view, 100 );
	NEAR( s.turn[YAW], 4 * 0.5 * 0.1 * 5 );
	NEAR( s.turn[PITCH], -2 * 0.5 * 0.1 * 5 );
	NEAR( s.shift[0], 4 * 0.2 * 0.5 );
	NEAR( s.shift[1], -2 * 0.1 * 0.5 );
	BG_GunSway( &s, &def, 0, 0, a, &right, &up );
	NEAR( a[YAW], -1.0 );
	NEAR( right, 0.4 );

	// a long step lands on the target instead of passing it
	view[YAW] = 14;
	BG_GunSwayStep( &s, &def, 0, qfalse, qfalse, view, 1000 );
	NEAR( s.turn[YAW], 2.0 );

	// across the wrap of the yaw it is still a small turn
	memset( &s, 0, sizeof( s ) );
	view[YAW] = 179;
	BG_GunSwayStep( &s, &def, 0, qfalse, qfalse, view, 100 );
	view[YAW] = -179;
	BG_GunSwayStep( &s, &def, 0, qfalse, qfalse, view, 100 );
	NEAR( s.turn[YAW], 2 * 0.5 * 0.5 );

	// a scope's overlay picture takes the place of the swaying gun
	strcpy( def.adsOverlayReticle, "crosshair" );
	BG_GunSway( &s, &def, 1, 0, a, &right, &up );
	NEAR( a[YAW], 0 );
}

// on the sights a shot goes where the gun points, from the hip along the view
static void AimsTheShot( void ) {
	weaponDef_t	def;
	gunSway_t	s;
	vec3_t		view = { 10, 90, 0 }, kick = { -2, 1, 0 }, a;
	float		x, y;

	memset( &def, 0, sizeof( def ) );
	memset( &s, 0, sizeof( s ) );
	def.aimDownSight = 1;
	s.idleFactor = 1;
	s.turn[YAW] = 0.5f;

	BG_GunShotAngles( &s, &def, 0, 0, view, kick, a );
	NEAR( a[PITCH], 10 );
	NEAR( a[YAW], 90 );
	BG_GunShotAngles( &s, &def, 0.5f, 0, view, kick, a );
	NEAR( a[PITCH], 8 );
	NEAR( a[YAW], 90.5 );
	// no sights, no bending
	def.aimDownSight = 0;
	BG_GunShotAngles( &s, &def, 1, 0, view, kick, a );
	NEAR( a[YAW], 90 );

	// where that is on the screen: left of and above the centre
	a[PITCH] = 9;
	a[YAW] = 91;
	BG_GunScreenOfs( view, a, 90, 1000, &x, &y );
	CHECK( fabs( x + 500 * tan( M_PI / 180 ) ) < 0.01 );
	CHECK( fabs( y + 500 * tan( M_PI / 180 ) ) < 0.01 );
}

// where the held gun sits by stance and speed
static void MovesWithTheStance( void ) {
	weaponDef_t	def;
	gunPose_t	p;
	vec3_t		pos, ang;

	memset( &def, 0, sizeof( def ) );
	def.standMoveU = -2;
	def.standMoveMinSpeed = 80;
	def.proneOfsR = 2;
	def.proneMoveF = -100;
	def.proneRotY = 280;
	def.sprintMoveF = -14;
	def.sprintMoveMinSpeed = 110;
	def.posMoveRate = def.posRotRate = 4;
	def.posProneMoveRate = def.posProneRotRate = 1000;

	// the share of the way from the threshold to full speed
	BG_GunPoseTarget( &def, 0, 135, 190, qfalse, pos, ang );
	NEAR( pos[2], -1 );
	BG_GunPoseTarget( &def, 0, 50, 190, qfalse, pos, ang );
	NEAR( pos[2], 0 );
	// a slow crawl moves the gun a little; its rest offset is not scaled
	BG_GunPoseTarget( &def, GUN_PRONE, 19, 190, qfalse, pos, ang );
	NEAR( pos[0], -10 );
	NEAR( pos[1], 2 );
	NEAR( ang[YAW], 28 );
	// reloading leaves only the rest offset
	BG_GunPoseTarget( &def, GUN_PRONE, 19, 190, qtrue, pos, ang );
	NEAR( pos[0], 0 );
	NEAR( pos[1], 2 );
	NEAR( ang[YAW], 0 );
	BG_GunPoseTarget( &def, GUN_SPRINTING, 250, 190, qfalse, pos, ang );
	NEAR( pos[0], -14 );

	// eased by the rate, never slower than a tenth a second, never past
	memset( &p, 0, sizeof( p ) );
	BG_GunPoseStep( &p, &def, 0, 190, 190, qfalse, 100 );
	NEAR( p.pos[2], -2 * 4 * 0.1 );
	p.pos[2] = -1.999f;
	BG_GunPoseStep( &p, &def, 0, 190, 190, qfalse, 100 );
	NEAR( p.pos[2], -2 );
	p.pos[2] = 0.02f;
	BG_GunPoseStep( &p, &def, 0, 0, 190, qfalse, 100 );
	NEAR( p.pos[2], 0.01 );

	// the sights take it all away by half way up
	p.pos[2] = -2;
	BG_GunPose( &p, 0.25f, pos, ang );
	NEAR( pos[2], -1 );
	BG_GunPose( &p, 0.75f, pos, ang );
	NEAR( pos[2], 0 );
}

int main( void ) {
	MovesWithTheStance();
	AimsTheShot();
	Idles();
	LagsATurn();
	return failed;
}
