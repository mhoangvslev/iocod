// CoD terrain is a soup of triangles: a grenade's or a bullet's point trace
// must not slip through a hairline crack between two of them
#include <stdlib.h>
#include "cm_local.h"
#include "cm_patch.h"
#include "test.h"

clipMap_t	cm;
cvar_t		*cm_playerCurveClip;

void CM_TraceThroughPatchCollide( traceWork_t *tw, const struct patchCollide_s *pc );

// what cm_patch.c calls and the terrain test has no use for
void QDECL Com_DPrintf( const char *fmt, ... ) { (void)fmt; }
#ifdef HUNK_DEBUG
void *Hunk_AllocDebug( int size, ha_pref preference, char *label, char *file, int line ) {
	(void)preference; (void)label; (void)file; (void)line;
	return calloc( 1, size );
}
#else
void *Hunk_Alloc( int size, ha_pref preference ) { (void)preference; return calloc( 1, size ); }
#endif
#ifdef ZONE_DEBUG
void *Z_MallocDebug( int size, char *label, char *file, int line ) {
	(void)label; (void)file; (void)line;
	return calloc( 1, size );
}
#else
void *Z_Malloc( int size ) { return calloc( 1, size ); }
#endif
void Z_Free( void *ptr ) { free( ptr ); }
cvar_t *Cvar_Get( const char *name, const char *value, int flags ) {
	static cvar_t off;
	(void)name; (void)value; (void)flags;
	return &off;
}
qboolean CM_BoundsIntersect( const vec3_t mins, const vec3_t maxs, const vec3_t mins2,
		const vec3_t maxs2 ) {
	(void)mins; (void)maxs; (void)mins2; (void)maxs2;
	return qtrue;
}
void BotDrawDebugPolygons( void (*draw)( int color, int numPoints, float *points ), int value ) {
	(void)draw; (void)value;
}

static float Drop( const struct patchCollide_s *pc, float x, float y ) {
	traceWork_t tw;

	memset( &tw, 0, sizeof( tw ) );
	VectorSet( tw.start, x, y, 100 );
	VectorSet( tw.end, x, y, -100 );
	tw.isPoint = qtrue;
	tw.trace.fraction = 1;
	CM_TraceThroughPatchCollide( &tw, pc );
	return tw.trace.fraction;
}

int main( void ) {
	// two triangles of a 100 unit floor, 0.05 apart along their shared edge
	static const vec3_t		verts[6] = {
		{ 0, 0, 0 }, { 100, 0, 0 }, { 0, 100, 0 },
		{ 100.05f, 0, 0 }, { 100.05f, 100, 0 }, { 0.05f, 100, 0 }
	};
	static const uint16_t	indices[6] = { 0, 2, 1, 3, 5, 4 };
	static cvar_t			clip;
	struct patchCollide_s	*pc;

	clip.integer = 1;
	cm_playerCurveClip = &clip;
	pc = CM_GenerateTerrainCollide( 6, verts, 6, indices );

	CHECK( Drop( pc, 30, 30 ) < 1 );
	CHECK( Drop( pc, 70, 70 ) < 1 );
	CHECK( Drop( pc, 50.02f, 50 ) < 1 );		// in the crack
	CHECK( Drop( pc, -1, 50 ) == 1 );		// off the floor
	CHECK( Drop( pc, 50, -1 ) == 1 );
	return TEST_RESULT();
}
