// Notifications in the script VM: a thread that waits for the same event in a
// loop must see every one, also several sent in one server frame.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <gsc.h>

#include "test.h"

static const char *source;
static int seen[16];
static int numSeen;
static char text[64];

static void *Allocate( void *ctx, int size ) { return malloc( size ); }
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

static int RecordText( gsc_Context *ctx )
{
	snprintf( text, sizeof( text ), "%s", gsc_get_string( ctx, 0 ) );
	return 0;
}

// The game calling into script, as it does for the CodeCallback_* functions,
// from inside a builtin (finishPlayerDamage leads to the killed callback)
static int CallBack( gsc_Context *ctx )
{
	int i;

	for ( i = 1; i <= 5; i++ ) {
		gsc_add_int( ctx, i );
	}
	CHECK( gsc_call( ctx, "test", "callee", 5 ) == GSC_OK );
	return 0;
}

// Runs main() for a few server frames and leaves what it recorded in seen
static void Run( const char *script )
{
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
	numSeen = 0;
	ctx = gsc_create( opts );
	CHECK( ctx != NULL );
	if ( !ctx ) {
		return;
	}
	gsc_register_function( ctx, NULL, "record", Record );
	gsc_register_function( ctx, NULL, "recordtext", RecordText );
	gsc_register_function( ctx, NULL, "callback", CallBack );
	gsc_add_tagged_object( ctx, "#level" );
	gsc_set_global( ctx, "level" );
	CHECK( gsc_compile( ctx, "test", 0 ) == GSC_OK );
	CHECK( gsc_link( ctx ) == GSC_OK );
	CHECK( gsc_call( ctx, "test", "main", 0 ) == GSC_OK );
	for ( i = 0; i < 40; i++ ) {
		gsc_update( ctx, 0.05f );
	}
	gsc_destroy( ctx );
}

int main( void )
{
	// several notifications in one frame
	Run( "main() { level thread listen(); wait 0.1;\n"
		 "  level notify(\"hit\", 1); level notify(\"hit\", 2); level notify(\"hit\", 3); }\n"
		 "listen() { for (;;) { level waittill(\"hit\", n); record(n); } }\n" );
	CHECK( numSeen == 3 );
	CHECK( seen[0] == 1 && seen[1] == 2 && seen[2] == 3 );

	// an endon sent between them still ends the thread
	Run( "main() { level thread listen(); wait 0.1;\n"
		 "  level notify(\"hit\", 1); level notify(\"stop\"); level notify(\"hit\", 2); }\n"
		 "listen() { level endon(\"stop\"); for (;;) { level waittill(\"hit\", n); record(n); } }\n" );
	CHECK( numSeen <= 1 );

	// a thread that notifies what it waits for is not run forever
	Run( "main() { level thread listen(); wait 0.1; level notify(\"hit\", 1); }\n"
		 "listen() { for (;;) { level waittill(\"hit\", n); record(n);\n"
		 "  level notify(\"hit\", n + 1); } }\n" );
	CHECK( numSeen == 16 );
	CHECK( seen[15] == 16 );

	// a callback that takes fewer arguments than the game passes gets the
	// first ones, and its own variables stay untouched
	Run( "main() { callback(); }\n"
		 "callee(a, b, c) { record(a); record(b); record(c); x = 0; }\n" );
	CHECK( numSeen == 3 );
	CHECK( seen[0] == 1 && seen[1] == 2 && seen[2] == 3 );

	// one that takes more still gets them in order
	Run( "main() { callback(); }\n"
		 "callee(a, b, c, d, e, f) { record(a); record(e); }\n" );
	CHECK( numSeen == 2 );
	CHECK( seen[0] == 1 && seen[1] == 5 );
	// "thread" runs the new thread up to its first wait, then the caller goes on
	Run( "main() { record(1); level thread other(); record(3); wait 0.1; record(5); }\n"
		 "other() { record(2); wait 0.05; record(4); }\n" );
	CHECK( numSeen == 5 );
	CHECK( seen[0] == 1 && seen[1] == 2 && seen[2] == 3 && seen[3] == 4 && seen[4] == 5 );

	// so what it set up is there for the caller, nested ones too
	Run( "main() { level.n = 0; level thread a(); record(level.n); }\n"
		 "a() { level.n++; level thread b(); level.n++; }\n"
		 "b() { level.n++; }\n" );
	CHECK( numSeen == 1 && seen[0] == 3 );

	// an endon only ends on what is sent after it: stock threads first end the
	// earlier one with a notify and then register for the next one
	Run( "main() { level thread gunner(1); wait 0.1; level thread gunner(2); }\n"
		 "gunner(n) { level notify(\"new\"); level endon(\"new\"); wait 0.2; record(n); }\n" );
	CHECK( numSeen == 1 && seen[0] == 2 );

	// the same for what a thread it started sent before the endon
	Run( "main() { level thread a(); }\n"
		 "a() { level thread b(); level endon(\"y\"); wait 0.1; record(1); }\n"
		 "b() { level notify(\"y\"); }\n" );
	CHECK( numSeen == 1 );

	// but one sent after the event that woke it, by somebody else, does end it
	Run( "main() { level thread listen(); wait 0.1;\n"
		 "  level notify(\"hit\", 1); level notify(\"stop\"); level notify(\"hit\", 2); }\n"
		 "listen() { for (;;) { level waittill(\"hit\", n); record(n); level endon(\"stop\"); } }\n" );
	CHECK( numSeen == 1 );

	// escapes in string literals, as the stock logPrint calls use them
	Run( "main() { recordtext(\"K;a\\n\"); }\n" );
	CHECK( !strcmp( text, "K;a\n" ) );
	Run( "main() { recordtext(\"a\\tb \\\"c\\\" d\\\\e f\\g\"); }\n" );
	CHECK( !strcmp( text, "a\tb \"c\" d\\e f\\g" ) );

	return TEST_RESULT();
}
