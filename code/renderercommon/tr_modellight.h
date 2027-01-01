// Call of Duty model lighting: what the stock game lights an xmodel with at a point of a
// version 59 map. There is no light grid; see docs/rendering.md.
#ifndef TR_MODELLIGHT_H
#define TR_MODELLIGHT_H

#include "../qcommon/q_shared.h"

#define ML_MAX_LIGHTS		8
#define ML_MAX_LEAF_LIGHTS	15
#define ML_LIGHT_BYTES		72

// the map's cache of what is visible from the corners of a 32 x 32 x 64 grid (lump 32)
#define ML_BUCKETS			8192
#define ML_BUCKET_SLOTS		32
#define ML_SLOT_BYTES		12
#define ML_CACHE_BYTES		( ML_BUCKETS * ML_BUCKET_SLOTS * ML_SLOT_BYTES )

typedef struct {
	int			type;		// 1 sun, 2-4 point, 5 and 7 spot
	vec3_t		color, pos, dir;
	float		a, b, c;
	int			e;
} mlLight_t;

typedef struct {
	qboolean	startsolid;
	float		fraction;
	qboolean	sky;		// hit a sky surface
} mlTrace_t;

typedef void (*mlTraceFunc_t)( mlTrace_t *result, const vec3_t start, const vec3_t end );

// The BSP lumps as they are in the file. They are kept by pointer, and the cache is
// written to when a corner is not in it yet.
typedef struct {
	const byte		*planes;		// float normal[3], dist
	int				numPlanes;
	const byte		*nodes;			// int[9]: plane, front, back, ...
	int				numNodes;
	const byte		*leafs;			// int[9]: cluster, ..., [7] first light, [8] count
	int				numLeafs;
	const byte		*lightIndices;	// short; -1 first: the leaf sees sky
	int				numLightIndices;
	const byte		*lights;
	int				numLights;
	byte			*cache;			// ML_CACHE_BYTES
	mlTraceFunc_t	trace;

	// from the worldspawn keys
	vec3_t			ambient, sun, sky;
} mlWorld_t;

typedef struct {
	float		ambientKey, diffuseFraction, sunlight;
	vec3_t		color, sunColor, skyColor;
	qboolean	hasSkyColor;
} mlKeys_t;

typedef struct {
	int			type;			// 0 directional, else as mlLight_t
	vec3_t		vector;			// direction towards the light, or its position
	vec3_t		spotDir;
	vec3_t		ambient, diffuse;
	float		constant, linear, quadratic;
	float		cosCutoff, exponent;
} mlSource_t;

typedef struct {
	vec3_t		ambient;
	int			numSources;
	mlSource_t	sources[ML_MAX_LIGHTS + 1];
} mlSample_t;

void ML_DefaultKeys( mlKeys_t *keys );
void ML_ParseKey( mlKeys_t *keys, const char *key, const char *value );
void ML_SetColors( mlWorld_t *world, const mlKeys_t *keys );

// the lights on a model sampled at a point
void ML_Sample( mlWorld_t *world, const vec3_t point, mlSample_t *sample );

// the colour a texture is multiplied by, for a vertex of the sampled model
void ML_Shade( const mlSample_t *sample, const vec3_t xyz, const vec3_t normal, vec3_t rgb );

// that colour as the renderer's 16 bit vertex colour. identityLight is the renderer's
// overbright factor: colours are scaled down by it here and back up on the screen
void ML_VertexColor( const vec3_t rgb, float identityLight, unsigned short color[4] );

#endif
