/*
===========================================================================
bg_weapon_cod1.c  --  CoD1 weapon definition parser

CoD1 weapon files live at weapons/sp/<name> or weapons/mp/<name>.
Format (text, backslash-delimited):

  WEAPONFILE\weaponType\bullet\weaponClass\rifle\...\key\value\...

Every field is separated by backslashes.  Empty values (\key\\next\) are
valid and represent the empty string / zero.
===========================================================================
*/
#include "q_shared.h"
#include "bg_weapon_cod1.h"
#include "../game/bg_public.h"

/*
 * File I/O abstraction.
 *
 * This file is compiled into both the client (where FS_ReadFile / FS_FreeFile
 * are available directly) and the game module qagame.so (where only trap_FS_*
 * syscalls are available).  We bridge the gap with a thin pair of wrappers.
 */
#if defined( QAGAME ) || defined( CGAME )
/* ---- Game module path: use trap syscalls ---- */
/* Forward declarations for the trap functions used here */
extern int  trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode );
extern void trap_FS_Read( void *buffer, int len, fileHandle_t f );
extern void trap_FS_FCloseFile( fileHandle_t f );

#define BG_WD_FILEBUF_SIZE  65536
static char s_wdFileBuf[BG_WD_FILEBUF_SIZE];

static char *BG_WD_ReadFile( const char *path )
{
    fileHandle_t f;
    int len = trap_FS_FOpenFile( path, &f, FS_READ );
    if ( len <= 0 ) {
        if ( f ) trap_FS_FCloseFile( f );
        return NULL;
    }
    if ( len >= BG_WD_FILEBUF_SIZE ) {
        trap_FS_FCloseFile( f );
        return NULL;
    }
    trap_FS_Read( s_wdFileBuf, len, f );
    s_wdFileBuf[len] = '\0';
    trap_FS_FCloseFile( f );
    return s_wdFileBuf;
}
static void BG_WD_FreeFile( char *buf ) { (void)buf; /* static buffer — no-op */ }

#else
/* ---- Client / engine path: use FS_ReadFile ---- */
#include "qcommon.h"

static char *BG_WD_ReadFile( const char *path )
{
    char *buf = NULL;
    FS_ReadFile( path, (void **)&buf );
    return buf;
}
static void BG_WD_FreeFile( char *buf ) { FS_FreeFile( buf ); }

#endif /* QAGAME || CGAME */

#define COD_PLAYER_ANIM_TYPE_MAX 64

static qboolean s_playerAnimTypesLoaded = qfalse;
static int      s_playerAnimTypeCount = 0;
static char     s_playerAnimTypeNames[COD_PLAYER_ANIM_TYPE_MAX][64];

void BG_LoadPlayerAnimTypes( void )
{
    char *raw = NULL;
    char *scan;
    int count;

    if ( s_playerAnimTypesLoaded ) {
        return;
    }

    s_playerAnimTypesLoaded = qtrue;
    s_playerAnimTypeCount = 0;
    Com_Memset( s_playerAnimTypeNames, 0, sizeof( s_playerAnimTypeNames ) );

    raw = BG_WD_ReadFile( "mp/playeranimtypes.txt" );
    if ( !raw ) return;

    scan = raw;
    count = 0;
    COM_BeginParseSession( "BG_LoadPlayerAnimTypes" );
    while ( 1 ) {
        char *token = COM_Parse( &scan );
        if ( !token || !token[0] ) {
            break;
        }

        if ( count >= COD_PLAYER_ANIM_TYPE_MAX ) {
            Com_Printf( "BG_LoadPlayerAnimTypes: player anim type array size exceeded\n" );
            break;
        }

        Q_strncpyz( s_playerAnimTypeNames[count], token, sizeof( s_playerAnimTypeNames[count] ) );
        count++;
    }
    s_playerAnimTypeCount = count;
    BG_WD_FreeFile( raw );
}

int BG_GetPlayerAnimTypeCount( void )
{
    BG_LoadPlayerAnimTypes();
    return s_playerAnimTypeCount;
}

const char *BG_GetPlayerAnimTypeName( int index )
{
    BG_LoadPlayerAnimTypes();

    if ( index < 0 || index >= s_playerAnimTypeCount ) {
        return "";
    }
    return s_playerAnimTypeNames[index];
}

int BG_FindPlayerAnimType( const char *name )
{
    int i;

    if ( !name || !name[0] ) {
        return -1;
    }

    BG_LoadPlayerAnimTypes();

    for ( i = 0; i < s_playerAnimTypeCount; ++i ) {
        if ( !Q_stricmp( s_playerAnimTypeNames[i], name ) ) {
            return i;
        }
    }
    return -1;
}

/* ===========================================================================
   Field-setter dispatch
   =========================================================================== */

#define WFSTR(field) \
    Q_strncpyz( out->field, val, sizeof(out->field) )
#define WFINT(field) \
    out->field = atoi( val )
#define WFFLT(field) \
    out->field = (float)atof( val )

