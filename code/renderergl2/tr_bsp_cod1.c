/*
===========================================================================
tr_bsp_cod1.c -- CoD1 IBSP version 59 BSP loader for the GL2 renderer.

Adapted from the legacy renderer to use GL2 types:
  - srfBspSurface_t / srfVert_t instead of srfTriangles_t / drawVert_t
  - marksurfaces stored as int* indices (not msurface_t** pointers)
  - bmodel_t uses int firstSurface/numSurfaces indices
  - Extra per-surface arrays required by GL2
===========================================================================
*/

#include "tr_local.h"

/* Access globals defined in tr_bsp.c */
extern world_t   s_worldData;
extern byte     *fileBase;

/* Functions in tr_bsp.c made non-static for our use */
void R_ColorShiftLightingBytes( byte in[4], byte out[4] );
void R_SetParent( mnode_t *node, mnode_t *parent );
void R_LoadEntities( lump_t *l );
#define MAX_SPAWN_VARS 64
qboolean R_ParseSpawnVars( char *spawnVarChars, int maxSpawnVarChars, int *numSpawnVars, char *spawnVars[MAX_SPAWN_VARS][2] );

/* -------------------------------------------------------------------------
   Helpers
   ------------------------------------------------------------------------- */

static lump_t R_GetCod1Lump( const byte *base, int idx ) {
	const cod1_dheader_t *hdr = (const cod1_dheader_t *)base;
	lump_t out;
	out.filelen = LittleLong( hdr->lumps[idx].filelen );
	out.fileofs = LittleLong( hdr->lumps[idx].fileofs );
	return out;
}

/* -------------------------------------------------------------------------
   Shaders / materials (identical to legacy version)
   ------------------------------------------------------------------------- */
static void R_LoadShadersCod1( const byte *base ) {
	lump_t l = R_GetCod1Lump( base, COD1_LUMP_MATERIALS );
	dshader_t *in;
	int        i, count;

	in    = (dshader_t *)( base + l.fileofs );
	count = l.filelen / sizeof( dshader_t );

	if ( count < 1 )
		ri.Error( ERR_DROP, "R_LoadShadersCod1: map with no shaders" );

	s_worldData.shaders    = ri.Hunk_Alloc( count * sizeof( *s_worldData.shaders ), h_low );
	s_worldData.numShaders = count;

	Com_Memcpy( s_worldData.shaders, in, count * sizeof( *s_worldData.shaders ) );
	for ( i = 0; i < count; i++ ) {
		s_worldData.shaders[i].surfaceFlags = LittleLong( s_worldData.shaders[i].surfaceFlags );
		s_worldData.shaders[i].contentFlags = LittleLong( s_worldData.shaders[i].contentFlags );
	}
}

/* -------------------------------------------------------------------------
   Lightmaps — CoD1 stores 512x512 RGB lightmaps (786432 bytes each).
   Unlike Q3's 128x128, multiple triangle soups share a single 512x512 tile.
   ------------------------------------------------------------------------- */
#define COD1_LIGHTMAP_SIZE 512
#define COD1_LIGHTMAP_BYTES (COD1_LIGHTMAP_SIZE * COD1_LIGHTMAP_SIZE * 3)

static void R_LoadLightmapsCod1( const byte *base ) {
	lump_t      l = R_GetCod1Lump( base, COD1_LUMP_LIGHTMAPS );
	byte       *buf, *buf_p;
	int         len, i, j;
	static byte image[COD1_LIGHTMAP_SIZE * COD1_LIGHTMAP_SIZE * 4];
	byte        tmp[4];

	len = l.filelen;
	if ( !len )
		return;
	buf = (byte *)base + l.fileofs;

	R_IssuePendingRenderCommands();

	tr.numLightmaps = len / COD1_LIGHTMAP_BYTES;
	ri.Printf( PRINT_ALL, "...loading %d CoD1 lightmaps (%dx%d)\n",
		tr.numLightmaps, COD1_LIGHTMAP_SIZE, COD1_LIGHTMAP_SIZE );

	if ( r_vertexLight->integer || glConfig.hardwareType == GLHW_PERMEDIA2 )
		return;

	tr.lightmaps = ri.Hunk_Alloc( tr.numLightmaps * sizeof( image_t * ), h_low );
	for ( i = 0; i < tr.numLightmaps; i++ ) {
		buf_p = buf + i * COD1_LIGHTMAP_BYTES;
		for ( j = 0; j < COD1_LIGHTMAP_SIZE * COD1_LIGHTMAP_SIZE; j++ ) {
			tmp[0] = buf_p[j*3+0];
			tmp[1] = buf_p[j*3+1];
			tmp[2] = buf_p[j*3+2];
			tmp[3] = 255;
			R_ColorShiftLightingBytes( tmp, &image[j*4] );
		}
		tr.lightmaps[i] = R_CreateImage( va( "*lightmap%d", i ), image,
			COD1_LIGHTMAP_SIZE, COD1_LIGHTMAP_SIZE, IMGTYPE_COLORALPHA,
			IMGFLAG_NOLIGHTSCALE | IMGFLAG_NO_COMPRESSION | IMGFLAG_CLAMPTOEDGE, 0 );
	}
}

