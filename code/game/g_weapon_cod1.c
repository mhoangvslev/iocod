/*
===========================================================================
g_weapon_cod1.c  --  Server-side CoD1 weapon entities and melee

Handles:
  - Spawning weapon_* entities from CoD1 maps as pickupable world models
  - Sending pickup notification to the client (reliable "weapon" command)
  - Server-side melee damage trace (G_MeleeDamage)

CoD1 map entities look like:
  "classname" "weapon_mp44_mp"     or "weapon_mp44"
  "classname" "mpweapon_kar98k_mp" or "mpweapon_colt"
  "origin"    "512 -128 64"
  "angles"    "0 90 0"

The weapon name is derived from the classname by stripping the leading
"weapon_" or "mpweapon_" prefix.
===========================================================================
*/
#ifdef STANDALONE

#include "g_local.h"
#include "../qcommon/bg_impacts.h"
#include "g_fx.h"
#include "g_turret_impact.h"
#include "g_hitloc.h"
#include "g_hitbox.h"
#include "g_penetrate.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "g_sound.h"
#include "g_weaponslot.h"
#include "../qcommon/bg_turret.h"
#include "g_turret.h"
#include "../qcommon/bg_spread_cod1.h"
#include "g_spawnpoint.h"

/* Respawn time in seconds; 0 = do not respawn */
#define WEAPON_RESPAWN_TIME   20

/* Weapon name is re-derived from classname each time (classname pointer persists) */
static const char *WeaponNameFromClass( const char *classname )
{
    static char name[64];

    BG_PlacedWeaponName( classname, name, sizeof( name ) );
    return name;
}

/*
 * G_WeaponRespawn -- re-enable a weapon entity after respawn delay
 */
static void Use_WeaponCod1( gentity_t *ent, gentity_t *other, gentity_t *activator );

static void G_WeaponRespawn( gentity_t *ent )
{
    ent->use        = Use_WeaponCod1;
    ent->r.svFlags &= ~SVF_NOCLIENT;
    ent->r.contents = CONTENTS_TRIGGER;
    ent->nextthink  = 0;
    ent->think      = NULL;
    trap_LinkEntity( ent );
}

#define DROPPED_WEAPON_LIFE   30000
#define DROPPED_WEAPON_GRAB   1000   /* msec before its owner can take it back */

/* a thrown weapon falls, bounces and comes to rest; the trigger box around it
 * is far too big to collide with, so it moves as a small one */
static void G_DroppedWeaponThink( gentity_t *ent )
{
    static const vec3_t mins = { -4, -4, 0 }, maxs = { 4, 4, 4 };
    vec3_t  origin;
    trace_t tr;

    if ( level.time - ent->timestamp >= DROPPED_WEAPON_LIFE ) {
        G_FreeEntity( ent );
        return;
    }
    ent->nextthink = level.time + 1;
    if ( ent->s.pos.trType == TR_STATIONARY ) {
        return;
    }
    BG_EvaluateTrajectory( &ent->s.pos, level.time, origin );
    trap_Trace( &tr, ent->r.currentOrigin, mins, maxs, origin, ent->r.ownerNum, MASK_SOLID );
    if ( tr.startsolid ) {
        G_SetOrigin( ent, ent->r.currentOrigin );
    } else {
        VectorCopy( tr.endpos, ent->r.currentOrigin );
        if ( tr.fraction < 1.0f ) {
            G_BounceItem( ent, &tr );
        }
    }
    trap_LinkEntity( ent );
}

/* Take a weapon off the ground: a dropped one is gone, a placed one returns */
static void G_WeaponTaken( gentity_t *ent )
{
    if ( ent->flags & FL_DROPPED_ITEM ) {
        G_FreeEntity( ent );
        return;
    }

    /* hide it, and nothing can touch or use it until it is back */
    ent->r.contents = 0;
    ent->r.svFlags |= SVF_NOCLIENT;
    ent->use = NULL;
    trap_UnlinkEntity( ent );

    if ( WEAPON_RESPAWN_TIME > 0 ) {
        ent->think     = G_WeaponRespawn;
        ent->nextthink = level.time + WEAPON_RESPAWN_TIME * 1000;
    }
}

/* A weapon sound everyone hears from the player, as a script's playSound */
static void G_PlayerSound( gentity_t *ent, const char *alias )
{
    char command[MAX_STRING_CHARS];

    if ( G_SoundCommand( command, sizeof( command ), alias, ent->s.number,
            ent->r.currentOrigin ) ) {
        trap_SendServerCommand( -1, command );
    }
}

/* "now" rounds for the slot, within the limit its weapon shares with others */
int G_SharedCapAmmo( gclient_t *client, int slot, const weaponDef_t *wd,
                     int have, int now )
{
    weaponDef_t other;
    int         i, others = 0;

    if ( !wd->sharedAmmoCapName[0] ) {
        return now;
    }
    for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
        Com_Memset( &other, 0, sizeof( other ) );
        if ( i != slot && client->weaponSlots[i].name[0] &&
             BG_ParseWeaponDef( client->weaponSlots[i].name, &other ) &&
             !Q_stricmp( other.sharedAmmoCapName, wd->sharedAmmoCapName ) ) {
            others += client->weaponSlots[i].clipAmmo +
                      client->weaponSlots[i].reserveAmmo;
        }
    }
    return G_CappedAmmo( have, now, others, wd->sharedAmmoCap );
}