static void SetWeaponField( weaponDef_t *out, const char *key, const char *val )
{
    /* Identity */
    if      ( !Q_stricmp( key, "displayName"         ) ) WFSTR( displayName        );
    else if ( !Q_stricmp( key, "weaponType"          ) ) WFSTR( weaponType         );
    else if ( !Q_stricmp( key, "weaponClass"         ) ) WFSTR( weaponClass        );
    else if ( !Q_stricmp( key, "weaponSlot"          ) ) WFSTR( weaponSlot         );
    else if ( !Q_stricmp( key, "playerAnimType"      ) ) {
        WFSTR( playerAnimTypeName );
        out->playerAnimType = BG_FindPlayerAnimType( val );
        if ( out->playerAnimType < 0 && val[0] ) {
            Com_Printf( "BG_ParseWeaponDef: unknown playerAnimType '%s'\n", val );
        }
    }
    else if ( !Q_stricmp( key, "radiantName"         ) ) WFSTR( radiantName        );
    else if ( !Q_stricmp( key, "altWeapon"           ) ) WFSTR( altWeapon          );
    else if ( !Q_stricmp( key, "altSwitchSound"      ) ) WFSTR( altSwitchSound     );
    else if ( !Q_stricmp( key, "modeName"            ) ) WFSTR( modeName           );

    /* Models */
    else if ( !Q_stricmp( key, "fireSound"           ) ) WFSTR( fireSound          );
    else if ( !Q_stricmp( key, "projectileSoundBlend1" ) ) WFSTR( projectileSoundBlend1 );
    else if ( !Q_stricmp( key, "lastShotSound"       ) ) WFSTR( lastShotSound      );
    else if ( !Q_stricmp( key, "reloadSound"         ) ) WFSTR( reloadSound        );
    else if ( !Q_stricmp( key, "reloadEmptySound"    ) ) WFSTR( reloadEmptySound   );
    else if ( !Q_stricmp( key, "reloadStartSound"    ) ) WFSTR( reloadStartSound   );
    else if ( !Q_stricmp( key, "reloadEndSound"      ) ) WFSTR( reloadEndSound     );
    else if ( !Q_stricmp( key, "rechamberSound"      ) ) WFSTR( rechamberSound     );
    else if ( !Q_stricmp( key, "raiseSound"          ) ) WFSTR( raiseSound         );
    else if ( !Q_stricmp( key, "putawaySound"        ) ) WFSTR( putawaySound       );
    else if ( !Q_stricmp( key, "pickupSound"         ) ) WFSTR( pickupSound        );
    else if ( !Q_stricmp( key, "pullbackSound"       ) ) WFSTR( pullbackSound      );
    else if ( !Q_stricmp( key, "ammoPickupSound"     ) ) WFSTR( ammoPickupSound    );
    else if ( !Q_stricmp( key, "loopFireSound"       ) ) WFSTR( loopFireSound      );
    else if ( !Q_stricmp( key, "stopFireSound"       ) ) WFSTR( stopFireSound      );
    else if ( !Q_stricmp( key, "deploySound"         ) ) WFSTR( deploySound        );
    else if ( !Q_stricmp( key, "breakdownSound"      ) ) WFSTR( breakdownSound     );
    else if ( !Q_stricmp( key, "gunModel"            ) ) WFSTR( gunModel           );
    else if ( !Q_stricmp( key, "handModel"           ) ) WFSTR( handModel          );
    else if ( !Q_stricmp( key, "reticleCenter"       ) ) WFSTR( reticleCenter      );
    else if ( !Q_stricmp( key, "reticleSide"         ) ) WFSTR( reticleSide        );
    else if ( !Q_stricmp( key, "reticleCenterSize"   ) ) WFFLT( reticleCenterSize  );
    else if ( !Q_stricmp( key, "reticleSideSize"     ) ) WFFLT( reticleSideSize    );
    else if ( !Q_stricmp( key, "reticleMinOfs"       ) ) WFFLT( reticleMinOfs      );
    else if ( !Q_stricmp( key, "worldModel"          ) ) WFSTR( worldModel         );
    else if ( !Q_stricmp( key, "rifleBullet"         ) ) WFINT( rifleBullet        );
    else if ( !Q_stricmp( key, "ammoType"            ) ) WFSTR( ammoType           );
    else if ( !Q_stricmp( key, "cloth"               ) ) WFINT( cloth              );

    /* A machine gun fixed to the map */
    else if ( !Q_stricmp( key, "stance"              ) ) WFSTR( stance             );
    else if ( !Q_stricmp( key, "leftArc"             ) ) WFFLT( leftArc            );
    else if ( !Q_stricmp( key, "rightArc"            ) ) WFFLT( rightArc           );
    else if ( !Q_stricmp( key, "topArc"              ) ) WFFLT( topArc             );
    else if ( !Q_stricmp( key, "bottomArc"           ) ) WFFLT( bottomArc          );
    else if ( !Q_stricmp( key, "fireHeat"            ) ) WFFLT( fireHeat           );
    else if ( !Q_stricmp( key, "cooldownRate"        ) ) WFFLT( cooldownRate       );
    else if ( !Q_stricmp( key, "useHintString"       ) ) WFSTR( useHintString      );

    /* Standing stance offsets */
    else if ( !Q_stricmp( key, "standMoveF"          ) ) WFFLT( standMoveF         );
    else if ( !Q_stricmp( key, "standMoveR"          ) ) WFFLT( standMoveR         );
    else if ( !Q_stricmp( key, "standMoveU"          ) ) WFFLT( standMoveU         );
    else if ( !Q_stricmp( key, "standRotP"           ) ) WFFLT( standRotP          );
    else if ( !Q_stricmp( key, "standRotY"           ) ) WFFLT( standRotY          );
    else if ( !Q_stricmp( key, "standRotR"           ) ) WFFLT( standRotR          );

    /* Crouched stance offsets */
    else if ( !Q_stricmp( key, "duckedOfsF"          ) ) WFFLT( duckedOfsF         );
    else if ( !Q_stricmp( key, "duckedOfsR"          ) ) WFFLT( duckedOfsR         );
    else if ( !Q_stricmp( key, "duckedOfsU"          ) ) WFFLT( duckedOfsU         );
    else if ( !Q_stricmp( key, "duckedMoveF"         ) ) WFFLT( duckedMoveF        );
    else if ( !Q_stricmp( key, "duckedMoveR"         ) ) WFFLT( duckedMoveR        );
    else if ( !Q_stricmp( key, "duckedMoveU"         ) ) WFFLT( duckedMoveU        );
    else if ( !Q_stricmp( key, "duckedRotP"          ) ) WFFLT( duckedRotP         );
    else if ( !Q_stricmp( key, "duckedRotY"          ) ) WFFLT( duckedRotY         );
    else if ( !Q_stricmp( key, "duckedRotR"          ) ) WFFLT( duckedRotR         );

    /* Prone stance offsets */
    else if ( !Q_stricmp( key, "proneOfsF"           ) ) WFFLT( proneOfsF          );
    else if ( !Q_stricmp( key, "proneOfsR"           ) ) WFFLT( proneOfsR          );
    else if ( !Q_stricmp( key, "proneOfsU"           ) ) WFFLT( proneOfsU          );
    else if ( !Q_stricmp( key, "proneMoveF"          ) ) WFFLT( proneMoveF         );
    else if ( !Q_stricmp( key, "proneMoveR"          ) ) WFFLT( proneMoveR         );
    else if ( !Q_stricmp( key, "proneMoveU"          ) ) WFFLT( proneMoveU         );
    else if ( !Q_stricmp( key, "proneRotP"           ) ) WFFLT( proneRotP          );
    else if ( !Q_stricmp( key, "proneRotY"           ) ) WFFLT( proneRotY          );
    else if ( !Q_stricmp( key, "proneRotR"           ) ) WFFLT( proneRotR          );

    /* Movement interpolation */
    else if ( !Q_stricmp( key, "sprintMoveF" ) ) WFFLT( sprintMoveF );
    else if ( !Q_stricmp( key, "sprintMoveR" ) ) WFFLT( sprintMoveR );
    else if ( !Q_stricmp( key, "sprintMoveU" ) ) WFFLT( sprintMoveU );
    else if ( !Q_stricmp( key, "sprintRotP" ) ) WFFLT( sprintRotP );
    else if ( !Q_stricmp( key, "sprintRotY" ) ) WFFLT( sprintRotY );
    else if ( !Q_stricmp( key, "sprintRotR" ) ) WFFLT( sprintRotR );
    else if ( !Q_stricmp( key, "sprintMoveMinSpeed" ) ) WFFLT( sprintMoveMinSpeed );
    else if ( !Q_stricmp( key, "posMoveRate"         ) ) WFFLT( posMoveRate        );
    else if ( !Q_stricmp( key, "posRotRate"          ) ) WFFLT( posRotRate         );
    else if ( !Q_stricmp( key, "posProneMoveRate"    ) ) WFFLT( posProneMoveRate   );
    else if ( !Q_stricmp( key, "posProneRotRate"     ) ) WFFLT( posProneRotRate    );
    else if ( !Q_stricmp( key, "standMoveMinSpeed"   ) ) WFFLT( standMoveMinSpeed  );
    else if ( !Q_stricmp( key, "duckedMoveMinSpeed"  ) ) WFFLT( duckedMoveMinSpeed );
    else if ( !Q_stricmp( key, "proneMoveMinSpeed"   ) ) WFFLT( proneMoveMinSpeed  );
    else if ( !Q_stricmp( key, "standRotMinSpeed"    ) ) WFFLT( standRotMinSpeed   );
    else if ( !Q_stricmp( key, "duckedRotMinSpeed"   ) ) WFFLT( duckedRotMinSpeed  );
    else if ( !Q_stricmp( key, "proneRotMinSpeed"    ) ) WFFLT( proneRotMinSpeed   );

    /* Weapon bob/sway */
    else if ( !Q_stricmp( key, "swayMaxAngle"        ) ) WFFLT( swayMaxAngle       );
    else if ( !Q_stricmp( key, "swayLerpSpeed"       ) ) WFFLT( swayLerpSpeed      );
    else if ( !Q_stricmp( key, "swayPitchScale"      ) ) WFFLT( swayPitchScale     );
    else if ( !Q_stricmp( key, "swayYawScale"        ) ) WFFLT( swayYawScale       );
    else if ( !Q_stricmp( key, "swayHorizScale"      ) ) WFFLT( swayHorizScale     );
    else if ( !Q_stricmp( key, "swayVertScale"       ) ) WFFLT( swayVertScale      );
    else if ( !Q_stricmp( key, "adsSwayMaxAngle"     ) ) WFFLT( adsSwayMaxAngle    );
    else if ( !Q_stricmp( key, "adsSwayLerpSpeed"    ) ) WFFLT( adsSwayLerpSpeed   );
    else if ( !Q_stricmp( key, "adsSwayPitchScale"   ) ) WFFLT( adsSwayPitchScale  );
    else if ( !Q_stricmp( key, "adsSwayYawScale"     ) ) WFFLT( adsSwayYawScale    );
    else if ( !Q_stricmp( key, "adsSwayHorizScale"   ) ) WFFLT( adsSwayHorizScale  );
    else if ( !Q_stricmp( key, "adsSwayVertScale"    ) ) WFFLT( adsSwayVertScale   );
    else if ( !Q_stricmp( key, "idleCrouchFactor"    ) ) WFFLT( idleCrouchFactor  );
    else if ( !Q_stricmp( key, "idleProneFactor"     ) ) WFFLT( idleProneFactor    );

    /* Animations */
    else if ( !Q_stricmp( key, "idleAnim"            ) ) WFSTR( anims.idleAnim           );
    else if ( !Q_stricmp( key, "emptyIdleAnim"       ) ) WFSTR( anims.emptyIdleAnim      );
    else if ( !Q_stricmp( key, "fireAnim"            ) ) WFSTR( anims.fireAnim           );
    else if ( !Q_stricmp( key, "lastShotAnim"        ) ) WFSTR( anims.lastShotAnim       );
    else if ( !Q_stricmp( key, "rechamberAnim"       ) ) WFSTR( anims.rechamberAnim      );
    else if ( !Q_stricmp( key, "holdFireAnim"        ) ) WFSTR( anims.holdFireAnim       );
    else if ( !Q_stricmp( key, "meleeAnim"           ) ) WFSTR( anims.meleeAnim          );
    else if ( !Q_stricmp( key, "reloadAnim"          ) ) WFSTR( anims.reloadAnim         );
    else if ( !Q_stricmp( key, "reloadEmptyAnim"     ) ) WFSTR( anims.reloadEmptyAnim    );
    else if ( !Q_stricmp( key, "reloadStartAnim"     ) ) WFSTR( anims.reloadStartAnim    );
    else if ( !Q_stricmp( key, "reloadEndAnim"       ) ) WFSTR( anims.reloadEndAnim      );
    else if ( !Q_stricmp( key, "raiseAnim"           ) ) WFSTR( anims.raiseAnim          );
    else if ( !Q_stricmp( key, "dropAnim"            ) ) WFSTR( anims.dropAnim           );
    else if ( !Q_stricmp( key, "altRaiseAnim"        ) ) WFSTR( anims.altRaiseAnim       );
    else if ( !Q_stricmp( key, "altDropAnim"         ) ) WFSTR( anims.altDropAnim        );
    else if ( !Q_stricmp( key, "adsFireAnim"         ) ) WFSTR( anims.adsFireAnim        );
    else if ( !Q_stricmp( key, "adsLastShotAnim"     ) ) WFSTR( anims.adsLastShotAnim    );
    else if ( !Q_stricmp( key, "adsRechamberAnim"    ) ) WFSTR( anims.adsRechamberAnim   );
    else if ( !Q_stricmp( key, "adsUpAnim"           ) ) WFSTR( anims.adsUpAnim          );
    else if ( !Q_stricmp( key, "adsDownAnim"         ) ) WFSTR( anims.adsDownAnim        );
    else if ( !Q_stricmp( key, "lmgDeployAnim"       ) ) Q_strncpyz( out->anims.lmgDeployAnim, val, sizeof(out->anims.lmgDeployAnim) );
    else if ( !Q_stricmp( key, "lmgDeployedAnim"     ) ) Q_strncpyz( out->anims.lmgDeployedAnim, val, sizeof(out->anims.lmgDeployedAnim) );
    else if ( !Q_stricmp( key, "lmgBreakdownAnim"    ) ) Q_strncpyz( out->anims.lmgBreakdownAnim, val, sizeof(out->anims.lmgBreakdownAnim) );

    /* Damage / timing */
    else if ( !Q_stricmp( key, "damage"              ) ) WFINT( damage             );
    else if ( !Q_stricmp( key, "projectileSpeed"     ) ) WFFLT( projectileSpeed    );
    else if ( !Q_stricmp( key, "projectileSpeedUp"   ) ) WFFLT( projectileSpeedUp  );
    else if ( !Q_stricmp( key, "fuseTime"            ) ) WFFLT( fuseTime           );
    else if ( !Q_stricmp( key, "explosionRadius"     ) ) WFFLT( explosionRadius    );
    else if ( !Q_stricmp( key, "explosionInnerDamage") ) WFINT( explosionInnerDamage );
    else if ( !Q_stricmp( key, "explosionOuterDamage") ) WFINT( explosionOuterDamage );
    else if ( !Q_stricmp( key, "minDamagePercent"    ) ) WFINT( minDamagePercent   );
    else if ( !Q_stricmp( key, "damageInnerRadius"   ) ) WFFLT( damageInnerRadius  );
    else if ( !Q_stricmp( key, "damageOuterRadius"   ) ) WFFLT( damageOuterRadius  );
    else if ( !Q_stricmp( key, "meleeDamage"         ) ) WFINT( meleeDamage        );
    else if ( !Q_stricmp( key, "semiAuto"            ) ) WFINT( semiAuto           );
    else if ( !Q_stricmp( key, "fireTime"            ) ) WFFLT( fireTime           );
    else if ( !Q_stricmp( key, "rechamberTime"       ) ) WFFLT( rechamberTime      );
    else if ( !Q_stricmp( key, "rechamberBoltTime"   ) ) WFFLT( rechamberBoltTime  );
    else if ( !Q_stricmp( key, "holdFireTime"        ) ) WFFLT( holdFireTime       );
    else if ( !Q_stricmp( key, "cookOffHold"         ) ) WFINT( cookOffHold        );
    else if ( !Q_stricmp( key, "boltAction"          ) ) WFINT( boltAction         );
    else if ( !Q_stricmp( key, "rechamberWhileAds"   ) ) WFINT( rechamberWhileAds  );
    else if ( !Q_stricmp( key, "meleeTime"           ) ) WFFLT( meleeTime          );
    else if ( !Q_stricmp( key, "reloadTime"          ) ) WFFLT( reloadTime         );
    else if ( !Q_stricmp( key, "reloadEmptyTime"     ) ) WFFLT( reloadEmptyTime    );
    else if ( !Q_stricmp( key, "adsReloadTransTime"  ) ) WFFLT( adsReloadTransTime );
    else if ( !Q_stricmp( key, "reloadAddTime"       ) ) WFFLT( reloadAddTime      );
    else if ( !Q_stricmp( key, "reloadStartTime"     ) ) WFFLT( reloadStartTime    );
    else if ( !Q_stricmp( key, "reloadStartAddTime"  ) ) WFFLT( reloadStartAddTime );
    else if ( !Q_stricmp( key, "reloadEndTime"       ) ) WFFLT( reloadEndTime      );
    else if ( !Q_stricmp( key, "raiseTime"           ) ) WFFLT( raiseTime          );
    else if ( !Q_stricmp( key, "dropTime"            ) ) WFFLT( dropTime           );
    else if ( !Q_stricmp( key, "altRaiseTime"        ) ) WFFLT( altRaiseTime       );
    else if ( !Q_stricmp( key, "altDropTime"         ) ) WFFLT( altDropTime        );
    else if ( !Q_stricmp( key, "fireDelay"           ) ) WFFLT( fireDelay          );
    else if ( !Q_stricmp( key, "meleeDelay"          ) ) WFFLT( meleeDelay         );
    else if ( !Q_stricmp( key, "adsTransInTime"      ) ) WFFLT( adsTransInTime     );
    else if ( !Q_stricmp( key, "adsTransOutTime"     ) ) WFFLT( adsTransOutTime    );

    /* ADS */
    else if ( !Q_stricmp( key, "adsZoomFov"          ) ) WFFLT( adsZoomFov         );
    else if ( !Q_stricmp( key, "adsZoomInFrac"       ) ) WFFLT( adsZoomInFrac      );
    else if ( !Q_stricmp( key, "adsZoomOutFrac"      ) ) WFFLT( adsZoomOutFrac     );
    else if ( !Q_stricmp( key, "adsCrosshairInFrac"  ) ) WFFLT( adsCrosshairInFrac );
    else if ( !Q_stricmp( key, "adsCrosshairOutFrac" ) ) WFFLT( adsCrosshairOutFrac );
    else if ( !Q_stricmp( key, "adsAimPitch"         ) ) WFFLT( adsAimPitch        );
    else if ( !Q_stricmp( key, "adsBobFactor"        ) ) WFFLT( adsBobFactor       );
    else if ( !Q_stricmp( key, "adsViewBobMult"      ) ) WFFLT( adsViewBobMult     );
    else if ( !Q_stricmp( key, "adsSpread"           ) ) WFFLT( adsSpread          );
    else if ( !Q_stricmp( key, "adsSpreadDucked"     ) ) WFFLT( adsSpreadDucked    );
    else if ( !Q_stricmp( key, "adsSpreadProne"      ) ) WFFLT( adsSpreadProne     );
    else if ( !Q_stricmp( key, "adsIdleAmount"       ) ) WFFLT( adsIdleAmount      );
    else if ( !Q_stricmp( key, "adsOverlayShader"    ) ) WFSTR( adsOverlayShader   );
    else if ( !Q_stricmp( key, "adsOverlayReticle"   ) ) WFSTR( adsOverlayReticle  );

    /* Hip fire */
    else if ( !Q_stricmp( key, "hipSpreadStandMin"   ) ) WFFLT( hipSpreadStandMin  );
    else if ( !Q_stricmp( key, "hipSpreadDuckedMin"  ) ) WFFLT( hipSpreadDuckedMin );
    else if ( !Q_stricmp( key, "hipSpreadProneMin"   ) ) WFFLT( hipSpreadProneMin  );
    else if ( !Q_stricmp( key, "hipSpreadMax"        ) ) WFFLT( hipSpreadMax       );
    else if ( !Q_stricmp( key, "hipSpreadDecayRate"  ) ) WFFLT( hipSpreadDecayRate );
    else if ( !Q_stricmp( key, "hipSpreadFireAdd"    ) ) WFFLT( hipSpreadFireAdd   );
    else if ( !Q_stricmp( key, "hipSpreadTurnAdd"    ) ) WFFLT( hipSpreadTurnAdd   );
    else if ( !Q_stricmp( key, "hipSpreadMoveAdd"    ) ) WFFLT( hipSpreadMoveAdd   );
    else if ( !Q_stricmp( key, "hipSpreadDuckedDecay") ) WFFLT( hipSpreadDuckedDecay );
    else if ( !Q_stricmp( key, "hipSpreadProneDecay" ) ) WFFLT( hipSpreadProneDecay );
    else if ( !Q_stricmp( key, "hipIdleAmount"       ) ) WFFLT( hipIdleAmount      );
    else if ( !Q_stricmp( key, "moveSpeedScale"      ) ) WFFLT( moveSpeedScale     );

    /* Recoil */
    else if ( !Q_stricmp( key, "hipViewKickPitchMin"      ) ) WFFLT( hipViewKickPitchMin      );
    else if ( !Q_stricmp( key, "hipViewKickPitchMax"      ) ) WFFLT( hipViewKickPitchMax      );
    else if ( !Q_stricmp( key, "hipViewKickYawMin"        ) ) WFFLT( hipViewKickYawMin        );
    else if ( !Q_stricmp( key, "hipViewKickYawMax"        ) ) WFFLT( hipViewKickYawMax        );
    else if ( !Q_stricmp( key, "hipViewKickCenterSpeed"   ) ) WFFLT( hipViewKickCenterSpeed   );
    else if ( !Q_stricmp( key, "hipGunKickPitchMin"       ) ) WFFLT( hipGunKickPitchMin       );
    else if ( !Q_stricmp( key, "hipGunKickPitchMax"       ) ) WFFLT( hipGunKickPitchMax       );
    else if ( !Q_stricmp( key, "hipGunKickYawMin"         ) ) WFFLT( hipGunKickYawMin         );
    else if ( !Q_stricmp( key, "hipGunKickYawMax"         ) ) WFFLT( hipGunKickYawMax         );
    else if ( !Q_stricmp( key, "hipGunKickAccel"          ) ) WFFLT( hipGunKickAccel          );
    else if ( !Q_stricmp( key, "hipGunKickSpeedMax"       ) ) WFFLT( hipGunKickSpeedMax       );
    else if ( !Q_stricmp( key, "hipGunKickSpeedDecay"     ) ) WFFLT( hipGunKickSpeedDecay     );
    else if ( !Q_stricmp( key, "hipGunKickStaticDecay"    ) ) WFFLT( hipGunKickStaticDecay    );
    else if ( !Q_stricmp( key, "adsViewKickPitchMin"      ) ) WFFLT( adsViewKickPitchMin      );
    else if ( !Q_stricmp( key, "adsViewKickPitchMax"      ) ) WFFLT( adsViewKickPitchMax      );
    else if ( !Q_stricmp( key, "adsViewKickYawMin"        ) ) WFFLT( adsViewKickYawMin        );
    else if ( !Q_stricmp( key, "adsViewKickYawMax"        ) ) WFFLT( adsViewKickYawMax        );
    else if ( !Q_stricmp( key, "adsViewKickCenterSpeed"   ) ) WFFLT( adsViewKickCenterSpeed   );
    else if ( !Q_stricmp( key, "adsGunKickPitchMin"       ) ) WFFLT( adsGunKickPitchMin       );
    else if ( !Q_stricmp( key, "adsGunKickPitchMax"       ) ) WFFLT( adsGunKickPitchMax       );
    else if ( !Q_stricmp( key, "adsGunKickYawMin"         ) ) WFFLT( adsGunKickYawMin         );
    else if ( !Q_stricmp( key, "adsGunKickYawMax"         ) ) WFFLT( adsGunKickYawMax         );
    else if ( !Q_stricmp( key, "adsGunKickAccel"          ) ) WFFLT( adsGunKickAccel          );
    else if ( !Q_stricmp( key, "adsGunKickSpeedMax"       ) ) WFFLT( adsGunKickSpeedMax       );
    else if ( !Q_stricmp( key, "adsGunKickSpeedDecay"     ) ) WFFLT( adsGunKickSpeedDecay     );
    else if ( !Q_stricmp( key, "adsGunKickStaticDecay"    ) ) WFFLT( adsGunKickStaticDecay    );
    else if ( !Q_stricmp( key, "gunMaxPitch"              ) ) WFFLT( gunMaxPitch              );
    else if ( !Q_stricmp( key, "gunMaxYaw"                ) ) WFFLT( gunMaxYaw                );
    else if ( !Q_stricmp( key, "aimDownSight"             ) ) WFINT( aimDownSight             );

    else if ( !Q_stricmp( key, "segmentedReload"     ) ) WFINT( segmentedReload    );
    else if ( !Q_stricmp( key, "reloadAmmoAdd"       ) ) WFINT( reloadAmmoAdd      );
    else if ( !Q_stricmp( key, "reloadStartAdd"      ) ) WFINT( reloadStartAdd     );
    else if ( !Q_stricmp( key, "noPartialReload"     ) ) WFINT( noPartialReload    );
    else if ( !Q_stricmp( key, "clipOnly"            ) ) WFINT( clipOnly           );
    else if ( !Q_stricmp( key, "sharedAmmoCapName"   ) ) WFSTR( sharedAmmoCapName  );
    else if ( !Q_stricmp( key, "sharedAmmoCap"       ) ) WFINT( sharedAmmoCap      );

    /* Ammo */
    else if ( !Q_stricmp( key, "maxAmmo"             ) ) WFINT( maxAmmo            );
    else if ( !Q_stricmp( key, "startAmmo"           ) ) WFINT( startAmmo          );
    else if ( !Q_stricmp( key, "clipSize"            ) ) WFINT( clipSize           );
    else if ( !Q_stricmp( key, "dropAmmoMin"         ) ) WFINT( dropAmmoMin        );
    else if ( !Q_stricmp( key, "dropAmmoMax"         ) ) WFINT( dropAmmoMax        );
    else if ( !Q_stricmp( key, "ammoName"            ) ) WFSTR( ammoName           );
    else if ( !Q_stricmp( key, "clipName"            ) ) WFSTR( clipName           );

    /* HUD */
    else if ( !Q_stricmp( key, "hudIcon"             ) ) WFSTR( hudIcon            );
    else if ( !Q_stricmp( key, "ammoIcon"            ) ) WFSTR( ammoIcon           );
    else if ( !Q_stricmp( key, "killIcon"            ) ) WFSTR( killIcon           );
    else if ( !Q_stricmp( key, "wideKillIcon"        ) ) WFINT( wideKillIcon       );
    else if ( !Q_stricmp( key, "wideListIcon"        ) ) WFINT( wideListIcon       );
    else if ( !Q_stricmp( key, "modeIcon"            ) ) WFSTR( modeIcon           );

    /* Effects */
    else if ( !Q_stricmp( key, "viewFlashEffect"     ) ) WFSTR( viewFlashEffect    );
    else if ( !Q_stricmp( key, "worldFlashEffect"    ) ) WFSTR( worldFlashEffect   );
    else if ( !Q_stricmp( key, "shellEjectEffect"    ) ) WFSTR( shellEjectEffect   );
    else if ( !Q_stricmp( key, "projExplosionEffect" ) ) WFSTR( projExplosionEffect );
    else if ( !Q_stricmp( key, "projExplosionType"   ) ) WFSTR( projExplosionType );
    else if ( !Q_stricmp( key, "projExplosionSound"  ) ) WFSTR( projExplosionSound );
    else if ( !Q_stricmp( key, "projectileModel"     ) ) WFSTR( projectileModel    );

    /* Unknown keys are silently ignored -- CoD1 has many more fields */
}

