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
	vec3_t		origin, velocity, acceleration;
	vec3_t		rgbStart, rgbEnd;
	float		rgbParm;
	fxCurve_t	alpha, size, length;
	float		rotation, rotationDelta;
	int			item;			// which shader of the list
} fxParticle_t;

typedef struct {
	vec3_t	origin, velocity, rgb;
	float	alpha, size, length, rotation;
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

// The path of a child effect as named inside an effect file
void FX_EffectPath( const char *name, char *out, int outSize );

// The shader to register for a name of a shader list. A decal's is a shader script. Anything
// else is an image drawn over the scene, "$b/" blended by its alpha or "$a/" added
void FX_ShaderName( const char *name, efxType_t type, int primFlags, char *out, int outSize );
