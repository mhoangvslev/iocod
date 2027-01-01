/* CoD's trigger_damage: which hits count, and when it has had enough of them. */
#ifndef G_DAMAGE_TRIGGER_H
#define G_DAMAGE_TRIGGER_H

#include "../qcommon/q_shared.h"

/* spawnflags: damage types the trigger ignores */
#define TRIGGER_DAMAGE_PISTOL_NO    1
#define TRIGGER_DAMAGE_RIFLE_NO     2
#define TRIGGER_DAMAGE_PROJ_NO      4
#define TRIGGER_DAMAGE_EXPLOSION_NO 8
#define TRIGGER_DAMAGE_SPLASH_NO    16
#define TRIGGER_DAMAGE_MELEE_NO     32
#define TRIGGER_DAMAGE_FLAME_NO     64
#define TRIGGER_DAMAGE_MISC_NO      256

/* Take one hit of means of death `mod`. A hit below `threshold` or of an ignored
   type is dropped. The rest add up in *total until they reach `accumulate`
   (0 fires on every hit). Returns qtrue when the trigger fires. */
qboolean G_DamageTriggerHit( int spawnflags, int threshold, int accumulate,
                             int *total, int mod, int damage );

/* Does the straight line from start to end pass through the box? */
qboolean G_SegmentTouchesBox( const vec3_t start, const vec3_t end,
                              const vec3_t mins, const vec3_t maxs );

#endif
