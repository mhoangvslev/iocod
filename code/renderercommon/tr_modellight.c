// Call of Duty model lighting, following the stock executable. Each vertex gets
// ambient + the sum over up to eight lights of ( ambient + diffuse * max( 0, N.L ) ),
// as OpenGL's fixed-function lighting computed it, clamped to 1.
#include <math.h>

#include "tr_modellight.h"

#define CELL_XY		32
#define CELL_Z		64
#define CELL_ORIGIN	131072
#define SUN_STEPS	3			// rays per side that sky visibility is measured with
#define TRACE_FAR	32768.0f

enum { CORNER_EMPTY, CORNER_VALID, CORNER_INVALID };

static int ReadInt( const byte *p ) {
	int v;

	memcpy( &v, p, 4 );
	return LittleLong( v );
}

static float ReadFloat( const byte *p ) {
	float v;

	memcpy( &v, p, 4 );
	return LittleFloat( v );
}

static int ReadShort( const byte *p ) {
	short v;

	memcpy( &v, p, 2 );
	return LittleShort( v );
}

static void ReadVec( const byte *p, vec3_t v ) {
	v[0] = ReadFloat( p );
	v[1] = ReadFloat( p + 4 );
	v[2] = ReadFloat( p + 8 );
}

static void ReadLight( const mlWorld_t *world, int i, mlLight_t *light ) {
	const byte *p = world->lights + i * ML_LIGHT_BYTES;

	light->type = ReadInt( p );
	ReadVec( p + 4, light->color );
	ReadVec( p + 16, light->pos );
	ReadVec( p + 28, light->dir );
	light->a = ReadFloat( p + 40 );
	light->b = ReadFloat( p + 44 );
	light->c = ReadFloat( p + 48 );
	light->e = ReadInt( p + 52 );
}

/*
================
worldspawn
================
*/
void ML_DefaultKeys( mlKeys_t *keys ) {
	memset( keys, 0, sizeof( *keys ) );
	keys->diffuseFraction = 0.5f;
	keys->sunlight = 1;
	VectorSet( keys->sunColor, 1, 1, 1 );
}

static void ParseVec( const char *value, vec3_t v ) {
	VectorClear( v );
	sscanf( value, "%f %f %f", &v[0], &v[1], &v[2] );
}

void ML_ParseKey( mlKeys_t *keys, const char *key, const char *value ) {
	if ( !Q_stricmp( key, "ambient" ) ) {
		keys->ambientKey = atof( value );
	} else if ( !Q_stricmp( key, "_color" ) ) {
		ParseVec( value, keys->color );
	} else if ( !Q_stricmp( key, "diffuseFraction" ) ) {
		keys->diffuseFraction = atof( value );
	} else if ( !Q_stricmp( key, "sunlight" ) ) {
		keys->sunlight = atof( value );
	} else if ( !Q_stricmp( key, "suncolor" ) ) {
		ParseVec( value, keys->sunColor );
	} else if ( !Q_stricmp( key, "sundiffusecolor" ) ) {
		ParseVec( value, keys->skyColor );
		keys->hasSkyColor = qtrue;
	}
}

// scaled so that the largest part is 1
static void MaxNormalize( const vec3_t in, vec3_t out ) {
	float max = MAX( MAX( in[0], in[1] ), in[2] );

	if ( max <= 0 ) {
		VectorClear( out );
		return;
	}
	VectorScale( in, 1.0f / max, out );
}

void ML_SetColors( mlWorld_t *world, const mlKeys_t *keys ) {
	float	ambient = keys->ambientKey;
	float	direct;
	vec3_t	color;

	if ( ambient > 2 ) {
		ambient *= 4.0f / 255;
	}
	MaxNormalize( keys->color, color );
	VectorScale( color, ambient, world->ambient );

	direct = keys->sunlight - ambient;
	MaxNormalize( keys->sunColor, color );
	VectorScale( color, ( 1 - keys->diffuseFraction ) * direct, world->sun );
	MaxNormalize( keys->hasSkyColor ? keys->skyColor : keys->sunColor, color );
	VectorScale( color, keys->diffuseFraction * direct, world->sky );
}

