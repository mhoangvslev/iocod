// The body of a player on a fixed machine gun, as the stock game module picks
// it: four clips, by how far the gun is turned and how high it is, mixed.
// Include q_shared.h and bg_turret.h first.
#ifndef BG_GUNNER_H
#define BG_GUNNER_H

#define GUNNER_CLIPS	4

typedef struct {
	char	name[GUNNER_CLIPS][MAX_QPATH];
	float	weight[GUNNER_CLIPS];		// they add to 1
	vec3_t	offset;		// where the body stands, from the gun's tag_weapon, in the tag's frame
	float	yaw;		// of the body, on top of the way the gun points
} gunnerPose_t;

// the movement a clip saves for the whole body; false if there is no such clip
typedef qboolean (*gunnerDelta_t)( const char *name, vec3_t offset, float *yaw );

// yaw is the gun's from the way it was placed; height is the gunner's feet above
// the gun's tag_weapon (negative: the tag is above them)
qboolean	BG_GunnerPose( turretStance_t stance, qboolean firing, float yaw, float height,
				gunnerDelta_t delta, gunnerPose_t *out );

#endif