/* -------------------------------------------------------------------------
   Planes (identical to legacy version)
   ------------------------------------------------------------------------- */
static void R_LoadPlanesCod1( const byte *base ) {
	lump_t    l = R_GetCod1Lump( base, COD1_LUMP_PLANES );
	dplane_t *in;
	cplane_t *out;
	int        i, j, count;
	int        bits;

	in    = (dplane_t *)( base + l.fileofs );
	count = l.filelen / sizeof( dplane_t );

	out = ri.Hunk_Alloc( count * sizeof( *out ), h_low );
	s_worldData.planes    = out;
	s_worldData.numplanes = count;

	for ( i = 0; i < count; i++, in++, out++ ) {
		bits = 0;
		for ( j = 0; j < 3; j++ ) {
			out->normal[j] = LittleFloat( in->normal[j] );
			if ( out->normal[j] < 0 )
				bits |= 1 << j;
		}
		out->dist     = LittleFloat( in->dist );
		out->type     = PlaneTypeForNormal( out->normal );
		out->signbits = bits;
	}
}

/* -------------------------------------------------------------------------
   Geometry – GL2 version using srfBspSurface_t / srfVert_t / glIndex_t
   ------------------------------------------------------------------------- */
static void R_LoadCod1Surfaces( const byte *base ) {
	const cod1_trianglesoup_t *ts_in;
	const cod1_vertex_t       *verts_base;
	const unsigned short      *tris_base;
	int  num_ts, i, j;
	lump_t ts_l, vt_l, tr_l;

	ts_l = R_GetCod1Lump( base, COD1_LUMP_TRIANGLESOUPS );
	vt_l = R_GetCod1Lump( base, COD1_LUMP_VERTICES );
	tr_l = R_GetCod1Lump( base, COD1_LUMP_TRIANGLES );

	if ( ts_l.filelen % sizeof( cod1_trianglesoup_t ) )
		ri.Error( ERR_DROP, "R_LoadCod1Surfaces: bad TriangleSoup lump size" );

	num_ts     = ts_l.filelen / sizeof( cod1_trianglesoup_t );
	ts_in      = (const cod1_trianglesoup_t *)( base + ts_l.fileofs );
	verts_base = (const cod1_vertex_t *)( base + vt_l.fileofs );
	tris_base  = (const unsigned short *)( base + tr_l.fileofs );

	s_worldData.surfaces    = ri.Hunk_Alloc( num_ts * sizeof( msurface_t ), h_low );
	s_worldData.numsurfaces = num_ts;

	/* GL2 requires these per-surface arrays */
	s_worldData.surfacesViewCount  = ri.Hunk_Alloc( num_ts * sizeof( *s_worldData.surfacesViewCount  ), h_low );
	s_worldData.surfacesDlightBits = ri.Hunk_Alloc( num_ts * sizeof( *s_worldData.surfacesDlightBits ), h_low );
	s_worldData.surfacesPshadowBits= ri.Hunk_Alloc( num_ts * sizeof( *s_worldData.surfacesPshadowBits), h_low );

	ri.Printf( PRINT_ALL, "...loading %d CoD1 triangle soups\n", num_ts );

	for ( i = 0; i < num_ts; i++ ) {
		msurface_t            *surf = &s_worldData.surfaces[i];
		srfBspSurface_t       *cv;
		const cod1_trianglesoup_t *ts = &ts_in[i];
		int   mat_idx   = LittleShort( ts->materialIdx );
		int   lm_idx    = (int)(unsigned short)LittleShort( ts->lightmapIndex );
		int   verts_off = LittleLong ( ts->vertsOffset );
		int   verts_len = LittleShort( ts->vertsLength );
		int   tris_off  = LittleLong ( ts->trisOffset  );
		int   tris_len  = LittleShort( ts->trisLength  );

		/* Apply vertex light / fullbright overrides (mirrors ShaderForShaderNum logic) */
		if ( r_vertexLight->integer || glConfig.hardwareType == GLHW_PERMEDIA2 ) {
			lm_idx = LIGHTMAP_BY_VERTEX;
		} else if ( r_fullbright->integer ) {
			lm_idx = LIGHTMAP_WHITEIMAGE;
		}
		/* 0xFFFF means no lightmap; R_FindShader will fall back gracefully if >= tr.numLightmaps */

		/* Assign shader */
		surf->cubemapIndex = 0;
		if ( mat_idx >= 0 && mat_idx < s_worldData.numShaders ) {
			dshader_t *dsh = &s_worldData.shaders[mat_idx];
			surf->shader = R_FindShader( dsh->shader, lm_idx, qtrue );
		} else {
			surf->shader = tr.defaultShader;
		}
		if ( r_singleShader->integer && !surf->shader->isSky )
			surf->shader = tr.defaultShader;

		/* Keep legacy CoD1 winding workaround for opaque world geometry only.
		 * Do not force two-sided on see-through/blended materials or fences will
		 * render both faces and look doubled. */
		if ( surf->shader &&
		     surf->shader->cullType == CT_FRONT_SIDED &&
		     surf->shader->sort <= SS_OPAQUE ) {
			((shader_t *)surf->shader)->cullType = CT_TWO_SIDED;
		}

		surf->fogIndex = 0;

		/* Allocate srfBspSurface_t + vertices + indices */
		cv = ri.Hunk_Alloc( sizeof( srfBspSurface_t ), h_low );
		cv->surfaceType = SF_TRIANGLES;
		cv->numVerts    = verts_len;
		cv->verts       = ri.Hunk_Alloc( verts_len * sizeof( srfVert_t ), h_low );
		cv->numIndexes  = tris_len;
		cv->indexes     = ri.Hunk_Alloc( tris_len * sizeof( glIndex_t ), h_low );

		surf->data = (surfaceType_t *)cv;

		/* Cull info */
		surf->cullinfo.type = CULLINFO_BOX;
		ClearBounds( surf->cullinfo.bounds[0], surf->cullinfo.bounds[1] );

		/* Copy vertices */
		for ( j = 0; j < verts_len; j++ ) {
			const cod1_vertex_t *src = &verts_base[verts_off + j];
			srfVert_t           *dst = &cv->verts[j];
			byte rbytes[4], shifted[4];
			vec3_t n;
			vec4_t c;

			dst->xyz[0] = LittleFloat( src->position[0] );
			dst->xyz[1] = LittleFloat( src->position[1] );
			dst->xyz[2] = LittleFloat( src->position[2] );
			AddPointToBounds( dst->xyz, surf->cullinfo.bounds[0], surf->cullinfo.bounds[1] );

			dst->st[0]      = LittleFloat( src->uv[0] );
			dst->st[1]      = LittleFloat( src->uv[1] );
			dst->lightmap[0]= LittleFloat( src->lightmapUV[0] );
			dst->lightmap[1]= LittleFloat( src->lightmapUV[1] );

			n[0] = LittleFloat( src->normal[0] );
			n[1] = LittleFloat( src->normal[1] );
			n[2] = LittleFloat( src->normal[2] );
			R_VaoPackNormal( dst->normal, n );

			/* tangent: zero for now, R_CalcTangentVectors will fill it */
			dst->tangent[0] = dst->tangent[1] = dst->tangent[2] = dst->tangent[3] = 0;

			rbytes[0] = src->color[0];
			rbytes[1] = src->color[1];
			rbytes[2] = src->color[2];
			rbytes[3] = src->color[3];
			R_ColorShiftLightingBytes( rbytes, shifted );
			c[0] = shifted[0] / 255.0f;
			c[1] = shifted[1] / 255.0f;
			c[2] = shifted[2] / 255.0f;
			c[3] = shifted[3] / 255.0f;
			R_VaoPackColor( dst->color, c );
		}

		/* Copy indices (u16 → glIndex_t) */
		for ( j = 0; j < tris_len; j++ ) {
			cv->indexes[j] = (glIndex_t)LittleShort( tris_base[tris_off + j] );
		}

		/* Calculate tangent vectors per triangle */
		{
			glIndex_t *tri;
			for ( j = 0, tri = cv->indexes; j < tris_len; j += 3, tri += 3 ) {
				srfVert_t *dv[3];
				dv[0] = &cv->verts[tri[0]];
				dv[1] = &cv->verts[tri[1]];
				dv[2] = &cv->verts[tri[2]];
				R_CalcTangentVectors( dv );
			}
		}
	}
}

