/*
===========================================================================
g_scr.c  —  GSC scripting integration for the game module.

Architecture
------------
One gsc_Context is created per map load (G_Scr_Init) and destroyed on
map unload (G_Scr_Shutdown).  All active script threads are advanced once
per game frame (G_Scr_Frame).

Script loading (CoD1 / CoD2 style):
  maps/mp/<mapname>.gsc             — map-specific script (optional)
  maps/mp/gametypes/_callbacksetup.gsc — defines CodeCallback_* hooks

Entity objects
--------------
Each connected client gets a tagged GSC object "#entity" that shares a
common proxy object.  The proxy's __call field is an object containing
native functions registered as method names.  When a script calls
  self getName()
the GSC VM looks up "getname" on the proxy and calls the C function.
The C function retrieves the gentity_t* from the object's userdata.

Globals set in the GSC namespace:
  level   — tagged object holding level-wide state
  game    — tagged object (CoD2 compat placeholder)
  anim    — tagged object (CoD2 compat placeholder)
  self    — swapped to the relevant entity before each callback

Player object globals: "player_N" (N = clientNum, 0-based).
===========================================================================
*/

#ifdef STANDALONE

#include "g_local.h"
#include "g_place.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "g_turret.h"
#include "g_weaponslot.h"
#include "g_vehicle_def.h"
#include "g_sound.h"
#include "g_fx.h"
#include "g_scr_say.h"
#include "g_scr_shock.h"
#include "bg_headicon.h"
#include "g_scr_mover.h"
#include "g_spawnpoint.h"
#include "g_scr.h"
#include "g_hud_handle.h"
#include "g_vehicle_gun.h"
#include "../qcommon/bg_turret.h"
#include "g_scr_level.h"
#include "g_scr_startup.h"
#include "g_scr_math.h"
#include "g_scr_persist.h"
#include "g_hitloc.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "bg_character.h"
#include "../thirdparty/libgsc/include/gsc.h"

extern char *modNames[];

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
   Module-level state
   ========================================================================= */

static gsc_Context *g_scrCtx;
static qboolean     g_scrActive;

/* Durable references to proxy/player objects via the GSC ref registry.
   The VM tracks ownership — objects stay alive as long as refs are held. */
static gsc_Ref      g_scrEntityProxyRef  = GSC_NOREF;
static gsc_Ref      g_scrPlayerProxyRef  = GSC_NOREF;
static gsc_Ref      g_scrHudElemProxyRef = GSC_NOREF;

/* Per-client ref handle into the GSC registry (GSC_NOREF = no object). */
static gsc_Ref      g_scrPlayerRefs[ MAX_CLIENTS ];
static qboolean     g_scrEntityObjAlive[ MAX_GENTITIES ];

#define G_SCR_MAX_HUDELEMS 128

typedef enum {
    G_SCR_HUD_SCOPE_ALL,
    G_SCR_HUD_SCOPE_CLIENT,
    G_SCR_HUD_SCOPE_TEAM
} G_ScrHudScope_t;

typedef enum {
    G_SCR_HUD_TIMER_NONE = 0,
    G_SCR_HUD_TIMER_DOWN,
    G_SCR_HUD_TIMER_UP,
    G_SCR_HUD_TIMER_TENTHS_DOWN
} G_ScrHudTimerMode_t;

typedef struct {
    qboolean      inuse;
    int           id;      /* 1..G_SCR_MAX_HUDELEMS */
    G_ScrHudScope_t scope;
    int           owner;   /* clientNum for CLIENT, team_t for TEAM */
    float         x;
    float         y;
    float         scale;
    float         color[ 4 ];
    int           width;
    int           height;
    char          text[ 128 ];
    char          shader[ MAX_QPATH ];
    int           align;   /* x (0 left, 1 centre, 2 right) | y (0 top, 1 middle, 2 bottom) << 2 | bigfixed << 4 */
    G_ScrHudTimerMode_t timerMode;
    int           timerBaseMs;
    int           timerStartMs;
    int           timerLastValue;
    qboolean      moved;    /* x, y or alpha written since it was last sent */
} G_ScrHudElem_t;

static G_ScrHudElem_t g_scrHudElems[ G_SCR_MAX_HUDELEMS ];
static int g_scrHudElemUses[ G_SCR_MAX_HUDELEMS ];   /* see g_hud_handle.h */

#define G_SCR_MAX_ATTACHMENTS 16

typedef struct {
    qboolean inuse;
    char     model[ MAX_QPATH ];
    char     tag[ 64 ];
    int      ignoreCollision;
} G_ScrAttachSlot_t;

typedef struct {
    int              count;
    G_ScrAttachSlot_t slot[ G_SCR_MAX_ATTACHMENTS ];
} G_ScrAttachState_t;

static G_ScrAttachState_t g_scrAttachStates[ MAX_GENTITIES ];
/* the names last published in CS_CHARACTERS, to spare the configstring lookups */
static char g_scrCharacterKeys[ MAX_CLIENTS ][ MAX_STRING_CHARS ];
static char               g_scrViewModels[ MAX_GENTITIES ][ MAX_QPATH ];


#define G_SCR_MAX_OBJECTIVES 32
typedef struct {
    qboolean inuse;
    vec3_t   origin;
    char     icon[ MAX_QPATH ];
    int      team;
    int      entNum;
} G_ScrObjective_t;

static G_ScrObjective_t g_scrObjectives[ G_SCR_MAX_OBJECTIVES ];

static g_scrMode_t g_scrMode;

/* The GSC file namespace (path without .gsc) where CodeCallback_* live.   */
static char         g_scrCallbackFile[ MAX_QPATH ];

/* Deferred auto-menu-responses: openMenu queues here, G_Scr_Frame fires them.
   This ensures the response notification arrives after the script thread
   reaches its waittill("menuresponse") suspension point. */
#define G_SCR_MAX_DEFERRED_MENUS 8
typedef struct {
    int  clientNum;
    char menu[ MAX_QPATH ];
    char response[ 64 ];
} G_ScrDeferredMenu_t;

static G_ScrDeferredMenu_t g_scrDeferredMenus[ G_SCR_MAX_DEFERRED_MENUS ];
static int                 g_scrDeferredMenuCount;

/* Local forward declaration from g_spawn.c (not exposed in g_local.h). */
qboolean G_CallSpawn( gentity_t *ent );
static void G_Scr_CreatePlayerObj( int clientNum );
static void G_Scr_NotifyPlayer( int clientNum, const char *eventName, int numArgs );

/* =========================================================================
   Source-buffer tracking — freed after gsc_link completes
   ========================================================================= */

typedef struct ScrSrc_s { struct ScrSrc_s *next; } ScrSrc_t;
static ScrSrc_t *g_scrSources;

static void G_Scr_FreeSources( void )
{
    ScrSrc_t *s, *next;
    for ( s = g_scrSources; s; s = next ) {
        next = s->next;
        free( s );
    }
    g_scrSources = NULL;
}

/* =========================================================================
   GSC context callbacks
   ========================================================================= */

static void *G_Scr_AllocMem( void *ctx, int size )
{
    (void)ctx;
    return calloc( 1, (size_t)size );
}

static void G_Scr_FreeMem( void *ctx, void *ptr )
{
    (void)ctx;
    free( ptr );
}

static void G_Scr_ResetRefs( void )
{
    int i;
    g_scrEntityProxyRef  = GSC_NOREF;
    g_scrPlayerProxyRef  = GSC_NOREF;
    g_scrHudElemProxyRef = GSC_NOREF;
    for ( i = 0; i < MAX_CLIENTS; i++ ) {
        g_scrPlayerRefs[ i ] = GSC_NOREF;
    }
}

static void G_Scr_NormalizePathSlashes( char *path )
{
    int i;

    for ( i = 0; path[i]; i++ ) {
        if ( path[i] == '\\' ) {
            path[i] = '/';
        }
    }
}

/*
Reads a .gsc source file using the game module's file traps.
The filename received from the GSC library has no extension; we append
".gsc" automatically.
Memory is malloc'd and tracked for batch-free after gsc_link().
*/
static const char *G_Scr_ReadFile( void *ctx, const char *filename, int *status )
{
    fileHandle_t fh;
    int          len;
    char         path[ MAX_QPATH ];
    char         altPath[ MAX_QPATH ];
    char        *buf;
    ScrSrc_t    *hdr;

    (void)ctx;

    /* Append .gsc if the caller didn't already include an extension */
    Q_strncpyz( path, filename, sizeof( path ) );
    G_Scr_NormalizePathSlashes( path );
    if ( !COM_GetExtension( path )[0] ) {
        Q_strcat( path, sizeof( path ), ".gsc" );
    }

    len = trap_FS_FOpenFile( path, &fh, FS_READ );

    if ( ( len <= 0 || !fh ) && !strncmp( path, "maps/mp/", 8 ) ) {
        Com_sprintf( altPath, sizeof( altPath ), "maps/MP/%s", path + 8 );
        len = trap_FS_FOpenFile( altPath, &fh, FS_READ );
        if ( len > 0 && fh ) {
            Q_strncpyz( path, altPath, sizeof( path ) );
        }
    } else if ( ( len <= 0 || !fh ) && !strncmp( path, "maps/MP/", 8 ) ) {
        Com_sprintf( altPath, sizeof( altPath ), "maps/mp/%s", path + 8 );
        len = trap_FS_FOpenFile( altPath, &fh, FS_READ );
        if ( len > 0 && fh ) {
            Q_strncpyz( path, altPath, sizeof( path ) );
        }
    }

    if ( len <= 0 || !fh ) {
        int i;
        Q_strncpyz( altPath, path, sizeof( altPath ) );
        for ( i = 0; altPath[i]; i++ ) {
            altPath[i] = (char)tolower( (unsigned char)altPath[i] );
        }
        len = trap_FS_FOpenFile( altPath, &fh, FS_READ );
        if ( len > 0 && fh ) {
            Q_strncpyz( path, altPath, sizeof( path ) );
        }
    }

    if ( len <= 0 || !fh ) {
        if ( fh ) {
            trap_FS_FCloseFile( fh );
        }
        *status = GSC_NOT_FOUND;
        return NULL;
    }

    /* Allocate: ScrSrc_t header (for tracking) + source + NUL */
    buf = (char *)malloc( sizeof( ScrSrc_t ) + (size_t)len + 1 );
    if ( !buf ) {
        trap_FS_FCloseFile( fh );
        *status = GSC_OUT_OF_MEMORY;
        return NULL;
    }

    trap_FS_Read( buf + sizeof( ScrSrc_t ), len, fh );
    trap_FS_FCloseFile( fh );
    buf[ sizeof( ScrSrc_t ) + len ] = '\0';

    /* Track for deferred free */
    hdr       = (ScrSrc_t *)buf;
    hdr->next = g_scrSources;
    g_scrSources = hdr;

    *status = GSC_OK;
    return buf + sizeof( ScrSrc_t );
}

/* =========================================================================
   Helper: compile one script (and all its #using dependencies)
   Returns qtrue if compilation succeeded.
   ========================================================================= */
static qboolean G_Scr_CompileScript( const char *nameSpace )
{
    int         status;
    const char *dep;
    const char *failedName;

    failedName = nameSpace;
    status = gsc_compile( g_scrCtx, nameSpace, 0 );

    while ( status == GSC_OK &&
            ( dep = gsc_next_compile_dependency( g_scrCtx ) ) != NULL ) {
        failedName = dep;
        status = gsc_compile( g_scrCtx, dep, 0 );
    }

    if ( status != GSC_OK ) {
        G_Printf( "GSC: compile failed for '%s' (status %d)\n",
                  failedName, status );
        return qfalse;
    }
    return qtrue;
}

/* =========================================================================
   Entity proxy — methods callable as  self methodName(args)
   ========================================================================= */

/* Retrieve the gentity_t* stored as userdata on the "self" entity object.
   self is at argument index -1 in the current call frame.                 */
static gentity_t *G_Scr_GetSelf( gsc_Context *ctx )
{
    int selfIdx = gsc_get_object( ctx, -1 );
    if ( selfIdx < 0 ) {
        return NULL;
    }
    return (gentity_t *)gsc_object_get_userdata( ctx, selfIdx );
}

static qboolean G_Scr_GetClientNumForEntity( const gentity_t *ent, int *outClientNum )
{
    int clientNum;

    if ( !ent || !ent->client ) {
        return qfalse;
    }

    clientNum = (int)( ent - g_entities );
    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return qfalse;
    }

    if ( outClientNum ) {
        *outClientNum = clientNum;
    }
    return qtrue;
}

static const char *G_Scr_TeamToString( team_t team )
{
    switch ( team ) {
        case TEAM_RED:       return "allies";
        case TEAM_BLUE:      return "axis";
        case TEAM_FREE:      return "none";
        case TEAM_SPECTATOR: return "spectator";
        default:             return "spectator";
    }
}

static int G_Scr_GetIntArg( gsc_Context *ctx, int arg, int defaultValue )
{
    int type;

    if ( !ctx || gsc_numargs( ctx ) <= arg ) {
        return defaultValue;
    }

    type = gsc_get_type( ctx, arg );
    if ( type == GSC_TYPE_INTEGER ) {
        return (int)gsc_get_int( ctx, arg );
    }
    if ( type == GSC_TYPE_FLOAT ) {
        return (int)gsc_get_float( ctx, arg );
    }
    return defaultValue;
}

static void G_Scr_SetClientSessionTeam( gentity_t *ent, const char *sessionTeam )
{
    if ( !ent || !ent->client || !sessionTeam ) {
        return;
    }

    if ( !Q_stricmp( sessionTeam, "spectator" ) ) {
        ent->client->sess.sessionTeam = TEAM_SPECTATOR;
        ent->client->sess.spectatorState = SPECTATOR_FREE;
    } else if ( !Q_stricmp( sessionTeam, "allies" ) ||
                !Q_stricmp( sessionTeam, "red" ) ) {
        ent->client->sess.sessionTeam = TEAM_RED;
        ent->client->sess.spectatorState = SPECTATOR_NOT;
    } else if ( !Q_stricmp( sessionTeam, "axis" ) ||
                !Q_stricmp( sessionTeam, "blue" ) ) {
        ent->client->sess.sessionTeam = TEAM_BLUE;
        ent->client->sess.spectatorState = SPECTATOR_NOT;
    } else {
        ent->client->sess.sessionTeam = TEAM_FREE;
        ent->client->sess.spectatorState = SPECTATOR_NOT;
    }

    /* clients learn the team from the player's configstring */
    {
        int  clientNum = ent->client - level.clients;
        char info[ MAX_INFO_STRING ];

        /* the string starts without the backslash Info_SetValueForKey expects */
        info[0] = '\\';
        trap_GetConfigstring( CS_PLAYERS + clientNum, info + 1, sizeof( info ) - 1 );
        if ( info[1] == '\\' ) {
            memmove( info, info + 1, strlen( info + 1 ) + 1 );
        }
        if ( info[1] && atoi( Info_ValueForKey( info, "t" ) ) != ent->client->sess.sessionTeam ) {
            Info_SetValueForKey( info, "t", va( "%i", ent->client->sess.sessionTeam ) );
            trap_SetConfigstring( CS_PLAYERS + clientNum, info );
        }
    }
}

static gentity_t *G_Scr_GetEntityFromArg( gsc_Context *ctx, int arg )
{
    int type = gsc_get_type( ctx, arg );

    if ( type == GSC_TYPE_OBJECT ) {
        int obj = gsc_get_object( ctx, arg );
        if ( obj >= 0 ) {
            return (gentity_t *)gsc_object_get_userdata( ctx, obj );
        }
        return NULL;
    }

    if ( type == GSC_TYPE_INTEGER ) {
        int entNum = (int)gsc_get_int( ctx, arg );
        if ( entNum >= 0 && entNum < level.num_entities ) {
            return &g_entities[ entNum ];
        }
    }

    return NULL;
}

static char *G_Scr_CopyString( const char *src )
{
    size_t len;
    char  *dst;

    if ( !src ) {
        src = "";
    }

    len = strlen( src );
    dst = (char *)G_Alloc( (int)len + 1 );
    if ( !dst ) {
        return NULL;
    }

    memcpy( dst, src, len + 1 );
    return dst;
}

static qboolean G_Scr_GetEntityNum( const gentity_t *ent, int *outEntNum )
{
    int entNum;

    if ( !ent ) {
        return qfalse;
    }

    entNum = (int)( ent - g_entities );
    if ( entNum < 0 || entNum >= MAX_GENTITIES ) {
        return qfalse;
    }

    if ( outEntNum ) {
        *outEntNum = entNum;
    }
    return qtrue;
}

static void G_Scr_ClearEntityRuntimeState( int entNum )
{
    if ( entNum < 0 || entNum >= MAX_GENTITIES ) {
        return;
    }

    Com_Memset( &g_scrAttachStates[ entNum ], 0, sizeof( g_scrAttachStates[ entNum ] ) );
    g_scrViewModels[ entNum ][ 0 ] = '\0';
}

static G_ScrAttachState_t *G_Scr_GetAttachStateForSelf( gsc_Context *ctx, int *outEntNum )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int        entNum;

    if ( !G_Scr_GetEntityNum( ent, &entNum ) ) {
        return NULL;
    }

    if ( outEntNum ) {
        *outEntNum = entNum;
    }

    return &g_scrAttachStates[ entNum ];
}

static const char *G_Scr_GetOptionalStringArg( gsc_Context *ctx, int arg, const char *fallback )
{
    int type = gsc_get_type( ctx, arg );

    if ( type == GSC_TYPE_STRING || type == GSC_TYPE_INTERNED_STRING ) {
        return gsc_get_string( ctx, arg );
    }

    return fallback ? fallback : "";
}

static void G_Scr_GetEntityGlobalName( int entNum, char *name, int nameSize )
{
    if ( entNum >= 0 && entNum < MAX_CLIENTS ) {
        Com_sprintf( name, nameSize, "player_%d", entNum );
    } else {
        Com_sprintf( name, nameSize, "entity_%d", entNum );
    }
}

static void G_Scr_ClearGlobal( const char *name )
{
    gsc_add_int( g_scrCtx, 0 ); /* undefined-equivalent in this VM */
    gsc_set_global( g_scrCtx, name );
}

static qboolean G_Scr_SetObjectProxy( gsc_Context *ctx, int objIdx, gsc_Ref proxyRef )
{
    int topBefore;

    if ( !ctx || proxyRef == GSC_NOREF ) {
        return qfalse;
    }

    topBefore = gsc_top( ctx );
    gsc_push_ref( ctx, proxyRef );

    if ( gsc_top( ctx ) <= topBefore || gsc_type( ctx, -1 ) != GSC_TYPE_OBJECT ) {
        if ( gsc_top( ctx ) > topBefore ) {
            gsc_pop( ctx, 1 );
        }
        return qfalse;
    }

    gsc_object_set_proxy( ctx, objIdx, gsc_top( ctx ) - 1 );
    gsc_pop( ctx, 1 );
    return qtrue;
}

/* =========================================================================
   Map entity key/values

   Entities spawn before the script context exists, so each entity's spawn
   vars are kept here and applied whenever its script object is created.
   ========================================================================= */

/* "key\0value\0 ... \0" per entity, malloc'd; NULL if it has none */
static char *g_scrSpawnVars[ MAX_GENTITIES ];

#define G_SCR_MAX_KEY_TYPES 256

/* Numeric keys as declared by the game data; every other key is a string */
typedef struct {
    char     name[ 40 ];
    qboolean isFloat;
} G_ScrKeyType_t;

static G_ScrKeyType_t g_scrKeyTypes[ G_SCR_MAX_KEY_TYPES ];
static int            g_scrNumKeyTypes;

static void G_Scr_LoadKeyTypes( const char *path )
{
    static char  text[ 32768 ];
    fileHandle_t fh;
    int          len;
    char        *p;

    len = trap_FS_FOpenFile( path, &fh, FS_READ );
    if ( !fh ) {
        return;
    }
    if ( len <= 0 || len >= (int)sizeof( text ) ) {
        G_Printf( "GSC: ignoring %s (%d bytes)\n", path, len );
        trap_FS_FCloseFile( fh );
        return;
    }
    trap_FS_Read( text, len, fh );
    trap_FS_FCloseFile( fh );
    text[ len ] = '\0';

    p = text;
    while ( p && g_scrNumKeyTypes < G_SCR_MAX_KEY_TYPES ) {
        char     *token = COM_Parse( &p );
        qboolean  isFloat;

        if ( !token[0] ) {
            break;
        }
        isFloat = !Q_stricmp( token, "float" );
        if ( isFloat || !Q_stricmp( token, "int" ) ) {
            token = COM_ParseExt( &p, qfalse );
            if ( token[0] ) {
                G_ScrKeyType_t *type = &g_scrKeyTypes[ g_scrNumKeyTypes++ ];
                Q_strncpyz( type->name, token, sizeof( type->name ) );
                type->isFloat = isFloat;
            }
        }
        if ( p ) {
            SkipRestOfLine( &p );
        }
    }
}

static void G_Scr_ClearSpawnVars( int entNum )
{
    free( g_scrSpawnVars[ entNum ] );
    g_scrSpawnVars[ entNum ] = NULL;
}

static void G_Scr_StoreSpawnVars( int entNum )
{
    size_t size = 1;
    char  *out;
    int    i;

    G_Scr_ClearSpawnVars( entNum );

    for ( i = 0; i < level.numSpawnVars; i++ ) {
        size += strlen( level.spawnVars[i][0] ) + strlen( level.spawnVars[i][1] ) + 2;
    }

    out = (char *)malloc( size );
    if ( !out ) {
        return;
    }
    g_scrSpawnVars[ entNum ] = out;

    for ( i = 0; i < level.numSpawnVars; i++ ) {
        const char *key = level.spawnVars[i][0];
        const char *value = level.spawnVars[i][1];

        if ( !key[0] ) {
            continue;
        }
        strcpy( out, key );
        out += strlen( key ) + 1;
        strcpy( out, value );
        out += strlen( value ) + 1;
    }
    *out = '\0';
}

static void G_Scr_ApplySpawnVars( gsc_Context *ctx, int entObj, const gentity_t *ent, int entNum )
{
    /* These come from the gentity_t, see G_Scr_SetEntityObjectFields */
    static const char *engineFields[] = {
        "classname", "origin", "angles", "angle", "model", "targetname",
        "target", "spawnflags", NULL
    };
    const char *p;

    /* Scripts test spawnflags on entities whose map entry has none */
    gsc_add_int( ctx, ent->spawnflags );
    gsc_object_set_field( ctx, entObj, "spawnflags" );

    for ( p = g_scrSpawnVars[ entNum ]; p && *p; ) {
        const char *key = p;
        const char *value = key + strlen( key ) + 1;
        qboolean    skip = qfalse;
        int         k;

        p = value + strlen( value ) + 1;

        for ( k = 0; engineFields[k]; k++ ) {
            if ( !Q_stricmp( key, engineFields[k] ) ) {
                skip = qtrue;
                break;
            }
        }
        if ( skip ) {
            continue;
        }

        for ( k = 0; k < g_scrNumKeyTypes; k++ ) {
            if ( !Q_stricmp( key, g_scrKeyTypes[k].name ) ) {
                break;
            }
        }
        if ( k == g_scrNumKeyTypes ) {
            gsc_add_string( ctx, value );
        } else if ( g_scrKeyTypes[k].isFloat ) {
            gsc_add_float( ctx, atof( value ) );
        } else {
            gsc_add_int( ctx, atoi( value ) );
        }
        gsc_object_set_field( ctx, entObj, key );
    }
}

static void G_Scr_SetEntityObjectFields( gsc_Context *ctx, int entObj, gentity_t *ent )
{
    int entNum = -1;

    if ( !ent ) {
        return;
    }

    G_Scr_GetEntityNum( ent, &entNum );

    gsc_add_string( ctx, ent->classname ? ent->classname : "" );
    gsc_object_set_field( ctx, entObj, "classname" );
    gsc_add_string( ctx, ent->targetname ? ent->targetname : "" );
    gsc_object_set_field( ctx, entObj, "targetname" );
    gsc_add_string( ctx, ent->target ? ent->target : "" );
    gsc_object_set_field( ctx, entObj, "target" );
    gsc_add_string( ctx, ent->model ? ent->model : "" );
    gsc_object_set_field( ctx, entObj, "model" );

    gsc_add_vec3( ctx, ent->r.currentOrigin );
    gsc_object_set_field( ctx, entObj, "origin" );
    gsc_add_vec3( ctx, ent->s.angles );
    gsc_object_set_field( ctx, entObj, "angles" );

    gsc_add_int( ctx, entNum );
    gsc_object_set_field( ctx, entObj, "entitynum" );

    if ( ent->client ) {
        const char *sessionState;
        int         maxHealth;

        gsc_add_string( ctx, ent->client->pers.netname );
        gsc_object_set_field( ctx, entObj, "name" );

        gsc_object_get_field( ctx, entObj, "pers" );
        if ( gsc_type( ctx, -1 ) != GSC_TYPE_OBJECT ) {
            gsc_pop( ctx, 1 );
            gsc_add_object( ctx );
            gsc_object_set_field( ctx, entObj, "pers" );
        } else {
            gsc_pop( ctx, 1 );
        }

        sessionState = "dead";
        if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) {
            sessionState = "spectator";
        } else if ( ent->health > 0 ) {
            sessionState = "playing";
        }

        maxHealth = ent->client->pers.maxHealth;
        if ( maxHealth <= 0 ) {
            maxHealth = 100;
        }

        gsc_object_get_field( ctx, entObj, "sessionteam" );
        if ( gsc_type( ctx, -1 ) == GSC_TYPE_UNDEFINED ) {
            gsc_pop( ctx, 1 );
            gsc_add_string( ctx, G_Scr_TeamToString( ent->client->sess.sessionTeam ) );
            gsc_object_set_field( ctx, entObj, "sessionteam" );
        } else {
            gsc_pop( ctx, 1 );
        }

        gsc_object_get_field( ctx, entObj, "sessionstate" );
        if ( gsc_type( ctx, -1 ) == GSC_TYPE_UNDEFINED ) {
            gsc_pop( ctx, 1 );
            gsc_add_string( ctx, sessionState );
            gsc_object_set_field( ctx, entObj, "sessionstate" );
        } else {
            gsc_pop( ctx, 1 );
        }

        gsc_object_get_field( ctx, entObj, "spectatorclient" );
        if ( gsc_type( ctx, -1 ) == GSC_TYPE_UNDEFINED ) {
            gsc_pop( ctx, 1 );
            gsc_add_int( ctx, ent->client->sess.spectatorClient );
            gsc_object_set_field( ctx, entObj, "spectatorclient" );
        } else {
            gsc_pop( ctx, 1 );
        }

        gsc_object_get_field( ctx, entObj, "score" );
        if ( gsc_type( ctx, -1 ) == GSC_TYPE_UNDEFINED ) {
            gsc_pop( ctx, 1 );
            gsc_add_int( ctx, ent->client->ps.persistant[ PERS_SCORE ] );
            gsc_object_set_field( ctx, entObj, "score" );
        } else {
            gsc_pop( ctx, 1 );
        }

        gsc_object_get_field( ctx, entObj, "deaths" );
        if ( gsc_type( ctx, -1 ) == GSC_TYPE_UNDEFINED ) {
            gsc_pop( ctx, 1 );
            gsc_add_int( ctx, ent->client->ps.persistant[ PERS_KILLED ] );
            gsc_object_set_field( ctx, entObj, "deaths" );
        } else {
            gsc_pop( ctx, 1 );
        }

        gsc_object_get_field( ctx, entObj, "maxhealth" );
        if ( gsc_type( ctx, -1 ) == GSC_TYPE_UNDEFINED ) {
            gsc_pop( ctx, 1 );
            gsc_add_int( ctx, maxHealth );
            gsc_object_set_field( ctx, entObj, "maxhealth" );
        } else {
            gsc_pop( ctx, 1 );
        }

        gsc_object_get_field( ctx, entObj, "health" );
        if ( gsc_type( ctx, -1 ) == GSC_TYPE_UNDEFINED ) {
            gsc_pop( ctx, 1 );
            gsc_add_int( ctx, ent->health );
            gsc_object_set_field( ctx, entObj, "health" );
        } else {
            gsc_pop( ctx, 1 );
        }
    }
}

