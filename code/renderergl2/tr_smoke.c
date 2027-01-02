// Lit, soft smoke: the puffs of a cloud are drawn with their own pictures, as the sprites
// would be, but each is shaded by how much of the cloud lies between it and the sun, and
// fades out where it nears a surface or the eye instead of being cut off there. The shading
// looks that up in a 3D grid the puffs are poured into (tr_smokegrid.c).
// Needs OpenGL 3.0. See docs/effects.md.
#ifdef USE_INTERNAL_SDL_HEADERS
#	include "SDL.h"
#else
#	include <SDL.h>
#endif

#include "tr_local.h"
#include "tr_dsa.h"
#include "../renderercommon/tr_smokegrid.h"

#ifndef GL_TEXTURE_3D
#define GL_TEXTURE_3D			0x806F
#define GL_TEXTURE_WRAP_R		0x8072
#endif

// how much of a puff's alpha its picture hides, on average, for the shading grid
#define SMOKE_PICTURE_ALPHA	0.6f
// a puff fades out over this far, or half its radius if that is less
#define SMOKE_SOFTNESS		24.0f

typedef void (APIENTRY *texImage3D_t)( GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint,
	GLenum, GLenum, const GLvoid * );

static struct {
	qboolean		failed;
	shaderProgram_t	program;
	GLuint			gridTexture, depthTexture;
	int				depthWidth, depthHeight;
	texImage3D_t	texImage3D;
	GLint			matrix, origin, forward, projection, viewport, colour, softness,
					mins, maxs, maxExtinction, sun;
} smoke;

static const char *smokeVertex =
	"#version 130\n"
	"uniform mat4 u_Matrix;\n"
	"in vec4 attr_Position;\n"
	"in vec2 attr_TexCoord0;\n"
	"out vec3 var_World;\n"
	"out vec2 var_TexCoord;\n"
	"void main() {\n"
	"	var_World = attr_Position.xyz;\n"
	"	var_TexCoord = attr_TexCoord0;\n"
	"	gl_Position = u_Matrix * attr_Position;\n"
	"}\n";

static const char *smokeFragment =
	"#version 130\n"
	"uniform sampler2D u_Picture;\n"
	"uniform sampler2D u_Depth;\n"
	"uniform sampler3D u_Grid;\n"
	"uniform vec3 u_Origin, u_Forward, u_Mins, u_Maxs, u_Sun;\n"
	"uniform vec4 u_Projection;\n"		// [10] and [14] of the matrix, and the near plane
	"uniform vec4 u_Viewport;\n"
	"uniform vec4 u_Colour;\n"
	"uniform float u_Softness, u_MaxExtinction;\n"
	"in vec3 var_World;\n"
	"in vec2 var_TexCoord;\n"
	"out vec4 out_Color;\n"
	"float grid( vec3 p ) {\n"
	"	return texture( u_Grid, ( p - u_Mins ) / ( u_Maxs - u_Mins ) ).a;\n"
	"}\n"
	"void main() {\n"
	"	vec4 picture = texture( u_Picture, var_TexCoord ) * u_Colour;\n"
	"	float distance = dot( var_World - u_Origin, u_Forward );\n"
	"	float depth = texture( u_Depth, ( gl_FragCoord.xy - u_Viewport.xy ) / u_Viewport.zw ).r;\n"
	"	float fade = clamp( distance / u_Softness, 0.0, 1.0 );\n"
	"	if ( depth < 1.0 ) {\n"
	"		float surface = u_Projection.y / ( 2.0 * depth - 1.0 + u_Projection.x );\n"
	"		fade *= clamp( ( surface - distance ) / u_Softness, 0.0, 1.0 );\n"
	"	}\n"
	"	float alpha = picture.a * fade;\n"
	"	if ( alpha <= 0.0 ) discard;\n"
	// smoke between here and the sun, and how high in the cloud this is
	"	float above = grid( var_World + u_Sun * 25.0 ) * 35.0\n"
	"		+ grid( var_World + u_Sun * 70.0 ) * 60.0\n"
	"		+ grid( var_World + u_Sun * 140.0 ) * 70.0;\n"
	"	float lit = exp( -above * u_MaxExtinction );\n"
	"	float height = clamp( ( var_World.z - u_Mins.z ) / ( u_Maxs.z - u_Mins.z ), 0.0, 1.0 );\n"
	"	float shade = 0.9 + 0.28 * lit + 0.15 * ( height - 0.5 );\n"
	"	out_Color = vec4( picture.rgb * shade * alpha, alpha );\n"
	"}\n";