/* A player walks into a weapon on the ground, or uses it */
static void G_PickupWeapon( gentity_t *ent, gentity_t *other, qboolean used )
{
    gclient_t   *client;
    const char  *weapName;
    const char  *held[COD1_WEAPON_SLOT_NUM];
    weaponDef_t  wd;
    qboolean     drop;
    int          i, slot = 0;
    char         message[256];

    if ( !other || !other->client ) return;
    client = other->client;

    /* Only alive players can pick up weapons */
    if ( client->ps.pm_type != PM_NORMAL ) return;

    if ( ( ent->flags & FL_DROPPED_ITEM ) && other->s.number == ent->r.ownerNum &&
         level.time - ent->timestamp < DROPPED_WEAPON_GRAB ) {
        return;
    }

    weapName = WeaponNameFromClass( ent->classname );
    Com_Memset( &wd, 0, sizeof( wd ) );
    BG_ParseWeaponDef( weapName, &wd );
    for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
        held[i] = G_SlotHoldsWeapon( client->weaponSlots[i].name, weapName )
            ? weapName : client->weaponSlots[i].name;
    }

    switch ( G_WeaponPickup( held, COD1_WEAPON_SLOT_NUM, weapName, used, &slot ) ) {
    case PICKUP_NONE:
        return;

    case PICKUP_AMMO: {
        /* a clipOnly weapon, such as a grenade, keeps its ammo in the clip */
        int *ammo = wd.clipOnly ? &client->weaponSlots[slot].clipAmmo
                                : &client->weaponSlots[slot].reserveAmmo;
        int  max = wd.clipOnly && wd.clipSize > 0 ? wd.clipSize : wd.maxAmmo;
        int  now = G_SharedCapAmmo( client, slot, &wd, *ammo,
            G_TakeAmmo( *ammo, ent->count + ent->damage, max ) );

        G_PickupMessage( message, sizeof( message ), now != *ammo, used,
            wd.clipOnly, wd.displayName );
        if ( message[0] ) {
            trap_SendServerCommand( other->s.number, va( "f \"%s\"", message ) );
        }
        if ( now == *ammo ) {
            return;		/* full: it stays */
        }
        *ammo = now;
        G_PlayerSound( other, wd.ammoPickupSound );
        if ( slot == client->currentWeaponSlot ) {
            trap_SendServerCommand( other->s.number, va( "wa %d %d",
                client->weaponSlots[slot].clipAmmo,
                client->weaponSlots[slot].reserveAmmo ) );
        }
        G_WeaponTaken( ent );
        return;
    }

    case PICKUP_WEAPON:
        break;
    }

    /* "primaryb" is the second of the two primary slots */
    slot = G_WeaponSlotNumber( wd.weaponSlot );
    if ( slot < 0 || slot >= COD1_WEAPON_SLOT_NUM || slot == 1 ) {
        slot = 0;
    }
    slot = G_PickupSlot( held, client->currentWeaponSlot, slot, &drop );
    if ( slot < 0 ) {
        trap_SendServerCommand( other->s.number,
            "print \"No room for another primary weapon\n\"" );
        return;
    }
    if ( drop ) {
        client->currentWeaponSlot = slot;
        G_DropCurrentWeapon( other );
    }

    Q_strncpyz( client->weaponSlots[slot].name, weapName,
                sizeof( client->weaponSlots[slot].name ) );
    client->weaponSlots[slot].clipAmmo = ent->count;
    client->weaponSlots[slot].reserveAmmo = ent->damage;
    memset( &client->weaponSlots[slot].bolt, 0, sizeof( bolt_t ) );
    client->currentWeaponSlot = slot;
    client->reloadSlot = -1;	/* raise it, even into the slot just held */
    G_PlayerSound( other, wd.pickupSound );
    trap_SendServerCommand( other->s.number,
        va( "weapon %s %d %d", weapName, ent->count, ent->damage ) );

    G_WeaponTaken( ent );
}

qboolean G_IsHealthPack( const gentity_t *ent );

/* What the weapon the player is looking at offers, as a "hint" server command
 * for cgame: <icon> <wide> <message>, or nothing */
static void G_PickupHintCommand( gentity_t *ent, gentity_t *other, char *out, int size )
{
    gclient_t      *client = other->client;
    const char     *held[COD1_WEAPON_SLOT_NUM];
    const char     *weapName;
    weaponDef_t     wd, cur;
    char            message[256];
    pickupHint_t    hint;
    int             i, slot, at = 0;

    Q_strncpyz( out, "hint", size );
    if ( ent->hintString ) {
        G_ScriptHintCommand( out, size, ent->hintString );
        return;
    }
    if ( G_IsHealthPack( ent ) ) {
        if ( G_HealthGain( client->ps.stats[STAT_HEALTH],
                client->ps.stats[STAT_MAX_HEALTH], ent->count ) ) {
            Q_strncpyz( out,
                "hint \"hintHealth\" 0 \"Press USE [{+activate}] to pickup health\"", size );
        }
        return;
    }
    if ( ent->touch != Touch_WeaponCod1 || ( ( ent->flags & FL_DROPPED_ITEM ) &&
         other->s.number == ent->r.ownerNum &&
         level.time - ent->timestamp < DROPPED_WEAPON_GRAB ) ) {
        return;
    }
    weapName = WeaponNameFromClass( ent->classname );
    Com_Memset( &wd, 0, sizeof( wd ) );
    if ( !BG_ParseWeaponDef( weapName, &wd ) ) {
        return;
    }
    for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
        held[i] = G_SlotHoldsWeapon( client->weaponSlots[i].name, weapName )
            ? weapName : client->weaponSlots[i].name;
    }
    slot = G_WeaponSlotNumber( wd.weaponSlot );
    if ( slot < 0 || slot >= COD1_WEAPON_SLOT_NUM || slot == 1 ) {
        slot = 0;
    }
    for ( i = 0; i < COD1_WEAPON_SLOT_NUM && held[i] != weapName; i++ ) {
    }
    hint = G_PickupHint( held, COD1_WEAPON_SLOT_NUM, client->currentWeaponSlot, slot, weapName,
        i < COD1_WEAPON_SLOT_NUM &&
        ( wd.clipOnly ? client->weaponSlots[i].clipAmmo < wd.clipSize
                      : client->weaponSlots[i].reserveAmmo < wd.maxAmmo ), &at );

    if ( hint == HINT_NONE ) {
        return;
    }
    Com_Memset( &cur, 0, sizeof( cur ) );
    if ( hint == HINT_SWAP ) {
        BG_ParseWeaponDef( client->weaponSlots[at].name, &cur );
    }
    G_HintMessage( message, sizeof( message ), hint, wd.displayName, cur.displayName );
    Com_sprintf( out, size, "hint \"%s\" %d \"%s\"",
        hint == HINT_AMMO && wd.ammoIcon[0] ? wd.ammoIcon : wd.hudIcon,
        hint != HINT_AMMO && wd.wideListIcon, message );
}

/* Tell the player's cgame when what they are looking at changes */
void G_UpdatePickupHint( gentity_t *player, gentity_t *target )
{
    char command[MAX_STRING_CHARS];

    Q_strncpyz( command, "hint", sizeof( command ) );
    if ( target ) {
        G_PickupHintCommand( target, player, command, sizeof( command ) );
    }
    if ( strcmp( command, player->client->pickupHint ) ) {
        Q_strncpyz( player->client->pickupHint, command, sizeof( player->client->pickupHint ) );
        trap_SendServerCommand( player->s.number, command );
    }
}

void Touch_WeaponCod1( gentity_t *ent, gentity_t *other, trace_t *trace )
{
    G_PickupWeapon( ent, other, qfalse );
}

static void Use_WeaponCod1( gentity_t *ent, gentity_t *other, gentity_t *activator )
{
    G_PickupWeapon( ent, activator, qtrue );
}

// a dropped or placed health pack: walked over or used, and only by the hurt.
// A taken pack is hidden, not freed: the gametype script deletes it later.
static void G_PickupHealth( gentity_t *ent, gentity_t *other )
{
    int health;

    if ( !other->client || !ent->touch ) {
        return;
    }
    health = G_HealthGain( other->health, other->client->ps.stats[STAT_MAX_HEALTH],
        ent->count );
    if ( !health ) {
        return;
    }
    other->health = other->client->ps.stats[STAT_HEALTH] = health;

    G_PlayerSound( other, "health_pickup_medium" );
    trap_SendServerCommand( other->s.number,
        va( "f \"GAME_PICKUP_HEALTH\x15%d\"", ent->count ) );
    G_LogPrintf( "Item;%d;%s\n", other->s.number, ent->classname );

    ent->touch = NULL;
    ent->use = NULL;
    ent->r.contents = 0;
    trap_UnlinkEntity( ent );
}

static void Touch_HealthCod1( gentity_t *ent, gentity_t *other, trace_t *trace )
{
    G_PickupHealth( ent, other );
}

static void Use_HealthCod1( gentity_t *ent, gentity_t *other, gentity_t *activator )
{
    G_PickupHealth( ent, activator );
}

