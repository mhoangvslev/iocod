/*
===========================================================================
xpose.c  --  pose a CoD skeleton, and put attached models on it

CoD attaches a head or a piece of gear with an empty tag: each of its bones
takes the pose of the body bone with the same name.  A weapon names a tag,
and its root bone goes there.  Either way the result is in the body's model
space, so both are drawn with the same origin and axis.
===========================================================================
*/
#include "q_shared.h"
#include "xpose.h"

void XModel_ComputeWorldBones( xmBone_t *bones, int numBones )
{
    int i;
    for ( i = 0; i < numBones; i++ ) {
        int p = bones[i].parent;
        if ( p >= 0 && p < i ) {           /* parent must already be processed */
            vec3_t rotTrans;
            Quat_Mul   ( bones[p].wRot, bones[i].lRot,   bones[i].wRot  );
            Quat_RotVec( bones[p].wRot, bones[i].lTrans, rotTrans        );
            VectorAdd  ( bones[p].wTrans, rotTrans,       bones[i].wTrans );
        } else {
            VectorCopy ( bones[i].lTrans, bones[i].wTrans );
            Vector4Copy( bones[i].lRot,   bones[i].wRot   );
        }
    }
}

// spherical interpolation between two unit quaternions, by the shorter way
void Quat_Slerp( const vec4_t a, const vec4_t b, float t, vec4_t out ) {
	float	dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
	float	sign = dot < 0.0f ? -1.0f : 1.0f;
	float	s0, s1, len;
	int		i;

	dot *= sign;
	if ( dot > 0.9995f ) {
		s0 = 1.0f - t;
		s1 = t;
	} else {
		float theta = (float)acos( (double)dot );

		s0 = (float)( sin( (double)( ( 1.0f - t ) * theta ) ) / sin( (double)theta ) );
		s1 = (float)( sin( (double)( t * theta ) ) / sin( (double)theta ) );
	}
	for ( i = 0; i < 4; i++ ) {
		out[i] = s0 * a[i] + s1 * sign * b[i];
	}
	len = out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3];
	if ( len > 0.0f ) {
		float inv = 1.0f / (float)sqrt( (double)len );

		for ( i = 0; i < 4; i++ ) {
			out[i] *= inv;
		}
	}
}

void XModel_BlendPose( xmBone_t *bones, const xmBone_t *from, int numBones, float t ) {
	int i, axis;

	if ( t >= 1.0f ) {
		return;
	}
	for ( i = 0; i < numBones; i++ ) {
		vec4_t to;

		Vector4Copy( bones[i].lRot, to );
		Quat_Slerp( from[i].lRot, to, t, bones[i].lRot );
		for ( axis = 0; axis < 3; axis++ ) {
			bones[i].lTrans[axis] = from[i].lTrans[axis] +
				t * ( bones[i].lTrans[axis] - from[i].lTrans[axis] );
		}
	}
	XModel_ComputeWorldBones( bones, numBones );
}

// the rotation of Quake angles, in a model whose x is forward and y is left
static void AnglesToQuat( const vec3_t angles, vec4_t out ) {
	float	half = (float)( M_PI / 360.0 );
	vec4_t	yaw = { 0, 0, 0, 0 }, pitch = { 0, 0, 0, 0 }, roll = { 0, 0, 0, 0 }, yp;

	yaw[0] = (float)cos( angles[YAW] * half );
	yaw[3] = (float)sin( angles[YAW] * half );
	pitch[0] = (float)cos( angles[PITCH] * half );
	pitch[2] = (float)sin( angles[PITCH] * half );
	roll[0] = (float)cos( angles[ROLL] * half );
	roll[1] = (float)sin( angles[ROLL] * half );
	Quat_Mul( yaw, pitch, yp );
	Quat_Mul( yp, roll, out );
}