qboolean R_SmokeSupported( void ) {
	if ( smoke.failed || qglesMajorVersion || !QGL_VERSION_ATLEAST( 3, 0 ) || !glRefConfig.framebufferObject ) {
		return qfalse;
	}
	// the depth of a multisampled window cannot be copied, unless the world is drawn elsewhere
	return !r_ext_multisample->integer || tr.renderFbo;
}

image_t *R_SmokePicture( qhandle_t handle ) {
	const shader_t	*shader = R_GetShaderByHandle( handle );

	if ( shader->defaultShader || !shader->stages[0] ) {
		return NULL;
	}
	return shader->stages[0]->bundle[0].image[0];
}

static GLuint R_CompileSmokeShader( GLenum type, const char *source ) {
	GLuint	shader = qglCreateShader( type );
	GLint	ok;
	char	log[1024];

	qglShaderSource( shader, 1, &source, NULL );
	qglCompileShader( shader );
	qglGetShaderiv( shader, GL_COMPILE_STATUS, &ok );
	if ( !ok ) {
		qglGetShaderInfoLog( shader, sizeof( log ), NULL, log );
		ri.Printf( PRINT_WARNING, "smoke shader: %s\n", log );
		smoke.failed = qtrue;
	}
	return shader;
}

static void R_InitSmoke( void ) {
	GLuint	vertex, fragment, program;
	GLint	ok;

	smoke.texImage3D = (texImage3D_t)SDL_GL_GetProcAddress( "glTexImage3D" );
	if ( !smoke.texImage3D ) {
		smoke.failed = qtrue;
		return;
	}
	vertex = R_CompileSmokeShader( GL_VERTEX_SHADER, smokeVertex );
	fragment = R_CompileSmokeShader( GL_FRAGMENT_SHADER, smokeFragment );
	program = qglCreateProgram();
	qglAttachShader( program, vertex );
	qglAttachShader( program, fragment );
	qglBindAttribLocation( program, ATTR_INDEX_POSITION, "attr_Position" );
	qglBindAttribLocation( program, ATTR_INDEX_TEXCOORD, "attr_TexCoord0" );
	qglLinkProgram( program );
	qglDeleteShader( vertex );
	qglDeleteShader( fragment );
	qglGetProgramiv( program, GL_LINK_STATUS, &ok );
	if ( smoke.failed || !ok ) {
		ri.Printf( PRINT_WARNING, "smoke shader did not link, smoke is drawn as sprites\n" );
		qglDeleteProgram( program );
		smoke.failed = qtrue;
		return;
	}
	smoke.program.program = program;

	smoke.matrix = qglGetUniformLocation( program, "u_Matrix" );
	smoke.origin = qglGetUniformLocation( program, "u_Origin" );
	smoke.forward = qglGetUniformLocation( program, "u_Forward" );
	smoke.projection = qglGetUniformLocation( program, "u_Projection" );
	smoke.viewport = qglGetUniformLocation( program, "u_Viewport" );
	smoke.colour = qglGetUniformLocation( program, "u_Colour" );
	smoke.softness = qglGetUniformLocation( program, "u_Softness" );
	smoke.mins = qglGetUniformLocation( program, "u_Mins" );
	smoke.maxs = qglGetUniformLocation( program, "u_Maxs" );
	smoke.maxExtinction = qglGetUniformLocation( program, "u_MaxExtinction" );
	smoke.sun = qglGetUniformLocation( program, "u_Sun" );

	GLSL_BindProgram( &smoke.program );
	qglUniform1i( qglGetUniformLocation( program, "u_Picture" ), 0 );
	qglUniform1i( qglGetUniformLocation( program, "u_Depth" ), 1 );
	qglUniform1i( qglGetUniformLocation( program, "u_Grid" ), 2 );

	qglGenTextures( 1, &smoke.gridTexture );
	qglGenTextures( 1, &smoke.depthTexture );
}

void R_ShutdownSmoke( void ) {
	if ( smoke.program.program ) {
		qglDeleteProgram( smoke.program.program );
		qglDeleteTextures( 1, &smoke.gridTexture );
		qglDeleteTextures( 1, &smoke.depthTexture );
	}
	memset( &smoke, 0, sizeof( smoke ) );
}