/* -------------------------------------------------------------------------
   Marksurfaces – GL2 stores int indices (not msurface_t* pointers)
   ------------------------------------------------------------------------- */
static void R_LoadCod1Marksurfaces( const byte *base ) {
	int        *out;
	int         i, count;

	/* CoD1 leaves have cell indices, invalid in Q3.
	   Fix: generate a flat list 0..numsurfaces-1 and make all leaves visible. */
	count = s_worldData.numsurfaces;
	out = ri.Hunk_Alloc( count * sizeof( *out ), h_low );

	s_worldData.marksurfaces    = out;
	s_worldData.cod1             = qtrue;
	s_worldData.nummarksurfaces = count;

	for ( i = 0; i < count; i++ ) {
		out[i] = i;
	}
}

/* -------------------------------------------------------------------------
   BSP nodes + leafs – GL2 mnode_t uses int firstmarksurface/nummarksurfaces
   ------------------------------------------------------------------------- */
static void R_LoadCod1NodesAndLeafs( const byte *base ) {
	lump_t       node_l = R_GetCod1Lump( base, COD1_LUMP_BSPNODES );
	lump_t       leaf_l = R_GetCod1Lump( base, COD1_LUMP_BSPLEAFS );
	const dnode_t      *node_in;
	const cod1_dleaf_t *leaf_in;
	mnode_t      *out;
	int           num_nodes, num_leafs, i, j, p;

	if ( node_l.filelen % sizeof( dnode_t ) )
		ri.Error( ERR_DROP, "R_LoadCod1NodesAndLeafs: bad node lump" );
	if ( leaf_l.filelen % sizeof( cod1_dleaf_t ) )
		ri.Error( ERR_DROP, "R_LoadCod1NodesAndLeafs: bad leaf lump" );

	num_nodes = node_l.filelen / sizeof( dnode_t );
	num_leafs = leaf_l.filelen / sizeof( cod1_dleaf_t );

	out = ri.Hunk_Alloc( ( num_nodes + num_leafs ) * sizeof( *out ), h_low );
	s_worldData.nodes            = out;
	s_worldData.numnodes         = num_nodes + num_leafs;
	s_worldData.numDecisionNodes = num_nodes;

	node_in = (const dnode_t *)( base + node_l.fileofs );

	/* Load nodes */
	for ( i = 0; i < num_nodes; i++, node_in++, out++ ) {
		for ( j = 0; j < 3; j++ ) {
			out->mins[j] = LittleLong( node_in->mins[j] );
			out->maxs[j] = LittleLong( node_in->maxs[j] );
		}
		p         = LittleLong( node_in->planeNum );
		out->plane = s_worldData.planes + p;
		out->contents = CONTENTS_NODE;

		for ( j = 0; j < 2; j++ ) {
			p = LittleLong( node_in->children[j] );
			if ( p >= 0 )
				out->children[j] = s_worldData.nodes + p;
			else
				out->children[j] = s_worldData.nodes + num_nodes + ( -1 - p );
		}
	}

	/* Load leafs */
	leaf_in = (const cod1_dleaf_t *)( base + leaf_l.fileofs );
	for ( i = 0; i < num_leafs; i++, leaf_in++, out++ ) {
		out->mins[0] = out->mins[1] = out->mins[2] = -MAX_WORLD_COORD;
		out->maxs[0] = out->maxs[1] = out->maxs[2] =  MAX_WORLD_COORD;

		out->cluster = LittleLong( leaf_in->cluster );
		out->area    = LittleLong( leaf_in->area );

		if ( out->cluster >= s_worldData.numClusters )
			s_worldData.numClusters = out->cluster + 1;

		/* GL2: make all surfaces visible from every leaf to avoid CoD1 index issues */
		out->firstmarksurface = 0;
		out->nummarksurfaces  = s_worldData.numsurfaces;
	}

	R_SetParent( s_worldData.nodes, NULL );
}

