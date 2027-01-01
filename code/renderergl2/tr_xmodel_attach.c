/*
===========================================================================
tr_xmodel_attach.c  --  put an attached xmodel on a posed skeleton

CoD attaches a head or a piece of gear with an empty tag: each of its bones
takes the pose of the body bone with the same name.  A weapon names a tag,
and its root bone goes there.  Either way the result is in the body's model
space, so both are drawn with the same origin and axis.
===========================================================================
*/
#include "../qcommon/q_shared.h"
#include "tr_xmodel.h"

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