void SP_health_cod1( gentity_t *ent )
{
    const char *model = "xmodel/health_medium";

    if ( !ent->count ) {
        ent->count = 25;
        if ( strstr( ent->classname, "_small" ) ) {
            ent->count = 10;
            model = "xmodel/health_small";
        } else if ( strstr( ent->classname, "_large" ) ) {
            ent->count = 50;
            model = "xmodel/health_large";
        }
    }
    ent->s.modelindex = G_ModelIndex( model );

    // the same box to walk into as a weapon's
    VectorSet( ent->r.mins, -36, -36, -88 );
    VectorSet( ent->r.maxs,  36,  36,  18 );
    ent->r.contents = CONTENTS_TRIGGER;
    ent->touch      = Touch_HealthCod1;
    ent->use        = Use_HealthCod1;

    G_DropPlacedWeapon( ent->s.origin, ent->spawnflags, ent->s.number, MASK_SOLID );
    G_SetOrigin( ent, ent->s.origin );
    VectorCopy( ent->s.angles, ent->s.apos.trBase );
    trap_LinkEntity( ent );
}

qboolean G_IsHealthPack( const gentity_t *ent )
{
    return ent->touch == Touch_HealthCod1;
}

/*
 * SP_weapon_cod1 -- generic CoD1 weapon entity spawner.
 *
 * Called for any "weapon_*" or "mpweapon_*" classname.
 */
void SP_weapon_cod1( gentity_t *ent )
{
    const char *weapName;
    weaponDef_t wd;
    char        worldModel[MAX_QPATH];

    weapName = WeaponNameFromClass( ent->classname );

    /* Load weapon definition to get ammo and world model */
    Com_Memset( &wd, 0, sizeof(wd) );
    if ( !BG_ParseWeaponDef( weapName, &wd ) ) {
        G_Printf( "SP_weapon_cod1: no def for '%s'\n", weapName );
        ent->count  = 30;   /* default clip */
        ent->damage = 90;   /* default reserve */
    } else {
        ent->count  = wd.clipSize;
        ent->damage = BG_WeaponReserve( &wd, wd.startAmmo );
    }

    /* Determine world model */
    worldModel[0] = '\0';
    if ( ent->model && ent->model[0] ) {
        Q_strncpyz( worldModel, ent->model, sizeof(worldModel) );
    } else if ( wd.worldModel[0] ) {
        Q_strncpyz( worldModel, wd.worldModel, sizeof(worldModel) );
    } else if ( wd.gunModel[0] ) {
        if ( Q_strncmp( wd.gunModel, "xmodel/", 7 ) == 0 )
            Q_strncpyz( worldModel, wd.gunModel, sizeof(worldModel) );
        else
            Com_sprintf( worldModel, sizeof(worldModel), "xmodel/%s", wd.gunModel );
    }

    if ( worldModel[0] )
        ent->s.modelindex = G_ModelIndex( worldModel );

    /* Pickup trigger bounds (ref: BG_PlayerTouchesItem ±36 horiz, -88/+18 vert) */
    VectorSet( ent->r.mins, -36, -36, -88 );
    VectorSet( ent->r.maxs,  36,  36,  18 );
    ent->r.contents = CONTENTS_TRIGGER;
    ent->touch      = Touch_WeaponCod1;
    ent->use        = Use_WeaponCod1;

    G_DropPlacedWeapon( ent->s.origin, ent->spawnflags, ent->s.number, MASK_SOLID );
    G_SetOrigin( ent, ent->s.origin );
    VectorCopy( ent->s.angles, ent->s.apos.trBase );

    trap_LinkEntity( ent );

    G_Printf( "SP_weapon_cod1: '%s' -> weapon='%s' clip=%d res=%d model=%s\n",
                 ent->classname, weapName, ent->count, ent->damage,
                 worldModel[0] ? worldModel : "(none)" );
}

/* ===========================================================================
   G_DropCurrentWeapon -- drop current weapon as a pickup entity
   ===========================================================================
   Reference: GAME_MP_.c Drop_Weapon
   Creates a weapon_* entity at the player's position with random velocity,
   transferring current ammo from the player to the dropped item.
   =========================================================================== */

void G_DropCurrentWeapon( gentity_t *ent )
{
    gclient_t   *cl;
    int          slot;
    const char  *weapName;
    gentity_t   *drop;
    vec3_t       forward, vel;
    weaponDef_t  wd;
    char         classname[72];

    if ( !ent || !ent->client ) return;
    cl = ent->client;
    slot = cl->currentWeaponSlot;
    if ( slot < 0 || slot >= COD1_WEAPON_SLOT_NUM ) return;
    if ( !cl->weaponSlots[slot].name[0] ) return;

    weapName = cl->weaponSlots[slot].name;

    /* a spent launcher or grenade is already gone: nothing lands */
    Com_Memset( &wd, 0, sizeof(wd) );
    if ( BG_ParseWeaponDef( weapName, &wd ) && BG_WeaponSpent( &wd,
            cl->weaponSlots[slot].clipAmmo, cl->weaponSlots[slot].reserveAmmo ) ) {
        return;
    }

    /* Spawn the dropped weapon entity */
    drop = G_Spawn();
    if ( !drop ) return;

    Com_sprintf( classname, sizeof(classname), "weapon_%s", weapName );
    drop->classname = G_NewString( classname );

    /* Transfer ammo from player to dropped item */
    drop->count  = cl->weaponSlots[slot].clipAmmo;
    drop->damage = cl->weaponSlots[slot].reserveAmmo;

    /* World model */
    Com_Memset( &wd, 0, sizeof(wd) );
    if ( BG_ParseWeaponDef( weapName, &wd ) && wd.worldModel[0] ) {
        drop->s.modelindex = G_ModelIndex( wd.worldModel );
    }

    /* Position at player center, toss forward with random arc */
    AngleVectors( ent->client->ps.viewangles, forward, NULL, NULL );
    VectorCopy( ent->r.currentOrigin, drop->s.origin );
    drop->s.origin[2] += ( ent->r.maxs[2] + ent->r.mins[2] ) * 0.5f;

    VectorScale( forward, 150.0f, vel );
    vel[2] += 200.0f + (float)( rand() % 100 - 50 );

    /* Pickup trigger (ref: BG_PlayerTouchesItem ±36 horiz, -88/+18 vert) */
    VectorSet( drop->r.mins, -36, -36, -88 );
    VectorSet( drop->r.maxs,  36,  36,  18 );
    drop->r.contents = CONTENTS_TRIGGER;
    drop->touch      = Touch_WeaponCod1;
    drop->use        = Use_WeaponCod1;
    drop->flags     |= FL_DROPPED_ITEM;
    drop->r.ownerNum = ent->s.number;
    drop->timestamp  = level.time;
    drop->physicsBounce = 0.3f;
    drop->think      = G_DroppedWeaponThink;
    drop->nextthink  = level.time + 1;

    /* G_SetOrigin makes the entity stand still, so throw it afterwards */
    G_SetOrigin( drop, drop->s.origin );
    drop->s.pos.trType = TR_GRAVITY;
    drop->s.pos.trTime = level.time;
    VectorCopy( vel, drop->s.pos.trDelta );
    trap_LinkEntity( drop );

    /* Clear the weapon from the player */
    cl->weaponSlots[slot].name[0]    = '\0';
    cl->weaponSlots[slot].clipAmmo   = 0;
    cl->weaponSlots[slot].reserveAmmo = 0;

    /* Switch to next available weapon */
    {
        int i;
        cl->currentWeaponSlot = -1;
        for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
            if ( cl->weaponSlots[i].name[0] ) {
                cl->currentWeaponSlot = i;
                trap_SendServerCommand( ent->s.number,
                    va( "weapon %s %d %d",
                        cl->weaponSlots[i].name,
                        cl->weaponSlots[i].clipAmmo,
                        cl->weaponSlots[i].reserveAmmo ) );
                break;
            }
        }
        if ( cl->currentWeaponSlot < 0 ) {
            trap_SendServerCommand( ent->s.number, "weapon none 0 0" );
        }
    }
}