static void G_Scr_CreateEntityObject( gentity_t *ent, qboolean keepOnStack )
{
    char globalName[ 32 ];
    int  entObj;
    int  entNum;

    if ( !g_scrCtx || !ent || !G_Scr_GetEntityNum( ent, &entNum ) ) {
        return;
    }

    entObj = gsc_add_tagged_object( g_scrCtx, "#entity" );
    if ( entNum < MAX_CLIENTS ) {
        G_Scr_SetObjectProxy( g_scrCtx, entObj, g_scrPlayerProxyRef );
    } else {
        G_Scr_SetObjectProxy( g_scrCtx, entObj, g_scrEntityProxyRef );
    }
    gsc_object_set_userdata( g_scrCtx, entObj, ent );
    G_Scr_SetEntityObjectFields( g_scrCtx, entObj, ent );
    if ( entNum >= MAX_CLIENTS ) {
        G_Scr_ApplySpawnVars( g_scrCtx, entObj, ent, entNum );
    }

    if ( entNum < MAX_CLIENTS ) {
        /* release old ref if any, then take a new one */
        if ( g_scrPlayerRefs[ entNum ] != GSC_NOREF ) {
            gsc_unref( g_scrCtx, g_scrPlayerRefs[ entNum ] );
        }
        g_scrPlayerRefs[ entNum ] = gsc_ref( g_scrCtx, entObj );
    } else {
        g_scrEntityObjAlive[ entNum ] = qtrue;
    }

    G_Scr_GetEntityGlobalName( entNum, globalName, sizeof( globalName ) );
    gsc_set_global( g_scrCtx, globalName ); /* pops entObj */

    if ( keepOnStack ) {
        if ( entNum < MAX_CLIENTS && g_scrPlayerRefs[ entNum ] != GSC_NOREF ) {
            gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ entNum ] );
        } else {
            gsc_get_global( g_scrCtx, globalName );
        }
    }
}

static void G_Scr_PushEntityObject( gsc_Context *ctx, gentity_t *ent )
{
    char globalName[ 32 ];
    int  entObj;
    int  entNum;
    int clientNum;
    int topBefore;

    if ( !ent || !G_Scr_GetEntityNum( ent, &entNum ) ) {
        return;
    }

    if ( G_Scr_GetClientNumForEntity( ent, &clientNum ) &&
         g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
        topBefore = gsc_top( ctx );
        gsc_push_ref( ctx, g_scrPlayerRefs[ clientNum ] );
        if ( gsc_top( ctx ) > topBefore && gsc_type( ctx, -1 ) == GSC_TYPE_OBJECT ) {
            entObj = gsc_top( ctx ) - 1;
            gsc_object_set_userdata( ctx, entObj, ent );
            G_Scr_SetEntityObjectFields( ctx, entObj, ent );
            return;
        }
    }

    if ( entNum >= MAX_CLIENTS && g_scrEntityObjAlive[ entNum ] ) {
        topBefore = gsc_top( ctx );
        G_Scr_GetEntityGlobalName( entNum, globalName, sizeof( globalName ) );
        gsc_get_global( ctx, globalName );
        if ( gsc_top( ctx ) > topBefore && gsc_type( ctx, -1 ) == GSC_TYPE_OBJECT ) {
            entObj = gsc_top( ctx ) - 1;
            gsc_object_set_userdata( ctx, entObj, ent );
            G_Scr_SetEntityObjectFields( ctx, entObj, ent );
            return;
        }
        if ( gsc_top( ctx ) > topBefore ) {
            gsc_pop( ctx, 1 );
        }
        g_scrEntityObjAlive[ entNum ] = qfalse;
    }

    G_Scr_CreateEntityObject( ent, qtrue );
}

static G_ScrHudElem_t *G_Scr_Hud_Alloc( void )
{
    int i;

    for ( i = 0; i < G_SCR_MAX_HUDELEMS; i++ ) {
        G_ScrHudElem_t *hud = &g_scrHudElems[ i ];
        if ( hud->inuse ) {
            continue;
        }

        Com_Memset( hud, 0, sizeof( *hud ) );
        hud->inuse = qtrue;
        hud->id = i + 1;
        hud->scope = G_SCR_HUD_SCOPE_ALL;
        hud->owner = -1;
        hud->scale = 0.35f;
        hud->color[0] = 1.0f;
        hud->color[1] = 1.0f;
        hud->color[2] = 1.0f;
        hud->color[3] = 1.0f;
        return hud;
    }

    return NULL;
}

static void G_Scr_PushHudElemObject( gsc_Context *ctx, G_ScrHudScope_t scope, int owner )
{
    float          white[3] = { 1.0f, 1.0f, 1.0f };
    G_ScrHudElem_t *hud;
    int            obj;

    hud = G_Scr_Hud_Alloc();

    obj = gsc_add_tagged_object( ctx, "#hudelem" );
    G_Scr_SetObjectProxy( ctx, obj, g_scrHudElemProxyRef );

    if ( hud ) {
        hud->scope = scope;
        hud->owner = owner;
        gsc_object_set_userdata( ctx, obj,
            (void *)(intptr_t)G_HudHandle( g_scrHudElemUses, hud->id - 1 ) );
    } else {
        /* Safe fallback: still return an object so scripts don't crash on field writes. */
        gsc_object_set_userdata( ctx, obj, NULL );
    }

    gsc_add_float( ctx, hud ? hud->x : 0.0f );
    gsc_object_set_field( ctx, obj, "x" );
    gsc_add_float( ctx, hud ? hud->y : 0.0f );
    gsc_object_set_field( ctx, obj, "y" );
    gsc_add_float( ctx, hud ? hud->scale : 0.35f );
    gsc_object_set_field( ctx, obj, "fontscale" );
    gsc_add_vec3( ctx, white );
    gsc_object_set_field( ctx, obj, "color" );
    gsc_add_float( ctx, hud ? hud->color[3] : 1.0f );
    gsc_object_set_field( ctx, obj, "alpha" );
}

static int G_Scr_NoopReturn0( gsc_Context *ctx )
{
    (void)ctx;
    return 0;
}

static int G_Scr_NoopReturn1( gsc_Context *ctx )
{
    (void)ctx;
    gsc_add_int( ctx, 1 );
    return 1;
}

static int G_Scr_NoopFalse( gsc_Context *ctx )
{
    (void)ctx;
    gsc_add_bool( ctx, qfalse );
    return 1;
}

static int G_Scr_NoopNoneString( gsc_Context *ctx )
{
    (void)ctx;
    gsc_add_string( ctx, "none" );
    return 1;
}

static int G_Scr_NoopZero( gsc_Context *ctx )
{
    (void)ctx;
    gsc_add_int( ctx, 0 );
    return 1;
}

static qboolean G_Scr_ShouldAutoMenuResponse( void )
{
    char value[ 16 ];

    trap_Cvar_VariableStringBuffer( "scr_menu_autoresponse", value, sizeof( value ) );
    if ( !value[0] ) {
        trap_Cvar_Set( "scr_menu_autoresponse", "1" );
        return qtrue;
    }

    return atoi( value ) != 0;
}

static qboolean G_Scr_GetDefaultWeaponForMenu( const char *menu, char *out, int outSize )
{
    if ( !menu || !menu[0] ) {
        return qfalse;
    }

    if ( Q_stristr( menu, "american" ) ) {
        Q_strncpyz( out, "m1carbine_mp", outSize );
        return qtrue;
    }

    if ( Q_stristr( menu, "british" ) ) {
        Q_strncpyz( out, "enfield_mp", outSize );
        return qtrue;
    }

    if ( Q_stristr( menu, "russian" ) ) {
        Q_strncpyz( out, "mosin_nagant_mp", outSize );
        return qtrue;
    }

    if ( Q_stristr( menu, "german" ) ) {
        Q_strncpyz( out, "kar98k_mp", outSize );
        return qtrue;
    }

    return qfalse;
}

static qboolean G_Scr_GetAutoMenuResponse( const char *menu, char *out, int outSize )
{
    if ( !menu || !menu[0] ) {
        return qfalse;
    }

    if ( !Q_stricmpn( menu, "serverinfo_", 11 ) ) {
        Q_strncpyz( out, "close", outSize );
        return qtrue;
    }

    if ( !Q_stricmpn( menu, "team_", 5 ) ) {
        Q_strncpyz( out, "autoassign", outSize );
        return qtrue;
    }

    if ( !Q_stricmpn( menu, "weapon_", 7 ) ) {
        return G_Scr_GetDefaultWeaponForMenu( menu, out, outSize );
    }

    return qfalse;
}

static void G_Scr_ApplyPlayerSessionFromObject( gsc_Context *ctx, gentity_t *ent )
{
    const char *sessionTeam;
    const char *sessionState;
    int         selfObj;

    if ( !ctx || !ent || !ent->client ) {
        return;
    }

    selfObj = gsc_get_object( ctx, -1 );
    if ( selfObj < 0 ) {
        return;
    }

    gsc_object_get_field( ctx, selfObj, "sessionteam" );
    if ( gsc_type( ctx, -1 ) == GSC_TYPE_STRING ||
         gsc_type( ctx, -1 ) == GSC_TYPE_INTERNED_STRING ) {
        sessionTeam = gsc_to_string( ctx, -1 );
        if ( sessionTeam ) {
            G_Scr_SetClientSessionTeam( ent, sessionTeam );
        }
    }
    gsc_pop( ctx, 1 );

    /* sessionstate: CoD1 scripts set "playing"/"spectator"/"dead" to
       control the player's movement type and spectator state. */
    gsc_object_get_field( ctx, selfObj, "sessionstate" );
    if ( gsc_type( ctx, -1 ) == GSC_TYPE_STRING ||
         gsc_type( ctx, -1 ) == GSC_TYPE_INTERNED_STRING ) {
        sessionState = gsc_to_string( ctx, -1 );
        if ( sessionState ) {
            if ( !Q_stricmp( sessionState, "playing" ) ) {
                ent->client->ps.pm_type = PM_NORMAL;
                ent->client->sess.spectatorState = SPECTATOR_NOT;
                /* If team is still spectator, move to TEAM_FREE so they
                   can actually play (script should set sessionteam first). */
                if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) {
                    ent->client->sess.sessionTeam = TEAM_FREE;
                }
            } else if ( !Q_stricmp( sessionState, "spectator" ) ) {
                ent->client->ps.pm_type = PM_SPECTATOR;
                ent->client->sess.spectatorState = SPECTATOR_FREE;
                ent->client->sess.sessionTeam = TEAM_SPECTATOR;
            } else if ( !Q_stricmp( sessionState, "dead" ) ) {
                ent->client->ps.pm_type = PM_DEAD;
                ent->client->sess.spectatorState = SPECTATOR_NOT;
            }
        }
    }
    gsc_pop( ctx, 1 );

    gsc_object_get_field( ctx, selfObj, "spectatorclient" );
    if ( gsc_type( ctx, -1 ) == GSC_TYPE_INTEGER ||
         gsc_type( ctx, -1 ) == GSC_TYPE_FLOAT ) {
        ent->client->sess.spectatorClient = (int)gsc_to_int( ctx, -1 );
    }
    gsc_pop( ctx, 1 );
}

static qboolean G_Scr_ClassnameMatches( const char *wanted, const char *actual )
{
    if ( !wanted || !wanted[0] || !actual || !actual[0] ) {
        return qfalse;
    }

    if ( !Q_stricmp( wanted, actual ) ) {
        return qtrue;
    }

    /*
     * CoD MP spawn entities are remapped to Q3 spawn classes by the gamecode.
     * Keep script lookups working by aliasing CoD class requests.
     */
    if ( !Q_stricmp( actual, "info_player_deathmatch" ) &&
         !Q_stricmpn( wanted, "mp_", 3 ) &&
         Q_stristr( wanted, "_spawn" ) ) {
        return qtrue;
    }

    if ( !Q_stricmp( actual, "info_player_intermission" ) &&
         !Q_stricmpn( wanted, "mp_", 3 ) &&
         Q_stristr( wanted, "intermission" ) ) {
        return qtrue;
    }

    return qfalse;
}

static qboolean G_Scr_EntityMatchesFilter( gentity_t *ent, const char *value, const char *key )
{
    if ( !ent || !ent->inuse || !value || !value[0] ) {
        return qfalse;
    }

    if ( !key || !key[0] || !Q_stricmp( key, "classname" ) ) {
        return G_Scr_ClassnameMatches( value, ent->classname );
    }

    if ( !Q_stricmp( key, "targetname" ) ) {
        return ent->targetname && !Q_stricmp( ent->targetname, value );
    }

    if ( !Q_stricmp( key, "target" ) ) {
        return ent->target && !Q_stricmp( ent->target, value );
    }

    if ( !Q_stricmp( key, "model" ) ) {
        return ent->model && !Q_stricmp( ent->model, value );
    }

    /* Arbitrary field: look it up on the entity's GSC object */
    {
        int  entNum;
        char globalName[ 32 ];
        int  topBefore;
        qboolean match = qfalse;

        if ( g_scrCtx && G_Scr_GetEntityNum( ent, &entNum ) ) {
            G_Scr_GetEntityGlobalName( entNum, globalName, sizeof( globalName ) );
            topBefore = gsc_top( g_scrCtx );
            gsc_get_global( g_scrCtx, globalName );
            if ( gsc_top( g_scrCtx ) > topBefore &&
                 gsc_type( g_scrCtx, -1 ) == GSC_TYPE_OBJECT ) {
                int entObjIdx = gsc_top( g_scrCtx ) - 1;
                int top2 = gsc_top( g_scrCtx );
                gsc_object_get_field( g_scrCtx, entObjIdx, key );
                if ( gsc_top( g_scrCtx ) > top2 ) {
                    int t = gsc_type( g_scrCtx, -1 );
                    if ( t == GSC_TYPE_STRING || t == GSC_TYPE_INTERNED_STRING ) {
                        const char *fv = gsc_to_string( g_scrCtx, -1 );
                        match = ( fv && !Q_stricmp( fv, value ) );
                    }
                    gsc_pop( g_scrCtx, 1 );
                }
            }
            if ( gsc_top( g_scrCtx ) > topBefore )
                gsc_pop( g_scrCtx, gsc_top( g_scrCtx ) - topBefore );
        }
        return match;
    }
}

/* A spectating or dead player is not alive, whatever its health says */
static qboolean G_Scr_EntityIsAlive( const gentity_t *ent )
{
    if ( !ent || ent->health <= 0 ) {
        return qfalse;
    }
    if ( ent->client ) {
        return ent->client->sess.sessionTeam != TEAM_SPECTATOR &&
               ent->client->ps.pm_type != PM_SPECTATOR &&
               ent->client->ps.pm_type != PM_DEAD;
    }
    return qtrue;
}

static int GScr_Meth_GetName( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent || !ent->client ) {
        gsc_add_string( ctx, "" );
        return 1;
    }
    gsc_add_string( ctx, ent->client->pers.netname );
    return 1;
}

/* Where an entity was when it was freed. The other threads waiting on it may
   still ask, as mp_foy's bell tower does once the exploder deletes its trigger. */
static vec3_t g_scrFreedOrigin[ MAX_GENTITIES ];

static int GScr_Meth_GetTurretHeat( gsc_Context *ctx )
{
    gsc_add_float( ctx, G_TurretHeat( G_Scr_GetSelf( ctx ) ) );
    return 1;
}

static int GScr_Meth_GetTurretOverheating( gsc_Context *ctx )
{
    gsc_add_bool( ctx, G_TurretOverheating( G_Scr_GetSelf( ctx ) ) );
    return 1;
}

static int GScr_Meth_GetOrigin( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent ) {
        float zero[3] = { 0.0f, 0.0f, 0.0f };
        gsc_add_vec3( ctx, zero );
        return 1;
    }
    gsc_add_vec3( ctx, ent->inuse ? ent->r.currentOrigin : g_scrFreedOrigin[ ent - g_entities ] );
    return 1;
}

/* =========================================================================
   Script movers: moveTo, rotateTo and their kin
   ========================================================================= */

static gMove_t g_scrMoves[ MAX_GENTITIES ];
static gMove_t g_scrTurns[ MAX_GENTITIES ];

static void G_Scr_NotifyEntity( gentity_t *ent, const char *eventName );

/* Riders are not carried and nothing blocks a move. */
static void G_Scr_RunMoves( void )
{
    int       i;
    qboolean  moved, turned;
    vec3_t    v;
    gentity_t *ent;

    for ( i = 0; i < level.num_entities; i++ ) {
        ent = &g_entities[ i ];
        if ( !ent->inuse || ( !g_scrMoves[ i ].active && !g_scrTurns[ i ].active ) ) {
            continue;
        }
        moved = turned = qfalse;
        if ( g_scrMoves[ i ].active ) {
            moved = G_MoveRun( &g_scrMoves[ i ], level.time, v );
            G_SetOrigin( ent, v );
            if ( !moved ) {
                ent->s.pos.trType = TR_INTERPOLATE;    /* the clients smooth it */
            }
        }
        if ( g_scrTurns[ i ].active ) {
            turned = G_MoveRun( &g_scrTurns[ i ], level.time, v );
            VectorCopy( v, ent->s.angles );
            VectorCopy( v, ent->s.apos.trBase );
            VectorCopy( v, ent->r.currentAngles );
            ent->s.apos.trType = turned ? TR_STATIONARY : TR_INTERPOLATE;
        }
        trap_LinkEntity( ent );
        if ( moved ) {
            G_Scr_NotifyEntity( ent, "movedone" );
        }
        if ( turned ) {
            G_Scr_NotifyEntity( ent, "rotatedone" );
        }
    }
}

static float G_Scr_OptionalFloat( gsc_Context *ctx, int arg )
{
    return gsc_numargs( ctx ) > arg ? gsc_get_float( ctx, arg ) : 0;
}

/* (target, seconds [, speed up seconds, slow down seconds]) */
static int GScr_Meth_MoveTo( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    vec3_t    to;

    if ( !ent || ent->client || gsc_numargs( ctx ) < 2 ) {
        return 0;
    }
    gsc_get_vec3( ctx, 0, to );
    G_MoveTo( &g_scrMoves[ ent - g_entities ], ent->r.currentOrigin, to, gsc_get_float( ctx, 1 ),
              G_Scr_OptionalFloat( ctx, 2 ), G_Scr_OptionalFloat( ctx, 3 ), level.time );
    return 0;
}

/* (velocity, seconds) */
static int GScr_Meth_MoveGravity( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    vec3_t    velocity;

    if ( !ent || ent->client || gsc_numargs( ctx ) < 2 ) {
        return 0;
    }
    gsc_get_vec3( ctx, 0, velocity );
    G_MoveGravity( &g_scrMoves[ ent - g_entities ], ent->r.currentOrigin, velocity,
                   gsc_get_float( ctx, 1 ), level.time );
    return 0;
}

static void G_Scr_Turn( gsc_Context *ctx, gentity_t *ent, const vec3_t to )
{
    G_MoveTo( &g_scrTurns[ ent - g_entities ], ent->r.currentAngles, to, gsc_get_float( ctx, 1 ),
              G_Scr_OptionalFloat( ctx, 2 ), G_Scr_OptionalFloat( ctx, 3 ), level.time );
}

/* (angles, seconds [, speed up seconds, slow down seconds]) */
static int GScr_Meth_RotateTo( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    vec3_t    to;

    if ( ent && !ent->client && gsc_numargs( ctx ) >= 2 ) {
        gsc_get_vec3( ctx, 0, to );
        G_Scr_Turn( ctx, ent, to );
    }
    return 0;
}

/* (degrees, seconds [, speed up seconds, slow down seconds]) */
static int G_Scr_RotateAxis( gsc_Context *ctx, int axis )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    vec3_t    to;

    if ( ent && !ent->client && gsc_numargs( ctx ) >= 2 ) {
        VectorCopy( ent->r.currentAngles, to );
        to[ axis ] += gsc_get_float( ctx, 0 );
        G_Scr_Turn( ctx, ent, to );
    }
    return 0;
}

static int GScr_Meth_RotatePitch( gsc_Context *ctx ) { return G_Scr_RotateAxis( ctx, PITCH ); }
static int GScr_Meth_RotateYaw( gsc_Context *ctx )   { return G_Scr_RotateAxis( ctx, YAW ); }
static int GScr_Meth_RotateRoll( gsc_Context *ctx )  { return G_Scr_RotateAxis( ctx, ROLL ); }

/* (degrees per second on each axis, seconds) */
static int GScr_Meth_RotateVelocity( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    vec3_t    velocity, to;

    if ( ent && !ent->client && gsc_numargs( ctx ) >= 2 ) {
        gsc_get_vec3( ctx, 0, velocity );
        VectorMA( ent->r.currentAngles, gsc_get_float( ctx, 1 ), velocity, to );
        G_Scr_Turn( ctx, ent, to );
    }
    return 0;
}

static int GScr_Meth_SetOrigin( gsc_Context *ctx )
{
    float     v[3];
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent ) {
        return 0;
    }
    gsc_get_vec3( ctx, 0, v );
    if ( ent->client ) {
        VectorCopy( v, ent->client->ps.origin );
    }
    G_SetOrigin( ent, v );
    return 0;
}

static int GScr_Meth_GetHealth( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_int( ctx, ent ? ent->health : 0 );
    return 1;
}

static int GScr_Meth_SetHealth( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent ) {
        return 0;
    }
    ent->health = (int)gsc_get_int( ctx, 0 );
    if ( ent->client ) {
        ent->client->ps.stats[ STAT_HEALTH ] = ent->health;
    }
    return 0;
}

static int GScr_Meth_GetTeam( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent || !ent->client ) {
        gsc_add_string( ctx, "spectator" );
        return 1;
    }
    gsc_add_string( ctx, G_Scr_TeamToString( ent->client->sess.sessionTeam ) );
    return 1;
}

static void G_Scr_SetSelfFieldInt( gsc_Context *ctx, const char *field, int value )
{
    int selfObj;

    if ( !ctx || !field || !field[0] ) {
        return;
    }

    selfObj = gsc_get_object( ctx, -1 );
    if ( selfObj < 0 ) {
        return;
    }

    gsc_add_int( ctx, value );
    gsc_object_set_field( ctx, selfObj, field );
}

static void G_Scr_SetSelfFieldString( gsc_Context *ctx, const char *field, const char *value )
{
    int selfObj;

    if ( !ctx || !field || !field[0] ) {
        return;
    }

    selfObj = gsc_get_object( ctx, -1 );
    if ( selfObj < 0 ) {
        return;
    }

    gsc_add_string( ctx, value ? value : "" );
    gsc_object_set_field( ctx, selfObj, field );
}

static void G_Scr_SetSelfFieldVec3( gsc_Context *ctx, const char *field, const float v[3] )
{
    int selfObj;
    float vec[3];

    if ( !ctx || !field || !field[0] || !v ) {
        return;
    }

    selfObj = gsc_get_object( ctx, -1 );
    if ( selfObj < 0 ) {
        return;
    }

    vec[0] = v[0];
    vec[1] = v[1];
    vec[2] = v[2];
    gsc_add_vec3( ctx, vec );
    gsc_object_set_field( ctx, selfObj, field );
}

static int GScr_Field_GetAngles( gsc_Context *ctx )
{
    float     zero[3] = { 0.0f, 0.0f, 0.0f };
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( !ent ) {
        gsc_add_vec3( ctx, zero );
        return 1;
    }

    gsc_add_vec3( ctx, ent->s.angles );
    return 1;
}

static int GScr_Field_SetAngles( gsc_Context *ctx )
{
    vec3_t     angles;
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( !ent ) {
        return 0;
    }

    gsc_get_vec3( ctx, 0, angles );
    if ( ent->client ) {
        SetClientViewAngle( ent, angles );
    } else {
        VectorCopy( angles, ent->s.angles );
        VectorCopy( angles, ent->s.apos.trBase );
        VectorCopy( angles, ent->r.currentAngles );
        trap_LinkEntity( ent );
    }

    G_Scr_SetSelfFieldVec3( ctx, "angles", angles );
    return 0;
}

/* A string field a script set on a player, such as statusicon; "" when unset. */
void G_Scr_ClientString( int clientNum, const char *field, char *out, int outSize )
{
    int top;

    out[0] = '\0';
    if ( !g_scrCtx ) {
        return;
    }
    top = gsc_top( g_scrCtx );
    G_Scr_PushEntityObject( g_scrCtx, &g_entities[ clientNum ] );
    if ( gsc_top( g_scrCtx ) > top && gsc_type( g_scrCtx, -1 ) == GSC_TYPE_OBJECT ) {
        gsc_object_get_field( g_scrCtx, gsc_top( g_scrCtx ) - 1, field );
        if ( gsc_type( g_scrCtx, -1 ) == GSC_TYPE_STRING ||
             gsc_type( g_scrCtx, -1 ) == GSC_TYPE_INTERNED_STRING ) {
            Q_strncpyz( out, gsc_to_string( g_scrCtx, -1 ), outSize );
        }
    }
    if ( gsc_top( g_scrCtx ) > top ) {
        gsc_pop( g_scrCtx, gsc_top( g_scrCtx ) - top );
    }
}

// the player's headicon and headiconteam, for entityState_t.generic1
int G_Scr_HeadIcon( int clientNum )
{
    char icon[MAX_QPATH], team[16];

    G_Scr_ClientString( clientNum, "headicon", icon, sizeof( icon ) );
    if ( !icon[0] ) {
        return 0;
    }
    G_Scr_ClientString( clientNum, "headiconteam", team, sizeof( team ) );
    return BG_PackHeadIcon( G_FindConfigstringIndex( icon, CS_HEADICONS, MAX_HEADICONS, qfalse ), team );
}

static int GScr_Field_GetScore( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int score = 0;

    if ( ent && ent->client ) {
        score = ent->client->ps.persistant[ PERS_SCORE ];
    }
    gsc_add_int( ctx, score );
    return 1;
}

static int GScr_Field_SetScore( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int score = G_Scr_GetIntArg( ctx, 0, 0 );

    if ( ent && ent->client ) {
        ent->client->ps.persistant[ PERS_SCORE ] = score;
    }
    G_Scr_SetSelfFieldInt( ctx, "score", score );
    return 0;
}

static int GScr_Field_GetDeaths( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int deaths = 0;

    if ( ent && ent->client ) {
        deaths = ent->client->ps.persistant[ PERS_KILLED ];
    }
    gsc_add_int( ctx, deaths );
    return 1;
}

static int GScr_Field_SetDeaths( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int deaths = G_Scr_GetIntArg( ctx, 0, 0 );

    if ( ent && ent->client ) {
        ent->client->ps.persistant[ PERS_KILLED ] = deaths;
    }
    G_Scr_SetSelfFieldInt( ctx, "deaths", deaths );
    return 0;
}

static int GScr_Field_GetMaxHealth( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int maxHealth = 100;

    if ( ent && ent->client && ent->client->pers.maxHealth > 0 ) {
        maxHealth = ent->client->pers.maxHealth;
    }
    gsc_add_int( ctx, maxHealth );
    return 1;
}

static int GScr_Field_SetMaxHealth( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int maxHealth = G_Scr_GetIntArg( ctx, 0, 100 );

    if ( maxHealth <= 0 ) {
        maxHealth = 100;
    }

    if ( ent && ent->client ) {
        ent->client->pers.maxHealth = maxHealth;
        ent->client->ps.stats[ STAT_MAX_HEALTH ] = maxHealth;
        if ( ent->health > maxHealth ) {
            ent->health = maxHealth;
            ent->client->ps.stats[ STAT_HEALTH ] = maxHealth;
        }
    }

    G_Scr_SetSelfFieldInt( ctx, "maxhealth", maxHealth );
    return 0;
}

static int GScr_Field_GetSessionTeam( gsc_Context *ctx )
{
    return GScr_Meth_GetTeam( ctx );
}

