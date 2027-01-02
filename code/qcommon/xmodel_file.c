/*
===========================================================================
xmodel_file.c  --  read CoD xmodel (version 14) and xmodelparts files

xmodelparts, after the version:
  u16 bones with a parent, u16 root bones (which have no transform)
  for each bone with a parent: u8 parent, f32[3] position, i16[3] rotation
  for each bone, roots first: name, f32[3] mins, f32[3] maxs of its box
  for each bone: u8 part classification (the hit location)
===========================================================================
*/
#include "q_shared.h"
#include "xmodel_file.h"

int XModel_ReadParts( const byte *buf, int len, xmBone_t *bones, xmBoneBox_t *boxes,
                      int maxBones ) {
	xmR_t	r;
	int		i, numChildren, numRoots, numBones;

	if ( !buf || len < 6 ) {
		return -1;
	}
	xmR_init( &r, buf, len );
	if ( xmR_u16( &r ) != COD1_XMODEL_VERSION ) {
		return -1;
	}
	numChildren = xmR_u16( &r );
	numRoots = xmR_u16( &r );
	numBones = numChildren + numRoots;
	if ( numBones <= 0 || numBones > maxBones ) {
		return -1;
	}

	memset( bones, 0, sizeof( *bones ) * numBones );
	for ( i = 0; i < numBones; i++ ) {
		bones[i].parent = -1;
		bones[i].lRot[0] = 1.0f;
		bones[i].wRot[0] = 1.0f;
	}
	for ( i = numRoots; i < numBones; i++ ) {
		bones[i].parent = xmR_u8( &r );
		xmR_vec3( &r, bones[i].lTrans );
		xmR_quat( &r, bones[i].lRot );
	}
	for ( i = 0; i < numBones; i++ ) {
		vec3_t mins, maxs;

		xmR_str( &r, bones[i].name, sizeof( bones[i].name ) );
		xmR_vec3( &r, mins );
		xmR_vec3( &r, maxs );
		if ( boxes ) {
			VectorCopy( mins, boxes[i].mins );
			VectorCopy( maxs, boxes[i].maxs );
		}
	}
	if ( boxes ) {
		for ( i = 0; i < numBones; i++ ) {
			boxes[i].partClass = xmR_u8( &r );
		}
	}
	XModel_ComputeWorldBones( bones, numBones );
	return numBones;
}

void XModel_RestTurret( xmBone_t *bones, int numBones ) {
	int i;

	for ( i = 0; i < numBones; i++ ) {
		if ( !strcmp( bones[i].name, "tag_turret" ) ) {
			bones[i].lRot[0] = 1.0f;
			bones[i].lRot[1] = bones[i].lRot[2] = bones[i].lRot[3] = 0.0f;
		}
	}
	XModel_ComputeWorldBones( bones, numBones );
}

qboolean XModel_ReadLods( xmR_t *r, char names[XMODEL_MAX_LODS][MAX_QPATH], int *numLods,
                          vec3_t mins, vec3_t maxs ) {
	int i;

	*numLods = 0;
	if ( xmR_u16( r ) != COD1_XMODEL_VERSION ) {
		return qfalse;
	}
	xmR_vec3( r, mins );
	xmR_vec3( r, maxs );
	for ( i = 0; i < XMODEL_MAX_LODS; i++ ) {
		char name[MAX_QPATH];

		xmR_float( r );		// the distance to switch at
		xmR_str( r, name, sizeof( name ) );
		if ( name[0] ) {
			Q_strncpyz( names[( *numLods )++], name, MAX_QPATH );
		}
	}
	return *numLods > 0;
}