/* ===========================================================================
   G_DropWeaponsOnDeath -- drop all weapons when player dies
   ===========================================================================
   Reference: GAME_MP_.c Drop_Weapon (called from player_die path)
   Drops the current weapon as a pickup entity.
   =========================================================================== */

void G_DropWeaponsOnDeath( gentity_t *ent )
{
    if ( !ent || !ent->client ) return;
    if ( ent->client->currentWeaponSlot >= 0 &&
         ent->client->weaponSlots[ent->client->currentWeaponSlot].name[0] ) {
        G_DropCurrentWeapon( ent );
    }
}

/* ===========================================================================
   G_MeleeDamage -- server-side melee trace from player position
   ===========================================================================
   Called from G_WeaponThink when the blow lands.
   Traces a short box forward from the player's eye, applies damage to the
   first entity hit.
   =========================================================================== */

#define MELEE_RANGE     64.0f

static void G_MeleeDamage( gentity_t *attacker, int damage )
{
    vec3_t    forward, right, up;
    vec3_t    muzzle, end;
    trace_t   tr;
    gentity_t *traceEnt;
    static const vec3_t meleeHalf = { 8, 8, 8 };

    if ( !attacker || !attacker->client ) return;

    AngleVectors( attacker->client->ps.viewangles, forward, right, up );

    VectorCopy( attacker->client->ps.origin, muzzle );
    muzzle[2] += attacker->client->ps.viewheight;

    VectorMA( muzzle, MELEE_RANGE, forward, end );

    trap_Trace( &tr, muzzle, (float*)meleeHalf, (float*)meleeHalf, end,
                attacker->s.number, MASK_SHOT );

    if ( tr.fraction >= 1.0f ) return;

    traceEnt = &g_entities[ tr.entityNum ];
    if ( !traceEnt->takedamage ) return;

    /* a blow on a player is heard from them; a wall is silent, as in stock */
    if ( traceEnt->client ) {
        char command[MAX_STRING_CHARS];

        if ( G_SoundCommand( command, sizeof( command ), "melee_hit",
                traceEnt->s.number, traceEnt->r.currentOrigin ) ) {
            trap_SendServerCommand( -1, command );
        }
    }

    /* the weapon file's meleeDamage + rand()%5 */
    G_Damage( traceEnt, attacker, attacker, forward, tr.endpos,
              damage + ( rand() % 5 ), 0, MOD_MELEE );
}

/* ===========================================================================
   G_FireWeapon -- server-side bullet/projectile fire
   ===========================================================================
   Called from ClientThink_real when BUTTON_ATTACK is pressed.
   Traces a ray from the player's eye using weapon spread, applies damage
   to the first entity hit.

   Reference: GAME_MP_.c FireWeapon / Bullet_Fire_Extended
   =========================================================================== */

#define BULLET_RANGE   8192.0f

/*
 * CalcMuzzlePointCod1 -- compute the muzzle origin for a player's shot.
 * Eye = origin + viewheight, plus a small forward offset so the trace
 * doesn't start inside the player's own bounding box.
 */
static void CalcMuzzlePointCod1( gentity_t *ent, vec3_t forward, vec3_t muzzle )
{
    VectorCopy( ent->client->ps.origin, muzzle );
    muzzle[2] += ent->client->ps.viewheight;
    /* nudge forward to clear the player bbox */
    VectorMA( muzzle, 14.0f, forward, muzzle );
    /* snap to integer coords to match Q3/CoD trace semantics */
    SnapVector( muzzle );
}

/*
 * For the clients' tracers and whiz-by. Sent to everyone: a bullet passes
 * players who can see neither end of it.
 */
static void G_BulletEvent( const gentity_t *attacker, const vec3_t muzzle, const vec3_t end,
                           const weaponDef_t *wd, int surfaceFlags, int victim )
{
    const char      *weaponClass = wd->weaponClass;
    vec3_t    at;
    gentity_t *event;

    VectorCopy( end, at );
    event = G_TempEntity( at, EV_BULLET );
    VectorCopy( muzzle, event->s.origin2 );
    event->s.otherEntityNum = attacker->s.number;
    if ( !Q_stricmp( weaponClass, "mg" ) || !Q_stricmp( weaponClass, "lmg" ) ||
         !Q_stricmp( weaponClass, "hmg" ) || !Q_stricmp( weaponClass, "turret" ) ) {
        event->s.eventParm = BULLET_HEAVY;
    }
    event->s.eventParm |= BG_BulletImpactParm( wd->ammoType, wd->rifleBullet,
        surfaceFlags, victim != ENTITYNUM_NONE );
    // who was hit hears it their own way
    event->s.otherEntityNum2 = victim;
    event->r.svFlags |= SVF_BROADCAST;
}

static qboolean G_BulletSolid( const vec3_t point )
{
    return ( trap_PointContents( point, -1 ) & CONTENTS_SOLID ) != 0;
}

#ifdef STANDALONE
/* the mark where a bullet leaves the far side of a wall */
static void G_BulletExitImpact( const char *weaponClass, const vec3_t entry, const vec3_t beyond )
{
    trace_t back;

    trap_Trace( &back, beyond, NULL, NULL, entry, ENTITYNUM_NONE, CONTENTS_SOLID );
    if ( !back.startsolid && back.fraction < 1.0f ) {
        G_FxBulletImpact( weaponClass, back.endpos, back.plane.normal, back.surfaceFlags );
    }
}
#endif

/*
 * G_FireBullet -- trace a single hitscan bullet with spread.
 *
 * Reference: GAME_MP_.c Bullet_Fire_Extended
 *   spread = tan(spreadDeg * PI/180) * BULLET_RANGE
 *   end = muzzle + forward * RANGE + right * rnd * spread + up * rnd * spread
 *
 * It goes on through glass, and a rifle's through players (g_penetrate.c).
 */