#undef WFSTR
#undef WFINT
#undef WFFLT

/* ===========================================================================
   BG_ParseWeaponDef
   =========================================================================== */

qboolean BG_ParseWeaponDef( const char *name, weaponDef_t *out )
{
    char  path[MAX_QPATH];
    char *raw = NULL;
    const char *p;
    char  key[64], val[256];
    int   ki, vi;

    if ( !name || !name[0] || !out ) return qfalse;

    /* Try sp first, then mp */
    Com_sprintf( path, sizeof(path), "weapons/sp/%s", name );
    raw = BG_WD_ReadFile( path );
    if ( !raw ) {
        Com_sprintf( path, sizeof(path), "weapons/mp/%s", name );
        raw = BG_WD_ReadFile( path );
    }
    if ( !raw ) {
        Com_Printf( "BG_ParseWeaponDef: '%s' not found\n", name );
        return qfalse;
    }

    /* Verify WEAPONFILE header */
    if ( Q_strncmp( raw, "WEAPONFILE", 10 ) != 0 ) {
        Com_Printf( "BG_ParseWeaponDef: '%s' missing WEAPONFILE header\n", name );
        BG_WD_FreeFile( raw );
        return qfalse;
    }

    Com_Memset( out, 0, sizeof(*out) );
    out->playerAnimType = -1;

    /* Walk \key\value pairs */
    p = raw + 10;   /* skip "WEAPONFILE" */
    while ( *p == '\\' ) {
        /* key */
        p++;
        ki = 0;
        while ( *p && *p != '\\' ) {
            if ( ki < (int)sizeof(key) - 1 ) key[ki++] = *p;
            p++;
        }
        key[ki] = '\0';

        /* value */
        vi = 0;
        if ( *p == '\\' ) p++;
        while ( *p && *p != '\\' ) {
            if ( vi < (int)sizeof(val) - 1 ) val[vi++] = *p;
            p++;
        }
        val[vi] = '\0';

        if ( key[0] ) SetWeaponField( out, key, val );
    }

    /* what the stock game plays when a file names no sound */
    if ( !out->raiseSound[0] )      Q_strncpyz( out->raiseSound, "weap_raise", sizeof( out->raiseSound ) );
    if ( !out->putawaySound[0] )    Q_strncpyz( out->putawaySound, "weap_putaway", sizeof( out->putawaySound ) );
    if ( !out->pickupSound[0] )     Q_strncpyz( out->pickupSound, "weap_pickup", sizeof( out->pickupSound ) );
    if ( !out->ammoPickupSound[0] ) Q_strncpyz( out->ammoPickupSound, "weap_ammo_pickup", sizeof( out->ammoPickupSound ) );

    BG_WD_FreeFile( raw );
    return qtrue;
}

