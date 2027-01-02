// The machine guns fixed to a map, misc_mg42 and misc_turret
#pragma once

#ifdef STANDALONE

void		SP_turret( gentity_t *ent );
// whether this player may get on this gun now
qboolean	G_TurretCanUse( gentity_t *turret, gentity_t *player, vec3_t aimPoint );
// off the gun, if on one, back to where they got on
void		G_TurretDismount( gentity_t *player );
// the weapon file of a gun, NULL for any other entity
const char	*G_TurretWeaponName( const gentity_t *ent );
float		G_TurretHeat( const gentity_t *ent );
qboolean	G_TurretOverheating( const gentity_t *ent );

// in g_weapon_cod1.c: one bullet of the gun, with no spread
void		G_FireTurretBullet( gentity_t *gunner, gentity_t *turret, vec3_t muzzle,
				const vec3_t angles, int damage, const weaponDef_t *wd );

#endif
