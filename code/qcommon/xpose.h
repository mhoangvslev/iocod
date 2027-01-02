// Posing a CoD skeleton.  No renderer in here, so the game module can pose
// players with the code that draws them.  Include q_shared.h first.
#ifndef XPOSE_H
#define XPOSE_H

#define XMODEL_MAX_BONES    256

// a bone of a bind pose or of an evaluated animation pose
typedef struct {
	int		parent;		// -1 = root
	char	name[64];
	vec3_t	lTrans;		// local translation
	vec4_t	lRot;		// local rotation [w,x,y,z] (Hamilton)
	vec3_t	wTrans;		// model space, computed
	vec4_t	wRot;
} xmBone_t;

// out = a * b
static ID_INLINE void Quat_Mul( const vec4_t a, const vec4_t b, vec4_t out ) {
	out[0] = a[0]*b[0] - a[1]*b[1] - a[2]*b[2] - a[3]*b[3];
	out[1] = a[0]*b[1] + a[1]*b[0] + a[2]*b[3] - a[3]*b[2];
	out[2] = a[0]*b[2] - a[1]*b[3] + a[2]*b[0] + a[3]*b[1];
	out[3] = a[0]*b[3] + a[1]*b[2] - a[2]*b[1] + a[3]*b[0];
}

// out = v rotated by the unit quaternion q
static ID_INLINE void Quat_RotVec( const vec4_t q, const vec3_t v, vec3_t out ) {
	float qw = q[0], qx = q[1], qy = q[2], qz = q[3];
	float vx = v[0], vy = v[1], vz = v[2];
	float tx = 2.0f * ( qy*vz - qz*vy );
	float ty = 2.0f * ( qz*vx - qx*vz );
	float tz = 2.0f * ( qx*vy - qy*vx );

	out[0] = vx + qw*tx + qy*tz - qz*ty;
	out[1] = vy + qw*ty + qz*tx - qx*tz;
	out[2] = vz + qw*tz + qx*ty - qy*tx;
}

// a posed skeleton takes the bind pose's translations, keeping its rotations
void XModel_KeepTranslations( xmBone_t *bones, const xmBone_t *bind, int numBones );

// aim a gun's model: pitch and yaw it about tag_aim
void XModel_AimGun( xmBone_t *bones, int numBones, const vec3_t angles );
// the machine gun of a jeep's or tank's gunner (tag_secondary_*), by pitch and
// yaw in the model's space.  World transforms must be computed.
void		XModel_AimCrewGun( xmBone_t *bones, int numBones, const vec3_t angles );

// world transforms from the local ones; parents come before their children
void XModel_ComputeWorldBones( xmBone_t *bones, int numBones );

// spherical interpolation between two unit quaternions, by the shorter way
void Quat_Slerp( const vec4_t a, const vec4_t b, float t, vec4_t out );

// Moves `bones` back toward the pose `from`: t is 0 for all of `from`, 1 for none.
void XModel_BlendPose( xmBone_t *bones, const xmBone_t *from, int numBones, float t );

// place a model's bones on a posed parent skeleton
void XModel_AttachBones( const xmBone_t *parent, int numParent,
                         xmBone_t *child, int numChild, const char *tag );

// the bones from torsoRoot down take the torso pose (local transforms)
void XModel_MergeTorso( xmBone_t *bones, const xmBone_t *torso, int numBones,
                        const char *torsoRoot );

// a player animation applied to a bind pose (local transforms)
void XModel_OffsetPose( const xmBone_t *bind, int numBones,
                        void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                        int anim, float frame, xmBone_t *out );

// the box of a bone, in the bone's space, and the body part it belongs to
typedef struct {
	vec3_t	mins, maxs;
	byte	partClass;		// a hit location, 0 for none
} xmBoneBox_t;

// the best bone a bullet's path crosses
typedef struct {
	int		bone;			// -1 for none
	int		hitLoc;
	int		priority;
	float	fraction;		// of the way from start to end
} xmHit_t;

void XModel_ClearHit( xmHit_t *hit );

// Tests the segment, in model space, against the posed bones and keeps the
// better of each and `best`.  priorityMap is indexed by part class.
void XModel_TraceBones( const xmBone_t *bones, const xmBoneBox_t *boxes, int numBones,
                        const byte *priorityMap, const vec3_t start, const vec3_t end,
                        xmHit_t *best );

// an animation part of a player's pose, and the one it is crossfading from
typedef struct {
	int		anim;
	float	frame;
	int		from;
	float	fromFrame;
	float	blend;		// 0 for all of from, 1 for all of anim
} xmPosePart_t;

void XModel_BlendedPlayerPose( const xmBone_t *bind, int numBones,
                        void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                        const xmPosePart_t *legs, const xmPosePart_t *torso, xmBone_t *out );

// how a player's bones turn with their aim: Quake angles about the model's axes,
// and a shift of the whole body
enum {
	PAB_BACK_LOW,
	PAB_BACK_MID,
	PAB_BACK_UP,
	PAB_NECK,
	PAB_HEAD,
	PAB_PELVIS,
	PAB_NUM
};

typedef struct {
	vec3_t	angles[PAB_NUM];
	vec3_t	offset;
} xmTurn_t;

// turns each named bone, and all that hangs from it, about its joint
void XModel_TurnBones( xmBone_t *bones, int numBones, const char *const *names,
                       const vec3_t *angles, int numNames, const vec3_t offset );

// the turn applied to a posed player's bones
void XModel_PlayerTurn( xmBone_t *bones, int numBones, const xmTurn_t *turn );

// a player's pose: the legs animation, with the spine and above from the torso
// one, on the bind pose
void XModel_PlayerPose( const xmBone_t *bind, int numBones,
                        void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                        int legsAnim, float legsFrame, int torsoAnim, float torsoFrame,
                        xmBone_t *out );

#endif
