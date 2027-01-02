/*
===========================================================================
tr_rt.c -- the ray-traced world (r_rayTracing 1).

The tracer in code/rtworld draws the map's static triangles with Vulkan ray queries. Its picture
and depth go into the GL view before everything else, in place of the same triangles, so that
models, effects, marks, sky and HUD are drawn over it as before. See docs/ray-tracing-spike.md.
===========================================================================
*/
#include <setjmp.h>

#include "tr_local.h"
#include "tr_dsa.h"
#include "../renderercommon/tr_projection.h"

#ifdef USE_RAYTRACING

#ifdef USE_INTERNAL_SDL_HEADERS
#	include "SDL.h"
#else
#	include <SDL.h>
#endif

#include "../rtworld/rt_core.h"
#include "../rtworld/rt_entities.h"
#include "../rtworld/rt_moving.h"
#include "../rtworld/rt_weather.h"

#define MAX_RT_LAMPS 256

static cvar_t *r_rayTracing, *r_rtHour, *r_rtSamples, *r_rtScale, *r_rtExposure, *r_rtDenoise;

static struct {
	qboolean loaded, failed;
	void *library;
	jmp_buf fail;
	rtMapSun_t sun;
	int width, height;
	unsigned char *colour;
	float *depth;
	GLuint textures[2], program, vao;
	GLint projection, tracedSky, weaponOnly, fog, fogColour;
	float sceneFog[4], sceneFogColour[3];		// for this picture, as generic_fp.glsl's
	float exposure;
	// the moving triangles, gathered each frame
	unsigned char *movingVerts;
	uint32_t *movingIndices[5], *movingTriangles[5], *allIndices, *allTriangles;
	uint32_t numMovingVerts, count[5];
	struct { const shader_t *shader; uint32_t material, group; } seen[RT_MAX_MATERIALS];
	// the average colour of the additive pictures of effects, for the light they give off
	struct { const image_t *image; float colour[2][3]; } glows[256];		// by alpha or not
	int numGlows;
	int numSeen;
	byte taken[MAX_DRAWSURFS];
	// the first person weapon, kept from the pass that draws it for the next trace of the world
	unsigned char *heldVerts;		// positions along the view: forward, left, up
	uint32_t *heldIndices, *heldTriangles, numHeldVerts, numHeldIndexes;
	qboolean weaponTraced;		// this frame's picture has it
	float tanX, tanY;			// of the world's view
	float heldFlashes[RT_MAX_FLASHES][8];		// of the weapon's pass, as heldVerts
	float (*heldNormals)[3];		// and its normals, along the view too
	int numHeldFlashes;
} rt;

void RT_Fail( const char *what ) {
	ri.Printf( PRINT_WARNING, "ray tracing: %s\n", what );
	longjmp( rt.fail, 1 );
}

void RT_Print( const char *text ) {
	ri.Printf( PRINT_ALL, "ray tracing: %s", text );
}

void R_RT_Register( void ) {
	r_rayTracing = ri.Cvar_Get( "r_rayTracing", "0", CVAR_ARCHIVE );
	r_rtHour = ri.Cvar_Get( "r_rtHour", "-1", CVAR_ARCHIVE );		// -1: the map's own sun
	r_rtSamples = ri.Cvar_Get( "r_rtSamples", "2", CVAR_ARCHIVE );
	r_rtDenoise = ri.Cvar_Get( "r_rtDenoise", "1", CVAR_ARCHIVE );
	r_rtScale = ri.Cvar_Get( "r_rtScale", "1", CVAR_ARCHIVE | CVAR_LATCH );
	// brightness of the traced world; 0.15 is about the game's own, 1 the viewer's
	r_rtExposure = ri.Cvar_Get( "r_rtExposure", "0.15", CVAR_ARCHIVE );
}

void R_RT_Unload( void ) {
	if ( rt.library ) {
		RT_Shutdown();
		SDL_UnloadObject( rt.library );
	}
	if ( rt.program ) {
		qglDeleteProgram( rt.program );
		qglDeleteTextures( 2, rt.textures );
		qglDeleteVertexArrays( 1, &rt.vao );
	}
	free( rt.movingVerts );
	free( rt.heldVerts );
	free( rt.heldIndices );
	free( rt.heldTriangles );
	free( rt.heldNormals );
	free( rt.allIndices );
	free( rt.allTriangles );
	for ( int i = 0; i < 5; i++ ) {
		free( rt.movingIndices[i] );
		free( rt.movingTriangles[i] );
	}
	free( rt.colour );
	free( rt.depth );
	Com_Memset( &rt, 0, sizeof( rt ) );
}

/* ------------------------------------------------------------------ the map */

// The stage that holds the surface's picture, or NULL
// GL calls made past tr_dsa's cache: it is emptied before and after
static void BindRaw( int unit, GLuint texture ) {
	qglActiveTexture( GL_TEXTURE0 + unit );
	qglBindTexture( GL_TEXTURE_2D, texture );
}

static void UnbindRaw( void ) {
	BindRaw( 1, 0 );
	BindRaw( 0, 0 );
	GL_BindNullTextures();
}

static const shaderStage_t *ColourStage( const shader_t *shader ) {
	int i;

	for ( i = 0; i < MAX_SHADER_STAGES; i++ ) {
		const shaderStage_t *stage = shader->stages[i];
		const image_t *image;

		if ( !stage || !stage->active )
			break;
		image = stage->bundle[TB_COLORMAP].image[0];
		if ( !stage->bundle[TB_COLORMAP].isLightmap && image && image != tr.whiteImage )
			return stage;
	}
	return NULL;
}

// Whether GL draws a surface at its picture's own brightness, as it does lamp shades
static qboolean Unlit( const shader_t *shader, const shaderStage_t *stage ) {
	int i;

	if ( !stage || shader->lightmapIndex >= 0 ||
			( stage->rgbGen != CGEN_IDENTITY && stage->rgbGen != CGEN_IDENTITY_LIGHTING ) )
		return qfalse;
	for ( i = 0; i < MAX_SHADER_STAGES && shader->stages[i] && shader->stages[i]->active; i++ )
		if ( shader->stages[i]->bundle[TB_COLORMAP].isLightmap || shader->stages[i]->bundle[TB_LIGHTMAP].isLightmap )
			return qfalse;
	return qtrue;
}