static void R_SmokeTexture( GLenum target, GLint filter ) {
	qglTexParameteri( target, GL_TEXTURE_MIN_FILTER, filter );
	qglTexParameteri( target, GL_TEXTURE_MAG_FILTER, filter );
	qglTexParameteri( target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	qglTexParameteri( target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
}

// The depth of the view as drawn so far, into the texture of unit 1
static void RB_CopySmokeDepth( void ) {
	const viewParms_t	*view = &backEnd.viewParms;
	FBO_t				*drawn = glState.currentFBO;

	if ( tr.msaaResolveFbo && drawn == tr.renderFbo ) {
		FBO_FastBlit( tr.renderFbo, NULL, tr.msaaResolveFbo, NULL, GL_DEPTH_BUFFER_BIT, GL_NEAREST );
		FBO_Bind( tr.msaaResolveFbo );
	}

	qglActiveTexture( GL_TEXTURE1 );
	qglBindTexture( GL_TEXTURE_2D, smoke.depthTexture );
	if ( smoke.depthWidth != view->viewportWidth || smoke.depthHeight != view->viewportHeight ) {
		smoke.depthWidth = view->viewportWidth;
		smoke.depthHeight = view->viewportHeight;
		qglTexImage2D( GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, smoke.depthWidth, smoke.depthHeight,
			0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL );
		R_SmokeTexture( GL_TEXTURE_2D, GL_NEAREST );
	}
	qglCopyTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, view->viewportX, view->viewportY,
		smoke.depthWidth, smoke.depthHeight );

	FBO_Bind( drawn );
}

typedef struct {
	int		index;		// cloud number, or puff in the scene
	float	distance;
} smokeOrder_t;

static int R_CompareSmokeOrder( const void *a, const void *b ) {
	float	da = ( (const smokeOrder_t *)a )->distance, db = ( (const smokeOrder_t *)b )->distance;

	return da < db ? 1 : da > db ? -1 : 0;		// far ones first
}

// The sprite of one puff, as cg_fx.c lays it out
static void RB_DrawSmokePuff( const smokeBlob_t *puff ) {
	const viewParms_t	*view = &backEnd.viewParms;
	image_t				*picture = R_SmokePicture( puff->shader );
	float				c, s, angle = DEG2RAD( puff->rotation );
	vec3_t				left, up;
	vec4_t				quad[4];
	vec2_t				coords[4];
	int					i;

	if ( !picture ) {
		return;
	}
	c = cos( angle ) * puff->radius;
	s = sin( angle ) * puff->radius;
	for ( i = 0; i < 3; i++ ) {
		left[i] = c * view->or.axis[1][i] + s * view->or.axis[2][i];
		up[i] = c * view->or.axis[2][i] - s * view->or.axis[1][i];
		quad[0][i] = puff->origin[i] + left[i] + up[i];
		quad[1][i] = puff->origin[i] - left[i] + up[i];
		quad[2][i] = puff->origin[i] - left[i] - up[i];
		quad[3][i] = puff->origin[i] + left[i] - up[i];
	}
	for ( i = 0; i < 4; i++ ) {
		quad[i][3] = 1;
	}
	VectorSet2( coords[0], 0, 0 );
	VectorSet2( coords[1], 1, 0 );
	VectorSet2( coords[2], 1, 1 );
	VectorSet2( coords[3], 0, 1 );

	qglActiveTexture( GL_TEXTURE0 );
	qglBindTexture( GL_TEXTURE_2D, picture->texnum );
	qglUniform4f( smoke.colour, Com_Clamp( 0, 1, puff->rgb[0] ), Com_Clamp( 0, 1, puff->rgb[1] ),
		Com_Clamp( 0, 1, puff->rgb[2] ), puff->alpha );
	qglUniform1f( smoke.softness, Com_Clamp( 1, SMOKE_SOFTNESS, puff->radius * 0.5f ) );
	RB_InstantQuad2( quad, coords );
}

void RB_DrawSmoke( void ) {
	static smokeGrid_t	grid;
	static smokeBlob_t	blobs[MAX_SMOKE_BLOBS];
	static smokeOrder_t	puffs[MAX_SMOKE_BLOBS];
	const viewParms_t	*view = &backEnd.viewParms;
	const smokeBlob_t	*in = backEnd.refdef.smoke;
	smokeOrder_t		clouds[MAX_SMOKE_CLOUDS];
	mat4_t				matrix;
	vec3_t				offset;
	const float			*sun;
	int					numClouds = 0, numPuffs, i, j;

	if ( !backEnd.refdef.numSmoke || ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL )
		|| view->isPortal || view->isMirror || !R_SmokeSupported()
		|| ( tr.renderCubeFbo && view->targetFbo == tr.renderCubeFbo ) ) {
		return;
	}
	if ( tess.numIndexes ) {
		RB_EndSurface();
	}
	if ( !smoke.program.program ) {
		R_InitSmoke();
		if ( smoke.failed ) {
			return;
		}
	}

	for ( i = 0; i < backEnd.refdef.numSmoke; i++ ) {
		for ( j = 0; j < numClouds && clouds[j].index != in[i].cloud; j++ ) {
		}
		if ( j == numClouds && numClouds < MAX_SMOKE_CLOUDS ) {
			clouds[j].index = in[i].cloud;
			clouds[j].distance = Distance( in[i].origin, view->or.origin );
			numClouds++;
		}
	}
	qsort( clouds, numClouds, sizeof( clouds[0] ), R_CompareSmokeOrder );

	GL_BindNullTextures();
	RB_CopySmokeDepth();

	GLSL_BindProgram( &smoke.program );
	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	GL_Cull( CT_TWO_SIDED );

	sun = tr.sunFxLoaded ? tr.sunFxDir : tr.sunDirection;
	Mat4Multiply( view->projectionMatrix, view->world.modelMatrix, matrix );
	qglUniformMatrix4fv( smoke.matrix, 1, GL_FALSE, matrix );
	qglUniform3f( smoke.sun, sun[0], sun[1], sun[2] );
	qglUniform3f( smoke.origin, view->or.origin[0], view->or.origin[1], view->or.origin[2] );
	qglUniform3f( smoke.forward, view->or.axis[0][0], view->or.axis[0][1], view->or.axis[0][2] );
	qglUniform4f( smoke.projection, view->projectionMatrix[10], view->projectionMatrix[14], 0, 0 );
	qglUniform4f( smoke.viewport, view->viewportX, view->viewportY, view->viewportWidth,
		view->viewportHeight );

	qglActiveTexture( GL_TEXTURE2 );
	qglBindTexture( GL_TEXTURE_3D, smoke.gridTexture );
	R_SmokeTexture( GL_TEXTURE_3D, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE );

	for ( i = 0; i < numClouds; i++ ) {
		numPuffs = 0;
		for ( j = 0; j < backEnd.refdef.numSmoke; j++ ) {
			if ( in[j].cloud != clouds[i].index ) {
				continue;
			}
			blobs[numPuffs] = in[j];
			blobs[numPuffs].alpha *= SMOKE_PICTURE_ALPHA;
			VectorSubtract( in[j].origin, view->or.origin, offset );
			puffs[numPuffs].index = j;
			puffs[numPuffs].distance = DotProduct( offset, view->or.axis[0] );
			numPuffs++;
		}
		if ( !SmokeGrid_Build( &grid, blobs, numPuffs ) ) {
			continue;
		}
		qsort( puffs, numPuffs, sizeof( puffs[0] ), R_CompareSmokeOrder );

		qglActiveTexture( GL_TEXTURE2 );
		smoke.texImage3D( GL_TEXTURE_3D, 0, GL_RGBA8, SMOKE_GRID_XY, SMOKE_GRID_XY, SMOKE_GRID_Z,
			0, GL_RGBA, GL_UNSIGNED_BYTE, grid.voxels );
		qglUniform3f( smoke.mins, grid.mins[0], grid.mins[1], grid.mins[2] );
		qglUniform3f( smoke.maxs, grid.maxs[0], grid.maxs[1], grid.maxs[2] );
		qglUniform1f( smoke.maxExtinction, grid.maxExtinction );
		for ( j = 0; j < numPuffs; j++ ) {
			RB_DrawSmokePuff( &in[puffs[j].index] );
		}
	}

	// the texture bindings are as the rest of the renderer believes them to be: none
	qglActiveTexture( GL_TEXTURE2 );
	qglBindTexture( GL_TEXTURE_3D, 0 );
	qglActiveTexture( GL_TEXTURE0 );
	GL_BindNullTextures();
}