/* -------------------------------------------------------------------------
   Visibility stub (identical to legacy version)
   ------------------------------------------------------------------------- */
static void R_LoadVisibilityCod1( const byte *base ) {
	s_worldData.numClusters  = s_worldData.numClusters  ? s_worldData.numClusters  : 1;
	s_worldData.clusterBytes = ( s_worldData.numClusters + 7 ) & ~7;

	if ( tr.externalVisData ) {
		s_worldData.vis = tr.externalVisData;
	} else {
		byte *vis = ri.Hunk_Alloc( s_worldData.numClusters * s_worldData.clusterBytes, h_low );
		Com_Memset( vis, 0xff, s_worldData.numClusters * s_worldData.clusterBytes );
		s_worldData.vis = vis;
	}
}

/* -------------------------------------------------------------------------
   Entities (identical to legacy version)
   ------------------------------------------------------------------------- */
static void R_LoadEntitiesCod1( const byte *base ) {
	lump_t l = R_GetCod1Lump( base, COD1_LUMP_ENTITIES );
	fileBase = (byte *)base;
	R_LoadEntities( &l );
}

/* -------------------------------------------------------------------------
   Model lighting: the map's lamps, which of them each leaf may be lit by, what
   is visible from a grid of points, and the sun and sky in worldspawn
   ------------------------------------------------------------------------- */
static const byte *R_CopyCod1Lump( const byte *base, int idx, int size, int *count ) {
	lump_t	l = R_GetCod1Lump( base, idx );
	byte	*out;

	*count = l.filelen / size;
	out = ri.Hunk_Alloc( l.filelen + 1, h_low );
	Com_Memcpy( out, base + l.fileofs, l.filelen );
	return out;
}

