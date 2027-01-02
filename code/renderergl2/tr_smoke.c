// Lit, soft smoke: the puffs of a cloud are drawn with their own pictures, as the sprites
// would be, but each is shaded by how much of the cloud lies between it and the sun, and
// fades out where it nears a surface or the eye instead of being cut off there. The shading
// looks that up in a 3D grid the puffs are poured into (tr_smokegrid.c).
// A cloud that fills the space (g_smokeFill) has no sprites: a ray is marched through its
// cubes, cut into billows by noise, at half the view's size and then laid over the view.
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

	shaderProgram_t	march, composite;
	GLuint			volumeTexture, noiseTexture, halfTexture, halfFramebuffer;
	int				halfWidth, halfHeight;
	struct {
		GLint		origin, forward, right, up, projection, mins, maxs, sun, time, cubes;
	} m;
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

static const char *marchVertex =
	"#version 130\n"
	"in vec3 attr_Position;\n"
	"out vec2 var_Ndc;\n"
	"void main() {\n"
	"	var_Ndc = attr_Position.xy;\n"
	"	gl_Position = vec4( attr_Position.xy, 0.0, 1.0 );\n"
	"}\n";

// A ray is origin + t * dir where t is the distance along the view direction
static const char *marchFragment =
	"#version 130\n"
	"uniform sampler3D u_Volume;\n"
	"uniform sampler2D u_Depth;\n"
	"uniform sampler3D u_Noise;\n"
	"uniform vec3 u_Origin, u_Forward, u_Right, u_Up, u_Mins, u_Maxs, u_Sun;\n"
	"uniform vec4 u_Projection;\n"		// [0], [5], [10], [14] of the matrix
	"uniform float u_Time;\n"
	"uniform int u_Cubes;\n"
	"in vec2 var_Ndc;\n"
	"out vec4 out_Color;\n"
	// 0 to 1: the cubes say where smoke is, and the billows are cut out of that. Nothing
	// is added outside the cubes, so that it stays on its side of a wall
	"float density( vec3 p ) {\n"
	"	float cube = texture( u_Volume, ( p - u_Mins ) / ( u_Maxs - u_Mins ) ).r;\n"
	"	float base = smoothstep( 0.2, 0.9, cube );\n"
	"	if ( base <= 0.0 ) return 0.0;\n"
	"	vec3 drift = vec3( u_Time * 3.0, u_Time * 2.0, -u_Time * 7.0 );\n"
	"	float big = texture( u_Noise, ( p + drift ) / 260.0 ).r;\n"
	"	float small = texture( u_Noise, ( p + drift * 1.7 ) / 150.0 ).g;\n"
	"	float billow = 0.65 * big + 0.35 * small;\n"
	"	return clamp( ( base * 1.15 - ( 1.0 - billow ) * 1.25 ) * 5.0, 0.0, 1.0 );\n"
	"}\n"
	"float held( ivec3 at ) {\n"
	"	if ( any( lessThan( at, ivec3( 0 ) ) ) || any( greaterThanEqual( at, textureSize( u_Volume, 0 ) ) ) )\n"
	"		return 0.0;\n"
	"	return texelFetch( u_Volume, at, 0 ).r;\n"
	"}\n"
	// the outside of the cubes that hold smoke, edges drawn and faces tinted, from cube to cube
	"vec4 cubes( vec3 dir, float enter, float leave ) {\n"
	"	float cell = ( u_Maxs.x - u_Mins.x ) / float( textureSize( u_Volume, 0 ).x );\n"
	"	vec3 start = ( u_Origin - u_Mins ) / cell, speed = dir / cell;\n"
	"	vec3 inside = start + speed * ( enter - 0.01 );\n"
	"	ivec3 at = ivec3( floor( inside ) ), towards = ivec3( sign( speed ) );\n"
	"	vec3 each = 1.0 / max( abs( speed ), vec3( 1e-6 ) );\n"
	"	vec3 next = ( vec3( at ) + step( vec3( 0.0 ), speed ) - start ) / speed;\n"
	"	vec3 colour = vec3( 0.0 );\n"
	"	float through = 1.0;\n"
	"	for ( int i = 0; i < 90; i++ ) {\n"
	"		int axis = next.x < next.y ? ( next.x < next.z ? 0 : 2 ) : ( next.y < next.z ? 1 : 2 );\n"
	"		float t = next[axis];\n"
	"		if ( t > leave ) break;\n"
	"		float before = held( at );\n"
	"		at[axis] += towards[axis];\n"
	"		next[axis] += each[axis];\n"
	"		float after = held( at );\n"
	"		if ( ( before > 0.0 ) == ( after > 0.0 ) || t < 0.0 ) continue;\n"
	"		vec3 p = start + speed * t;\n"
	"		vec3 line = abs( p - floor( p + 0.5 ) ) * cell;\n"
	"		line[axis] = cell;\n"
	"		bool edge = min( line.x, min( line.y, line.z ) ) < 0.9;\n"
	"		float a = ( edge ? 0.75 : 0.12 ) * ( 0.3 + 0.7 * max( before, after ) );\n"
	"		colour += through * a * ( edge ? vec3( 1.0 ) : vec3( 0.25, 0.65, 1.0 ) );\n"
	"		through *= 1.0 - a;\n"
	"	}\n"
	"	return vec4( colour, 1.0 - through );\n"
	"}\n"
	"void main() {\n"
	"	vec3 dir = u_Forward + u_Right * ( var_Ndc.x / u_Projection.x )\n"
	"		+ u_Up * ( var_Ndc.y / u_Projection.y );\n"
	"	vec3 inverse = 1.0 / dir;\n"
	"	vec3 a = ( u_Mins - u_Origin ) * inverse, b = ( u_Maxs - u_Origin ) * inverse;\n"
	"	vec3 low = min( a, b ), high = max( a, b );\n"
	"	float enter = max( 0.0, max( low.x, max( low.y, low.z ) ) );\n"
	"	float leave = min( high.x, min( high.y, high.z ) );\n"
	"	float depth = texture( u_Depth, var_Ndc * 0.5 + 0.5 ).r;\n"
	"	if ( depth < 1.0 )\n"
	"		leave = min( leave, u_Projection.w / ( 2.0 * depth - 1.0 + u_Projection.z ) );\n"
	"	if ( leave <= enter ) discard;\n"
	"	if ( u_Cubes > 1 ) {\n"
	"		out_Color = cubes( dir, enter, leave );\n"
	"		return;\n"
	"	}\n"
	"	float size = length( dir );\n"
	"	float dt = 6.0 / size;\n"
	"	float jitter = fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( 0.06711056, 0.00583715 ) ) ) );\n"
	"	float through = 1.0;\n"
	"	vec3 light = vec3( 0.0 );\n"
	"	float t = enter + jitter * dt;\n"
	"	for ( int i = 0; i < 190 && t < leave && through > 0.02; i++, t += dt ) {\n"
	"		vec3 p = u_Origin + dir * t;\n"
	"		float here = density( p );\n"
	"		if ( here <= 0.0 ) continue;\n"
	// billows between here and the sun shade it
	"		float above = density( p + u_Sun * 10.0 ) * 12.0 + density( p + u_Sun * 24.0 ) * 18.0\n"
	"			+ density( p + u_Sun * 48.0 ) * 30.0 + density( p + u_Sun * 90.0 ) * 40.0;\n"
	"		float lit = exp( -above * 0.06 );\n"
	"		float height = clamp( ( p.z - u_Mins.z - 70.0 ) / 150.0, 0.0, 1.0 );\n"
	"		float shade = 0.72 + 0.75 * lit + 0.18 * height;\n"
	"		float passed = exp( -here * 0.09 * dt * size );\n"
	"		light += through * ( 1.0 - passed ) * vec3( 0.40, 0.39, 0.37 ) * shade;\n"
	"		through *= passed;\n"
	"	}\n"
	"	float alpha = clamp( ( 1.0 - through ) / 0.98, 0.0, 1.0 );\n"
	"	out_Color = vec4( light * alpha / max( 1.0 - through, 0.001 ), alpha );\n"
	"	if ( u_Cubes == 1 ) {\n"
	"		vec4 over = cubes( dir, enter, leave );\n"
	"		out_Color = over + out_Color * ( 1.0 - over.a );\n"
	"	}\n"
	"}\n";

