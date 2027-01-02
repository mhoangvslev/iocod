// How the primitives of an effect are born and change. No drawing here: cg_fx.c does that.
// What the file leaves open has not been measured on retail, see docs/effects.md
#include "../qcommon/bg_efx.h"

typedef struct {
	float	start, end, parm;
	int		flags;
} fxCurve_t;

typedef struct {
	const efxPrim_t	*prim;
	int			born, life;		// ms
	int			moved;			// since when origin and velocity hold: born, or the last bounce
	vec3_t		origin, velocity, acceleration;
	vec3_t		rgbStart, rgbEnd;
	float		rgbParm;
	fxCurve_t	alpha, size, length;
	float		rotation, rotationDelta;
	vec3_t		angles, angleDelta;	// of a model, degrees and degrees a second
	int			item;			// which shader of the list, or which model of an emitter
} fxParticle_t;

typedef struct {
	vec3_t	origin, velocity, rgb;
	float	alpha, size, length, rotation;
	vec3_t	angles;
} fxState_t;

typedef float (*fxRandom_t)( void );	// 0 to 1

// How many particles one play of the primitive makes
int FX_SpawnCount( const efxPrim_t *prim, fxRandom_t rnd );

// A new particle of an effect played at origin; axis[0] is the direction of the effect
void FX_SpawnParticle( fxParticle_t *particle, const efxPrim_t *prim, const vec3_t origin,
	vec3_t axis[3], int time, fxRandom_t rnd );

// With evenDistribution, sets when the index'th of count particles of one play is born
void FX_SpreadDelay( fxParticle_t *particle, const efxPrim_t *prim, int time, int index, int count );

// Where and how it is at time. False before it is born and after it has died.
qboolean FX_Evaluate( const fxParticle_t *particle, int time, fxState_t *state );

// A particle with physics that hit a surface of the given normal at hit: it leaves with
// what the primitive's bounce keeps of its speed, and lies still once that is little
void FX_Bounce( fxParticle_t *particle, int time, const vec3_t hit, const vec3_t normal );

// The axes to draw a particle's model with: turned by its angles, scaled by its size
void FX_ModelAxis( const fxState_t *state, vec3_t axis[3] );

// The corners of a Tail's strip, from where the particle is back along its movement,
// turned to face an eye at vieworg
void FX_TailCorners( const fxState_t *state, const vec3_t vieworg, vec3_t corner[4] );

// The path of a child effect as named inside an effect file
void FX_EffectPath( const char *name, char *out, int outSize );

// The shader of a name in a shader list: the script of that name, as the stock effects have
// it, else the image of that name, "$b/" blended by its alpha or "$a/" added
int FX_RegisterShader( const char *name, int primFlags, int (*registerShader)( const char *name ) );

// Whether the primitive, played as part of the effect root, is a puff of a smoke
// grenade's cloud, which may be drawn as a volume instead of as sprites
qboolean FX_IsSmokeCloudPuff( const char *root, const efxPrim_t *prim );

// A light's colour as it goes to the renderer. Ray tracing takes the stock lighting's
// place and is given what it was tuned with, a quarter
void FX_LightColour( vec3_t rgb, qboolean rayTracing );

// Takes a state reckoned in the frame of a bone, effect direction x, to the world
void FX_Place( fxState_t *state, const vec3_t origin, vec3_t axis[3] );

typedef const efxEffect_t *(*fxLoad_t)( const char *path );	// NULL if there is none
typedef void (*fxSpawn_t)( const efxEffect_t *effect, const efxPrim_t *prim, int time );

// Where a bone of a model is in the world, the model standing at origin along axis
void FX_TagPlace( const vec3_t origin, vec3_t axis[3], const vec3_t tagOrigin, vec3_t tagAxis[3],
	vec3_t outOrigin, vec3_t outAxis[3] );

// Calls spawn for each primitive of the effect and of the effects it runs, at the time it
// starts. What load returns has to stay in place until the walk ends.
void FX_Walk( const char *path, int time, fxLoad_t load, fxSpawn_t spawn, fxRandom_t rnd );