static void R_LoadModelLightCod1( const byte *base ) {
	mlWorld_t	*light = ri.Hunk_Alloc( sizeof( *light ), h_low );
	mlKeys_t	keys;
	char		chars[4096];
	char		*vars[MAX_SPAWN_VARS][2];
	int			numVars, i;

	light->planes = R_CopyCod1Lump( base, COD1_LUMP_PLANES, 16, &light->numPlanes );
	light->nodes = R_CopyCod1Lump( base, COD1_LUMP_BSPNODES, 36, &light->numNodes );
	light->leafs = R_CopyCod1Lump( base, COD1_LUMP_BSPLEAFS, 36, &light->numLeafs );
	light->lightIndices = R_CopyCod1Lump( base, COD1_LUMP_LIGHTINDICES, 2, &light->numLightIndices );
	light->lights = R_CopyCod1Lump( base, COD1_LUMP_LIGHTS, ML_LIGHT_BYTES, &light->numLights );

	// a map without lights leaves its models fullbright
	if ( !light->numLights ) {
		return;
	}

	// corners the map does not hold are traced and added as they are needed
	light->cache = ri.Hunk_Alloc( ML_CACHE_BYTES, h_low );
	if ( R_GetCod1Lump( base, COD1_LUMP_LIGHTCACHE ).filelen == ML_CACHE_BYTES ) {
		Com_Memcpy( light->cache, base + R_GetCod1Lump( base, COD1_LUMP_LIGHTCACHE ).fileofs, ML_CACHE_BYTES );
	}

	ML_DefaultKeys( &keys );
	s_worldData.entityParsePoint = s_worldData.entityString;
	if ( R_ParseSpawnVars( chars, sizeof( chars ), &numVars, vars ) ) {
		for ( i = 0; i < numVars; i++ ) {
			ML_ParseKey( &keys, vars[i][0], vars[i][1] );
		}
	}
	s_worldData.entityParsePoint = s_worldData.entityString;
	ML_SetColors( light, &keys );

	R_SetModelLightWorld( light );
	s_worldData.modelLight = light;

	ri.Printf( PRINT_ALL, "...%d map lights for models\n", light->numLights );
}

/* -------------------------------------------------------------------------
   Static models

   misc_model props are only in the entity string. The server does not send
   them, so place them in the world here.
   ------------------------------------------------------------------------- */

/*
 * One pass over the entities. With out == NULL it only counts the surfaces.
 */
static int R_AddCod1StaticModels( msurface_t *out, int *numProps, int *numMissing ) {
	char	chars[4096];
	char	*vars[MAX_SPAWN_VARS][2];
	int		numVars, numSurfs = 0;

	*numProps = *numMissing = 0;
	s_worldData.entityParsePoint = s_worldData.entityString;

	while ( R_ParseSpawnVars( chars, sizeof( chars ), &numVars, vars ) ) {
		const char	*classname = "", *name = "", *targetname = "";
		vec3_t		origin = { 0 }, angles = { 0 }, scale = { 1, 1, 1 }, scaleVec = { 0 };
		vec3_t		axis[3];
		model_t		*model;
		mdvModel_t	*mdv;
		int			i, j;

		for ( i = 0; i < numVars; i++ ) {
			const char *key = vars[i][0], *value = vars[i][1];

			if ( !Q_stricmp( key, "classname" ) ) {
				classname = value;
			} else if ( !Q_stricmp( key, "model" ) ) {
				name = value;
			} else if ( !Q_stricmp( key, "targetname" ) ) {
				targetname = value;
			} else if ( !Q_stricmp( key, "origin" ) ) {
				sscanf( value, "%f %f %f", &origin[0], &origin[1], &origin[2] );
			} else if ( !Q_stricmp( key, "angles" ) ) {
				sscanf( value, "%f %f %f", &angles[PITCH], &angles[YAW], &angles[ROLL] );
			} else if ( !Q_stricmp( key, "angle" ) ) {
				angles[YAW] = atof( value );
			} else if ( !Q_stricmp( key, "modelscale" ) ) {
				VectorSet( scale, atof( value ), atof( value ), atof( value ) );
			} else if ( !Q_stricmp( key, "modelscale_vec" ) ) {
				sscanf( value, "%f %f %f", &scaleVec[0], &scaleVec[1], &scaleVec[2] );
			}
		}

		// the same rule as SP_static_model: named props are server entities
		if ( ( Q_stricmp( classname, "misc_model" ) && Q_stricmp( classname, "misc_gamemodel" ) )
			|| targetname[0] || !name[0] || R_IsShadowCasterModel( name ) ) {
			continue;
		}
		if ( scaleVec[0] && scaleVec[1] && scaleVec[2] ) {
			VectorCopy( scaleVec, scale );
		}

		model = R_GetModelByHandle( RE_RegisterModel( name ) );
		mdv = model->type == MOD_MESH ? model->mdv[0] : NULL;
		if ( !mdv ) {
			(*numMissing)++;
			continue;
		}
		(*numProps)++;

		AnglesToAxis( angles, axis );
		for ( i = 0; i < 3; i++ ) {
			VectorScale( axis[i], scale[i], axis[i] );
		}

		for ( i = 0; i < mdv->numSurfaces; i++, numSurfs++ ) {
			mdvSurface_t		*mesh = &mdv->surfaces[i];
			msurface_t			*surf;
			srfStaticModel_t	*prop;

			if ( !out ) {
				continue;
			}
			surf = &out[numSurfs];
			prop = ri.Hunk_Alloc( sizeof( *prop ), h_low );
			prop->surfaceType = SF_STATICMODEL;
			prop->mesh = mesh;
			VectorCopy( origin, prop->origin );
			AxisCopy( axis, prop->axis );

			surf->data = (surfaceType_t *)prop;
			surf->shader = tr.shaders[ mesh->shaderIndexes[0] ];
			surf->cullinfo.type = CULLINFO_BOX;
			ClearBounds( surf->cullinfo.bounds[0], surf->cullinfo.bounds[1] );
			for ( j = 0; j < mesh->numVerts; j++ ) {
				const float	*v = mesh->verts[j].xyz;
				vec3_t		point;

				VectorMA( origin, v[0], axis[0], point );
				VectorMA( point, v[1], axis[1], point );
				VectorMA( point, v[2], axis[2], point );
				AddPointToBounds( point, surf->cullinfo.bounds[0], surf->cullinfo.bounds[1] );
			}

			{
				vec3_t	center;

				VectorAdd( surf->cullinfo.bounds[0], surf->cullinfo.bounds[1], center );
				VectorScale( center, 0.5f, center );
				R_LightStaticModel( prop, center );
			}
		}
	}

	s_worldData.entityParsePoint = s_worldData.entityString;
	return numSurfs;
}

