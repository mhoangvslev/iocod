// Shellshock presets. See docs/client-and-hud.md.
#include "cg_shock.h"

static float ShockValue( const char *text, const char *name ) {
	const char	*p = text, *token;

	while ( 1 ) {
		token = COM_Parse( (char **)&p );
		if ( !token[0] ) {
			return 0;
		}
		if ( !Q_stricmp( token, name ) ) {
			return atof( COM_Parse( (char **)&p ) );
		}
	}
}

static int ShockMsec( const char *text, const char *name ) {
	return (int)( ShockValue( text, name ) * 1000 );
}

void CG_ShockParse( const char *text, cgShock_t *shock ) {
	// in the order of saChannel_t
	static const char	*channels[SA_NUM_CHANNELS] = { "auto", "menu", "weapon", "voice",
		"item", "body", "local", "music", "announcer", "shellshock" };
	int					i;

	memset( shock, 0, sizeof( *shock ) );
	shock->blendTime = ShockMsec( text, "cg_shock_screenBlendTime" );
	shock->blendFade = ShockMsec( text, "cg_shock_screenBlendFadeTime" );
	shock->kickPeriod = ShockMsec( text, "cg_shock_viewKickPeriod" );
	shock->kickRadius = ShockValue( text, "cg_shock_viewKickRadius" );
	shock->kickFade = ShockMsec( text, "cg_shock_viewKickFadeTime" );
	shock->sound = ShockValue( text, "cg_shock_sound" ) != 0;
	shock->loopEndDelay = ShockMsec( text, "cg_shock_soundLoopEndDelay" );
	shock->soundFadeIn = ShockMsec( text, "cg_shock_soundFadeInTime" );
	shock->soundFadeOut = ShockMsec( text, "cg_shock_soundFadeOutTime" );
	shock->soundEndDelay = ShockMsec( text, "cg_shock_soundModEndDelay" );
	for ( i = 0; i < SA_NUM_CHANNELS; i++ ) {
		shock->volume[i] = ShockValue( text, va( "cg_shock_volume_%s", channels[i] ) );
	}
	shock->mouse = ShockValue( text, "cg_shock_mouse" ) != 0;
	shock->sensitivity = ShockValue( text, "cg_shock_mouse_sensitivityscale" );
	shock->mouseFade = ShockMsec( text, "cg_shock_mouse_fadeTime" );
}

// a value from -1 to 1 that is the same each time for the same n
static float ShockNoise( unsigned int n ) {
	n = ( n ^ 61 ) ^ ( n >> 16 );
	n *= 9;
	n ^= n >> 4;
	n *= 0x27d4eb2d;
	n ^= n >> 15;
	return ( n & 0xffff ) / 32767.5f - 1;
}

// the curve through p1 and p2, with p0 and p3 giving the slopes
static float ShockCurve( float p0, float p1, float p2, float p3, float f ) {
	return p1 + 0.5f * f * ( p2 - p0
		+ f * ( 2 * p0 - 5 * p1 + 4 * p2 - p3
		+ f * ( 3 * ( p1 - p2 ) + p3 - p0 ) ) );
}

// how much of an effect is left when it dies down over the last fade ms
static float ShockLeft( int remaining, int fade ) {
	return remaining < fade ? (float)remaining / fade : 1;
}

void CG_ShockKick( const cgShock_t *shock, int elapsed, int duration, float kick[2] ) {
	float			t, f, scale, p[4];
	unsigned int	first;
	int				axis, i;

	kick[0] = kick[1] = 0;
	if ( elapsed < 0 || elapsed >= duration || shock->kickPeriod <= 0 ) {
		return;
	}
	scale = ShockLeft( duration - elapsed, shock->kickFade );
	scale = scale * scale * ( 3 - 2 * scale ) * shock->kickRadius;

	t = (float)elapsed / shock->kickPeriod;
	f = t - (int)t;
	// a shock of another length sways another way
	first = (unsigned int)duration * 61 + (int)t;
	for ( axis = 0; axis < 2; axis++ ) {
		for ( i = 0; i < 4; i++ ) {
			p[i] = ShockNoise( ( first + i ) * 2 + axis );
		}
		kick[axis] = ShockCurve( p[0], p[1], p[2], p[3], f ) * scale;
	}
}

float CG_ShockSensitivity( const cgShock_t *shock, int elapsed, int duration ) {
	if ( !shock->mouse || elapsed < 0 || elapsed >= duration ) {
		return 1;
	}
	return 1 + ( shock->sensitivity - 1 ) * ShockLeft( duration - elapsed, shock->mouseFade );
}

qboolean CG_ShockLoop( const cgShock_t *shock, int elapsed, int duration ) {
	return shock->sound && elapsed >= 0 && elapsed < duration + shock->loopEndDelay;
}

void CG_ShockVolumes( const cgShock_t *shock, int elapsed, int duration, float volume[SA_NUM_CHANNELS] ) {
	float	f = 0;
	int		left, i;

	// the ms of fade out still to go
	left = duration + shock->soundEndDelay + shock->soundFadeOut - elapsed;
	if ( shock->sound && duration > 0 && elapsed >= 0 && left > 0 ) {
		if ( left < shock->soundFadeOut ) {
			f = (float)left / shock->soundFadeOut;
		} else {
			f = elapsed < shock->soundFadeIn ? (float)elapsed / shock->soundFadeIn : 1;
		}
	}
	for ( i = 0; i < SA_NUM_CHANNELS; i++ ) {
		volume[i] = 1 + ( shock->volume[i] - 1 ) * f;
	}
}

int CG_ShockBlend( const cgShock_t *shock, int elapsed, int duration ) {
	if ( elapsed < 0 || elapsed >= duration ) {
		return 0;
	}
	return (int)( shock->blendTime * ShockLeft( duration - elapsed, shock->blendFade ) );
}

float CG_ShockBlendAlpha( int blendTime, int frametime ) {
	return blendTime > 0 ? (float)pow( 0.01, (double)frametime / blendTime ) : 0;
}
