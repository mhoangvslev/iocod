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

void XModel_PlayerPose( const xmBone_t *bind, int numBones,
                        void (*eval)( int anim, float frame, xmBone_t *bones, int numBones ),
                        int legsAnim, float legsFrame, int torsoAnim, float torsoFrame,
                        xmBone_t *out ) {
	XModel_OffsetPose( bind, numBones, eval, legsAnim, legsFrame, out );
	if ( torsoAnim > 0 && ( torsoAnim != legsAnim || torsoFrame != legsFrame ) ) {
		xmBone_t torso[XMODEL_MAX_BONES];

		XModel_OffsetPose( bind, numBones, eval, torsoAnim, torsoFrame, torso );
		XModel_MergeTorso( out, torso, numBones, "bip01 spine" );
	}
	XModel_ComputeWorldBones( out, numBones );
}

// turn one bone by pitch and yaw in the model's space, as a gun is aimed;
// what hangs from it goes along.  The bones' world transforms must be computed.
void XModel_AimBone( xmBone_t *bones, int numBones, const char *name, const vec3_t angles ) {
	float	pitch = DEG2RAD( angles[PITCH] ) * 0.5f, yaw = DEG2RAD( angles[YAW] ) * 0.5f;
	vec4_t	qPitch = { cos( pitch ), 0, sin( pitch ), 0 };
	vec4_t	qYaw = { cos( yaw ), 0, 0, sin( yaw ) };
	vec4_t	turn, world, inverse;
	int		i, parent;

	for ( i = 0; i < numBones && Q_stricmp( bones[i].name, name ); i++ ) {
	}
	if ( i == numBones ) {
		return;
	}
	Quat_Mul( qYaw, qPitch, turn );
	Quat_Mul( turn, bones[i].wRot, world );
	parent = bones[i].parent;
	if ( parent >= 0 && parent < i ) {
		VectorSet( inverse + 1, -bones[parent].wRot[1], -bones[parent].wRot[2], -bones[parent].wRot[3] );
		inverse[0] = bones[parent].wRot[0];
		Quat_Mul( inverse, world, bones[i].lRot );
	} else {
		Vector4Copy( world, bones[i].lRot );
	}
	XModel_ComputeWorldBones( bones, numBones );
}
