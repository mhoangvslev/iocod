// The rules of the stock game's sun, read from its own executable
#include <math.h>
#include <stddef.h>
#include "tr_sunfile.h"

// tangent of the disc's half angle per unit of r_sunsprite_size
#define SUNSPRITE_TAN	0.00131109f

#define SUN_FIELD(key, field) { key, offsetof( sunFile_t, field ) }

static const struct {
	const char *key;
	size_t      offset;
} sunNumbers[] = {
	SUN_FIELD( "r_sunsprite_size", spriteSize ),
	SUN_FIELD( "r_sunflare_min_size", flareMinSize ),
	SUN_FIELD( "r_sunflare_max_size", flareMaxSize ),
	SUN_FIELD( "r_sunflare_min_angle", flareMinAngle ),
	SUN_FIELD( "r_sunflare_max_angle", flareMaxAngle ),
	SUN_FIELD( "r_sunflare_max_alpha", flareMaxAlpha ),
	SUN_FIELD( "r_sunflare_fadein", flareFadeIn ),
	SUN_FIELD( "r_sunflare_fadeout", flareFadeOut ),
	SUN_FIELD( "r_sunblind_min_angle", blindMinAngle ),
	SUN_FIELD( "r_sunblind_max_angle", blindMaxAngle ),
	SUN_FIELD( "r_sunblind_max_darken", blindMaxDarken ),
	SUN_FIELD( "r_sunblind_fadein", blindFadeIn ),
	SUN_FIELD( "r_sunblind_fadeout", blindFadeOut ),
	SUN_FIELD( "r_sunglare_min_angle", glareMinAngle ),
	SUN_FIELD( "r_sunglare_max_angle", glareMaxAngle ),
	SUN_FIELD( "r_sunglare_max_lighten", glareMaxLighten ),
	SUN_FIELD( "r_sunglare_fadein", glareFadeIn ),
	SUN_FIELD( "r_sunglare_fadeout", glareFadeOut ),
};

qboolean SunFile_Parse( const char *text, sunFile_t *sun ) {
	char     *p = (char *)text;
	char      key[MAX_TOKEN_CHARS];
	char     *value;
	qboolean  found = qfalse;
	int       i;

	memset( sun, 0, sizeof( *sun ) );

	while ( 1 ) {
		Q_strncpyz( key, COM_ParseExt( &p, qtrue ), sizeof( key ) );
		if ( !key[0] ) {
			return found;
		}
		value = COM_ParseExt( &p, qfalse );

		if ( !Q_stricmp( key, "r_sunsprite_shader" ) ) {
			Q_strncpyz( sun->spriteShader, value, sizeof( sun->spriteShader ) );
			found = qtrue;
		} else if ( !Q_stricmp( key, "r_sunflare_shader" ) ) {
			Q_strncpyz( sun->flareShader, value, sizeof( sun->flareShader ) );
			found = qtrue;
		} else {
			for ( i = 0; i < ARRAY_LEN( sunNumbers ); i++ ) {
				if ( !Q_stricmp( key, sunNumbers[i].key ) ) {
					*(float *)( (byte *)sun + sunNumbers[i].offset ) = atof( value );
					found = qtrue;
					break;
				}
			}
		}
	}
}

float SunFile_Ramp( float dot, float minAngle, float maxAngle ) {
	float min = cos( minAngle * M_PI / 180 );
	float max = cos( maxAngle * M_PI / 180 );

	if ( dot <= min ) {
		return 0;
	}
	if ( dot >= max ) {
		return 1;
	}
	return ( dot - min ) / ( max - min );
}

float SunFile_Fade( float current, float target, float fadeIn, float fadeOut, int msec ) {
	float seconds = target > current ? fadeIn : fadeOut;
	float step;

	if ( seconds <= 0 ) {
		return target;
	}
	step = msec / ( seconds * 1000 );
	if ( target > current ) {
		return current + step < target ? current + step : target;
	}
	return current - step > target ? current - step : target;
}

void SunFile_Flare( const sunFile_t *sun, float dot, float *halfSize, float *alpha ) {
	float f = SunFile_Ramp( dot, sun->flareMinAngle, sun->flareMaxAngle );

	*halfSize = f > 0 ? ( sun->flareMinSize + sun->flareMaxSize * f ) * 0.5f : 0;
	*alpha = sun->flareMaxAlpha * f;
}

float SunFile_SpriteTan( const sunFile_t *sun ) {
	return sun->spriteSize * SUNSPRITE_TAN;
}