static uint32_t MaterialFlags( const shader_t *shader, const shaderStage_t *stage ) {
	const uint32_t atest = stage ? stage->stateBits & GLS_ATEST_BITS : 0;
	const uint32_t glow = Unlit( shader, stage ) ? 8 : 0;

	if ( atest == GLS_ATEST_LT_80 )
		return 2 | glow;	// the mask is inverted
	if ( atest )
		return 1 | glow;	// cut out
	// decals and terrain blends sort with the solid surfaces they lie on
	if ( stage && ( stage->stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) ==
			( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA ) )
		return 4 | glow;
	return ( shader->sort > SS_SEE_THROUGH ? 4 : 0 ) | glow;		// blended
}

static qboolean ReadImage( const image_t *image, rtTexture_t *texture ) {
	GLint width = 0, height = 0;
	unsigned char *pixels;

	GL_BindNullTextures();
	BindRaw( 0, image->texnum );
	qglGetTexLevelParameteriv( GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width );
	qglGetTexLevelParameteriv( GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height );
	if ( width < 1 || height < 1 ) {
		UnbindRaw();
		return qfalse;
	}
	pixels = malloc( (size_t)width * height * 4 );
	if ( !pixels ) {
		UnbindRaw();
		return qfalse;
	}
	qglGetTexImage( GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels );	// rows of RGBA need no padding
	UnbindRaw();
	texture->width = width;
	texture->height = height;
	texture->format = 0;
	texture->size = width * height * 4;
	texture->data = pixels;
	return qtrue;
}

// Whether a surface of the map is traced: its own triangles, and the props it places
static qboolean Traced( surfaceType_t type, const shader_t *shader ) {
	if ( shader->isSky || ( shader->surfaceFlags & SURF_NODRAW ) )
		return qfalse;
	return type == SF_TRIANGLES || ( type == SF_STATICMODEL && ColourStage( shader ) );
}

// world surfaces outside the world's own model are brush models, but props are wherever they are
static qboolean InScene( const world_t *world, int i ) {
	const msurface_t *surface = &world->surfaces[i];

	if ( !Traced( *surface->data, surface->shader ) )
		return qfalse;
	if ( *surface->data == SF_STATICMODEL || !world->numBModels || !world->bmodels[0].numSurfaces )
		return qtrue;
	return i >= world->bmodels[0].firstSurface &&
		i < world->bmodels[0].firstSurface + world->bmodels[0].numSurfaces;
}

static int SurfaceVerts( const msurface_t *surface ) {
	return *surface->data == SF_TRIANGLES ? ( (const srfBspSurface_t *)surface->data )->numVerts
		: ( (const srfStaticModel_t *)surface->data )->mesh->numVerts;
}

static int SurfaceIndexes( const msurface_t *surface ) {
	return *surface->data == SF_TRIANGLES ? ( (const srfBspSurface_t *)surface->data )->numIndexes
		: ( (const srfStaticModel_t *)surface->data )->mesh->numIndexes;
}

static uint32_t SurfaceIndex( const msurface_t *surface, int i ) {
	return *surface->data == SF_TRIANGLES ? ( (const srfBspSurface_t *)surface->data )->indexes[i]
		: ( (const srfStaticModel_t *)surface->data )->mesh->indexes[i];
}

static void SetNormal( unsigned char *vert, const vec3_t normal ) {
	const uint32_t packed[2] = { RT_HAS_NORMAL, RT_PackNormal( normal ) };

	Com_Memcpy( vert + 20, packed, 8 );
}

