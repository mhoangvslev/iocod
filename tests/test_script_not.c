// ! takes a decimal, as stock's orientToNormal does when a bomb is planted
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

	source = "main() { zero = 0.0; half = 0.5;\n"
		"  if(!zero) record(\"a\"); if(!half) record(\"b\"); if(!!half) record(\"c\");\n"
		"  record(\"d\"); }\n";
	ctx = gsc_create( opts );
	gsc_register_function( ctx, NULL, "record", Record );
	gsc_add_tagged_object( ctx, "#game" );
	gsc_set_global( ctx, "game" );
	CHECK( gsc_compile( ctx, "test", 0 ) == GSC_OK );
	CHECK( gsc_link( ctx ) == GSC_OK );
	CHECK( gsc_call( ctx, "test", "main", 0 ) == GSC_OK );
	gsc_update( ctx, 0.05f );
	gsc_destroy( ctx );
	CHECK( !strcmp( result, "acd" ) );
	return TEST_RESULT();
}
