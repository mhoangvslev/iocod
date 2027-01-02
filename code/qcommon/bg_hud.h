// A script's HUD elements, where client and server share them.  Include
// q_shared.h first.
#ifndef BG_HUD_H
#define BG_HUD_H

// a width or height elapsed msec into a scaleOverTime of msec from from to to
static ID_INLINE int BG_HudScale( int from, int to, int elapsed, int msec ) {
	if ( elapsed >= msec || msec <= 0 ) {
		return to;
	}
	return from + (int)( (float)( to - from ) * ( elapsed > 0 ? elapsed : 0 ) / msec );
}

#endif