// Gathers the world's triangles, textures, sun and lamps and hands them to the tracer
static void LoadWorld( void ) {
	static const unsigned char grey[4] = { 128, 128, 128, 255 };
	const world_t *world = tr.world;
	const int count = world->numsurfaces;
	int i, j, pass, numVerts = 0, numIndexes = 0, numTriangles[2] = { 0, 0 };
	shader_t **shaders;
	const image_t **images;
	uint32_t *materials, numMaterials = 0, numTextures = 1;
	rtTexture_t *textures;
	unsigned char *verts, *vert;
	uint32_t *indices, *triangles, *materialOf, *vertexOf;
	float *lamps;
	rtScene_t scene;

	for ( i = 0; i < count; i++ ) {
		if ( InScene( world, i ) ) {
			numVerts += SurfaceVerts( &world->surfaces[i] );
			numIndexes += SurfaceIndexes( &world->surfaces[i] );
		}
	}
	if ( !numIndexes )
		RT_Fail( "the map has no triangles" );

	shaders = malloc( count * sizeof( *shaders ) );
	images = malloc( ( count + 2 ) * sizeof( *images ) );
	materials = malloc( count * 2 * sizeof( *materials ) );
	textures = malloc( ( count + 2 ) * sizeof( *textures ) );
	materialOf = malloc( count * sizeof( *materialOf ) );
	vertexOf = malloc( count * sizeof( *vertexOf ) );
	verts = malloc( (size_t)numVerts * 32 );
	indices = malloc( (size_t)numIndexes * 4 );
	triangles = malloc( (size_t)numIndexes / 3 * 8 );
	lamps = malloc( MAX_RT_LAMPS * RT_LAMP_FLOATS * sizeof( *lamps ) );
	if ( !shaders || !images || !materials || !textures || !materialOf || !vertexOf || !verts ||
			!indices || !triangles || !lamps )
		RT_Fail( "out of memory" );

	textures[0].width = textures[0].height = 1;
	textures[0].format = 0;
	textures[0].size = 4;
	textures[0].data = grey;
	images[0] = NULL;

	// the snow's picture is always textures[1], as rt_world.comp expects
	{
		const image_t *snow = R_FindImageFile( "textures/belgium/ground/snow@1024lightfill.dds",
			IMGTYPE_COLORALPHA, IMGFLAG_MIPMAP );
		static const unsigned char white[4] = { 235, 238, 242, 255 };

		textures[1] = textures[0];
		textures[1].data = white;
		images[1] = snow;
		if ( snow )
			ReadImage( snow, &textures[1] );
		numTextures = 2;
	}

	vert = verts;
	numVerts = 0;
	for ( i = 0; i < count; i++ ) {
		const msurface_t *surface = &world->surfaces[i];
		const shaderStage_t *stage;
		uint32_t texture = 0;

		if ( !InScene( world, i ) )
			continue;
		for ( j = 0; j < numMaterials; j++ )
			if ( shaders[j] == surface->shader )
				break;
		if ( j == numMaterials ) {
			stage = ColourStage( surface->shader );
			if ( stage ) {
				const image_t *image = stage->bundle[TB_COLORMAP].image[0];

				for ( texture = 1; texture < numTextures && images[texture] != image; texture++ ) {}
				if ( texture == numTextures ) {
					if ( ReadImage( image, &textures[texture] ) )
						images[numTextures++] = image;
					else
						texture = 0;
				}
			}
			shaders[j] = surface->shader;
			materials[j * 2] = texture;
			materials[j * 2 + 1] = MaterialFlags( surface->shader, stage );
			numMaterials++;
		}
		materialOf[i] = j;
		vertexOf[i] = numVerts;
		if ( *surface->data == SF_TRIANGLES ) {
			const srfBspSurface_t *s = (const srfBspSurface_t *)surface->data;

			for ( j = 0; j < s->numVerts; j++, vert += 32 ) {
				const srfVert_t *v = &s->verts[j];
				int k;

				Com_Memcpy( vert, v->xyz, 12 );
				Com_Memcpy( vert + 12, v->st, 8 );
				Com_Memcpy( vert + 20, v->lightmap, 8 );
				for ( k = 0; k < 4; k++ )
					vert[28 + k] = v->color[k] >> 8;
			}
		} else {
			const srfStaticModel_t *prop = (const srfStaticModel_t *)surface->data;

			for ( j = 0; j < prop->mesh->numVerts; j++, vert += 32 ) {
				const float *v = prop->mesh->verts[j].xyz;
				vec3_t point;

				VectorMA( prop->origin, v[0], prop->axis[0], point );
				VectorMA( point, v[1], prop->axis[1], point );
				VectorMA( point, v[2], prop->axis[2], point );
				Com_Memcpy( vert, point, 12 );
				Com_Memcpy( vert + 12, prop->mesh->st[j].st, 8 );
				Com_Memset( vert + 28, 255, 4 );
				{
					vec3_t own, normal;

					R_VaoUnpackNormal( own, prop->mesh->verts[j].normal );
					VectorScale( prop->axis[0], own[0], normal );
					VectorMA( normal, own[1], prop->axis[1], normal );
					VectorMA( normal, own[2], prop->axis[2], normal );
					VectorNormalize( normal );
					SetNormal( vert, normal );
				}
			}
		}
		numVerts += SurfaceVerts( surface );
	}

	// solid and cut-out triangles first, then the blended ones
	numIndexes = 0;
	for ( pass = 0; pass < 2; pass++ ) {
		for ( i = 0; i < count; i++ ) {
			const msurface_t *surface = &world->surfaces[i];

			if ( !InScene( world, i ) || ( ( materials[materialOf[i] * 2 + 1] & 4 ) != 0 ) != pass )
				continue;
			for ( j = 0; j + 2 < SurfaceIndexes( surface ); j += 3, numIndexes += 3 ) {
				indices[numIndexes] = vertexOf[i] + SurfaceIndex( surface, j );
				indices[numIndexes + 1] = vertexOf[i] + SurfaceIndex( surface, j + 1 );
				indices[numIndexes + 2] = vertexOf[i] + SurfaceIndex( surface, j + 2 );
				triangles[numIndexes / 3 * 2] = materialOf[i];
				triangles[numIndexes / 3 * 2 + 1] = 0;
				numTriangles[pass]++;
			}
		}
	}

	Com_Memset( &scene, 0, sizeof( scene ) );
	scene.numVerts = numVerts;
	scene.numOpaque = numTriangles[0];
	scene.numBlend = numTriangles[1];
	scene.numMaterials = numMaterials;
	scene.numTextures = numTextures;
	scene.numLamps = RT_ParseEntities( world->entityString ? world->entityString : "", &rt.sun,
		lamps, MAX_RT_LAMPS );
	scene.verts = verts;
	scene.indices = (const unsigned char *)indices;
	scene.triangles = (const unsigned char *)triangles;
	scene.materials = (const unsigned char *)materials;
	scene.lamps = (const unsigned char *)lamps;
	scene.textures = textures;
	scene.moving = 1;

	RT_Load( &scene, rt.width, rt.height );
	ri.Printf( PRINT_ALL, "ray tracing: %d triangles, %u textures, %u lamps at %dx%d\n",
		numTriangles[0] + numTriangles[1], numTextures, scene.numLamps, rt.width, rt.height );

	if ( textures[1].data[0] == 235 && textures[1].width == 1 )
		textures[1].data = NULL;		// the stand-in is not to be freed
	for ( i = 1; i < numTextures; i++ )
		free( (void *)textures[i].data );
	free( shaders );
	free( images );
	free( materials );
	free( textures );
	free( materialOf );
	free( vertexOf );
	free( verts );
	free( indices );
	free( triangles );
	free( lamps );
}

/* ------------------------------------------------------------------ what moves */

// The tracer's material for a model's shader, or -1 if GL is to go on drawing it
static int MovingMaterial( const shader_t *shader, uint32_t *group ) {
	const shaderStage_t *stage = ColourStage( shader );
	uint32_t flags, texture = 0;
	rtTexture_t pixels;
	int i;

	for ( i = 0; i < rt.numSeen; i++ ) {
		if ( rt.seen[i].shader == shader ) {
			*group = rt.seen[i].group;
			return rt.seen[i].material;
		}
	}
	if ( !stage || shader->isSky || ( shader->surfaceFlags & SURF_NODRAW ) || rt.numSeen == RT_MAX_MATERIALS )
		return -1;
	flags = MaterialFlags( shader, stage );
	// of what is see-through, only marks: blended over the surface they lie on, and lit with it
	if ( ( flags & 4 ) && ( !shader->polygonOffset || ( stage->stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) !=
			( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA ) ) )
		return -1;
	if ( ReadImage( stage->bundle[TB_COLORMAP].image[0], &pixels ) ) {
		texture = RT_AddTexture( &pixels );
		free( (void *)pixels.data );
	}
	rt.seen[rt.numSeen].shader = shader;
	rt.seen[rt.numSeen].group = ( flags & 4 ) ? 4 : ( flags & 3 ) ? 1 : 0;
	rt.seen[rt.numSeen].material = RT_AddMaterial( texture, flags );
	*group = rt.seen[rt.numSeen].group;
	return rt.seen[rt.numSeen++].material;
}

