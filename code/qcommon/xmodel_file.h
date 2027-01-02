// CoD xmodel and xmodelparts files.  The renderer draws from them and the game
// module tests bullets against them.  Include q_shared.h first.
#ifndef XMODEL_FILE_H
#define XMODEL_FILE_H

#include <math.h>
#include "xpose.h"

#define COD1_XMODEL_VERSION	0x0E
#define XMODEL_MAX_LODS		3

// a sequential little-endian reader; past the end it reads zeroes
typedef struct {
	const byte	*buf;
	int			pos;
	int			size;
} xmR_t;

static ID_INLINE void xmR_init( xmR_t *r, const byte *buf, int size ) {
	r->buf = buf;
	r->pos = 0;
	r->size = size;
}

static ID_INLINE byte xmR_u8( xmR_t *r ) {
	return ( r->pos < r->size ) ? r->buf[r->pos++] : 0;
}

static ID_INLINE signed char xmR_s8( xmR_t *r ) {
	return (signed char)xmR_u8( r );
}

static ID_INLINE unsigned short xmR_u16( xmR_t *r ) {
	unsigned short v;

	if ( r->pos + 2 > r->size ) {
		r->pos = r->size;
		return 0;
	}
	v = (unsigned short)( r->buf[r->pos] | ( r->buf[r->pos + 1] << 8 ) );
	r->pos += 2;
	return v;
}

static ID_INLINE short xmR_s16( xmR_t *r ) {
	return (short)xmR_u16( r );
}

static ID_INLINE unsigned int xmR_u32( xmR_t *r ) {
	unsigned int v;

	if ( r->pos + 4 > r->size ) {
		r->pos = r->size;
		return 0;
	}
	v = (unsigned int)( r->buf[r->pos]
		| ( r->buf[r->pos + 1] << 8 )
		| ( r->buf[r->pos + 2] << 16 )
		| ( (unsigned int)r->buf[r->pos + 3] << 24 ) );
	r->pos += 4;
	return v;
}

static ID_INLINE float xmR_float( xmR_t *r ) {
	union { unsigned int i; float f; } u;

	u.i = xmR_u32( r );
	return u.f;
}

static ID_INLINE void xmR_vec3( xmR_t *r, vec3_t out ) {
	out[0] = xmR_float( r );
	out[1] = xmR_float( r );
	out[2] = xmR_float( r );
}

static ID_INLINE void xmR_skip( xmR_t *r, int n ) {
	r->pos += n;
	if ( r->pos > r->size ) {
		r->pos = r->size;
	}
}

// a null-terminated string; returns the characters kept
static ID_INLINE int xmR_str( xmR_t *r, char *buf, int maxlen ) {
	int		i = 0;
	byte	c;

	while ( ( c = xmR_u8( r ) ) != 0 ) {
		if ( i < maxlen - 1 ) {
			buf[i++] = (char)c;
		}
	}
	buf[i] = '\0';
	return i;
}

// three int16 / 32768 as x y z, w from the unit length: [w, x, y, z]
static ID_INLINE void xmR_quat( xmR_t *r, vec4_t q ) {
	float x, y, z, ww;

	x = xmR_s16( r ) / 32768.0f;
	y = xmR_s16( r ) / 32768.0f;
	z = xmR_s16( r ) / 32768.0f;
	ww = 1.0f - x * x - y * y - z * z;
	q[0] = ( ww > 0.0f ) ? (float)sqrt( (double)ww ) : 0.0f;
	q[1] = x;
	q[2] = y;
	q[3] = z;
}

// The skeleton of an xmodelparts file, in its bind pose.  boxes may be NULL.
// Returns the number of bones, or -1 if it is not one.
int XModel_ReadParts( const byte *buf, int len, xmBone_t *bones, xmBoneBox_t *boxes,
                      int maxBones );

// A vehicle's parts file saves tag_turret as it was modelled, which need not be
// straight ahead.  Turns it, and what it carries, to a turret angle of zero.
void XModel_RestTurret( xmBone_t *bones, int numBones );

// The start of an xmodel file: its bounds and the names of its LODs.  Leaves the
// reader after them.  False if it is not one or names no LOD.
qboolean XModel_ReadLods( xmR_t *r, char names[XMODEL_MAX_LODS][MAX_QPATH], int *numLods,
                          vec3_t mins, vec3_t maxs );

#endif
