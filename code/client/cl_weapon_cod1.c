/*
===========================================================================
cl_weapon_cod1.c  --  Client-side CoD1 weapon system

Handles:
  - Weapon equipping from weapon files (weapons/sp or weapons/mp)
  - Clip/reserve ammo tracking and reload cycle
  - Animation state machine (idle, fire, reload, raise, drop, melee, ADS)
  - Aim Down Sights (ADS): FOV interpolation, overlay shader
  - Melee attack (plays anim; server applies damage via BUTTON_MELEE)
  - Viewmodel rendering (second RE_RenderScene pass, RDF_NOWORLDMODEL)
  - Ammo HUD display

Console commands:
  give <name>          e.g. "give mp44_mp"
  dropweapon           holster current weapon
  weaponinfo <name>    print weapon stats

Cvars:
  cl_startWeapon       weapon to auto-equip on spawn     (default "mp44_mp")
  cl_viewmodelFov            viewmodel field of view; 0 (default) follows cg_fov
  cl_drawGun           0 = hide viewmodel                (default 1)
===========================================================================
*/
#include "client.h"
#include "../qcommon/bg_hud_state.h"
#include "../qcommon/bg_turret.h"
#include "cl_flash.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "../qcommon/bg_kick_cod1.h"
#include "../qcommon/bg_gunsway_cod1.h"
#include "../qcommon/bg_reload_cod1.h"
#include "cl_reloadsound.h"
#include "../qcommon/bg_spread_cod1.h"


/* ===========================================================================
   Cvars
   =========================================================================== */

static cvar_t *cl_startWeapon;
static cvar_t *cl_viewmodelFov;
static cvar_t *cl_drawGun;
static cvar_t *cl_animDebug;
/* Manual position fine-tune (view-space, same convention as CoD cg_gun_x/y/z) */
static cvar_t *cl_gunX;        /* right (+) / left (-)  */
static cvar_t *cl_gunY;        /* forward (+) / back (-) */
static cvar_t *cl_gunZ;        /* up (+) / down (-)     */

/* ===========================================================================
   Weapon animation states
   =========================================================================== */

#define WA_IDLE         0
#define WA_FIRE         1
#define WA_RELOAD       2
#define WA_RELOAD_EMPTY 3
#define WA_RAISE        4
#define WA_DROP         5
#define WA_MELEE        6
#define WA_ADS_FIRE     7
#define WA_ADS_UP       8
#define WA_ADS_DOWN     9
#define WA_LAST_SHOT    10
#define WA_EMPTY_IDLE   11
#define WA_RELOAD_START 12
#define WA_RELOAD_END   13
#define WA_RECHAMBER    14
#define WA_HOLDFIRE     15
#define WA_DEPLOY       16   /* a machine gun being set down */
#define WA_DEPLOYED     17
#define WA_BREAKDOWN    18
#define WA_ALT_DROP     19   /* changing fire mode */
#define WA_ALT_RAISE    20
#define WA_COUNT        21

#define ADS_FIRE_FRAC   0.75f /* as stock: the sights' fire clip from here up */
#define ANIM_FADE_SEC   0.1f /* from a reload into the idle pose */

/* ===========================================================================
   Weapon state struct
   =========================================================================== */

typedef struct {
    qboolean    active;
    char        name[64];
    weaponDef_t def;

    qhandle_t   gunModel;
    qhandle_t   handModel;
    qhandle_t   worldModel;

    qhandle_t   anims[WA_COUNT];
    /* the last shot and the bolt have a clip from the hip and one on the sights */
    qhandle_t   lastShot, adsLastShot, rechamber, adsRechamber;
    qboolean    loopFiring;     /* loopFireSound is playing */
    qboolean    deployed;       /* a machine gun is set down */
    int         currentAnim;
    qboolean    fading;         /* from the pose the renderer holds */
    int         animStartTime;

    /* Ammo */
    int         clipAmmo;       /* rounds remaining in current magazine */
    int         reserveAmmo;    /* total reserve ammo                   */

    /* Reload state */
    reload_t    reload;
    qboolean    attackHeld;      /* the trigger, last frame */
    qboolean    sightsHeld;      /* the sights button, last frame */

    /* Fire timing */
    int         weaponTime;     /* msec until the weapon can fire again  */
    bolt_t      bolt;           /* a bolt action's case still in         */
    melee_t     melee;
    int         dryFireTime;    /* until the next click of an empty weapon */
    grenade_t   grenade;

    /* ADS */
    qboolean    adsActive;      /* currently aiming down sights          */
    float       adsFrac;        /* 0.0=hip, 1.0=full ADS                 */
    qboolean    adsRaising;     /* sights on their way up, or up         */
    qhandle_t   adsOverlay;     /* registered overlay shader handle      */
} clWeapon_t;

static clWeapon_t cl_weapon;

/* Recoil; kept apart from cl_weapon so a switch does not jerk the aim */
static weaponKick_t s_kick;
static gunSway_t    s_sway;
static gunPose_t    s_pose;

/* Hands the script chose with setViewmodel() (the uniform's sleeves).
 * Empty: the weapon file's handModel, which has bare arms. */
static char s_scriptHands[MAX_QPATH];

#define COD1_UNWORKED_NUM 8

/* Pending weapon switch: stores next weapon while drop anim plays */
static char  s_pendingWeapon[64];
static qboolean s_altSwitch;    /* it is only the other fire mode coming up */
static int   s_pendingClipAmmo   = -1;
static int   s_pendingReserveAmmo = -1;

/* Weapons put away with their bolt still to work */
static char s_unworked[COD1_UNWORKED_NUM][64];

static int UnworkedSlot( const char *name )
{
    int i;

    for ( i = 0; i < COD1_UNWORKED_NUM; i++ ) {
        if ( !Q_stricmp( s_unworked[i], name ) ) {
            return i;
        }
    }
    return -1;
}

static void RememberBolt( const char *name, qboolean unworked )
{
    int i = name[0] ? UnworkedSlot( name ) : -1;

    if ( !unworked && i >= 0 ) {
        s_unworked[i][0] = '\0';
    } else if ( unworked && i < 0 && ( i = UnworkedSlot( "" ) ) >= 0 ) {
        Q_strncpyz( s_unworked[i], name, sizeof( s_unworked[i] ) );
    }
}

/* Track player state to detect spawns */
static int  s_prevPmType  = -1;
static int  s_spawnSerial =  0;

/* ===========================================================================
   Helpers
   =========================================================================== */

static qhandle_t LoadAnim( const char *animName )
{
    if ( !animName || !animName[0] ) return 0;
    if ( !re.RegisterXAnim ) return 0;
    return re.RegisterXAnim( animName );
}

static qhandle_t LoadXModel( const char *shortName )
{
    char path[MAX_QPATH];
    if ( !shortName || !shortName[0] ) return 0;
    if ( Q_strncmp( shortName, "xmodel/", 7 ) == 0 )
        Q_strncpyz( path, shortName, sizeof(path) );
    else
        Com_sprintf( path, sizeof(path), "xmodel/%s", shortName );
    return re.RegisterModel( path );
}

static float AnimDuration( int animSlot )
{
    qhandle_t h   = cl_weapon.anims[animSlot];
    int       fps = re.XAnimFramerate ? re.XAnimFramerate(h) : 30;
    int       nf  = re.XAnimNumFrames  ? re.XAnimNumFrames(h)  : 1;
    if ( fps <= 0 ) fps = 30;
    if ( nf  <= 0 ) nf  = 1;
    return (float)nf / (float)fps;
}

/* the weapon file's time; the animation's own length where it gives none */
static float StateDuration( int animSlot, float seconds )
{
    return seconds > 0 ? seconds : AnimDuration( animSlot );
}

static qboolean IsIdleAnim( int anim );

static qboolean IsReloadAnim( int anim )
{
    return ( anim == WA_RELOAD || anim == WA_RELOAD_EMPTY ||
             anim == WA_RELOAD_START || anim == WA_RELOAD_END );
}

static void SetAnim( int anim )
{
    if ( cl_weapon.deployed && ( anim == WA_IDLE || anim == WA_EMPTY_IDLE ) &&
         cl_weapon.anims[WA_DEPLOYED] )
        anim = WA_DEPLOYED;
    /* out of a reload the pose is crossfaded: the clips end a little off the
     * idle pose, which the stock game shows as a jump */
    cl_weapon.fading = IsReloadAnim( cl_weapon.currentAnim ) && IsIdleAnim( anim );
    if ( cl_weapon.fading && re.HoldDObjPose ) {
        re.HoldDObjPose();
    }
    cl_weapon.currentAnim   = anim;
    cl_weapon.animStartTime = cls.realtime;
}

