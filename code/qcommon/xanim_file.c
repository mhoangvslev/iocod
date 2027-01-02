/*
===========================================================================
xanim_file.c  --  CoD xanim files (version 14): read them and pose with them

  u16 version
  u16 numFrames
  u16 numParts
  u8  flags          (0x01 = loop, 0x02 = delta)
  u16 framerate
  [if delta]:  a rotation and a translation track for tag_origin
  [if loop]:   numFrames++
  u8[ceil(numParts/8)]  flipFlags    (per-part bitmask)
  u8[ceil(numParts/8)]  simpleFlags
  name * numParts
  for each part:  rotation track, translation track
  u8 notifyCount, then for each: name, u16 frame

A track is u16 numKeys, then the frame of each key (left out for one key or a
key every frame; u16 if the animation has more than 255 frames), then the keys.
A rotation key is 3 x i16 / 32767 (x y z), or only z for a "simple" part; a
translation key is 3 x f32.
===========================================================================
*/
#include "q_shared.h"
#include "xmodel_file.h"
#include "xanim_file.h"

static int *ReadFrames( xmR_t *r, int numFrames, int numKeys, xaAlloc_t alloc ) {
	int	*frames = (int *)alloc( sizeof( int ) * numKeys );
	int	i;

	for ( i = 0; i < numKeys; i++ ) {
		if ( numKeys == 1 || numKeys == numFrames ) {
			frames[i] = i;
		} else if ( numFrames > 0xFF ) {
			frames[i] = xmR_u16( r );
		} else {
			frames[i] = xmR_u8( r );
		}
	}
	return frames;
}

// flip negates the stored quaternion: the same rotation, in the hemisphere that
// interpolates best
static void ReadRotTrack( xmR_t *r, int numFrames, xaRotTrack_t *track, qboolean flip,
                          qboolean simple, xaAlloc_t alloc ) {
	int i, numKeys = xmR_u16( r );

	memset( track, 0, sizeof( *track ) );
	if ( numKeys == 0 ) {
		return;
	}
	track->numKeys = numKeys;
	track->frames = ReadFrames( r, numFrames, numKeys, alloc );
	track->rots = (vec4_t *)alloc( sizeof( vec4_t ) * numKeys );
	for ( i = 0; i < numKeys; i++ ) {
		float	x = 0.0f, y = 0.0f, z, ww;

		if ( !simple ) {
			x = xmR_s16( r ) / 32767.0f;
			y = xmR_s16( r ) / 32767.0f;
		}
		z = xmR_s16( r ) / 32767.0f;
		ww = 1.0f - x * x - y * y - z * z;
		track->rots[i][0] = ( ww > 0.0f ) ? (float)sqrt( (double)ww ) : 0.0f;
		track->rots[i][1] = x;
		track->rots[i][2] = y;
		track->rots[i][3] = z;
		if ( flip ) {
			track->rots[i][0] = -track->rots[i][0];
			track->rots[i][1] = -track->rots[i][1];
			track->rots[i][2] = -track->rots[i][2];
			track->rots[i][3] = -track->rots[i][3];
		}
	}
}

static void ReadTransTrack( xmR_t *r, int numFrames, xaTransTrack_t *track, xaAlloc_t alloc ) {
	int i, numKeys = xmR_u16( r );

	memset( track, 0, sizeof( *track ) );
	if ( numKeys == 0 ) {
		return;
	}
	track->numKeys = numKeys;
	track->frames = ReadFrames( r, numFrames, numKeys, alloc );
	track->trans = (vec3_t *)alloc( sizeof( vec3_t ) * numKeys );
	for ( i = 0; i < numKeys; i++ ) {
		xmR_vec3( r, track->trans[i] );
	}
}

static void FreeTracks( xaRotTrack_t *rot, xaTransTrack_t *trans, xaRelease_t release ) {
	if ( rot->numKeys ) {
		release( rot->frames );
		release( rot->rots );
	}
	if ( trans->numKeys ) {
		release( trans->frames );
		release( trans->trans );
	}
}