static void G_FireBullet( gentity_t *attacker, gentity_t *inflictor, vec3_t muzzle,
                           vec3_t forward, vec3_t right, vec3_t up,
                           float spreadDeg, const weaponDef_t *wd, int mod )
{
    vec3_t       end, last;
    trace_t      tr;
    float        spreadRad, rndR, rndU;
    bulletPath_t path;
    weaponDef_t  shot = *wd;
    gentity_t   *passed[ BULLET_MAX_SEGMENTS ];
    int          numPassed = 0;
    qboolean     hit = qfalse, through = qtrue;
    int          surface = 0, victim = ENTITYNUM_NONE;

    if ( spreadDeg < 0.0f ) spreadDeg = 0.0f;
    spreadRad = (float)tan( (double)spreadDeg * M_PI / 180.0 ) * BULLET_RANGE;

    /* CoD1 gunrandom: uniform polar distribution (ref: lines 21277-21296)
     * angle = rand(0..360), magnitude = rand(0..1)
     * x = magnitude * cos(angle), y = magnitude * sin(angle) */
    {
        float angle = (float)( rand() & 0xffff ) / 65536.0f * 360.0f;
        float mag   = (float)( rand() & 0xffff ) / 65536.0f;
        float rad   = (float)( angle * M_PI / 180.0 );
        rndR = mag * (float)cos( rad ) * spreadRad;
        rndU = mag * (float)sin( rad ) * spreadRad;
    }

    VectorMA( muzzle, BULLET_RANGE, forward, end );
    VectorMA( end, rndR, right, end );
    VectorMA( end, rndU, up, end );

    memset( &path, 0, sizeof( path ) );
    VectorCopy( muzzle, path.start );
    VectorSubtract( end, muzzle, path.dir );
    VectorNormalize( path.dir );
    path.damage = wd->damage;
    path.rifle = wd->rifleBullet != 0;
    if ( g_wallPenetration.integer ) {
        path.power = G_BulletPower( wd->weaponType, wd->weaponClass, path.rifle,
            wd->adsOverlayShader[0] != 0 );
    }

    while ( through ) {
        gentity_t *traceEnt;
        vec3_t     entry;
        int        dealt, walls;

        G_BulletTrace( &tr, path.start, end, attacker );
        if ( tr.fraction >= 1.0f ) {
            VectorCopy( end, last );
            break;
        }
        hit = qtrue;
        surface = tr.surfaceFlags;
        VectorCopy( tr.endpos, last );

        traceEnt = &g_entities[ tr.entityNum ];
#ifdef STANDALONE
        /* 7 is flesh */
        // a map gun's marks on the world and its tracers come from G_TurretImpact's line
        if ( inflictor == attacker || traceEnt->client ) {
            G_FxBulletImpact( wd->weaponClass, tr.endpos, tr.plane.normal,
                traceEnt->client ? 7 << 20 : tr.surfaceFlags );
        }
#endif
        /* range falloff counts from the gun, however much is in the way */
        shot.damage = path.damage;
        dealt = BG_WeaponDamageAt( &shot, Distance( muzzle, tr.endpos ) );

        if ( traceEnt->takedamage ) {
            int hitLoc = G_CalcHitLocFromPoint( tr.endpos, traceEnt );
            int hitMod = mod;
            int damage = dealt;

            /* Hit location damage multiplier (CoD1 body-region system) */
            if ( hitLoc >= 0 && hitLoc < HITLOC_NUM ) {
                damage = (int)( (float)damage * g_fHitLocDamageMult[hitLoc] );
                /* Head shot: override MOD for kill feed */
                if ( hitLoc == HITLOC_HEAD || hitLoc == HITLOC_HELMET )
                    hitMod = MOD_HEAD_SHOT;
            }
            if ( damage < 1 ) damage = 1;

            G_Damage( traceEnt, inflictor, attacker, path.dir, tr.endpos,
                      damage, DAMAGE_NO_HITLOC, hitMod );
        }

        if ( traceEnt->client ) {
            victim = tr.entityNum;
        }
        walls = path.walls;
        VectorCopy( tr.endpos, entry );
        through = G_BulletThrough( &path, &tr, traceEnt->client != NULL, dealt, G_BulletSolid );
        if ( through && g_debugDamage.integer ) {
            G_Printf( "bullet: through %s at %.0f %.0f %.0f, carrying %i\n",
                traceEnt->client ? "a player" : path.walls > walls ? "a wall" : "glass",
                tr.endpos[0], tr.endpos[1], tr.endpos[2], path.damage );
        }
        /* the rest of the bullet is past this player */
        if ( through && traceEnt->client && traceEnt->r.linked ) {
            trap_UnlinkEntity( traceEnt );
            passed[ numPassed++ ] = traceEnt;
        }
#ifdef STANDALONE
        if ( through && path.walls > walls && inflictor == attacker ) {
            G_BulletExitImpact( wd->weaponClass, entry, path.start );
        }
#endif
    }

    while ( numPassed > 0 ) {
        trap_LinkEntity( passed[ --numPassed ] );
    }
#ifdef STANDALONE
    if ( hit && inflictor == attacker ) {
        G_BulletEvent( attacker, muzzle, last, wd, surface, victim );
    }
#endif
}

void G_FireTurretBullet( gentity_t *gunner, gentity_t *turret, vec3_t muzzle,
                         const vec3_t flash, const vec3_t angles, int damage,
                         const weaponDef_t *wd )
{
    weaponDef_t shot = *wd;
    vec3_t      forward, right, up, end;
    int         surface, victim;

    shot.damage = damage;
    AngleVectors( angles, forward, right, up );
    G_FireBullet( gunner, turret, muzzle, forward, right, up, 0.0f, &shot, MOD_RIFLE_BULLET );
    victim = G_TurretImpact( gunner, shot.weaponClass, flash, angles, end, &surface );
    G_BulletEvent( gunner, flash, end, &shot, surface, victim );
}

/* The def of the weapon in hand, parsed once per change of weapon. */
/* the weapon in a slot, without disturbing the cache of the one in hand */
static qboolean G_SlotWeaponDef( gclient_t *client, int slot, weaponDef_t *wd )
{
    return slot >= 0 && slot < COD1_WEAPON_SLOT_NUM && client->weaponSlots[slot].name[0] &&
        BG_ParseWeaponDef( client->weaponSlots[slot].name, wd );
}

static qboolean G_CurrentWeaponDef( gclient_t *client, weaponDef_t *wd )
{
    int         slot = client->currentWeaponSlot;
    const char *name;

    if ( slot < 0 || slot >= COD1_WEAPON_SLOT_NUM ) return qfalse;
    name = client->weaponSlots[slot].name;
    if ( !name[0] ) return qfalse;

    if ( Q_stricmp( client->cachedWeaponName, name ) != 0 ) {
        if ( !BG_ParseWeaponDef( name, &client->cachedWeaponDef ) ) return qfalse;
        Q_strncpyz( client->cachedWeaponName, name, sizeof(client->cachedWeaponName) );
    }
    Com_Memcpy( wd, &client->cachedWeaponDef, sizeof(*wd) );
    return qtrue;
}

float G_WeaponSpeedScale( gclient_t *client )
{
    weaponDef_t  wd;

    return G_CurrentWeaponDef( client, &wd ) ?
        BG_WeaponSpeedScale( &wd, ( client->ps.pm_flags & PMF_SPRINTING ) != 0 ) : 1.0f;
}

/* Spread grows with moving, turning and jumping and recovers at rest.
 * Called once per usercmd, after the move. */