void CL_WeaponSetHands( const char *model )
{
    Q_strncpyz( s_scriptHands, model ? model : "", sizeof( s_scriptHands ) );
    if ( cl_weapon.active && s_scriptHands[0] && re.RegisterModel ) {
        cl_weapon.handModel = LoadXModel( s_scriptHands );
    }
}

/* ===========================================================================
   CL_GiveWeapon / CL_WeaponPickup
   =========================================================================== */

void CL_GiveWeapon( const char *name )
{
    weaponDef_t *d;
    char         tryName[64];

    if ( !name || !name[0] ) return;
    if ( !re.RegisterModel ) {
        Com_Printf( "give: renderer not ready\n" );
        return;
    }

    RememberBolt( cl_weapon.name, cl_weapon.bolt.unworked );
    Com_Memset( &cl_weapon, 0, sizeof(cl_weapon) );
    Q_strncpyz( cl_weapon.name, name, sizeof(cl_weapon.name) );

    if ( !BG_ParseWeaponDef( name, &cl_weapon.def ) ) {
        if ( !strstr( name, "_mp" ) && !strstr( name, "_sp" ) ) {
            Com_sprintf( tryName, sizeof(tryName), "%s_mp", name );
            if ( !BG_ParseWeaponDef( tryName, &cl_weapon.def ) ) {
                Com_Printf( "give: weapon '%s' not found (tried %s and %s)\n",
                            name, name, tryName );
                return;
            }
            Q_strncpyz( cl_weapon.name, tryName, sizeof(cl_weapon.name) );
        } else {
            Com_Printf( "give: weapon '%s' not found\n", name );
            return;
        }
    }
    d = &cl_weapon.def;
    cl_weapon.bolt.unworked = UnworkedSlot( cl_weapon.name ) >= 0;

    /* Models */
    cl_weapon.gunModel   = LoadXModel( d->gunModel  );
    cl_weapon.handModel  = LoadXModel( s_scriptHands[0] ? s_scriptHands : d->handModel );
    if ( d->worldModel[0] )
        cl_weapon.worldModel = re.RegisterModel( d->worldModel );

    /* Animations */
    cl_weapon.anims[WA_IDLE]         = LoadAnim( d->anims.idleAnim        );
    cl_weapon.anims[WA_FIRE]         = LoadAnim( d->anims.fireAnim        );
    cl_weapon.anims[WA_RELOAD]       = LoadAnim( d->anims.reloadAnim      );
    cl_weapon.anims[WA_RELOAD_EMPTY] = LoadAnim( d->anims.reloadEmptyAnim );
    cl_weapon.anims[WA_RELOAD_START] = LoadAnim( d->anims.reloadStartAnim );
    cl_weapon.anims[WA_RELOAD_END]   = LoadAnim( d->anims.reloadEndAnim   );
    cl_weapon.anims[WA_RAISE]        = LoadAnim( d->anims.raiseAnim       );
    cl_weapon.anims[WA_DROP]         = LoadAnim( d->anims.dropAnim        );
    cl_weapon.anims[WA_MELEE]        = LoadAnim( d->anims.meleeAnim       );
    cl_weapon.anims[WA_ADS_FIRE]     = LoadAnim( d->anims.adsFireAnim     );
    cl_weapon.anims[WA_ADS_UP]       = LoadAnim( d->anims.adsUpAnim       );
    cl_weapon.anims[WA_ADS_DOWN]     = LoadAnim( d->anims.adsDownAnim     );
    cl_weapon.anims[WA_LAST_SHOT]    = LoadAnim( d->anims.lastShotAnim    );
    cl_weapon.anims[WA_EMPTY_IDLE]   = LoadAnim( d->anims.emptyIdleAnim   );
    cl_weapon.anims[WA_RECHAMBER]    = LoadAnim( d->anims.rechamberAnim   );
    cl_weapon.lastShot               = cl_weapon.anims[WA_LAST_SHOT];
    cl_weapon.adsLastShot            = LoadAnim( d->anims.adsLastShotAnim );
    cl_weapon.rechamber              = cl_weapon.anims[WA_RECHAMBER];
    cl_weapon.adsRechamber           = LoadAnim( d->anims.adsRechamberAnim );
    cl_weapon.anims[WA_HOLDFIRE]     = LoadAnim( d->anims.holdFireAnim    );
    cl_weapon.anims[WA_ALT_DROP]     = LoadAnim( d->anims.altDropAnim      );
    cl_weapon.anims[WA_ALT_RAISE]    = LoadAnim( d->anims.altRaiseAnim     );
    cl_weapon.anims[WA_DEPLOY]       = LoadAnim( d->anims.lmgDeployAnim    );
    cl_weapon.anims[WA_DEPLOYED]     = LoadAnim( d->anims.lmgDeployedAnim  );
    cl_weapon.anims[WA_BREAKDOWN]    = LoadAnim( d->anims.lmgBreakdownAnim );
    if ( !cl_weapon.anims[WA_EMPTY_IDLE] )
        cl_weapon.anims[WA_EMPTY_IDLE] = cl_weapon.anims[WA_IDLE];

    /* ADS overlay */
    if ( d->adsOverlayShader[0] )
        cl_weapon.adsOverlay = re.RegisterShader( d->adsOverlayShader );

    /* Initial ammo from weapon def */
    cl_weapon.clipAmmo    = d->clipSize;
    cl_weapon.reserveAmmo = BG_WeaponReserve( d, d->startAmmo );

    /* Start with raise animation if available */
    if ( s_altSwitch )
        SetAnim( cl_weapon.anims[WA_ALT_RAISE] && d->altRaiseTime > 0 ? WA_ALT_RAISE : WA_IDLE );
    else
        SetAnim( cl_weapon.anims[WA_RAISE] ? WA_RAISE : WA_IDLE );
    cl_weapon.active = qtrue;
    CL_ReloadSoundUpdate( cl.snap.ps.clientNum, qfalse, qfalse );
    if ( !s_altSwitch )
        CL_PlaySoundAlias( d->raiseSound, NULL, 0 );
    s_altSwitch = qfalse;

    Com_Printf( "Weapon: %s  gun=%s hands=%s  clip=%d reserve=%d\n",
                cl_weapon.name,
                d->gunModel[0]  ? d->gunModel  : "(none)",
                d->handModel[0] ? d->handModel : "(none)",
                cl_weapon.clipAmmo, cl_weapon.reserveAmmo );
}

/*
 * CL_WeaponPickup -- called when the server notifies us of a weapon pickup.
 * clipAmmo/reserveAmmo of -1 means use weapon def defaults.
 */
void CL_WeaponPickup( const char *name, int clipAmmo, int reserveAmmo )
{
    if ( !name || !name[0] ) return;
    s_altSwitch = qfalse;

    /* "none" = holster current weapon */
    if ( !Q_stricmp( name, "none" ) ) {
        if ( cl_weapon.active && cl_weapon.anims[WA_DROP] ) {
            SetAnim( WA_DROP );
        } else {
            Com_Memset( &cl_weapon, 0, sizeof(cl_weapon) );
        }
        s_pendingWeapon[0] = '\0';
        return;
    }

    if ( !cl_weapon.active || Q_stricmp( cl_weapon.name, name ) != 0 ) {
        /* the putaway sound of the weapon in hand */
        if ( cl_weapon.active )
            CL_PlaySoundAlias( cl_weapon.def.putawaySound, NULL, 0 );
    }

    /* If already holding a different weapon, play drop first then switch */
    if ( cl_weapon.active && Q_stricmp( cl_weapon.name, name ) != 0 ) {
        /* Different weapon — queue the switch */
        if ( cl_weapon.anims[WA_DROP] ) {
            cl_weapon.bolt.working = qfalse;
            Q_strncpyz( s_pendingWeapon, name, sizeof(s_pendingWeapon) );
            s_pendingClipAmmo    = clipAmmo;
            s_pendingReserveAmmo = reserveAmmo;
            SetAnim( WA_DROP );
            return;
        }
        /* No drop anim, switch immediately */
    }

    CL_GiveWeapon( name );

    /* Override ammo if server supplied explicit values */
    if ( cl_weapon.active ) {
        if ( clipAmmo    >= 0 ) cl_weapon.clipAmmo    = clipAmmo;
        if ( reserveAmmo >= 0 ) cl_weapon.reserveAmmo = reserveAmmo;
    }
}