static int GScr_Field_SetSessionTeam( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    const char *sessionTeam = gsc_get_string( ctx, 0 );

    if ( !sessionTeam ) {
        sessionTeam = "none";
    }

    if ( ent && ent->client ) {
        G_Scr_SetClientSessionTeam( ent, sessionTeam );
        sessionTeam = G_Scr_TeamToString( ent->client->sess.sessionTeam );
    }

    G_Scr_SetSelfFieldString( ctx, "sessionteam", sessionTeam );
    return 0;
}

static int GScr_Field_GetSessionState( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    const char *state = "dead";

    if ( ent && ent->client ) {
        if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ||
             ent->client->ps.pm_type == PM_SPECTATOR ) {
            state = "spectator";
        } else if ( ent->health > 0 ) {
            state = "playing";
        }
    }

    gsc_add_string( ctx, state );
    return 1;
}

static int GScr_Field_SetSessionState( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    const char *sessionState = gsc_get_string( ctx, 0 );

    if ( !sessionState ) {
        sessionState = "spectator";
    }

    if ( ent && ent->client ) {
        ent->client->sess.scrIntermission = !Q_stricmp( sessionState, "intermission" );

        if ( ent->client->sess.scrIntermission ) {
            ent->client->ps.pm_type = PM_INTERMISSION;
            VectorClear( ent->client->ps.velocity );
        } else if ( !Q_stricmp( sessionState, "playing" ) ) {
            ent->client->ps.pm_type = PM_NORMAL;
            ent->client->sess.spectatorState = SPECTATOR_NOT;
            if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) {
                ent->client->sess.sessionTeam = TEAM_FREE;
            }
        } else if ( !Q_stricmp( sessionState, "spectator" ) ) {
            ent->client->ps.pm_type = PM_SPECTATOR;
            ent->client->sess.spectatorState = SPECTATOR_FREE;
            ent->client->sess.sessionTeam = TEAM_SPECTATOR;
        } else if ( !Q_stricmp( sessionState, "dead" ) ) {
            ent->client->ps.pm_type = PM_DEAD;
            ent->client->sess.spectatorState = SPECTATOR_NOT;
        }
    }

    G_Scr_SetSelfFieldString( ctx, "sessionstate", sessionState );
    return 0;
}

static int GScr_Field_GetSpectatorClient( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int spectatorClient = -1;

    if ( ent && ent->client ) {
        spectatorClient = ent->client->sess.spectatorClient;
    }

    gsc_add_int( ctx, spectatorClient );
    return 1;
}

static int GScr_Field_SetSpectatorClient( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int spectatorClient = G_Scr_GetIntArg( ctx, 0, -1 );

    if ( ent && ent->client ) {
        ent->client->sess.spectatorClient = spectatorClient;
    }

    G_Scr_SetSelfFieldInt( ctx, "spectatorclient", spectatorClient );
    return 0;
}

static int GScr_Meth_GetClientNum( gsc_Context *ctx )
{
    int clientNum;
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( G_Scr_GetClientNumForEntity( ent, &clientNum ) ) {
        gsc_add_int( ctx, clientNum );
    } else {
        gsc_add_int( ctx, ent ? ent->s.number : -1 );
    }
    return 1;
}

static int GScr_Meth_GetEntityNumber( gsc_Context *ctx )
{
    return GScr_Meth_GetClientNum( ctx );
}

static int GScr_Meth_GetGuid( gsc_Context *ctx )
{
    int clientNum;
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( !G_Scr_GetClientNumForEntity( ent, &clientNum ) ) {
        gsc_add_int( ctx, -1 );
        return 1;
    }

    /*
     * ioq3 does not expose CoD-style integer GUIDs in gamecode.
     * Return stable client slot as best-effort compatibility value.
     */
    gsc_add_int( ctx, clientNum );
    return 1;
}

static int GScr_Meth_IsPlayer( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_bool( ctx, ent && ent->client &&
                  ent->client->pers.connected != CON_DISCONNECTED );
    return 1;
}

static int GScr_Meth_IsAlive( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_bool( ctx, G_Scr_EntityIsAlive( ent ) );
    return 1;
}

/* self spawn() — respawn the player at a spawn point */
static int GScr_Meth_Spawn( gsc_Context *ctx )
{
    vec3_t spawnOrigin;
    vec3_t spawnAngles;
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent && ent->client &&
         ent->client->pers.connected == CON_CONNECTED ) {
        G_Scr_ApplyPlayerSessionFromObject( ctx, ent );
        ClientSpawn( ent );
        if ( gsc_numargs( ctx ) >= 2 &&
             gsc_get_type( ctx, 0 ) == GSC_TYPE_VECTOR &&
             gsc_get_type( ctx, 1 ) == GSC_TYPE_VECTOR ) {
            gsc_get_vec3( ctx, 0, spawnOrigin );
            gsc_get_vec3( ctx, 1, spawnAngles );
            G_PlacePlayer( ent, spawnOrigin, spawnAngles );
        }
    }
    return 0;
}

/* self suicide() */
static int GScr_Meth_Suicide( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent && ent->client && ent->health > 0 ) {
        G_Damage( ent, ent, ent, NULL, NULL,
                  ent->health + 1, DAMAGE_NO_PROTECTION, MOD_SUICIDE );
    }
    return 0;
}

/* CoD map setup helper used by gametype scripts on spawnpoint entities. */
static int GScr_Meth_PlaceSpawnpoint( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent ) {
        return 0;
    }

    if ( !G_PlaceSpawnpoint( ent->s.origin, ent->s.number, MASK_PLAYERSOLID,
                             &ent->s.groundEntityNum ) ) {
        G_Printf( "WARNING: spawn point at %s is in solid\n", vtos( ent->s.origin ) );
    }
    G_SetOrigin( ent, ent->s.origin );
    trap_LinkEntity( ent );
    return 0;
}

static int GScr_Meth_SetTakeDamage( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( ent && !ent->client && gsc_numargs( ctx ) > 0 ) {
        ent->takedamage = G_Scr_GetIntArg( ctx, 0, gsc_get_bool( ctx, 0 ) ) != 0;
    }
    return 0;
}

static int GScr_Meth_Delete( gsc_Context *ctx )
{
    int entNum;
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent ) {
        return 0;
    }

    entNum = (int)( ent - g_entities );
    if ( entNum >= MAX_CLIENTS && ent->inuse ) {
        G_FreeEntity( ent );
    }
    return 0;
}

static int GScr_Meth_Hide( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent ) {
        ent->r.svFlags |= SVF_NOCLIENT;
        trap_LinkEntity( ent );
    }
    return 0;
}

static int GScr_Meth_Show( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent ) {
        ent->r.svFlags &= ~SVF_NOCLIENT;
        trap_LinkEntity( ent );
    }
    return 0;
}

static int GScr_Meth_Unlink( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent ) {
        trap_UnlinkEntity( ent );
    }
    return 0;
}

static int GScr_Meth_NotSolid( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent ) {
        ent->r.contents = 0;
        ent->clipmask = 0;
        trap_LinkEntity( ent );
    }
    return 0;
}

static int GScr_Meth_Solid( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent ) {
        ent->r.contents = CONTENTS_SOLID;
        ent->clipmask = MASK_SOLID;
        trap_LinkEntity( ent );
    }
    return 0;
}

static void G_Scr_BuildMessage( gsc_Context *ctx, char *buffer, int bufferSize );

/* trigger setHintString( &"STRING", ... ): the words of its use prompt */
static int GScr_Meth_SetHintString( gsc_Context *ctx )
{
    char       msg[ 256 ];
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( ent ) {
        G_Scr_BuildMessage( ctx, msg, sizeof( msg ) );
        ent->hintString = msg[ 0 ] ? G_Scr_CopyString( msg ) : NULL;
    }
    return 0;
}

/* trigger setCursorHint( "HINT_ACTIVATE" ): the hand is the only icon drawn */
static int GScr_Meth_SetCursorHint( gsc_Context *ctx )
{
    return 0;
}

static int GScr_Meth_SetModel( gsc_Context *ctx )
{
    const char *model = gsc_get_string( ctx, 0 );
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( !ent || !model || !model[0] ) {
        return 0;
    }

    ent->model = G_Scr_CopyString( model );
    if ( model[0] == '*' ) {
        trap_SetBrushModel( ent, model );
    } else {
        G_Scr_SetModelState( &ent->s, ent->client != NULL, ent->model );
    }
    G_SetModelCollision( ent );
    trap_LinkEntity( ent );
    return 0;
}

static int GScr_Meth_IsTouching( gsc_Context *ctx )
{
    gentity_t *self = G_Scr_GetSelf( ctx );
    gentity_t *other = G_Scr_GetEntityFromArg( ctx, 0 );
    gsc_add_bool( ctx,
                  self && other &&
                  BoundsIntersect( self->r.absmin, self->r.absmax,
                                   other->r.absmin, other->r.absmax ) );
    return 1;
}

static int GScr_Meth_SetClientCvar( gsc_Context *ctx )
{
    int         clientNum;
    const char *name;
    const char *value;
    gentity_t  *ent = G_Scr_GetSelf( ctx );

    if ( !ent || !ent->client || !G_Scr_GetClientNumForEntity( ent, &clientNum ) ) {
        return 0;
    }

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }

    name = gsc_get_string( ctx, 0 );
    value = gsc_get_string( ctx, 1 );
    if ( !name || !name[0] || !value ) {
        return 0;
    }

    trap_SendServerCommand( clientNum,
                            va( "scr_setcvar \"%s\" \"%s\"", name, value ) );
    return 0;
}

#ifdef STANDALONE
/* Look up a precached menu name's configstring index (0-based).
   Returns -1 if the menu was not precached. */
static int G_Scr_GetMenuIndex( const char *menuName )
{
    char existing[ MAX_QPATH ];
    int i;

    if ( !menuName || !menuName[0] ) return -1;

    for ( i = 0; i < MAX_SCRIPT_MENUS; i++ ) {
        trap_GetConfigstring( CS_SCRIPT_MENUS + i, existing, sizeof( existing ) );
        if ( existing[0] && !Q_stricmp( existing, menuName ) ) {
            return i;
        }
    }
    return -1;
}
#endif

static int GScr_Meth_OpenMenu( gsc_Context *ctx )
{
    int         clientNum;
    const char *menuName;
    gentity_t  *ent = G_Scr_GetSelf( ctx );

    if ( !ent || !ent->client || !G_Scr_GetClientNumForEntity( ent, &clientNum ) ) {
        gsc_add_int( ctx, 0 );
        return 1;
    }

    if ( gsc_numargs( ctx ) < 1 ) {
        gsc_add_int( ctx, 0 );
        return 1;
    }

    menuName = gsc_get_string( ctx, 0 );
    if ( !menuName || !menuName[0] ) {
        gsc_add_int( ctx, 0 );
        return 1;
    }

#ifdef STANDALONE
    {
        int menuIdx = G_Scr_GetMenuIndex( menuName );
        if ( menuIdx >= 0 ) {
            trap_SendServerCommand( clientNum, va( "t %d", menuIdx ) );
        } else {
            trap_SendServerCommand( clientNum, va( "t %s", menuName ) );
        }
    }
#else
    trap_SendServerCommand( clientNum, va( "scr_menu open \"%s\"", menuName ) );
#endif

    gsc_add_int( ctx, 1 );
    return 1;
}

static int GScr_Meth_CloseMenu( gsc_Context *ctx )
{
    int        clientNum;
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( ent && ent->client && G_Scr_GetClientNumForEntity( ent, &clientNum ) ) {
        trap_SendServerCommand( clientNum, "u" );
    }
    return 0;
}

static int GScr_Meth_CloseInGameMenu( gsc_Context *ctx )
{
    int        clientNum;
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( ent && ent->client && G_Scr_GetClientNumForEntity( ent, &clientNum ) ) {
        trap_SendServerCommand( clientNum, "u" );
    }
    return 0;
}

static int GScr_Meth_AttackButtonPressed( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_bool( ctx, ent && ent->client && ( ent->client->buttons & BUTTON_ATTACK ) );
    return 1;
}

static int GScr_Meth_UseButtonPressed( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_bool( ctx, ent && ent->client && ( ent->client->buttons & BUTTON_USE_HOLDABLE ) );
    return 1;
}

static int GScr_Meth_MeleeButtonPressed( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_bool( ctx, ent && ent->client && ( ent->client->buttons & BUTTON_MELEE ) );
    return 1;
}

static int GScr_Meth_PlayerADS( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_bool( ctx, ent && ent->client && ( ent->client->buttons & ( BUTTON_ADS | BUTTON_WALKING ) ) );
    return 1;
}

static int GScr_Meth_IsOnGround( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gsc_add_bool( ctx, ent && ent->client &&
                  ent->client->ps.groundEntityNum != ENTITYNUM_NONE );
    return 1;
}

/* =========================================================================
   CoD1 weapon slot helpers
   ========================================================================= */
static int G_WeaponSlotForName( const char *slotName )
{
    int slot = G_WeaponSlotNumber( slotName );

    return slot < 0 ? 0 : slot; /* default to primary */
}

/* Scripts hand out "one clip plus spare" as a clip count; a clip holds only so much */
static int G_ClampClipAmmo( const char *weapName, int ammo )
{
    weaponDef_t wd;

    if ( ammo < 0 ) {
        return 0;
    }
    if ( weapName[0] && BG_ParseWeaponDef( weapName, &wd ) && wd.clipSize > 0 &&
         ammo > wd.clipSize ) {
        return wd.clipSize;
    }
    return ammo;
}

static int G_FindWeaponSlot( gclient_t *cl, const char *weapName )
{
    int i;
    for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
        if ( G_SlotHoldsWeapon( cl->weaponSlots[i].name, weapName ) )
            return i;
    }
    return -1;
}

static qboolean G_IsValidWeaponName( const char *name )
{
    if ( !name || !name[0] ) return qfalse;
    if ( !Q_stricmp( name, "undefined" ) ) return qfalse;
    if ( !Q_stricmp( name, "none" ) ) return qfalse;
    if ( name[0] >= '0' && name[0] <= '9' ) return qfalse; /* reject numbers like "2" */
    return qtrue;
}

static void G_SendWeaponToClient( int clientNum, const char *weapName,
                                  int clipAmmo, int reserveAmmo )
{
    trap_SendServerCommand( clientNum,
        va( "weapon %s %d %d", weapName, clipAmmo, reserveAmmo ) );
}

/* =========================================================================
   GSC weapon methods — called on player entity objects
   ========================================================================= */

/* Put the weapon into a free slot.  Returns the slot, or -1. */
static int G_Scr_AddWeapon( gentity_t *ent, const char *weapName, weaponDef_t *wd )
{
    int         slotIdx;

    if ( !G_IsValidWeaponName( weapName ) ) return -1;

    /* already have it? */
    if ( G_FindWeaponSlot( ent->client, weapName ) >= 0 ) return -1;

    /* parse weapon def to get slot type and ammo */
    if ( !BG_ParseWeaponDef( weapName, wd ) ) {
        G_Printf( "GSC giveWeapon: unknown weapon '%s'\n", weapName );
        return -1;
    }

    slotIdx = G_WeaponSlotForName( wd->weaponSlot );

    /* if slot occupied, try next available of same type or overflow slots */
    if ( ent->client->weaponSlots[slotIdx].name[0] ) {
        int i;
        int found = -1;
        /* try slot+1 (e.g. primaryb for primary) */
        if ( slotIdx == 0 && !ent->client->weaponSlots[1].name[0] ) {
            found = 1;
        } else {
            /* find any empty slot */
            for ( i = 5; i < COD1_WEAPON_SLOT_NUM; i++ ) {
                if ( !ent->client->weaponSlots[i].name[0] ) {
                    found = i;
                    break;
                }
            }
        }
        if ( found < 0 ) {
            G_Printf( "GSC giveWeapon: no empty slot for '%s'\n", weapName );
            return -1;
        }
        slotIdx = found;
    }

    Q_strncpyz( ent->client->weaponSlots[slotIdx].name, weapName,
                sizeof( ent->client->weaponSlots[slotIdx].name ) );
    ent->client->weaponSlots[slotIdx].clipAmmo    = wd->clipSize;
    ent->client->weaponSlots[slotIdx].reserveAmmo = BG_WeaponReserve( wd, wd->startAmmo );
    ent->client->weaponSlots[slotIdx].clipAmmo    =
        G_SharedCapAmmo( ent->client, slotIdx, wd, 0, wd->clipSize );
    /* a grenade there is no room for is not given at all */
    if ( wd->clipOnly && wd->clipSize > 0 && !ent->client->weaponSlots[slotIdx].clipAmmo ) {
        ent->client->weaponSlots[slotIdx].name[0] = '\0';
        return -1;
    }
    memset( &ent->client->weaponSlots[slotIdx].bolt, 0, sizeof( bolt_t ) );

    return slotIdx;
}

qboolean G_Scr_GiveWeaponInHand( gentity_t *ent, const char *weapName )
{
    weaponDef_t wd;
    int         slot;

    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot < 0 ) {
        slot = G_Scr_AddWeapon( ent, weapName, &wd );
    }
    if ( slot < 0 ) {
        return qfalse;
    }
    ent->client->currentWeaponSlot = slot;
    G_SendWeaponToClient( ent->s.number, weapName,
        ent->client->weaponSlots[slot].clipAmmo,
        ent->client->weaponSlots[slot].reserveAmmo );
    return qtrue;
}

/* self giveWeapon( weaponName ) */
static int GScr_Meth_GiveWeapon( gsc_Context *ctx )
{
    gentity_t   *ent = G_Scr_GetSelf( ctx );
    const char  *weapName;
    weaponDef_t wd;
    int         slotIdx;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) return 0;
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slotIdx = G_Scr_AddWeapon( ent, weapName, &wd );
    if ( slotIdx < 0 ) return 0;

    /* auto-switch if player has no current weapon */
    if ( ent->client->currentWeaponSlot < 0 ) {
        ent->client->currentWeaponSlot = slotIdx;
        G_SendWeaponToClient( ent->s.number, weapName,
            wd.clipSize, BG_WeaponReserve( &wd, wd.startAmmo ) );
    }

    return 0;
}

/* self takeWeapon( weaponName ) */
static int GScr_Meth_TakeWeapon( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) return 0;
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot >= 0 ) {
        ent->client->weaponSlots[slot].name[0] = '\0';
        ent->client->weaponSlots[slot].clipAmmo = 0;
        ent->client->weaponSlots[slot].reserveAmmo = 0;
        if ( ent->client->currentWeaponSlot == slot )
            ent->client->currentWeaponSlot = -1;
    }
    return 0;
}

/* self takeAllWeapons() — used by scripts before giving loadout */
static int GScr_Meth_TakeAllWeapons( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int i;

    if ( !ent || !ent->client ) return 0;
    for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
        ent->client->weaponSlots[i].name[0] = '\0';
        ent->client->weaponSlots[i].clipAmmo = 0;
        ent->client->weaponSlots[i].reserveAmmo = 0;
    }
    ent->client->currentWeaponSlot = -1;
    ent->client->spawnWeapon[0] = '\0';
    /* tell client to drop weapon */
    trap_SendServerCommand( ent->s.number, "weapon none 0 0" );
    return 0;
}

/* self giveMaxAmmo( weaponName ) */
static int GScr_Meth_GiveMaxAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;
    int         slot;
    weaponDef_t wd;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) return 0;
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot >= 0 && BG_ParseWeaponDef( weapName, &wd ) ) {
        ent->client->weaponSlots[slot].clipAmmo    = G_SharedCapAmmo( ent->client,
            slot, &wd, ent->client->weaponSlots[slot].clipAmmo, wd.clipSize );
        ent->client->weaponSlots[slot].reserveAmmo = BG_WeaponReserve( &wd, wd.maxAmmo );
        /* resend to client if this is the current weapon */
        if ( slot == ent->client->currentWeaponSlot ) {
            G_SendWeaponToClient( ent->s.number, weapName,
                ent->client->weaponSlots[slot].clipAmmo, wd.maxAmmo );
        }
    }
    return 0;
}

/* self giveStartAmmo( weaponName ) */
static int GScr_Meth_GiveStartAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;
    int         slot;
    weaponDef_t wd;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) return 0;
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot >= 0 && BG_ParseWeaponDef( weapName, &wd ) ) {
        ent->client->weaponSlots[slot].clipAmmo    = G_SharedCapAmmo( ent->client,
            slot, &wd, ent->client->weaponSlots[slot].clipAmmo, wd.clipSize );
        ent->client->weaponSlots[slot].reserveAmmo = BG_WeaponReserve( &wd, wd.startAmmo );
    }
    return 0;
}

/* self getFractionStartAmmo( weaponName ) — returns current ammo / startAmmo as float */
static int GScr_Meth_GetFractionStartAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;
    int         slot;
    weaponDef_t wd;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) {
        gsc_add_float( ctx, 1.0f );
        return 1;
    }
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot < 0 ) {
        gsc_add_float( ctx, 1.0f );
        return 1;
    }
    if ( !BG_ParseWeaponDef( weapName, &wd ) || wd.startAmmo <= 0 ) {
        gsc_add_float( ctx, 1.0f );
        return 1;
    }
    gsc_add_float( ctx,
        (float)ent->client->weaponSlots[slot].reserveAmmo / (float)wd.startAmmo );
    return 1;
}

/* self getFractionMaxAmmo( weaponName ) — returns current ammo / maxAmmo as float */
static int GScr_Meth_GetFractionMaxAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;
    int         slot;
    weaponDef_t wd;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) {
        gsc_add_float( ctx, 1.0f );
        return 1;
    }
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot < 0 ) {
        gsc_add_float( ctx, 1.0f );
        return 1;
    }
    if ( !BG_ParseWeaponDef( weapName, &wd ) || wd.maxAmmo <= 0 ) {
        gsc_add_float( ctx, 1.0f );
        return 1;
    }
    gsc_add_float( ctx,
        (float)ent->client->weaponSlots[slot].reserveAmmo / (float)wd.maxAmmo );
    return 1;
}

/* self setSpawnWeapon( weaponName ) — weapon to auto-switch to after spawn */
static int GScr_Meth_SetSpawnWeapon( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) return 0;
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    if ( !G_IsValidWeaponName( weapName ) ) return 0;
    Q_strncpyz( ent->client->spawnWeapon, weapName,
                sizeof( ent->client->spawnWeapon ) );

    /* auto-switch to spawn weapon */
    {
        int slot = G_FindWeaponSlot( ent->client, weapName );
        if ( slot >= 0 ) {
            ent->client->currentWeaponSlot = slot;
            G_SendWeaponToClient( ent->s.number, weapName,
                ent->client->weaponSlots[slot].clipAmmo,
                ent->client->weaponSlots[slot].reserveAmmo );
        }
    }
    return 0;
}

/* self switchToWeapon( weaponName ) */
static int GScr_Meth_SwitchToWeapon( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) {
        gsc_add_bool( ctx, qfalse );
        return 1;
    }
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot < 0 ) {
        gsc_add_bool( ctx, qfalse );
        return 1;
    }

    ent->client->currentWeaponSlot = slot;
    G_SendWeaponToClient( ent->s.number, weapName,
        ent->client->weaponSlots[slot].clipAmmo,
        ent->client->weaponSlots[slot].reserveAmmo );
    gsc_add_bool( ctx, qtrue );
    return 1;
}

/* self getCurrentWeapon() */
static int GScr_Meth_GetCurrentWeapon( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    int slot;

    if ( !ent || !ent->client ||
         ( slot = ent->client->currentWeaponSlot ) < 0 ||
         !ent->client->weaponSlots[slot].name[0] ) {
        gsc_add_string( ctx, "none" );
        return 1;
    }
    gsc_add_string( ctx, ent->client->weaponSlots[slot].name );
    return 1;
}

/* self hasWeapon( weaponName ) */
static int GScr_Meth_HasWeapon( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) {
        gsc_add_bool( ctx, qfalse );
        return 1;
    }
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    gsc_add_bool( ctx, G_FindWeaponSlot( ent->client, weapName ) >= 0 );
    return 1;
}

/* self getWeaponSlotWeapon( slotName ) */
static int GScr_Meth_GetWeaponSlotWeapon( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *slotName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) {
        gsc_add_string( ctx, "none" );
        return 1;
    }
    slotName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_WeaponSlotForName( slotName );
    if ( ent->client->weaponSlots[slot].name[0] )
        gsc_add_string( ctx, ent->client->weaponSlots[slot].name );
    else
        gsc_add_string( ctx, "none" );
    return 1;
}

/* self setWeaponSlotWeapon( slotName, weaponName ) */
static int GScr_Meth_SetWeaponSlotWeapon( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *slotName, *weapName;
    int         slot;
    weaponDef_t wd;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 2 ) return 0;
    slotName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    weapName = G_Scr_GetOptionalStringArg( ctx, 1, "" );
    slot = G_WeaponSlotForName( slotName );

    if ( !weapName[0] || !Q_stricmp( weapName, "none" ) ) {
        ent->client->weaponSlots[slot].name[0] = '\0';
        return 0;
    }
    memset( &ent->client->weaponSlots[slot].bolt, 0, sizeof( bolt_t ) );
    Q_strncpyz( ent->client->weaponSlots[slot].name, weapName,
                sizeof( ent->client->weaponSlots[slot].name ) );
    if ( BG_ParseWeaponDef( weapName, &wd ) ) {
        ent->client->weaponSlots[slot].clipAmmo    = wd.clipSize;
        ent->client->weaponSlots[slot].reserveAmmo = BG_WeaponReserve( &wd, wd.startAmmo );
    }
    return 0;
}

/* self setWeaponSlotAmmo( slotName, ammo ) */
static int GScr_Meth_SetWeaponSlotAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *slotName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 2 ) return 0;
    slotName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_WeaponSlotForName( slotName );
    if ( ent->client->weaponSlots[slot].name[0] )
        ent->client->weaponSlots[slot].reserveAmmo = G_Scr_GetIntArg( ctx, 1, 0 );
    return 0;
}

/* self setWeaponSlotClipAmmo( slotName, ammo ) */
static int GScr_Meth_SetWeaponSlotClipAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *slotName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 2 ) return 0;
    slotName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_WeaponSlotForName( slotName );
    if ( ent->client->weaponSlots[slot].name[0] )
        ent->client->weaponSlots[slot].clipAmmo = G_ClampClipAmmo(
            ent->client->weaponSlots[slot].name, G_Scr_GetIntArg( ctx, 1, 0 ) );
    return 0;
}

/* self setWeaponClipAmmo( weaponName, ammo ) */
static int GScr_Meth_SetWeaponClipAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *weapName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 2 ) return 0;
    weapName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_FindWeaponSlot( ent->client, weapName );
    if ( slot >= 0 )
        ent->client->weaponSlots[slot].clipAmmo = G_ClampClipAmmo( weapName, G_Scr_GetIntArg( ctx, 1, 0 ) );
    return 0;
}

/* self getWeaponSlotAmmo( slotName ) */
static int GScr_Meth_GetWeaponSlotAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *slotName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) {
        gsc_add_int( ctx, 0 );
        return 1;
    }
    slotName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_WeaponSlotForName( slotName );
    gsc_add_int( ctx, ent->client->weaponSlots[slot].reserveAmmo );
    return 1;
}

/* self getWeaponSlotClipAmmo( slotName ) */
static int GScr_Meth_GetWeaponSlotClipAmmo( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *slotName;
    int         slot;

    if ( !ent || !ent->client || gsc_numargs( ctx ) < 1 ) {
        gsc_add_int( ctx, 0 );
        return 1;
    }
    slotName = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    slot = G_WeaponSlotForName( slotName );
    gsc_add_int( ctx, ent->client->weaponSlots[slot].clipAmmo );
    return 1;
}

