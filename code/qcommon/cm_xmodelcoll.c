// The collision triangles of CoD's xmodel files, and box traces against them.
// No engine calls: see tests/test_xmodelcoll.c.
#include "cm_xmodel.h"

#define XMODEL_VERSION		14
#define CLIP_EPSILON		0.125f		// as SURFACE_CLIP_EPSILON in cm_local.h

typedef struct {
	const byte *buf;
	int         pos, len;
	qboolean    bad;
} reader_t;

static const byte *Read( reader_t *r, int n ) {
	static const byte zero[48] = { 0 };

	if ( r->bad || n > r->len - r->pos ) {
		r->bad = qtrue;
		return zero;
	}
	r->pos += n;
	return r->buf + r->pos - n;
}

static int ReadInt( reader_t *r ) {
	int v;

	memcpy( &v, Read( r, 4 ), 4 );
	return LittleLong( v );
}

static void ReadFloats( reader_t *r, float *out, int n ) {
	int i;

	for ( i = 0; i < n; i++ ) {
		floatint_t v;

		v.i = ReadInt( r );
		out[i] = v.f;
	}
}

/*
A triangle is stored as its plane and two texture-like axes: a point p of the
plane is v0 + s*(v1-v0) + t*(v2-v0) with s = S.p - S[3] and t = T.p - T[3].
*/
static qboolean Corner( const float *f, float s, float t, vec3_t out ) {
	const float *n = f, *a = f + 4, *b = f + 8;
	const float rhs[3] = { f[3], a[3] + s, b[3] + t };
	vec3_t      ab, bn, na;
	float       det;
	int         i;

	CrossProduct( a, b, ab );
	CrossProduct( b, n, bn );
	CrossProduct( n, a, na );
	det = DotProduct( n, ab );
	if ( det == 0 ) {
		return qfalse;
	}
	for ( i = 0; i < 3; i++ ) {
		out[i] = ( rhs[0] * ab[i] + rhs[1] * bn[i] + rhs[2] * na[i] ) / det;
	}
	return qtrue;
}

int XModelColl_Parse( const byte *buf, int len, xmTri_t *tris, int maxTris ) {
	reader_t r = { buf, 0, len, qfalse };
	int      i, j, numSurfs, count = 0;
	short    version;

	memcpy( &version, Read( &r, 2 ), 2 );
	if ( LittleShort( version ) != XMODEL_VERSION ) {
		return 0;
	}
	Read( &r, 24 );				// bounds
	for ( i = 0; i < 3; i++ ) {		// levels of detail: distance and name
		Read( &r, 4 );
		while ( *Read( &r, 1 ) ) {
		}
	}
	Read( &r, 4 );				// the one used for collision
	numSurfs = ReadInt( &r );

	for ( i = 0; i < numSurfs && !r.bad; i++ ) {
		int      numTris = ReadInt( &r );
		int      start = r.pos, contents, surfaceFlags;
		reader_t t;

		if ( numTris < 0 || numTris > ( len - r.pos ) / 48 ) {
			return 0;
		}
		Read( &r, numTris * 48 );
		Read( &r, 24 + 4 );		// bounds and bone
		contents = ReadInt( &r ) & 0xDFFFFFFB;
		surfaceFlags = ReadInt( &r );
		if ( r.bad || !contents ) {
			continue;
		}

		t = r;
		t.pos = start;
		for ( j = 0; j < numTris; j++ ) {
			float  f[12];
			vec3_t v[3];

			ReadFloats( &t, f, 12 );
			if ( !Corner( f, 0, 0, v[0] ) || !Corner( f, 1, 0, v[1] ) || !Corner( f, 0, 1, v[2] ) ) {
				continue;
			}
			if ( tris && count < maxTris ) {
				memcpy( tris[count].v, v, sizeof( v ) );
				tris[count].contents = contents;
				tris[count].surfaceFlags = surfaceFlags;
			}
			count++;
		}
	}
	return r.bad ? 0 : count;
}

static void ToWorld( const vec3_t in, const vec3_t origin, vec3_t axis[3], vec3_t out ) {
	int i;

	for ( i = 0; i < 3; i++ ) {
		out[i] = origin[i] + in[0] * axis[0][i] + in[1] * axis[1][i] + in[2] * axis[2][i];
	}
}

typedef struct {
	float    enter, leave;		// how far along the move
	qboolean startsOut, endsOut;
	vec3_t   normal;
	float    dist;
} clip_t;