/*
 * How much of the move and stance offsets (standMove*, duckedOfs* and so on)
 * is left while aiming.  United Offensive fades them out over the first half
 * of raising the sights, so walking does not pull the sights off the centre.
 */
float BG_WeaponMoveOfsScale( float adsFrac )
{
    return Com_Clamp( 0.0f, 1.0f, 1.0f - 2.0f * adsFrac );
}

static int BG_Msec( float seconds ) {
	return seconds > 0 ? (int)( seconds * 1000.0f + 0.5f ) : 0;
}

// msec from one shot to the next; a bolt action is then worked
int BG_WeaponFireMsec( const weaponDef_t *def ) {
	int msec = BG_Msec( def->fireTime );

	if ( def->boltAction ) {
		msec += BG_Msec( def->rechamberTime );
	}
	return msec > 0 ? msec : 100;
}

int BG_WeaponBoltDelayMsec( const weaponDef_t *def ) {
	return def->boltAction && def->rechamberSound[0] ? BG_Msec( def->fireTime ) : -1;
}

void BG_BoltShot( const weaponDef_t *def, bolt_t *bolt, int clipAmmo ) {
	bolt->working = def->boltAction && def->rechamberTime > 0;
	bolt->unworked = bolt->working && clipAmmo > 0;
}