static int GScr_Meth_GetCurrentOffhand( gsc_Context *ctx )   { return G_Scr_NoopNoneString( ctx ); }
static int GScr_Meth_SwitchToOffhand( gsc_Context *ctx )     { return G_Scr_NoopReturn1( ctx ); }
static int GScr_Meth_SetClientDvar( gsc_Context *ctx )       { return GScr_Meth_SetClientCvar( ctx ); }
static int GScr_Meth_FreezeControls( gsc_Context *ctx )      { return G_Scr_NoopReturn0( ctx ); }
static int GScr_Meth_Shellshock( gsc_Context *ctx )
{
    if ( gsc_numargs( ctx ) < 2 ) return 0;
    G_ScrShock( G_Scr_GetSelf( ctx ), gsc_get_string( ctx, 0 ), gsc_get_float( ctx, 1 ) );
    return 0;
}
static int GScr_Meth_DisableWeapon( gsc_Context *ctx )       { return G_Scr_NoopReturn0( ctx ); }
static int GScr_Meth_EnableWeapon( gsc_Context *ctx )        { return G_Scr_NoopReturn0( ctx ); }
static int GScr_Meth_SetEnterTime( gsc_Context *ctx )        { return G_Scr_NoopReturn0( ctx ); }
static int GScr_Meth_PingPlayer( gsc_Context *ctx )          { return G_Scr_NoopReturn0( ctx ); }
static void G_Scr_BuildMessage( gsc_Context *ctx, char *buffer, int bufferSize );
static int G_Scr_Say( gsc_Context *ctx, int mode )
{
    char msg[ MAX_STRING_CHARS ];

    G_Scr_BuildMessage( ctx, msg, sizeof( msg ) );
    G_ScrSay( G_Scr_GetSelf( ctx ), mode, msg );
    return 0;
}
static int GScr_Meth_SayAll( gsc_Context *ctx )              { return G_Scr_Say( ctx, SAY_ALL ); }
static int GScr_Meth_SayTeam( gsc_Context *ctx )             { return G_Scr_Say( ctx, SAY_TEAM ); }
static int GScr_Meth_SetViewModel( gsc_Context *ctx )
{
    int         entNum;
    const char *viewModel;

    if ( !G_Scr_GetAttachStateForSelf( ctx, &entNum ) || gsc_numargs( ctx ) < 1 ) {
        return 0;
    }

    viewModel = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    Q_strncpyz( g_scrViewModels[ entNum ], viewModel, sizeof( g_scrViewModels[ entNum ] ) );
    /* the viewmodel is drawn by the client, which has to be told */
    if ( entNum < level.maxclients ) {
        trap_SendServerCommand( entNum, va( "viewmodel \"%s\"", g_scrViewModels[ entNum ] ) );
    }
    return 0;
}

static int GScr_Meth_GetViewModel( gsc_Context *ctx )
{
    int entNum;

    if ( !G_Scr_GetAttachStateForSelf( ctx, &entNum ) ||
         !g_scrViewModels[ entNum ][ 0 ] ) {
        gsc_add_string( ctx, "none" );
        return 1;
    }

    gsc_add_string( ctx, g_scrViewModels[ entNum ] );
    return 1;
}

static int GScr_Meth_Attach( gsc_Context *ctx )
{
    G_ScrAttachState_t *state;
    const char         *model;
    const char         *tag;
    int                 ignoreCollision;
    int                 i;

    state = G_Scr_GetAttachStateForSelf( ctx, NULL );
    if ( !state || gsc_numargs( ctx ) < 1 ) {
        return 0;
    }

    model = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    if ( !model[ 0 ] ) {
        return 0;
    }

    tag = G_Scr_GetOptionalStringArg( ctx, 1, "" );
    ignoreCollision = G_Scr_GetIntArg( ctx, 2, 0 );

    for ( i = 0; i < state->count; i++ ) {
        if ( state->slot[ i ].inuse &&
             !Q_stricmp( state->slot[ i ].model, model ) &&
             !Q_stricmp( state->slot[ i ].tag, tag ) ) {
            state->slot[ i ].ignoreCollision = ignoreCollision;
            return 0;
        }
    }

    if ( state->count >= G_SCR_MAX_ATTACHMENTS ) {
        return 0;
    }

    state->slot[ state->count ].inuse = qtrue;
    Q_strncpyz( state->slot[ state->count ].model, model, sizeof( state->slot[ state->count ].model ) );
    Q_strncpyz( state->slot[ state->count ].tag, tag, sizeof( state->slot[ state->count ].tag ) );
    state->slot[ state->count ].ignoreCollision = ignoreCollision;
    state->count++;
    return 0;
}

static int GScr_Meth_Detach( gsc_Context *ctx )
{
    G_ScrAttachState_t *state;
    const char         *model;
    const char         *tag;
    qboolean            useTag;
    int                 i, j;

    state = G_Scr_GetAttachStateForSelf( ctx, NULL );
    if ( !state || gsc_numargs( ctx ) < 1 ) {
        return 0;
    }

    model = G_Scr_GetOptionalStringArg( ctx, 0, "" );
    if ( !model[ 0 ] ) {
        return 0;
    }

    tag = G_Scr_GetOptionalStringArg( ctx, 1, "" );
    useTag = tag[ 0 ] ? qtrue : qfalse;

    for ( i = 0; i < state->count; ) {
        qboolean matchModel = !Q_stricmp( state->slot[ i ].model, model );
        qboolean matchTag = !useTag || !Q_stricmp( state->slot[ i ].tag, tag );

        if ( matchModel && matchTag ) {
            for ( j = i; j + 1 < state->count; j++ ) {
                state->slot[ j ] = state->slot[ j + 1 ];
            }
            state->count--;
            Com_Memset( &state->slot[ state->count ], 0, sizeof( state->slot[ state->count ] ) );
            continue;
        }
        i++;
    }

    return 0;
}

static int GScr_Meth_DetachAll( gsc_Context *ctx )
{
    G_ScrAttachState_t *state = G_Scr_GetAttachStateForSelf( ctx, NULL );

    if ( state ) {
        Com_Memset( state, 0, sizeof( *state ) );
    }

    return 0;
}

static int GScr_Meth_GetAttachSize( gsc_Context *ctx )
{
    G_ScrAttachState_t *state = G_Scr_GetAttachStateForSelf( ctx, NULL );

    gsc_add_int( ctx, state ? state->count : 0 );
    return 1;
}

static int GScr_Meth_GetAttachModelName( gsc_Context *ctx )
{
    G_ScrAttachState_t *state = G_Scr_GetAttachStateForSelf( ctx, NULL );
    int                 idx = G_Scr_GetIntArg( ctx, 0, -1 );

    if ( !state || idx < 0 || idx >= state->count ) {
        gsc_add_string( ctx, "" );
        return 1;
    }

    gsc_add_string( ctx, state->slot[ idx ].model );
    return 1;
}

static int GScr_Meth_GetAttachTagName( gsc_Context *ctx )
{
    G_ScrAttachState_t *state = G_Scr_GetAttachStateForSelf( ctx, NULL );
    int                 idx = G_Scr_GetIntArg( ctx, 0, -1 );

    if ( !state || idx < 0 || idx >= state->count ) {
        gsc_add_string( ctx, "" );
        return 1;
    }

    gsc_add_string( ctx, state->slot[ idx ].tag );
    return 1;
}

static int GScr_Meth_GetAttachIgnoreCollision( gsc_Context *ctx )
{
    G_ScrAttachState_t *state = G_Scr_GetAttachStateForSelf( ctx, NULL );
    int                 idx = G_Scr_GetIntArg( ctx, 0, -1 );

    if ( !state || idx < 0 || idx >= state->count ) {
        gsc_add_int( ctx, 0 );
        return 1;
    }

    gsc_add_int( ctx, state->slot[ idx ].ignoreCollision );
    return 1;
}

/* ent playSound( alias ): heard by everyone, from where the entity is */
static int GScr_Meth_PlaySound( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    char       command[MAX_STRING_CHARS];
    vec3_t     origin;

    if ( !ent || gsc_numargs( ctx ) < 1 )
        return 0;

    // a brush model's origin is not where it is
    if ( ent->r.bmodel ) {
        VectorAdd( ent->r.absmin, ent->r.absmax, origin );
        VectorScale( origin, 0.5f, origin );
    } else {
        VectorCopy( ent->r.currentOrigin, origin );
    }

    if ( G_SoundCommand( command, sizeof( command ), G_Scr_GetOptionalStringArg( ctx, 0, "" ),
            ent->s.number, origin ) )
        trap_SendServerCommand( -1, command );
    return 0;
}

/* player playLocalSound( alias ): only that player hears it */
static int GScr_Meth_PlayLocalSound( gsc_Context *ctx )
{
    char command[MAX_STRING_CHARS];
    int  clientNum;

    if ( gsc_numargs( ctx ) < 1 || !G_Scr_GetClientNumForEntity( G_Scr_GetSelf( ctx ), &clientNum ) )
        return 0;

    if ( G_SoundCommand( command, sizeof( command ), G_Scr_GetOptionalStringArg( ctx, 0, "" ), 0, NULL ) )
        trap_SendServerCommand( clientNum, command );
    return 0;
}
/* ent playLoopSound( alias ): the entity carries it until stopLoopSound */
static int GScr_Meth_PlayLoopSound( gsc_Context *ctx )
{
    gentity_t  *ent = G_Scr_GetSelf( ctx );
    const char *alias = G_Scr_GetOptionalStringArg( ctx, 0, "" );

    if ( !ent || !alias[0] )
        return 0;

    ent->s.loopSound = G_SoundIndex( (char *)alias );
    // heard past what can be seen: the client fades it by distance
    ent->r.svFlags |= SVF_BROADCAST;
    trap_LinkEntity( ent );    // only linked entities reach the clients
    return 0;
}

/* a vehicle's gun: FireTurret, isTurretReady and get_fire_time (msec) */
static int GScr_Meth_FireTurret( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( ent )
        G_VehicleGunFire( ent );
    return 0;
}

static int GScr_Meth_IsTurretReady( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );

    gsc_add_bool( ctx, ent && G_VehicleGunReady( ent ) );
    return 1;
}

static int GScr_Meth_GetFireTime( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );

    gsc_add_int( ctx, ent ? G_VehicleGunFireTime( ent ) : 0 );
    return 1;
}

static int GScr_Meth_StopLoopSound( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( ent )
        ent->s.loopSound = 0;
    return 0;
}

static int GScr_Meth_ClonePlayer( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    if ( ent && ent->client ) {
        CopyToBodyQue( ent );
    }
    return 0;
}

static int GScr_Meth_DropItem( gsc_Context *ctx )
{
    (void)ctx;
    return 0;
}

/*
 * The scripts' iDFLAGS_* values (_callbacksetup.gsc) differ from ours above
 * the first three bits: 0x08 is team protection, 0x10 all protection, and
 * there is nothing for DAMAGE_NO_HITLOC.
 */
#define SCR_DAMAGE_NO_PROTECTION        0x10
#define SCR_DAMAGE_SHARED               ( DAMAGE_RADIUS | DAMAGE_NO_ARMOR | DAMAGE_NO_KNOCKBACK )

static int G_Scr_ToScriptDamageFlags( int dflags )
{
    int out = dflags & SCR_DAMAGE_SHARED;

    if ( dflags & DAMAGE_NO_PROTECTION )      out |= SCR_DAMAGE_NO_PROTECTION;
    return out;
}

static int g_scrDamageFinished;    /* counts finishPlayerDamage calls */

/*
 * self finishPlayerDamage(eInflictor, eAttacker, iDamage, iDFlags,
 *                         sMeansOfDeath, sWeapon, vPoint, vDir, sHitLoc)
 * The damage callback calls this to apply what it was told about, or a
 * changed amount.  Not calling it blocks the damage.
 */
static int GScr_Meth_FinishPlayerDamage( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    gentity_t *inflictor, *attacker;
    int damage, i, mod = MOD_UNKNOWN;
    vec3_t dir = { 0, 0, 0 };

    g_scrDamageFinished++;
    if ( !ent || !ent->client || gsc_numargs( ctx ) < 5 ) {
        return 0;
    }

    inflictor = G_Scr_GetEntityFromArg( ctx, 0 );
    attacker = G_Scr_GetEntityFromArg( ctx, 1 );
    damage = G_Scr_GetIntArg( ctx, 2, 0 );
    if ( damage <= 0 ) {
        return 0;
    }
    if ( gsc_get_type( ctx, 4 ) == GSC_TYPE_STRING ) {
        const char *name = gsc_get_string( ctx, 4 );
        for ( i = 0; i < MOD_NUM; i++ ) {
            if ( !Q_stricmp( name, modNames[i] ) ) {
                mod = i;
                break;
            }
        }
    }
    if ( gsc_numargs( ctx ) > 7 && gsc_get_type( ctx, 7 ) == GSC_TYPE_VECTOR ) {
        gsc_get_vec3( ctx, 7, dir );
    }

    ent->client->lasthurt_hitLoc = HITLOC_NONE;
    if ( gsc_numargs( ctx ) > 8 && ( gsc_get_type( ctx, 8 ) == GSC_TYPE_STRING
            || gsc_get_type( ctx, 8 ) == GSC_TYPE_INTERNED_STRING ) ) {
        ent->client->lasthurt_hitLoc =
            G_GetHitLocationIndexFromString( gsc_get_string( ctx, 8 ) );
    }

    G_ApplyDamage( ent, inflictor, attacker,
                   VectorLengthSquared( dir ) > 0 ? dir : NULL, damage, mod );
    return 0;
}

static int GScr_Meth_AllowSpectateTeam( gsc_Context *ctx )
{
    (void)ctx;
    return 0;
}

static void G_Scr_Hud_SanitizeServerString( const char *src, char *dst, int dstSize )
{
    int i, j;

    if ( !dst || dstSize <= 0 ) {
        return;
    }

    if ( !src ) {
        dst[0] = '\0';
        return;
    }

    for ( i = 0, j = 0; src[i] && j < dstSize - 1; i++ ) {
        unsigned char ch = (unsigned char)src[i];
        if ( ch == '"' || ch == '\\' || ch == '\n' || ch == '\r' ) {
            dst[j++] = ' ';
            continue;
        }
        if ( ch < 32 ) {
            continue;
        }
        dst[j++] = (char)ch;
    }
    dst[j] = '\0';
}

static qboolean G_Scr_Hud_ClientMatches( const G_ScrHudElem_t *hud, int clientNum )
{
    if ( !hud || !hud->inuse ) {
        return qfalse;
    }

    if ( clientNum < 0 || clientNum >= level.maxclients ) {
        return qfalse;
    }

    if ( level.clients[ clientNum ].pers.connected != CON_CONNECTED ) {
        return qfalse;
    }

    switch ( hud->scope ) {
        case G_SCR_HUD_SCOPE_ALL:
            return qtrue;
        case G_SCR_HUD_SCOPE_CLIENT:
            return hud->owner == clientNum;
        case G_SCR_HUD_SCOPE_TEAM:
            return (int)level.clients[ clientNum ].sess.sessionTeam == hud->owner;
        default:
            return qfalse;
    }
}

static void G_Scr_Hud_SendUpdateToClient( const G_ScrHudElem_t *hud, int clientNum )
{
    char safeText[ sizeof( hud->text ) ];
    char safeShader[ sizeof( hud->shader ) ];

    if ( !hud ) {
        return;
    }

    G_Scr_Hud_SanitizeServerString( hud->text, safeText, sizeof( safeText ) );
    G_Scr_Hud_SanitizeServerString( hud->shader, safeShader, sizeof( safeShader ) );

    trap_SendServerCommand(
        clientNum,
        va( "scr_hud set %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %d \"%s\" \"%s\" %d",
            hud->id,
            hud->x,
            hud->y,
            hud->scale,
            hud->color[0], hud->color[1], hud->color[2], hud->color[3],
            hud->width, hud->height,
            safeText, safeShader, hud->align ) );
}

static void G_Scr_Hud_SendUpdate( const G_ScrHudElem_t *hud )
{
    int i;

    if ( !hud || !hud->inuse ) {
        return;
    }

    if ( hud->scope == G_SCR_HUD_SCOPE_ALL ) {
        G_Scr_Hud_SendUpdateToClient( hud, -1 );
        return;
    }

    for ( i = 0; i < level.maxclients; i++ ) {
        if ( G_Scr_Hud_ClientMatches( hud, i ) ) {
            G_Scr_Hud_SendUpdateToClient( hud, i );
        }
    }
}

static void G_Scr_Hud_SendDelete( const G_ScrHudElem_t *hud )
{
    int i;

    if ( !hud ) {
        return;
    }

    if ( hud->scope == G_SCR_HUD_SCOPE_ALL ) {
        trap_SendServerCommand( -1, va( "scr_hud del %d", hud->id ) );
        return;
    }

    for ( i = 0; i < level.maxclients; i++ ) {
        if ( G_Scr_Hud_ClientMatches( hud, i ) ) {
            trap_SendServerCommand( i, va( "scr_hud del %d", hud->id ) );
        }
    }
}

static void G_Scr_Hud_SendAllToClient( int clientNum )
{
    int i;

    if ( clientNum < 0 || clientNum >= level.maxclients ) {
        return;
    }

    for ( i = 0; i < G_SCR_MAX_HUDELEMS; i++ ) {
        G_ScrHudElem_t *hud = &g_scrHudElems[ i ];
        if ( G_Scr_Hud_ClientMatches( hud, clientNum ) ) {
            G_Scr_Hud_SendUpdateToClient( hud, clientNum );
        }
    }
}

static void G_Scr_Hud_ResetAll( qboolean broadcast )
{
    Com_Memset( g_scrHudElems, 0, sizeof( g_scrHudElems ) );
    if ( broadcast ) {
        trap_SendServerCommand( -1, "scr_hud reset" );
    }
}

static G_ScrHudElem_t *G_Scr_Hud_FindById( int id )
{
    if ( id < 1 || id > G_SCR_MAX_HUDELEMS ) {
        return NULL;
    }

    if ( !g_scrHudElems[ id - 1 ].inuse ) {
        return NULL;
    }

    return &g_scrHudElems[ id - 1 ];
}

static G_ScrHudElem_t *G_Scr_Hud_FromSelf( gsc_Context *ctx, int *outSelfObjIdx )
{
    int             selfObjIdx;
    intptr_t        rawId;
    G_ScrHudElem_t *hud;

    selfObjIdx = gsc_get_object( ctx, -1 );
    if ( selfObjIdx < 0 ) {
        return NULL;
    }

    rawId = (intptr_t)gsc_object_get_userdata( ctx, selfObjIdx );
    if ( rawId <= 0 ) {
        return NULL;
    }

    /* not the element that has since taken a destroyed one's slot */
    hud = G_Scr_Hud_FindById( G_HudHandleSlot( g_scrHudElemUses, G_SCR_MAX_HUDELEMS,
            (int)rawId ) + 1 );
    if ( !hud ) {
        return NULL;
    }

    if ( outSelfObjIdx ) {
        *outSelfObjIdx = selfObjIdx;
    }

    return hud;
}

static void G_Scr_Hud_ReadFloatField( gsc_Context *ctx, int objIdx, const char *name, float *value )
{
    gsc_object_get_field( ctx, objIdx, name );
    if ( gsc_type( ctx, -1 ) != GSC_TYPE_UNDEFINED ) {
        *value = gsc_to_float( ctx, -1 );
    }
    gsc_pop( ctx, 1 );
}

/* A script may move an element after showing it, as the stock overheat bar does.
   The fields are written one by one, so they are sent once, after the scripts. */
static void G_Scr_Hud_Write( gsc_Context *ctx, const char *name )
{
    int             selfObjIdx;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );
    float           value;

    selfObjIdx = gsc_get_object( ctx, -1 );
    if ( selfObjIdx < 0 || gsc_numargs( ctx ) < 1 ) {
        return;
    }
    value = gsc_get_float( ctx, 0 );
    gsc_add_float( ctx, value );
    gsc_object_set_field( ctx, selfObjIdx, name );
    if ( !hud ) {
        return;
    }
    if ( !Q_stricmp( name, "x" ) ) {
        hud->x = value;
    } else if ( !Q_stricmp( name, "y" ) ) {
        hud->y = value;
    } else {
        hud->color[3] = Com_Clamp( 0.0f, 1.0f, value );
    }
    hud->moved = qtrue;
}

static int GScr_Field_SetHudX( gsc_Context *ctx )
{
    G_Scr_Hud_Write( ctx, "x" );
    return 0;
}

static int GScr_Field_SetHudY( gsc_Context *ctx )
{
    G_Scr_Hud_Write( ctx, "y" );
    return 0;
}

static int GScr_Field_SetHudAlpha( gsc_Context *ctx )
{
    G_Scr_Hud_Write( ctx, "alpha" );
    return 0;
}

static void G_Scr_Hud_SendMoved( void )
{
    int i;

    for ( i = 0; i < G_SCR_MAX_HUDELEMS; i++ ) {
        G_ScrHudElem_t *hud = &g_scrHudElems[ i ];

        /* one not shown yet goes out with its text or shader */
        if ( hud->inuse && hud->moved && ( hud->shader[0] || hud->text[0] ) ) {
            G_Scr_Hud_SendUpdate( hud );
        }
        hud->moved = qfalse;
    }
}

static void G_Scr_Hud_ReadVec3Field( gsc_Context *ctx, int objIdx, const char *name, float out[3] )
{
    gsc_object_get_field( ctx, objIdx, name );
    if ( gsc_type( ctx, -1 ) == GSC_TYPE_VECTOR ) {
        float       x, y, z;
        const char *vecStr = gsc_to_string( ctx, -1 );
        if ( vecStr &&
             ( sscanf( vecStr, " ( %f , %f , %f ) ", &x, &y, &z ) == 3 ||
               sscanf( vecStr, "(%f,%f,%f)", &x, &y, &z ) == 3 ) ) {
            out[0] = x;
            out[1] = y;
            out[2] = z;
        }
    }
    gsc_pop( ctx, 1 );
}

/* index of a string field's value among three choices, 0 when unset */
static int G_Scr_Hud_ReadChoiceField( gsc_Context *ctx, int objIdx, const char *name,
    const char *second, const char *third )
{
    int choice = 0;

    gsc_object_get_field( ctx, objIdx, name );
    if ( gsc_type( ctx, -1 ) != GSC_TYPE_UNDEFINED ) {
        const char *value = gsc_to_string( ctx, -1 );
        if ( value && !Q_stricmp( value, second ) ) {
            choice = 1;
        } else if ( value && !Q_stricmp( value, third ) ) {
            choice = 2;
        }
    }
    gsc_pop( ctx, 1 );
    return choice;
}

static void G_Scr_Hud_ReadCommonFields( gsc_Context *ctx, int selfObjIdx, G_ScrHudElem_t *hud )
{
    float dim;

    if ( !hud ) {
        return;
    }

    G_Scr_Hud_ReadFloatField( ctx, selfObjIdx, "x", &hud->x );
    G_Scr_Hud_ReadFloatField( ctx, selfObjIdx, "y", &hud->y );
    G_Scr_Hud_ReadFloatField( ctx, selfObjIdx, "fontscale", &hud->scale );
    G_Scr_Hud_ReadFloatField( ctx, selfObjIdx, "scale", &hud->scale );
    G_Scr_Hud_ReadFloatField( ctx, selfObjIdx, "alpha", &hud->color[3] );
    G_Scr_Hud_ReadVec3Field( ctx, selfObjIdx, "color", hud->color );

    hud->align = G_Scr_Hud_ReadChoiceField( ctx, selfObjIdx, "alignx", "center", "right" )
        | G_Scr_Hud_ReadChoiceField( ctx, selfObjIdx, "aligny", "middle", "bottom" ) << 2
        | G_Scr_Hud_ReadChoiceField( ctx, selfObjIdx, "font", "bigfixed", "smallfixed" ) << 4;

    dim = (float)hud->width;
    G_Scr_Hud_ReadFloatField( ctx, selfObjIdx, "width", &dim );
    hud->width = (int)dim;
    dim = (float)hud->height;
    G_Scr_Hud_ReadFloatField( ctx, selfObjIdx, "height", &dim );
    hud->height = (int)dim;

    if ( hud->scale <= 0.0f ) {
        hud->scale = 0.35f;
    }
    if ( hud->color[3] < 0.0f ) {
        hud->color[3] = 0.0f;
    } else if ( hud->color[3] > 1.0f ) {
        hud->color[3] = 1.0f;
    }
}

static void G_Scr_Hud_ClearTimer( G_ScrHudElem_t *hud )
{
    if ( !hud ) {
        return;
    }
    hud->timerMode = G_SCR_HUD_TIMER_NONE;
    hud->timerBaseMs = 0;
    hud->timerStartMs = 0;
    hud->timerLastValue = -1;
}

static void G_Scr_Hud_FormatClockSeconds( int totalSeconds, char *out, int outSize )
{
    int minutes;
    int seconds;

    if ( totalSeconds < 0 ) {
        totalSeconds = 0;
    }

    minutes = totalSeconds / 60;
    seconds = totalSeconds % 60;
    Com_sprintf( out, outSize, "%d:%02d", minutes, seconds );
}

static void G_Scr_Hud_FormatClockTenths( int totalTenths, char *out, int outSize )
{
    int totalSeconds;
    int minutes;
    int seconds;
    int tenths;

    if ( totalTenths < 0 ) {
        totalTenths = 0;
    }

    totalSeconds = totalTenths / 10;
    tenths = totalTenths % 10;
    minutes = totalSeconds / 60;
    seconds = totalSeconds % 60;
    Com_sprintf( out, outSize, "%d:%02d.%d", minutes, seconds, tenths );
}

static qboolean G_Scr_Hud_UpdateTimerText( G_ScrHudElem_t *hud, qboolean forceSend )
{
    int elapsedMs;
    int displayValue;

    if ( !hud || !hud->inuse || hud->timerMode == G_SCR_HUD_TIMER_NONE ) {
        return qfalse;
    }

    elapsedMs = level.time - hud->timerStartMs;
    if ( elapsedMs < 0 ) {
        elapsedMs = 0;
    }

    switch ( hud->timerMode ) {
        case G_SCR_HUD_TIMER_DOWN:
        {
            int remainingMs = hud->timerBaseMs - elapsedMs;
            if ( remainingMs < 0 ) {
                remainingMs = 0;
            }
            displayValue = ( remainingMs + 999 ) / 1000; /* ceil */
            if ( !forceSend && displayValue == hud->timerLastValue ) {
                return qfalse;
            }
            hud->timerLastValue = displayValue;
            G_Scr_Hud_FormatClockSeconds( displayValue, hud->text, sizeof( hud->text ) );
            G_Scr_Hud_SendUpdate( hud );
            return qtrue;
        }

        case G_SCR_HUD_TIMER_UP:
            displayValue = ( hud->timerBaseMs + elapsedMs ) / 1000; /* floor */
            if ( !forceSend && displayValue == hud->timerLastValue ) {
                return qfalse;
            }
            hud->timerLastValue = displayValue;
            G_Scr_Hud_FormatClockSeconds( displayValue, hud->text, sizeof( hud->text ) );
            G_Scr_Hud_SendUpdate( hud );
            return qtrue;

        case G_SCR_HUD_TIMER_TENTHS_DOWN:
        {
            int remainingMs = hud->timerBaseMs - elapsedMs;
            if ( remainingMs < 0 ) {
                remainingMs = 0;
            }
            displayValue = ( remainingMs + 99 ) / 100; /* ceil to tenths */
            if ( !forceSend && displayValue == hud->timerLastValue ) {
                return qfalse;
            }
            hud->timerLastValue = displayValue;
            G_Scr_Hud_FormatClockTenths( displayValue, hud->text, sizeof( hud->text ) );
            G_Scr_Hud_SendUpdate( hud );
            return qtrue;
        }

        default:
            return qfalse;
    }
}

static void G_Scr_Hud_UpdateTimers( void )
{
    int i;

    for ( i = 0; i < G_SCR_MAX_HUDELEMS; i++ ) {
        G_ScrHudElem_t *hud = &g_scrHudElems[ i ];
        if ( !hud->inuse || hud->timerMode == G_SCR_HUD_TIMER_NONE ) {
            continue;
        }
        G_Scr_Hud_UpdateTimerText( hud, qfalse );
    }
}