static const char *compositeFragment =
	"#version 130\n"
	"uniform sampler2D u_Smoke;\n"
	"in vec2 var_Ndc;\n"
	"out vec4 out_Color;\n"
	"void main() {\n"
	"	out_Color = texture( u_Smoke, var_Ndc * 0.5 + 0.5 );\n"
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

static GLuint R_LinkSmokeProgram( const char *vertexSource, const char *fragmentSource ) {
	GLuint	vertex, fragment, program;
	GLint	ok;

	vertex = R_CompileSmokeShader( GL_VERTEX_SHADER, vertexSource );
	fragment = R_CompileSmokeShader( GL_FRAGMENT_SHADER, fragmentSource );
	program = qglCreateProgram();
	qglAttachShader( program, vertex );
	qglAttachShader( program, fragment );
	qglBindAttribLocation( program, ATTR_INDEX_POSITION, "attr_Position" );
	qglBindAttribLocation( program, ATTR_INDEX_TEXCOORD, "attr_TexCoord0" );
	qglLinkProgram( program );
	qglDeleteShader( vertex );
	qglDeleteShader( fragment );
	qglGetProgramiv( program, GL_LINK_STATUS, &ok );
	if ( !ok ) {
		smoke.failed = qtrue;
	}
	return program;
}

// the programs and textures of the marched clouds
static void R_InitSmokeMarch( void ) {
	static byte	noise[SMOKE_NOISE_SIZE * SMOKE_NOISE_SIZE * SMOKE_NOISE_SIZE][4];
	GLuint		program;

	smoke.march.program = program = R_LinkSmokeProgram( marchVertex, marchFragment );
	smoke.composite.program = R_LinkSmokeProgram( marchVertex, compositeFragment );
	if ( smoke.failed ) {
		ri.Printf( PRINT_WARNING, "smoke shader did not link\n" );
		return;
	}
	smoke.m.origin = qglGetUniformLocation( program, "u_Origin" );
	smoke.m.forward = qglGetUniformLocation( program, "u_Forward" );
	smoke.m.right = qglGetUniformLocation( program, "u_Right" );
	smoke.m.up = qglGetUniformLocation( program, "u_Up" );
	smoke.m.projection = qglGetUniformLocation( program, "u_Projection" );
	smoke.m.mins = qglGetUniformLocation( program, "u_Mins" );
	smoke.m.maxs = qglGetUniformLocation( program, "u_Maxs" );
	smoke.m.sun = qglGetUniformLocation( program, "u_Sun" );
	smoke.m.time = qglGetUniformLocation( program, "u_Time" );
	smoke.m.cubes = qglGetUniformLocation( program, "u_Cubes" );

	GLSL_BindProgram( &smoke.march );
	qglUniform1i( qglGetUniformLocation( program, "u_Volume" ), 0 );
	qglUniform1i( qglGetUniformLocation( program, "u_Depth" ), 1 );
	qglUniform1i( qglGetUniformLocation( program, "u_Noise" ), 2 );
	GLSL_BindProgram( &smoke.composite );
	qglUniform1i( qglGetUniformLocation( smoke.composite.program, "u_Smoke" ), 0 );

	qglGenTextures( 1, &smoke.volumeTexture );
	qglGenTextures( 1, &smoke.noiseTexture );
	qglGenTextures( 1, &smoke.halfTexture );
	qglGenFramebuffers( 1, &smoke.halfFramebuffer );

	SmokeNoise_Build( noise );
	qglActiveTexture( GL_TEXTURE2 );
	qglBindTexture( GL_TEXTURE_3D, smoke.noiseTexture );
	smoke.texImage3D( GL_TEXTURE_3D, 0, GL_RGBA8, SMOKE_NOISE_SIZE, SMOKE_NOISE_SIZE,
		SMOKE_NOISE_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, noise );
	qglTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_REPEAT );
	qglTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_REPEAT );
	qglTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_REPEAT );
	qglBindTexture( GL_TEXTURE_3D, 0 );
	qglActiveTexture( GL_TEXTURE0 );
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
	R_InitSmokeMarch();
}

