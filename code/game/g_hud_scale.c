#include "../qcommon/q_shared.h"
#include "g_hud_scale.h"

#define HUD_SCALE_EVERY		100		// ms between sizes sent: each is a reliable command

void G_HudScaleStart( hudScale_t *scale, int now, float seconds, int width, int height,
		int toWidth, int toHeight ) {
	scale->start = scale->sent = now;
	// at least 1, which the first step takes to the end
	scale->msec = seconds > 0.001f ? (int)( seconds * 1000.0f ) : 1;
	if ( seconds <= 0.001f ) {
		scale->start = now - 1;
	}
	scale->fromWidth = width;
	scale->fromHeight = height;
	scale->toWidth = toWidth;
	scale->toHeight = toHeight;
}

qboolean G_HudScaleStep( hudScale_t *scale, int now, int *width, int *height ) {
	float	frac;

	if ( !scale->msec ) {
		return qfalse;
	}
	frac = (float)( now - scale->start ) / scale->msec;
	if ( frac < 1.0f && now - scale->sent < HUD_SCALE_EVERY ) {
		return qfalse;
	}
	if ( frac >= 1.0f ) {
		frac = 1.0f;
		scale->msec = 0;
	}
	scale->sent = now;
	*width = (int)( scale->fromWidth + ( scale->toWidth - scale->fromWidth ) * frac + 0.5f );
	*height = (int)( scale->fromHeight + ( scale->toHeight - scale->fromHeight ) * frac + 0.5f );
	return qtrue;
}