void XModel_TurnBones( xmBone_t *bones, int numBones, const char *const *names,
                       const vec3_t *angles, int numNames, const vec3_t offset ) {
	int i, j;

	for ( i = 0; i < numBones; i++ ) {
		xmBone_t	*bone = &bones[i];
		int			p = bone->parent;

		if ( p >= 0 && p < i ) {
			vec3_t turned;

			Quat_Mul( bones[p].wRot, bone->lRot, bone->wRot );
			Quat_RotVec( bones[p].wRot, bone->lTrans, turned );
			VectorAdd( bones[p].wTrans, turned, bone->wTrans );
		} else {
			VectorCopy( bone->lTrans, bone->wTrans );
			Vector4Copy( bone->lRot, bone->wRot );
		}
		for ( j = 0; j < numNames; j++ ) {
			if ( !Q_stricmp( bone->name, names[j] ) ) {
				vec4_t turn, rot;

				AnglesToQuat( angles[j], turn );
				Quat_Mul( turn, bone->wRot, rot );
				Vector4Copy( rot, bone->wRot );
				break;
			}
		}
	}
	for ( i = 0; i < numBones; i++ ) {
		VectorAdd( bones[i].wTrans, offset, bones[i].wTrans );
	}
}

void XModel_PlayerTurn( xmBone_t *bones, int numBones, const xmTurn_t *turn ) {
	// the names the retail game module turns
	static const char *const names[PAB_NUM] = {
		"back_low", "back_mid", "back_up", "neck", "head", "pelvis"
	};

	XModel_TurnBones( bones, numBones, names, turn->angles, PAB_NUM, turn->offset );
}

static const xmBone_t *FindBone( const xmBone_t *bones, int numBones, const char *name ) {
	int i;

	for ( i = 0; i < numBones; i++ ) {
		if ( !Q_stricmp( bones[i].name, name ) ) {
			return &bones[i];
		}
	}
	return NULL;
}

// world transform of a bone hanging below `from`
static void Compose( const xmBone_t *from, xmBone_t *bone ) {
	vec3_t offset;

	Quat_Mul( from->wRot, bone->lRot, bone->wRot );
	Quat_RotVec( from->wRot, bone->lTrans, offset );
	VectorAdd( from->wTrans, offset, bone->wTrans );
}

void XModel_AttachBones( const xmBone_t *parent, int numParent,
                         xmBone_t *child, int numChild, const char *tag ) {
	const xmBone_t	*root = tag[0] ? FindBone( parent, numParent, tag ) : NULL;
	int				i;

	for ( i = 0; i < numChild; i++ ) {
		xmBone_t		*bone = &child[i];
		const xmBone_t	*same = tag[0] ? NULL : FindBone( parent, numParent, bone->name );

		if ( same ) {
			VectorCopy( same->wTrans, bone->wTrans );
			Vector4Copy( same->wRot, bone->wRot );
		} else if ( bone->parent >= 0 && bone->parent < i ) {
			Compose( &child[bone->parent], bone );
		} else if ( root ) {
			Compose( root, bone );
		} else {
			VectorCopy( bone->lTrans, bone->wTrans );
			Vector4Copy( bone->lRot, bone->wRot );
		}
	}
}

void XModel_MergeTorso( xmBone_t *bones, const xmBone_t *torso, int numBones,
                        const char *torsoRoot ) {
	byte	inTorso[XMODEL_MAX_BONES];
	int		i;

	// parents come before their children
	for ( i = 0; i < numBones && i < XMODEL_MAX_BONES; i++ ) {
		int parent = bones[i].parent;

		inTorso[i] = !Q_stricmp( bones[i].name, torsoRoot )
			|| ( parent >= 0 && parent < i && inTorso[parent] );
		if ( inTorso[i] ) {
			VectorCopy( torso[i].lTrans, bones[i].lTrans );
			Vector4Copy( torso[i].lRot, bones[i].lRot );
		}
	}
}

void XModel_OffsetPose( const xmBone_t *bind, int numBones,
                        void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                        int anim, float frame, xmBone_t *out ) {
	int i;

	// CoD animation translations are offsets from the bind pose.  The evaluator
	// writes the bones that have keys, so start from nothing and add the bind pose.
	memcpy( out, bind, sizeof( *out ) * numBones );
	for ( i = 0; i < numBones; i++ ) {
		VectorClear( out[i].lTrans );
	}
	eval( anim, frame, out, numBones );
	for ( i = 0; i < numBones; i++ ) {
		VectorAdd( out[i].lTrans, bind[i].lTrans, out[i].lTrans );
	}
}

#define NUM_PART_CLASSES	19

void XModel_ClearHit( xmHit_t *hit ) {
	hit->bone = -1;
	hit->hitLoc = 0;
	hit->priority = 2;		// retail: a part of priority 0 or 1 is never hit
	hit->fraction = 1.0f;
}