static int GScr_Meth_Hud_SetText( gsc_Context *ctx )
{
    int             selfObjIdx;
    const char     *text;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    text = ( gsc_numargs( ctx ) > 0 ) ? gsc_get_string( ctx, 0 ) : "";
    Q_strncpyz( hud->text, text ? text : "", sizeof( hud->text ) );
    G_Scr_Hud_ClearTimer( hud );
    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_SendUpdate( hud );
    return 0;
}

static int GScr_Meth_Hud_SetShader( gsc_Context *ctx )
{
    int             selfObjIdx;
    const char     *shader;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    shader = ( gsc_numargs( ctx ) > 0 ) ? gsc_get_string( ctx, 0 ) : "";
    Q_strncpyz( hud->shader, shader ? shader : "", sizeof( hud->shader ) );

    if ( gsc_numargs( ctx ) > 1 ) {
        hud->width = (int)gsc_get_float( ctx, 1 );
    }
    if ( gsc_numargs( ctx ) > 2 ) {
        hud->height = (int)gsc_get_float( ctx, 2 );
    }

    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_SendUpdate( hud );
    return 0;
}

static int GScr_Meth_Hud_SetTimer( gsc_Context *ctx )
{
    int             selfObjIdx;
    float           seconds = 0.0f;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    if ( gsc_numargs( ctx ) > 0 ) {
        seconds = gsc_get_float( ctx, 0 );
    }
    if ( seconds < 0.0f ) {
        seconds = 0.0f;
    }

    hud->timerMode = G_SCR_HUD_TIMER_DOWN;
    hud->timerBaseMs = (int)( seconds * 1000.0f + 0.5f );
    hud->timerStartMs = level.time;
    hud->timerLastValue = -1;

    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_UpdateTimerText( hud, qtrue );
    return 0;
}

static int GScr_Meth_Hud_SetTimerUp( gsc_Context *ctx )
{
    int             selfObjIdx;
    float           seconds = 0.0f;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    if ( gsc_numargs( ctx ) > 0 ) {
        seconds = gsc_get_float( ctx, 0 );
    }
    if ( seconds < 0.0f ) {
        seconds = 0.0f;
    }

    hud->timerMode = G_SCR_HUD_TIMER_UP;
    hud->timerBaseMs = (int)( seconds * 1000.0f + 0.5f );
    hud->timerStartMs = level.time;
    hud->timerLastValue = -1;

    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_UpdateTimerText( hud, qtrue );
    return 0;
}

static int GScr_Meth_Hud_SetTenthsTimer( gsc_Context *ctx )
{
    int             selfObjIdx;
    float           seconds = 0.0f;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    if ( gsc_numargs( ctx ) > 0 ) {
        seconds = gsc_get_float( ctx, 0 );
    }
    if ( seconds < 0.0f ) {
        seconds = 0.0f;
    }

    hud->timerMode = G_SCR_HUD_TIMER_TENTHS_DOWN;
    hud->timerBaseMs = (int)( seconds * 1000.0f + 0.5f );
    hud->timerStartMs = level.time;
    hud->timerLastValue = -1;

    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_UpdateTimerText( hud, qtrue );
    return 0;
}

static int GScr_Meth_Hud_SetValue( gsc_Context *ctx )
{
    int             selfObjIdx;
    int             value = 0;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    if ( gsc_numargs( ctx ) > 0 ) {
        if ( gsc_get_type( ctx, 0 ) == GSC_TYPE_FLOAT ) {
            value = (int)gsc_get_float( ctx, 0 );
        } else {
            value = (int)gsc_get_int( ctx, 0 );
        }
        Com_sprintf( hud->text, sizeof( hud->text ), "%d", value );
    } else {
        hud->text[0] = '\0';
    }

    G_Scr_Hud_ClearTimer( hud );
    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_SendUpdate( hud );
    return 0;
}

static int GScr_Meth_Hud_FadeOverTime( gsc_Context *ctx )
{
    int             selfObjIdx;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_SendUpdate( hud );
    return 0;
}

static int GScr_Meth_Hud_MoveOverTime( gsc_Context *ctx )
{
    int             selfObjIdx;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud ) {
        return 0;
    }

    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    G_Scr_Hud_SendUpdate( hud );
    return 0;
}

/* elem scaleOverTime( seconds, width, height ): the client grows it there */
static int GScr_Meth_Hud_ScaleOverTime( gsc_Context *ctx )
{
    int             selfObjIdx, i;
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, &selfObjIdx );

    if ( !hud || gsc_numargs( ctx ) < 3 ) {
        return 0;
    }

    G_Scr_Hud_ReadCommonFields( ctx, selfObjIdx, hud );
    for ( i = 0; i < level.maxclients; i++ ) {
        if ( G_Scr_Hud_ClientMatches( hud, i ) ) {
            trap_SendServerCommand( i, va( "scr_hud scale %d %d", hud->id,
                (int)( gsc_get_float( ctx, 0 ) * 1000 ) ) );
        }
    }
    hud->width = (int)gsc_get_float( ctx, 1 );
    hud->height = (int)gsc_get_float( ctx, 2 );
    G_Scr_Hud_SendUpdate( hud );
    return 0;
}

static int GScr_Meth_Hud_Destroy( gsc_Context *ctx )
{
    G_ScrHudElem_t *hud = G_Scr_Hud_FromSelf( ctx, NULL );

    if ( !hud ) {
        return 0;
    }

    G_Scr_Hud_SendDelete( hud );
    Com_Memset( hud, 0, sizeof( *hud ) );
    return 0;
}

/* =========================================================================
   Global / free functions available to scripts
   ========================================================================= */

static const char *G_Scr_StringifyArg( gsc_Context *ctx, int arg, char *buf, int bufSize )
{
    switch ( gsc_get_type( ctx, arg ) ) {
        case GSC_TYPE_UNDEFINED:
            return "undefined";
        case GSC_TYPE_BOOLEAN:
            return gsc_get_bool( ctx, arg ) ? "1" : "0";
        case GSC_TYPE_FLOAT:
            Com_sprintf( buf, bufSize, "%.3f", gsc_get_float( ctx, arg ) );
            return buf;
        case GSC_TYPE_INTEGER:
            Com_sprintf( buf, bufSize, "%d", (int)gsc_get_int( ctx, arg ) );
            return buf;
        case GSC_TYPE_STRING:
        case GSC_TYPE_INTERNED_STRING:
            return gsc_get_string( ctx, arg );
        case GSC_TYPE_VECTOR:
        {
            float v[ 3 ];
            gsc_get_vec3( ctx, arg, v );
            Com_sprintf( buf, bufSize, "(%.3f, %.3f, %.3f)", v[ 0 ], v[ 1 ], v[ 2 ] );
            return buf;
        }
        case GSC_TYPE_FUNCTION:
            return "[function]";
        case GSC_TYPE_OBJECT:
            return "[object]";
        case GSC_TYPE_REFERENCE:
            return "[reference]";
        case GSC_TYPE_THREAD:
            return "[thread]";
        default:
            break;
    }

    return "<unknown>";
}

static int GScr_Fn_Print( gsc_Context *ctx )
{
    int  i, n = gsc_numargs( ctx );
    char buf[ 128 ];

    for ( i = 0; i < n; i++ ) {
        G_Printf( "%s", G_Scr_StringifyArg( ctx, i, buf, sizeof( buf ) ) );
    }
    G_Printf( "\n" );
    return 0;
}

/* Helper: build message from GSC args.  They are sent apart (\x15) so that the
   client can translate them; a player is sent as their name. */
static void G_Scr_BuildMessage( gsc_Context *ctx, char *buffer, int bufferSize )
{
    int  i, n = gsc_numargs( ctx );
    char buf[ 256 ];
    int  offset = 0;

    buffer[ 0 ] = '\0';
    for ( i = 0; i < n && offset < bufferSize - 2; i++ ) {
        const gentity_t *ent = gsc_get_type( ctx, i ) == GSC_TYPE_OBJECT ?
            G_Scr_GetEntityFromArg( ctx, i ) : NULL;
        const char *arg;

        if ( ent >= g_entities && ent < g_entities + MAX_CLIENTS && ent->client ) {
            arg = ent->client->pers.netname;
        } else {
            arg = G_Scr_StringifyArg( ctx, i, buf, sizeof( buf ) );
        }
        if ( i ) {
            buffer[ offset++ ] = '\x15';
        }
        Q_strncpyz( buffer + offset, arg, bufferSize - offset );
        offset += strlen( buffer + offset );
    }
}

/* iprintln — display on screen left bottom for all clients (CoD1) */
static int GScr_Fn_IPrintLn( gsc_Context *ctx )
{
    char msg[ MAX_STRING_CHARS ];

    G_Scr_BuildMessage( ctx, msg, sizeof( msg ) );
    /* CoD1 uses 'f' command for left-bottom messages */
    trap_SendServerCommand( -1, va( "f \"%s\"\n", msg ) );
    return 0;
}

/* iprintlnbold — display on screen center for all clients (CoD1) */
static int GScr_Fn_IPrintLnBold( gsc_Context *ctx )
{
    char msg[ MAX_STRING_CHARS ];

    G_Scr_BuildMessage( ctx, msg, sizeof( msg ) );
    /* CoD1 uses 'g' command for center messages */
    trap_SendServerCommand( -1, va( "g \"%s\"\n", msg ) );
    return 0;
}

/* Player method: iprintln — send message to specific player (CoD1) */
static int GScr_Meth_Player_IPrintLn( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    char      msg[ MAX_STRING_CHARS ];

    if ( !ent || !ent->client ) {
        return 0;
    }

    G_Scr_BuildMessage( ctx, msg, sizeof( msg ) );
    trap_SendServerCommand( ent - g_entities, va( "f \"%s\"\n", msg ) );
    return 0;
}

/* Player method: iprintlnbold — send bold message to specific player (CoD1) */
static int GScr_Meth_Player_IPrintLnBold( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );
    char      msg[ MAX_STRING_CHARS ];

    if ( !ent || !ent->client ) {
        return 0;
    }

    G_Scr_BuildMessage( ctx, msg, sizeof( msg ) );
    trap_SendServerCommand( ent - g_entities, va( "g \"%s\"\n", msg ) );
    return 0;
}

static int GScr_Fn_IsDefined( gsc_Context *ctx )
{
    gsc_add_bool( ctx, gsc_get_type( ctx, 0 ) != GSC_TYPE_UNDEFINED );
    return 1;
}

static int GScr_Fn_RandomInt( gsc_Context *ctx )
{
    int maxVal = (int)gsc_get_int( ctx, 0 );
    if ( maxVal <= 0 ) {
        gsc_add_int( ctx, 0 );
        return 1;
    }
    gsc_add_int( ctx, rand() % maxVal );
    return 1;
}

static int GScr_Fn_RandomFloat( gsc_Context *ctx )
{
    float maxVal = gsc_get_float( ctx, 0 );
    if ( maxVal <= 0.0f ) {
        gsc_add_float( ctx, 0.0f );
        return 1;
    }
    gsc_add_float( ctx, ( (float)rand() / (float)RAND_MAX ) * maxVal );
    return 1;
}

static int GScr_Fn_GetDvar( gsc_Context *ctx )
{
    char        buf[ 256 ];
    const char *name = gsc_get_string( ctx, 0 );
    if ( !name ) name = "";
    trap_Cvar_VariableStringBuffer( name, buf, sizeof( buf ) );
    gsc_add_string( ctx, buf );
    return 1;
}

static int GScr_Fn_GetDvarInt( gsc_Context *ctx )
{
    const char *name = gsc_get_string( ctx, 0 );
    if ( !name ) name = "";
    gsc_add_int( ctx, trap_Cvar_VariableIntegerValue( name ) );
    return 1;
}

static int GScr_Fn_SetDvar( gsc_Context *ctx )
{
    const char *name  = gsc_get_string( ctx, 0 );
    const char *value = gsc_get_string( ctx, 1 );
    if ( name && value ) {
        trap_Cvar_Set( name, value );
    }
    return 0;
}

static int GScr_Fn_GetDvarFloat( gsc_Context *ctx )
{
    const char *name = gsc_get_string( ctx, 0 );
    if ( !name ) name = "";
    gsc_add_float( ctx, trap_Cvar_VariableValue( name ) );
    return 1;
}

static int GScr_Fn_MakeCvarServerInfo( gsc_Context *ctx )
{
    const char *name = gsc_get_string( ctx, 0 );
    const char *defaultValue = ( gsc_numargs( ctx ) > 1 ) ? gsc_get_string( ctx, 1 ) : "";
    char        cur[ 256 ];

    if ( name && name[0] ) {
        trap_Cvar_VariableStringBuffer( name, cur, sizeof( cur ) );
        if ( !cur[0] ) {
            trap_Cvar_Set( name, defaultValue ? defaultValue : "" );
        }
    }
    return 0;
}

static int GScr_Fn_SetArchive( gsc_Context *ctx )
{
    (void)ctx;
    return 0;
}

/*
 * resetTimeout() — CoD builtin used by MP gametypes during spawn state changes.
 * In this gamecode, map it to refreshing the inactivity drop timer for self.
 */
static int GScr_Fn_ResetTimeout( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );

    if ( ent && ent->client ) {
        if ( g_inactivity.integer > 0 ) {
            ent->client->inactivityTime = level.time + g_inactivity.integer * 1000;
        } else {
            ent->client->inactivityTime = level.time + 60 * 1000;
        }
        ent->client->inactivityWarning = qfalse;
    }

    gsc_add_int( ctx, level.time );
    return 1;
}

static int GScr_Fn_LogPrint( gsc_Context *ctx )
{
    int  i, n = gsc_numargs( ctx );
    char buf[ 128 ];

    for ( i = 0; i < n; i++ ) {
        G_LogPrintf( "%s", G_Scr_StringifyArg( ctx, i, buf, sizeof( buf ) ) );
    }
    return 0;
}

static int GScr_Fn_IsPlayerGlobal( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetEntityFromArg( ctx, 0 );
    gsc_add_bool( ctx, ent && ent->client &&
                  ent->client->pers.connected != CON_DISCONNECTED );
    return 1;
}

static int GScr_Fn_IsAliveGlobal( gsc_Context *ctx )
{
    gsc_add_bool( ctx, G_Scr_EntityIsAlive( G_Scr_GetEntityFromArg( ctx, 0 ) ) );
    return 1;
}

static int G_Scr_Hud_ParseTeamArg( gsc_Context *ctx, int arg )
{
    int         type;
    const char *team;

    if ( gsc_numargs( ctx ) <= arg ) {
        return TEAM_FREE;
    }

    type = gsc_get_type( ctx, arg );
    if ( type == GSC_TYPE_INTEGER ) {
        int teamNum = (int)gsc_get_int( ctx, arg );
        if ( teamNum >= TEAM_FREE && teamNum <= TEAM_SPECTATOR ) {
            return teamNum;
        }
        return TEAM_FREE;
    }

    team = gsc_get_string( ctx, arg );
    if ( !team || !team[0] ) {
        return TEAM_FREE;
    }

    if ( !Q_stricmp( team, "allies" ) || !Q_stricmp( team, "red" ) ) {
        return TEAM_RED;
    }
    if ( !Q_stricmp( team, "axis" ) || !Q_stricmp( team, "blue" ) ) {
        return TEAM_BLUE;
    }
    if ( !Q_stricmp( team, "spectator" ) ) {
        return TEAM_SPECTATOR;
    }
    return TEAM_FREE;
}

static int GScr_Fn_NewHudElem( gsc_Context *ctx )
{
    int topBefore = gsc_top( ctx );
    G_Scr_PushHudElemObject( ctx, G_SCR_HUD_SCOPE_ALL, -1 );
    return ( gsc_top( ctx ) > topBefore ) ? 1 : 0;
}

static int GScr_Fn_NewClientHudElem( gsc_Context *ctx )
{
    int       topBefore = gsc_top( ctx );
    int       clientNum = -1;
    gentity_t *ownerEnt = NULL;

    if ( gsc_numargs( ctx ) > 0 ) {
        ownerEnt = G_Scr_GetEntityFromArg( ctx, 0 );
    }
    if ( !ownerEnt ) {
        ownerEnt = G_Scr_GetSelf( ctx );
    }

    if ( G_Scr_GetClientNumForEntity( ownerEnt, &clientNum ) ) {
        G_Scr_PushHudElemObject( ctx, G_SCR_HUD_SCOPE_CLIENT, clientNum );
    } else {
        /* CoD scripts may call this without owner during setup; keep it non-fatal. */
        G_Scr_PushHudElemObject( ctx, G_SCR_HUD_SCOPE_ALL, -1 );
    }
    return ( gsc_top( ctx ) > topBefore ) ? 1 : 0;
}

static int GScr_Fn_NewTeamHudElem( gsc_Context *ctx )
{
    int topBefore = gsc_top( ctx );
    int team = G_Scr_Hud_ParseTeamArg( ctx, 0 );
    G_Scr_PushHudElemObject( ctx, G_SCR_HUD_SCOPE_TEAM, team );
    return ( gsc_top( ctx ) > topBefore ) ? 1 : 0;
}

static int GScr_Fn_PositionWouldTelefrag( gsc_Context *ctx )
{
    trace_t tr;
    vec3_t  origin;
    vec3_t  mins = { -15.0f, -15.0f, -24.0f };
    vec3_t  maxs = {  15.0f,  15.0f,  32.0f };

    gsc_get_vec3( ctx, 0, origin );
    trap_Trace( &tr, origin, mins, maxs, origin, ENTITYNUM_NONE, MASK_PLAYERSOLID );
    gsc_add_bool( ctx, tr.startsolid || tr.allsolid );
    return 1;
}

static int GScr_Fn_Distance( gsc_Context *ctx )
{
    vec3_t a, b, d;
    gsc_get_vec3( ctx, 0, a );
    gsc_get_vec3( ctx, 1, b );
    VectorSubtract( a, b, d );
    gsc_add_float( ctx, VectorLength( d ) );
    return 1;
}

static int GScr_Fn_Length( gsc_Context *ctx )
{
    vec3_t v;
    gsc_get_vec3( ctx, 0, v );
    gsc_add_float( ctx, VectorLength( v ) );
    return 1;
}

static int GScr_Fn_LengthSquared( gsc_Context *ctx )
{
    vec3_t v;
    gsc_get_vec3( ctx, 0, v );
    gsc_add_float( ctx, DotProduct( v, v ) );
    return 1;
}

static int GScr_Fn_VectorNormalize( gsc_Context *ctx )
{
    vec3_t v;
    gsc_get_vec3( ctx, 0, v );
    VectorNormalize( v );
    gsc_add_vec3( ctx, v );
    return 1;
}

static int GScr_Fn_VectorScale( gsc_Context *ctx )
{
    vec3_t v, out;
    float  s = gsc_get_float( ctx, 1 );
    gsc_get_vec3( ctx, 0, v );
    VectorScale( v, s, out );
    gsc_add_vec3( ctx, out );
    return 1;
}

static int GScr_Fn_VectorToAngles( gsc_Context *ctx )
{
    vec3_t v, a;
    gsc_get_vec3( ctx, 0, v );
    vectoangles( v, a );
    gsc_add_vec3( ctx, a );
    return 1;
}

static int GScr_Fn_AnglesToForward( gsc_Context *ctx )
{
    vec3_t a, fwd;
    gsc_get_vec3( ctx, 0, a );
    AngleVectors( a, fwd, NULL, NULL );
    gsc_add_vec3( ctx, fwd );
    return 1;
}

static int GScr_Fn_SpawnStruct( gsc_Context *ctx )
{
    (void)ctx;
    gsc_add_object( ctx );
    return 1;
}

static int GScr_Fn_Spawn( gsc_Context *ctx )
{
    const char *classname = gsc_get_string( ctx, 0 );
    vec3_t      origin = { 0.0f, 0.0f, 0.0f };
    gentity_t  *ent = G_Spawn();

    if ( !ent ) {
        return 0;
    }

    if ( gsc_numargs( ctx ) > 1 && gsc_get_type( ctx, 1 ) == GSC_TYPE_VECTOR ) {
        gsc_get_vec3( ctx, 1, origin );
    }

    if ( classname && classname[0] ) {
        ent->classname = G_Scr_CopyString( classname );
    } else {
        ent->classname = G_Scr_CopyString( "script_model" );
    }

    VectorCopy( origin, ent->s.origin );
    VectorCopy( origin, ent->s.pos.trBase );
    VectorCopy( origin, ent->r.currentOrigin );

    if ( !G_CallSpawn( ent ) ) {
        trap_LinkEntity( ent );
    }

    if ( !ent->inuse ) {
        return 0;
    }

    G_Scr_PushEntityObject( ctx, ent );
    return 1;
}

/* isValidPlayer( entity ) */
static int GScr_Fn_IsValidPlayer( gsc_Context *ctx )
{
    gentity_t *ent = gsc_numargs( ctx ) > 0 ? G_Scr_GetEntityFromArg( ctx, 0 ) : NULL;

    gsc_add_bool( ctx, ent && ent->client &&
                  ent->client->pers.connected == CON_CONNECTED );
    return 1;
}

static int GScr_Fn_DistanceSquared( gsc_Context *ctx )
{
    vec3_t a, b;

    gsc_get_vec3( ctx, 0, a );
    gsc_get_vec3( ctx, 1, b );
    gsc_add_float( ctx, DistanceSquared( a, b ) );
    return 1;
}

/* getFullClipAmmo( weaponName ) -- rounds in one clip */
static int GScr_Fn_GetFullClipAmmo( gsc_Context *ctx )
{
    weaponDef_t wd;
    int         clip = 0;

    if ( gsc_numargs( ctx ) > 0 &&
         BG_ParseWeaponDef( G_Scr_GetOptionalStringArg( ctx, 0, "" ), &wd ) ) {
        clip = wd.clipSize;
    }
    gsc_add_int( ctx, clip );
    return 1;
}

/* bulletTrace( start, end, hitCharacters, ignoreEntity ) */
static int GScr_Fn_BulletTrace( gsc_Context *ctx )
{
    vec3_t     start, end;
    trace_t    tr;
    gentity_t *ignore = NULL;
    int        mask = MASK_SHOT;
    int        result;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }
    gsc_get_vec3( ctx, 0, start );
    gsc_get_vec3( ctx, 1, end );
    if ( gsc_numargs( ctx ) > 2 && !G_Scr_GetIntArg( ctx, 2, gsc_get_bool( ctx, 2 ) ) ) {
        mask &= ~( CONTENTS_BODY | CONTENTS_CORPSE );
    }
    if ( gsc_numargs( ctx ) > 3 && gsc_get_type( ctx, 3 ) == GSC_TYPE_OBJECT ) {
        ignore = G_Scr_GetEntityFromArg( ctx, 3 );
    }

    trap_Trace( &tr, start, NULL, NULL, end,
                ignore ? ignore->s.number : ENTITYNUM_NONE, mask );

    result = gsc_add_object( ctx );
    gsc_add_float( ctx, tr.fraction );
    gsc_object_set_field( ctx, result, "fraction" );
    gsc_add_vec3( ctx, tr.endpos );
    gsc_object_set_field( ctx, result, "position" );
    gsc_add_vec3( ctx, tr.plane.normal );
    gsc_object_set_field( ctx, result, "normal" );
    gsc_add_string( ctx, "default" );
    gsc_object_set_field( ctx, result, "surfacetype" );
    if ( tr.fraction < 1.0f && tr.entityNum < ENTITYNUM_WORLD ) {
        G_Scr_PushEntityObject( ctx, &g_entities[ tr.entityNum ] );
        gsc_object_set_field( ctx, result, "entity" );
    }
    return 1;
}

/* radiusDamage( origin, radius, maxDamage, minDamage ) */
static int GScr_Fn_RadiusDamage( gsc_Context *ctx )
{
    vec3_t     origin;
    gentity_t *world = &g_entities[ ENTITYNUM_WORLD ];

    if ( gsc_numargs( ctx ) < 4 ) {
        return 0;
    }
    gsc_get_vec3( ctx, 0, origin );
    G_RadiusDamage( origin, world, world, gsc_get_float( ctx, 2 ),
                    gsc_get_float( ctx, 3 ), gsc_get_float( ctx, 1 ),
                    NULL, MOD_TRIGGER_HURT );
    return 0;
}

/* Whether the player sits in a jeep or tank; a manned Flak 88 is not one. */
static int GScr_Meth_IsInVehicle( gsc_Context *ctx )
{
    gentity_t *ent = G_Scr_GetSelf( ctx );

    gsc_add_bool( ctx, ent && ent->client && BG_TurretSeat( &ent->client->ps ) );
    return 1;
}

/* Nothing in a vehicle fires yet, so no coaxial or MG has any heat. */
static int GScr_Meth_NoHeat( gsc_Context *ctx )
{
    gsc_add_int( ctx, 0 );
    return 1;
}
static int GScr_Meth_GetVehicleOwner( gsc_Context *ctx )  { (void)ctx; return 0; }

/* There is no archived snapshot history, so no killcam: scripts read this back
   and respawn at once when it has been trimmed to nothing. */
static int GScr_Field_GetArchiveTime( gsc_Context *ctx )  { return G_Scr_NoopZero( ctx ); }
static int GScr_Field_SetArchiveTime( gsc_Context *ctx )  { (void)ctx; return 0; }

/*
 * map_restart( true ) keeps game[] and each player's pers[] for the next round.
 * The restart reloads the game module, so they go through a file.
 */
#define PERSIST_FILE  "script_persist.dat"
#define PERSIST_SIZE  65536

static qboolean g_scrKeepPersist;
static char     g_scrPersist[ PERSIST_SIZE ];
static char     g_scrPersistBlock[ PERSIST_SIZE ];

static void G_Scr_SavePersist( void )
{
    fileHandle_t f;
    int          i, top;

    g_scrPersist[ 0 ] = '\0';
    for ( i = -1; i < level.maxclients; i++ ) {
        top = gsc_top( g_scrCtx );
        if ( i < 0 ) {
            gsc_get_global( g_scrCtx, "game" );
        } else {
            if ( level.clients[ i ].pers.connected == CON_DISCONNECTED ||
                 g_scrPlayerRefs[ i ] == GSC_NOREF ) {
                continue;
            }
            gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ i ] );
            gsc_object_get_field( g_scrCtx, top, "pers" );
        }
        if ( gsc_type( g_scrCtx, -1 ) == GSC_TYPE_OBJECT &&
             ( !G_ScrPersist_Save( g_scrCtx, gsc_top( g_scrCtx ) - 1, g_scrPersistBlock, PERSIST_SIZE ) ||
               !G_ScrPersist_Append( g_scrPersist, PERSIST_SIZE, i, g_scrPersistBlock ) ) ) {
            G_Printf( "GSC: map_restart cannot keep %s, too much data\n", i < 0 ? "game[]" : "pers[]" );
        }
        gsc_pop( g_scrCtx, gsc_top( g_scrCtx ) - top );
    }

    trap_FS_FOpenFile( PERSIST_FILE, &f, FS_WRITE );
    if ( f ) {
        trap_FS_Write( g_scrPersist, strlen( g_scrPersist ), f );
        trap_FS_FCloseFile( f );
    }
}

/* Reads what the last round saved and empties the file, so it is used once */
static void G_Scr_ReadPersist( qboolean restart )
{
    fileHandle_t f;
    int          len;

    g_scrPersist[ 0 ] = '\0';
    len = trap_FS_FOpenFile( PERSIST_FILE, &f, FS_READ );
    if ( !f ) {
        return;
    }
    if ( restart && len > 0 && len < PERSIST_SIZE ) {
        trap_FS_Read( g_scrPersist, len, f );
        g_scrPersist[ len ] = '\0';
    }
    trap_FS_FCloseFile( f );
    if ( len > 0 ) {
        trap_FS_FOpenFile( PERSIST_FILE, &f, FS_WRITE );
        if ( f ) {
            trap_FS_FCloseFile( f );
        }
    }
}