/*
Poses a model's surface into tess as GL would to draw it, and says where it is. Returns its
material, or -1 for what stays with GL: sprites, beams, see-through surfaces and the like.
*/
static int Pose( const drawSurf_t *drawSurf, const trRefEntity_t **entity, orientationr_t *orientation,
		uint32_t *group ) {
	const surfaceType_t type = *drawSurf->surface;
	int entityNum, fogNum, dlighted, pshadowed, material;
	shader_t *shader;

	if ( type != SF_MDV && type != SF_MDR && type != SF_IQM )
		return -1;
	R_DecomposeSort( drawSurf->sort, &entityNum, &shader, &fogNum, &dlighted, &pshadowed );
	if ( entityNum == REFENTITYNUM_WORLD )
		return -1;
	*entity = &backEnd.refdef.entities[entityNum];
	if ( ( *entity )->e.renderfx & RF_CROSSHAIR )
		return -1;
	material = MovingMaterial( shader, group );
	if ( material < 0 )
		return -1;

	backEnd.currentEntity = &backEnd.refdef.entities[entityNum];
	backEnd.refdef.floatTime -= (double)( *entity )->e.shaderTime;
	R_RotateForEntity( *entity, &backEnd.viewParms, orientation );
	backEnd.or = *orientation;
	RB_BeginSurface( shader, 0, 0 );
	{	// its own normals, whether or not GL's shader reads them
		const uint32_t attribs = tess.shader->vertexAttribs;

		tess.shader->vertexAttribs |= ATTR_NORMAL;
		rb_surfaceTable[type]( drawSurf->surface );
		tess.shader->vertexAttribs = attribs;
	}
	backEnd.refdef.floatTime += (double)( *entity )->e.shaderTime;
	return material;
}

static void Posed( const orientationr_t *orientation, int i, vec3_t point ) {
	const float *v = tess.xyz[i];

	VectorMA( orientation->origin, v[0], orientation->axis[0], point );
	VectorMA( point, v[1], orientation->axis[1], point );
	VectorMA( point, v[2], orientation->axis[2], point );
}

// of the posed surface's vertex
static void PosedNormal( const orientationr_t *orientation, int i, vec3_t normal ) {
	vec3_t own;

	R_VaoUnpackNormal( own, tess.normal[i] );
	VectorScale( orientation->axis[0], own[0], normal );
	VectorMA( normal, own[1], orientation->axis[1], normal );
	VectorMA( normal, own[2], orientation->axis[2], normal );
	VectorNormalize( normal );
}

static void Vertex( unsigned char *vert, const vec3_t point, const float *st ) {
	Com_Memcpy( vert, point, 12 );
	Com_Memcpy( vert + 12, st, 8 );
	Com_Memset( vert + 20, 0, 8 );
	Com_Memset( vert + 28, 255, 4 );
}

static void Posing_Done( void ) {
	tess.numIndexes = 0;
	tess.numVertexes = 0;
	backEnd.currentEntity = &tr.worldEntity;
	backEnd.or = backEnd.viewParms.world;
}

static void Composite( const float *projection, qboolean tracedSky, qboolean weaponOnly );

#define MAX_HELD_VERTS 65536
#define MAX_HELD_INDEXES ( 65536 * 3 )

// A light as the tracer takes it
static void Flash( float *out, const vec3_t origin, float radius, const vec3_t colour ) {
	VectorCopy( origin, out );
	out[3] = radius;
	VectorCopy( colour, out + 4 );
	out[7] = 0;
}

/*
The weapon is drawn in a pass of its own, with its own field of view and without the world. Its
triangles are kept as seen from the eye, stretched to the world's field of view, and traced with
the next picture of the world, so that the world lights and shadows them. Returns qtrue if this
frame's picture already has it.
*/
static qboolean HoldWeapon( drawSurf_t *drawSurfs, int numDrawSurfs ) {
	const viewParms_t *view = &backEnd.viewParms;
	const float stretchX = rt.tanX / tanf( DEG2RAD( view->fovX ) * 0.5f );
	const float stretchY = rt.tanY / tanf( DEG2RAD( view->fovY ) * 0.5f );
	qboolean any = qfalse;
	int i, j;

	Com_Memset( rt.taken, 0, sizeof( rt.taken ) );
	for ( i = 0; i < backEnd.refdef.num_dlights && rt.numHeldFlashes < RT_MAX_FLASHES; i++ ) {
		const dlight_t *light = &backEnd.refdef.dlights[i];
		vec3_t point, local;

		VectorSubtract( light->origin, view->or.origin, point );
		local[0] = DotProduct( point, view->or.axis[0] );
		local[1] = DotProduct( point, view->or.axis[1] ) * stretchX;
		local[2] = DotProduct( point, view->or.axis[2] ) * stretchY;
		Flash( rt.heldFlashes[rt.numHeldFlashes++], local, light->radius, light->color );
	}
	for ( i = 0; i < numDrawSurfs && i < MAX_DRAWSURFS; i++ ) {
		const trRefEntity_t *entity;
		orientationr_t orientation;
		uint32_t kind, base;
		int entityNum, fogNum, dlighted, pshadowed, material;
		shader_t *shader;

		R_DecomposeSort( drawSurfs[i].sort, &entityNum, &shader, &fogNum, &dlighted, &pshadowed );
		if ( entityNum == REFENTITYNUM_WORLD || !( backEnd.refdef.entities[entityNum].e.renderfx & RF_DEPTHHACK ) )
			continue;
		material = Pose( &drawSurfs[i], &entity, &orientation, &kind );
		if ( material < 0 || kind == 4 )
			continue;

		if ( rt.numHeldVerts + tess.numVertexes <= MAX_HELD_VERTS &&
				rt.numHeldIndexes + tess.numIndexes <= MAX_HELD_INDEXES ) {
			base = rt.numHeldVerts;
			for ( j = 0; j < tess.numVertexes; j++ ) {
				vec3_t point, local;

				Posed( &orientation, j, point );
				VectorSubtract( point, view->or.origin, point );
				local[0] = DotProduct( point, view->or.axis[0] );
				local[1] = DotProduct( point, view->or.axis[1] ) * stretchX;
				local[2] = DotProduct( point, view->or.axis[2] ) * stretchY;
				{	// stretched as the triangles are, a normal turns the other way
					vec3_t normal;

					PosedNormal( &orientation, j, normal );
					rt.heldNormals[rt.numHeldVerts][0] = DotProduct( normal, view->or.axis[0] );
					rt.heldNormals[rt.numHeldVerts][1] = DotProduct( normal, view->or.axis[1] ) / stretchX;
					rt.heldNormals[rt.numHeldVerts][2] = DotProduct( normal, view->or.axis[2] ) / stretchY;
					VectorNormalize( rt.heldNormals[rt.numHeldVerts] );
				}
				Vertex( rt.heldVerts + (size_t)rt.numHeldVerts++ * 32, local, tess.texCoords[j] );
			}
			for ( j = 0; j + 2 < tess.numIndexes; j += 3, rt.numHeldIndexes += 3 ) {
				rt.heldIndices[rt.numHeldIndexes] = base + tess.indexes[j];
				rt.heldIndices[rt.numHeldIndexes + 1] = base + tess.indexes[j + 1];
				rt.heldIndices[rt.numHeldIndexes + 2] = base + tess.indexes[j + 2];
				rt.heldTriangles[rt.numHeldIndexes / 3 * 2] = material;
				rt.heldTriangles[rt.numHeldIndexes / 3 * 2 + 1] = RT_KIND_WEAPON;
			}
			if ( rt.weaponTraced )
				rt.taken[i] = 1;
			any = qtrue;
		}
		Posing_Done();
	}
	if ( !any || !rt.weaponTraced )
		return qfalse;
	// what this pass draws after, the muzzle flash, must still go behind the gun
	{
		viewParms_t hacked = backEnd.viewParms;

		R_ProjectionDepth( hacked.projectionMatrix, r_znear_depthhack->value, hacked.zFar );
		Composite( hacked.projectionMatrix, qfalse, qtrue );
	}
	return qtrue;
}

