/*
===========================================================================
bg_weapon_cod1.h  --  CoD1 weapon definition types

Parsed from weapons/sp/<name> or weapons/mp/<name>  (WEAPONFILE format).
Format: WEAPONFILE\key\value\key\value...  (backslash-delimited)
===========================================================================
*/
#pragma once

/* Animation slot names -- all reference xanim/<animName> files */
typedef struct {
	char idleAnim[MAX_QPATH];
	char emptyIdleAnim[MAX_QPATH];
	char fireAnim[MAX_QPATH];
	char lastShotAnim[MAX_QPATH];
	char rechamberAnim[MAX_QPATH];
	char holdFireAnim[MAX_QPATH];	/* a grenade's pin pull */
	char meleeAnim[MAX_QPATH];
	char reloadAnim[MAX_QPATH];
	char reloadEmptyAnim[MAX_QPATH];
	char reloadStartAnim[MAX_QPATH];
	char reloadEndAnim[MAX_QPATH];
	char raiseAnim[MAX_QPATH];        /* pullout */
	char dropAnim[MAX_QPATH];         /* putaway */
	char altRaiseAnim[MAX_QPATH];
	char altDropAnim[MAX_QPATH];
	char adsFireAnim[MAX_QPATH];
	char adsLastShotAnim[MAX_QPATH];
	char adsRechamberAnim[MAX_QPATH];
	char adsUpAnim[MAX_QPATH];
	char adsDownAnim[MAX_QPATH];
	char lmgDeployAnim[MAX_QPATH];	/* a machine gun being set down */
	char lmgDeployedAnim[MAX_QPATH];
	char lmgBreakdownAnim[MAX_QPATH];	/* and picked up again */
} weaponAnims_t;