/*
 * As stock United Offensive: the case leaves rechamberBoltTime into the bolt.
 * A switch before that leaves it in, and the whole bolt is worked again once
 * the weapon is back up.
 */
qboolean BG_BoltStep( const weaponDef_t *def, bolt_t *bolt, int *weaponTime, qboolean ready ) {
	int whole = BG_Msec( def->rechamberTime );
	int out = BG_Msec( def->rechamberBoltTime );

	if ( !def->boltAction || !whole ) {
		bolt->unworked = bolt->working = qfalse;
		return qfalse;
	}
	if ( bolt->working ) {
		if ( *weaponTime <= ( out > 0 && out < whole ? whole - out : whole ) ) {
			bolt->unworked = qfalse;
		}
		bolt->working = *weaponTime > 0;
		return qfalse;
	}
	// 1 is a held semi-automatic trigger, waiting to be let go
	if ( !bolt->unworked || *weaponTime > 1 || !ready ) {
		return qfalse;
	}
	bolt->working = qtrue;
	*weaponTime = whole;
	return qtrue;
}

qboolean BG_WeaponRechambering( const weaponDef_t *def, int weaponTime ) {
	return def->boltAction && weaponTime > 0 && weaponTime <= BG_Msec( def->rechamberTime );
}

int BG_WeaponSwitchMsec( const weaponDef_t *old, const weaponDef_t *def ) {
	return ( old ? BG_Msec( old->dropTime ) : 0 ) + BG_Msec( def->raiseTime );
}

