// The prompt for what USE would do, laid out as the stock game does
#include "cg_hint.h"

#define HINT_FADE	100		// cg_hintFadeTime's default

void CG_HintLayout( qboolean wide, float textWidth, float textHeight, float icon[4],
		float text[2] ) {
	icon[2] = wide ? 80 : 40;
	icon[3] = 40;
	icon[0] = 320 - icon[2] * 0.5f;
	icon[1] = 325;
	text[0] = 320 - textWidth * 0.5f;
	text[1] = icon[1] - textHeight;
}

float CG_HintAlpha( int now, int seen ) {
	int	gone = now - seen;

	// 0: never wanted
	if ( !seen || gone >= HINT_FADE ) {
		return 0.0f;
	}
	return gone <= 0 ? 1.0f : 1.0f - (float)gone / HINT_FADE;
}