typedef struct {
	/* Identity */
	char  displayName[64];
	char  weaponType[32];    /* bullet, grenade, rocket, ... */
	char  weaponClass[32];   /* rifle, pistol, smg, mg, shotgun, ... */
	char  weaponSlot[16];    /* primary, secondary, grenade, ... */
	char  playerAnimTypeName[64]; /* maps via mp/playeranimtypes.txt */
	int   playerAnimType;    /* resolved anim type index, -1 if unknown */
	char  radiantName[64];   /* editor name, also used as weapon ID */

	/* Models */
	char  gunModel[MAX_QPATH];    /* viewmodel xmodel (without "xmodel/") */
	char  handModel[MAX_QPATH];   /* hands xmodel (without "xmodel/") */
	char  worldModel[MAX_QPATH];  /* world/pickup xmodel (full path, e.g. "xmodel/weapon_colt45") */
	char  ammoType[16];           /* rifle, smg, pistol, lmg...: sizes the impact sound */
	int   rifleBullet;            /* goes for the dangerous part of a player, not the nearest */

	/* Viewmodel positioning - stance-specific offsets (F/R/U = Forward/Right/Up) */
	/* Standing position offsets */
	float  standMoveF, standMoveR, standMoveU;      /* position */
	float  standRotP, standRotY, standRotR;         /* rotation (pitch/yaw/roll) */

	/* Crouched position offsets */
	float  duckedOfsF, duckedOfsR, duckedOfsU;      /* base position offset */
	float  duckedMoveF, duckedMoveR, duckedMoveU;   /* movement offset */
	float  duckedRotP, duckedRotY, duckedRotR;      /* rotation */

	/* Prone position offsets */
	float  proneOfsF, proneOfsR, proneOfsU;         /* base position offset */
	float  proneMoveF, proneMoveR, proneMoveU;      /* movement offset */
	float  proneRotP, proneRotY, proneRotR;         /* rotation */
	float  sprintMoveF, sprintMoveR, sprintMoveU;
	float  sprintRotP, sprintRotY, sprintRotR;
	float  sprintMoveMinSpeed;

	/* Movement interpolation */
	float  posMoveRate;              /* position transition speed */
	float  posRotRate;               /* rotation transition speed */
	float  posProneMoveRate;         /* prone position speed */
	float  posProneRotRate;          /* prone rotation speed */
	float  standMoveMinSpeed;        /* min speed for stand movement */
	float  duckedMoveMinSpeed;       /* min speed for ducked movement */
	float  proneMoveMinSpeed;        /* min speed for prone movement */
	float  standRotMinSpeed;         /* min speed for stand rotation */
	float  duckedRotMinSpeed;        /* min speed for ducked rotation */
	float  proneRotMinSpeed;         /* min speed for prone rotation */

	/* Weapon bob/sway */
	float  swayMaxAngle;             /* max sway angle */
	float  swayLerpSpeed;            /* sway interpolation speed */
	float  swayPitchScale;           /* pitch sway multiplier */
	float  swayYawScale;             /* yaw sway multiplier */
	float  swayHorizScale;           /* horizontal sway multiplier */
	float  swayVertScale;            /* vertical sway multiplier */
	float  adsSwayMaxAngle;          /* ADS max sway angle */
	float  adsSwayLerpSpeed;         /* ADS sway speed */
	float  adsSwayPitchScale;        /* ADS pitch scale */
	float  adsSwayYawScale;          /* ADS yaw scale */
	float  adsSwayHorizScale;        /* ADS horizontal scale */
	float  adsSwayVertScale;         /* ADS vertical scale */
	float  idleCrouchFactor;         /* crouch idle multiplier */
	float  idleProneFactor;          /* prone idle multiplier */

	/* Animations */
	weaponAnims_t anims;

	/* Gameplay stats */
	int   damage;
	int   minDamagePercent;		/* falloff, see BG_WeaponDamageAt */
	float damageInnerRadius;
	float damageOuterRadius;
	float projectileSpeed;		/* grenades and rockets, see BG_WeaponMissile */
	float projectileSpeedUp;
	float fuseTime;				/* seconds */
	float explosionRadius;
	int   explosionInnerDamage;
	int   explosionOuterDamage;
	int   meleeDamage;
	int   semiAuto;           /* one shot for each pull of the trigger */
	float fireTime;           /* seconds between shots */
	float rechamberTime;
	float rechamberBoltTime;	/* into the bolt, when the case leaves */
	float holdFireTime;
	int   cookOffHold;	/* the fuse runs only once cooking has started */
	int   boltAction;
	int   rechamberWhileAds;
	float meleeTime;
	float reloadTime;
	float reloadEmptyTime;
	float adsReloadTransTime; /* the sights come back this long before it ends */
	float reloadAddTime;      /* time when ammo is added during reload */
	float reloadStartTime;
	float reloadStartAddTime;
	float reloadEndTime;
	float raiseTime;
	float dropTime;
	float altRaiseTime;
	float altDropTime;
	float fireDelay;
	float meleeDelay;
	float adsTransInTime;
	float adsTransOutTime;

	/* ADS (Aim Down Sights) */
	float adsZoomFov;
	float adsZoomInFrac;
	float adsZoomOutFrac;
	float adsBobFactor;
	float adsCrosshairInFrac;	// share of the way up over which the hip reticle goes
	float adsCrosshairOutFrac;
	float adsAimPitch;			// how far it moves down the screen meanwhile, degrees
	float adsViewBobMult;
	float adsSpread;
	float adsSpreadDucked;
	float adsSpreadProne;
	float adsIdleAmount;
	char  adsOverlayShader[MAX_QPATH];
	char  adsOverlayReticle[32];

	/* Hip fire */
	float hipSpreadStandMin;
	float hipSpreadDuckedMin;
	float hipSpreadProneMin;
	float hipSpreadMax;
	float hipSpreadDecayRate;	// of the whole min..max range, a second
	float hipSpreadFireAdd;
	float hipSpreadTurnAdd;
	float hipSpreadMoveAdd;
	float hipSpreadDuckedDecay;	// multiply the decay rate
	float hipSpreadProneDecay;
	float hipIdleAmount;
	float moveSpeedScale;

	/* Hip fire reticle, sizes in 640x480 units */
	char  reticleCenter[MAX_QPATH];
	char  reticleSide[MAX_QPATH];
	float reticleCenterSize;
	float reticleSideSize;
	float reticleMinOfs;

	/* Recoil: degrees and degrees a second (bg_kick_cod1.c) */
	float hipViewKickPitchMin;
	float hipViewKickPitchMax;
	float hipViewKickYawMin;
	float hipViewKickYawMax;
	float hipViewKickCenterSpeed;
	float hipGunKickPitchMin;
	float hipGunKickPitchMax;
	float hipGunKickYawMin;
	float hipGunKickYawMax;
	float hipGunKickAccel;
	float hipGunKickSpeedMax;
	float hipGunKickSpeedDecay;
	float hipGunKickStaticDecay;
	float adsViewKickPitchMin;
	float adsViewKickPitchMax;
	float adsViewKickYawMin;
	float adsViewKickYawMax;
	float adsViewKickCenterSpeed;
	float adsGunKickPitchMin;
	float adsGunKickPitchMax;
	float adsGunKickYawMin;
	float adsGunKickYawMax;
	float adsGunKickAccel;
	float adsGunKickSpeedMax;
	float adsGunKickSpeedDecay;
	float adsGunKickStaticDecay;
	float gunMaxPitch;
	float gunMaxYaw;
	int   aimDownSight;

	int   segmentedReload;    /* rounds go in one group at a time (bg_reload_cod1.c) */
	int   reloadAmmoAdd;      /* rounds in a group, 0: a whole magazine */
	int   reloadStartAdd;     /* rounds that go in while getting ready */
	int   clipOnly;           /* no spare magazines: thrown away when used up */
	char  sharedAmmoCapName[MAX_QPATH];	/* weapons that count against one limit */
	int   sharedAmmoCap;
	int   noPartialReload;    /* only with room for a whole group */

	/* Ammo */
	int   maxAmmo;
	int   startAmmo;
	int   clipSize;
	int   dropAmmoMin;
	int   dropAmmoMax;
	char  ammoName[32];
	char  clipName[32];

	/* HUD */
	char  hudIcon[MAX_QPATH];
	char  ammoIcon[MAX_QPATH];
	char  killIcon[MAX_QPATH];
	int   wideKillIcon;
	int   wideListIcon;	/* hudIcon is drawn twice as wide */
	char  modeIcon[MAX_QPATH];
	char  modeName[64];
	char  altWeapon[64];	/* the other fire mode, in the same slot */
	char  altSwitchSound[64];

	/* Effects */
	char  viewFlashEffect[MAX_QPATH];
	char  worldFlashEffect[MAX_QPATH];
	char  shellEjectEffect[MAX_QPATH];
    /* Sound aliases */
    char  fireSound[MAX_QPATH];
	char  projectileSoundBlend1[MAX_QPATH];	/* a shell in flight */
    char  lastShotSound[MAX_QPATH];
    char  rechamberSound[MAX_QPATH];
    char  reloadSound[MAX_QPATH];
    char  reloadEmptySound[MAX_QPATH];
    char  reloadStartSound[64];	/* a round-by-round reload opening */
    char  reloadEndSound[64];	/* and closing */
    char  raiseSound[MAX_QPATH];
    char  putawaySound[MAX_QPATH];
    char  pickupSound[MAX_QPATH];
    char  pullbackSound[MAX_QPATH];
    char  ammoPickupSound[MAX_QPATH];
	char  projExplosionEffect[MAX_QPATH];
	char  projExplosionType[16];
	char  projExplosionSound[64];
    int   cloth;                    /* 1: bounces as cloth (satchel_bounce) */
	char  projectileModel[MAX_QPATH];
    char  loopFireSound[MAX_QPATH];   /* while a machine gun fires */
    char  stopFireSound[MAX_QPATH];   /* when it stops */
    /* A machine gun fixed to the map (bg_turret.c) */
    char  stance[16];           /* stand, duck or prone */
    float leftArc, rightArc, topArc, bottomArc;
    float fireHeat;             /* a shot's share of overheating */
    float cooldownRate;         /* lost every 50 ms */
    char  useHintString[64];
    char  deploySound[MAX_QPATH];
    char  breakdownSound[MAX_QPATH];
} weaponDef_t;