void G_UpdateAimSpread( gentity_t *ent, const usercmd_t *cmd, int msec )
{
    gclient_t   *client = ent->client;
    weaponDef_t  wd;
    aimSpread_t  in;
    int          i;

    memset( &in, 0, sizeof(in) );
    for ( i = PITCH ; i <= YAW ; i++ ) {
        in.turnDelta += fabs( AngleSubtract( SHORT2ANGLE( cmd->angles[i] ),
                                             SHORT2ANGLE( client->aimAngles[i] ) ) );
        client->aimAngles[i] = cmd->angles[i];
    }

    if ( !G_CurrentWeaponDef( client, &wd ) ) {
        client->aimSpreadScale = 0;
    } else {
        in.frametime = msec * 0.001f;
        in.moving = cmd->forwardmove || cmd->rightmove;
        in.airborne = client->ps.groundEntityNum == ENTITYNUM_NONE;
        in.prone = ( client->ps.pm_flags & PMF_PRONE ) != 0;
        in.ducked = ( client->ps.pm_flags & PMF_DUCKED ) != 0;
        in.ads = ( cmd->buttons & ( BUTTON_ADS | BUTTON_WALKING ) ) != 0;
        client->aimSpreadScale = BG_AimSpreadStep( &wd, client->aimSpreadScale, &in );
    }
    client->ps.stats[STAT_AIM_SPREAD] = (int)( client->aimSpreadScale + 0.5f );
}

static void G_FireWeapon( gentity_t *attacker )
{
    gclient_t   *client;
    int          slot;
    weaponDef_t  wd;
    vec3_t       forward, right, up;
    vec3_t       muzzle;
    int          damage;
    float        spread;
    int          bulletMod;

    if ( !attacker || !attacker->client ) return;
    client = attacker->client;

    /* Must have a current weapon */
    slot = client->currentWeaponSlot;
    if ( slot < 0 || slot >= COD1_WEAPON_SLOT_NUM ) return;
    if ( !client->weaponSlots[slot].name[0] ) return;

    /* No ammo: click */
    if ( client->weaponSlots[slot].clipAmmo <= 0 ) return;

    if ( !G_CurrentWeaponDef( client, &wd ) ) return;

    /* Consume ammo server-side and sync to client.
     * Throttle sync: only send on empty, low ammo, or every 5th round
     * to avoid flooding the reliable command buffer during sustained fire. */
    client->weaponSlots[slot].clipAmmo--;
    {
        int clip = client->weaponSlots[slot].clipAmmo;
        if ( clip == 0 || clip <= 5 || ( clip % 5 ) == 0 ) {
            trap_SendServerCommand( attacker->s.number,
                va( "wa %d %d", clip, client->weaponSlots[slot].reserveAmmo ) );
        }
    }

    damage = wd.damage > 0 ? wd.damage : 50;

    /* Determine MOD based on weapon class */
    if ( !Q_stricmp( wd.weaponClass, "pistol" ) )
        bulletMod = MOD_PISTOL_BULLET;
    else
        bulletMod = MOD_RIFLE_BULLET;

    /* Compute aim vectors */
    AngleVectors( client->shotAngles, forward, right, up );
    CalcMuzzlePointCod1( attacker, forward, muzzle );

    /* The shot goes into the cone as it stands, then kicks it wider. */
    {
        qboolean ads = ( client->buttons & ( BUTTON_ADS | BUTTON_WALKING ) ) != 0;

        spread = BG_AimSpread( &wd, client->aimSpreadScale,
                               ( client->ps.pm_flags & PMF_PRONE ) != 0,
                               ( client->ps.pm_flags & PMF_DUCKED ) != 0, ads );
        client->aimSpreadScale = BG_AimSpreadFire( &wd, client->aimSpreadScale, ads );
        client->ps.stats[STAT_AIM_SPREAD] = (int)( client->aimSpreadScale + 0.5f );
    }

    /* Fire based on weapon type (CoD1: bullet / grenade / rocket) */
    if ( !Q_stricmp( wd.weaponType, "grenade" ) ||
         !Q_stricmp( wd.weaponType, "projectile" ) ||
         !Q_stricmp( wd.weaponType, "rocket" ) ) {
        /* A grenade bounces until its fuse runs out; a rocket flies straight
         * and explodes on what it hits. */
        qboolean   thrown = !Q_stricmp( wd.weaponType, "grenade" );
        missile_t  m;
        gentity_t *ent;

        BG_WeaponMissile( &wd, forward, client->ps.velocity, &m );
        /* a grenade has what is left of its fuse, and one cooked to the end
         * never leaves the hand */
        if ( thrown && client->grenade.fuse > 0 ) {
            m.fuseMsec = client->grenade.fuse;
            if ( client->grenade.fuse <= 50 ) {
                VectorClear( m.velocity );
            }
        }

        ent = G_Spawn();
        ent->classname     = thrown ? "grenade_projectile" : "rocket_projectile";
        ent->nextthink     = level.time + m.fuseMsec;
        ent->think         = G_ExplodeMissile;
        ent->s.eType       = ET_MISSILE;
        ent->s.eFlags      = thrown ? EF_BOUNCE_HALF : 0;
        ent->r.svFlags     = SVF_USE_CURRENT_ORIGIN;
        ent->s.weapon      = BG_MissileWeapon( wd.weaponType );
        G_FxMissile( ent, &wd );
        ent->r.ownerNum    = attacker->s.number;
        ent->parent        = attacker;
        ent->damage        = thrown ? 0 : damage;	/* from a direct hit */
        ent->splashDamage  = m.inner;
        ent->splashMinDamage = m.outer;
        ent->splashRadius  = m.radius;
        ent->methodOfDeath = thrown ? MOD_GRENADE : MOD_PROJECTILE;
        ent->splashMethodOfDeath = thrown ? MOD_GRENADE_SPLASH : MOD_PROJECTILE_SPLASH;
        ent->clipmask      = MASK_SHOT;
        ent->s.pos.trType  = thrown ? TR_GRAVITY : TR_LINEAR;
        ent->s.pos.trTime  = level.time;
        VectorCopy( muzzle, ent->s.pos.trBase );
        VectorCopy( m.velocity, ent->s.pos.trDelta );
        SnapVector( ent->s.pos.trDelta );

        VectorCopy( muzzle, ent->r.currentOrigin );
        trap_LinkEntity( ent );

    } else {
        /* Bullet (default): hitscan with hit location */
        wd.damage = damage;
        G_FireBullet( attacker, attacker, muzzle, forward, right, up, spread, &wd, bulletMod );
    }
}

/* Tell other players; the player's own client runs the weapon itself */
static void G_WeaponEvent( gentity_t *ent, weaponAct_t act )
{
    static const int event[] = {
        EV_NONE, EV_FIRE_WEAPON, EV_RELOAD_START, EV_RELOAD_END, EV_MELEE,
        EV_CHANGE_WEAPON
    };

    if ( act != WEAPON_ACT_NONE ) {
        G_AddEvent( ent, event[act], 0 );
        G_HitboxEvent( ent, event[act] );
    }
}

