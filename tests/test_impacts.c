// the impact tables of fx/*_impacts.csv
#include "bg_impacts.h"
#include "test.h"

#define SURFACE(n) ((n) << 20)

static impactTable_t table;

int main(void) {
	BG_ParseImpacts(
		"# a comment,,\r\n"
		"\"# a quoted \"\"comment\"\"\"\r\n"
		"grenade_explode,default,fx\\a\\generic.efx\r\n"
		"grenade_explode,snow,fx\\a\\snow.efx  \r\n"
		"grenade_explode,asphalt,fx\\a\\road.efx\r\n"
		"grenade_explode,mud\r\n"
		"rocket_explode,default,fx/b/rocket.efx", &table);

	// paths as the file system takes them, surfaces by the number the map carries
	CHECK(!strcmp(BG_ImpactEffect(&table, "grenade_explode", SURFACE(19)), "fx/a/snow.efx"));
	CHECK(!strcmp(BG_ImpactEffect(&table, "Grenade_Explode", SURFACE(22)), "fx/a/road.efx"));
	// no surface, or a surface without a row
	CHECK(!strcmp(BG_ImpactEffect(&table, "grenade_explode", 0), "fx/a/generic.efx"));
	CHECK(!strcmp(BG_ImpactEffect(&table, "grenade_explode", SURFACE(21)), "fx/a/generic.efx"));
	// a blank effect plays nothing
	CHECK(BG_ImpactEffect(&table, "grenade_explode", SURFACE(14)) == NULL);
	CHECK(!strcmp(BG_ImpactEffect(&table, "rocket_explode", 0), "fx/b/rocket.efx"));
	CHECK(BG_ImpactEffect(&table, "molotov_explode", 0) == NULL);

	// a later file replaces single rows
	BG_ParseImpacts("grenade_explode,snow,fx/c/snow.efx\n", &table);
	CHECK(!strcmp(BG_ImpactEffect(&table, "grenade_explode", SURFACE(19)), "fx/c/snow.efx"));
	CHECK(!strcmp(BG_ImpactEffect(&table, "grenade_explode", 0), "fx/a/generic.efx"));
	// a surface without a bang of its own takes the default one
	{
		char	alias[64];

		CHECK( BG_BlastFallback( alias, sizeof( alias ), "grenade_explode_wood" ) );
		CHECK( !strcmp( alias, "grenade_explode_default" ) );
		CHECK( !BG_BlastFallback( alias, sizeof( alias ), "grenade_explode_default" ) );
		CHECK( !BG_BlastFallback( alias, sizeof( alias ), "satchel_bounce" ) );
	}
	// every sound asks for asphalt as the stock tables spell it
	CHECK( !strcmp( BG_SoundSurfaceName( SURFACE( 22 ) ), "asphault" ) );
	CHECK( !strcmp( BG_SoundSurfaceName( SURFACE( 21 ) ), "wood" ) );
	return TEST_RESULT();
}