/*
================
the map
================
*/
static int PointLeaf( const mlWorld_t *world, const vec3_t p ) {
	int num = 0;

	if ( !world->numNodes ) {
		return 0;
	}
	while ( num >= 0 && num < world->numNodes ) {
		const byte	*node = world->nodes + num * 36;
		int			planeNum = ReadInt( node );
		const byte	*plane;
		vec3_t		normal;

		if ( planeNum < 0 || planeNum >= world->numPlanes ) {
			return 0;
		}
		plane = world->planes + planeNum * 16;
		ReadVec( plane, normal );
		num = ReadInt( node + ( DotProduct( p, normal ) - ReadFloat( plane + 12 ) >= 0 ? 4 : 8 ) );
	}
	num = -1 - num;
	return num >= 0 && num < world->numLeafs ? num : 0;
}

typedef struct {
	int			cluster;
	qboolean	seesSky;
	int			numLights;
	int			lights[ML_MAX_LEAF_LIGHTS];
} mlLeaf_t;

static void ReadLeaf( const mlWorld_t *world, int num, mlLeaf_t *leaf ) {
	const byte	*p = world->leafs + num * 36;
	int			first = ReadInt( p + 28 );
	int			count = ReadInt( p + 32 );
	int			i;

	leaf->cluster = ReadInt( p );
	leaf->seesSky = qfalse;
	leaf->numLights = 0;
	for ( i = 0; i < count; i++ ) {
		int light;

		if ( first < 0 || first + i >= world->numLightIndices ) {
			break;
		}
		light = ReadShort( world->lightIndices + ( first + i ) * 2 );
		if ( light < 0 ) {
			leaf->seesSky = qtrue;
		} else if ( light < world->numLights && leaf->numLights < ML_MAX_LEAF_LIGHTS ) {
			leaf->lights[leaf->numLights++] = light;
		}
	}
}

/*
================
visibility from the corners of the grid
================
*/
static qboolean RayEscapes( const mlWorld_t *world, const vec3_t start, const vec3_t end ) {
	mlTrace_t tr;

	world->trace( &tr, start, end );
	return tr.fraction >= 1 || tr.sky;
}

// trace what can be seen from a corner, as stock does for one the map does not hold
static void BuildCorner( const mlWorld_t *world, const vec3_t corner, const vec3_t point,
		const mlLeaf_t *leaf, byte *slot ) {
	vec3_t		start, end, dir;
	mlTrace_t	tr;
	int			mask = 0, sky = 0;
	int			i, x, y;

	VectorSubtract( point, corner, dir );
	VectorNormalize( dir );
	VectorMA( corner, 0.01f, dir, start );
	world->trace( &tr, start, point );
	if ( tr.startsolid || tr.fraction < 1 ) {
		slot[4] = CORNER_INVALID;
		return;
	}

	for ( i = 0; i < leaf->numLights; i++ ) {
		mlLight_t light;

		ReadLight( world, leaf->lights[i], &light );
		if ( light.type == 1 ) {
			VectorMA( corner, 0.1f, light.dir, start );
			VectorMA( corner, TRACE_FAR, light.dir, end );
			if ( RayEscapes( world, start, end ) ) {
				mask |= 1 << i;
			}
			continue;
		}
		VectorSubtract( light.pos, corner, dir );
		VectorNormalize( dir );
		VectorMA( corner, 0.1f, dir, start );
		world->trace( &tr, start, light.pos );
		if ( !tr.startsolid && tr.fraction >= 1 ) {
			mask |= 1 << i;
		}
	}

	if ( leaf->seesSky ) {
		VectorCopy( corner, start );
		start[2] += 0.1f;
		for ( x = -1; x <= 1; x++ ) {
			for ( y = -1; y <= 1; y++ ) {
				VectorSet( end, corner[0] + x * TRACE_FAR, corner[1] + y * TRACE_FAR,
					corner[2] + TRACE_FAR );
				if ( RayEscapes( world, start, end ) ) {
					sky += 2;
					mask |= 0x8000;
				}
			}
		}
	}

	slot[4] = CORNER_VALID;
	slot[5 + SUN_STEPS - 1] = sky;
	slot[10] = mask & 0xff;
	slot[11] = mask >> 8;
}