void R_ShutdownSmoke( void ) {
	if ( smoke.program.program ) {
		qglDeleteProgram( smoke.program.program );
		qglDeleteTextures( 1, &smoke.gridTexture );
		qglDeleteTextures( 1, &smoke.depthTexture );
		qglDeleteProgram( smoke.march.program );
		qglDeleteProgram( smoke.composite.program );
		qglDeleteTextures( 1, &smoke.volumeTexture );
		qglDeleteTextures( 1, &smoke.noiseTexture );
		qglDeleteTextures( 1, &smoke.halfTexture );
		qglDeleteFramebuffers( 1, &smoke.halfFramebuffer );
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

// The marched clouds, into a half size picture which is then laid over the view. The depth
// of the view is in unit 1.
static void RB_MarchSmoke( void ) {
	const viewParms_t	*view = &backEnd.viewParms;
	const int			width = ( view->viewportWidth + 1 ) / 2, height = ( view->viewportHeight + 1 ) / 2;
	const float			*sun = tr.sunFxLoaded ? tr.sunFxDir : tr.sunDirection;
	vec4_t				quad[4];
	vec2_t				coords[4];
	GLint				framebuffer;
	int					i;

	VectorSet4( quad[0], -1, -1, 0, 1 );
	VectorSet4( quad[1],  1, -1, 0, 1 );
	VectorSet4( quad[2],  1,  1, 0, 1 );
	VectorSet4( quad[3], -1,  1, 0, 1 );
	memset( coords, 0, sizeof( coords ) );

	qglGetIntegerv( GL_FRAMEBUFFER_BINDING, &framebuffer );
	qglBindFramebuffer( GL_FRAMEBUFFER, smoke.halfFramebuffer );
	qglActiveTexture( GL_TEXTURE0 );
	if ( smoke.halfWidth != width || smoke.halfHeight != height ) {
		smoke.halfWidth = width;
		smoke.halfHeight = height;
		qglBindTexture( GL_TEXTURE_2D, smoke.halfTexture );
		qglTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL );
		R_SmokeTexture( GL_TEXTURE_2D, GL_LINEAR );
		qglBindTexture( GL_TEXTURE_2D, 0 );
		qglFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, smoke.halfTexture, 0 );
	}
	qglViewport( 0, 0, width, height );
	qglScissor( 0, 0, width, height );
	qglClearColor( 0, 0, 0, 0 );
	qglClear( GL_COLOR_BUFFER_BIT );

	qglActiveTexture( GL_TEXTURE2 );
	qglBindTexture( GL_TEXTURE_3D, smoke.noiseTexture );
	qglActiveTexture( GL_TEXTURE0 );
	qglBindTexture( GL_TEXTURE_3D, smoke.volumeTexture );
	R_SmokeTexture( GL_TEXTURE_3D, GL_LINEAR );
	qglTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE );

	GLSL_BindProgram( &smoke.march );
	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	GL_Cull( CT_TWO_SIDED );
	qglUniform3f( smoke.m.sun, sun[0], sun[1], sun[2] );
	qglUniform3f( smoke.m.origin, view->or.origin[0], view->or.origin[1], view->or.origin[2] );
	qglUniform3f( smoke.m.forward, view->or.axis[0][0], view->or.axis[0][1], view->or.axis[0][2] );
	qglUniform3f( smoke.m.right, -view->or.axis[1][0], -view->or.axis[1][1], -view->or.axis[1][2] );
	qglUniform3f( smoke.m.up, view->or.axis[2][0], view->or.axis[2][1], view->or.axis[2][2] );
	qglUniform4f( smoke.m.projection, view->projectionMatrix[0], view->projectionMatrix[5],
		view->projectionMatrix[10], view->projectionMatrix[14] );
	qglUniform1f( smoke.m.time, ( backEnd.refdef.time % 600000 ) * 0.001f );

	for ( i = 0; i < backEnd.refdef.numSmokeVolumes; i++ ) {
		const smokeVolume_t	*v = &backEnd.refdef.smokeVolumes[i];

		qglPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
		smoke.texImage3D( GL_TEXTURE_3D, 0, GL_R8, SMOKE_VOLUME_XY, SMOKE_VOLUME_XY, SMOKE_VOLUME_Z,
			0, GL_RED, GL_UNSIGNED_BYTE, v->density );
		qglPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
		qglUniform3f( smoke.m.mins, v->mins[0], v->mins[1], v->mins[2] );
		qglUniform3f( smoke.m.maxs, v->mins[0] + SMOKE_VOLUME_XY * v->cellSize,
			v->mins[1] + SMOKE_VOLUME_XY * v->cellSize, v->mins[2] + SMOKE_VOLUME_Z * v->cellSize );
		qglUniform1i( smoke.m.cubes, v->cubes );
		RB_InstantQuad2( quad, coords );
	}

	qglBindFramebuffer( GL_FRAMEBUFFER, framebuffer );
	qglViewport( view->viewportX, view->viewportY, view->viewportWidth, view->viewportHeight );
	qglScissor( view->viewportX, view->viewportY, view->viewportWidth, view->viewportHeight );
	GLSL_BindProgram( &smoke.composite );
	qglBindTexture( GL_TEXTURE_3D, 0 );
	qglBindTexture( GL_TEXTURE_2D, smoke.halfTexture );
	RB_InstantQuad2( quad, coords );
	qglBindTexture( GL_TEXTURE_2D, 0 );
	qglActiveTexture( GL_TEXTURE2 );
	qglBindTexture( GL_TEXTURE_3D, 0 );
	qglActiveTexture( GL_TEXTURE0 );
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

	if ( ( !backEnd.refdef.numSmoke && !backEnd.refdef.numSmokeVolumes ) || ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL )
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
	if ( backEnd.refdef.numSmokeVolumes ) {
		RB_MarchSmoke();
	}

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
