// The models that collide, by name: script entities are solid by their model's
// triangles, in the server's traces and in the client's prediction.
#include "cm_local.h"
#include "cm_xmodel.h"

#define MAX_COLL_XMODELS	256

typedef struct {
	char     name[MAX_QPATH];
	xmColl_t coll;			// numTris 0: tried, nothing collides
} xmEntry_t;

static xmEntry_t xmodels[MAX_COLL_XMODELS];
static int       numXModels;

int CM_RegisterXModel( const char *name ) {
	xmEntry_t *m;
	void      *buf;
	int       i, j, len, count;

	if ( !name || !name[0] ) {
		return 0;
	}
	for ( i = 0; i < numXModels; i++ ) {
		if ( !Q_stricmp( name, xmodels[i].name ) ) {
			return xmodels[i].coll.numTris ? i + 1 : 0;
		}
	}
	if ( numXModels == MAX_COLL_XMODELS ) {
		Com_Printf( S_COLOR_YELLOW "WARNING: too many models with collision, %s is not solid\n", name );
		return 0;
	}
	m = &xmodels[numXModels++];
	Com_Memset( m, 0, sizeof( *m ) );
	Q_strncpyz( m->name, name, sizeof( m->name ) );

	len = FS_ReadFile( name, &buf );
	if ( len <= 0 || !buf ) {
		return 0;
	}
	count = XModelColl_Parse( buf, len, NULL, 0 );
	if ( count ) {
		m->coll.tris = Z_Malloc( count * sizeof( xmTri_t ) );
		m->coll.numTris = XModelColl_Parse( buf, len, m->coll.tris, count );
		ClearBounds( m->coll.mins, m->coll.maxs );
		for ( i = 0; i < m->coll.numTris; i++ ) {
			for ( j = 0; j < 3; j++ ) {
				AddPointToBounds( m->coll.tris[i].v[j], m->coll.mins, m->coll.maxs );
			}
		}
	}
	FS_FreeFile( buf );
	return m->coll.numTris ? numXModels : 0;
}

static const xmColl_t *XModel( int handle ) {
	return handle > 0 && handle <= numXModels && xmodels[handle - 1].coll.numTris
		? &xmodels[handle - 1].coll : NULL;
}

void CM_XModelTrace( trace_t *tr, int handle, const vec3_t origin, const vec3_t angles,
	const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int contentmask ) {
	const xmColl_t *model = XModel( handle );
	int            i;

	Com_Memset( tr, 0, sizeof( *tr ) );
	tr->fraction = 1;
	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}
	if ( model ) {
		XModelColl_Trace( tr, model, origin, angles, start, mins, maxs, end, contentmask );
	}
	for ( i = 0; i < 3; i++ ) {
		tr->endpos[i] = start[i] + tr->fraction * ( end[i] - start[i] );
	}
}

qboolean CM_XModelBounds( int handle, const vec3_t origin, const vec3_t angles, vec3_t absmin, vec3_t absmax ) {
	const xmColl_t *model = XModel( handle );

	if ( !model ) {
		return qfalse;
	}
	XModelColl_Bounds( model, origin, angles, absmin, absmax );
	return qtrue;
}

void CM_ClearXModels( void ) {
	int i;

	for ( i = 0; i < numXModels; i++ ) {
		if ( xmodels[i].coll.tris ) {
			Z_Free( xmodels[i].coll.tris );
		}
	}
	numXModels = 0;
}
