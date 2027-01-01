// mp/playeranim.script: which animation a player's body plays.  The script names
// an animation for each way of moving and for a few events, with conditions on
// the weapon and stance; the first matching block wins.
#ifndef BG_PLAYERANIM_H
#define BG_PLAYERANIM_H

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
	PAL_NUM_MOVETYPES,

	PAL_JUMP = PAL_NUM_MOVETYPES,
	PAL_JUMPBK,
	PAL_LAND,
	PAL_DEATH,
	PAL_NUM_LISTS
} playerAnimList_t;

typedef enum {
	PAS_NOT,
	PAS_LEFT,
	PAS_RIGHT
} playerAnimStrafe_t;

// what the conditions are tested against
typedef struct {
	int			moveType;		// PAL_IDLE .. PAL_RUNCRBK
	int			strafe;			// PAS_*
	qboolean	ads;
	const char	*weapon;		// weapon file name, "" for none
	const char	*weaponClass;	// its weaponClass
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
} playerAnimTrack_t;

// the animations to pose a skeleton with
typedef struct {
	const char	*legs, *torso;
	int			legsStart, torsoStart;	// msec
	qboolean	legsLoop, torsoLoop;	// else held on the last frame
} playerAnimPose_t;

// follows a live player: movement on the ground, jumps and landings
void		BG_PlayerAnimTrack( const playerAnimScript_t *script, playerAnimTrack_t *track,
				const playerAnimInput_t *in, int time );

// what to pose a tracked player with; animTime gives an animation's length in msec
void		BG_PlayerAnimPose( const playerAnimScript_t *script, playerAnimTrack_t *track,
				int time, int (*animTime)( const char *name ), playerAnimPose_t *pose );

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