static void R_LoadCod1StaticModels( void ) {
	msurface_t	*surfaces;
	int			numProps, numMissing, count, total;

	count = R_AddCod1StaticModels( NULL, &numProps, &numMissing );
	if ( count ) {
		total = s_worldData.numsurfaces + count;

		// the new surfaces go after the BSP's, which keep their indices
		surfaces = ri.Hunk_Alloc( total * sizeof( *surfaces ), h_low );
		Com_Memcpy( surfaces, s_worldData.surfaces, s_worldData.numsurfaces * sizeof( *surfaces ) );
		R_AddCod1StaticModels( surfaces + s_worldData.numsurfaces, &numProps, &numMissing );

		s_worldData.surfaces            = surfaces;
		s_worldData.numsurfaces         = total;
		s_worldData.surfacesViewCount   = ri.Hunk_Alloc( total * sizeof( *s_worldData.surfacesViewCount ), h_low );
		s_worldData.surfacesDlightBits  = ri.Hunk_Alloc( total * sizeof( *s_worldData.surfacesDlightBits ), h_low );
		s_worldData.surfacesPshadowBits = ri.Hunk_Alloc( total * sizeof( *s_worldData.surfacesPshadowBits ), h_low );
	}

	ri.Printf( PRINT_ALL, "...placed %d static models (%d surfaces, %d models missing)\n",
		numProps, count, numMissing );
}

/* -------------------------------------------------------------------------
   Submodels – GL2 bmodel_t uses int firstSurface/numSurfaces indices
   ------------------------------------------------------------------------- */
static void R_LoadSubmodelsCod1( const byte *base ) {
	lump_t         l = R_GetCod1Lump( base, COD1_LUMP_MODELS );
	cod1_dmodel_t *in;
	bmodel_t      *out;
	int            i, j, count;

	if ( l.filelen == 0 ) {
		/* No models lump: create a single world model */
		s_worldData.numBModels = 1;
		s_worldData.bmodels = ri.Hunk_Alloc( sizeof( bmodel_t ), h_low );
		model_t *model = R_AllocModel();
		if ( model ) {
			model->type   = MOD_BRUSH;
			model->bmodel = s_worldData.bmodels;
			Com_sprintf( model->name, sizeof( model->name ), "*0" );
			for ( j = 0; j < 3; j++ ) {
				s_worldData.bmodels[0].bounds[0][j] = -MAX_WORLD_COORD;
				s_worldData.bmodels[0].bounds[1][j] =  MAX_WORLD_COORD;
			}
			s_worldData.bmodels[0].firstSurface = 0;
			s_worldData.bmodels[0].numSurfaces  = 0;
			s_worldData.numWorldSurfaces = 0;
		}
		return;
	}

	if ( l.filelen % sizeof( cod1_dmodel_t ) )
		ri.Error( ERR_DROP, "R_LoadSubmodelsCod1: funny lump size" );

	count = l.filelen / sizeof( cod1_dmodel_t );
	in    = (cod1_dmodel_t *)( base + l.fileofs );
	s_worldData.numBModels = count;
	out   = ri.Hunk_Alloc( count * sizeof( *out ), h_low );
	s_worldData.bmodels = out;

	for ( i = 0; i < count; i++, in++, out++ ) {
		model_t *model = R_AllocModel();
		if ( !model )
			ri.Error( ERR_DROP, "R_LoadSubmodelsCod1: R_AllocModel() failed" );
		model->type   = MOD_BRUSH;
		model->bmodel = out;
		Com_sprintf( model->name, sizeof( model->name ), "*%d", i );

		for ( j = 0; j < 3; j++ ) {
			out->bounds[0][j] = LittleFloat( in->mins[j] );
			out->bounds[1][j] = LittleFloat( in->maxs[j] );
		}

		int firstSurf = LittleLong( in->firstSurface );
		int numSurfs  = LittleLong( in->numSurfaces  );
		if ( firstSurf >= 0 && firstSurf + numSurfs <= s_worldData.numsurfaces ) {
			out->firstSurface = firstSurf;
			out->numSurfaces  = numSurfs;
		} else {
			out->firstSurface = 0;
			out->numSurfaces  = 0;
		}

		if ( i == 0 ) {
			/* GL2 uses numWorldSurfaces to limit VAO surface creation */
			s_worldData.numWorldSurfaces = out->numSurfaces;
		}
	}
}