/* The server has put the other fire mode in the slot */
void CL_WeaponAltSwitch( const char *name, int clipAmmo, int reserveAmmo )
{
    if ( !cl_weapon.active || !name[0] )
        return;
    Q_strncpyz( s_pendingWeapon, name, sizeof(s_pendingWeapon) );
    s_pendingClipAmmo    = clipAmmo;
    s_pendingReserveAmmo = reserveAmmo;
    s_altSwitch = qtrue;
    SetAnim( WA_ALT_DROP );
    CL_ReloadSoundUpdate( cl.snap.ps.clientNum, qfalse, qfalse );
    CL_PlaySoundAlias( cl_weapon.def.altSwitchSound, NULL, 0 );
}

/*
 * CL_WeaponAmmoSync -- server pushes authoritative ammo counts.
 * Keeps client-side ammo in sync with server-side tracking.
 */
void CL_WeaponAmmoSync( int clipAmmo, int reserveAmmo )
{
    if ( !cl_weapon.active ) return;
    if ( clipAmmo    >= 0 ) cl_weapon.clipAmmo    = clipAmmo;
    if ( reserveAmmo >= 0 ) cl_weapon.reserveAmmo = reserveAmmo;
}

/* ===========================================================================
   Animation state machine helpers
   =========================================================================== */

static qboolean IsIdleAnim( int anim )
{
    return ( anim == WA_IDLE || anim == WA_EMPTY_IDLE || anim == WA_DEPLOYED );
}

static float ElapsedSec( void )
{
    return (float)( cls.realtime - cl_weapon.animStartTime ) / 1000.0f;
}

/* pmove sets a machine gun down and picks it up; show and sound it */
static void DeployThink( void )
{
    qboolean on = BG_WeaponDeploys( &cl_weapon.def ) &&
        ( cl.snap.ps.stats[STAT_DEPLOY] & DEPLOY_ON ) &&
        cl_weapon.currentAnim != WA_RAISE && cl_weapon.currentAnim != WA_DROP;
    int anim = on ? WA_DEPLOY : WA_BREAKDOWN;

    if ( on == cl_weapon.deployed )
        return;
    cl_weapon.deployed = on;
    /* putting the weapon away shows its own animation */
    if ( cl_weapon.currentAnim == WA_DROP )
        return;
    Com_Memset( &cl_weapon.reload, 0, sizeof( cl_weapon.reload ) );
    SetAnim( cl_weapon.anims[anim] ? anim : WA_IDLE );
    CL_PlaySoundAlias( on ? cl_weapon.def.deploySound : cl_weapon.def.breakdownSound,
                       NULL, 0 );
}

/* The animations of the reload steps BG_ReloadStep reports */
static void ReloadAnim( int events )
{
    int anim = -1;
    const char *sound = BG_ReloadEventSound( &cl_weapon.def, events, cl_weapon.clipAmmo );

    if ( sound[0] ) {
        CL_PlayReloadAlias( sound, NULL, cl.snap.ps.clientNum );
    }
    if ( events & RELOAD_EV_START ) {
        anim = WA_RELOAD_START;
    }
    if ( events & RELOAD_EV_LOOP ) {
        anim = ( !cl_weapon.clipAmmo && !cl_weapon.def.segmentedReload &&
                 cl_weapon.anims[WA_RELOAD_EMPTY] ) ? WA_RELOAD_EMPTY : WA_RELOAD;
    }
    if ( events & RELOAD_EV_END ) {
        anim = WA_RELOAD_END;
    }
    if ( anim >= 0 && cl_weapon.anims[anim] ) {
        SetAnim( anim );
    }
    if ( events & RELOAD_EV_DONE ) {
        SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
    }
}

/* Fire one round */
static void FireRound( qboolean inAds )
{
    int fireAnim;

    if ( cl_weapon.clipAmmo <= 0 ) return;

    cl_weapon.clipAmmo--;

    if ( cl_weapon.clipAmmo == 0 ) {
        /* Last shot in the clip */
        cl_weapon.anims[WA_LAST_SHOT] = BG_PickClip( inAds, cl_weapon.lastShot,
                                                     cl_weapon.adsLastShot );
        fireAnim = ( inAds && !cl_weapon.adsLastShot && cl_weapon.anims[WA_ADS_FIRE] )
                   ? WA_ADS_FIRE : WA_LAST_SHOT;
        if ( !cl_weapon.anims[fireAnim] )
            fireAnim = WA_FIRE;
    } else {
        fireAnim = ( inAds && cl_weapon.anims[WA_ADS_FIRE] )
                   ? WA_ADS_FIRE : WA_FIRE;
    }
    if ( !cl_weapon.anims[fireAnim] )
        fireAnim = WA_IDLE;

    SetAnim( fireAnim );
    CL_PlaySoundAlias( cl_weapon.clipAmmo == 0 && cl_weapon.def.lastShotSound[0]
        ? cl_weapon.def.lastShotSound : cl_weapon.def.fireSound, NULL, 0 );
    if ( cl_weapon.clipAmmo > 0 && BG_WeaponBoltDelayMsec( &cl_weapon.def ) >= 0 ) {
        CL_BoltSoundQueue( cl.snap.ps.clientNum, cl_weapon.def.rechamberSound, NULL,
            cls.realtime + BG_WeaponBoltDelayMsec( &cl_weapon.def ) );
    }
    CL_FlashFire( cl_weapon.def.viewFlashEffect, cl.serverTime );
    CL_ShellFire( cl_weapon.def.shellEjectEffect, cl.serverTime );

    {
        float rnd[4];
        int   i;

        for ( i = 0; i < 4; i++ ) {
            rnd[i] = (float)( rand() / ( (double)RAND_MAX + 1.0 ) );
        }
        BG_WeaponKickFire( &s_kick, &cl_weapon.def, cl_weapon.adsFrac, rnd );
    }
}

/* ===========================================================================
   CL_WeaponThink  -- called every frame from CL_WeaponSetViewFov
   =========================================================================== */

/* A grenade, timed as on the server */
static void CL_GrenadeThink( qboolean wantFire, qboolean canStart )
{
    usercmd_t *cmd = &cl.cmds[ (cl.cmdNumber - 1) & (CMD_BACKUP - 1) ];
    qboolean   sights = ( cmd->buttons & ( BUTTON_ADS | BUTTON_WALKING ) ) != 0;
    int        was = cl_weapon.grenade.state, events;

    BG_WeaponStep( &cl_weapon.def, &cl_weapon.weaponTime, cls.realFrametime,
                   qfalse, qfalse );
    events = BG_GrenadeStep( &cl_weapon.def, &cl_weapon.grenade, cls.realFrametime,
                             wantFire, sights != cl_weapon.sightsHeld,
                             canStart && cl_weapon.weaponTime == 0 );
    cl_weapon.sightsHeld = sights;

    if ( events & GRENADE_EV_PULL && cl_weapon.anims[WA_HOLDFIRE] )
        SetAnim( WA_HOLDFIRE );
    if ( events & GRENADE_EV_PULL )
        CL_PlaySoundAlias( cl_weapon.def.pullbackSound, NULL, 0 );
    if ( events & GRENADE_EV_COOK )
        CL_PlaySoundAlias( "us_grenade_lever", NULL, 0 );
    if ( cl_weapon.grenade.state == GRENADE_THROWING && was != GRENADE_THROWING )
        SetAnim( WA_FIRE );
    if ( events & ( GRENADE_EV_THROW | GRENADE_EV_COOKOFF ) ) {
        cl_weapon.clipAmmo--;
        cl_weapon.weaponTime = BG_WeaponFireMsec( &cl_weapon.def );
    }
}

