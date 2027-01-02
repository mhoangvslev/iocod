#include "cg_fxsound.h"

void FX_ClearSounds( fxSounds_t *sounds ) {
	memset( sounds, 0, sizeof( *sounds ) );
}

void FX_QueueSound( fxSounds_t *sounds, const efxEffect_t *effect, const efxPrim_t *prim,
	const vec3_t origin, int time, float (*rnd)( void ) ) {
	const efxList_t	*list = &prim->lists[EFXL_SOUNDS];
	fxSound_t		*sound;
	int				i, item;

	if ( !list->count ) {
		return;
	}
	for ( i = 0; i < MAX_FX_SOUNDS && sounds->list[i].alias[0]; i++ ) {
	}
	if ( i == MAX_FX_SOUNDS ) {
		return;
	}
	sound = &sounds->list[i];
	item = (int)( rnd() * list->count );
	if ( item >= list->count ) {
		item = list->count - 1;
	}
	Q_strncpyz( sound->alias, effect->items[list->first + item], sizeof( sound->alias ) );
	VectorCopy( origin, sound->origin );
	sound->time = time + ( prim->delay.set ?
		(int)( prim->delay.min + ( prim->delay.max - prim->delay.min ) * rnd() ) : 0 );
}

qboolean FX_NextSound( fxSounds_t *sounds, int time, fxSound_t *out ) {
	int		i;

	for ( i = 0; i < MAX_FX_SOUNDS; i++ ) {
		fxSound_t	*sound = &sounds->list[i];

		if ( sound->alias[0] && sound->time <= time ) {
			*out = *sound;
			sound->alias[0] = 0;
			return qtrue;
		}
	}
	return qfalse;
}
