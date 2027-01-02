// after q_shared.h

// A HUD element growing to a new size, as scaleOverTime() asks
typedef struct {
	int		start, msec;	// msec 0: not scaling
	int		fromWidth, fromHeight, toWidth, toHeight;
	int		sent;			// when a size was last handed out
} hudScale_t;

void G_HudScaleStart( hudScale_t *scale, int now, float seconds, int width, int height,
	int toWidth, int toHeight );
// True when there is a size to send: width and height are then set
qboolean G_HudScaleStep( hudScale_t *scale, int now, int *width, int *height );