/* Puts the saved block for slot onto the object on top of the stack */
static void G_Scr_LoadPersist( int slot )
{
    if ( gsc_type( g_scrCtx, -1 ) == GSC_TYPE_OBJECT &&
         G_ScrPersist_Find( g_scrPersist, slot, g_scrPersistBlock, PERSIST_SIZE ) ) {
        G_ScrPersist_Load( g_scrCtx, gsc_top( g_scrCtx ) - 1, g_scrPersistBlock );
    }
}

static int GScr_Fn_MapRestartPersist( gsc_Context *ctx )
{
    g_scrKeepPersist = gsc_numargs( ctx ) > 0 && gsc_get_bool( ctx, 0 );
    trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
    return 0;
}

static int GScr_Fn_MapRestart( gsc_Context *ctx )
{
    (void)ctx;
    trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
    return 0;
}

static int GScr_Fn_SetClientNameMode( gsc_Context *ctx )
{
    (void)ctx;
    return 0;
}

/* obituary( victim, attacker, weapon, meansOfDeath ) */
static int GScr_Fn_Obituary( gsc_Context *ctx )
{
    gentity_t *victim, *attacker;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }
    victim = G_Scr_GetEntityFromArg( ctx, 0 );
    attacker = gsc_get_type( ctx, 1 ) == GSC_TYPE_OBJECT ? G_Scr_GetEntityFromArg( ctx, 1 ) : NULL;
    if ( !victim || !victim->client ) {
        return 0;
    }

    {
        /* the clients write the names around the icon */
        const char  *weapon = gsc_numargs( ctx ) > 2 ? gsc_get_string( ctx, 2 ) : "";
        const char  *mod = gsc_numargs( ctx ) > 3 ? gsc_get_string( ctx, 3 ) : "";
        static weaponDef_t wd;
        qboolean    known = weapon && weapon[0] && G_IsValidWeaponName( weapon )
                        && BG_ParseWeaponDef( weapon, &wd );
        qboolean    wide;
        const char  *icon = BG_KillIcon( known ? &wd : NULL, mod ? mod : "", &wide );

        trap_SendServerCommand( -1, va( "obit %d %d \"%s\" %d", victim->s.number,
            attacker && attacker->client ? attacker->s.number : -1, icon, wide ) );
    }
    return 0;
}

static int GScr_Fn_MapExists( gsc_Context *ctx )
{
    char        path[ MAX_QPATH ];
    char        mapName[ MAX_QPATH ];
    fileHandle_t fh;
    int          len;
    const char  *name = gsc_get_string( ctx, 0 );

    if ( !name || !name[0] ) {
        gsc_add_bool( ctx, qfalse );
        return 1;
    }

    G_ScrNormalizeMapName( name, mapName, sizeof( mapName ) );
    Com_sprintf( path, sizeof( path ), "maps/%s.bsp", mapName );

    len = trap_FS_FOpenFile( path, &fh, FS_READ );
    if ( fh ) {
        trap_FS_FCloseFile( fh );
    }

    if ( len <= 0 ) {
        Com_sprintf( path, sizeof( path ), "maps/mp/%s.bsp", mapName );
        len = trap_FS_FOpenFile( path, &fh, FS_READ );
        if ( fh ) {
            trap_FS_FCloseFile( fh );
        }
    }

    gsc_add_bool( ctx, len > 0 );
    return 1;
}

static int GScr_Fn_Announcement( gsc_Context *ctx ) { (void)ctx; return 0; }
static int GScr_Fn_ClientAnnouncement( gsc_Context *ctx ) { (void)ctx; return 0; }
static int GScr_Fn_UpdateScores( gsc_Context *ctx ) { (void)ctx; return 0; }
static int GScr_Fn_AddTestClient( gsc_Context *ctx ) { (void)ctx; return 0; }
static int GScr_Fn_PrecacheMenu( gsc_Context *ctx )
{
#ifdef STANDALONE
    const char *menuName = gsc_get_string( ctx, 0 );
    char existing[ MAX_QPATH ];
    int i;

    if ( !menuName || !menuName[0] ) return 0;

    /* Check if already precached */
    for ( i = 0; i < MAX_SCRIPT_MENUS; i++ ) {
        trap_GetConfigstring( CS_SCRIPT_MENUS + i, existing, sizeof( existing ) );
        if ( !Q_stricmp( existing, menuName ) ) return 0;
    }

    /* Find first empty slot */
    for ( i = 0; i < MAX_SCRIPT_MENUS; i++ ) {
        trap_GetConfigstring( CS_SCRIPT_MENUS + i, existing, sizeof( existing ) );
        if ( !existing[0] ) {
            trap_SetConfigstring( CS_SCRIPT_MENUS + i, menuName );
            return 0;
        }
    }

    G_Printf( "GSC: precacheMenu overflow (max %d)\n", MAX_SCRIPT_MENUS );
#else
    (void)ctx;
#endif
    return 0;
}
static int GScr_Fn_PrecacheStatusIcon( gsc_Context *ctx ) { (void)ctx; return 0; }
static int GScr_Fn_PrecacheHeadIcon( gsc_Context *ctx )
{
    if ( gsc_numargs( ctx ) < 1 ) return 0;
    G_FindConfigstringIndex( (char *)gsc_get_string( ctx, 0 ), CS_HEADICONS, MAX_HEADICONS, qtrue );
    return 0;
}
static int GScr_Fn_PrecacheItem( gsc_Context *ctx ) { (void)ctx; return 0; }
/* Nothing drives yet, but a map that names a vehicle the data lacks is told so */
static int GScr_Fn_PrecacheVehicle( gsc_Context *ctx )
{
    const char  *name = gsc_get_string( ctx, 0 );
    vehicleDef_t def;

    if ( name && name[0] && !G_LoadVehicleDef( name, &def ) ) {
        G_Printf( S_COLOR_YELLOW "precacheVehicle: no vehicle definition '%s'\n", name );
    }
    return 0;
}
static int GScr_Fn_PrecacheModel( gsc_Context *ctx )
{
    const char *model = gsc_get_string( ctx, 0 );

    if ( model && model[0] ) {
        G_ModelIndex( (char *)model );
    }
    return 0;
}
static int GScr_Fn_PrecacheShader( gsc_Context *ctx ) { (void)ctx; return 0; }
static int GScr_Fn_PrecacheString( gsc_Context *ctx ) { (void)ctx; return 0; }
static int GScr_Fn_PrecacheTurret( gsc_Context *ctx ) { (void)ctx; return 0; }

/* CoD FX compatibility: keep stable effect handles for script logic. */
static int GScr_Fn_LoadFx( gsc_Context *ctx )
{
    const char *path = ( gsc_numargs( ctx ) > 0 ) ? gsc_get_string( ctx, 0 ) : "";
    int         fxId = G_FxRegister( path );

    gsc_add_int( ctx, fxId );
    return 1;
}

/* playFx(effect, origin [, forward [, up]]); the up vector is not used */
static int GScr_Fn_PlayFx( gsc_Context *ctx )
{
    vec3_t origin, forward;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }
    gsc_get_vec3( ctx, 1, origin );
    if ( gsc_numargs( ctx ) > 2 ) {
        gsc_get_vec3( ctx, 2, forward );
    }
    G_FxPlay( G_Scr_GetIntArg( ctx, 0, 0 ), origin, gsc_numargs( ctx ) > 2 ? forward : NULL );
    return 0;
}
static int GScr_Fn_PlayFxOnTag( gsc_Context *ctx ) { (void)ctx; return 0; }

/* gettime() — returns level time in seconds */
static int GScr_Fn_GetTime( gsc_Context *ctx )
{
    gsc_add_int( ctx, level.time );   /* milliseconds, as stock */
    return 1;
}

/* getent() — supports getent(clientNum) and getent(value, key) */
static int GScr_Fn_GetEnt( gsc_Context *ctx )
{
    char globalName[ 32 ];
    int  clientNum;
    int  topBefore;
    int  i;
    const char *value;
    const char *key;

    if ( gsc_get_type( ctx, 0 ) == GSC_TYPE_INTEGER ) {
        clientNum = (int)gsc_get_int( ctx, 0 );
        if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
            return 0; /* undefined */
        }

        if ( g_scrPlayerRefs[ clientNum ] == GSC_NOREF ) {
            G_Scr_CreatePlayerObj( clientNum );
        }

        topBefore = gsc_top( g_scrCtx );
        if ( g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
            gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ clientNum ] );
        }
        if ( gsc_top( g_scrCtx ) <= topBefore || gsc_type( g_scrCtx, -1 ) != GSC_TYPE_OBJECT ) {
            /* Fallback: retrieve via the named global */
            Com_sprintf( globalName, sizeof( globalName ), "player_%d", clientNum );
            gsc_get_global( g_scrCtx, globalName );
            if ( gsc_type( g_scrCtx, -1 ) != GSC_TYPE_OBJECT ) {
                gsc_pop( g_scrCtx, 1 );
                return 0;
            }
        }
        return 1;
    }

    if ( gsc_numargs( ctx ) < 1 ) {
        return 0;
    }

    value = gsc_get_string( ctx, 0 );
    key = ( gsc_numargs( ctx ) > 1 ) ? gsc_get_string( ctx, 1 ) : "targetname";

    for ( i = 0; i < level.num_entities; i++ ) {
        gentity_t *ent = &g_entities[ i ];
        if ( G_Scr_EntityMatchesFilter( ent, value, key ) ) {
            G_Scr_PushEntityObject( ctx, ent );
            return 1;
        }
    }

    return 0; /* undefined */
}

/* getentarray(value, key) — returns array-like object of matching entities */
static int GScr_Fn_GetEntArray( gsc_Context *ctx )
{
    int arrObj;
    int i;
    int count = 0;
    char idxKey[ 32 ];
    const char *value = NULL;
    const char *key = "classname";
    qboolean filter = qfalse;

    arrObj = gsc_add_object( ctx );

    if ( gsc_numargs( ctx ) > 0 ) {
        value = gsc_get_string( ctx, 0 );
        key = ( gsc_numargs( ctx ) > 1 ) ? gsc_get_string( ctx, 1 ) : "classname";
        filter = ( value && value[0] );
    }

    for ( i = 0; i < level.num_entities; i++ ) {
        gentity_t *ent = &g_entities[ i ];
        if ( !ent->inuse ) {
            continue;
        }
        if ( filter && !G_Scr_EntityMatchesFilter( ent, value, key ) ) {
            continue;
        }

        G_Scr_PushEntityObject( ctx, ent );
        Com_sprintf( idxKey, sizeof( idxKey ), "%d", count );
        gsc_object_set_field( ctx, arrObj, idxKey );
        count++;
    }
    return 1;
}

/* exitLevel(bool) — CoD1: end the map; we just trigger a vote_nextmap */
static int GScr_Fn_ExitLevel( gsc_Context *ctx )
{
    (void)ctx;
    // inserted, so that commands queued behind a "wait" do not delay the map change
    trap_SendConsoleCommand( EXEC_INSERT, "map_restart 0\n" );
    return 0;
}

/* setcvar(name, value) — alias for setDvar, used in _callbacksetup */
static int GScr_Fn_SetCvar( gsc_Context *ctx )
{
    const char *name  = gsc_get_string( ctx, 0 );
    const char *value = gsc_get_string( ctx, 1 );
    if ( name && value ) {
        trap_Cvar_Set( name, value );
    }
    return 0;
}

/* getCvar(name) — alias for getDvar */
static int GScr_Fn_GetCvar( gsc_Context *ctx )
{
    return GScr_Fn_GetDvar( ctx );
}

/* ambientPlay( alias [, fade] ) / ambientStop: a configstring, so that late joiners hear it */
static int GScr_Fn_AmbientPlay( gsc_Context *ctx )
{
    if ( gsc_numargs( ctx ) >= 1 )
        trap_SetConfigstring( CS_MUSIC, G_Scr_GetOptionalStringArg( ctx, 0, "" ) );
    return 0;
}

static int GScr_Fn_AmbientStop( gsc_Context *ctx )
{
    (void)ctx;
    trap_SetConfigstring( CS_MUSIC, "" );
    return 0;
}

/* setCullFog / setExpFog — the client draws it, see g_fog.c */
void G_FogString( qboolean exponential, const float *args, int numArgs, char *out, int outSize );

static void G_Scr_SetFog( gsc_Context *ctx, qboolean exponential )
{
    float args[ 6 ];
    char  fog[ MAX_STRING_CHARS ];
    int   i, n = gsc_numargs( ctx );

    if ( n > (int)ARRAY_LEN( args ) ) {
        n = ARRAY_LEN( args );
    }
    for ( i = 0; i < n; i++ ) {
        args[ i ] = gsc_get_float( ctx, i );
    }
    G_FogString( exponential, args, n, fog, sizeof( fog ) );
    trap_SetConfigstring( CS_SCENEFOG, fog );
}

static int GScr_Fn_SetCullFog( gsc_Context *ctx ) { G_Scr_SetFog( ctx, qfalse ); return 0; }
static int GScr_Fn_SetExpFog( gsc_Context *ctx ) { G_Scr_SetFog( ctx, qtrue ); return 0; }

/* =========================================================================
   Team score functions for CoD1 GSC compatibility
   ========================================================================= */

/* Helper: convert team string to team_t (reuses existing G_Scr_StringToTeam logic) */
static team_t G_Scr_ParseTeamArg( gsc_Context *ctx, int argIdx )
{
    const char *team;
    if ( gsc_numargs( ctx ) <= argIdx ) {
        return TEAM_FREE;
    }
    team = gsc_get_string( ctx, argIdx );
    if ( !Q_stricmp( team, "allies" ) || !Q_stricmp( team, "red" ) ) {
        return TEAM_RED;
    }
    if ( !Q_stricmp( team, "axis" ) || !Q_stricmp( team, "blue" ) ) {
        return TEAM_BLUE;
    }
    return TEAM_FREE;
}

/* setTeamScore(team, score) — directly set team score (CoD1) */
static int GScr_Fn_SetTeamScore( gsc_Context *ctx )
{
    team_t team;
    int    score;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }

    team  = G_Scr_ParseTeamArg( ctx, 0 );
    score = (int)gsc_get_int( ctx, 1 );

    if ( team >= TEAM_RED && team < TEAM_NUM_TEAMS ) {
        level.teamScores[ team ] = score;
        CalculateRanks();
    }
    return 0;
}

/* getTeamScore(team) — returns current team score (CoD1) */
static int GScr_Fn_GetTeamScore( gsc_Context *ctx )
{
    team_t team = G_Scr_ParseTeamArg( ctx, 0 );

    if ( team >= TEAM_RED && team < TEAM_NUM_TEAMS ) {
        gsc_add_int( ctx, level.teamScores[ team ] );
    } else {
        gsc_add_int( ctx, 0 );
    }
    return 1;
}

/* =========================================================================
   Objective system for CoD1 GSC compatibility
   ========================================================================= */

/* objective_add(id, type, ...) — stub: objective tracking not fully implemented */
static int GScr_Fn_Objective_Add( gsc_Context *ctx )
{
    int objId;

    if ( gsc_numargs( ctx ) < 1 ) {
        return 0;
    }

    objId = (int)gsc_get_int( ctx, 0 );
    if ( objId < 0 || objId >= G_SCR_MAX_OBJECTIVES ) {
        return 0;
    }

    /* Mark objective as active (further state tracking can be added later) */
    g_scrObjectives[ objId ].inuse = qtrue;

    return 0;
}

/* objective_delete(id) — deactivates an objective */
static int GScr_Fn_Objective_Delete( gsc_Context *ctx )
{
    int objId;

    if ( gsc_numargs( ctx ) < 1 ) {
        return 0;
    }

    objId = (int)gsc_get_int( ctx, 0 );
    if ( objId >= 0 && objId < G_SCR_MAX_OBJECTIVES ) {
        g_scrObjectives[ objId ].inuse = qfalse;
    }
    return 0;
}

/* objective_state(id, state) — stub: state tracking (0=hidden, 1=active, 2=done) */
static int GScr_Fn_Objective_State( gsc_Context *ctx )
{
    (void)ctx;
    /* Objective state tracking can be added if needed by scripts */
    return 0;
}

/* objective_position(id, origin) — stores objective position */
static int GScr_Fn_Objective_Position( gsc_Context *ctx )
{
    int objId;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }

    objId = (int)gsc_get_int( ctx, 0 );
    if ( objId < 0 || objId >= G_SCR_MAX_OBJECTIVES ) {
        return 0;
    }

    /* Use gsc_get_vec3 to directly parse the vector argument */
    gsc_get_vec3( ctx, 1, g_scrObjectives[ objId ].origin );

    return 0;
}

/* objective_icon(id, shader) — stores objective icon shader name */
static int GScr_Fn_Objective_Icon( gsc_Context *ctx )
{
    int         objId;
    const char *shader;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }

    objId  = (int)gsc_get_int( ctx, 0 );
    shader = gsc_get_string( ctx, 1 );

    if ( objId >= 0 && objId < G_SCR_MAX_OBJECTIVES ) {
        Q_strncpyz( g_scrObjectives[ objId ].icon, shader, MAX_QPATH );
    }
    return 0;
}

/* objective_team(id, team) — stores objective team */
static int GScr_Fn_Objective_Team( gsc_Context *ctx )
{
    int    objId;
    team_t team;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }

    objId = (int)gsc_get_int( ctx, 0 );
    team  = G_Scr_ParseTeamArg( ctx, 1 );

    if ( objId >= 0 && objId < G_SCR_MAX_OBJECTIVES ) {
        g_scrObjectives[ objId ].team = (int)team;
    }
    return 0;
}

/* objective_onentity(id, entity) — attaches objective to an entity */
static int GScr_Fn_Objective_OnEntity( gsc_Context *ctx )
{
    int objId;
    int entNum;

    if ( gsc_numargs( ctx ) < 2 ) {
        return 0;
    }

    objId = (int)gsc_get_int( ctx, 0 );

    if ( gsc_get_type( ctx, 1 ) == GSC_TYPE_OBJECT ) {
        int obj = gsc_get_object( ctx, 1 );
        gsc_object_get_field( ctx, obj, "entitynum" );
        if ( gsc_type( ctx, -1 ) != GSC_TYPE_UNDEFINED ) {
            entNum = (int)gsc_get_int( ctx, -1 );
            if ( objId >= 0 && objId < G_SCR_MAX_OBJECTIVES ) {
                g_scrObjectives[ objId ].entNum = entNum;
            }
        }
        gsc_pop( ctx, 1 );
    }

    return 0;
}

/* maps_mp_gametypes_callbacksetup compatibility stubs */
static int GScr_Fn_GetMaxPlayers( gsc_Context *ctx )
{
    gsc_add_int( ctx, level.maxclients );
    return 1;
}

static int GScr_Fn_GetNumPlayers( gsc_Context *ctx )
{
    gsc_add_int( ctx, level.numConnectedClients );
    return 1;
}

/* =========================================================================
   Register all built-in functions.
   The GSC hash trie is case-insensitive, so one registration per function
   covers all capitalisation variants.
   ========================================================================= */
static void G_Scr_RegisterFunctions( void )
{
    /* Output */
    G_Scr_RegisterMath( g_scrCtx );
    gsc_register_function( g_scrCtx, NULL, "print",        GScr_Fn_Print );
    gsc_register_function( g_scrCtx, NULL, "println",      GScr_Fn_Print );
    gsc_register_function( g_scrCtx, NULL, "iprintln",     GScr_Fn_IPrintLn );
    gsc_register_function( g_scrCtx, NULL, "iprintlnbold", GScr_Fn_IPrintLnBold );

    /* Type checking */
    gsc_register_function( g_scrCtx, NULL, "isdefined",    GScr_Fn_IsDefined );

    /* Math / random */
    gsc_register_function( g_scrCtx, NULL, "randomint",    GScr_Fn_RandomInt );
    gsc_register_function( g_scrCtx, NULL, "randomfloat",  GScr_Fn_RandomFloat );
    gsc_register_function( g_scrCtx, NULL, "distance",     GScr_Fn_Distance );
    gsc_register_function( g_scrCtx, NULL, "length",       GScr_Fn_Length );
    gsc_register_function( g_scrCtx, NULL, "lengthsquared", GScr_Fn_LengthSquared );
    gsc_register_function( g_scrCtx, NULL, "vectornormalize", GScr_Fn_VectorNormalize );
    gsc_register_function( g_scrCtx, NULL, "vectorscale",  GScr_Fn_VectorScale );
    gsc_register_function( g_scrCtx, NULL, "vectortoangles", GScr_Fn_VectorToAngles );
    gsc_register_function( g_scrCtx, NULL, "anglestoforward", GScr_Fn_AnglesToForward );

    /* Cvar / dvar — register both spellings since they're different names */
    gsc_register_function( g_scrCtx, NULL, "getdvar",      GScr_Fn_GetDvar );
    gsc_register_function( g_scrCtx, NULL, "getdvarint",   GScr_Fn_GetDvarInt );
    gsc_register_function( g_scrCtx, NULL, "getdvarfloat", GScr_Fn_GetDvarFloat );
    gsc_register_function( g_scrCtx, NULL, "setdvar",      GScr_Fn_SetDvar );
    gsc_register_function( g_scrCtx, NULL, "getcvar",      GScr_Fn_GetCvar );   /* CoD1 alias */
    gsc_register_function( g_scrCtx, NULL, "getcvarint",   GScr_Fn_GetDvarInt );
    gsc_register_function( g_scrCtx, NULL, "getcvarfloat", GScr_Fn_GetDvarFloat );
    gsc_register_function( g_scrCtx, NULL, "setcvar",      GScr_Fn_SetCvar );   /* CoD1 alias */
    gsc_register_function( g_scrCtx, NULL, "makecvarserverinfo", GScr_Fn_MakeCvarServerInfo );

    /* Time */
    gsc_register_function( g_scrCtx, NULL, "gettime",      GScr_Fn_GetTime );

    /* Entity access */
    gsc_register_function( g_scrCtx, NULL, "getent",       GScr_Fn_GetEnt );
    gsc_register_function( g_scrCtx, NULL, "getentarray",  GScr_Fn_GetEntArray );
    gsc_register_function( g_scrCtx, NULL, "spawn",        GScr_Fn_Spawn );
    gsc_register_function( g_scrCtx, NULL, "spawnstruct",  GScr_Fn_SpawnStruct );
    gsc_register_function( g_scrCtx, NULL, "positionwouldtelefrag", GScr_Fn_PositionWouldTelefrag );

    /* Player counts */
    gsc_register_function( g_scrCtx, NULL, "getmaxplayers", GScr_Fn_GetMaxPlayers );
    gsc_register_function( g_scrCtx, NULL, "getnumplayers", GScr_Fn_GetNumPlayers );
    gsc_register_function( g_scrCtx, NULL, "isplayer",     GScr_Fn_IsPlayerGlobal );
    gsc_register_function( g_scrCtx, NULL, "isalive",      GScr_Fn_IsAliveGlobal );

    /* Level control */
    gsc_register_function( g_scrCtx, NULL, "exitlevel",    GScr_Fn_ExitLevel );
    gsc_register_function( g_scrCtx, NULL, "maprestart",   GScr_Fn_MapRestart );
    gsc_register_function( g_scrCtx, NULL, "map_restart",  GScr_Fn_MapRestartPersist );
    gsc_register_function( g_scrCtx, NULL, "mapexists",    GScr_Fn_MapExists );
    gsc_register_function( g_scrCtx, NULL, "isvalidplayer", GScr_Fn_IsValidPlayer );
    gsc_register_function( g_scrCtx, NULL, "distancesquared", GScr_Fn_DistanceSquared );
    gsc_register_function( g_scrCtx, NULL, "getfullclipammo", GScr_Fn_GetFullClipAmmo );
    gsc_register_function( g_scrCtx, NULL, "bullettrace",  GScr_Fn_BulletTrace );
    gsc_register_function( g_scrCtx, NULL, "radiusdamage", GScr_Fn_RadiusDamage );
    /* nothing to precache or show for these yet */
    gsc_register_function( g_scrCtx, NULL, "precacheshellshock", GScr_Fn_PrecacheItem );
    gsc_register_function( g_scrCtx, NULL, "precachevehicle", GScr_Fn_PrecacheVehicle );
    gsc_register_function( g_scrCtx, NULL, "setarchive",   GScr_Fn_SetArchive );
    gsc_register_function( g_scrCtx, NULL, "resettimeout", GScr_Fn_ResetTimeout );
    gsc_register_function( g_scrCtx, NULL, "setclientnamemode", GScr_Fn_SetClientNameMode );
    gsc_register_function( g_scrCtx, NULL, "obituary",     GScr_Fn_Obituary );
    gsc_register_function( g_scrCtx, NULL, "logprint",     GScr_Fn_LogPrint );
    gsc_register_function( g_scrCtx, NULL, "announcement", GScr_Fn_Announcement );
    gsc_register_function( g_scrCtx, NULL, "clientannouncement", GScr_Fn_ClientAnnouncement );
    gsc_register_function( g_scrCtx, NULL, "updatescores", GScr_Fn_UpdateScores );
    gsc_register_function( g_scrCtx, NULL, "addtestclient", GScr_Fn_AddTestClient );

    /* Client-side / audio stubs (no-ops on the server) */
    gsc_register_function( g_scrCtx, NULL, "ambientplay",  GScr_Fn_AmbientPlay );
    gsc_register_function( g_scrCtx, NULL, "ambientstop",  GScr_Fn_AmbientStop );
    gsc_register_function( g_scrCtx, NULL, "setcullfog",   GScr_Fn_SetCullFog );
    gsc_register_function( g_scrCtx, NULL, "setexpfog",    GScr_Fn_SetExpFog );
    gsc_register_function( g_scrCtx, NULL, "loadfx",       GScr_Fn_LoadFx );
    gsc_register_function( g_scrCtx, NULL, "playfx",       GScr_Fn_PlayFx );
    gsc_register_function( g_scrCtx, NULL, "playfxontag",  GScr_Fn_PlayFxOnTag );
    gsc_register_function( g_scrCtx, NULL, "precachemenu", GScr_Fn_PrecacheMenu );

    /* Team score functions (CoD1) */
    gsc_register_function( g_scrCtx, NULL, "setteamscore", GScr_Fn_SetTeamScore );
    gsc_register_function( g_scrCtx, NULL, "getteamscore", GScr_Fn_GetTeamScore );

    /* Objective functions (CoD1) */
    gsc_register_function( g_scrCtx, NULL, "objective_add",        GScr_Fn_Objective_Add );
    gsc_register_function( g_scrCtx, NULL, "objective_delete",     GScr_Fn_Objective_Delete );
    gsc_register_function( g_scrCtx, NULL, "objective_state",      GScr_Fn_Objective_State );
    gsc_register_function( g_scrCtx, NULL, "objective_position",   GScr_Fn_Objective_Position );
    gsc_register_function( g_scrCtx, NULL, "objective_icon",       GScr_Fn_Objective_Icon );
    gsc_register_function( g_scrCtx, NULL, "objective_team",       GScr_Fn_Objective_Team );
    gsc_register_function( g_scrCtx, NULL, "objective_onentity",   GScr_Fn_Objective_OnEntity );
    gsc_register_function( g_scrCtx, NULL, "precachestatusicon", GScr_Fn_PrecacheStatusIcon );
    gsc_register_function( g_scrCtx, NULL, "precacheheadicon", GScr_Fn_PrecacheHeadIcon );
    gsc_register_function( g_scrCtx, NULL, "precacheitem", GScr_Fn_PrecacheItem );
    gsc_register_function( g_scrCtx, NULL, "precachemodel", GScr_Fn_PrecacheModel );
    gsc_register_function( g_scrCtx, NULL, "precacheshader", GScr_Fn_PrecacheShader );
    gsc_register_function( g_scrCtx, NULL, "precachestring", GScr_Fn_PrecacheString );
    gsc_register_function( g_scrCtx, NULL, "precacheturret", GScr_Fn_PrecacheTurret );

    /* HUD element constructors */
    gsc_register_function( g_scrCtx, NULL, "newhudelem",        GScr_Fn_NewHudElem );
    gsc_register_function( g_scrCtx, NULL, "newclienthudelem",  GScr_Fn_NewClientHudElem );
    gsc_register_function( g_scrCtx, NULL, "newteamhudelem",    GScr_Fn_NewTeamHudElem );
}