/*
 * Parse a CoD1 weapon definition file.
 * name: weapon name without directory (e.g. "colt_mp", "30cal")
 *       The function tries weapons/sp/<name> then weapons/mp/<name>.
 * out:  filled on success.
 * Returns qtrue on success, qfalse if the file was not found / invalid.
 */
qboolean BG_ParseWeaponDef( const char *name, weaponDef_t *out );
float BG_WeaponMoveOfsScale( float adsFrac );
typedef struct {
	vec3_t	velocity;
	int		fuseMsec;
	float	radius;		/* of the blast; damage runs from inner to outer */
	int		inner, outer;
} missile_t;

void BG_WeaponMissile( const weaponDef_t *def, const vec3_t forward,
	const vec3_t ownerVelocity, missile_t *missile );
qboolean BG_WeaponHoldsShotPose( const weaponDef_t *def, int clipAmmo );
qboolean BG_GrenadeBounce( const vec3_t velocity, const vec3_t normal, vec3_t out );
// how far the hip reticle has gone, 0 to 1, as the sights move
float BG_ReticleAdsFrac( const weaponDef_t *def, float adsFrac, qboolean raising );
// the stock mouse scale on the sights: the zoomed field of view over cg_fov
static ID_INLINE float BG_AdsSensitivity( float adsFov, float baseFov ) {
	return adsFov > 1.0f && baseFov > 1.0f ? adsFov / baseFov : 1.0f;
}
int BG_WeaponAltMsec( const weaponDef_t *old, const weaponDef_t *def );
qboolean BG_WeaponCanSwitchMode( const weaponDef_t *def, int weaponTime, int meleeTime );
void BG_PlacedWeaponName( const char *classname, char *out, int size );
qboolean BG_DryFireStep( int *timer, int msec, qboolean held, int clipAmmo, int reserveAmmo );
int BG_PickClip( qboolean aimed, int hip, int ads );
float BG_WeaponAnimFrame( float elapsed, float seconds, int numFrames, int fps );
void BG_WeaponRaised( const weaponDef_t *def, int *weaponTime,
	qboolean triggerHeld );
