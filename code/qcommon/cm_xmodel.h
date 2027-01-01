// Collision of CoD models: the triangles an xmodel file carries for it
#ifndef CM_XMODEL_H
#define CM_XMODEL_H

#include "q_shared.h"

typedef struct {
	vec3_t v[3];
	int    contents;
	int    surfaceFlags;
} xmTri_t;

typedef struct {
	int     numTris;
	xmTri_t *tris;
	vec3_t  mins, maxs;		// of the triangles, in model space
} xmColl_t;

// The triangles of a model file that collide. Returns their number, filling at
// most maxTris of them; tris may be NULL to count.
int XModelColl_Parse( const byte *buf, int len, xmTri_t *tris, int maxTris );

// Shorten tr (tr->fraction 1 for a fresh trace) where a box moving from start to
// end meets the model. tr->endpos is left to the caller.
void XModelColl_Trace( trace_t *tr, const xmColl_t *model, const vec3_t origin, const vec3_t angles,
	const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int contentmask );

void XModelColl_Bounds( const xmColl_t *model, const vec3_t origin, const vec3_t angles,
	vec3_t absmin, vec3_t absmax );

// The engine's registry of models, by name. Returns 0 if a model has no file or
// nothing that collides.
int  CM_RegisterXModel( const char *name );
void CM_XModelTrace( trace_t *tr, int handle, const vec3_t origin, const vec3_t angles,
	const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int contentmask );
qboolean CM_XModelBounds( int handle, const vec3_t origin, const vec3_t angles, vec3_t absmin, vec3_t absmax );
void CM_ClearXModels( void );

#endif