// as the stock game: the old mode's switch time, then the new one's
int BG_WeaponAltMsec( const weaponDef_t *old, const weaponDef_t *def ) {
	return BG_Msec( old->altDropTime ) + BG_Msec( def->altRaiseTime );
}

qboolean BG_WeaponCanSwitchMode( const weaponDef_t *def, int weaponTime, int meleeTime ) {
	return def->altWeapon[0] && weaponTime <= 0 && meleeTime <= 0;
}

// the weapon a map entity's class names; stock maps leave off the "_mp", and
// there can be a single player file of that short name beside it
void BG_PlacedWeaponName( const char *classname, char *out, int size ) {
	weaponDef_t	def;
	char		full[64];

	if ( !Q_stricmpn( classname, "mpweapon_", 9 ) ) {
		classname += 9;
	} else if ( !Q_stricmpn( classname, "weapon_", 7 ) ) {
		classname += 7;
	}
	// a dropped weapon is named in full
	if ( strlen( classname ) > 3 && !Q_stricmp( classname + strlen( classname ) - 3, "_mp" ) ) {
		Q_strncpyz( out, classname, size );
		return;
	}
	Com_sprintf( full, sizeof( full ), "%s_mp", classname );
	Q_strncpyz( out, BG_ParseWeaponDef( full, &def ) ? full : classname, size );
}

// the stock game's click of an empty weapon, every half second while held
qboolean BG_DryFireStep( int *timer, int msec, qboolean held, int clipAmmo, int reserveAmmo ) {
	if ( !held || clipAmmo > 0 || reserveAmmo > 0 ) {
		*timer = 0;
		return qfalse;
	}
	if ( *timer > msec ) {
		*timer -= msec;
		return qfalse;
	}
	*timer = 500;
	return qtrue;
}

