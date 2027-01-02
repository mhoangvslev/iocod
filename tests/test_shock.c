// shellshock presets (scripts/*.shock) and what they do over a shock's time
#include "cg_shock.h"
#include "test.h"
#include <math.h>

static const char *preset =
	"cg_shock_screenBlendTime \"0.4\"\n"
	"cg_shock_screenBlendFadeTime \"1\"\n"
	"cg_shock_viewKickPeriod \".75\"\n"
	"cg_shock_viewKickRadius \".05\"\n"
	"cg_shock_viewKickFadeTime \"3\"\n"
	"cg_shock_sound \"1\"\n"
	"cg_shock_soundLoopEndDelay \"-1.5\"\n"
	"cg_shock_soundFadeInTime \".25\"\n"
	"cg_shock_soundFadeOutTime \"2.5\"\n"
	"cg_shock_soundModEndDelay \"-.75\"\n"
	"cg_shock_volume_weapon \"0.5\"\n"
	"cg_shock_volume_voice \"0.2\"\n"
	"cg_shock_volume_announcer \"1\"\n"
	"cg_shock_mouse \"1\"\n"
	"cg_shock_mouse_sensitivityscale \"0.5\"\n"
	"cg_shock_mouse_fadeTime \"2\"\n";

static float MaxKick( const cgShock_t *s, int from, int to, int duration ) {
	float	kick[2], max = 0;
	int		t;

	for ( t = from; t < to; t += 10 ) {
		CG_ShockKick( s, t, duration, kick );
		if ( fabs( kick[0] ) > max ) max = fabs( kick[0] );
		if ( fabs( kick[1] ) > max ) max = fabs( kick[1] );
	}
	return max;
}

int main( void ) {
	cgShock_t	s, off;
	float		a[2], b[2];
	int			t;
	float		step = 0;
	float		vol[SA_NUM_CHANNELS];

	CG_ShockParse( preset, &s );
	CHECK( s.sound && s.mouse );

	// the view sways within the radius, and dies down over the last 3 s
	CHECK( MaxKick( &s, 0, 2000, 10000 ) > 0.01f );
	CHECK( MaxKick( &s, 0, 7000, 10000 ) < 0.07f );
	CHECK( MaxKick( &s, 9700, 10000, 10000 ) < 0.005f );
	CG_ShockKick( &s, 10000, 10000, a );
	CHECK( a[0] == 0 && a[1] == 0 );
	// smooth: no jumps between frames
	for ( t = 0; t < 5000; t += 5 ) {
		CG_ShockKick( &s, t, 10000, a );
		CG_ShockKick( &s, t + 5, 10000, b );
		if ( fabs( b[0] - a[0] ) > step ) step = fabs( b[0] - a[0] );
	}
	CHECK( step < 0.005f );

	// the mouse is slowed, and comes back over the last 2 s
	CHECK( CG_ShockSensitivity( &s, 0, 10000 ) == 0.5f );
	CHECK( CG_ShockSensitivity( &s, 9000, 10000 ) == 0.75f );
	CHECK( CG_ShockSensitivity( &s, 10000, 10000 ) == 1 );

	// the ringing stops 1.5 s before the shock does
	CHECK( CG_ShockLoop( &s, 0, 10000 ) );
	CHECK( CG_ShockLoop( &s, 8499, 10000 ) );
	CHECK( !CG_ShockLoop( &s, 8500, 10000 ) );

	// other sounds drop to the preset's volumes, and come back from 0.75 s
	// before the end over 2.5 s
	CG_ShockVolumes( &s, 125, 10000, vol );
	CHECK( vol[SA_CHANNEL_WEAPON] == 0.75f );
	CG_ShockVolumes( &s, 1000, 10000, vol );
	CHECK( vol[SA_CHANNEL_WEAPON] == 0.5f && fabs( vol[SA_CHANNEL_VOICE] - 0.2f ) < 0.001f );
	CHECK( vol[SA_CHANNEL_ANNOUNCER] == 1 );
	CG_ShockVolumes( &s, 10500, 10000, vol );
	CHECK( vol[SA_CHANNEL_WEAPON] == 0.75f );
	CG_ShockVolumes( &s, 11750, 10000, vol );
	CHECK( vol[SA_CHANNEL_WEAPON] == 1 );
	// never shocked
	CG_ShockVolumes( &s, 5000, 0, vol );
	CHECK( vol[SA_CHANNEL_WEAPON] == 1 );

	// the last frame is blended over the new one, less over the last second
	CHECK( CG_ShockBlend( &s, 0, 10000 ) == 400 );
	CHECK( CG_ShockBlend( &s, 9500, 10000 ) == 200 );
	CHECK( CG_ShockBlend( &s, 10000, 10000 ) == 0 );
	CHECK( CG_ShockBlend( &s, 0, 0 ) == 0 );
	// a hundredth of a frame is left after that long, at any frame rate
	CHECK( fabs( CG_ShockBlendAlpha( 400, 400 ) - 0.01f ) < 0.001f );
	CHECK( fabs( CG_ShockBlendAlpha( 400, 200 ) - 0.1f ) < 0.001f );
	CHECK( CG_ShockBlendAlpha( 0, 16 ) == 0 );

	// no preset, no effect
	CG_ShockParse( "", &off );
	CHECK( MaxKick( &off, 0, 1000, 10000 ) == 0 );
	CHECK( CG_ShockSensitivity( &off, 0, 10000 ) == 1 );
	CHECK( !CG_ShockLoop( &off, 0, 10000 ) );
	return TEST_RESULT();
}
