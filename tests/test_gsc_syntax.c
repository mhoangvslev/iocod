// Script syntax the stock single player scripts use
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gsc.h"
#include "test.h"

static const char *source;
static int seen[16];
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
	if ( numSeen < 16 ) {
		seen[numSeen++] = (int)gsc_get_int( ctx, 0 );
	}
	return 0;
}

// compiles and runs main(); qfalse if it does not compile
static int Run( const char *script )
{
	gsc_CreateOptions opts;
	gsc_Context *ctx;
	int compiled;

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
	compiled = gsc_compile( ctx, "test", 0 ) == GSC_OK && gsc_link( ctx ) == GSC_OK;
	if ( compiled ) {
		CHECK( gsc_call( ctx, "test", "main", 0 ) == GSC_OK );
		gsc_update( ctx, 0.05f );
	}
	gsc_destroy( ctx );
	return compiled;
}

int main( void )
{
	// the body runs once before the test
	CHECK( Run( "main() { a = 5; do { record(a); a++; } while ( a < 3 ); record(a); }\n" ) );
	CHECK( numSeen == 2 && seen[0] == 5 && seen[1] == 6 );

	// break and continue inside do/while
	CHECK( Run( "main() { a = 0; do { a++; if ( a == 2 ) continue; if ( a == 4 ) break;\n"
				"  record(a); } while ( a < 10 ); record(100); }\n" ) );
	CHECK( numSeen == 3 && seen[0] == 1 && seen[1] == 3 && seen[2] == 100 );

	// "in" is an ordinary name
	CHECK( Run( "main() { f(7, 8); }\nf(in, out) { x = in; record(x); record(out); }\n" ) );
	CHECK( numSeen == 2 && seen[0] == 7 && seen[1] == 8 );

	// a parameter named twice takes the later argument
	CHECK( Run( "main() { f(1, 2, 3); }\nf(a, b, a) { record(a); record(b); }\n" ) );
	CHECK( numSeen == 2 && seen[0] == 3 && seen[1] == 2 );

	return TEST_RESULT();
}