// an animation handle: the sights' one when aiming and there is one
int BG_PickClip( qboolean aimed, int hip, int ads ) {
	return aimed && ads ? ads : hip;
}

int BG_WeaponReserve( const weaponDef_t *def, int ammo ) {
	return def->clipOnly ? 0 : ammo;
}

qboolean BG_WeaponSpent( const weaponDef_t *def, int clipAmmo, int reserveAmmo ) {
	return def->clipOnly && clipAmmo <= 0 && reserveAmmo <= 0;
}

/*
 * As United Offensive's PM_Weapon does it: the pin comes out, the grenade is
 * held while the trigger is, and is thrown when it is let go. Its fuse runs
 * from then, unless the sights button lets the spoon go while it is held.
 */
int BG_GrenadeStep( const weaponDef_t *def, grenade_t *grenade, int msec,
	qboolean held, qboolean toggled, qboolean canStart ) {
	int events = 0;

	if ( grenade->state == GRENADE_READY ) {
		if ( !held || !canStart ) {
			return 0;
		}
		grenade->state = GRENADE_PULLING;
		grenade->time = BG_Msec( def->holdFireTime );
		grenade->fuse = def->fuseTime > 0 ? BG_Msec( def->fuseTime ) : 30000;
		grenade->cooking = !def->cookOffHold;
		return GRENADE_EV_PULL;
	}

	if ( toggled && !grenade->cooking ) {
		grenade->cooking = qtrue;
		events |= GRENADE_EV_COOK;
	}
	if ( grenade->cooking ) {
		grenade->fuse -= msec;
		if ( grenade->fuse <= 50 ) {
			grenade->fuse = 50;
			grenade->state = GRENADE_READY;
			return events | GRENADE_EV_COOKOFF;
		}
	}

	if ( grenade->state == GRENADE_THROWING ) {
		grenade->time -= msec;
		if ( grenade->time <= 0 ) {
			grenade->state = GRENADE_READY;
			events |= GRENADE_EV_THROW;
		}
		return events;
	}

	if ( grenade->state == GRENADE_PULLING ) {
		grenade->time -= msec;
		if ( grenade->time > 0 ) {
			return events;
		}
		grenade->state = GRENADE_HELD;
	}
	if ( !held ) {
		grenade->state = GRENADE_THROWING;
		grenade->time = BG_Msec( def->fireDelay );
	}
	return events;
}

/*
 * One user command's worth of weapon time, for the server and the client.
 * Returns qtrue when a shot leaves the weapon. As in United Offensive's
 * PM_Weapon, a semi-automatic whose trigger is still held when its time runs
 * out stays at 1 msec, so it cannot fire until the trigger has been let go.
 */
qboolean BG_WeaponStep( const weaponDef_t *def, int *weaponTime, int msec,
	qboolean triggerHeld, qboolean canFire ) {
	if ( *weaponTime > 0 ) {
		*weaponTime -= msec;
		if ( *weaponTime <= 0 ) {
			*weaponTime = ( def->semiAuto && triggerHeld ) ? 1 : 0;
		}
	}
	if ( *weaponTime > 0 || !triggerHeld || !canFire ) {
		return qfalse;
	}
	*weaponTime = BG_WeaponFireMsec( def );
	return qtrue;
}

// after the last shot: with no empty pose, the end of the fire animation stays
qboolean BG_WeaponHoldsShotPose( const weaponDef_t *def, int clipAmmo ) {
	return clipAmmo <= 0 && !def->anims.emptyIdleAnim[0];
}

qboolean BG_WeaponDeploys( const weaponDef_t *def ) {
	return !Q_stricmp( def->weaponClass, "lmg" );
}

qboolean BG_WeaponReady( const weaponDef_t *def, qboolean deployed, float adsFrac ) {
	return !BG_WeaponDeploys( def ) || ( deployed && adsFrac >= 0.99f );
}

qboolean BG_ReloadInterrupted( const weaponDef_t *def, qboolean dropping, qboolean melee,
	qboolean deployed ) {
	return dropping || melee || ( BG_WeaponDeploys( def ) && !deployed );
}

// the loop lasts from a shot until the weapon is ready again with no next one
qboolean BG_LoopFireStep( const weaponDef_t *def, qboolean *firing, qboolean shot,
	int weaponTime ) {
	qboolean was = *firing;

	*firing = def->loopFireSound[0] && ( shot || ( was && weaponTime > 0 ) );
	return was && !*firing;
}

// the stock UO game's bounce: the reflected velocity, and whether it rests here
qboolean BG_GrenadeBounce( const vec3_t velocity, const vec3_t normal, vec3_t out ) {
	VectorMA( velocity, -2 * DotProduct( velocity, normal ), normal, out );
	VectorScale( out, 0.4f, out );
	return normal[2] > 0.7f && VectorLength( out ) < 20;
}

float BG_ReticleAdsFrac( const weaponDef_t *def, float adsFrac, qboolean raising ) {
	float part = raising ? def->adsCrosshairInFrac : def->adsCrosshairOutFrac;

	if ( part <= 0 ) {
		return adsFrac >= 1.0f ? 1.0f : 0.0f;
	}
	return Com_Clamp( 0.0f, 1.0f, ( adsFrac - ( 1.0f - part ) ) / part );
}

// as the stock client: a clip with a time in the weapon file is played to fit it
float BG_WeaponAnimFrame( float elapsed, float seconds, int numFrames, int fps ) {
	float frame = seconds > 0 ? elapsed / seconds * ( numFrames - 1 ) : elapsed * fps;

	return Com_Clamp( 0, numFrames > 1 ? numFrames - 1 : 0, frame );
}

// a weapon has just come up: a trigger held through the raise counts as used
void BG_WeaponRaised( const weaponDef_t *def, int *weaponTime,
	qboolean triggerHeld ) {
	if ( def->semiAuto && triggerHeld ) {
		*weaponTime = 1;
	}
}

// how far up the sights are: 0 at the hip, 1 aiming
float BG_WeaponAdsStep( const weaponDef_t *def, float adsFrac, int msec, qboolean raising ) {
	float seconds = raising ? def->adsTransInTime : def->adsTransOutTime;
	float rate = seconds > 0.001f ? 1.0f / seconds : 8.0f;

	adsFrac += ( raising ? rate : -rate ) * msec * 0.001f;
	return Com_Clamp( 0.0f, 1.0f, adsFrac );
}

/*
 * The field of view of the world and the weapon. As United Offensive's cgame
 * does it, the zoom covers the last adsZoomInFrac of the way up, and is gone
 * again over the first adsZoomOutFrac of the way down.
 */
