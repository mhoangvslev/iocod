#include "../qcommon/q_shared.h"
#include "g_scr_math.h"

// script angles are in degrees

static int Scr_Sin( gsc_Context *ctx )
{
	gsc_add_float( ctx, sin( DEG2RAD( gsc_get_float( ctx, 0 ) ) ) );
	return 1;
}

static int Scr_Cos( gsc_Context *ctx )
{
	gsc_add_float( ctx, cos( DEG2RAD( gsc_get_float( ctx, 0 ) ) ) );
	return 1;
}

static int Scr_Asin( gsc_Context *ctx )
{
	float x = Com_Clamp( -1.0f, 1.0f, gsc_get_float( ctx, 0 ) );

	gsc_add_float( ctx, RAD2DEG( asin( x ) ) );
	return 1;
}

static int Scr_VectorDot( gsc_Context *ctx )
{
	vec3_t a, b;

	gsc_get_vec3( ctx, 0, a );
	gsc_get_vec3( ctx, 1, b );
	gsc_add_float( ctx, DotProduct( a, b ) );
	return 1;
}

static int Scr_AnglesToRight( gsc_Context *ctx )
{
	vec3_t angles, right;

	gsc_get_vec3( ctx, 0, angles );
	AngleVectors( angles, NULL, right, NULL );
	gsc_add_vec3( ctx, right );
	return 1;
}

static int Scr_AnglesToUp( gsc_Context *ctx )
{
	vec3_t angles, up;

	gsc_get_vec3( ctx, 0, angles );
	AngleVectors( angles, NULL, NULL, up );
	gsc_add_vec3( ctx, up );
	return 1;
}

static int Scr_RandomFloatRange( gsc_Context *ctx )
{
	float low = gsc_get_float( ctx, 0 );
	float high = gsc_get_float( ctx, 1 );

	gsc_add_float( ctx, low + ( high - low ) * ( rand() / (float)RAND_MAX ) );
	return 1;
}

// getaiarray( [team] ), getspawnerarray(), getspawnerteamarray( team ):
// there are no soldiers or spawners yet, so the list is empty
static int Scr_EmptyList( gsc_Context *ctx )
{
	gsc_add_object( ctx );
	return 1;
}

void G_Scr_RegisterMath( gsc_Context *ctx )
{
	gsc_register_function( ctx, NULL, "sin", Scr_Sin );
	gsc_register_function( ctx, NULL, "cos", Scr_Cos );
	gsc_register_function( ctx, NULL, "asin", Scr_Asin );
	gsc_register_function( ctx, NULL, "vectordot", Scr_VectorDot );
	gsc_register_function( ctx, NULL, "anglestoright", Scr_AnglesToRight );
	gsc_register_function( ctx, NULL, "anglestoup", Scr_AnglesToUp );
	gsc_register_function( ctx, NULL, "randomfloatrange", Scr_RandomFloatRange );
	gsc_register_function( ctx, NULL, "getaiarray", Scr_EmptyList );
	gsc_register_function( ctx, NULL, "getspawnerarray", Scr_EmptyList );
	gsc_register_function( ctx, NULL, "getspawnerteamarray", Scr_EmptyList );
}