/* -------------------------------------------------------------------------
   CoD1 Cell-based rendering structures

   CoD1 uses cells instead of BSP leaves for world geometry rendering.
   Each cell contains cullgroups (AABB-bounded groups of surfaces).
   ------------------------------------------------------------------------- */

/*
 * R_LoadCod1CullGroups - Load cullgroups (lump 9) with indices (lump 10)
 * GL2 uses surface indices (not pointers) for world geometry.
 */
static void R_LoadCod1CullGroups( const byte *base ) {
	const cod1_cullgroup_t *in;
	const int *indices; /* Cullgroup indices array (lump 10) */
	cod1CullGroup_t *out;
	int i, j, count, numIndices;
	lump_t cg_l, idx_l;

	cg_l = R_GetCod1Lump( base, COD1_LUMP_CULLGROUPS );
	idx_l = R_GetCod1Lump( base, COD1_LUMP_CULLGROUPINDICES );

	if ( cg_l.filelen % sizeof( cod1_cullgroup_t ) )
		ri.Error( ERR_DROP, "R_LoadCod1CullGroups: bad cullgroup lump size" );

	count = cg_l.filelen / sizeof( cod1_cullgroup_t );
	numIndices = idx_l.filelen / sizeof( int );
	in = (const cod1_cullgroup_t *)( base + cg_l.fileofs );
	indices = (const int *)( base + idx_l.fileofs );

	out = ri.Hunk_Alloc( count * sizeof( *out ), h_low );
	s_worldData.cod1CullGroups = out;
	s_worldData.numCod1CullGroups = count;

	ri.Printf( PRINT_ALL, "...loading %d CoD1 cullgroups with %d indices\n", count, numIndices );

	/* Count total surfaces referenced by cullgroups for debug */
	int totalSurfs = 0;
	int emptyCullGroups = 0;
	for ( i = 0; i < count; i++ ) {
		int numIdx = LittleLong( in[i].surfaceCount );
		totalSurfs += numIdx;
		if ( numIdx == 0 ) {
			emptyCullGroups++;
		}
	}
	ri.Printf( PRINT_ALL, "  total surfaces referenced: %d (vs %d trianglesoups loaded)\n",
		totalSurfs, s_worldData.numsurfaces );
	ri.Printf( PRINT_ALL, "  %d/%d cullgroups are empty!\n", emptyCullGroups, count );

	for ( i = 0; i < count; i++, in++, out++ ) {
		out->mins[0] = LittleFloat( in->mins[0] );
		out->mins[1] = LittleFloat( in->mins[1] );
		out->mins[2] = LittleFloat( in->mins[2] );
		out->maxs[0] = LittleFloat( in->maxs[0] );
		out->maxs[1] = LittleFloat( in->maxs[1] );
		out->maxs[2] = LittleFloat( in->maxs[2] );
		out->visframe = -1;

		int firstIdx = LittleLong( in->firstSurface );
		int numIdx = LittleLong( in->surfaceCount );

		/* Validate index range */
		if ( firstIdx < 0 || firstIdx + numIdx > numIndices ) {
			ri.Printf( PRINT_WARNING, "R_LoadCod1CullGroups: cullgroup %d has bad index range %d+%d (total indices: %d)\n",
				i, firstIdx, numIdx, numIndices );
			out->numSurfaces = 0;
			out->surfaceIndices = NULL;
		} else {
			out->numSurfaces = numIdx;
			/* Allocate array of surface indices (GL2 uses indices, not pointers) */
			out->surfaceIndices = ri.Hunk_Alloc( numIdx * sizeof( int ), h_low );
			int validCount = 0;
			for ( j = 0; j < numIdx; j++ ) {
				int triSoupIndex = LittleLong( indices[firstIdx + j] );
				if ( triSoupIndex >= 0 && triSoupIndex < s_worldData.numsurfaces ) {
					out->surfaceIndices[j] = triSoupIndex;
					validCount++;
				} else {
					ri.Printf( PRINT_WARNING, "R_LoadCod1CullGroups: cullgroup %d index %d points to invalid trianglesoup %d\n",
						i, j, triSoupIndex );
					out->surfaceIndices[j] = -1;
				}
			}
			if ( validCount == 0 && numIdx > 0 ) {
				ri.Printf( PRINT_WARNING, "R_LoadCod1CullGroups: cullgroup %d has %d indices but ALL are invalid!\n", i, numIdx );
			}
		}
	}
}

