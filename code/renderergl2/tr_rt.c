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

#ifdef USE_RAYTRACING

#ifdef USE_INTERNAL_SDL_HEADERS
#	include "SDL.h"
#else
#	include <SDL.h>
#endif

#include "../rtworld/rt_core.h"
#include "../rtworld/rt_entities.h"

#define MAX_RT_LAMPS 256

static cvar_t *r_rayTracing, *r_rtHour, *r_rtSamples, *r_rtScale, *r_rtExposure;

static struct {
	qboolean loaded, failed;
	void *library;
	jmp_buf fail;
	rtMapSun_t sun;
	int width, height;
	unsigned char *colour;
	float *depth;
	GLuint textures[2], program, vao;
	GLint projection, tracedSky;
	rtPush_t last;
	uint32_t frame;
	float exposure;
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
	r_rtScale = ri.Cvar_Get( "r_rtScale", "1", CVAR_ARCHIVE | CVAR_LATCH );
	// brightness of the traced world; the viewer's own would be 1, about twice as light as the game
	r_rtExposure = ri.Cvar_Get( "r_rtExposure", "0.3", CVAR_ARCHIVE );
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

static uint32_t MaterialFlags( const shader_t *shader, const shaderStage_t *stage ) {
	const uint32_t atest = stage ? stage->stateBits & GLS_ATEST_BITS : 0;

	if ( atest == GLS_ATEST_LT_80 )
		return 2;		// the mask is inverted
	if ( atest )
		return 1;		// cut out
	return shader->sort > SS_SEE_THROUGH ? 4 : 0;		// blended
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

static const srfBspSurface_t *Traced( const msurface_t *surface ) {
	if ( *surface->data != SF_TRIANGLES || surface->shader->isSky ||
			( surface->shader->surfaceFlags & SURF_NODRAW ) )
		return NULL;
	return (const srfBspSurface_t *)surface->data;
}

// Gathers the world's triangles, textures, sun and lamps and hands them to the tracer
static void LoadWorld( void ) {
	static const unsigned char grey[4] = { 128, 128, 128, 255 };
	const world_t *world = tr.world;
	int first = 0, count = world->numsurfaces;
	int i, j, pass, numVerts = 0, numIndexes = 0, numTriangles[2] = { 0, 0 };
	shader_t **shaders;
	const image_t **images;
	uint32_t *materials, numMaterials = 0, numTextures = 1;
	rtTexture_t *textures;
	unsigned char *verts, *vert;
	uint32_t *indices, *triangles, *materialOf, *vertexOf;
	float *lamps;
	rtScene_t scene;

	if ( world->numBModels && world->bmodels[0].numSurfaces ) {
		first = world->bmodels[0].firstSurface;
		count = world->bmodels[0].numSurfaces;
	}
	for ( i = first; i < first + count; i++ ) {
		const srfBspSurface_t *s = Traced( &world->surfaces[i] );

		if ( s ) {
			numVerts += s->numVerts;
			numIndexes += s->numIndexes;
		}
	}
	if ( !numIndexes )
		RT_Fail( "the map has no triangles" );

	shaders = malloc( count * sizeof( *shaders ) );
	images = malloc( ( count + 1 ) * sizeof( *images ) );
	materials = malloc( count * 2 * sizeof( *materials ) );
	textures = malloc( ( count + 1 ) * sizeof( *textures ) );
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

	vert = verts;
	numVerts = 0;
	for ( i = 0; i < count; i++ ) {
		const msurface_t *surface = &world->surfaces[first + i];
		const srfBspSurface_t *s = Traced( surface );
		const shaderStage_t *stage;
		uint32_t texture = 0;

		if ( !s )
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
		for ( j = 0; j < s->numVerts; j++, vert += 32 ) {
			const srfVert_t *v = &s->verts[j];
			int k;

			Com_Memcpy( vert, v->xyz, 12 );
			Com_Memcpy( vert + 12, v->st, 8 );
			Com_Memcpy( vert + 20, v->lightmap, 8 );
			for ( k = 0; k < 4; k++ )
				vert[28 + k] = v->color[k] >> 8;
		}
		numVerts += s->numVerts;
	}

	// solid and cut-out triangles first, then the blended ones
	numIndexes = 0;
	for ( pass = 0; pass < 2; pass++ ) {
		for ( i = 0; i < count; i++ ) {
			const srfBspSurface_t *s = Traced( &world->surfaces[first + i] );

			if ( !s || ( materials[materialOf[i] * 2 + 1] == 4 ) != pass )
				continue;
			for ( j = 0; j + 2 < s->numIndexes; j += 3, numIndexes += 3 ) {
				indices[numIndexes] = vertexOf[i] + s->indexes[j];
				indices[numIndexes + 1] = vertexOf[i] + s->indexes[j + 1];
				indices[numIndexes + 2] = vertexOf[i] + s->indexes[j + 2];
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

	RT_Load( &scene, rt.width, rt.height );
	ri.Printf( PRINT_ALL, "ray tracing: %d triangles, %u textures, %u lamps at %dx%d\n",
		numTriangles[0] + numTriangles[1], numTextures, scene.numLamps, rt.width, rt.height );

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
		"uniform bool tracedSky;\n"
		"in vec2 uv;\n"
		"out vec4 outColor;\n"
		"void main() {\n"
		"	float d = texture(distance, uv).r;\n"
		"	if (d <= 0.0 && !tracedSky) discard;\n"		// sky: GL draws its own
		"	gl_FragDepth = d <= 0.0 ? 0.999999\n"
		"		: clamp((projection.y - projection.x * d) / d * 0.5 + 0.5, 0.0, 0.999999);\n"
		"	outColor = vec4(texture(colour, uv).rgb, 1.0);\n"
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
qboolean RB_RT_DrawWorld( void ) {
	const viewParms_t *view = &backEnd.viewParms;
	rtPush_t push;
	vec3_t right;
	float hour;

	if ( !r_rayTracing || !r_rayTracing->integer || !tr.world || rt.failed )
		return qfalse;
	if ( ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) || view->isPortal || view->isMirror ||
			( view->flags & VPF_DEPTHSHADOW ) || ( tr.renderCubeFbo && glState.currentFBO == tr.renderCubeFbo ) )
		return qfalse;

	if ( setjmp( rt.fail ) ) {
		R_RT_Unload();
		rt.failed = qtrue;		// until the next map
		return qfalse;
	}
	if ( !rt.loaded )
		Start();

	hour = r_rtHour->value < 0 ? RT_MapHour( &rt.sun ) : fmodf( r_rtHour->value, 24 );
	VectorNegate( view->or.axis[1], right );
	RT_View( &push, &rt.sun, hour, view->or.origin, view->or.axis[0], right, view->or.axis[2],
		tanf( DEG2RAD( view->fovX ) * 0.5f ), tanf( DEG2RAD( view->fovY ) * 0.5f ) );
	push.flags = FLAG_BOUNCE | ( (uint32_t)Com_Clamp( 1, 64, r_rtSamples->integer ) << 8 );

	// samples add up while nothing moves
	rt.frame = memcmp( &push, &rt.last, sizeof( push ) ) ? 0 : rt.frame + 1;
	rt.last = push;
	push.frame = rt.frame;
	push.sunDir[3] = rt.exposure * Com_Clamp( 0.05f, 4.0f, r_rtExposure->value );
	RT_Render( &push, rt.colour, rt.depth );
	rt.exposure += ( RT_Exposure( RT_TakeAverage(), push.up[3] ) - rt.exposure ) * 0.05f;

	GL_BindNullTextures();
	BindRaw( 1, rt.textures[1] );
	qglTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, rt.width, rt.height, GL_RED, GL_FLOAT, rt.depth );
	BindRaw( 0, rt.textures[0] );
	qglTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, rt.width, rt.height, GL_RGBA, GL_UNSIGNED_BYTE, rt.colour );

	GL_State( GLS_DEPTHMASK_TRUE );
	GL_Cull( CT_TWO_SIDED );
	qglDepthFunc( GL_ALWAYS );
	R_BindNullVao();
	qglBindVertexArray( rt.vao );
	GL_BindNullProgram();
	qglUseProgram( rt.program );
	qglUniform2f( rt.projection, view->projectionMatrix[10], view->projectionMatrix[14] );
	// the game's sky is a daytime one: at another hour the traced sky stands in for it
	qglUniform1i( rt.tracedSky, r_rtHour->value >= 0 );
	qglDrawArrays( GL_TRIANGLES, 0, 3 );
	qglUseProgram( 0 );
	qglBindVertexArray( 0 );
	qglDepthFunc( GL_LEQUAL );
	UnbindRaw();
	return qtrue;
}

#else	// no Vulkan headers when the renderer was built

void R_RT_Register( void ) {}
void R_RT_Unload( void ) {}
qboolean RB_RT_DrawWorld( void ) { return qfalse; }

#endif
