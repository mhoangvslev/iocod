// An endon holds until the function that declared it returns, as in stock's
// Base Assault, whose stopwatch_delete ends and notifies on the same name
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "q_shared.h"
#include "gsc.h"

static const char *source;
static char result[256];

static void *Allocate( void *ctx, int size ) { return malloc( size ); }
static void Free( void *ctx, void *ptr ) { free( ptr ); }
static const char *ReadFile( void *ctx, const char *filename, int *status ) {
	*status = GSC_OK;
	return source;
}
static int Record( gsc_Context *ctx ) {
	Q_strcat( result, sizeof( result ), gsc_get_string( ctx, 0 ) );
	return 0;
}

// runs main() for a few frames and returns what it recorded
static const char *Run( const char *script ) {
	gsc_CreateOptions opts;
	gsc_Context *ctx;
	int i;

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
	gsc_add_tagged_object( ctx, "#level" );
	gsc_set_global( ctx, "level" );
	CHECK( gsc_compile( ctx, "test", 0 ) == GSC_OK );
	CHECK( gsc_link( ctx ) == GSC_OK );
	CHECK( gsc_call( ctx, "test", "main", 0 ) == GSC_OK );
	for ( i = 0; i < 4; i++ ) {
		gsc_update( ctx, 0.05f );
	}
	gsc_destroy( ctx );
	return result;
}

int main( void ) {
	// once the function has returned, its endon no longer ends the thread
	CHECK( !strcmp( Run( "clean() { level endon(\"stop\"); level notify(\"stop\"); }\n"
		"helper() { level endon(\"stop\"); }\n"
		"main() { helper(); level notify(\"stop\"); record(\"a\"); wait 0.05; record(\"b\"); }\n" ), "ab" ) );
	// while it runs it still does, and the caller's own endon outlives the call
	CHECK( !strcmp( Run( "helper() { level endon(\"other\"); }\n"
		"main() { level endon(\"stop\"); helper(); record(\"a\"); level notify(\"stop\"); wait 0.05; record(\"b\"); }\n" ), "a" ) );
	CHECK( !strcmp( Run( "helper() { level endon(\"stop\"); level notify(\"stop\"); wait 0.05; record(\"x\"); }\n"
		"main() { record(\"a\"); helper(); record(\"b\"); }\n" ), "a" ) );
	// a function called many times does not use up the thread's endons
	CHECK( !strcmp( Run( "helper() { level endon(\"stop\"); }\n"
		"main() { for(i = 0; i < 20; i++) helper(); record(\"a\"); }\n" ), "a" ) );
	return TEST_RESULT();
}