static void CL_WeaponThink( void )
{
    int       curPmType;
    const char *startWeap;
    usercmd_t *cmd;
    qboolean   wantFire, wantReload, wantMelee, wantAds;
    qboolean   canFire, shot, interrupted;

    /* on a map's machine gun the weapon in hand waits, as on the server */
    if ( cl.snap.valid && !BG_TurretHandsFree( &cl.snap.ps ) ) {
        cl_weapon.loopFiring = qfalse;
        cl_weapon.adsFrac = 0.0f;
        return;
    }

    /* ---- Spawn detection ---- */
    if ( !cl.snap.valid ) {
        s_prevPmType = -1;
        return;
    }

    curPmType = cl.snap.ps.pm_type;
    if ( curPmType == 0 && s_prevPmType != 0 ) {
        s_spawnSerial++;
        Com_Memset( s_unworked, 0, sizeof( s_unworked ) );
        cl_weapon.bolt.unworked = qfalse;
        cl_weapon.name[0] = '\0';
        startWeap = ( cl_startWeapon && cl_startWeapon->string[0] )
                    ? cl_startWeapon->string : "";
        if ( startWeap[0] ) {
            Com_Printf( "Auto-equipping '%s' on spawn...\n", startWeap );
            CL_GiveWeapon( startWeap );
        }
    }
    s_prevPmType = curPmType;

    /* the dead and spectators have no weapon to work */
    if ( !cl_weapon.active || curPmType != PM_NORMAL ) {
        Com_Memset( &s_kick, 0, sizeof(s_kick) );
        Com_Memset( &s_sway, 0, sizeof(s_sway) );
        Com_Memset( &s_pose, 0, sizeof(s_pose) );
        cl_weapon.loopFiring = qfalse;
        CL_ReloadSoundUpdate( cl.snap.ps.clientNum, qfalse, qfalse );
        return;
    }

    /* ---- Read current input state ---- */
    cmd = &cl.cmds[ (cl.cmdNumber - 1) & (CMD_BACKUP - 1) ];
    wantFire   = ( cmd->buttons & BUTTON_ATTACK  ) ? qtrue : qfalse;
    wantReload = ( cmd->buttons & BUTTON_RELOAD  ) ? qtrue : qfalse;
    wantMelee  = ( cmd->buttons & BUTTON_MELEE   ) ? qtrue : qfalse;
    /* CoD1 ADS: either +ads button OR "toggle cl_run" (BUTTON_WALKING) */
    wantAds    = ( cmd->buttons & ( BUTTON_ADS | BUTTON_WALKING ) ) ? qtrue : qfalse;

    DeployThink();
    if ( cl_weapon.deployed )
        wantMelee = qfalse;

    /* ---- Sights: reloading and meleeing lower them ---- */
    /* a machine gun's sights are up exactly while it is set down */
    cl_weapon.adsRaising = BG_WeaponDeploys( &cl_weapon.def ) ? cl_weapon.deployed :
        wantAds && BG_ReloadSightsUp( &cl_weapon.def, &cl_weapon.reload ) &&
        !cl_weapon.melee.time &&
        ( cl_weapon.def.rechamberWhileAds ||
          !BG_WeaponRechambering( &cl_weapon.def, cl_weapon.weaponTime ) ||
          !cl_weapon.bolt.working );
    cl_weapon.adsFrac = BG_WeaponAdsStep( &cl_weapon.def, cl_weapon.adsFrac,
                                          cls.realFrametime, cl_weapon.adsRaising );

    /* adsActive just gates the ADS fire animation and the overlay.
     * The gun is posed by adsFrac in CL_DrawViewModel, so no
     * WA_ADS_UP / WA_ADS_DOWN states are needed in the state machine. */
    cl_weapon.adsActive = ( cl_weapon.adsFrac > 0.0f ) ? qtrue : qfalse;

    BG_WeaponKickStep( &s_kick, &cl_weapon.def, cl_weapon.adsFrac, cls.realFrametime );

    /* ---- Melee, timed as on the server; it cuts a reload short ---- */
    if ( cl_weapon.currentAnim != WA_RAISE && cl_weapon.currentAnim != WA_DROP &&
         cl_weapon.currentAnim != WA_ALT_DROP && cl_weapon.currentAnim != WA_ALT_RAISE ) {
        if ( BG_MeleeStep( &cl_weapon.def, &cl_weapon.melee, cls.realFrametime, wantMelee &&
                 !( cl_weapon.bolt.working && cl_weapon.bolt.unworked ) ) & MELEE_EV_START ) {
            Com_Memset( &cl_weapon.reload, 0, sizeof( cl_weapon.reload ) );
            if ( cl_weapon.anims[WA_MELEE] )
                SetAnim( WA_MELEE );
            CL_PlaySoundAlias( BG_WeaponActionSound( &cl_weapon.def, WEAPON_ACT_MELEE ), NULL, 0 );
        }
    }

    /* ---- The trigger, timed as on the server ---- */
    canFire = cl_weapon.clipAmmo > 0 && cl_weapon.reload.state == RELOAD_NONE &&
        !cl_weapon.melee.time &&
        ( cl_weapon.bolt.working || !cl_weapon.bolt.unworked ) &&
        BG_WeaponReady( &cl_weapon.def, cl_weapon.deployed, cl_weapon.adsFrac ) &&
        ( IsIdleAnim( cl_weapon.currentAnim ) || cl_weapon.currentAnim == WA_FIRE ||
          cl_weapon.currentAnim == WA_ADS_FIRE || cl_weapon.currentAnim == WA_RECHAMBER );
    if ( !Q_stricmp( cl_weapon.def.weaponType, "grenade" ) ) {
        CL_GrenadeThink( wantFire, canFire );
        shot = qfalse;
    } else {
        shot = BG_WeaponStep( &cl_weapon.def, &cl_weapon.weaponTime, cls.realFrametime,
                              wantFire, canFire );
    }

    if ( shot ) {
        BG_BoltShot( &cl_weapon.def, &cl_weapon.bolt, cl_weapon.clipAmmo - 1 );
    } else if ( BG_BoltStep( &cl_weapon.def, &cl_weapon.bolt, &cl_weapon.weaponTime,
            IsIdleAnim( cl_weapon.currentAnim ) && !cl_weapon.melee.time &&
            cl_weapon.reload.state == RELOAD_NONE ) ) {
        CL_BoltSoundQueue( cl.snap.ps.clientNum, cl_weapon.def.rechamberSound, NULL,
            cls.realtime );
    }

    if ( BG_DryFireStep( &cl_weapon.dryFireTime, cls.realFrametime,
            wantFire && cl_weapon.currentAnim != WA_RAISE && cl_weapon.weaponTime <= 1,
            cl_weapon.clipAmmo, cl_weapon.reserveAmmo ) ) {
        CL_PlaySoundAlias( "player_out_of_ammo", NULL, 0 );
    }

    /* ---- Machine guns are heard as a loop, not shot by shot ---- */
    if ( BG_LoopFireStep( &cl_weapon.def, &cl_weapon.loopFiring, shot,
                          cl_weapon.weaponTime ) ) {
        CL_PlaySoundAlias( cl_weapon.def.stopFireSound, NULL, 0 );
    }
    /* ---- Reloading, run as on the server ---- */
    interrupted = BG_ReloadInterrupted( &cl_weapon.def,
        cl_weapon.currentAnim == WA_DROP || cl_weapon.currentAnim == WA_ALT_DROP,
        cl_weapon.melee.time > 0, cl_weapon.deployed );
    if ( interrupted ) {
        Com_Memset( &cl_weapon.reload, 0, sizeof( cl_weapon.reload ) );
    } else {
        ReloadAnim( BG_ReloadStep( &cl_weapon.def, &cl_weapon.reload,
            &cl_weapon.clipAmmo, &cl_weapon.reserveAmmo, cls.realFrametime, wantReload,
            wantFire && !cl_weapon.attackHeld,
            cl_weapon.weaponTime == 0 && cl_weapon.currentAnim != WA_RAISE &&
            cl_weapon.currentAnim != WA_ALT_RAISE &&
            BG_WeaponReady( &cl_weapon.def, cl_weapon.deployed, cl_weapon.adsFrac ) ) );
    }
    cl_weapon.attackHeld = wantFire;
    /* an interruption cuts the sound of a reload or of the bolt; either that
     * runs its time is left to ring out */
    if ( interrupted )
        CL_ReloadSoundUpdate( cl.snap.ps.clientNum, qfalse, qfalse );
    else if ( cl_weapon.reload.state == RELOAD_NONE &&
              !( cl_weapon.def.boltAction && cl_weapon.weaponTime > 0 ) )
        CL_ReloadSoundUpdate( cl.snap.ps.clientNum, qfalse, qtrue );

    /* a bolt action is worked once its fire time is over */
    if ( !shot && cl_weapon.anims[WA_RECHAMBER] &&
         BG_WeaponRechambering( &cl_weapon.def, cl_weapon.weaponTime ) &&
         cl_weapon.bolt.working &&
         ( IsIdleAnim( cl_weapon.currentAnim ) || cl_weapon.currentAnim == WA_FIRE ||
           cl_weapon.currentAnim == WA_ADS_FIRE ) ) {
        cl_weapon.anims[WA_RECHAMBER] = BG_PickClip( cl_weapon.adsFrac > ADS_FIRE_FRAC,
            cl_weapon.rechamber, cl_weapon.adsRechamber );
        SetAnim( WA_RECHAMBER );
    }

    /* ---- Per-state logic ---- */
    switch ( cl_weapon.currentAnim )
    {
    case WA_RAISE:
        if ( ElapsedSec() >= StateDuration( WA_RAISE, cl_weapon.def.raiseTime ) ) {
            BG_WeaponRaised( &cl_weapon.def, &cl_weapon.weaponTime, wantFire );
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        }
        break;

    case WA_DROP:
        if ( ElapsedSec() >= StateDuration( WA_DROP, cl_weapon.def.dropTime ) ) {
            cl_weapon.active = qfalse;
            /* If a weapon switch was pending, load the new weapon now */
            if ( s_pendingWeapon[0] ) {
                CL_GiveWeapon( s_pendingWeapon );
                if ( cl_weapon.active ) {
                    if ( s_pendingClipAmmo    >= 0 ) cl_weapon.clipAmmo    = s_pendingClipAmmo;
                    if ( s_pendingReserveAmmo >= 0 ) cl_weapon.reserveAmmo = s_pendingReserveAmmo;
                }
                s_pendingWeapon[0]    = '\0';
                s_pendingClipAmmo     = -1;
                s_pendingReserveAmmo  = -1;
            }
        }
        break;

    case WA_ALT_DROP:
        if ( ElapsedSec() >= cl_weapon.def.altDropTime ) {
            int clip = s_pendingClipAmmo, reserve = s_pendingReserveAmmo;

            CL_GiveWeapon( s_pendingWeapon );
            cl_weapon.clipAmmo = clip;
            cl_weapon.reserveAmmo = reserve;
            s_pendingWeapon[0] = '\0';
            s_pendingClipAmmo = s_pendingReserveAmmo = -1;
        }
        break;

    case WA_ALT_RAISE:
        if ( ElapsedSec() >= cl_weapon.def.altRaiseTime )
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        break;

    case WA_DEPLOY:
        if ( ElapsedSec() >= StateDuration( WA_DEPLOY, cl_weapon.def.adsTransInTime ) )
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        break;

    case WA_BREAKDOWN:
        if ( ElapsedSec() >= StateDuration( WA_BREAKDOWN, cl_weapon.def.adsTransOutTime ) )
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        break;

    case WA_IDLE:
    case WA_EMPTY_IDLE:
    case WA_DEPLOYED:
        if ( shot ) {
            FireRound( cl_weapon.adsFrac > ADS_FIRE_FRAC );
        }
        break;

    case WA_FIRE:
    case WA_ADS_FIRE:
        /* the next shot cuts the fire animation short */
        if ( shot ) {
            FireRound( cl_weapon.adsFrac > ADS_FIRE_FRAC );
        } else if ( ElapsedSec() >= AnimDuration( cl_weapon.currentAnim ) &&
                    !BG_WeaponHoldsShotPose( &cl_weapon.def, cl_weapon.clipAmmo ) ) {
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        }
        break;

    case WA_HOLDFIRE:
        /* the pin is out until the throw, or the grenade goes off; the last
         * one leaves nothing to show until the next weapon comes up */
        if ( cl_weapon.grenade.state == GRENADE_READY && cl_weapon.clipAmmo > 0 )
            SetAnim( WA_IDLE );
        break;

    case WA_RECHAMBER:
        if ( shot )
            FireRound( cl_weapon.adsFrac > ADS_FIRE_FRAC );
        else if ( !BG_WeaponRechambering( &cl_weapon.def, cl_weapon.weaponTime ) )
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        break;

    case WA_LAST_SHOT:
        /* without an empty pose, hold the last frame: no animation at all
         * leaves the hands in their bind pose, across the view */
        if ( !BG_WeaponHoldsShotPose( &cl_weapon.def, cl_weapon.clipAmmo ) &&
             ElapsedSec() >= AnimDuration( WA_LAST_SHOT ) ) {
            SetAnim( WA_EMPTY_IDLE );
        }
        break;

    case WA_RELOAD:
    case WA_RELOAD_EMPTY:
    case WA_RELOAD_START:
    case WA_RELOAD_END:
        /* BG_ReloadStep ends these */
        if ( cl_weapon.reload.state == RELOAD_NONE )
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        break;

    case WA_MELEE:
        if ( ElapsedSec() >= StateDuration( WA_MELEE, cl_weapon.def.meleeTime ) ) {
            SetAnim( cl_weapon.clipAmmo > 0 ? WA_IDLE : WA_EMPTY_IDLE );
        }
        break;

    default:
        SetAnim( WA_IDLE );
        break;
    }
}