// The average colour of a picture, each texel weighted by its alpha if that scales what it adds
static qboolean GlowColour( const image_t *image, qboolean byAlpha, vec3_t colour ) {
	int i, j, k;

	for ( i = 0; i < rt.numGlows; i++ )
		if ( rt.glows[i].image == image )
			break;
	if ( i == rt.numGlows ) {
		rtTexture_t pixels;
		float sum[2][3] = { { 0 } };

		if ( i == ARRAY_LEN( rt.glows ) || !ReadImage( image, &pixels ) )
			return qfalse;
		for ( j = 0; j < pixels.width * pixels.height; j++ ) {
			const byte *texel = (const byte *)pixels.data + j * 4;

			for ( k = 0; k < 3; k++ ) {
				sum[0][k] += texel[k] / 255.0f;
				sum[1][k] += texel[k] / 255.0f * ( texel[3] / 255.0f );
			}
		}
		for ( k = 0; k < 3; k++ ) {
			rt.glows[i].colour[0][k] = sum[0][k] / ( pixels.width * pixels.height );
			rt.glows[i].colour[1][k] = sum[1][k] / ( pixels.width * pixels.height );
		}
		free( (void *)pixels.data );
		rt.glows[i].image = image;
		rt.numGlows++;
	}
	VectorCopy( rt.glows[i].colour[byAlpha != 0], colour );
	return qtrue;
}

// An effect's polygon that adds light to the picture lights what is around it too
static void EffectLight( const srfPoly_t *poly, const shader_t *shader, float (*flashes)[8], int *numFlashes ) {
	const shaderStage_t *stage = ColourStage( shader );
	float points[8][3], light[8];
	vec3_t colour;
	float tint[4] = { 0 };
	int i, k, numPoints;
	qboolean byAlpha;

	if ( !stage || ( stage->stateBits & GLS_DSTBLEND_BITS ) != GLS_DSTBLEND_ONE || poly->numVerts < 3 )
		return;
	byAlpha = ( stage->stateBits & GLS_SRCBLEND_BITS ) == GLS_SRCBLEND_SRC_ALPHA;
	if ( !GlowColour( stage->bundle[TB_COLORMAP].image[0], byAlpha, colour ) )
		return;
	numPoints = MIN( poly->numVerts, 8 );
	for ( i = 0; i < numPoints; i++ )
		VectorCopy( poly->verts[i].xyz, points[i] );
	for ( i = 0; i < poly->numVerts; i++ )
		for ( k = 0; k < 4; k++ )
			tint[k] += poly->verts[i].modulate[k] / ( 255.0f * poly->numVerts );
	for ( k = 0; k < 3; k++ )
		colour[k] *= tint[k] * ( byAlpha ? tint[3] : 1.0f );
	if ( RT_GlowLight( (const float (*)[3])points, numPoints, colour, light ) )
		RT_AddLight( flashes, numFlashes, RT_MAX_FLASHES, light );
}

