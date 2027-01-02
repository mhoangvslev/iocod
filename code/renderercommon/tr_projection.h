// The depth rows of a projection matrix.  Include q_shared.h first.
#ifndef TR_PROJECTION_H
#define TR_PROJECTION_H

static ID_INLINE void R_ProjectionDepth( float *projection, float zNear, float zFar ) {
	float depth = zFar - zNear;

	projection[2] = 0;
	projection[6] = 0;
	projection[10] = -( zFar + zNear ) / depth;
	projection[14] = -2 * zFar * zNear / depth;
}

#endif