/* ===========================================================================
   CL_WeaponCurrentAnimFrame
   =========================================================================== */

/*
 * CL_WeaponCurrentAnimFrame
 *
 * The frame of the current arms-and-weapon animation (idle, fire, reload...).
 *
 * Where they sit on screen is a second animation, moving tag_torso only:
 * adsUp runs from the hip pose to the sight pose and adsDown back, so it is
 * needed at the hip too (CL_WeaponPoseAnim).
 */
static qhandle_t CL_WeaponPoseAnim( float *frame )
{
    qboolean   entering = cl_weapon.adsRaising && cl_weapon.adsFrac > 0.0f;
    qhandle_t  h = cl_weapon.anims[ entering ? WA_ADS_UP : WA_ADS_DOWN ];
    int        nf = ( h && re.XAnimNumFrames ) ? re.XAnimNumFrames( h ) : 1;

    if ( nf < 1 ) nf = 1;
    *frame = ( entering ? cl_weapon.adsFrac : 1.0f - cl_weapon.adsFrac ) * (float)( nf - 1 );
    return h;
}

/* the weapon file's time for an animation it is fitted to, else 0 */
static float AnimSeconds( int anim )
{
    const weaponDef_t *d = &cl_weapon.def;

    switch ( anim ) {
    case WA_RELOAD:       return d->reloadTime;
    case WA_RELOAD_EMPTY: return d->reloadEmptyTime > 0 ? d->reloadEmptyTime : d->reloadTime;
    case WA_RELOAD_START: return d->reloadStartTime;
    case WA_RELOAD_END:   return d->reloadEndTime;
    case WA_RAISE:        return d->raiseTime;
    case WA_DROP:         return d->dropTime;
    case WA_ALT_DROP:     return d->altDropTime;
    case WA_ALT_RAISE:    return d->altRaiseTime;
    case WA_MELEE:        return d->meleeTime;
    case WA_DEPLOY:       return StateDuration( anim, d->adsTransInTime );
    case WA_BREAKDOWN:    return StateDuration( anim, d->adsTransOutTime );
    default:              return 0;
    }
}

float CL_WeaponCurrentAnimFrame( void )
{
    qhandle_t h;
    int       nf;
    float     elapsed, frame;

    /* Arms and weapon; the hip/sight pose is layered on top (CL_WeaponPoseAnim) */
    h  = cl_weapon.anims[cl_weapon.currentAnim];
    nf = re.XAnimNumFrames ? re.XAnimNumFrames(h) : 1;
    if ( nf < 1 ) nf = 1;

    elapsed = (float)( cls.realtime - cl_weapon.animStartTime ) / 1000.0f;
    if ( IsIdleAnim( cl_weapon.currentAnim ) ) {
        frame = elapsed * (float)( re.XAnimFramerate ? re.XAnimFramerate(h) : 30 );
        return ( nf > 1 ) ? (float)fmod( (double)frame, (double)nf ) : 0.0f;
    }
    frame = BG_WeaponAnimFrame( elapsed, AnimSeconds( cl_weapon.currentAnim ), nf,
                                re.XAnimFramerate ? re.XAnimFramerate(h) : 30 );
    return frame;
}

/* ===========================================================================
   CL_DrawWeaponHud  -- hip fire reticle, and the ammo counts for the HUD menu
   =========================================================================== */

/* One reticle piece. x and y are its centre from the middle of the screen, and all
 * sizes are real pixels: the stock game does not grow the pieces with the resolution. */
static void DrawReticlePic( float x, float y, float size, float angle, qhandle_t shader )
{
    re.DrawRotatePic2( cls.glconfig.vidWidth * 0.5f + x - size * 0.5f,
                       cls.glconfig.vidHeight * 0.5f + y - size * 0.5f,
                       size, size, 0, 0, 1, 1, angle, shader );
}