// One plane of the solid that a triangle grown by the box makes; false: the move misses it
static qboolean ClipPlane( clip_t *c, const vec3_t normal, const vec3_t v[3], const vec3_t half,
	const vec3_t start, const vec3_t end ) {
	vec3_t n;
	float  dist, d1, d2, f;
	int    i;

	if ( VectorNormalize2( normal, n ) < 0.0001f ) {
		return qtrue;		// an edge along that axis: no plane
	}
	dist = DotProduct( n, v[0] );
	for ( i = 1; i < 3; i++ ) {
		dist = MAX( dist, DotProduct( n, v[i] ) );
	}
	dist += fabs( n[0] ) * half[0] + fabs( n[1] ) * half[1] + fabs( n[2] ) * half[2];

	d1 = DotProduct( n, start ) - dist;
	d2 = DotProduct( n, end ) - dist;
	if ( d2 > 0 ) {
		c->endsOut = qtrue;
	}
	if ( d1 > 0 ) {
		c->startsOut = qtrue;
		if ( d2 >= CLIP_EPSILON || d2 >= d1 ) {
			return qfalse;
		}
	} else if ( d2 <= 0 ) {
		return qtrue;
	}
	if ( d1 > d2 ) {
		f = MAX( ( d1 - CLIP_EPSILON ) / ( d1 - d2 ), 0 );
		if ( f > c->enter ) {
			c->enter = f;
			c->dist = dist;
			VectorCopy( n, c->normal );
		}
	} else {
		f = MIN( ( d1 + CLIP_EPSILON ) / ( d1 - d2 ), 1 );
		c->leave = MIN( c->leave, f );
	}
	return qtrue;
}

static qboolean ClipBoth( clip_t *c, const vec3_t normal, const vec3_t v[3], const vec3_t half,
	const vec3_t start, const vec3_t end ) {
	vec3_t back;

	VectorNegate( normal, back );
	return ClipPlane( c, normal, v, half, start, end ) && ClipPlane( c, back, v, half, start, end );
}

// The triangle grown by the box is bounded by the triangle's face, the box's
// faces and the planes along one edge of each.
static qboolean ClipTriangle( clip_t *c, const vec3_t v[3], const vec3_t half,
	const vec3_t start, const vec3_t end ) {
	static const vec3_t axes[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	vec3_t              edge[3], n;
	int                 i, j;

	VectorSubtract( v[1], v[0], edge[0] );
	VectorSubtract( v[2], v[1], edge[1] );
	VectorSubtract( v[0], v[2], edge[2] );

	CrossProduct( edge[0], edge[1], n );
	if ( !ClipBoth( c, n, v, half, start, end ) ) {
		return qfalse;
	}
	for ( i = 0; i < 3; i++ ) {
		if ( !ClipBoth( c, axes[i], v, half, start, end ) ) {
			return qfalse;
		}
		for ( j = 0; j < 3; j++ ) {
			CrossProduct( edge[j], axes[i], n );
			if ( !ClipBoth( c, n, v, half, start, end ) ) {
				return qfalse;
			}
		}
	}
	return qtrue;
}

void XModelColl_Trace( trace_t *tr, const xmColl_t *model, const vec3_t origin, const vec3_t angles,
	const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int contentmask ) {
	vec3_t axis[3], half, s, e, lo, hi;
	int    i, j, k;

	// the box about its middle, and the room the move takes
	for ( i = 0; i < 3; i++ ) {
		float mid = ( mins[i] + maxs[i] ) * 0.5f;

		half[i] = maxs[i] - mid;
		s[i] = start[i] + mid;
		e[i] = end[i] + mid;
		lo[i] = MIN( s[i], e[i] ) - half[i] - 1;
		hi[i] = MAX( s[i], e[i] ) + half[i] + 1;
	}
	AnglesToAxis( angles, axis );

	for ( k = 0; k < model->numTris; k++ ) {
		const xmTri_t *tri = &model->tris[k];
		vec3_t        v[3];
		clip_t        c;

		if ( !( tri->contents & contentmask ) ) {
			continue;
		}
		for ( j = 0; j < 3; j++ ) {
			ToWorld( tri->v[j], origin, axis, v[j] );
		}
		for ( i = 0; i < 3; i++ ) {
			if ( MIN( v[0][i], MIN( v[1][i], v[2][i] ) ) > hi[i] ||
				MAX( v[0][i], MAX( v[1][i], v[2][i] ) ) < lo[i] ) {
				break;
			}
		}
		if ( i < 3 ) {
			continue;
		}

		memset( &c, 0, sizeof( c ) );
		c.enter = -1;
		c.leave = 1;
		if ( !ClipTriangle( &c, (const vec3_t *)v, half, s, e ) ) {
			continue;
		}

		if ( !c.startsOut ) {
			tr->startsolid = qtrue;
			if ( !c.endsOut ) {
				tr->allsolid = qtrue;
				tr->fraction = 0;
				tr->contents = tri->contents;
			}
			continue;
		}
		if ( c.enter < c.leave && c.enter > -1 && c.enter < tr->fraction ) {
			tr->fraction = c.enter;
			VectorCopy( c.normal, tr->plane.normal );
			tr->plane.dist = c.dist;
			tr->plane.type = PlaneTypeForNormal( tr->plane.normal );
			SetPlaneSignbits( &tr->plane );
			tr->contents = tri->contents;
			tr->surfaceFlags = tri->surfaceFlags;
		}
	}
}

void XModelColl_Bounds( const xmColl_t *model, const vec3_t origin, const vec3_t angles,
	vec3_t absmin, vec3_t absmax ) {
	vec3_t axis[3], corner, world;
	int    i, j;

	AnglesToAxis( angles, axis );
	ClearBounds( absmin, absmax );
	for ( i = 0; i < 8; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			corner[j] = ( i & ( 1 << j ) ) ? model->maxs[j] : model->mins[j];
		}
		ToWorld( corner, origin, axis, world );
		AddPointToBounds( world, absmin, absmax );
	}
}