/* The weapon_t that cgame knows a grenade or rocket by, WP_NONE for others */
// The shader between the names of a kill message, as retail picks it: one for
// the means of death where that says more than the weapon, else the weapon's.
// def may be NULL. wide is set for an icon twice as wide as high.
const char *BG_KillIcon( const weaponDef_t *def, const char *mod, qboolean *wide );
int BG_MissileWeapon( const char *weaponType );
float BG_WeaponSpeedScale( const weaponDef_t *def, qboolean sprinting );
int BG_WeaponDamageAt( const weaponDef_t *def, float dist );

typedef struct {
	int			time;		/* msec the weapon is still busy */
	int			delay;		/* msec until the blow lands */
	qboolean	held;		/* the button, last step */
} melee_t;

#define MELEE_EV_START	1
#define MELEE_EV_HIT	2

int BG_MeleeStep( const weaponDef_t *def, melee_t *melee, int msec, qboolean button );

/* What other players are told of one command's weapon handling */
typedef enum {
	WEAPON_ACT_NONE,
	WEAPON_ACT_FIRE,
	WEAPON_ACT_RELOAD_START,
	WEAPON_ACT_RELOAD_END,
	WEAPON_ACT_MELEE,
	WEAPON_ACT_SWITCH
} weaponAct_t;