// where the segment enters a box, as a fraction of it; false if it does not
static qboolean SegmentEntersBox( const vec3_t start, const vec3_t end, const vec3_t mins,
                                  const vec3_t maxs, float *fraction ) {
	float	enter = 0.0f, leave = 1.0f;
	int		i;

	for ( i = 0; i < 3; i++ ) {
		float	d = end[i] - start[i];
		float	t0, t1, swap;

		if ( d == 0.0f ) {
			if ( start[i] < mins[i] || start[i] > maxs[i] ) {
				return qfalse;
			}
			continue;
		}
		t0 = ( mins[i] - start[i] ) / d;
		t1 = ( maxs[i] - start[i] ) / d;
		if ( t0 > t1 ) {
			swap = t0;
			t0 = t1;
			t1 = swap;
		}
		enter = t0 > enter ? t0 : enter;
		leave = t1 < leave ? t1 : leave;
		if ( enter > leave ) {
			return qfalse;
		}
	}
	*fraction = enter;
	return qtrue;
}

void XModel_TraceBones( const xmBone_t *bones, const xmBoneBox_t *boxes, int numBones,
                        const byte *priorityMap, const vec3_t start, const vec3_t end,
                        xmHit_t *best ) {
	byte	classes[XMODEL_MAX_BONES];
	int		i;

	for ( i = 0; i < numBones && i < XMODEL_MAX_BONES; i++ ) {
		const xmBone_t	*bone = &bones[i];
		int				cls = boxes[i].partClass < NUM_PART_CLASSES ? boxes[i].partClass : 0;
		int				priority;
		vec4_t			inverse;
		vec3_t			offset, localStart, localEnd;
		float			fraction;

		// as retail: a bone with no part of its own counts as its parent's
		if ( priorityMap[cls] == 1 && bone->parent >= 0 && bone->parent < i ) {
			cls = classes[bone->parent];
		}
		classes[i] = cls;

		priority = priorityMap[cls];
		if ( priority < best->priority || VectorCompare( boxes[i].mins, boxes[i].maxs ) ) {
			continue;
		}
		inverse[0] = bone->wRot[0];
		inverse[1] = -bone->wRot[1];
		inverse[2] = -bone->wRot[2];
		inverse[3] = -bone->wRot[3];
		VectorSubtract( start, bone->wTrans, offset );
		Quat_RotVec( inverse, offset, localStart );
		VectorSubtract( end, bone->wTrans, offset );
		Quat_RotVec( inverse, offset, localEnd );

		if ( SegmentEntersBox( localStart, localEnd, boxes[i].mins, boxes[i].maxs, &fraction )
			&& ( priority > best->priority || fraction < best->fraction ) ) {
			best->bone = i;
			best->hitLoc = cls;
			best->priority = priority;
			best->fraction = fraction;
		}
	}
}

// one part's pose, part of the way from its last animation
static void PartPose( const xmBone_t *bind, int numBones,
                      void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                      const xmPosePart_t *part, xmBone_t *out ) {
	XModel_OffsetPose( bind, numBones, eval, part->anim, part->frame, out );
	if ( part->from > 0 && part->blend < 1.0f ) {
		xmBone_t from[XMODEL_MAX_BONES];

		XModel_OffsetPose( bind, numBones, eval, part->from, part->fromFrame, from );
		XModel_BlendPose( out, from, numBones, part->blend );
	}
}

void XModel_BlendedPlayerPose( const xmBone_t *bind, int numBones,
                        void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                        const xmPosePart_t *legs, const xmPosePart_t *torso, xmBone_t *out ) {
	qboolean blending = legs->blend < 1.0f || torso->blend < 1.0f;

	PartPose( bind, numBones, eval, legs, out );
	if ( torso->anim > 0 && ( blending || torso->anim != legs->anim
			|| torso->frame != legs->frame ) ) {
		xmBone_t pose[XMODEL_MAX_BONES];

		PartPose( bind, numBones, eval, torso, pose );
		XModel_MergeTorso( out, pose, numBones, "bip01 spine" );
	}
	XModel_ComputeWorldBones( out, numBones );
}

void XModel_PlayerPose( const xmBone_t *bind, int numBones,
                        void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                        int legsAnim, float legsFrame, int torsoAnim, float torsoFrame,
                        xmBone_t *out ) {
	xmPosePart_t legs = { legsAnim, legsFrame, 0, 0.0f, 1.0f };
	xmPosePart_t torso = { torsoAnim, torsoFrame, 0, 0.0f, 1.0f };

	XModel_BlendedPlayerPose( bind, numBones, eval, &legs, &torso, out );
}

