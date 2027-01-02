// mp/playeranim.script: which animation a player's body plays.  The script names
// an animation for each way of moving and for a few events, with conditions on
// the weapon and stance; the first matching block wins.
#ifndef BG_PLAYERANIM_H
#define BG_PLAYERANIM_H

#include "../qcommon/xpose.h"

// the script's movement types, then the events read from it
typedef enum {
	PAL_IDLE,
	PAL_IDLECR,
	PAL_IDLEPRONE,
	PAL_WALK,
	PAL_WALKBK,
	PAL_WALKCR,
	PAL_WALKCRBK,
	PAL_WALKPRONE,
	PAL_WALKPRONEBK,
	PAL_RUN,
	PAL_RUNBK,
	PAL_RUNCR,
	PAL_RUNCRBK,
	PAL_CLIMBUP,
	PAL_CLIMBDOWN,
	PAL_NUM_MOVETYPES,

	PAL_JUMP = PAL_NUM_MOVETYPES,
	PAL_JUMPBK,
	PAL_LAND,
	PAL_DEATH,
	PAL_FIRE,
	PAL_MELEE,
	PAL_RELOAD,
	PAL_DROP,		// switching weapons; the script has nothing for raising the new one
	PAL_NUM_LISTS
} playerAnimList_t;

typedef enum {
	PAS_NOT,
	PAS_LEFT,
	PAS_RIGHT
} playerAnimStrafe_t;

// what the conditions are tested against
typedef struct {
	int			moveType;		// PAL_IDLE .. PAL_CLIMBDOWN
	int			strafe;			// PAS_*
	qboolean	ads;
	const char	*weapon;		// weapon file name, "" for none
	const char	*weaponClass;	// its weaponClass
	const char	*mounted;		// the script's name of a vehicle seat, NULL on foot
	const char	*vehicle;		// "jeep" or "tank", with mounted
} playerAnimState_t;

// an animation the block leaves out is NULL
typedef struct {
	const char	*legs;
	const char	*torso;
	int			duration;		// msec, 0 if the script gives none
} playerAnimChoice_t;

#define PA_MAX_BLOCKS		512
#define PA_MAX_CONDITIONS	1024
#define PA_MAX_VALUES		2048
#define PA_MAX_COMMANDS		768
#define PA_MAX_STRINGS		16384

typedef struct {
	short	type;
	short	firstValue;
	short	numValues;
} playerAnimCondition_t;

typedef struct {
	short	legs, torso;		// into strings, -1 for none
	short	duration;
} playerAnimCommand_t;

typedef struct {
	short	list;
	short	firstCondition;
	short	numConditions;
	short	firstCommand;
	short	numCommands;
} playerAnimBlock_t;

typedef struct {
	int						numBlocks, numConditions, numValues, numCommands, numChars;
	playerAnimBlock_t		blocks[PA_MAX_BLOCKS];
	playerAnimCondition_t	conditions[PA_MAX_CONDITIONS];
	short					values[PA_MAX_VALUES];
	playerAnimCommand_t		commands[PA_MAX_COMMANDS];
	char					strings[PA_MAX_STRINGS];
} playerAnimScript_t;

qboolean	BG_ParsePlayerAnimScript( playerAnimScript_t *script, const char *text );

// The first block of a list whose conditions all hold; variant picks among the
// animations it offers.  False if none matches or the block offers none.
qboolean	BG_PlayerAnimSelect( const playerAnimScript_t *script, int list,
				const playerAnimState_t *state, int variant, playerAnimChoice_t *out );

// movement type, strafing and ADS from the stance bits and the velocity along
// and to the right of the way the player faces
void		BG_PlayerAnimMovement( int eFlags, float forward, float right, playerAnimState_t *state );

// the state of one in a vehicle's seat (SEAT_*, bg_vehicle_seat.h)
void		BG_PlayerAnimSeat( int seat, qboolean tank, playerAnimState_t *state );

typedef xmTurn_t playerAnimBones_t;

// what a player does with their weapon; the server says when
typedef enum {
	PAA_NONE,
	PAA_FIRE,
	PAA_RELOAD_START,
	PAA_RELOAD_END,
	PAA_MELEE,
	PAA_SWITCH
} playerAnimAction_t;

// how long to hold an animation that is a single pose, msec
#define PA_POSE_TIME		500

// what a player is doing, from one snapshot to the next
typedef struct {
	int			eFlags;			// stance bits
	vec3_t		velocity;
	float		yaw;
	qboolean	onGround;
	const char	*weapon;
	const char	*weaponClass;
} playerAnimInput_t;