/*
Takes the models in the view out of GL's list and hands their triangles, posed as GL would have
drawn them, to the tracer, along with the weapon kept from the last frame.
*/
static void GatherMoving( drawSurf_t *drawSurfs, int numDrawSurfs ) {
	const viewParms_t *view = &backEnd.viewParms;
	uint32_t numIndexes[5] = { 0 }, numTris = 0;
	float flashes[RT_MAX_FLASHES][8];
	int numFlashes = 0;
	int i, j, group;

	Com_Memset( rt.taken, 0, sizeof( rt.taken ) );

	// the weapon, from the eye to where the eye now is
	for ( i = 0; i < (int)rt.numHeldVerts; i++ ) {
		unsigned char *vert = rt.movingVerts + (size_t)i * 32;
		vec3_t local, point;

		Com_Memcpy( vert, rt.heldVerts + (size_t)i * 32, 32 );
		Com_Memcpy( local, vert, 12 );
		VectorMA( view->or.origin, local[0], view->or.axis[0], point );
		VectorMA( point, local[1], view->or.axis[1], point );
		VectorMA( point, local[2], view->or.axis[2], point );
		Com_Memcpy( vert, point, 12 );
		VectorScale( view->or.axis[0], rt.heldNormals[i][0], point );
		VectorMA( point, rt.heldNormals[i][1], view->or.axis[1], point );
		VectorMA( point, rt.heldNormals[i][2], view->or.axis[2], point );
		SetNormal( vert, point );
	}
	Com_Memcpy( rt.movingIndices[2], rt.heldIndices, rt.numHeldIndexes * 4 );
	Com_Memcpy( rt.movingTriangles[2], rt.heldTriangles, rt.numHeldIndexes / 3 * 8 );
	rt.numMovingVerts = rt.numHeldVerts;
	numIndexes[2] = rt.numHeldIndexes;
	numTris = rt.numHeldIndexes / 3;
	rt.weaponTraced = rt.numHeldIndexes > 0;
	rt.numHeldVerts = rt.numHeldIndexes = 0;		// no weapon pass, no weapon

	// the weapon's lights, from the eye too, then the world's
	for ( i = 0; i < rt.numHeldFlashes; i++ ) {
		const float *local = rt.heldFlashes[i];
		vec3_t point;

		VectorMA( view->or.origin, local[0], view->or.axis[0], point );
		VectorMA( point, local[1], view->or.axis[1], point );
		VectorMA( point, local[2], view->or.axis[2], point );
		Flash( flashes[numFlashes++], point, local[3], local + 4 );
	}
	rt.numHeldFlashes = 0;
	for ( i = 0; i < backEnd.refdef.num_dlights && numFlashes < RT_MAX_FLASHES; i++ ) {
		const dlight_t *light = &backEnd.refdef.dlights[i];

		Flash( flashes[numFlashes++], light->origin, light->radius, light->color );
	}

	for ( i = 0; i < numDrawSurfs && i < MAX_DRAWSURFS; i++ ) {
		const trRefEntity_t *entity;
		orientationr_t orientation;
		uint32_t kind, base;
		int material;

		if ( *drawSurfs[i].surface == SF_POLY ) {
			const srfPoly_t *poly = (const srfPoly_t *)drawSurfs[i].surface;
			int entityNum, fogNum, dlighted, pshadowed;
			shader_t *shader;

			R_DecomposeSort( drawSurfs[i].sort, &entityNum, &shader, &fogNum, &dlighted, &pshadowed );
			material = MovingMaterial( shader, &kind );
			if ( material < 0 || kind != 4 ) {		// GL draws it
				EffectLight( poly, shader, flashes, &numFlashes );
				continue;
			}
			if ( rt.numMovingVerts + poly->numVerts > RT_MOVING_VERTS ||
					numTris + poly->numVerts - 2 > RT_MOVING_TRIS )
				continue;
			base = rt.numMovingVerts;
			for ( j = 0; j < poly->numVerts; j++ ) {
				unsigned char *vert = rt.movingVerts + (size_t)rt.numMovingVerts++ * 32;

				Vertex( vert, poly->verts[j].xyz, poly->verts[j].st );
				Com_Memcpy( vert + 28, poly->verts[j].modulate, 4 );
			}
			for ( j = 0; j + 2 < poly->numVerts; j++, numTris++ ) {
				uint32_t *out = rt.movingIndices[4] + numIndexes[4];
				uint32_t *tri = rt.movingTriangles[4] + numIndexes[4] / 3 * 2;

				out[0] = base;
				out[1] = base + j + 1;
				out[2] = base + j + 2;
				tri[0] = material;
				tri[1] = RT_KIND_MOVING;
				numIndexes[4] += 3;
			}
			rt.taken[i] = 1;
			continue;
		}
		material = Pose( &drawSurfs[i], &entity, &orientation, &kind );
		if ( material < 0 )
			continue;
		group = ( entity->e.renderfx & RF_THIRD_PERSON ) ? 3 : kind;

		if ( rt.numMovingVerts + tess.numVertexes <= RT_MOVING_VERTS &&
				numTris + tess.numIndexes / 3 <= RT_MOVING_TRIS ) {
			base = rt.numMovingVerts;
			for ( j = 0; j < tess.numVertexes; j++ ) {
				vec3_t point;

				vec3_t normal;

				Posed( &orientation, j, point );
				Vertex( rt.movingVerts + (size_t)rt.numMovingVerts * 32, point, tess.texCoords[j] );
				PosedNormal( &orientation, j, normal );
				SetNormal( rt.movingVerts + (size_t)rt.numMovingVerts++ * 32, normal );
			}
			for ( j = 0; j + 2 < tess.numIndexes; j += 3, numTris++ ) {
				uint32_t *out = rt.movingIndices[group] + numIndexes[group];
				uint32_t *tri = rt.movingTriangles[group] + numIndexes[group] / 3 * 2;

				out[0] = base + tess.indexes[j];
				out[1] = base + tess.indexes[j + 1];
				out[2] = base + tess.indexes[j + 2];
				tri[0] = material;
				tri[1] = RT_KIND_MOVING;
				numIndexes[group] += 3;
			}
			rt.taken[i] = 1;
		}
		Posing_Done();
	}

	RT_SetFlashes( flashes[0], numFlashes );

	for ( group = 0, numTris = 0; group < 5; group++ ) {
		rt.count[group] = numIndexes[group] / 3;
		Com_Memcpy( rt.allIndices + numTris * 3, rt.movingIndices[group], numIndexes[group] * 4 );
		Com_Memcpy( rt.allTriangles + numTris * 2, rt.movingTriangles[group], rt.count[group] * 8 );
		numTris += rt.count[group];
	}
	RT_SetMoving( rt.movingVerts, rt.numMovingVerts, rt.allIndices, rt.allTriangles, rt.count );
}

// Whether the traced picture already holds this one of the view's surfaces
qboolean RB_RT_Holds( const drawSurf_t *drawSurf, int i ) {
	int entityNum, fogNum, dlighted, pshadowed;
	shader_t *shader;

	if ( i < MAX_DRAWSURFS && rt.taken[i] )
		return qtrue;
	if ( *drawSurf->surface != SF_TRIANGLES && *drawSurf->surface != SF_STATICMODEL )
		return qfalse;
	R_DecomposeSort( drawSurf->sort, &entityNum, &shader, &fogNum, &dlighted, &pshadowed );
	return entityNum == REFENTITYNUM_WORLD && Traced( *drawSurf->surface, shader );
}

/* ------------------------------------------------------------------ GL side */

static GLuint Compile( GLenum type, const char *source ) {
	const GLuint shader = qglCreateShader( type );
	GLint ok = 0;

	qglShaderSource( shader, 1, (const GLchar **)&source, NULL );
	qglCompileShader( shader );
	qglGetShaderiv( shader, GL_COMPILE_STATUS, &ok );
	if ( !ok )
		RT_Fail( "the compositing shader does not compile (OpenGL 3.2 is needed)" );
	return shader;
}