xaAnim_t *XAnim_Read( const byte *buf, int len, xaAlloc_t alloc, xaRelease_t release ) {
	xmR_t		r;
	xaAnim_t	*anim;
	byte		flip[32], simple[32];
	int			i, version, numFrames, numParts, flags, framerate, flagBytes;

	if ( !buf || len < 9 ) {
		return NULL;
	}
	xmR_init( &r, buf, len );
	version = xmR_u16( &r );
	numFrames = xmR_u16( &r );
	numParts = xmR_u16( &r );
	flags = xmR_u8( &r );
	framerate = xmR_u16( &r );
	if ( version != COD1_XMODEL_VERSION || numParts <= 0 || numParts > (int)sizeof( flip ) * 8 ) {
		return NULL;
	}

	if ( flags & 0x2 ) {
		// the movement of tag_origin, which nothing uses yet
		xaRotTrack_t	rot;
		xaTransTrack_t	trans;

		ReadRotTrack( &r, numFrames, &rot, qfalse, qtrue, alloc );
		ReadTransTrack( &r, numFrames, &trans, alloc );
		FreeTracks( &rot, &trans, release );
	}
	if ( flags & 0x1 ) {
		numFrames++;		// the wrap frame
	}

	flagBytes = ( ( numParts - 1 ) >> 3 ) + 1;
	for ( i = 0; i < flagBytes && i < (int)sizeof( flip ); i++ ) {
		flip[i] = xmR_u8( &r );
	}
	for ( i = 0; i < flagBytes && i < (int)sizeof( flip ); i++ ) {
		simple[i] = xmR_u8( &r );
	}

	anim = (xaAnim_t *)alloc( sizeof( *anim ) );
	anim->numFrames = numFrames;
	anim->numParts = numParts;
	anim->framerate = framerate;
	anim->flags = flags;
	anim->parts = (xaPartAnim_t *)alloc( sizeof( *anim->parts ) * numParts );
	memset( anim->parts, 0, sizeof( *anim->parts ) * numParts );
	for ( i = 0; i < numParts; i++ ) {
		xmR_str( &r, anim->parts[i].partName, sizeof( anim->parts[i].partName ) );
	}
	for ( i = 0; i < numParts; i++ ) {
		int bit = 1 << ( i & 7 );

		ReadRotTrack( &r, numFrames, &anim->parts[i].rotTrack,
			( flip[i >> 3] & bit ) != 0, ( simple[i >> 3] & bit ) != 0, alloc );
		ReadTransTrack( &r, numFrames, &anim->parts[i].transTrack, alloc );
	}
	return anim;
}

void XAnim_Free( xaAnim_t *anim, xaRelease_t release ) {
	int i;

	if ( !anim ) {
		return;
	}
	for ( i = 0; i < anim->numParts; i++ ) {
		FreeTracks( &anim->parts[i].rotTrack, &anim->parts[i].transTrack, release );
	}
	release( anim->parts );
	release( anim );
}

