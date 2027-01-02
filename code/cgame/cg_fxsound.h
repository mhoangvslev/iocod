// The sounds of effects' Sound primitives, waiting for their time. cg_fx.c plays them.
#include "../qcommon/bg_efx.h"

#define MAX_FX_SOUNDS	64

typedef struct {
	char		alias[EFX_NAME_LEN];	// empty: a free place
	vec3_t		origin;
	int			time;
} fxSound_t;

typedef struct {
	fxSound_t	list[MAX_FX_SOUNDS];
} fxSounds_t;

void FX_ClearSounds( fxSounds_t *sounds );

// Queues a Sound primitive of an effect played at origin at time. rnd gives 0 to 1.
void FX_QueueSound( fxSounds_t *sounds, const efxEffect_t *effect, const efxPrim_t *prim,
	const vec3_t origin, int time, float (*rnd)( void ) );

// Takes out one sound that is due at time into out. False if there is none.
qboolean FX_NextSound( fxSounds_t *sounds, int time, fxSound_t *out );