static void CreateComposite( void ) {
	static const char *vertex =
		"#version 150\n"
		"out vec2 uv;\n"
		"void main() {\n"
		"	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
		"	uv = vec2(p.x, 1.0 - p.y);\n"		// the traced picture's first row is the top
		"	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
		"}\n";
	static const char *fragment =
		"#version 150\n"
		"uniform sampler2D colour, distance;\n"
		"uniform vec2 projection;\n"
		"uniform bool tracedSky, weaponOnly;\n"
		"uniform vec4 fog;\n"		// mode, near or density, far
		"uniform vec3 fogColour;\n"
		"in vec2 uv;\n"
		"out vec4 outColor;\n"
		"void main() {\n"
		"	float d = texture(distance, uv).r;\n"
		"	bool weapon = d < -1.5;\n"
		"	if (weapon) d = -2.0 - d;\n"
		"	if (weaponOnly && !weapon) discard;\n"
		"	if (d <= 0.0 && !tracedSky) discard;\n"		// sky: GL draws its own
		"	gl_FragDepth = d <= 0.0 ? 0.999999\n"
		"		: clamp((projection.y - projection.x * d) / d * 0.5 + 0.5, 0.0, 0.999999);\n"
		"	if (weaponOnly) gl_FragDepth *= 0.3;\n"		// the range GL draws the weapon in
		"	outColor = vec4(texture(colour, uv).rgb, 1.0);\n"
		// the map's fog, as GL lays it on what it draws: not on the weapon, and only
		// exponential fog on the sky
		"	if (fog.x > 0.5 && !weapon && (d > 0.0 || fog.x > 1.5)) {\n"
		"		float far = d > 0.0 ? d : 100000.0;\n"
		"		float f = fog.x < 1.5 ? clamp((far - fog.y) / (fog.z - fog.y), 0.0, 1.0)\n"
		"			: 1.0 - exp(-fog.y * far);\n"
		"		outColor.rgb = mix(outColor.rgb, fogColour, f);\n"
		"	}\n"
		"}\n";
	const GLuint vs = Compile( GL_VERTEX_SHADER, vertex ), fs = Compile( GL_FRAGMENT_SHADER, fragment );
	GLint ok = 0;
	int i;

	rt.program = qglCreateProgram();
	qglAttachShader( rt.program, vs );
	qglAttachShader( rt.program, fs );
	qglLinkProgram( rt.program );
	qglDeleteShader( vs );
	qglDeleteShader( fs );
	qglGetProgramiv( rt.program, GL_LINK_STATUS, &ok );
	if ( !ok )
		RT_Fail( "the compositing shader does not link" );
	rt.projection = qglGetUniformLocation( rt.program, "projection" );
	rt.tracedSky = qglGetUniformLocation( rt.program, "tracedSky" );
	rt.weaponOnly = qglGetUniformLocation( rt.program, "weaponOnly" );
	rt.fog = qglGetUniformLocation( rt.program, "fog" );
	rt.fogColour = qglGetUniformLocation( rt.program, "fogColour" );
	GL_BindNullProgram();
	qglUseProgram( rt.program );
	qglUniform1i( qglGetUniformLocation( rt.program, "colour" ), 0 );
	qglUniform1i( qglGetUniformLocation( rt.program, "distance" ), 1 );
	qglUseProgram( 0 );
	qglGenVertexArrays( 1, &rt.vao );

	qglGenTextures( 2, rt.textures );
	GL_BindNullTextures();
	for ( i = 0; i < 2; i++ ) {
		BindRaw( 0, rt.textures[i] );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, i ? GL_NEAREST : GL_LINEAR );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, i ? GL_NEAREST : GL_LINEAR );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		qglTexImage2D( GL_TEXTURE_2D, 0, i ? GL_R32F : GL_RGBA8, rt.width, rt.height, 0,
			i ? GL_RED : GL_RGBA, i ? GL_FLOAT : GL_UNSIGNED_BYTE, NULL );
	}
	UnbindRaw();
}

// The scripts' fog (see RB_SetSceneFog), dimmed as the sky is at another hour than the map's
static void SceneFog( const float *skyColour ) {
	rtLighting_t map;
	float fog[3], colour[3], light = 1.0f;
	int i;

	Com_Memset( rt.sceneFog, 0, sizeof( rt.sceneFog ) );
	if ( sscanf( r_sceneFog->string, "%f %f %f %f %f %f", &fog[0], &fog[1], &fog[2],
			&colour[0], &colour[1], &colour[2] ) != 6 )
		return;
	RT_Lighting( &rt.sun, RT_MapHour( &rt.sun ), &map );
	if ( DotProduct( map.skyColour, map.skyColour ) > 0 )
		light = Com_Clamp( 0.05f, 1.0f, VectorLength( skyColour ) / VectorLength( map.skyColour ) );
	for ( i = 0; i < 3; i++ ) {
		rt.sceneFog[i] = fog[i];
		rt.sceneFogColour[i] = colour[i] * light;
	}
}

qboolean R_RT_Active( void ) {
	return r_rayTracing && r_rayTracing->integer;
}

/*
The player's own body is handed to the renderer only for mirrors. With ray tracing it is listed in
the view too, for its shadow: GL must go on leaving it out.
*/
qboolean RB_RT_Hidden( const drawSurf_t *drawSurf ) {
	int entityNum, fogNum, dlighted, pshadowed;
	shader_t *shader;

	if ( !R_RT_Active() || backEnd.viewParms.isPortal || backEnd.viewParms.isMirror ||
			( backEnd.viewParms.flags & ( VPF_SHADOWMAP | VPF_DEPTHSHADOW ) ) )
		return qfalse;
	R_DecomposeSort( drawSurf->sort, &entityNum, &shader, &fogNum, &dlighted, &pshadowed );
	return entityNum != REFENTITYNUM_WORLD && shader != tr.shadowShader && shader != tr.projectionShadowShader &&
		( backEnd.refdef.entities[entityNum].e.renderfx & RF_THIRD_PERSON );
}

// Puts the traced picture's colour and depth into the view, or only the weapon's depth
static void Composite( const float *projection, qboolean tracedSky, qboolean weaponOnly ) {
	GL_BindNullTextures();
	BindRaw( 1, rt.textures[1] );
	BindRaw( 0, rt.textures[0] );
	GL_State( GLS_DEPTHMASK_TRUE );
	GL_Cull( CT_TWO_SIDED );
	qglDepthFunc( GL_ALWAYS );
	if ( weaponOnly )
		qglColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE );
	R_BindNullVao();
	qglBindVertexArray( rt.vao );
	GL_BindNullProgram();
	qglUseProgram( rt.program );
	qglUniform2f( rt.projection, projection[10], projection[14] );
	qglUniform1i( rt.tracedSky, tracedSky );
	qglUniform1i( rt.weaponOnly, weaponOnly );
	qglUniform4f( rt.fog, rt.sceneFog[0], rt.sceneFog[1], rt.sceneFog[2], 0 );
	qglUniform3f( rt.fogColour, rt.sceneFogColour[0], rt.sceneFogColour[1], rt.sceneFogColour[2] );
	qglDrawArrays( GL_TRIANGLES, 0, 3 );
	qglUseProgram( 0 );
	qglBindVertexArray( 0 );
	if ( weaponOnly )
		qglColorMask( !backEnd.colorMask[0], !backEnd.colorMask[1], !backEnd.colorMask[2], !backEnd.colorMask[3] );
	qglDepthFunc( GL_LEQUAL );
	UnbindRaw();
}

