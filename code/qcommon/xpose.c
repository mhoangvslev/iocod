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