/* Take the weapon in hand away and bring up the first one left */
static void G_DiscardWeapon( gentity_t *ent, const weaponDef_t *old )
{
    gclient_t   *client = ent->client;
    weaponDef_t  next;
    const char  *held[COD1_WEAPON_SLOT_NUM];
    int          ammo[COD1_WEAPON_SLOT_NUM];
    int          i, slot = client->currentWeaponSlot;

    client->discardWeapon = qfalse;
    memset( &client->weaponSlots[slot], 0, sizeof( client->weaponSlots[slot] ) );
    for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
        held[i] = client->weaponSlots[i].name;
        ammo[i] = client->weaponSlots[i].clipAmmo +
                  client->weaponSlots[i].reserveAmmo;
    }
    i = G_NextWeaponSlot( held, ammo, COD1_WEAPON_SLOT_NUM );
    if ( i < 0 || !G_SlotWeaponDef( client, i, &next ) ) {
        client->currentWeaponSlot = client->reloadSlot = -1;
        trap_SendServerCommand( ent->s.number, "weapon none 0 0" );
        return;
    }
    client->currentWeaponSlot = client->reloadSlot = i;
    client->weaponTime = BG_WeaponSwitchMsec( old, &next );
    trap_SendServerCommand( ent->s.number, va( "weapon %s %d %d",
        client->weaponSlots[i].name, client->weaponSlots[i].clipAmmo,
        client->weaponSlots[i].reserveAmmo ) );
    G_WeaponEvent( ent, WEAPON_ACT_SWITCH );
}

/* Bring up the next weapon that has anything left, if one does */
static void G_SwitchFromDry( gentity_t *ent )
{
    gclient_t  *client = ent->client;
    const char *held[COD1_WEAPON_SLOT_NUM];
    int         ammo[COD1_WEAPON_SLOT_NUM];
    int         i;

    for ( i = 0; i < COD1_WEAPON_SLOT_NUM; i++ ) {
        held[i] = client->weaponSlots[i].name;
        ammo[i] = client->weaponSlots[i].clipAmmo +
                  client->weaponSlots[i].reserveAmmo;
    }
    i = G_DrySwitchSlot( held, ammo, COD1_WEAPON_SLOT_NUM );
    if ( i < 0 ) {
        return;
    }
    client->currentWeaponSlot = i;
    trap_SendServerCommand( ent->s.number, va( "weapon %s %d %d",
        client->weaponSlots[i].name, client->weaponSlots[i].clipAmmo,
        client->weaponSlots[i].reserveAmmo ) );
}

/* The trigger, the weapon's timer and reloading.  Called once per usercmd. */
/* The sights, sway and recoil of the gun, as the client draws them */
static void G_AimGun( gclient_t *client, const weaponDef_t *wd, int msec )
{
    qboolean raising = BG_WeaponDeploys( wd )
        ? ( client->ps.stats[STAT_DEPLOY] & DEPLOY_ON ) != 0
        : ( client->buttons & ( BUTTON_ADS | BUTTON_WALKING ) ) &&
          BG_ReloadSightsUp( wd, &client->reload ) && !client->melee.time &&
          ( wd->rechamberWhileAds || !BG_WeaponRechambering( wd, client->weaponTime ) ||
            !client->weaponSlots[client->currentWeaponSlot].bolt.working );

    client->adsFrac = BG_WeaponAdsStep( wd, client->adsFrac, msec, raising );
    BG_WeaponKickStep( &client->gunKick, wd, client->adsFrac, msec );
    BG_GunSwayStep( &client->gunSway, wd, client->adsFrac,
                    ( client->ps.pm_flags & PMF_DUCKED ) != 0,
                    ( client->ps.pm_flags & PMF_PRONE ) != 0,
                    client->ps.viewangles, msec );
    {
        int    stance = ( client->ps.pm_flags & PMF_SPRINTING ? GUN_SPRINTING : 0 ) |
                        ( client->ps.pm_flags & PMF_PRONE ? GUN_PRONE : 0 ) |
                        ( client->ps.pm_flags & PMF_DUCKED ? GUN_DUCKED : 0 );
        float  top = client->ps.speed /
                     ( wd->moveSpeedScale > 0 ? wd->moveSpeedScale : 1.0f );
        vec3_t pos, ang;

        BG_GunPoseStep( &client->gunPose, wd, stance,
                        sqrt( Square( client->ps.velocity[0] ) + Square( client->ps.velocity[1] ) ),
                        top, client->reload.state == RELOAD_LOOP ||
                             client->reload.state == RELOAD_LOOP_LAST, msec );
        BG_GunPose( &client->gunPose, client->adsFrac, pos, ang );
        VectorAdd( ang, client->gunKick.gunAngles, ang );
        BG_GunShotAngles( &client->gunSway, wd, client->adsFrac, client->ps.commandTime,
                          client->ps.viewangles, ang, client->shotAngles );
    }
}

/* A weapon sound of the player's own hand, which their client plays itself */
static void G_OthersSound( gentity_t *ent, const char *alias )
{
    char command[MAX_STRING_CHARS];
    int  i;

    if ( !G_SoundCommand( command, sizeof( command ), alias, ent->s.number,
            ent->r.currentOrigin ) ) {
        return;
    }
    for ( i = 0; i < level.maxclients; i++ ) {
        if ( i != ent->s.number && level.clients[i].pers.connected == CON_CONNECTED ) {
            trap_SendServerCommand( i, command );
        }
    }
}

/* Is this the weapon in the slot, in either of its fire modes? */
qboolean G_SlotHoldsWeapon( const char *held, const char *name )
{
    weaponDef_t wd;

    if ( !held[0] ) return qfalse;
    if ( !Q_stricmp( held, name ) ) return qtrue;
    memset( &wd, 0, sizeof( wd ) );
    return BG_ParseWeaponDef( held, &wd ) && !Q_stricmp( wd.altWeapon, name );
}

/* The fire mode key: the slot takes the other weapon file, with the same ammo */
void Cmd_WeapAlt_f( gentity_t *ent )
{
    gclient_t   *client = ent->client;
    weaponDef_t  wd, alt;
    int          slot;

    if ( !client || client->ps.pm_type != PM_NORMAL || !G_CurrentWeaponDef( client, &wd ) ||
         !BG_WeaponCanSwitchMode( &wd, client->weaponTime, client->melee.time ) ) {
        return;
    }
    memset( &alt, 0, sizeof( alt ) );
    if ( !BG_ParseWeaponDef( wd.altWeapon, &alt ) ) {
        return;
    }
    slot = client->currentWeaponSlot;
    Q_strncpyz( client->weaponSlots[slot].name, wd.altWeapon,
                sizeof( client->weaponSlots[slot].name ) );
    memset( &client->reload, 0, sizeof( client->reload ) );
    client->weaponTime = BG_WeaponAltMsec( &wd, &alt );
    client->weaponRaising = qtrue;
    trap_SendServerCommand( ent->s.number, va( "weaponalt %s %d %d", wd.altWeapon,
        client->weaponSlots[slot].clipAmmo, client->weaponSlots[slot].reserveAmmo ) );
}