/* =========================================================================
   Create the shared entity proxy and the level/game/anim globals.

   Globals set:
     level, game, anim  (tagged empty objects, CoD compat)
     self               (initially = level object)
   ========================================================================= */
static void G_Scr_AddMethod( int methodsObj, const char *name, gsc_Function fn )
{
    gsc_add_function( g_scrCtx, fn );
    gsc_object_set_field( g_scrCtx, methodsObj, name );
}

static void G_Scr_CreateGlobals( void )
{
    int entProxyObj;
    int entMethodsObj;
    int entGetObj;
    int entSetObj;
    int playerProxyObj;
    int playerMethodsObj;
    int playerGetObj;
    int playerSetObj;
    int hudProxyObj;
    int hudSetObj;
    int hudMethodsObj;
    int levelObj;

    /* ---- base entity proxy ---- */
    entProxyObj = gsc_add_tagged_object( g_scrCtx, "#ent_proxy" );
    g_scrEntityProxyRef = gsc_ref( g_scrCtx, entProxyObj );

    entMethodsObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( entMethodsObj, "getname",         GScr_Meth_GetName );
    G_Scr_AddMethod( entMethodsObj, "getorigin",       GScr_Meth_GetOrigin );
    G_Scr_AddMethod( entMethodsObj, "getturretheat",   GScr_Meth_GetTurretHeat );
    G_Scr_AddMethod( entMethodsObj, "getturretoverheating", GScr_Meth_GetTurretOverheating );
    G_Scr_AddMethod( entMethodsObj, "setorigin",       GScr_Meth_SetOrigin );
    G_Scr_AddMethod( entMethodsObj, "moveto",          GScr_Meth_MoveTo );
    G_Scr_AddMethod( entMethodsObj, "movegravity",     GScr_Meth_MoveGravity );
    G_Scr_AddMethod( entMethodsObj, "rotateto",        GScr_Meth_RotateTo );
    G_Scr_AddMethod( entMethodsObj, "rotatepitch",     GScr_Meth_RotatePitch );
    G_Scr_AddMethod( entMethodsObj, "rotateyaw",       GScr_Meth_RotateYaw );
    G_Scr_AddMethod( entMethodsObj, "rotateroll",      GScr_Meth_RotateRoll );
    G_Scr_AddMethod( entMethodsObj, "rotatevelocity",  GScr_Meth_RotateVelocity );
    G_Scr_AddMethod( entMethodsObj, "gethealth",       GScr_Meth_GetHealth );
    G_Scr_AddMethod( entMethodsObj, "sethealth",       GScr_Meth_SetHealth );
    G_Scr_AddMethod( entMethodsObj, "getteam",         GScr_Meth_GetTeam );
    G_Scr_AddMethod( entMethodsObj, "getclientnum",    GScr_Meth_GetClientNum );
    G_Scr_AddMethod( entMethodsObj, "getentitynumber", GScr_Meth_GetEntityNumber );
    G_Scr_AddMethod( entMethodsObj, "isplayer",        GScr_Meth_IsPlayer );
    G_Scr_AddMethod( entMethodsObj, "isalive",         GScr_Meth_IsAlive );
    G_Scr_AddMethod( entMethodsObj, "spawn",           GScr_Meth_Spawn );
    G_Scr_AddMethod( entMethodsObj, "suicide",         GScr_Meth_Suicide );
    G_Scr_AddMethod( entMethodsObj, "iprintln",        GScr_Meth_Player_IPrintLn );
    G_Scr_AddMethod( entMethodsObj, "iprintlnbold",    GScr_Meth_Player_IPrintLnBold );
    G_Scr_AddMethod( entMethodsObj, "placespawnpoint", GScr_Meth_PlaceSpawnpoint );
    G_Scr_AddMethod( entMethodsObj, "delete",          GScr_Meth_Delete );
    G_Scr_AddMethod( entMethodsObj, "hide",            GScr_Meth_Hide );
    G_Scr_AddMethod( entMethodsObj, "show",            GScr_Meth_Show );
    G_Scr_AddMethod( entMethodsObj, "unlink",          GScr_Meth_Unlink );
    G_Scr_AddMethod( entMethodsObj, "notsolid",        GScr_Meth_NotSolid );
    G_Scr_AddMethod( entMethodsObj, "solid",           GScr_Meth_Solid );
    G_Scr_AddMethod( entMethodsObj, "sethintstring",   GScr_Meth_SetHintString );
    G_Scr_AddMethod( entMethodsObj, "setcursorhint",   GScr_Meth_SetCursorHint );
    G_Scr_AddMethod( entMethodsObj, "setmodel",        GScr_Meth_SetModel );
    G_Scr_AddMethod( entMethodsObj, "istouching",      GScr_Meth_IsTouching );
    G_Scr_AddMethod( entMethodsObj, "attach",          GScr_Meth_Attach );
    G_Scr_AddMethod( entMethodsObj, "detach",          GScr_Meth_Detach );
    G_Scr_AddMethod( entMethodsObj, "detachall",       GScr_Meth_DetachAll );
    G_Scr_AddMethod( entMethodsObj, "getattachsize",   GScr_Meth_GetAttachSize );
    G_Scr_AddMethod( entMethodsObj, "getattachmodelname", GScr_Meth_GetAttachModelName );
    G_Scr_AddMethod( entMethodsObj, "getattachtagname", GScr_Meth_GetAttachTagName );
    G_Scr_AddMethod( entMethodsObj, "getattachignorecollision", GScr_Meth_GetAttachIgnoreCollision );
    G_Scr_AddMethod( entMethodsObj, "playsound",       GScr_Meth_PlaySound );
    G_Scr_AddMethod( entMethodsObj, "playlocalsound",  GScr_Meth_PlayLocalSound );
    G_Scr_AddMethod( entMethodsObj, "playloopsound",   GScr_Meth_PlayLoopSound );
    G_Scr_AddMethod( entMethodsObj, "stoploopsound",   GScr_Meth_StopLoopSound );
    G_Scr_AddMethod( entMethodsObj, "fireturret",      GScr_Meth_FireTurret );
    G_Scr_AddMethod( entMethodsObj, "isturretready",   GScr_Meth_IsTurretReady );
    G_Scr_AddMethod( entMethodsObj, "get_fire_time",   GScr_Meth_GetFireTime );
    G_Scr_AddMethod( entMethodsObj, "getaltheat",      GScr_Meth_NoHeat );
    G_Scr_AddMethod( entMethodsObj, "getaltoverheating", GScr_Meth_NoHeat );
    G_Scr_AddMethod( entMethodsObj, "getgunnerheat",   GScr_Meth_NoHeat );
    G_Scr_AddMethod( entMethodsObj, "getgunneroverheating", GScr_Meth_NoHeat );
    G_Scr_AddMethod( entMethodsObj, "settakedamage",   GScr_Meth_SetTakeDamage );
    gsc_object_set_field( g_scrCtx, entProxyObj, "__call" );

    entGetObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( entGetObj, "name",      GScr_Meth_GetName );
    G_Scr_AddMethod( entGetObj, "origin",    GScr_Meth_GetOrigin );
    G_Scr_AddMethod( entGetObj, "angles",    GScr_Field_GetAngles );
    G_Scr_AddMethod( entGetObj, "health",    GScr_Meth_GetHealth );
    G_Scr_AddMethod( entGetObj, "entitynum", GScr_Meth_GetEntityNumber );
    gsc_object_set_field( g_scrCtx, entProxyObj, "__get" );

    entSetObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( entSetObj, "origin", GScr_Meth_SetOrigin );
    G_Scr_AddMethod( entSetObj, "angles", GScr_Field_SetAngles );
    G_Scr_AddMethod( entSetObj, "health", GScr_Meth_SetHealth );
    gsc_object_set_field( g_scrCtx, entProxyObj, "__set" );

    /* ---- player proxy (inherits from ent proxy) ---- */
    playerProxyObj = gsc_add_tagged_object( g_scrCtx, "#player_proxy" );
    g_scrPlayerProxyRef = gsc_ref( g_scrCtx, playerProxyObj );
    gsc_object_set_proxy( g_scrCtx, playerProxyObj, entProxyObj );

    playerMethodsObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( playerMethodsObj, "getguid",               GScr_Meth_GetGuid );
    G_Scr_AddMethod( playerMethodsObj, "setclientcvar",         GScr_Meth_SetClientCvar );
    G_Scr_AddMethod( playerMethodsObj, "openmenu",              GScr_Meth_OpenMenu );
    G_Scr_AddMethod( playerMethodsObj, "closemenu",             GScr_Meth_CloseMenu );
    G_Scr_AddMethod( playerMethodsObj, "closeingamemenu",       GScr_Meth_CloseInGameMenu );
    G_Scr_AddMethod( playerMethodsObj, "attackbuttonpressed",   GScr_Meth_AttackButtonPressed );
    G_Scr_AddMethod( playerMethodsObj, "usebuttonpressed",      GScr_Meth_UseButtonPressed );
    G_Scr_AddMethod( playerMethodsObj, "meleebuttonpressed",    GScr_Meth_MeleeButtonPressed );
    G_Scr_AddMethod( playerMethodsObj, "playerads",             GScr_Meth_PlayerADS );
    G_Scr_AddMethod( playerMethodsObj, "isonground",            GScr_Meth_IsOnGround );
    G_Scr_AddMethod( playerMethodsObj, "giveweapon",            GScr_Meth_GiveWeapon );
    G_Scr_AddMethod( playerMethodsObj, "takeweapon",            GScr_Meth_TakeWeapon );
    G_Scr_AddMethod( playerMethodsObj, "takeallweapons",        GScr_Meth_TakeAllWeapons );
    G_Scr_AddMethod( playerMethodsObj, "givemaxammo",           GScr_Meth_GiveMaxAmmo );
    G_Scr_AddMethod( playerMethodsObj, "givestartammo",         GScr_Meth_GiveStartAmmo );
    G_Scr_AddMethod( playerMethodsObj, "getfractionstartammo",  GScr_Meth_GetFractionStartAmmo );
    G_Scr_AddMethod( playerMethodsObj, "getfractionmaxammo",    GScr_Meth_GetFractionMaxAmmo );
    G_Scr_AddMethod( playerMethodsObj, "setspawnweapon",        GScr_Meth_SetSpawnWeapon );
    G_Scr_AddMethod( playerMethodsObj, "setweaponslotweapon",   GScr_Meth_SetWeaponSlotWeapon );
    G_Scr_AddMethod( playerMethodsObj, "setweaponslotammo",     GScr_Meth_SetWeaponSlotAmmo );
    G_Scr_AddMethod( playerMethodsObj, "setweaponslotclipammo", GScr_Meth_SetWeaponSlotClipAmmo );
    G_Scr_AddMethod( playerMethodsObj, "setweaponclipammo",     GScr_Meth_SetWeaponClipAmmo );
    G_Scr_AddMethod( playerMethodsObj, "getweaponslotweapon",   GScr_Meth_GetWeaponSlotWeapon );
    G_Scr_AddMethod( playerMethodsObj, "getweaponslotammo",     GScr_Meth_GetWeaponSlotAmmo );
    G_Scr_AddMethod( playerMethodsObj, "getweaponslotclipammo", GScr_Meth_GetWeaponSlotClipAmmo );
    G_Scr_AddMethod( playerMethodsObj, "getcurrentweapon",      GScr_Meth_GetCurrentWeapon );
    G_Scr_AddMethod( playerMethodsObj, "getcurrentoffhand",     GScr_Meth_GetCurrentOffhand );
    G_Scr_AddMethod( playerMethodsObj, "hasweapon",             GScr_Meth_HasWeapon );
    G_Scr_AddMethod( playerMethodsObj, "switchtoweapon",        GScr_Meth_SwitchToWeapon );
    G_Scr_AddMethod( playerMethodsObj, "switchtooffhand",       GScr_Meth_SwitchToOffhand );
    G_Scr_AddMethod( playerMethodsObj, "setclientdvar",         GScr_Meth_SetClientDvar );
    G_Scr_AddMethod( playerMethodsObj, "freezecontrols",        GScr_Meth_FreezeControls );
    G_Scr_AddMethod( playerMethodsObj, "shellshock",            GScr_Meth_Shellshock );
    G_Scr_AddMethod( playerMethodsObj, "disableweapon",         GScr_Meth_DisableWeapon );
    G_Scr_AddMethod( playerMethodsObj, "enableweapon",          GScr_Meth_EnableWeapon );
    G_Scr_AddMethod( playerMethodsObj, "setentertime",          GScr_Meth_SetEnterTime );
    G_Scr_AddMethod( playerMethodsObj, "pingplayer",            GScr_Meth_PingPlayer );
    G_Scr_AddMethod( playerMethodsObj, "sayall",                GScr_Meth_SayAll );
    G_Scr_AddMethod( playerMethodsObj, "sayteam",               GScr_Meth_SayTeam );
    G_Scr_AddMethod( playerMethodsObj, "setviewmodel",          GScr_Meth_SetViewModel );
    G_Scr_AddMethod( playerMethodsObj, "getviewmodel",          GScr_Meth_GetViewModel );
    G_Scr_AddMethod( playerMethodsObj, "cloneplayer",           GScr_Meth_ClonePlayer );
    G_Scr_AddMethod( playerMethodsObj, "dropitem",              GScr_Meth_DropItem );
    G_Scr_AddMethod( playerMethodsObj, "finishplayerdamage",    GScr_Meth_FinishPlayerDamage );
    G_Scr_AddMethod( playerMethodsObj, "allowspectateteam",     GScr_Meth_AllowSpectateTeam );
    G_Scr_AddMethod( playerMethodsObj, "isinvehicle",           GScr_Meth_IsInVehicle );
    G_Scr_AddMethod( playerMethodsObj, "getvehicleowner",       GScr_Meth_GetVehicleOwner );
    gsc_object_set_field( g_scrCtx, playerProxyObj, "__call" );

    playerGetObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( playerGetObj, "score",           GScr_Field_GetScore );
    G_Scr_AddMethod( playerGetObj, "deaths",          GScr_Field_GetDeaths );
    G_Scr_AddMethod( playerGetObj, "maxhealth",       GScr_Field_GetMaxHealth );
    G_Scr_AddMethod( playerGetObj, "sessionteam",     GScr_Field_GetSessionTeam );
    G_Scr_AddMethod( playerGetObj, "sessionstate",    GScr_Field_GetSessionState );
    G_Scr_AddMethod( playerGetObj, "spectatorclient", GScr_Field_GetSpectatorClient );
    G_Scr_AddMethod( playerGetObj, "archivetime",     GScr_Field_GetArchiveTime );
    gsc_object_set_field( g_scrCtx, playerProxyObj, "__get" );

    playerSetObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( playerSetObj, "score",           GScr_Field_SetScore );
    G_Scr_AddMethod( playerSetObj, "deaths",          GScr_Field_SetDeaths );
    G_Scr_AddMethod( playerSetObj, "maxhealth",       GScr_Field_SetMaxHealth );
    G_Scr_AddMethod( playerSetObj, "sessionteam",     GScr_Field_SetSessionTeam );
    G_Scr_AddMethod( playerSetObj, "sessionstate",    GScr_Field_SetSessionState );
    G_Scr_AddMethod( playerSetObj, "spectatorclient", GScr_Field_SetSpectatorClient );
    G_Scr_AddMethod( playerSetObj, "archivetime",     GScr_Field_SetArchiveTime );
    gsc_object_set_field( g_scrCtx, playerProxyObj, "__set" );

    /* ---- HUD element proxy ---- */
    hudProxyObj = gsc_add_tagged_object( g_scrCtx, "#hudelem_proxy" );
    g_scrHudElemProxyRef = gsc_ref( g_scrCtx, hudProxyObj );

    hudSetObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( hudSetObj, "x",     GScr_Field_SetHudX );
    G_Scr_AddMethod( hudSetObj, "y",     GScr_Field_SetHudY );
    G_Scr_AddMethod( hudSetObj, "alpha", GScr_Field_SetHudAlpha );
    gsc_object_set_field( g_scrCtx, hudProxyObj, "__set" );

    hudMethodsObj = gsc_add_object( g_scrCtx );
    G_Scr_AddMethod( hudMethodsObj, "settext",       GScr_Meth_Hud_SetText );
    G_Scr_AddMethod( hudMethodsObj, "setshader",     GScr_Meth_Hud_SetShader );
    G_Scr_AddMethod( hudMethodsObj, "settimer",      GScr_Meth_Hud_SetTimer );
    G_Scr_AddMethod( hudMethodsObj, "settimerup",    GScr_Meth_Hud_SetTimerUp );
    G_Scr_AddMethod( hudMethodsObj, "settenthstimer", GScr_Meth_Hud_SetTenthsTimer );
    G_Scr_AddMethod( hudMethodsObj, "setvalue",      GScr_Meth_Hud_SetValue );
    G_Scr_AddMethod( hudMethodsObj, "fadeovertime",  GScr_Meth_Hud_FadeOverTime );
    G_Scr_AddMethod( hudMethodsObj, "moveovertime",  GScr_Meth_Hud_MoveOverTime );
    G_Scr_AddMethod( hudMethodsObj, "scaleovertime", GScr_Meth_Hud_ScaleOverTime );
    G_Scr_AddMethod( hudMethodsObj, "destroy",       GScr_Meth_Hud_Destroy );
    G_Scr_AddMethod( hudMethodsObj, "delete",        GScr_Meth_Hud_Destroy );
    gsc_object_set_field( g_scrCtx, hudProxyObj, "__call" );

    /* ---- level object (CoD compat global) ---- */
    levelObj = gsc_add_tagged_object( g_scrCtx, "#level" );
    gsc_object_set_proxy( g_scrCtx, levelObj, entProxyObj );
    gsc_set_global( g_scrCtx, "level" );

    /* ---- game object ---- */
    gsc_add_tagged_object( g_scrCtx, "#game" );
    gsc_set_global( g_scrCtx, "game" );

    /* ---- anim object ---- */
    gsc_add_tagged_object( g_scrCtx, "#anim" );
    gsc_set_global( g_scrCtx, "anim" );

    /* ---- default self = level ---- */
    gsc_get_global( g_scrCtx, "level" );
    gsc_set_global( g_scrCtx, "self" );
}

/* =========================================================================
   Create and register a GSC entity object for a connected client.
   ========================================================================= */
static void G_Scr_CreatePlayerObj( int clientNum )
{
    if ( !g_scrCtx || clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return;
    }
    G_Scr_CreateEntityObject( &g_entities[ clientNum ], qfalse );
}

/* =========================================================================
   Swap the GSC "self" global to the given player entity object.
   Must be called before any callback that needs self = player.
   ========================================================================= */
static void G_Scr_SetSelfToPlayer( int clientNum )
{
    char globalName[ 32 ];
    int  topBefore;

    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return;
    }

    if ( g_scrPlayerRefs[ clientNum ] == GSC_NOREF ) {
        G_Scr_CreatePlayerObj( clientNum );
    }
    if ( g_scrPlayerRefs[ clientNum ] == GSC_NOREF ) {
        return;
    }

    Com_sprintf( globalName, sizeof( globalName ), "player_%d", clientNum );

    topBefore = gsc_top( g_scrCtx );
    gsc_get_global( g_scrCtx, globalName );

    if ( gsc_top( g_scrCtx ) > topBefore ) {
        if ( gsc_type( g_scrCtx, -1 ) == GSC_TYPE_OBJECT ) {
            gsc_set_global( g_scrCtx, "self" );
        } else {
            gsc_pop( g_scrCtx, 1 );
        }
    }
}

/* =========================================================================
   Try to call a function in g_scrCallbackFile.
   Silently ignores GSC_NOT_FOUND (callback not in this script).
   ========================================================================= */
static void G_Scr_ExecCallback( const char *fnName )
{
    int status;
    if ( !g_scrActive || !g_scrCtx || !g_scrCallbackFile[0] ) {
        return;
    }
    status = gsc_call( g_scrCtx, g_scrCallbackFile, fnName, 0 );
    if ( status != GSC_OK && status != GSC_NOT_FOUND ) {
        G_Printf( "GSC: error in %s::%s (status %d)\n",
                  g_scrCallbackFile, fnName, status );
    }
}

/* Same but sets self = player before calling */
static void G_Scr_ExecPlayerCallback( int clientNum, const char *fnName )
{
    if ( !g_scrActive || !g_scrCtx || !g_scrCallbackFile[0] ) {
        return;
    }
    G_Scr_SetSelfToPlayer( clientNum );
    G_Scr_ExecCallback( fnName );
}

// looks for a script where G_Scr_ReadFile would; the source is freed with the rest
static qboolean G_Scr_ScriptExists( const char *script )
{
    int status;
    return G_Scr_ReadFile( NULL, script, &status ) != NULL;
}

static void G_Scr_UnknownBuiltin( void *ctx, const char *name, int isMethod )
{
    (void)ctx;
    G_Printf( "GSC: builtin %s '%s' is not implemented, returning undefined\n",
              isMethod ? "method" : "function", name );
}

/* =========================================================================
   G_Scr_Init  —  called at the end of G_InitGame
   ========================================================================= */
void G_Scr_Init( int restart )
{
    memset( g_scrMoves, 0, sizeof( g_scrMoves ) );
    memset( g_scrTurns, 0, sizeof( g_scrTurns ) );
    gsc_CreateOptions opts;
    char              serverinfo[ MAX_INFO_STRING ];
    const char       *mapnameRaw;
    char              gametypeCvar[ 64 ];
    g_scrStartup_t    plan;
    int               i;
    int               status;
    qboolean          gametypeOk;
    qboolean          callbackOk;
    qboolean          mapOk;

    /* Reset state */
    g_scrCtx     = NULL;
    g_scrActive  = qfalse;
    g_scrSources = NULL;
    G_Scr_HoldLevelMain( NULL );
    G_Scr_ResetRefs();
    Com_Memset( g_scrEntityObjAlive, 0, sizeof( g_scrEntityObjAlive ) );
    Com_Memset( g_scrAttachStates, 0, sizeof( g_scrAttachStates ) );
    Com_Memset( g_scrViewModels, 0, sizeof( g_scrViewModels ) );
    Com_Memset( g_scrCharacterKeys, 0, sizeof( g_scrCharacterKeys ) );
    g_scrDeferredMenuCount = 0;
#ifdef STANDALONE
    /* Clear script menu configstrings from previous map */
    for ( i = 0; i < MAX_SCRIPT_MENUS; i++ ) {
        trap_SetConfigstring( CS_SCRIPT_MENUS + i, "" );
    }
#endif
    Com_Memset( g_scrObjectives, 0, sizeof( g_scrObjectives ) );
    G_Scr_Hud_ResetAll( qfalse );
    g_scrCallbackFile[0] = '\0';

    /* Determine map name and gametype */
    trap_GetServerinfo( serverinfo, sizeof( serverinfo ) );
    mapnameRaw = Info_ValueForKey( serverinfo, "mapname" );
    trap_Cvar_VariableStringBuffer( "g_gametype", gametypeCvar, sizeof( gametypeCvar ) );
    G_ScrPlanStartup( mapnameRaw, gametypeCvar, G_Scr_ScriptExists, &plan );
    if ( !plan.mapName[0] ) {
        G_Printf( "GSC: no mapname in serverinfo, scripting disabled\n" );
        return;
    }
    g_scrMode = plan.mode;

    // g_gametype holds Q3's numbers, clients need the script's name
    trap_Cvar_Register( NULL, "g_scriptGametype", "", CVAR_SERVERINFO | CVAR_ROM );
    trap_Cvar_Set( "g_scriptGametype", plan.gametype );

    if ( plan.mode == G_SCR_MODE_GAMETYPE ) {
        G_Printf( "GSC: map '%s' (raw '%s')  gametype '%s'\n",
                  plan.mapName, mapnameRaw ? mapnameRaw : "", plan.gametype );
    } else {
        G_Printf( "GSC: map '%s' (raw '%s')  level script, no gametype\n",
                  plan.mapName, mapnameRaw ? mapnameRaw : "" );
    }

    /* Create context */
    Com_Memset( &opts, 0, sizeof( opts ) );
    opts.allocate_memory          = G_Scr_AllocMem;
    opts.free_memory              = G_Scr_FreeMem;
    opts.read_file                = G_Scr_ReadFile;
    opts.unknown_builtin          = G_Scr_UnknownBuiltin;
    opts.verbose                  = 0;
    opts.main_memory_size         = G_SCR_MAIN_MEMORY; /* mostly script threads */
    opts.temp_memory_size         = G_SCR_TEMP_MEMORY;
    opts.string_table_memory_size = G_SCR_STRING_MEMORY;
    opts.default_self             = "self";
    opts.max_threads              = G_SCR_MAX_THREADS;

    g_scrCtx = gsc_create( opts );
    if ( !g_scrCtx ) {
        G_Printf( "GSC: failed to create context\n" );
        return;
    }

    g_scrNumKeyTypes = 0;
    G_Scr_LoadKeyTypes( "radiant/keys.txt" );
    G_Scr_LoadKeyTypes( "radiant/gmi_keys.txt" );

    G_Scr_RegisterFunctions();
    G_Scr_CreateGlobals();

    g_scrKeepPersist = qfalse;
    G_Scr_ReadPersist( restart );
    gsc_get_global( g_scrCtx, "game" );
    G_Scr_LoadPersist( -1 );
    gsc_pop( g_scrCtx, 1 );

    /*
     CoD1 MP loading order (matches GScr_LoadGameTypeScript in CoD2):
       1. Gametype script  — sets level.callback* and registers game logic
          (auto-loads _callbacksetup and _teams/_spawnlogic as dependencies
           via maps\mp\gametypes\... :: cross-file call syntax)
       2. _callbacksetup   — always compile explicitly too, as the GSC library
          may not yet resolve the CoD-style :: cross-file dependency notation
       3. Map script       — sets game["allies"]/["axis"], loads _load/_fx etc.
     A single player level has only the map script.
    */
    gametypeOk = qfalse;
    callbackOk = qfalse;
    if ( plan.mode == G_SCR_MODE_GAMETYPE ) {
        gametypeOk = G_Scr_CompileScript( plan.gametypeScript );
        callbackOk = G_Scr_CompileScript( plan.callbackScript ); /* explicit, safe to dup */
    }

    mapOk = G_Scr_CompileScript( plan.mapScript );
    if ( !mapOk && plan.mapScriptFallback[0] ) {
        mapOk = G_Scr_CompileScript( plan.mapScriptFallback );
        if ( mapOk ) {
            Q_strncpyz( plan.mapScript, plan.mapScriptFallback, sizeof( plan.mapScript ) );
        }
    }

    if ( !gametypeOk && !callbackOk && !mapOk ) {
        G_Printf( "GSC: no scripts found for map '%s' gametype '%s', "
                  "scripting disabled\n", plan.mapName, plan.gametype );
        gsc_destroy( g_scrCtx );
        G_Scr_FreeSources();
        g_scrCtx = NULL;
        return;
    }

    /* Link all compiled files together */
    status = gsc_link( g_scrCtx );
    G_Scr_FreeSources(); /* source text no longer needed after link */

    if ( status != GSC_OK ) {
        G_Printf( "GSC: link failed (status %d)\n", status );
        gsc_destroy( g_scrCtx );
        g_scrCtx = NULL;
        return;
    }

    /*
     Choose which file holds the CodeCallback_* entry points.
     _callbacksetup is the canonical location; fall back to gametype or map.
    */
    if ( gametypeOk && callbackOk ) {
        Q_strncpyz( g_scrCallbackFile, plan.callbackScript,
                    sizeof( g_scrCallbackFile ) );
    } else if ( gametypeOk ) {
        Q_strncpyz( g_scrCallbackFile, plan.gametypeScript,
                    sizeof( g_scrCallbackFile ) );
    } else if ( mapOk ) {
        Q_strncpyz( g_scrCallbackFile, plan.mapScript,
                    sizeof( g_scrCallbackFile ) );
    } else {
        g_scrCallbackFile[0] = '\0';
    }

    /* no gametype, no CodeCallback_* hooks */
    if ( !gametypeOk ) {
        g_scrCallbackFile[0] = '\0';
    }
    if ( !gametypeOk && plan.mode == G_SCR_MODE_GAMETYPE ) {
        G_Printf( "GSC: gametype '%s' unavailable; CodeCallback_* hooks disabled\n",
                  plan.gametypeScript );
    }

    g_scrActive = qtrue;
    if ( g_scrCallbackFile[0] ) {
        G_Printf( "GSC: scripting active  callbacks in '%s'\n", g_scrCallbackFile );
    } else {
        G_Printf( "GSC: scripting active  callbacks disabled\n" );
    }

    /* Fresh HUD state per map and stable object handles for all live entities. */
    G_Scr_Hud_ResetAll( qtrue );
    for ( i = 0; i < level.num_entities; i++ ) {
        if ( g_entities[ i ].inuse ) {
            G_Scr_CreateEntityObject( &g_entities[ i ], qfalse );
        }
    }

    /* Map main(), then gametype main(), then CodeCallback_StartGameType(),
       which calls level.callbackStartGameType() */
    // a level script reads level.player, so it waits for the player
    if ( plan.mode == G_SCR_MODE_LEVEL ) {
        G_Scr_HoldLevelMain( mapOk ? plan.mapScript : NULL );
    } else {
        G_Scr_RunLevelMains( g_scrCtx, plan.mapScript, mapOk, plan.gametypeScript, gametypeOk );
    }

    if ( g_scrCallbackFile[0] ) {
        G_Scr_ExecCallback( "CodeCallback_StartGameType" );
        gsc_update( g_scrCtx, 0.0f );
    }

}

