// Lights the vertexes of CoD models: the map side of renderercommon/tr_modellight.c.
// Static props are lit once, when the map loads; entities each frame.
#include "tr_local.h"
#include "../renderercommon/tr_dlight.h"

#define CONTENTS_LIGHT_TRACE	( CONTENTS_SOLID | 0x2000 )	// the mask stock traces with

static void R_ModelLightTrace( mlTrace_t *result, const vec3_t start, const vec3_t end ) {
	vec3_t	zero = { 0, 0, 0 };
	trace_t	trace;

	ri.CM_BoxTrace( &trace, start, end, zero, zero, 0, CONTENTS_LIGHT_TRACE, qfalse );
	result->startsolid = trace.startsolid;
	result->fraction = trace.fraction;
	result->sky = ( trace.surfaceFlags & SURF_SKY ) != 0;
}

// the last point sampled, so that the parts of one character share a sample
static vec3_t		lastPoint;
static mlSample_t	lastSample;
static qboolean		lastValid;

void R_SetModelLightWorld( mlWorld_t *light ) {
	light->trace = R_ModelLightTrace;
	lastValid = qfalse;
}

static void R_VertexColor( int i, const vec3_t rgb ) {
	ML_VertexColor( rgb, tr.identityLight, tess.color[i] );
}

static void R_WhiteVertex( int i ) {
	const vec3_t white = { 1, 1, 1 };

	R_VertexColor( i, white );
}

// menus draw models with no world to light them; the view weapon's pass says otherwise
static mlWorld_t *R_ModelLightWorld( int renderfx ) {
	if ( !r_modelLighting->integer || r_fullbright->integer || !tr.world
			|| ( ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) && !( renderfx & RF_MAP_LIGHT ) ) ) {
		return NULL;
	}
	return tr.world->modelLight;
}

// muzzle flashes, explosions and other lights of the moment
static void R_AddDlights( vec3_t rgb, const vec3_t point, const vec3_t normal ) {
	int	i;

	// ray tracing takes the stock lighting's place
	if ( R_RT_Active() ) {
		return;
	}
	for ( i = 0; i < backEnd.refdef.num_dlights; i++ ) {
		const dlight_t *dl = &backEnd.refdef.dlights[i];

		R_DlightVertex( rgb, point, normal, dl->origin, dl->color, dl->radius );
	}
}

// colour the vertexes of the current entity's model that were just put in tess
void R_LightEntityVertexes( int firstVert, int numVerts ) {
	const refEntity_t	*e = &backEnd.currentEntity->e;
	mlWorld_t			*world = R_ModelLightWorld( e->renderfx );
	const float			*point;
	int					i, j;

	if ( !world ) {
		for ( i = 0; i < numVerts; i++ ) {
			R_WhiteVertex( firstVert + i );
		}
		return;
	}

	point = ( e->renderfx & RF_LIGHTING_ORIGIN ) ? e->lightingOrigin : e->origin;
	if ( !lastValid || !VectorCompare( point, lastPoint ) ) {
		ML_Sample( world, point, &lastSample );
		VectorCopy( point, lastPoint );
		lastValid = qtrue;
	}

	for ( i = 0; i < numVerts; i++ ) {
		const float	*v = tess.xyz[firstVert + i];
		vec3_t		xyz, local, normal, rgb;

		R_VaoUnpackNormal( local, tess.normal[firstVert + i] );
		for ( j = 0; j < 3; j++ ) {
			xyz[j] = e->origin[j] + e->axis[0][j] * v[0] + e->axis[1][j] * v[1]
				+ e->axis[2][j] * v[2];
			normal[j] = e->axis[0][j] * local[0] + e->axis[1][j] * local[1]
				+ e->axis[2][j] * local[2];
		}
		VectorNormalize( normal );
		ML_Shade( &lastSample, xyz, normal, rgb );
		R_AddDlights( rgb, xyz, normal );
		R_VertexColor( firstVert + i, rgb );
	}
}

// the colours of a static prop, whose vertexes never move
void R_LightStaticModel( srfStaticModel_t *srf, const vec3_t center ) {
	const mdvSurface_t	*mesh = srf->mesh;
	mlSample_t			sample;
	int					i, j;

	// tr.world is not set until the whole map has loaded
	if ( !s_worldData.modelLight ) {
		return;
	}
	ML_Sample( s_worldData.modelLight, center, &sample );
	srf->colors = ri.Hunk_Alloc( mesh->numVerts * sizeof( *srf->colors ), h_low );

	for ( i = 0; i < mesh->numVerts; i++ ) {
		const mdvVertex_t	*v = &mesh->verts[i];
		vec3_t				xyz, local, normal, rgb;

		R_VaoUnpackNormal( local, (int16_t *)v->normal );
		for ( j = 0; j < 3; j++ ) {
			xyz[j] = srf->origin[j] + srf->axis[0][j] * v->xyz[0]
				+ srf->axis[1][j] * v->xyz[1] + srf->axis[2][j] * v->xyz[2];
			normal[j] = srf->axis[0][j] * local[0] + srf->axis[1][j] * local[1]
				+ srf->axis[2][j] * local[2];
		}
		VectorNormalize( normal );
		ML_Shade( &sample, xyz, normal, rgb );
		for ( j = 0; j < 3; j++ ) {
			srf->colors[i][j] = (byte)( rgb[j] * 255 + 0.5f );
		}
		srf->colors[i][3] = 255;
	}
}

void R_ColorStaticModel( const srfStaticModel_t *srf, int firstVert ) {
	qboolean	lit = srf->colors && R_ModelLightWorld( 0 );
	int			i, j;

	for ( i = 0; i < srf->mesh->numVerts; i++ ) {
		if ( !lit ) {
			R_WhiteVertex( firstVert + i );
			continue;
		}
		{
			vec3_t rgb, xyz, normal;

			for ( j = 0; j < 3; j++ ) {
				rgb[j] = srf->colors[i][j] / 255.0f;
			}
			if ( backEnd.refdef.num_dlights ) {
				// RB_SurfaceStaticModel has placed the vertex already
				VectorCopy( tess.xyz[firstVert + i], xyz );
				R_VaoUnpackNormal( normal, tess.normal[firstVert + i] );
				R_AddDlights( rgb, xyz, normal );
			}
			R_VertexColor( firstVert + i, rgb );
		}
	}
}
