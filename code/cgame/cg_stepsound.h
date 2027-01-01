// Footstep and landing sound aliases by surface type. See docs/sound.md.
#ifndef CG_STEPSOUND_H
#define CG_STEPSOUND_H

#include "../qcommon/q_shared.h"

// "<kind>_<surface>" for the surface type in a CoD surfaceFlags value,
// such as "step_run_snow". kind is "step_run" or "land".
void CG_StepAlias( char *out, int size, const char *kind, int surfaceFlags );

#endif