/* =========================================================================
   G_Scr_Shutdown  —  called at the start of G_ShutdownGame
   ========================================================================= */
void G_Scr_Shutdown( void )
{
    int i;

    if ( g_scrActive ) {
        G_Scr_Hud_ResetAll( qtrue );
    }

    if ( g_scrCtx && g_scrKeepPersist ) {
        G_Scr_SavePersist();
        g_scrKeepPersist = qfalse;
    }

    if ( g_scrCtx ) {
        gsc_destroy( g_scrCtx );
        g_scrCtx = NULL;
    }
    G_Scr_FreeSources();
    G_Scr_ResetRefs();
    for ( i = 0; i < MAX_GENTITIES; i++ ) {
        G_Scr_ClearSpawnVars( i );
    }
    Com_Memset( g_scrEntityObjAlive, 0, sizeof( g_scrEntityObjAlive ) );
    Com_Memset( g_scrHudElems, 0, sizeof( g_scrHudElems ) );
    Com_Memset( g_scrAttachStates, 0, sizeof( g_scrAttachStates ) );
    Com_Memset( g_scrViewModels, 0, sizeof( g_scrViewModels ) );
    G_FxReset();
    Com_Memset( g_scrObjectives, 0, sizeof( g_scrObjectives ) );
    g_scrCallbackFile[0] = '\0';
    g_scrActive = qfalse;
}

/* =========================================================================
   Character publishing: other players' clients draw what the stock character
   script put on each player, plus the weapon in their hand (CS_CHARACTERS)
   ========================================================================= */

static void G_Scr_AddCharacterPart( character_t *ch, const char *model, const char *tag )
{
    characterPart_t *part;
    char             path[ MAX_QPATH ];

    if ( ch->numParts >= CHARACTER_MAX_PARTS || Q_stricmpn( model, "xmodel/", 7 ) ) {
        return;
    }
    Q_strncpyz( path, model, sizeof( path ) );
    part = &ch->parts[ ch->numParts++ ];
    part->model = G_ModelIndex( path );
    Q_strncpyz( part->tag, tag, sizeof( part->tag ) );
}

static void G_Scr_PublishCharacters( void )
{
    int i, j;

    for ( i = 0; i < level.maxclients; i++ ) {
        gentity_t          *ent = &g_entities[ i ];
        gclient_t          *cl = &level.clients[ i ];
        G_ScrAttachState_t *state = &g_scrAttachStates[ i ];
        const char         *body = "";
        const char         *weapon = "";
        char                key[ MAX_STRING_CHARS ];
        char                text[ MAX_INFO_STRING ];
        character_t         ch;
        weaponDef_t         wd;

        if ( cl->pers.connected == CON_CONNECTED && ent->model &&
             !Q_stricmpn( ent->model, "xmodel/", 7 ) ) {
            body = ent->model;
            if ( cl->currentWeaponSlot >= 0 ) {
                weapon = cl->weaponSlots[ cl->currentWeaponSlot ].name;
            }
        }

        key[ 0 ] = '\0';
        if ( body[ 0 ] ) {
            Com_sprintf( key, sizeof( key ), "%s|%s", body, weapon );
            for ( j = 0; j < state->count; j++ ) {
                Q_strcat( key, sizeof( key ),
                          va( "|%s:%s", state->slot[ j ].model, state->slot[ j ].tag ) );
            }
        }
        if ( !strcmp( key, g_scrCharacterKeys[ i ] ) ) {
            continue;
        }
        Q_strncpyz( g_scrCharacterKeys[ i ], key, sizeof( g_scrCharacterKeys[ i ] ) );

        memset( &ch, 0, sizeof( ch ) );
        if ( body[ 0 ] ) {
            G_Scr_AddCharacterPart( &ch, body, "" );
            for ( j = 0; j < state->count; j++ ) {
                G_Scr_AddCharacterPart( &ch, state->slot[ j ].model, state->slot[ j ].tag );
            }
            if ( weapon[ 0 ] && BG_ParseWeaponDef( weapon, &wd ) ) {
                Q_strncpyz( ch.weapon, weapon, sizeof( ch.weapon ) );
                Q_strncpyz( ch.weaponClass, wd.weaponClass, sizeof( ch.weaponClass ) );
                if ( wd.worldModel[ 0 ] ) {
                    G_Scr_AddCharacterPart( &ch, wd.worldModel, "tag_weapon_right" );
                }
            }
        }
        BG_CharacterEncode( &ch, text, sizeof( text ) );
        trap_SetConfigstring( CS_CHARACTERS + i, text );
    }
}

/* =========================================================================
   G_Scr_Frame  —  called once per game frame from G_RunFrame
   ========================================================================= */
void G_Scr_Frame( float dt )
{
    int i;

    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }

    /* Fire deferred auto-menu-responses before the VM tick so the
       notification arrives in the same frame the thread resumes. */
    if ( g_scrDeferredMenuCount > 0 ) {
        int count = g_scrDeferredMenuCount;
        G_ScrDeferredMenu_t pending[ G_SCR_MAX_DEFERRED_MENUS ];
        Com_Memcpy( pending, g_scrDeferredMenus, sizeof( G_ScrDeferredMenu_t ) * count );
        g_scrDeferredMenuCount = 0;

        for ( i = 0; i < count; i++ ) {
            G_Scr_PlayerMenuResponse( pending[ i ].clientNum,
                                      pending[ i ].menu,
                                      pending[ i ].response );
        }
    }

    G_Scr_RunMoves();   /* before the scripts, so movedone resumes them this frame */
    gsc_update( g_scrCtx, dt );
    G_Scr_Hud_UpdateTimers();
    G_Scr_Hud_SendMoved();
    G_Scr_PublishCharacters();
}

qboolean G_Scr_IsActive( void )
{
    return g_scrActive && g_scrCtx;
}

qboolean G_Scr_HasGametype( void )
{
    return G_Scr_IsActive() && g_scrMode == G_SCR_MODE_GAMETYPE;
}

/* =========================================================================
   Entity lifecycle callbacks
   ========================================================================= */

void G_Scr_EntitySpawned( gentity_t *ent )
{
    int entNum;

    if ( !g_scrActive || !g_scrCtx || !ent ) {
        return;
    }

    if ( !G_Scr_GetEntityNum( ent, &entNum ) || entNum < MAX_CLIENTS ) {
        return;
    }

    G_Scr_ClearEntityRuntimeState( entNum );
    G_Scr_CreateEntityObject( ent, qfalse );
}

/* Keep a map entity's key/values (e.g. script_gameobjectname) for its script
   object.  Called from g_spawn.c after the spawn function runs, while
   level.spawnVars[] is still populated. */
void G_Scr_SetEntitySpawnVars( gentity_t *ent )
{
    char globalName[ 32 ];
    int  topBefore, entNum;

    /* the spawn function may have freed the entity (info_null and friends) */
    if ( !ent || !ent->inuse || !G_Scr_GetEntityNum( ent, &entNum ) ||
         entNum < MAX_CLIENTS ) {
        return;
    }

    G_Scr_StoreSpawnVars( entNum );

    if ( !g_scrActive || !g_scrCtx || !g_scrEntityObjAlive[ entNum ] ) {
        return;
    }

    G_Scr_GetEntityGlobalName( entNum, globalName, sizeof( globalName ) );
    topBefore = gsc_top( g_scrCtx );
    gsc_get_global( g_scrCtx, globalName );
    if ( gsc_top( g_scrCtx ) <= topBefore ) {
        return;
    }
    if ( gsc_type( g_scrCtx, -1 ) == GSC_TYPE_OBJECT ) {
        G_Scr_ApplySpawnVars( g_scrCtx, gsc_top( g_scrCtx ) - 1, ent, entNum );
    }
    gsc_pop( g_scrCtx, 1 );
}

void G_Scr_EntityFreed( gentity_t *ent )
{
    /* the next entity in this slot must not move as this one did */
    g_scrMoves[ ent - g_entities ].active = qfalse;
    g_scrTurns[ ent - g_entities ].active = qfalse;

    char globalName[ 32 ];
    int  entNum;

    if ( !G_Scr_GetEntityNum( ent, &entNum ) || entNum < MAX_CLIENTS ) {
        return;
    }

    VectorCopy( ent->r.currentOrigin, g_scrFreedOrigin[ entNum ] );

    /* before the context check: entities are also freed while the map spawns */
    G_Scr_ClearSpawnVars( entNum );

    if ( !g_scrCtx ) {
        return;
    }

    G_Scr_ClearEntityRuntimeState( entNum );

    if ( !g_scrEntityObjAlive[ entNum ] ) {
        return;
    }

    G_Scr_GetEntityGlobalName( entNum, globalName, sizeof( globalName ) );
    G_Scr_ClearGlobal( globalName );
    g_scrEntityObjAlive[ entNum ] = qfalse;
}

/* =========================================================================
   Player lifecycle callbacks
   ========================================================================= */

static void G_Scr_NotifyPlayer( int clientNum, const char *eventName, int numArgs )
{
    if ( !g_scrActive || !g_scrCtx || !eventName || !eventName[0] ) {
        return;
    }

    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return;
    }

    if ( g_scrPlayerRefs[ clientNum ] == GSC_NOREF ) {
        G_Scr_CreatePlayerObj( clientNum );
    }

    if ( g_scrPlayerRefs[ clientNum ] == GSC_NOREF ) {
        return;
    }

    gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ clientNum ] );
    gsc_notify( g_scrCtx, gsc_top( g_scrCtx ) - 1, eventName, numArgs );
    gsc_pop( g_scrCtx, 1 );
}

static void G_Scr_NotifyEntity( gentity_t *ent, const char *eventName )
{
    int entNum, top;

    if ( !G_Scr_GetEntityNum( ent, &entNum ) || !g_scrEntityObjAlive[ entNum ] ) {
        return;
    }
    top = gsc_top( g_scrCtx );
    G_Scr_PushEntityObject( g_scrCtx, ent );
    gsc_notify( g_scrCtx, top, eventName, 0 );
    gsc_pop( g_scrCtx, 1 );
}

/* `player` may be something else, such as the world after a scripted explosion */
void G_Scr_Trigger( gentity_t *trigger, gentity_t *player )
{
    G_Scr_EntityNotify( trigger, "trigger", player );
}

void G_Scr_EntityNotify( gentity_t *trigger, const char *name, gentity_t *player )
{
    int clientNum, entNum, top, numArgs = 0;

    /* an entity that no script has asked for has nothing waiting on it */
    if ( !g_scrActive || !g_scrCtx ||
         !G_Scr_GetEntityNum( trigger, &entNum ) || !g_scrEntityObjAlive[ entNum ] ) {
        return;
    }

    top = gsc_top( g_scrCtx );
    G_Scr_PushEntityObject( g_scrCtx, trigger );
    if ( G_Scr_GetClientNumForEntity( player, &clientNum ) &&
         g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ clientNum ] );
        numArgs = 1;
    }
    gsc_notify( g_scrCtx, top, name, numArgs );
    gsc_pop( g_scrCtx, 1 );
}

/* A vehicle's "activated" and "deactivated": the entity is told who (and, on
 * activation, which seat), the player which way round. */
void G_Scr_VehicleNotify( gentity_t *vehicle, const char *name, int seat, gentity_t *player )
{
    int clientNum, entNum, top, numArgs = 0;

    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }
    if ( G_Scr_GetClientNumForEntity( player, &clientNum ) &&
         g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
        G_Scr_NotifyPlayer( clientNum, seat ? "vehicle_activated" : "vehicle_deactivated", 0 );
    } else {
        player = NULL;
    }
    if ( !G_Scr_GetEntityNum( vehicle, &entNum ) || !g_scrEntityObjAlive[ entNum ] ) {
        return;
    }
    top = gsc_top( g_scrCtx );
    G_Scr_PushEntityObject( g_scrCtx, vehicle );
    if ( seat ) {
        gsc_add_int( g_scrCtx, seat );
        numArgs++;
    }
    if ( player ) {
        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ clientNum ] );
        numArgs++;
    }
    gsc_notify( g_scrCtx, top, name, numArgs );
    gsc_pop( g_scrCtx, 1 );
}

void G_Scr_PlayerConnect( int clientNum )
{
    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }

    G_Scr_ClearEntityRuntimeState( clientNum );
    G_Scr_CreatePlayerObj( clientNum );
    if ( g_scrPersist[ 0 ] && g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
        int top = gsc_top( g_scrCtx );

        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ clientNum ] );
        gsc_object_get_field( g_scrCtx, top, "pers" );
        G_Scr_LoadPersist( clientNum );
        gsc_pop( g_scrCtx, gsc_top( g_scrCtx ) - top );
    }
    G_Scr_Hud_SendAllToClient( clientNum );
    G_Scr_ExecPlayerCallback( clientNum, "CodeCallback_PlayerConnect" );
}

void G_Scr_PlayerBegin( int clientNum )
{
    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }

    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return;
    }

    G_Scr_Hud_SendAllToClient( clientNum );
    G_Scr_RunHeldLevelMain( g_scrCtx );
    G_Scr_NotifyPlayer( clientNum, "begin", 0 );

    /* Run woken threads immediately so the script can open menus
       before the client's first frame renders. */
    gsc_update( g_scrCtx, 0.0f );
}

/* Read a string field from the game[] GSC object.
   Returns a static buffer — copy if you need to keep it. */
static const char *G_Scr_GetGameField( const char *field )
{
    static char buf[ MAX_QPATH ];
    int topB, top;
    const char *val = NULL;

    buf[0] = '\0';
    if ( !g_scrCtx ) return buf;

    topB = gsc_top( g_scrCtx );
    gsc_get_global( g_scrCtx, "game" );
    top = gsc_top( g_scrCtx );
    G_Printf( "  GetGameField('%s'): topB=%d top=%d type=%d\n",
              field, topB, top,
              top > topB ? gsc_type( g_scrCtx, top - 1 ) : -1 );
    if ( top > topB &&
         gsc_type( g_scrCtx, top - 1 ) == GSC_TYPE_OBJECT ) {
        int gObj = top - 1;
        gsc_object_get_field( g_scrCtx, gObj, field );
        top = gsc_top( g_scrCtx );
        G_Printf( "  field type=%d\n",
                  gsc_type( g_scrCtx, top - 1 ) );
        if ( gsc_type( g_scrCtx, top - 1 ) == GSC_TYPE_STRING ||
             gsc_type( g_scrCtx, top - 1 ) == GSC_TYPE_INTERNED_STRING )
            val = gsc_to_string( g_scrCtx, top - 1 );
        if ( val )
            Q_strncpyz( buf, val, sizeof( buf ) );
        gsc_pop( g_scrCtx, 1 );
    }
    if ( gsc_top( g_scrCtx ) > topB )
        gsc_pop( g_scrCtx, gsc_top( g_scrCtx ) - topB );

    return buf;
}

/* After certain menu responses, open the next menu on the client.
   This works around a VM bug where game["menu_team"] evaluates to
   the wrong value inside the script but reads correctly from C. */
/* Open the next script menu on the client by looking up the correct
   menu name from game[] fields (C-side, bypassing the VM arg bug)
   and sending the configstring index. */
static void G_Scr_OpenNextMenu( int clientNum, const char *menu, const char *response )
{
    const char *nextMenu = NULL;
    int idx;

    if ( !menu || !response ) return;

    /* serverinfo closed → open team menu */
    if ( !Q_stricmpn( menu, "serverinfo_", 11 ) &&
         !Q_stricmp( response, "close" ) ) {
        nextMenu = G_Scr_GetGameField( "menu_team" );
    }
    /* team selected → open weapon menu */
    else if ( !Q_stricmpn( menu, "team_", 5 ) &&
              Q_stricmp( response, "close" ) &&
              Q_stricmp( response, "open" ) ) {
        if ( !Q_stricmp( response, "allies" ) ||
             !Q_stricmp( response, "autoassign" ) ) {
            nextMenu = G_Scr_GetGameField( "menu_weapon_allies" );
        }
        if ( !nextMenu || !nextMenu[0] ) {
            nextMenu = G_Scr_GetGameField( "menu_weapon_axis" );
        }
    }

    if ( nextMenu && nextMenu[0] ) {
        idx = G_Scr_GetMenuIndex( nextMenu );
        if ( idx >= 0 ) {
            trap_SendServerCommand( clientNum, va( "t %d", idx ) );
        } else {
            /* Not precached — send name directly */
            trap_SendServerCommand( clientNum, va( "t %s", nextMenu ) );
        }
    }
}

void G_Scr_PlayerMenuResponse( int clientNum, const char *menu, const char *response )
{
    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }

    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return;
    }

    /* Push args then use standard G_Scr_NotifyPlayer which pushes object
       and calls gsc_notify(numArgs). gsc_notify reads numArgs items from
       the top of the stack — but the object is also on top. To avoid
       the object being read as an arg, push args AFTER the object. */
    if ( g_scrPlayerRefs[ clientNum ] == GSC_NOREF ) {
        G_Scr_CreatePlayerObj( clientNum );
    }
    if ( g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ clientNum ] );
        gsc_add_string( g_scrCtx, menu ? menu : "" );
        gsc_add_string( g_scrCtx, response ? response : "" );
        /* Object is at sp-3, args at sp-2 and sp-1.
           gsc_notify reads nargs=2 from top = the 2 strings. Correct. */
        gsc_notify( g_scrCtx, gsc_top( g_scrCtx ) - 3, "menuresponse", 2 );
        gsc_pop( g_scrCtx, 1 );  /* pop object */
    }
}

void G_Scr_PlayerDisconnect( int clientNum )
{
    char globalName[ 32 ];
    int  i;

    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }

    G_Scr_ClearEntityRuntimeState( clientNum );

    G_Scr_PlayerMenuResponse( clientNum, "disconnect", "-1" );
    G_Scr_ExecPlayerCallback( clientNum, "CodeCallback_PlayerDisconnect" );

    /* Advance any disconnect-triggered threads */
    gsc_update( g_scrCtx, 0.0f );

    /* Clear the player global so the object can be GC'd */
    Com_sprintf( globalName, sizeof( globalName ), "player_%d", clientNum );
    G_Scr_ClearGlobal( globalName );

    if ( g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
        gsc_unref( g_scrCtx, g_scrPlayerRefs[ clientNum ] );
        g_scrPlayerRefs[ clientNum ] = GSC_NOREF;
    }

    for ( i = 0; i < G_SCR_MAX_HUDELEMS; i++ ) {
        G_ScrHudElem_t *hud = &g_scrHudElems[ i ];
        if ( hud->inuse &&
             hud->scope == G_SCR_HUD_SCOPE_CLIENT &&
             hud->owner == clientNum ) {
            Com_Memset( hud, 0, sizeof( *hud ) );
        }
    }
}

void G_Scr_PlayerSpawn( int clientNum )
{
    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }

    if ( g_scrPlayerRefs[ clientNum ] == GSC_NOREF ) {
        G_Scr_CreatePlayerObj( clientNum );
    }

    /* Update the userdata pointer/fields in case the entity was re-initialised. */
    if ( g_scrPlayerRefs[ clientNum ] != GSC_NOREF ) {
        char globalName[ 32 ];
        int  topBefore, entObjIdx;

        Com_sprintf( globalName, sizeof( globalName ), "player_%d", clientNum );
        topBefore = gsc_top( g_scrCtx );
        gsc_get_global( g_scrCtx, globalName );
        if ( gsc_top( g_scrCtx ) > topBefore ) {
            if ( gsc_type( g_scrCtx, -1 ) == GSC_TYPE_OBJECT ) {
                entObjIdx = gsc_top( g_scrCtx ) - 1;
                gsc_object_set_userdata( g_scrCtx, entObjIdx,
                                         &g_entities[ clientNum ] );
                G_Scr_SetEntityObjectFields( g_scrCtx, entObjIdx, &g_entities[ clientNum ] );
            }
            gsc_pop( g_scrCtx, 1 );
        }
    }

    G_Scr_Hud_SendAllToClient( clientNum );
    G_Scr_ExecPlayerCallback( clientNum, "CodeCallback_PlayerSpawn" );
}

/* The callbacks want the weapon's name; take the one the attacker holds */
static const char *G_Scr_HeldWeapon( const gentity_t *attacker )
{
    if ( attacker && attacker->client && attacker->client->currentWeaponSlot >= 0 ) {
        return attacker->client->weaponSlots[ attacker->client->currentWeaponSlot ].name;
    }
    return "none";
}

/* a map's machine gun is the weapon of what it does, not the one held */
static const char *G_Scr_DamageWeapon( const char *weapon, const gentity_t *inflictor,
                                       const gentity_t *attacker )
{
    if ( weapon && weapon[0] ) {
        return weapon;
    }
    weapon = G_TurretWeaponName( inflictor );
    return weapon ? weapon : G_Scr_HeldWeapon( attacker );
}

/*
 * CoD1 CodeCallback_PlayerKilled(eInflictor, eAttacker, iDamage, sMeansOfDeath,
 *                                sWeapon, vDir, sHitLoc)
 * 7 args
 */
void G_Scr_PlayerKilled( int clientNum, gentity_t *inflictor, gentity_t *attacker,
                         int damage, int mod, const char *weapon, vec3_t dir,
                         int hitLoc )
{
    int attackerNum;
    float vdir[3] = { 0, 0, 0 };

    if ( !g_scrActive || !g_scrCtx ) {
        return;
    }
    if ( !g_scrCallbackFile[0] ) {
        return;
    }

    attackerNum = ( attacker && attacker->client )
                  ? attacker->s.number : ENTITYNUM_WORLD;

    G_Scr_SetSelfToPlayer( clientNum );

    /* eInflictor */
    if ( inflictor && inflictor->client &&
         g_scrPlayerRefs[ inflictor->s.number ] != GSC_NOREF ) {
        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ inflictor->s.number ] );
    } else {
        gsc_add_int( g_scrCtx, inflictor ? inflictor->s.number : ENTITYNUM_WORLD );
    }
    /* eAttacker */
    if ( attacker && attacker->client
         && g_scrPlayerRefs[ attackerNum ] != GSC_NOREF ) {
        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ attackerNum ] );
    } else {
        gsc_add_int( g_scrCtx, attackerNum );
    }
    /* iDamage */
    gsc_add_int( g_scrCtx, damage );
    /* sMeansOfDeath */
    if ( mod >= 0 && mod < MOD_NUM ) {
        gsc_add_string( g_scrCtx, modNames[mod] );
    } else {
        gsc_add_string( g_scrCtx, "MOD_UNKNOWN" );
    }
    /* sWeapon */
    gsc_add_string( g_scrCtx, G_Scr_DamageWeapon( weapon, inflictor, attacker ) );
    /* vDir */
    if ( dir ) { VectorCopy( dir, vdir ); }
    gsc_add_vec3( g_scrCtx, vdir );
    /* sHitLoc */
    gsc_add_string( g_scrCtx, G_GetHitLocationString( hitLoc ) );

    {
        int status = gsc_call( g_scrCtx, g_scrCallbackFile,
                               "CodeCallback_PlayerKilled", 7 );
        if ( status != GSC_OK && status != GSC_NOT_FOUND ) {
            G_Printf( "GSC: error in CodeCallback_PlayerKilled (status %d)\n",
                      status );
        }
    }
}

/*
 * CoD1 CodeCallback_PlayerDamage(eInflictor, eAttacker, iDamage, iDFlags,
 *                                sMeansOfDeath, sWeapon, vPoint, vDir, sHitLoc)
 * 9 args
 */
qboolean G_Scr_PlayerDamage( int clientNum, gentity_t *inflictor, gentity_t *attacker,
                         int damage, int dflags, int mod, const char *weapon,
                         vec3_t point, vec3_t dir, int hitLoc )
{
    int attackerNum;
    float vpoint[3] = { 0, 0, 0 };
    float vdir[3] = { 0, 0, 0 };

    if ( !g_scrActive || !g_scrCtx ) {
        return qfalse;
    }
    if ( !g_scrCallbackFile[0] ) {
        return qfalse;
    }

    attackerNum = ( attacker && attacker->client )
                  ? attacker->s.number : ENTITYNUM_WORLD;

    G_Scr_SetSelfToPlayer( clientNum );

    /* eInflictor */
    if ( inflictor && inflictor->client &&
         g_scrPlayerRefs[ inflictor->s.number ] != GSC_NOREF ) {
        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ inflictor->s.number ] );
    } else {
        gsc_add_int( g_scrCtx, inflictor ? inflictor->s.number : ENTITYNUM_WORLD );
    }
    /* eAttacker */
    if ( attacker && attacker->client
         && g_scrPlayerRefs[ attackerNum ] != GSC_NOREF ) {
        gsc_push_ref( g_scrCtx, g_scrPlayerRefs[ attackerNum ] );
    } else {
        gsc_add_int( g_scrCtx, attackerNum );
    }
    /* iDamage */
    gsc_add_int( g_scrCtx, damage );
    /* iDFlags */
    gsc_add_int( g_scrCtx, G_Scr_ToScriptDamageFlags( dflags ) );
    /* sMeansOfDeath */
    if ( mod >= 0 && mod < MOD_NUM ) {
        gsc_add_string( g_scrCtx, modNames[mod] );
    } else {
        gsc_add_string( g_scrCtx, "MOD_UNKNOWN" );
    }
    /* sWeapon */
    gsc_add_string( g_scrCtx, G_Scr_DamageWeapon( weapon, inflictor, attacker ) );
    /* vPoint */
    if ( point ) { VectorCopy( point, vpoint ); }
    gsc_add_vec3( g_scrCtx, vpoint );
    /* vDir */
    if ( dir ) { VectorCopy( dir, vdir ); }
    gsc_add_vec3( g_scrCtx, vdir );
    /* sHitLoc */
    gsc_add_string( g_scrCtx, G_GetHitLocationString( hitLoc ) );

    {
        /* run it now, as the caller expects the damage to be done */
        int finished = g_scrDamageFinished;
        int status = gsc_call_now( g_scrCtx, g_scrCallbackFile,
                                   "CodeCallback_PlayerDamage", 9 );
        if ( status == GSC_NOT_FOUND ) {
            return qfalse;
        }
        if ( status != GSC_OK ) {
            G_Printf( "GSC: error in CodeCallback_PlayerDamage (status %d)\n",
                      status );
            /* a broken script must not make players invulnerable */
            return g_scrDamageFinished != finished;
        }
    }
    return qtrue;
}

#endif /* STANDALONE */