weaponAct_t BG_WeaponAction( qboolean switched, int meleeEvents, int oldReload,
	int reload, qboolean shot );
// whether a reload cannot go on: the weapon is being lowered, a melee, or a
// machine gun that is not set down
qboolean BG_ReloadInterrupted( const weaponDef_t *def, qboolean dropping, qboolean melee,
	qboolean deployed );
// msec from a shot to the sound of its bolt being worked, -1 for no such sound
int BG_WeaponBoltDelayMsec( const weaponDef_t *def );
const char *BG_WeaponActionSound( const weaponDef_t *def, weaponAct_t act );
float BG_WeaponAdsStep( const weaponDef_t *def, float adsFrac, int msec, qboolean raising );
float BG_WeaponZoomFov( const weaponDef_t *def, float baseFov, float adsFrac, qboolean raising );
int BG_WeaponFireMsec( const weaponDef_t *def );
/* a bolt action's spent case: still in the chamber, and whether the weapon's
 * timer is the one that works it out */
typedef struct {
	qboolean	unworked;
	qboolean	working;
} bolt_t;

void BG_BoltShot( const weaponDef_t *def, bolt_t *bolt, int clipAmmo );
// after the timer has run; true when a bolt cut short is started again
qboolean BG_BoltStep( const weaponDef_t *def, bolt_t *bolt, int *weaponTime, qboolean ready );
// is a bolt action being worked, with this much weapon time left?
qboolean BG_WeaponRechambering( const weaponDef_t *def, int weaponTime );
// msec from asking for another weapon until it can fire; old may be NULL
int BG_WeaponSwitchMsec( const weaponDef_t *old, const weaponDef_t *def );
// the ammo carried outside the weapon, for a file that says to give this much
int BG_WeaponReserve( const weaponDef_t *def, int ammo );

/* a hand grenade between the trigger being pulled and leaving the hand */
typedef enum {
	GRENADE_READY, GRENADE_PULLING, GRENADE_HELD, GRENADE_THROWING
} grenadeState_t;

typedef struct {
	int			state;		/* grenadeState_t */
	int			time;		/* msec left of the pull or the throw */
	int			fuse;		/* msec left */
	qboolean	cooking;
} grenade_t;

#define GRENADE_EV_PULL		1
#define GRENADE_EV_COOK		2
#define GRENADE_EV_THROW	4	/* it leaves the hand now, with fuse left */
#define GRENADE_EV_COOKOFF	8	/* it goes off in the hand */

/* held: the trigger is down. toggled: the sights button changed this step. */
int BG_GrenadeStep( const weaponDef_t *def, grenade_t *grenade, int msec,
	qboolean held, qboolean toggled, qboolean canStart );
qboolean BG_WeaponSpent( const weaponDef_t *def, int clipAmmo, int reserveAmmo );
qboolean BG_WeaponStep( const weaponDef_t *def, int *weaponTime, int msec,
	qboolean triggerHeld, qboolean canFire );
/* After BG_WeaponStep: *firing says whether loopFireSound plays, and the return
 * value that it has just stopped, which is when stopFireSound plays */
/* May the weapon fire or reload? A light machine gun only once it is set down
 * and the sights (adsFrac) are all but up */
qboolean BG_WeaponReady( const weaponDef_t *def, qboolean deployed, float adsFrac );
qboolean BG_WeaponDeploys( const weaponDef_t *def );
qboolean BG_LoopFireStep( const weaponDef_t *def, qboolean *firing, qboolean shot,
	int weaponTime );

/*
 * CoD2-compatible player anim type list loader.
 * Source: mp/playeranimtypes.txt (tokenized, max 64 entries).
 */
void BG_LoadPlayerAnimTypes( void );
int BG_GetPlayerAnimTypeCount( void );
const char *BG_GetPlayerAnimTypeName( int index );
int BG_FindPlayerAnimType( const char *name );
