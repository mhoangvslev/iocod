#include "test.h"
#include "g_damage_trigger.h"
#include "bg_public.h"

/* mp_foy's bell tower: explosions and projectiles bring it down, small arms do not */
static void test_spawnflags( void )
{
	int total = 0;

	CHECK( !G_DamageTriggerHit( 115, 0, 0, &total, MOD_PISTOL_BULLET, 30 ) );
	CHECK( !G_DamageTriggerHit( 115, 0, 0, &total, MOD_RIFLE_BULLET, 30 ) );
	CHECK( !G_DamageTriggerHit( 115, 0, 0, &total, MOD_MELEE, 150 ) );
	CHECK( !G_DamageTriggerHit( 115, 0, 0, &total, MOD_GRENADE_SPLASH, 100 ) );
	CHECK( G_DamageTriggerHit( 115, 0, 0, &total, MOD_PROJECTILE, 100 ) );
	CHECK( G_DamageTriggerHit( 115, 0, 0, &total, MOD_EXPLOSIVE, 100 ) );
	/* the radiusDamage builtin counts as miscellaneous */
	CHECK( G_DamageTriggerHit( 115, 0, 0, &total, MOD_TRIGGER_HURT, 100 ) );
	CHECK( !G_DamageTriggerHit( TRIGGER_DAMAGE_MISC_NO, 0, 0, &total, MOD_TRIGGER_HURT, 100 ) );
}

static void test_threshold_and_accumulate( void )
{
	int total = 0;

	CHECK( !G_DamageTriggerHit( 0, 50, 0, &total, MOD_RIFLE_BULLET, 49 ) );
	CHECK( G_DamageTriggerHit( 0, 50, 0, &total, MOD_RIFLE_BULLET, 50 ) );
	CHECK( !G_DamageTriggerHit( 0, 0, 0, &total, MOD_RIFLE_BULLET, 0 ) );

	total = 0;
	CHECK( !G_DamageTriggerHit( 0, 20, 100, &total, MOD_RIFLE_BULLET, 60 ) );
	CHECK( !G_DamageTriggerHit( 0, 20, 100, &total, MOD_RIFLE_BULLET, 10 ) );	/* too weak to add up */
	CHECK( G_DamageTriggerHit( 0, 20, 100, &total, MOD_RIFLE_BULLET, 60 ) );
	CHECK( !G_DamageTriggerHit( 0, 20, 100, &total, MOD_RIFLE_BULLET, 60 ) );	/* starts again */
}

static void test_segment( void )
{
	vec3_t mins = { 0, 0, 0 }, maxs = { 10, 10, 10 };
	vec3_t west = { -5, 5, 5 }, east = { 20, 5, 5 }, short_of = { -1, 5, 5 };
	vec3_t high = { -5, 5, 20 }, high_east = { 20, 5, 20 }, inside = { 5, 5, 5 };

	CHECK( G_SegmentTouchesBox( west, east, mins, maxs ) );
	CHECK( G_SegmentTouchesBox( east, west, mins, maxs ) );
	CHECK( G_SegmentTouchesBox( west, inside, mins, maxs ) );
	CHECK( !G_SegmentTouchesBox( west, short_of, mins, maxs ) );
	CHECK( !G_SegmentTouchesBox( high, high_east, mins, maxs ) );
}

int main( void )
{
	test_spawnflags();
	test_threshold_and_accumulate();
	test_segment();
	return TEST_RESULT();
}