float BG_WeaponZoomFov( const weaponDef_t *def, float baseFov, float adsFrac, qboolean raising ) {
	float part = raising ? def->adsZoomInFrac : def->adsZoomOutFrac;
	float t;

	if ( def->adsZoomFov <= 1.0f || adsFrac <= 0.0f ) {
		return baseFov;
	}
	if ( adsFrac >= 1.0f ) {
		return def->adsZoomFov;
	}
	t = adsFrac - ( 1.0f - part );
	if ( t <= 0.0f || part <= 0.0f ) {
		return baseFov;
	}
	return baseFov - ( baseFov - def->adsZoomFov ) * ( t / part );
}

/* One user command's worth of the melee attack, as PM_Weapon does it */
int BG_MeleeStep( const weaponDef_t *def, melee_t *melee, int msec, qboolean button ) {
	qboolean	pressed = button && !melee->held;
	int			events = 0;

	melee->held = button;
	if ( melee->time > 0 ) {
		melee->time = melee->time > msec ? melee->time - msec : 0;
		if ( melee->delay > 0 ) {
			melee->delay -= msec;
			if ( melee->delay <= 0 ) {
				melee->delay = 0;
				events |= MELEE_EV_HIT;
			}
		}
		return events;
	}
	if ( !pressed || def->meleeDamage <= 0 ) {
		return 0;
	}
	melee->time = (int)( def->meleeTime * 1000.0f + 0.5f );
	melee->delay = (int)( def->meleeDelay * 1000.0f + 0.5f );
	return MELEE_EV_START | ( melee->delay ? 0 : MELEE_EV_HIT );
}

/* oldReload and reload are reload_t states before and after, 0 when not reloading */
weaponAct_t BG_WeaponAction( qboolean switched, int meleeEvents, int oldReload,
		int reload, qboolean shot ) {
	if ( switched ) {
		return WEAPON_ACT_SWITCH;
	}
	if ( meleeEvents & MELEE_EV_START ) {
		return WEAPON_ACT_MELEE;
	}
	if ( shot ) {
		return WEAPON_ACT_FIRE;
	}
	if ( !oldReload && reload ) {
		return WEAPON_ACT_RELOAD_START;
	}
	if ( oldReload && !reload ) {
		return WEAPON_ACT_RELOAD_END;
	}
	return WEAPON_ACT_NONE;
}

/* A bullet's damage after travelling dist, as the stock game works it out */
int BG_WeaponDamageAt( const weaponDef_t *def, float dist ) {
	float	percent = def->minDamagePercent;

	if ( def->damageOuterRadius <= 0 || dist <= def->damageInnerRadius ) {
		return def->damage;
	}
	if ( dist <= def->damageOuterRadius && def->damageOuterRadius > def->damageInnerRadius ) {
		percent += ( 1.0f - ( dist - def->damageInnerRadius ) /
			( def->damageOuterRadius - def->damageInnerRadius ) ) * ( 100.0f - percent );
	}
	return (int)( def->damage * percent * 0.01f );
}

float BG_WeaponSpeedScale( const weaponDef_t *def, qboolean sprinting ) {
	if ( sprinting ) {
		return 1.0f;
	}
	return def->moveSpeedScale > 0 ? def->moveSpeedScale : 1.0f;
}

int BG_MissileWeapon( const char *weaponType ) {
	if ( !Q_stricmp( weaponType, "grenade" ) ) {
		return WP_GRENADE_LAUNCHER;
	}
	if ( !Q_stricmp( weaponType, "projectile" ) || !Q_stricmp( weaponType, "rocket" ) ) {
		return WP_ROCKET_LAUNCHER;
	}
	return WP_NONE;
}

/* What a grenade or rocket weapon launches */
void BG_WeaponMissile( const weaponDef_t *def, const vec3_t forward,
		const vec3_t ownerVelocity, missile_t *missile ) {
	qboolean	grenade = !Q_stricmp( def->weaponType, "grenade" );
	vec3_t		dir;

	VectorScale( forward, def->projectileSpeed, missile->velocity );
	missile->velocity[2] += def->projectileSpeedUp;
	if ( grenade ) {
		VectorCopy( missile->velocity, dir );
		VectorNormalize( dir );
		VectorMA( missile->velocity, DotProduct( ownerVelocity, dir ), dir,
			missile->velocity );
	}

	missile->fuseMsec = def->fuseTime > 0 ? (int)( def->fuseTime * 1000.0f + 0.5f ) : 30000;
	missile->radius = def->explosionRadius;
	missile->inner = def->explosionRadius > 0 ? def->explosionInnerDamage : 0;
	missile->outer = def->explosionRadius > 0 ? def->explosionOuterDamage : 0;
}

/* The alias another player's weapon action plays, or "" */
const char *BG_WeaponActionSound( const weaponDef_t *def, weaponAct_t act ) {
	switch ( act ) {
	case WEAPON_ACT_FIRE:			return def->fireSound;
	case WEAPON_ACT_RELOAD_START:
		return def->segmentedReload && def->reloadStartTime && def->reloadStartSound[0]
			? def->reloadStartSound : def->reloadSound;
	case WEAPON_ACT_SWITCH:			return def->raiseSound;
	// hardcoded in the stock game: rifles and launchers swing heavier
	case WEAPON_ACT_MELEE:
		return def->rifleBullet || BG_MissileWeapon( def->weaponType ) == WP_ROCKET_LAUNCHER
			? "melee_swing_large" : "melee_swing_small";
	default:						return "";
	}
}

const char *BG_KillIcon( const weaponDef_t *def, const char *mod, qboolean *wide ) {
	static const struct { const char *mod, *icon; } icons[] = {
		{ "MOD_MELEE", "killIconMelee" },
		{ "MOD_HEAD_SHOT", "killIconHeadShot" },
		{ "MOD_ARTILLERY", "gfx/icons/hud@artillery" },
		{ "MOD_WATER", "killIconDrown" },
		{ "MOD_CRUSH", "killIconCrush" },
		{ "MOD_CRUSH_TANK", "killIconCrushTank" },
		{ "MOD_CRUSH_JEEP", "killIconCrushJeep" },
		{ "MOD_FALLING", "killIconFalling" },
		{ "MOD_SUICIDE", "killIconSuicide" },
		{ "MOD_TRIGGER_HURT", "killIconDied" },
		{ "MOD_MELEE_BINOCULARS", "gfx/icons/hud@bino_owned" }
	};
	int		i;

	*wide = qfalse;
	for ( i = 0; i < ARRAY_LEN( icons ); i++ ) {
		if ( !Q_stricmp( mod, icons[i].mod ) ) {
			return icons[i].icon;
		}
	}
	if ( !def || !def->killIcon[0] ) {
		return "killIconDied";
	}
	*wide = def->wideKillIcon ? qtrue : qfalse;
	return def->killIcon;
}
