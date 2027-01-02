// The stance figure, stamina gauge and breathing of United Offensive's sprint

#include "cg_sprint.h"
#include "../game/bg_public.h"

#define BREATH_INTERVAL		1700
#define WINDED_FATIGUE		0.5f	// winded once more than half is spent

cgStance_t CG_Stance( int pmFlags ) {
	if ( pmFlags & PMF_SPRINTING ) {
		return CG_STANCE_SPRINT;
	}
	if ( pmFlags & PMF_PRONE ) {
		return CG_STANCE_PRONE;
	}
	return ( pmFlags & PMF_DUCKED ) ? CG_STANCE_CROUCH : CG_STANCE_STAND;
}

const char *CG_StanceShader( cgStance_t stance, qboolean fatigue ) {
	static const char *names[CG_NUM_STANCES] = { "Stand", "Crouch", "Prone", "Sprint" };

	return va( "hud%s%s", fatigue ? "Fatigue" : "Stance", names[stance] );
}

void CG_StanceFallback( int figures[CG_NUM_STANCES] ) {
	if ( !figures[CG_STANCE_SPRINT] ) {
		figures[CG_STANCE_SPRINT] = figures[CG_STANCE_STAND];
	}
}

void CG_FatigueGauge( float sprintFatigue, float *y, float *h, float *t1 ) {
	float left = 1.0f - Com_Clamp( 0.0f, 1.0f, sprintFatigue );

	*y += *h * ( 1.0f - left );
	*h *= left;
	*t1 = 1.0f - left;
}

qboolean CG_BreathDue( cgBreath_t *breath, int pmFlags, float sprintFatigue, int time ) {
	if ( sprintFatigue <= 0.0f ) {
		breath->winded = qfalse;
	} else if ( ( pmFlags & PMF_SPRINTING ) && sprintFatigue > WINDED_FATIGUE ) {
		breath->winded = qtrue;
	}
	// a clock that started again leaves the next breath far in the future
	if ( breath->nextBreath > time + BREATH_INTERVAL ) {
		breath->nextBreath = time;
	}
	if ( !breath->winded || time < breath->nextBreath ) {
		return qfalse;
	}
	breath->nextBreath = time + BREATH_INTERVAL;
	return qtrue;
}
