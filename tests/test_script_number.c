// Script numbers: a minus sign negates, and a number turned into text reads as
// it does in retail (30, not 30.000000)
#include <stdlib.h>
#include <gsc.h>
#include "test.h"

static const char script[] =
	"main()\n"
	"{\n"
	"	report( 30.0 );\n"
	"	report( \"\" + 30.0 );\n"
	"	report( 0.5 + \" s\" );\n"
	"	x = 2.25;\n"
	"	report( -2.25 );\n"
	"	report( -x );\n"
	"	report( -2 );\n"
	"	v = -(1, 0, -3);\n"
	"	report( v[0] + \" \" + v[2] );\n"
	"	y = 7;\n"
	"	report( (int)2.75 );\n"
	"	report( (float)y / 2 );\n"
	"	report( (int)(y * 0.5) + 1 );\n"
	"	int = 4;\n"
	"	report( (int) + 1 );\n"
	"}\n";

static char reported[11][64];
static int reports;

static int Report(gsc_Context *ctx) {
	if (reports < 11)
		snprintf(reported[reports], sizeof(reported[0]), "%s", gsc_get_string(ctx, 0));
	reports++;
	return 0;
}

static void *Alloc(void *ctx, int size) { (void)ctx; return calloc(1, (size_t)size); }
static void Release(void *ctx, void *ptr) { (void)ctx; free(ptr); }

static const char *ReadScript(void *ctx, const char *filename, int *status) {
	(void)ctx; (void)filename;
	*status = GSC_OK;
	return script;
}

int main(void) {
	gsc_CreateOptions opts;
	gsc_Context *ctx;

	memset(&opts, 0, sizeof(opts));
	opts.allocate_memory = Alloc;
	opts.free_memory = Release;
	opts.read_file = ReadScript;
	opts.main_memory_size = 64 * 1024 * 1024;
	opts.temp_memory_size = 16 * 1024 * 1024;
	opts.string_table_memory_size = 8 * 1024 * 1024;
	opts.default_self = "self";
	opts.max_threads = 4;	/* the default count needs far more memory */

	ctx = gsc_create(opts);
	CHECK(ctx != NULL);
	if (!ctx)
		return TEST_RESULT();

	gsc_register_function(ctx, NULL, "report", Report);
	CHECK(gsc_compile(ctx, "test", 0) == GSC_OK);
	CHECK(gsc_link(ctx) == GSC_OK);
	CHECK(gsc_call(ctx, "test", "main", 0) == GSC_OK);
	gsc_update(ctx, 0.05f);

	CHECK(reports == 11);
	CHECK(!strcmp(reported[0], "30"));
	CHECK(!strcmp(reported[1], "30"));
	CHECK(!strcmp(reported[2], "0.5 s"));
	CHECK(!strcmp(reported[3], "-2.25"));
	CHECK(!strcmp(reported[4], "-2.25"));
	CHECK(!strcmp(reported[5], "-2"));
	CHECK(!strcmp(reported[6], "-1 3"));
	CHECK(!strcmp(reported[7], "2"));
	CHECK(!strcmp(reported[8], "3.5"));
	CHECK(!strcmp(reported[9], "4"));
	CHECK(!strcmp(reported[10], "5"));	/* a variable in brackets, not a cast */

	gsc_destroy(ctx);
	return TEST_RESULT();
}
