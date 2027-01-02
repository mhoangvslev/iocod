// Script functions the single player scripts call, run through the real VM
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gsc.h"
#include "test.h"
#include "g_scr_math.h"

static const char *source;
static float seen[32];
static int numSeen;

static void *Allocate( void *ctx, int size ) { return calloc( 1, (size_t)size ); }
static void Free( void *ctx, void *ptr ) { free( ptr ); }

static const char *ReadFile( void *ctx, const char *filename, int *status )
{
	*status = GSC_OK;
	return source;
}

static int Record( gsc_Context *ctx )
{
	if ( numSeen < 32 ) {
		seen[numSeen++] = gsc_get_float( ctx, 0 );
	}
	return 0;
}

static void Run( const char *script )
{
	gsc_CreateOptions opts;
	gsc_Context *ctx;

	memset( &opts, 0, sizeof( opts ) );
	opts.allocate_memory = Allocate;
	opts.free_memory = Free;
	opts.read_file = ReadFile;
	opts.main_memory_size = 64 * 1024 * 1024;
	opts.temp_memory_size = 16 * 1024 * 1024;
	opts.string_table_memory_size = 8 * 1024 * 1024;
	opts.default_self = "self";
	opts.max_threads = 16;

	source = script;
	numSeen = 0;
	ctx = gsc_create( opts );
	gsc_register_function( ctx, NULL, "record", Record );
	G_Scr_RegisterMath( ctx );
	CHECK( gsc_compile( ctx, "test", 0 ) == GSC_OK );
	CHECK( gsc_link( ctx ) == GSC_OK );
	CHECK( gsc_call( ctx, "test", "main", 0 ) == GSC_OK );
	gsc_update( ctx, 0.05f );
	gsc_destroy( ctx );
}

#define NEAR( a, b ) ( fabs( (a) - (b) ) < 0.001 )

int main( void )
{
	gsc_CreateOptions game;
	gsc_Context *ctx;

	// the VM starts with the memory the game gives it
	memset( &game, 0, sizeof( game ) );
	game.allocate_memory = Allocate;
	game.free_memory = Free;
	game.read_file = ReadFile;
	game.main_memory_size = G_SCR_MAIN_MEMORY;
	game.temp_memory_size = G_SCR_TEMP_MEMORY;
	game.string_table_memory_size = G_SCR_STRING_MEMORY;
	game.default_self = "self";
	game.max_threads = G_SCR_MAX_THREADS;
	ctx = gsc_create( game );
	CHECK( ctx != NULL );
	if ( ctx ) {
		gsc_destroy( ctx );
	}

	// angles are in degrees
	Run( "main() { record(sin(30)); record(cos(60)); record(asin(0.5));\n"
		 "  record(vectordot((1,2,3), (4,5,6)));\n"
		 "  r = anglestoright((0,90,0)); record(r[0]); record(r[1]);\n"
		 "  u = anglestoup((0,0,0)); record(u[2]); }\n" );
	CHECK( numSeen == 7 );
	CHECK( NEAR( seen[0], 0.5f ) && NEAR( seen[1], 0.5f ) && NEAR( seen[2], 30 ) );
	CHECK( NEAR( seen[3], 32 ) );
	CHECK( NEAR( seen[4], 1 ) && NEAR( seen[5], 0 ) );
	CHECK( NEAR( seen[6], 1 ) );

	Run( "main() { for (i = 0; i < 20; i++) { x = randomfloatrange(5, 6);\n"
		 "  if (x < 5) record(x); if (x > 6) record(x); } record(1); }\n" );
	CHECK( numSeen == 1 );

	// no soldiers exist yet: an empty array, in any spelling and for any team
	Run( "main() { a = getaiarray(); record(a.size); b = getaiArray(\"axis\"); record(b.size);\n"
		 "  for (i = 0; i < a.size; i++) record(99); }\n" );
	CHECK( numSeen == 2 && seen[0] == 0 && seen[1] == 0 );

	Run( "main() { a = getspawnerarray(); record(a.size);\n"
		 "  b = getspawnerteamarray(\"axis\"); record(b.size); }\n" );
	CHECK( numSeen == 2 && seen[0] == 0 && seen[1] == 0 );

	return TEST_RESULT();
}
