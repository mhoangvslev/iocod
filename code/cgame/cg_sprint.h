// What a sprinting player sees and hears. See docs/movement.md.
#ifndef CG_SPRINT_H
#define CG_SPRINT_H

#include "../qcommon/q_shared.h"

// the figures of the HUD's stance item
typedef enum {
	CG_STANCE_STAND,
	CG_STANCE_CROUCH,
	CG_STANCE_PRONE,
	CG_STANCE_SPRINT,
	CG_NUM_STANCES
} cgStance_t;

cgStance_t CG_Stance( int pmFlags );

// The shader of a figure, or of the white one the stamina gauge cuts from
const char *CG_StanceShader( cgStance_t stance, qboolean fatigue );

// A game without the sprint figure keeps the standing one while sprinting
void CG_StanceFallback( int figures[CG_NUM_STANCES] );

// Cuts the fatigue figure down to what is left of the sprint, from the bottom up:
// moves y, shortens h and gives the top texture coordinate
void CG_FatigueGauge( float sprintFatigue, float *y, float *h, float *t1 );

typedef struct {
	qboolean	winded;
	int			nextBreath;
} cgBreath_t;

// qtrue when a heavy breath is due
qboolean CG_BreathDue( cgBreath_t *breath, int pmFlags, float sprintFatigue, int time );

#endif