static void Start( void ) {
	PFN_vkGetInstanceProcAddr getProc;
	float scale = Com_Clamp( 0.25f, 1.0f, r_rtScale->value );

	rt.width = (int)( glConfig.vidWidth * scale );
	rt.height = (int)( glConfig.vidHeight * scale );
	rt.colour = malloc( (size_t)rt.width * rt.height * 4 );
	rt.depth = malloc( (size_t)rt.width * rt.height * sizeof( float ) );
	rt.exposure = 0.8f;
	if ( !rt.colour || !rt.depth )
		RT_Fail( "out of memory" );
	rt.movingVerts = malloc( (size_t)RT_MOVING_VERTS * 32 );
	rt.allIndices = malloc( (size_t)RT_MOVING_TRIS * 12 );
	rt.allTriangles = malloc( (size_t)RT_MOVING_TRIS * 8 );
	for ( int i = 0; i < 5; i++ ) {
		rt.movingIndices[i] = malloc( (size_t)RT_MOVING_TRIS * 12 );
		rt.movingTriangles[i] = malloc( (size_t)RT_MOVING_TRIS * 8 );
		if ( !rt.movingIndices[i] || !rt.movingTriangles[i] )
			RT_Fail( "out of memory" );
	}
	rt.heldVerts = malloc( (size_t)MAX_HELD_VERTS * 32 );
	rt.heldIndices = malloc( (size_t)MAX_HELD_INDEXES * 4 );
	rt.heldTriangles = malloc( (size_t)MAX_HELD_INDEXES / 3 * 8 );
	rt.heldNormals = malloc( (size_t)MAX_HELD_VERTS * sizeof( *rt.heldNormals ) );
	if ( !rt.movingVerts || !rt.allIndices || !rt.allTriangles || !rt.heldVerts || !rt.heldIndices ||
			!rt.heldTriangles ||
			!rt.heldNormals )
		RT_Fail( "out of memory" );
	CreateComposite();

#ifdef _WIN32
	rt.library = SDL_LoadObject( "vulkan-1.dll" );
#else
	rt.library = SDL_LoadObject( "libvulkan.so.1" );
#endif
	if ( !rt.library )
		RT_Fail( "Vulkan is not installed" );
	getProc = (PFN_vkGetInstanceProcAddr)SDL_LoadFunction( rt.library, "vkGetInstanceProcAddr" );
	vkGetInstanceProcAddr = getProc;
	RT_CreateInstance( NULL, 0, 0 );
	RT_CreateDevice( VK_NULL_HANDLE );
	LoadWorld();
	rt.loaded = qtrue;
}

/*
Draws the traced world into the view just cleared. Returns qfalse when the world is to be drawn as
usual: the setting is off, this is not the player's view, or ray tracing could not start.
*/
qboolean RB_RT_DrawWorld( drawSurf_t *drawSurfs, int numDrawSurfs ) {
	const viewParms_t *view = &backEnd.viewParms;
	rtPush_t push;
	vec3_t right;
	float hour;

	if ( !r_rayTracing || !r_rayTracing->integer || !tr.world || rt.failed )
		return qfalse;
	if ( view->isPortal || view->isMirror ||
			( view->flags & VPF_DEPTHSHADOW ) || ( tr.renderCubeFbo && glState.currentFBO == tr.renderCubeFbo ) )
		return qfalse;

	if ( setjmp( rt.fail ) ) {
		R_RT_Unload();
		rt.failed = qtrue;		// until the next map
		return qfalse;
	}
	if ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL )
		return rt.loaded && HoldWeapon( drawSurfs, numDrawSurfs );
	if ( !rt.loaded )
		Start();

	hour = r_rtHour->value < 0 ? RT_MapHour( &rt.sun ) : fmodf( r_rtHour->value, 24 );
	VectorNegate( view->or.axis[1], right );
	RT_View( &push, &rt.sun, hour, view->or.origin, view->or.axis[0], right, view->or.axis[2],
		tanf( DEG2RAD( view->fovX ) * 0.5f ), tanf( DEG2RAD( view->fovY ) * 0.5f ) );
	push.flags = FLAG_BOUNCE | ( (uint32_t)Com_Clamp( 1, 64, r_rtSamples->integer ) << 8 );
	if ( r_sceneSnow->value > 0 ) {
		const float snow = Com_Clamp( 0, 1, r_sceneSnow->value );
		rtLighting_t light;

		VectorCopy( push.sunColour, light.sunColour );
		VectorCopy( push.skyColour, light.skyColour );
		RT_Overcast( &light, snow );
		VectorCopy( light.sunColour, push.sunColour );
		VectorCopy( light.skyColour, push.skyColour );
		push.flags |= (uint32_t)( snow * 255 ) << FLAG_SNOW_SHIFT;
	}

	if ( !r_rtDenoise->integer )
		push.flags |= FLAG_NO_DENOISE;
	rt.tanX = push.origin[3];
	rt.tanY = push.forward[3];
	GatherMoving( drawSurfs, numDrawSurfs );
	push.sunDir[3] = rt.exposure * Com_Clamp( 0.05f, 4.0f, r_rtExposure->value );
	RT_Render( &push, rt.colour, rt.depth );
	rt.exposure += ( RT_Exposure( RT_TakeAverage(), push.up[3] ) - rt.exposure ) * 0.05f;

	GL_BindNullTextures();
	BindRaw( 1, rt.textures[1] );
	qglTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, rt.width, rt.height, GL_RED, GL_FLOAT, rt.depth );
	BindRaw( 0, rt.textures[0] );
	qglTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, rt.width, rt.height, GL_RGBA, GL_UNSIGNED_BYTE, rt.colour );

	// the game's sky is a daytime one: at another hour the traced sky stands in for it
	SceneFog( push.skyColour );
	Composite( view->projectionMatrix, r_rtHour->value >= 0, qfalse );
	return qtrue;
}

#else	// no Vulkan headers when the renderer was built

void R_RT_Register( void ) {}
void R_RT_Unload( void ) {}
qboolean RB_RT_DrawWorld( drawSurf_t *drawSurfs, int numDrawSurfs ) { return qfalse; }
qboolean RB_RT_Holds( const drawSurf_t *drawSurf, int i ) { return qfalse; }
qboolean R_RT_Active( void ) { return qfalse; }
qboolean RB_RT_Hidden( const drawSurf_t *drawSurf ) { return qfalse; }

#endif
