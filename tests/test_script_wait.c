// wait takes as many server frames as its time holds, so that stock's progress
// loops, a wait of one frame a step, take the time they say
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "q_shared.h"
#include "gsc.h"

static const char *source;
static char result[256];
static int frame;

static void *Allocate( void *ctx, int size ) { return malloc( size ); }
static void Free( void *ctx, void *ptr ) { free( ptr ); }
static const char *ReadFile( void *ctx, const char *filename, int *status ) {
	*status = GSC_OK;
	return source;
}
static int Frame( gsc_Context *ctx ) {
	gsc_add_int( ctx, frame );
	return 1;
}
static int Record( gsc_Context *ctx ) {
	Q_strcat( result, sizeof( result ), va( "%s ", gsc_get_string( ctx, 0 ) ) );
	return 0;
}

int main( void ) {
	gsc_CreateOptions opts;
	gsc_Context *ctx;

	memset( &opts, 0, sizeof( opts ) );
	opts.allocate_memory = Allocate;
	opts.free_memory = Free;
	opts.read_file = ReadFile;
	opts.main_memory_size = 192 * 1024 * 1024;
	opts.temp_memory_size = 16 * 1024 * 1024;
	opts.string_table_memory_size = 8 * 1024 * 1024;
	opts.default_self = "self";
	opts.max_threads = 16;

	source = "main() { t = frame(); wait 0.05; record(\"\" + (frame() - t));\n"
		"  t = frame(); wait 0.2; record(\"\" + (frame() - t));\n"
		"  t = frame(); for(i = 0; i < 100; i++) wait 0.05; record(\"\" + (frame() - t)); }\n";
	ctx = gsc_create( opts );
	gsc_register_function( ctx, NULL, "record", Record );
	gsc_register_function( ctx, NULL, "frame", Frame );
	gsc_add_tagged_object( ctx, "#game" );
	gsc_set_global( ctx, "game" );
	CHECK( gsc_compile( ctx, "test", 0 ) == GSC_OK );
	CHECK( gsc_link( ctx ) == GSC_OK );
	CHECK( gsc_call( ctx, "test", "main", 0 ) == GSC_OK );
	for ( frame = 1; frame < 400; frame++ ) {
		gsc_update( ctx, 0.05f );
		gsc_update( ctx, 0.0f );	// as when a player connects: no time passes
	}
	gsc_destroy( ctx );
	printf( "CHECK got [%s]\n", result );
	CHECK( !strcmp( result, "1 4 100 " ) );
	return TEST_RESULT();
}
