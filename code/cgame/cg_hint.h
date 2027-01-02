#pragma once
#include "../qcommon/q_shared.h"

// the icon's rectangle and the words' left end and baseline, in 640x480
void CG_HintLayout( qboolean wide, float textWidth, float textHeight, float icon[4],
	float text[2] );
// how much of a hint last wanted at "seen" is left at "now"
float CG_HintAlpha( int now, int seen );
