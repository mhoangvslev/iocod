/*
Marks on a Call of Duty map: its surfaces are all triangle soups, and every leaf
of its tree lists every surface of the map.
*/
#include "test.h"
#include "../renderergl2/tr_local.h"

#define SURFACES	100		// more than one mark looks at

trGlobals_t	tr;
cvar_t		*r_marksOnTriangleMeshes;

static cvar_t				marksOnTriangleMeshes;
static world_t				world;
static mnode_t				leaf;
static msurface_t			surfaces[SURFACES];
static srfBspSurface_t		soups[SURFACES];
static srfVert_t			verts[SURFACES][3];
static glIndex_t			indexes[3] = { 0, 1, 2 };
static int					marksurfaces[SURFACES], viewCounts[SURFACES];
static shader_t				shader;

void R_VaoUnpackNormal( vec3_t v, int16_t *pvec4 ) {
	VectorSet( v, pvec4[0] / 32767.0f, pvec4[1] / 32767.0f, pvec4[2] / 32767.0f );
}

// a triangle of floor around x
static void Floor( int i, float x ) {
	static const float	corner[3][2] = { { -50, -50 }, { 50, -50 }, { 0, 50 } };
	int					j;

	ClearBounds( surfaces[i].cullinfo.bounds[0], surfaces[i].cullinfo.bounds[1] );
	for ( j = 0; j < 3; j++ ) {
		VectorSet( verts[i][j].xyz, x + corner[j][0], corner[j][1], 0 );
		verts[i][j].normal[2] = 32767;
		AddPointToBounds( verts[i][j].xyz, surfaces[i].cullinfo.bounds[0], surfaces[i].cullinfo.bounds[1] );
	}
	soups[i].surfaceType = SF_TRIANGLES;
	soups[i].numIndexes = 3;
	soups[i].indexes = indexes;
	soups[i].numVerts = 3;
	soups[i].verts = verts[i];
	surfaces[i].cullinfo.type = CULLINFO_BOX;
	surfaces[i].shader = &shader;
	surfaces[i].data = (surfaceType_t *)&soups[i];
	marksurfaces[i] = i;
}

int main( void ) {
	// wound as CG_ImpactMark winds them
	vec3_t			points[4] = { { -4, -4, 0 }, { -4, 4, 0 }, { 4, 4, 0 }, { 4, -4, 0 } };
	vec3_t			projection = { 0, 0, -20 };
	vec3_t			out[384];
	markFragment_t	fragments[128];
	int				i;

	for ( i = 0; i < SURFACES - 1; i++ ) {
		Floor( i, 1000.0f + i * 200.0f );
	}
	Floor( SURFACES - 1, 0 );		// the one that is hit, last in the list

	leaf.nummarksurfaces = SURFACES;
	world.nodes = &leaf;
	world.surfaces = surfaces;
	world.marksurfaces = marksurfaces;
	world.surfacesViewCount = viewCounts;
	world.cod1 = qtrue;
	tr.world = &world;
	r_marksOnTriangleMeshes = &marksOnTriangleMeshes;	// off, as it is by default

	CHECK( R_MarkFragments( 4, (const vec3_t *)points, projection, 384, out[0], 128, fragments ) == 1 );
	return TEST_RESULT();
}