static void DrawReticle( void )
{
    const weaponDef_t *d = &cl_weapon.def;
    float scale, spread, fov, fovY, ofs, ofsY, side, gone, size, drop;
    vec4_t color = { 1, 1, 1, 1 };

    if ( cl_weapon.adsFrac >= 1.0f ) return;
    /* shrunk to half as the sights rise, then the sights take over */
    gone = BG_ReticleAdsFrac( d, cl_weapon.adsFrac, cl_weapon.adsRaising );
    size = 1.0f - 0.5f * gone;

    scale = cl.snap.ps.stats[STAT_AIM_SPREAD];
    spread = BG_AimSpread( d, scale, ( cl.snap.ps.pm_flags & PMF_PRONE ) != 0,
                           ( cl.snap.ps.pm_flags & PMF_DUCKED ) != 0, qfalse );

    fov = Cvar_VariableValue( "cg_fov" );
    if ( fov <= 1.0f || fov >= 180.0f ) fov = 80.0f;
    fovY = 2.0f * RAD2DEG( atan( tan( DEG2RAD( fov * 0.5f ) )
                                 * cls.glconfig.vidHeight / cls.glconfig.vidWidth ) );

    /* the stock game's gap: linear in the angle, across and down. reticleMinOfs is in
     * the same 640x480 units. */
    ofs = spread * 640.0f / fov;
    if ( ofs < d->reticleMinOfs ) ofs = d->reticleMinOfs;
    ofs *= cls.glconfig.vidWidth / 640.0f;
    ofsY = spread * 480.0f / fovY;
    if ( ofsY < d->reticleMinOfs ) ofsY = d->reticleMinOfs;
    ofsY *= cls.glconfig.vidHeight / 480.0f;

    ofs *= size;
    ofsY *= size;
    drop = d->adsAimPitch * 480.0f / fovY * gone * cls.glconfig.vidHeight / 480.0f;

    /* the sides fade as it opens (stock cg_crosshairAlpha 1, cg_crosshairAlphaMin 0.7) */
    color[3] = 1.0f - scale / 255.0f;
    if ( color[3] < 0.7f ) color[3] = 0.7f;

    re.SetColor( color );
    if ( d->reticleSide[0] ) {
        qhandle_t shader = re.RegisterShaderNoMip( d->reticleSide );
        side = d->reticleSideSize * size;
        /* the visible end of the picture points at the centre */
        DrawReticlePic( 0, drop + ofsY + side * 0.5f, side, 180, shader );
        DrawReticlePic( -ofs - side * 0.5f, drop, side, 270, shader );
        DrawReticlePic( 0, drop - ofsY - side * 0.5f, side, 0, shader );
        DrawReticlePic( ofs + side * 0.5f, drop, side, 90, shader );
    }
    if ( d->reticleCenter[0] ) {
        color[3] = 1.0f;
        re.SetColor( color );
        DrawReticlePic( 0, drop, d->reticleCenterSize * size, 0,
                        re.RegisterShaderNoMip( d->reticleCenter ) );
    }
    re.SetColor( NULL );
}

void CL_HudState( hudState_t *state )
{
    BG_HudState( state, cl.snap.valid ? &cl.snap.ps : NULL, cl_weapon.active,
                 cl_weapon.def.clipOnly, cl_weapon.clipAmmo, cl_weapon.reserveAmmo,
                 cl_weapon.def.modeIcon );
}

void CL_DrawWeaponHud( void )
{
    qboolean show = cl.snap.valid && cl.snap.ps.pm_type == PM_NORMAL && cl_weapon.active;

    if ( show && BG_TurretHandsFree( &cl.snap.ps ) ) DrawReticle();
}

/* ===========================================================================
   CL_DrawViewModel
   =========================================================================== */

static void AddViewmodelEnt( qhandle_t hModel,
                              const vec3_t origin, vec3_t axis[3], const vec3_t eye )
{
    refEntity_t ent;
    Com_Memset( &ent, 0, sizeof(ent) );
    ent.reType   = RT_MODEL;
    ent.hModel   = hModel;
    /* a pass without the world; stock lights the hands and gun as one, at the eye */
    ent.renderfx = RF_DEPTHHACK | RF_LIGHTING_ORIGIN | RF_MAP_LIGHT;
    VectorCopy( eye, ent.lightingOrigin );
    VectorCopy( origin, ent.origin    );
    VectorCopy( origin, ent.oldorigin );
    AxisCopy( axis, ent.axis );
    re.AddRefEntityToScene( &ent );
}

/* Sights zoom the world as well as the weapon; cgame draws the world, so it
 * gets the field of view through cg_adsFov (0: not aiming). */
/* The view kick of recent shots, added to the aim in each user command: it moves
 * the view and the shots together, and springs back. */
void CL_WeaponAddKick( vec3_t angles )
{
    VectorAdd( angles, s_kick.viewAngles, angles );
}

static float CL_WeaponBaseFov( void )
{
    float fov = Cvar_VariableValue( "cg_fov" );

    return fov > 1.0f ? fov : 80.0f;
}

/* Your machine gun's loop, added again every frame it fires.  cgame's frame
 * starts by clearing the loops, so this has to come after it. */
void CL_WeaponLoopSound( void )
{
    vec3_t eye;

    if ( !cl_weapon.loopFiring || !cl.snap.valid )
        return;
    VectorCopy( cl.snap.ps.origin, eye );
    eye[2] += cl.snap.ps.viewheight;
    CL_AddLoopAlias( cl.snap.ps.clientNum, eye, cl_weapon.def.loopFireSound );
}

/* Called before cgame draws the world, so the world, the zoom and the gun of a
 * frame all come from the same step of the sights. */
void CL_WeaponSetViewFov( void )
{
    float fov = 0.0f;

    CL_WeaponThink();

    if ( cl_weapon.active && cl.snap.valid && cl.snap.ps.pm_type == PM_NORMAL &&
         cl_weapon.adsFrac > 0.0f && cl_weapon.def.adsZoomFov > 1.0f ) {
        fov = BG_WeaponZoomFov( &cl_weapon.def, CL_WeaponBaseFov(),
                                cl_weapon.adsFrac, cl_weapon.adsRaising );
    }
    if ( fov != Cvar_VariableValue( "cg_adsFov" ) ) {
        Cvar_SetValue( "cg_adsFov", fov );
    }
}

/*
 * The swing of the weapon while walking, which turns it against the view.
 * cgame works it out from the walk cycle; sights reduce it by adsBobFactor.
 */
static void CL_WeaponWalkSwing( vec3_t gunAngles )
{
    vec3_t  swing;
    float   scale = 1.0f - ( 1.0f - cl_weapon.def.adsBobFactor ) * cl_weapon.adsFrac;

    if ( sscanf( Cvar_VariableString( "cg_gunBob" ), "%f %f %f",
                 &swing[PITCH], &swing[YAW], &swing[ROLL] ) == 3 ) {
        VectorMA( gunAngles, scale, swing, gunAngles );
    }
}

/* The scope's picture, centred where the gun points: that is where shots go */
static void DrawScope( const vec3_t view )
{
    float   w = (float)cls.glconfig.vidWidth, h = (float)cls.glconfig.vidHeight;
    float   x, y;
    vec3_t  gun, pos, ang;
    vec4_t  black = { 0, 0, 0, 1 };

    BG_GunPose( &s_pose, cl_weapon.adsFrac, pos, ang );
    VectorAdd( ang, s_kick.gunAngles, ang );
    BG_GunShotAngles( &s_sway, &cl_weapon.def, cl_weapon.adsFrac, cl.serverTime,
                      view, ang, gun );
    BG_GunScreenOfs( view, gun,
                     BG_WeaponZoomFov( &cl_weapon.def, CL_WeaponBaseFov(),
                                       cl_weapon.adsFrac, cl_weapon.adsRaising ),
                     w, &x, &y );

    re.SetColor( NULL );
    re.DrawStretchPic( x, y, w, h, 0, 0, 1, 1, cl_weapon.adsOverlay );

    /* the screen the picture has moved off */
    re.SetColor( black );
    if ( x > 0 ) re.DrawStretchPic( 0, 0, x, h, 0, 0, 1, 1, cls.whiteShader );
    if ( x < 0 ) re.DrawStretchPic( w + x, 0, -x, h, 0, 0, 1, 1, cls.whiteShader );
    if ( y > 0 ) re.DrawStretchPic( 0, 0, w, y, 0, 0, 1, 1, cls.whiteShader );
    if ( y < 0 ) re.DrawStretchPic( 0, h + y, w, -y, 0, 0, 1, 1, cls.whiteShader );
    re.SetColor( NULL );
}

