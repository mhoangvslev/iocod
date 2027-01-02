// A machine gun fixed to the map (misc_mg42), as the stock game module has it.
// Include q_shared.h and bg_public.h first.
#ifndef BG_TURRET_H
#define BG_TURRET_H

#define TURRET_USE_RANGE	128.0f	// from the eye to the gun's tag_aim
#define TURRET_USE_DOT		0.76f

typedef enum {
	TURRET_STAND,
	TURRET_CROUCH,
	TURRET_PRONE
} turretStance_t;

// degrees either side of the way the gun was placed
typedef struct {
	float	left, right, top, bottom;
} turretArcs_t;

typedef struct {
	int			cooldown;	// msec until the next shot
	float		heat;		// 0 cold, 1 overheated
	qboolean	overheated;	// until it has cooled to half
} turretHeat_t;

#define TURRET_SHOT			1
#define TURRET_OVERHEATED	2	// it has just overheated

// getting on and off, as the player state carries it to the client
void		BG_TurretMount( playerState_t *ps, int entityNum, turretStance_t stance,
				float baseYaw, const turretArcs_t *arcs );
void		BG_TurretDismount( playerState_t *ps );
int			BG_TurretEntity( const playerState_t *ps );	// 0: on none
// a player on foot looks at a gun they could man (0: at none), for the hint
void		BG_TurretHint( playerState_t *ps, int entityNum, int kind );
int			BG_TurretHinted( const playerState_t *ps );
int			BG_TurretHintKind( const playerState_t *ps );	// vehicleKind_t
// the seat of one who is in a vehicle (bg_vehicle_seat.h); 0: on a gun on foot
void		BG_TurretSetSeat( playerState_t *ps, int seat );
int			BG_TurretSeat( const playerState_t *ps );
// whether their own weapon is theirs to use: on foot, or a jeep's passenger
qboolean	BG_TurretHandsFree( const playerState_t *ps );
turretStance_t	BG_TurretStance( const playerState_t *ps );
// the view's limits while on it, as a centre and a half width for each axis
void		BG_TurretViewLimits( const playerState_t *ps, float *yawCentre, float *yawCap,
				float *pitchCentre, float *pitchCap );

// the gun's pitch and yaw, relative to how it was placed, for a view
void		BG_TurretAim( const vec3_t view, float baseYaw, const turretArcs_t *arcs, vec3_t out );

// whether a player may get on: close, facing it, on the ground, behind it
qboolean	BG_TurretCanUse( const vec3_t eye, const vec3_t forward, const vec3_t feet,
				qboolean onGround, const vec3_t gun, const vec3_t aimPoint, float baseYaw,
				const turretArcs_t *arcs );

// one server frame of msec with the trigger held or not; TURRET_* bits
int			BG_TurretStep( turretHeat_t *turret, int fireMsec, float fireHeat,
				float cooldownRate, qboolean held, int msec );

// the gun's health: the map's, or 100
int			BG_TurretHealth( int mapHealth );

#endif