typedef struct {
	playerAnimState_t	state;		// the last movement on the ground
	int					seenTime;
	qboolean			inAir;
	int					airTime;
	int					event;		// PAL_JUMP or PAL_LAND, 0 for none
	int					eventTime;
	playerAnimChoice_t	eventChoice;
	// the weapon action under way, apart from the jump or landing
	int					action;		// PAA_*, PAA_NONE for none
	int					actionTime;
	int					meleeCount;
	playerAnimChoice_t	actionChoice;
	// where the looping animations have got to, which depends on the speed
	float				speed;		// units a second
	int					paceTime;
	double				legsClock, torsoClock;	// msec of animation played
	qboolean			climbing;	// on a ladder, where speed is the height's
	// the crossfade from one animation to the next
	int					stance;		// EF_CROUCHING and EF_PRONE
	int					blendStance;	// at the last crossfade
	int					stanceTime;	// when it last changed, 0 if never
	int					blendTime;	// of the last call
	// which way the legs and the chest face, which follow the view
	int					turnTime;
	float				legsYaw, torsoYaw, torsoPitch;
	qboolean			legsSwinging, torsoSwinging, pitchSwinging;
	struct {
		const char	*name, *from;
		int			at, fromAt;		// msec into the animation
		qboolean	loop, fromLoop;
		int			start, length;	// of the crossfade, msec
	} blend[2];						// legs, torso
} playerAnimTrack_t;

// the animations to pose a skeleton with
typedef struct {
	const char	*legs, *torso;
	int			legsStart, torsoStart;	// msec
	qboolean	legsLoop, torsoLoop;	// else held on the last frame
	// what each is crossfading from, where it had got to, and how far along
	const char	*fromLegs, *fromTorso;
	int			fromLegsTime, fromTorsoTime;	// msec into the animation
	qboolean	fromLegsLoop, fromTorsoLoop;
	float		legsBlend, torsoBlend;			// 1 when done
} playerAnimPose_t;

// follows a live player: movement on the ground, jumps and landings
void		BG_PlayerAnimTrack( const playerAnimScript_t *script, playerAnimTrack_t *track,
				const playerAnimInput_t *in, int time );

// the PAA_* an entity event stands for, PAA_NONE for any other
int			BG_PlayerAnimEventAction( int event );

// A weapon action of a tracked player, over whatever they were doing with it
// before.  Call after BG_PlayerAnimTrack for the same time.
void		BG_PlayerAnimAction( const playerAnimScript_t *script, playerAnimTrack_t *track,
				int action, int time );

// what to pose a tracked player with; animTime gives an animation's length in msec
void		BG_PlayerAnimPose( const playerAnimScript_t *script, playerAnimTrack_t *track,
				int time, int (*animTime)( const char *name ), playerAnimPose_t *pose );

// Plays the looping animations of a pose as fast as the player moves: moves
// their starts so that BG_PlayerAnimFrame gives the frame.  Call after
// BG_PlayerAnimPose; moveSpeed gives the speed an animation was made for.
void		BG_PlayerAnimPace( playerAnimTrack_t *track, playerAnimPose_t *pose, int time,
				float (*moveSpeed)( const char *name ) );

// Crossfades a pose from the animations last given, over the times retail
// takes.  Call after BG_PlayerAnimPace for the same time.
void		BG_PlayerAnimBlend( playerAnimTrack_t *track, playerAnimPose_t *pose, int time,
				float (*moveSpeed)( const char *name ) );

// the speed of an animation which travels distance in numFrames, 0 if it does not
float		BG_PlayerAnimSpeed( float distance, int numFrames, int frameRate );

// the playback rate for a player at speed, as retail's
float		BG_PlayerAnimRate( float speed, float animSpeed );

// Swings the legs, the chest and its pitch after the view, as retail does.
// Call after BG_PlayerAnimTrack for the same time.
void		BG_PlayerAnimTurn( playerAnimTrack_t *track, const playerAnimInput_t *in,
				float pitch, int time );

// how far each bone of the posed player turns from the legs' yaw to the aim
void		BG_PlayerAnimBones( const playerAnimTrack_t *track, int eFlags, float yaw,
				float pitch, float lean, playerAnimBones_t *bones );

// an animation's length in msec, 0 for a single pose
int			BG_PlayerAnimLength( int numFrames, int frameRate );

// the frame of an animation started at start, looping or held on the last one
float		BG_PlayerAnimFrame( int time, int start, qboolean loop, int numFrames, int frameRate );

// whether the track holds how the player moved just before dying at deathTime
qboolean	BG_PlayerAnimSawDeath( const playerAnimTrack_t *track, int deathTime );

// a death, from the movement before it and the server's death number (0..2)
qboolean	BG_PlayerAnimDeath( const playerAnimScript_t *script, const playerAnimState_t *state,
				int death, int clientNum, playerAnimChoice_t *out );

// the stance bits of entityState.eFlags for a player
int			BG_PlayerStanceFlags( int pmFlags, int buttons );

#endif