void CL_DrawViewModel( stereoFrame_t stereo )
{
    refdef_t    refdef;
    vec3_t      viewAngles, gunAngles, swayAngles;
    float       swayRight, swayUp;
    vec3_t      posePos, poseAng;
    vec3_t      axis[3];
    float       gunFov;
    float       animFrame;
    qhandle_t   curAnim;
    vec3_t      cameraOrigin, modelOrigin;
    vec3_t      entityAxis[3];
    qboolean    prone, ducked;
    float       ofsF, ofsR, ofsU;

    if ( !cl_drawGun || !cl_drawGun->integer )   return;
    if ( !cl_weapon.active )                      return;
    if ( !cl_weapon.gunModel && !cl_weapon.handModel ) return;
    if ( !cl.snap.valid )                         return;
    if ( Cvar_VariableIntegerValue( "cg_thirdPerson" ) ) return;
    if ( cl.snap.ps.pm_type != 0 )                return;
    if ( !BG_TurretHandsFree( &cl.snap.ps ) )     return;
    /* a spent grenade or launcher tube is gone: its putaway only takes time */
    if ( cl_weapon.currentAnim == WA_DROP &&
         BG_WeaponSpent( &cl_weapon.def, cl_weapon.clipAmmo, cl_weapon.reserveAmmo ) )
        return;

    VectorCopy( cl.snap.ps.viewangles, viewAngles );
    prone  = ( cl.snap.ps.pm_flags & PMF_PRONE  ) ? qtrue : qfalse;
    ducked = ( cl.snap.ps.pm_flags & PMF_DUCKED ) ? qtrue : qfalse;

    BG_GunSwayStep( &s_sway, &cl_weapon.def, cl_weapon.adsFrac, ducked, prone,
                    viewAngles, cls.realFrametime );
    BG_GunSway( &s_sway, &cl_weapon.def, cl_weapon.adsFrac, cl.serverTime,
                swayAngles, &swayRight, &swayUp );
    {
        int stance = ( cl.snap.ps.pm_flags & PMF_SPRINTING ? GUN_SPRINTING : 0 ) |
                     ( prone ? GUN_PRONE : 0 ) | ( ducked ? GUN_DUCKED : 0 );

        BG_GunPoseStep( &s_pose, &cl_weapon.def, stance,
                        sqrt( Square( cl.snap.ps.velocity[0] ) + Square( cl.snap.ps.velocity[1] ) ),
                        cl.snap.ps.speed / ( cl_weapon.def.moveSpeedScale > 0
                                             ? cl_weapon.def.moveSpeedScale : 1.0f ),
                        cl_weapon.reload.state == RELOAD_LOOP ||
                        cl_weapon.reload.state == RELOAD_LOOP_LAST, cls.realFrametime );
    }

    /* --- ADS overlay --- */
    if ( cl_weapon.adsActive && cl_weapon.adsFrac > 0.5f && cl_weapon.adsOverlay ) {
        DrawScope( viewAngles );
        /* When overlay is showing, skip the viewmodel */
        return;
    }

    /* --- Compute animation frame --- */
    animFrame = CL_WeaponCurrentAnimFrame();
    curAnim   = cl_weapon.anims[ cl_weapon.currentAnim ];

    /* --- Camera / view setup --- */
    ofsF = 0.0f; ofsR = 0.0f; ofsU = 0.0f;

    AnglesToAxis( viewAngles, axis );

    VectorCopy( cl.snap.ps.origin, cameraOrigin );
    cameraOrigin[2] += cl.snap.ps.viewheight;

    /* the pose's second axis is to the left */
    BG_GunPose( &s_pose, cl_weapon.adsFrac, posePos, poseAng );
    ofsF = posePos[0];
    ofsR = -posePos[1];
    ofsU = posePos[2];

    ofsR += swayRight;
    ofsU += swayUp;

    ofsR += cl_gunX ? cl_gunX->value : 0.0f;
    ofsF += cl_gunY ? cl_gunY->value : 0.0f;
    ofsU += cl_gunZ ? cl_gunZ->value : 0.0f;

    VectorCopy( cameraOrigin, modelOrigin );
    VectorMA( modelOrigin,  ofsF, axis[0], modelOrigin );
    VectorMA( modelOrigin, -ofsR, axis[1], modelOrigin );
    VectorMA( modelOrigin,  ofsU, axis[2], modelOrigin );

    /* --- the gun against the view: sway, recoil, then the walk swing --- */
    VectorAdd( viewAngles, swayAngles, gunAngles );
    VectorAdd( gunAngles, poseAng, gunAngles );
    VectorAdd( gunAngles, s_kick.gunAngles, gunAngles );
    CL_WeaponWalkSwing( gunAngles );

    AnglesToAxis( gunAngles, entityAxis );

    /* --- DObj pose evaluation --- */
    if ( re.UpdateDObjPose && ( cl_weapon.handModel || cl_weapon.gunModel ) ) {
        float     poseFrame;
        qhandle_t poseAnim = CL_WeaponPoseAnim( &poseFrame );

        re.UpdateDObjPose( cl_weapon.handModel, cl_weapon.gunModel,
                           curAnim, animFrame, poseAnim, poseFrame,
                           cl_weapon.fading ? ElapsedSec() / ANIM_FADE_SEC : 1.0f );
    }

    if ( cl_animDebug && cl_animDebug->integer )
        Com_Printf( "anim=%d frame=%.1f clip=%d res=%d ads=%.2f\n",
                    cl_weapon.currentAnim, animFrame,
                    cl_weapon.clipAmmo, cl_weapon.reserveAmmo,
                    cl_weapon.adsFrac );

    /* --- The gun zooms with the world --- */
    gunFov = ( cl_viewmodelFov && cl_viewmodelFov->value > 1.0f ) ? cl_viewmodelFov->value : CL_WeaponBaseFov();
    gunFov = BG_WeaponZoomFov( &cl_weapon.def, gunFov, cl_weapon.adsFrac, cl_weapon.adsRaising );

    /* --- Build refdef --- */
    Com_Memset( &refdef, 0, sizeof(refdef) );
    refdef.x       = 0;
    refdef.y       = 0;
    refdef.width   = cls.glconfig.vidWidth;
    refdef.height  = cls.glconfig.vidHeight;
    refdef.time    = cl.serverTime;
    refdef.rdflags = RDF_NOWORLDMODEL;

    refdef.fov_x = gunFov;
    refdef.fov_y = 2.0f * (float)atan(
                        tan( gunFov * 0.5f * (float)(M_PI / 180.0) )
                        * (float)refdef.height / (float)refdef.width )
                   * (float)(180.0 / M_PI);

    VectorCopy( cameraOrigin, refdef.vieworg );
    AnglesToAxis( viewAngles, refdef.viewaxis );

    re.ClearScene();
    if ( cl_weapon.handModel )
        AddViewmodelEnt( cl_weapon.handModel, modelOrigin, entityAxis, cameraOrigin );
    /* the last grenade has left the hand, whatever the animation still does */
    if ( cl_weapon.gunModel &&
         !( !Q_stricmp( cl_weapon.def.weaponType, "grenade" ) &&
            BG_WeaponSpent( &cl_weapon.def, cl_weapon.clipAmmo, cl_weapon.reserveAmmo ) ) )
        AddViewmodelEnt( cl_weapon.gunModel,  modelOrigin, entityAxis, cameraOrigin );

    {
        orientation_t tag;
        vec3_t        flashOrigin, flashAxis[3];

        if ( cl_weapon.gunModel && re.LerpTag( &tag, cl_weapon.gunModel, 0, 0, 0.0f, "tag_flash" ) ) {
            VectorCopy( modelOrigin, flashOrigin );
            VectorMA( flashOrigin, tag.origin[0], entityAxis[0], flashOrigin );
            VectorMA( flashOrigin, tag.origin[1], entityAxis[1], flashOrigin );
            VectorMA( flashOrigin, tag.origin[2], entityAxis[2], flashOrigin );
            MatrixMultiply( tag.axis, entityAxis, flashAxis );
            CL_FlashAdd( flashOrigin, flashAxis, refdef.viewaxis, cl.serverTime );
            CL_FlashMuzzle( flashOrigin, flashAxis, cameraOrigin, refdef.viewaxis, cl.serverTime );
        }
        if ( cl_weapon.gunModel && re.LerpTag( &tag, cl_weapon.gunModel, 0, 0, 0.0f, "tag_brass" ) ) {
            VectorCopy( modelOrigin, flashOrigin );
            VectorMA( flashOrigin, tag.origin[0], entityAxis[0], flashOrigin );
            VectorMA( flashOrigin, tag.origin[1], entityAxis[1], flashOrigin );
            VectorMA( flashOrigin, tag.origin[2], entityAxis[2], flashOrigin );
            MatrixMultiply( tag.axis, entityAxis, flashAxis );
            CL_ShellAdd( flashOrigin, flashAxis, cameraOrigin, cl.serverTime );
        } else {
            CL_ShellAdd( NULL, entityAxis, cameraOrigin, cl.serverTime );
        }
    }

    /* the flash lights the gun and hands too */
    CL_FlashLights( cameraOrigin, refdef.viewaxis, cl.serverTime );

    re.RenderScene( &refdef );
}