// spherical interpolation between two unit quaternions, by the shorter way
static void Slerp( const vec4_t a, const vec4_t b, float t, vec4_t out ) {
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

// the last key at or before a frame, or -1; *lerp is how far on to the next
static int KeyAt( const int *frames, int numKeys, int frame, float fraction, float *lerp ) {
	int lo = 0, hi = numKeys - 1, key = -1;

	while ( lo <= hi ) {
		int mid = ( lo + hi ) / 2;

		if ( frames[mid] <= frame ) {
			key = mid;
			lo = mid + 1;
		} else {
			hi = mid - 1;
		}
	}
	*lerp = 0.0f;
	if ( key >= 0 && key + 1 < numKeys && frames[key + 1] > frames[key] ) {
		*lerp = ( frame - frames[key] + fraction ) / ( frames[key + 1] - frames[key] );
		if ( *lerp > 1.0f ) {
			*lerp = 1.0f;
		}
	}
	return key;
}

int XAnim_Eval( const xaAnim_t *anim, float fframe, xmBone_t *bones, int numBones ) {
	int		i, j, key, matched = 0;
	int		frame = (int)fframe;
	float	fraction = fframe - (float)frame;
	float	lerp;

	if ( frame < 0 ) {
		frame = 0;
		fraction = 0.0f;
	}
	if ( frame >= anim->numFrames - 1 ) {
		frame = anim->numFrames - 1;
	}

	for ( i = 0; i < anim->numParts; i++ ) {
		const xaPartAnim_t *part = &anim->parts[i];

		// every bone of the name: combined skeletons can have two
		for ( j = 0; j < numBones; j++ ) {
			if ( Q_stricmp( bones[j].name, part->partName ) ) {
				continue;
			}
			matched++;

			if ( part->rotTrack.numKeys > 0 ) {
				key = KeyAt( part->rotTrack.frames, part->rotTrack.numKeys, frame, fraction,
					&lerp );
				if ( key >= 0 && lerp > 0.0f ) {
					Slerp( part->rotTrack.rots[key], part->rotTrack.rots[key + 1], lerp,
						bones[j].lRot );
				} else if ( key >= 0 ) {
					Vector4Copy( part->rotTrack.rots[key], bones[j].lRot );
				}
			}
			if ( part->transTrack.numKeys > 0 ) {
				key = KeyAt( part->transTrack.frames, part->transTrack.numKeys, frame, fraction,
					&lerp );
				if ( key >= 0 && lerp > 0.0f ) {
					const float	*from = part->transTrack.trans[key];
					vec3_t		step;

					VectorSubtract( part->transTrack.trans[key + 1], from, step );
					VectorMA( from, lerp, step, bones[j].lTrans );
				} else if ( key >= 0 ) {
					VectorCopy( part->transTrack.trans[key], bones[j].lTrans );
				}
			}
		}
	}

	XModel_ComputeWorldBones( bones, numBones );
	return matched;
}

static const xaPartAnim_t *FindPart( const xaAnim_t *anim, const char *name ) {
	int i;

	for ( i = 0; i < anim->numParts; i++ ) {
		if ( !Q_stricmp( anim->parts[i].partName, name ) ) {
			return &anim->parts[i];
		}
	}
	return NULL;
}

void XAnim_EvalMixed( const xaAnim_t *a, float aFrame, const xaAnim_t *b, float bFrame,
		xmBone_t *bones, int numBones ) {
	static xmBone_t	other[XMODEL_MAX_BONES * 2];
	int				i, axis;

	if ( numBones > XMODEL_MAX_BONES * 2 ) {
		numBones = XMODEL_MAX_BONES * 2;
	}
	Com_Memcpy( other, bones, sizeof( bones[0] ) * numBones );
	XAnim_Eval( a, aFrame, bones, numBones );
	XAnim_Eval( b, bFrame, other, numBones );

	for ( i = 0; i < numBones; i++ ) {
		const xaPartAnim_t	*pa = FindPart( a, bones[i].name );
		const xaPartAnim_t	*pb = FindPart( b, bones[i].name );

		if ( !pb ) {
			continue;
		}
		if ( pb->rotTrack.numKeys > 0 ) {
			if ( pa && pa->rotTrack.numKeys > 0 ) {
				vec4_t from;

				Vector4Copy( bones[i].lRot, from );
				Slerp( from, other[i].lRot, 0.5f, bones[i].lRot );
			} else {
				Vector4Copy( other[i].lRot, bones[i].lRot );
			}
		}
		if ( pa ) {
			// a clip that names the bone counts, with no movement if it has none
			for ( axis = 0; axis < 3; axis++ ) {
				float ta = pa->transTrack.numKeys > 0 ? bones[i].lTrans[axis] : 0;
				float tb = pb->transTrack.numKeys > 0 ? other[i].lTrans[axis] : 0;

				if ( pa->transTrack.numKeys > 0 || pb->transTrack.numKeys > 0 ) {
					bones[i].lTrans[axis] = 0.5f * ( ta + tb );
				}
			}
		} else if ( pb->transTrack.numKeys > 0 ) {
			VectorCopy( other[i].lTrans, bones[i].lTrans );
		}
	}
	XModel_ComputeWorldBones( bones, numBones );
}

void XModel_BlendPose( xmBone_t *bones, const xmBone_t *from, int numBones, float t ) {
	int i, axis;

	if ( t >= 1.0f ) {
		return;
	}
	for ( i = 0; i < numBones; i++ ) {
		vec4_t to;

		Vector4Copy( bones[i].lRot, to );
		Slerp( from[i].lRot, to, t, bones[i].lRot );
		for ( axis = 0; axis < 3; axis++ ) {
			bones[i].lTrans[axis] = from[i].lTrans[axis] +
				t * ( bones[i].lTrans[axis] - from[i].lTrans[axis] );
		}
	}
	XModel_ComputeWorldBones( bones, numBones );
}
