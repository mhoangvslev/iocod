// The compass dial's spring, see cg_compass.c
typedef struct {
	float	angle;
	float	velocity;	// degrees per second
	int		time;		// when the dial was last moved, ms
} cgCompass_t;

float CG_CompassSpring( cgCompass_t *compass, float target, int time );