void G_WeaponThink( gentity_t *ent, int msec )
{
    gclient_t   *client = ent->client;
    weaponDef_t  wd, old;
    qboolean     normal, held, loaded, pulled, button, switched, shot, toggled;
    qboolean     deploys, deployed, ready;
    bolt_t      *bolt;
    int          slot;
    int          events, melee, oldReload, *clip, *reserve;

    /* on a map's machine gun the weapon in hand waits, as it is */
    if ( BG_TurretEntity( &client->ps ) ) {
        client->ps.stats[STAT_DEPLOY] &= ~DEPLOY_LMG;
        return;
    }
    if ( !G_CurrentWeaponDef( client, &wd ) ) {
        client->weaponTime = 0;
        memset( &client->reload, 0, sizeof( client->reload ) );
        client->ps.stats[STAT_DEPLOY] &= ~DEPLOY_LMG;
        return;
    }
    normal = client->ps.pm_type == PM_NORMAL;
    switched = normal && client->reloadSlot >= 0 &&
        client->reloadSlot != client->currentWeaponSlot;
    oldReload = client->reload.state;
    /* switching weapons drops the reload and the melee, and takes the raise time */
    if ( !normal || client->reloadSlot != client->currentWeaponSlot ) {
        memset( &client->reload, 0, sizeof( client->reload ) );
        client->melee.time = client->melee.delay = 0;
        client->weaponTime = BG_WeaponSwitchMsec(
            switched && G_SlotWeaponDef( client, client->reloadSlot, &old ) ? &old : NULL, &wd );
        /* switched away while the shot was still playing: spent is gone */
        if ( switched && client->discardWeapon ) {
            memset( &client->weaponSlots[client->reloadSlot], 0,
                    sizeof( client->weaponSlots[0] ) );
        }
        client->reloadSlot = client->currentWeaponSlot;
        /* the timer is the switch's now, and works no bolt */
        for ( slot = 0; slot < COD1_WEAPON_SLOT_NUM; slot++ ) {
            client->weaponSlots[slot].bolt.working = qfalse;
        }
        client->weaponRaising = qtrue;
        client->deployFrac = 0;
        client->adsFrac = 0;
        memset( &client->gunKick, 0, sizeof( client->gunKick ) );
        memset( &client->gunPose, 0, sizeof( client->gunPose ) );
        client->discardWeapon = qfalse;
        memset( &client->grenade, 0, sizeof( client->grenade ) );
    }
    clip = &client->weaponSlots[client->currentWeaponSlot].clipAmmo;
    reserve = &client->weaponSlots[client->currentWeaponSlot].reserveAmmo;
    bolt = &client->weaponSlots[client->currentWeaponSlot].bolt;

    deploys = BG_WeaponDeploys( &wd );
    deployed = deploys && ( client->ps.stats[STAT_DEPLOY] & DEPLOY_ON );
    client->deployFrac = BG_WeaponAdsStep( &wd, client->deployFrac, msec, deployed );
    ready = BG_WeaponReady( &wd, deployed, client->deployFrac );

    /* no melee until a bolt being worked has let the case go */
    button = ( client->buttons & BUTTON_MELEE ) && normal && !deployed &&
        !( bolt->working && bolt->unworked );
    melee = BG_MeleeStep( &wd, &client->melee, msec, button );
    if ( melee & MELEE_EV_START ) {
        memset( &client->reload, 0, sizeof( client->reload ) );
        memset( &client->grenade, 0, sizeof( client->grenade ) );
    }
    if ( melee & MELEE_EV_HIT ) {
        G_MeleeDamage( ent, wd.meleeDamage );
    }

    held = ( client->buttons & BUTTON_ATTACK ) && normal;
    loaded = *clip > 0 && client->reload.state == RELOAD_NONE && !client->melee.time
        && ready && ( bolt->working || !bolt->unworked );
    /* the click of a trigger pulled on an empty weapon that is done firing */
    if ( BG_DryFireStep( &client->dryFireTime, msec,
            held && !client->weaponRaising && client->weaponTime <= 1,
            *clip, client->weaponSlots[client->currentWeaponSlot].reserveAmmo ) ) {
        G_OthersSound( ent, "player_out_of_ammo" );
        if ( !wd.clipOnly ) {
            G_SwitchFromDry( ent );
        }
    }
    if ( !Q_stricmp( wd.weaponType, "grenade" ) ) {
        /* thrown when the trigger is let go, not when it is pulled */
        BG_WeaponStep( &wd, &client->weaponTime, msec, qfalse, qfalse );
        toggled = normal && ( ( client->buttons ^ client->oldbuttons ) &
            ( BUTTON_ADS | BUTTON_WALKING ) );
        events = BG_GrenadeStep( &wd, &client->grenade, msec, held, toggled,
            loaded && client->weaponTime == 0 );
        if ( events & GRENADE_EV_PULL ) {
            G_OthersSound( ent, wd.pullbackSound );
        }
        if ( events & GRENADE_EV_COOK ) {
            G_OthersSound( ent, "us_grenade_lever" );
        }
        shot = ( events & ( GRENADE_EV_THROW | GRENADE_EV_COOKOFF ) ) != 0;
        if ( shot ) {
            client->weaponTime = BG_WeaponFireMsec( &wd );
        }
    } else {
        shot = BG_WeaponStep( &wd, &client->weaponTime, msec, held, loaded );
    }
    if ( client->weaponTime == 0 ) {
        client->weaponRaising = qfalse;
    }
    if ( shot ) {
        BG_BoltShot( &wd, bolt, *clip - 1 );
    } else if ( BG_BoltStep( &wd, bolt, &client->weaponTime,
            normal && !client->weaponRaising && !client->melee.time &&
            client->reload.state == RELOAD_NONE ) ) {
        G_OthersSound( ent, wd.rechamberSound );
    }
    /* for the next command's pmove: may this be set down? */
    if ( normal && deploys && !client->weaponRaising && !client->melee.time ) {
        client->ps.stats[STAT_DEPLOY] |= DEPLOY_LMG;
    } else {
        client->ps.stats[STAT_DEPLOY] &= ~DEPLOY_LMG;
    }
    G_AimGun( client, &wd, msec );
    if ( shot ) {
        float rnd[4] = { random(), random(), random(), random() };

        G_FireWeapon( ent );
        /* after the shot, so it is the next one that feels the kick */
        BG_WeaponKickFire( &client->gunKick, &wd, client->adsFrac, rnd );
        client->discardWeapon = BG_WeaponSpent( &wd, *clip, *reserve );
    }

    /* as the stock game does, once the shot is done */
    if ( normal && client->discardWeapon && client->weaponTime <= 1 ) {
        G_DiscardWeapon( ent, &wd );
        return;
    }

    if ( deploys && !deployed ) {
        memset( &client->reload, 0, sizeof( client->reload ) );
    } else if ( normal && !client->melee.time ) {
        pulled = ( client->buttons & ~client->oldbuttons & BUTTON_ATTACK ) != 0;
        events = BG_ReloadStep( &wd, &client->reload, clip, reserve, msec,
            ( client->buttons & BUTTON_RELOAD ) != 0, pulled,
            client->weaponTime == 0 && ready );
        /* the closing move of a round by round reload; their own client
         * plays it for the reloader */
        if ( events & RELOAD_EV_END ) {
            G_OthersSound( ent, wd.reloadEndSound );
        }
        if ( events & RELOAD_EV_DONE ) {
            trap_SendServerCommand( ent->s.number, va( "wa %d %d", *clip, *reserve ) );
        }
    }

    if ( normal ) {
        G_WeaponEvent( ent, BG_WeaponAction( switched, melee, oldReload,
            client->reload.state, shot ) );
    }
}

#endif /* STANDALONE */