static unsigned ReverseBytes( unsigned v ) {
	v = ( ( v >> 1 ) & 0x55555555u ) | ( ( v & 0x55555555u ) << 1 );
	v = ( ( v >> 2 ) & 0x33333333u ) | ( ( v & 0x33333333u ) << 2 );
	return ( ( v >> 4 ) & 0x0f0f0f0fu ) | ( ( v & 0x0f0f0f0fu ) << 4 );
}

// the slot of a corner, filled in first if the cache does not hold it
static const byte *FindCorner( mlWorld_t *world, unsigned ix, unsigned iy, unsigned iz,
		const vec3_t point, const mlLeaf_t *leaf ) {
	unsigned	key = ( ( ( iy << 10 ) | ( ix & 0x3ff ) ) << 12 ) | ( leaf->cluster & 0xfff );
	unsigned	bucket = ( ReverseBytes( iz ) + iy * 0xC41u - ix * 0xC3Du ) & ( ML_BUCKETS - 1 );
	byte		*slots = world->cache + bucket * ML_BUCKET_SLOTS * ML_SLOT_BYTES;
	byte		*slot;
	vec3_t		corner;
	int			i;

	for ( i = 0; i < ML_BUCKET_SLOTS; i++ ) {
		slot = slots + i * ML_SLOT_BYTES;
		if ( slot[4] == CORNER_EMPTY ) {
			break;
		}
		if ( (unsigned)ReadInt( slot ) == key ) {
			return slot;
		}
	}
	if ( i == ML_BUCKET_SLOTS ) {
		memmove( slots + ML_SLOT_BYTES, slots, ( ML_BUCKET_SLOTS - 1 ) * ML_SLOT_BYTES );
		slot = slots;
	}

	memset( slot, 0, ML_SLOT_BYTES );
	key = (unsigned)LittleLong( (int)key );
	memcpy( slot, &key, 4 );
	VectorSet( corner, (float)( (int)ix * CELL_XY - CELL_ORIGIN ),
		(float)( (int)iy * CELL_XY - CELL_ORIGIN ), (float)( (int)iz * CELL_Z - CELL_ORIGIN ) );
	BuildCorner( world, corner, point, leaf, slot );
	return slot;
}

// how much of each of the leaf's lights and of the sky reaches the point, blended
// from the eight corners around it
static void Visibility( mlWorld_t *world, const vec3_t point, const mlLeaf_t *leaf,
		float *weights, float *skyVis ) {
	const float	size[3] = { CELL_XY, CELL_XY, CELL_Z };
	unsigned	cell[3];
	float		frac[3];
	float		total = 0;
	int			i, j, c;

	for ( j = 0; j < 3; j++ ) {
		float g = ( point[j] + CELL_ORIGIN ) / size[j];

		cell[j] = (unsigned)floor( g );
		frac[j] = g - cell[j];
	}

	for ( c = 0; c < 8; c++ ) {
		const byte	*slot = FindCorner( world, cell[0] + ( c & 1 ), cell[1] + ( ( c >> 1 ) & 1 ),
						cell[2] + ( c >> 2 ), point, leaf );
		float		w = 1;
		int			mask;

		if ( slot[4] != CORNER_VALID ) {
			continue;
		}
		for ( j = 0; j < 3; j++ ) {
			w *= ( c & ( 1 << j ) ) ? frac[j] : 1 - frac[j];
		}
		total += w;
		*skyVis += slot[5 + SUN_STEPS - 1] * w * 0.5f / ( SUN_STEPS * SUN_STEPS );
		mask = slot[10] | ( slot[11] << 8 );
		for ( i = 0; i < leaf->numLights; i++ ) {
			if ( mask & ( 1 << i ) ) {
				weights[i] += w;
			}
		}
	}

	// make up for the corners that are in walls
	if ( total > 0 && total < 0.98f ) {
		*skyVis /= total;
		for ( i = 0; i < leaf->numLights; i++ ) {
			mlLight_t light;

			if ( !weights[i] ) {
				continue;
			}
			ReadLight( world, leaf->lights[i], &light );
			if ( light.type == 1 ) {
				weights[i] += 1 - total;
			} else {
				weights[i] /= total;
			}
		}
	}
}

