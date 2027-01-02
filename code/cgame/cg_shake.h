// The view shaken by an effect's CameraShake, as the stock client does it
#ifndef CG_SHAKE_H
#define CG_SHAKE_H

#include "../qcommon/q_shared.h"

void		CG_ShakeClear( void );
// intensity, radius and life (msec) as the effect file gives them
void		CG_ShakeAdd( const vec3_t origin, float intensity, float radius, int life, int time );
// what to add to the view at time; false when nothing shakes it
qboolean	CG_ShakeView( const vec3_t view, int time, float (*rnd)( void ), vec3_t origin,
				vec3_t angles );

#endif