// the bones of a gun model that turn with its aim, about tag_aim; the mesh
// hangs on tag_aim_animated
static const char *aimBones[] = { "tag_aim", "tag_aim_animated", "tag_flash" };

static qboolean IsAimBone( const char *name ) {
	int i;

	for ( i = 0; i < ARRAY_LEN( aimBones ); i++ ) {
		if ( !Q_stricmp( name, aimBones[i] ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

static void TurnBone( xmBone_t *bone, const vec4_t turn ) {
	vec4_t	local;

	Quat_Mul( turn, bone->lRot, local );
	Vector4Copy( local, bone->lRot );
}

void XModel_AimCrewGun( xmBone_t *bones, int numBones, const vec3_t angles ) {
	float	pitch = DEG2RAD( angles[PITCH] ) * 0.5f, yaw = DEG2RAD( angles[YAW] ) * 0.5f;
	vec4_t	qPitch = { cos( pitch ), 0, sin( pitch ), 0 };
	vec4_t	qYaw = { cos( yaw ), 0, 0, sin( yaw ) };
	int		i;

	for ( i = 0; i < numBones; i++ ) {
		if ( !Q_stricmp( bones[i].name, "tag_secondary_base" ) ) {
			TurnBone( &bones[i], qYaw );
		} else if ( !Q_stricmp( bones[i].name, "tag_secondary_gun" ) ) {
			TurnBone( &bones[i], qPitch );
		}
	}
	XModel_ComputeWorldBones( bones, numBones );
}

// turn a gun's model by pitch and yaw in the model's space, as it is aimed;
// what hangs from the turned bones goes along.  World transforms must be computed.
void XModel_AimGun( xmBone_t *bones, int numBones, const vec3_t angles ) {
	float	pitch = DEG2RAD( angles[PITCH] ) * 0.5f, yaw = DEG2RAD( angles[YAW] ) * 0.5f;
	vec4_t	qPitch = { cos( pitch ), 0, sin( pitch ), 0 };
	vec4_t	qYaw = { cos( yaw ), 0, 0, sin( yaw ) };
	vec4_t	turn;
	vec3_t	pivot = { 0, 0, 0 };
	byte	turned[XMODEL_MAX_BONES];
	int		i, parent;

	for ( i = 0; i < numBones && Q_stricmp( bones[i].name, "tag_aim" ); i++ ) {
	}
	if ( i == numBones ) {
		// a vehicle's: the turret turns and the barrel in it elevates
		for ( i = 0; i < numBones; i++ ) {
			if ( !Q_stricmp( bones[i].name, "tag_turret" ) ) {
				TurnBone( &bones[i], qYaw );
			} else if ( !Q_stricmp( bones[i].name, "tag_barrel" ) ) {
				TurnBone( &bones[i], qPitch );
			}
		}
		XModel_ComputeWorldBones( bones, numBones );
		return;
	}
	VectorCopy( bones[i].wTrans, pivot );
	Quat_Mul( qYaw, qPitch, turn );

	// parents come before their children, so each is placed once
	for ( i = 0; i < numBones && i < XMODEL_MAX_BONES; i++ ) {
		parent = bones[i].parent;
		if ( parent >= 0 && parent < i && turned[parent] ) {
			Compose( &bones[parent], &bones[i] );
			turned[i] = 1;
		} else if ( IsAimBone( bones[i].name ) ) {
			vec3_t	offset, rotated;
			vec4_t	world;

			VectorSubtract( bones[i].wTrans, pivot, offset );
			Quat_RotVec( turn, offset, rotated );
			VectorAdd( pivot, rotated, bones[i].wTrans );
			Quat_Mul( turn, bones[i].wRot, world );
			Vector4Copy( world, bones[i].wRot );
			turned[i] = 1;
		} else {
			turned[i] = 0;
			if ( parent >= 0 && parent < i ) {
				Compose( &bones[parent], &bones[i] );
			}
		}
	}
}

void XModel_KeepTranslations( xmBone_t *bones, const xmBone_t *bind, int numBones ) {
	int i;

	for ( i = 0; i < numBones; i++ ) {
		VectorCopy( bind[i].lTrans, bones[i].lTrans );
	}
	XModel_ComputeWorldBones( bones, numBones );
}