/*
================
the lights of a sample
================
*/
typedef struct {
	mlSource_t	source;
	float		importance;
} mlCandidate_t;

static float Luma( const vec3_t c ) {
	return c[0] * 0.299f + c[1] * 0.587f + c[2] * 0.114f;
}

static float Attenuation( const mlSource_t *s, float d ) {
	float den = s->constant + d * ( s->linear + d * s->quadratic );

	return den > 0 ? 1 / den : 1;
}

static void AddCandidate( mlCandidate_t *list, int *num, const mlSource_t *source, float importance ) {
	if ( importance < 0.02f ) {
		return;
	}
	list[*num].source = *source;
	list[*num].importance = importance;
	( *num )++;
}

static void AddLight( mlCandidate_t *list, int *num, const mlWorld_t *world,
		const mlLight_t *light, float weight, const vec3_t point ) {
	mlSource_t	s;
	vec3_t		delta;

	memset( &s, 0, sizeof( s ) );
	s.constant = 1;

	if ( light->type == 1 ) {
		// the lump's sun colour is not used: worldspawn gives it
		VectorCopy( light->dir, s.vector );
		VectorScale( world->sun, weight, s.diffuse );
		AddCandidate( list, num, &s, Luma( world->sun ) * weight );
		return;
	}

	switch ( light->type ) {
	case 2:
		s.constant = 0;
		s.quadratic = 1;
		break;
	case 3:
		s.constant = 0;
		s.linear = light->a;
		break;
	case 4:
		s.constant = light->b;
		s.quadratic = light->a;
		break;
	case 5:
		s.constant = 0;
		s.quadratic = 1;
		s.cosCutoff = light->a;
		s.exponent = (int)light->b;
		break;
	case 7:
		s.constant = light->b;
		s.quadratic = light->a;
		s.cosCutoff = light->c;
		s.exponent = light->e;
		break;
	}
	s.type = light->type;
	VectorCopy( light->pos, s.vector );
	VectorCopy( light->dir, s.spotDir );
	VectorScale( light->color, 0.1f * weight, s.ambient );
	VectorScale( light->color, 0.8f * weight, s.diffuse );

	VectorSubtract( light->pos, point, delta );
	AddCandidate( list, num, &s, Luma( light->color ) * weight * Attenuation( &s, VectorLength( delta ) ) );
}

// a directional light straight up or down in the sky's colour
static void SkySource( mlSource_t *s, const mlWorld_t *world, float z, float ambient, float diffuse ) {
	memset( s, 0, sizeof( *s ) );
	s->constant = 1;
	s->vector[2] = z;
	VectorScale( world->sky, ambient, s->ambient );
	VectorScale( world->sky, diffuse, s->diffuse );
}