/* ===========================================================================
   Console commands
   =========================================================================== */

static void CL_Give_f( void )
{
    if ( Cmd_Argc() < 2 ) {
        Com_Printf( "Usage: give <weaponname>\n"
                    "  e.g.  give mp44_mp\n"
                    "  e.g.  give colt_mp\n"
                    "  e.g.  give mp40_mp\n" );
        return;
    }
    CL_GiveWeapon( Cmd_Argv(1) );
}

static void CL_DropWeapon_f( void )
{
    if ( cl_weapon.active )
        Com_Printf( "Holstered '%s'\n", cl_weapon.name );
    Com_Memset( &cl_weapon, 0, sizeof(cl_weapon) );
}

static void CL_WeaponInfo_f( void )
{
    weaponDef_t wd;
    const char *name;
    if ( Cmd_Argc() < 2 ) {
        Com_Printf( "Usage: weaponinfo <weaponname>\n" );
        return;
    }
    name = Cmd_Argv(1);
    if ( !BG_ParseWeaponDef( name, &wd ) ) {
        Com_Printf( "weaponinfo: '%s' not found\n", name );
        return;
    }
    Com_Printf( "=== %s ===\n", name );
    Com_Printf( "  type/class    : %s / %s\n", wd.weaponType, wd.weaponClass );
    Com_Printf( "  animType      : %s (%d)\n", wd.playerAnimTypeName, wd.playerAnimType );
    Com_Printf( "  gunModel      : %s\n", wd.gunModel   );
    Com_Printf( "  handModel     : %s\n", wd.handModel  );
    Com_Printf( "  worldModel    : %s\n", wd.worldModel );
    Com_Printf( "  damage        : %d  (melee %d)\n",   wd.damage, wd.meleeDamage );
    Com_Printf( "  clip / max    : %d / %d\n",          wd.clipSize, wd.maxAmmo );
    Com_Printf( "  fireTime      : %.3f s\n",           wd.fireTime    );
    Com_Printf( "  reloadTime    : %.3f s\n",           wd.reloadTime  );
    Com_Printf( "  meleeTime     : %.3f s\n",           wd.meleeTime   );
    Com_Printf( "  adsZoomFov    : %.1f deg\n",         wd.adsZoomFov  );
    Com_Printf( "  adsTransIn/Out: %.3f / %.3f s\n",
                wd.adsTransInTime, wd.adsTransOutTime );
    if ( wd.anims.idleAnim[0]   ) Com_Printf( "  idle     : %s\n", wd.anims.idleAnim   );
    if ( wd.anims.fireAnim[0]   ) Com_Printf( "  fire     : %s\n", wd.anims.fireAnim   );
    if ( wd.anims.reloadAnim[0] ) Com_Printf( "  reload   : %s\n", wd.anims.reloadAnim );
    if ( wd.anims.raiseAnim[0]  ) Com_Printf( "  raise    : %s\n", wd.anims.raiseAnim  );
    if ( wd.anims.meleeAnim[0]  ) Com_Printf( "  melee    : %s\n", wd.anims.meleeAnim  );
    if ( wd.anims.adsUpAnim[0]  ) Com_Printf( "  adsUp    : %s\n", wd.anims.adsUpAnim  );
}

/* ===========================================================================
   Init / Shutdown
   =========================================================================== */

void CL_WeaponCod1_Init( void )
{
    cl_startWeapon = Cvar_Get( "cl_startWeapon", "", CVAR_ARCHIVE ); // debug override
    cl_viewmodelFov      = Cvar_Get( "cl_viewmodelFov",      "0",       CVAR_ARCHIVE ); /* 0: cg_fov */
    cl_drawGun     = Cvar_Get( "cl_drawGun",     "1",       CVAR_ARCHIVE );
    cl_animDebug   = Cvar_Get( "cl_animDebug",   "0",       CVAR_TEMP   );
    cl_gunX        = Cvar_Get( "cl_gunX",        "0",       CVAR_ARCHIVE );
    cl_gunY        = Cvar_Get( "cl_gunY",        "0",       CVAR_ARCHIVE );
    cl_gunZ        = Cvar_Get( "cl_gunZ",        "0",       CVAR_ARCHIVE );

    s_scriptHands[0] = '\0';

    Cmd_AddCommand( "give",       CL_Give_f       );
    Cmd_AddCommand( "dropweapon", CL_DropWeapon_f );
    Cmd_AddCommand( "weaponinfo", CL_WeaponInfo_f );

    Com_Memset( &cl_weapon, 0, sizeof(cl_weapon) );
    s_pendingWeapon[0]    = '\0';
    s_pendingClipAmmo     = -1;
    s_pendingReserveAmmo  = -1;
    s_prevPmType    = -1;
    Com_Memset( &s_kick, 0, sizeof(s_kick) );
    s_spawnSerial   =  0;
}

void CL_WeaponCod1_Shutdown( void )
{
    Cmd_RemoveCommand( "give"       );
    Cmd_RemoveCommand( "dropweapon" );
    Cmd_RemoveCommand( "weaponinfo" );
    Com_Memset( &cl_weapon, 0, sizeof(cl_weapon) );
    s_pendingWeapon[0]    = '\0';
    s_pendingClipAmmo     = -1;
    s_pendingReserveAmmo  = -1;
    s_prevPmType  = -1;
    Com_Memset( &s_kick, 0, sizeof(s_kick) );
}

/* Another player's weapon, named by its weapon file */
void CL_PlayWeaponSound( const char *weapon, int act, vec3_t origin, int entnum )
{
    static struct { char name[MAX_QPATH]; weaponDef_t def; } cache[16];
    static int next;
    const char *alias;
    int i;

    CL_ReloadSoundAct( entnum, act );
    if ( !weapon[0] ) {
        return;
    }
    for ( i = 0; i < ARRAY_LEN( cache ) && Q_stricmp( cache[i].name, weapon ); i++ ) {
    }
    if ( i == ARRAY_LEN( cache ) ) {
        /* a file that fails to load stays silent, and is not read again */
        i = next;
        next = ( next + 1 ) % ARRAY_LEN( cache );
        Q_strncpyz( cache[i].name, weapon, sizeof( cache[i].name ) );
        memset( &cache[i].def, 0, sizeof( cache[i].def ) );
        BG_ParseWeaponDef( weapon, &cache[i].def );
    }
    /* a shot is only heard of now and then: allow for the snapshot it rides in */
    if ( act == WEAPON_ACT_FIRE && cache[i].def.loopFireSound[0] ) {
        CL_LoopFireShot( entnum, cache[i].def.loopFireSound, cache[i].def.stopFireSound,
            origin, cls.realtime + BG_WeaponFireMsec( &cache[i].def ) + 150 );
    }
    alias = BG_WeaponActionSound( &cache[i].def, act );
    if ( !alias[0] ) {
        return;
    }
    if ( act == WEAPON_ACT_FIRE && BG_WeaponBoltDelayMsec( &cache[i].def ) >= 0 ) {
        CL_BoltSoundQueue( entnum, cache[i].def.rechamberSound, origin,
            cls.realtime + BG_WeaponBoltDelayMsec( &cache[i].def ) );
    }
    if ( act == WEAPON_ACT_RELOAD_START ) {
        CL_PlayReloadAlias( alias, origin, entnum );
    } else {
        CL_PlaySoundAlias( alias, origin, entnum );
    }
}
