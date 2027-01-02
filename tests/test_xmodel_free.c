/* What the renderer keeps per xmodel in the zone must go when it shuts down, or
 * every map load adds to it until Z_Malloc fails. */
#include <stdlib.h>
#include "../code/renderergl2/tr_local.h"
#include "../code/renderergl2/tr_xmodel.h"
#include "test.h"

refimport_t ri;
static int live;

static void *T_Malloc( int size ) { live++; return calloc( 1, size ); }
static void T_Free( void *p ) { live--; free( p ); }
/* posing packs normals for the GPU; nothing here reads them */
void R_VaoPackNormal(int16_t *out, vec3_t v) {}

static void Load( qhandle_t model ) {
	xmBone_t bone;
	xmSkinData_t *data = ri.Malloc( sizeof( *data ) );

	memset( &bone, 0, sizeof( bone ) );
	bone.wRot[3] = 1.0f;
	data->numSurfaces = 2;
	data->surfs = ri.Malloc( sizeof( xmSkinSurf_t ) * 2 );
	data->surfs[0].verts = ri.Malloc( sizeof( xmSkinVert_t ) );
	data->surfs[1].verts = ri.Malloc( sizeof( xmSkinVert_t ) );
	R_StoreXModelBindPose( model, &bone, 1 );
	R_StoreXModelSkinData( model, data );
	/* posing a model keeps its current pose too */
	R_UpdateXModelPose( model, 0, 0 );
}

int main( void ) {
	ri.Malloc = T_Malloc;
	ri.Free = T_Free;

	Load( 1 );
	Load( 7 );
	CHECK( live > 0 );
	R_ShutdownXModels();
	CHECK( live == 0 );

	/* the next map's models reuse the handles */
	Load( 1 );
	R_ShutdownXModels();
	CHECK( live == 0 );

	/* a handle stored twice keeps only the newer data */
	Load( 3 );
	Load( 3 );
	R_ShutdownXModels();
	CHECK( live == 0 );
	return TEST_RESULT();
}