void ML_Sample( mlWorld_t *world, const vec3_t point, mlSample_t *sample ) {
	mlCandidate_t	candidates[ML_MAX_LEAF_LIGHTS + 1];
	mlSource_t		sky, down;
	mlLeaf_t		leaf;
	float			weights[ML_MAX_LEAF_LIGHTS] = { 0 };
	float			skyVis = 0;
	qboolean		hasDown = qfalse;
	int				num = 0, max = ML_MAX_LIGHTS;
	int				i;

	memset( sample, 0, sizeof( *sample ) );
	VectorCopy( world->ambient, sample->ambient );
	ReadLeaf( world, PointLeaf( world, point ), &leaf );

	if ( leaf.cluster < 0 ) {
		// in a wall: the sun and the whole sky
		skyVis = 1;
		leaf.numLights = 0;
		for ( i = 0; i < world->numLights; i++ ) {
			mlLight_t light;

			ReadLight( world, i, &light );
			if ( light.type == 1 ) {
				AddLight( candidates, &num, world, &light, 1, point );
				break;
			}
		}
	} else if ( leaf.numLights || leaf.seesSky ) {
		Visibility( world, point, &leaf, weights, &skyVis );
		if ( leaf.seesSky ) {
			skyVis = MAX( skyVis, 0.25f );
		}
		for ( i = 0; i < leaf.numLights; i++ ) {
			mlLight_t light;

			if ( weights[i] <= 0 ) {
				continue;
			}
			ReadLight( world, leaf.lights[i], &light );
			AddLight( candidates, &num, world, &light, weights[i], point );
		}
	}

	if ( skyVis > 0 ) {
		if ( leaf.numLights <= ML_MAX_LIGHTS ) {
			// from above and, taken away again, from below: sky * ( 0.75 + 0.25 N.z )
			SkySource( &sky, world, 1, 0.75f * skyVis, 0.25f * skyVis );
			SkySource( &down, world, -1, 0, -0.25f * skyVis );
			hasDown = qtrue;
			max--;
		} else {
			SkySource( &sky, world, 1, 0.5f * skyVis, 0.5f * skyVis );
		}
		AddCandidate( candidates, &num, &sky, Luma( world->sky ) * skyVis );
	}

	// keep the most important
	while ( sample->numSources < max && num ) {
		int best = 0;

		for ( i = 1; i < num; i++ ) {
			if ( candidates[i].importance > candidates[best].importance ) {
				best = i;
			}
		}
		sample->sources[sample->numSources++] = candidates[best].source;
		candidates[best] = candidates[--num];
	}
	if ( hasDown ) {
		sample->sources[sample->numSources++] = down;
	}
}

void ML_VertexColor( const vec3_t rgb, float identityLight, unsigned short color[4] ) {
	int i;

	for ( i = 0; i < 3; i++ ) {
		color[i] = (unsigned short)( rgb[i] * identityLight * 65535 );
	}
	color[3] = 65535;
}

void ML_Shade( const mlSample_t *sample, const vec3_t xyz, const vec3_t normal, vec3_t rgb ) {
	int i, j;

	VectorCopy( sample->ambient, rgb );
	for ( i = 0; i < sample->numSources; i++ ) {
		const mlSource_t	*s = &sample->sources[i];
		vec3_t				toLight;
		float				scale = 1, dot;

		if ( s->type == 0 ) {
			VectorCopy( s->vector, toLight );
		} else {
			float d;

			VectorSubtract( s->vector, xyz, toLight );
			d = VectorNormalize( toLight );
			scale = Attenuation( s, d );
			if ( s->type == 5 || s->type == 7 ) {
				float cone = DotProduct( s->spotDir, toLight );

				if ( cone < s->cosCutoff ) {
					continue;
				}
				if ( s->exponent ) {
					scale *= pow( cone, s->exponent );
				}
			}
		}
		dot = DotProduct( normal, toLight );
		dot = MAX( dot, 0 );
		for ( j = 0; j < 3; j++ ) {
			rgb[j] += scale * ( s->ambient[j] + s->diffuse[j] * dot );
		}
	}
	for ( j = 0; j < 3; j++ ) {
		rgb[j] = Com_Clamp( 0, 1, rgb[j] );
	}
}
