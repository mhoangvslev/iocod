// game[] and pers[] carried from one script context into the next, as
// map_restart(true) does between rounds
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "q_shared.h"
#include "g_scr_persist.h"

static const char *source;
static char result[256];

static void *Allocate( void *ctx, int size ) { return malloc( size ); }
static void Free( void *ctx, void *ptr ) { free( ptr ); }
static const char *ReadFile( void *ctx, const char *filename, int *status ) {
	*status = GSC_OK;
	return source;
}
static int Record( gsc_Context *ctx ) {
	Q_strncpyz( result, gsc_get_string( ctx, 0 ), sizeof( result ) );
	return 0;
}

// runs main() with a game object, restored from saved if given, and saves it again
static void Run( const char *script, const char *saved, char *out, int size, qboolean fits ) {
	gsc_CreateOptions opts;
	gsc_Context *ctx;
	int game;

	memset( &opts, 0, sizeof( opts ) );
	opts.allocate_memory = Allocate;
	opts.free_memory = Free;
	opts.read_file = ReadFile;
	opts.main_memory_size = 192 * 1024 * 1024;
	opts.temp_memory_size = 16 * 1024 * 1024;
	opts.string_table_memory_size = 8 * 1024 * 1024;
	opts.default_self = "self";
	opts.max_threads = 16;

	source = script;
	result[0] = '\0';
	ctx = gsc_create( opts );
	gsc_register_function( ctx, NULL, "record", Record );
	gsc_add_tagged_object( ctx, "#game" );
	gsc_set_global( ctx, "game" );
	if ( saved ) {
		game = gsc_get_global( ctx, "game" );
		G_ScrPersist_Load( ctx, game, saved );
		gsc_pop( ctx, 1 );
	}
	CHECK( gsc_compile( ctx, "test", 0 ) == GSC_OK );
	CHECK( gsc_link( ctx ) == GSC_OK );
	CHECK( gsc_call( ctx, "test", "main", 0 ) == GSC_OK );
	gsc_update( ctx, 0.05f );
	if ( out ) {
		game = gsc_get_global( ctx, "game" );
		CHECK( G_ScrPersist_Save( ctx, game, out, size ) == fits );
		gsc_pop( ctx, 1 );
	}
	gsc_destroy( ctx );
}

int main( void ) {
	static char saved[4096];
	char small[8];

	Run( "main() { game[\"round\"] = 2; game[\"ratio\"] = 1.5; game[\"name\"] = \"a b;c\\n\";\n"
		 "  game[\"spot\"] = (1, -2, 3.5); game[\"live\"] = true;\n"
		 "  game[\"score\"] = []; game[\"score\"][\"allies\"] = 7; game[\"score\"][0] = \"x\"; }\n",
		 NULL, saved, sizeof( saved ), qtrue );

	Run( "main() { s = game[\"spot\"];\n"
		 "  if (game[\"round\"] + 1 == 3 && game[\"ratio\"] == 1.5 && game[\"name\"] == \"a b;c\\n\"\n"
		 "    && s[1] == -2 && s[2] == 3.5 && game[\"live\"]\n"
		 "    && game[\"score\"][\"allies\"] == 7 && game[\"score\"][0] == \"x\") record(\"kept\");\n"
		 "  else record(\"lost\"); }\n", saved, NULL, 0, qtrue );
	CHECK( !strcmp( result, "kept" ) );

	// what cannot fit is reported, not cut short
	Run( "main() { game[\"name\"] = \"a long enough string\"; }\n", NULL, small, sizeof( small ), qfalse );

	// one file holds game[] and each player's pers[], found again by slot
	{
		static char all[256], one[64];

		all[0] = '\0';
		CHECK( G_ScrPersist_Append( all, sizeof( all ), -1, "{4:names3:1 2}" ) );
		CHECK( G_ScrPersist_Append( all, sizeof( all ), 3, "{}" ) );
		CHECK( G_ScrPersist_Find( all, 3, one, sizeof( one ) ) && !strcmp( one, "{}" ) );
		CHECK( G_ScrPersist_Find( all, -1, one, sizeof( one ) ) && !strcmp( one, "{4:names3:1 2}" ) );
		CHECK( !G_ScrPersist_Find( all, 1, one, sizeof( one ) ) );
		CHECK( !G_ScrPersist_Append( all, 30, 4, "{4:names3:abc}" ) );
		CHECK( !G_ScrPersist_Find( all, 4, one, sizeof( one ) ) );
	}

	return TEST_RESULT();
}