/*
 * R_LoadCod1Cells - Load cells (lump 17)
 */
static void R_LoadCod1Cells( const byte *base ) {
	const cod1_cell_t *in;
	cod1Cell_t *out;
	int i, count;
	lump_t l;

	l = R_GetCod1Lump( base, COD1_LUMP_CELLS );

	if ( l.filelen % sizeof( cod1_cell_t ) )
		ri.Error( ERR_DROP, "R_LoadCod1Cells: bad lump size" );

	count = l.filelen / sizeof( cod1_cell_t );
	in = (const cod1_cell_t *)( base + l.fileofs );

	out = ri.Hunk_Alloc( count * sizeof( *out ), h_low );
	s_worldData.cod1Cells = out;
	s_worldData.numCod1Cells = count;

	ri.Printf( PRINT_ALL, "...loading %d CoD1 cells\n", count );

	/* Count total cullgroups referenced by cells */
	int totalCellCullgroups = 0;
	int emptyCells = 0;
	for ( i = 0; i < count; i++ ) {
		int numCg = LittleLong( in[i].cullGroupCount );
		totalCellCullgroups += numCg;
		if ( numCg == 0 ) {
			emptyCells++;
		}
	}
	ri.Printf( PRINT_ALL, "  total cullgroups referenced by cells: %d (vs %d cullgroups loaded)\n",
		totalCellCullgroups, s_worldData.numCod1CullGroups );
	ri.Printf( PRINT_ALL, "  %d/%d cells have no cullgroups!\n", emptyCells, count );

	for ( i = 0; i < count; i++, in++, out++ ) {
		out->mins[0] = LittleFloat( in->mins[0] );
		out->mins[1] = LittleFloat( in->mins[1] );
		out->mins[2] = LittleFloat( in->mins[2] );
		out->maxs[0] = LittleFloat( in->maxs[0] );
		out->maxs[1] = LittleFloat( in->maxs[1] );
		out->maxs[2] = LittleFloat( in->maxs[2] );
		out->visframe = -1;

		int firstCg = LittleLong( in->firstCullGroup );
		int numCg = LittleLong( in->cullGroupCount );

		/* Validate cullgroup range */
		if ( firstCg < 0 || firstCg + numCg > s_worldData.numCod1CullGroups ) {
			ri.Printf( PRINT_WARNING, "R_LoadCod1Cells: cell %d has bad cullgroup range %d+%d\n",
				i, firstCg, numCg );
			out->numCullGroups = 0;
			out->cullgroups = NULL;
		} else {
			out->numCullGroups = numCg;
			out->cullgroups = &s_worldData.cod1CullGroups[firstCg];
		}
	}
}

/* =========================================================================
   R_LoadCod1WorldMap – main entry point called from RE_LoadWorldMap.
   ========================================================================= */
void R_LoadCod1WorldMap( const byte *base ) {
	ri.Printf( PRINT_ALL, "Loading CoD1 IBSP v59 map (GL2)...\n" );

	fileBase = (byte *)base;

	R_LoadShadersCod1    ( base );
	R_LoadLightmapsCod1  ( base );
	R_LoadPlanesCod1     ( base );

	s_worldData.fogs    = ri.Hunk_Alloc( sizeof( *s_worldData.fogs ), h_low );
	s_worldData.numfogs = 0;

	R_LoadCod1Surfaces   ( base );
	R_LoadCod1Marksurfaces( base );
	R_LoadCod1CullGroups ( base );
	R_LoadCod1Cells      ( base );
	R_LoadCod1NodesAndLeafs( base );
	R_LoadSubmodelsCod1  ( base );
	R_LoadVisibilityCod1 ( base );
	R_LoadEntitiesCod1   ( base );
	R_LoadModelLightCod1 ( base );
	R_LoadCod1StaticModels();

	ri.Printf( PRINT_ALL, "CoD1 map loaded: %d trianglesoups, %d cullgroups, %d cells\n",
		s_worldData.numsurfaces, s_worldData.numCod1CullGroups, s_worldData.numCod1Cells );
}
