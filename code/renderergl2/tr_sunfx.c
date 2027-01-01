// The Call of Duty sun: a disc in the sky, a lens flare, and the view darkened
// and washed out while looking into it. Rules in renderercommon/tr_sunfile.c.
#include "tr_local.h"

// Reads the .sun file the world's sky shader named; call once the world is loaded
void R_LoadSunFx( void ) {
	char	path[MAX_QPATH];
	void	*text;
	qboolean ok;

	if ( !tr.sunFxName[0] || !tr.sunFxHasDir ) {
		return;
	}

	Com_sprintf( path, sizeof( path ), "scripts/%s.sun", tr.sunFxName );
	ri.FS_ReadFile( path, &text );
	if ( !text ) {
		ri.Printf( PRINT_WARNING, "WARNING: sky names a missing %s\n", path );
		return;
	}
	ok = SunFile_Parse( text, &tr.sunFx );
	ri.FS_FreeFile( text );
	if ( !ok ) {
		return;
	}

	// some suns have a flare and no disc ("0")
	if ( tr.sunFx.spriteShader[0] && strcmp( tr.sunFx.spriteShader, "0" ) ) {
		tr.sunSpriteShader = R_FindShader( tr.sunFx.spriteShader, LIGHTMAP_NONE, qtrue );
	}
	if ( tr.sunFx.flareShader[0] && strcmp( tr.sunFx.flareShader, "0" ) ) {
		tr.sunLensShader = R_FindShader( tr.sunFx.flareShader, LIGHTMAP_NONE, qtrue );
	}
	tr.sunFxLoaded = qtrue;
}

void R_ShutdownSunFx( void ) {
	if ( tr.sunFxQuery[0] ) {
		qglDeleteQueries( ARRAY_LEN( tr.sunFxQuery ), tr.sunFxQuery );
		tr.sunFxQuery[0] = tr.sunFxQuery[1] = 0;
	}
}

// A quad facing the viewer, centred on the sun
static void RB_SunQuad( shader_t *shader, float dist, float half, float alpha ) {
	vec3_t	origin, left, up;
	vec4_t	color;

	VectorMA( backEnd.viewParms.or.origin, dist, tr.sunFxDir, origin );
	VectorScale( backEnd.viewParms.or.axis[1], half, left );
	VectorScale( backEnd.viewParms.or.axis[2], half, up );
	VectorSet4( color, 1, 1, 1, alpha );

	RB_BeginSurface( shader, 0, 0 );
	RB_AddQuadStamp( origin, left, up, color );
	RB_EndSurface();
}

// Blends one colour over the whole view
static void RB_SunScreen( float grey, float alpha, int blend ) {
	mat4_t	projection, modelview, identity;
	vec4_t	verts[4], color;
	vec2_t	coords[4];

	Mat4Copy( glState.projection, projection );
	Mat4Copy( glState.modelview, modelview );
	Mat4Identity( identity );
	GL_SetProjectionMatrix( identity );
	GL_SetModelviewMatrix( identity );

	VectorSet4( verts[0], -1, -1, 0, 1 );
	VectorSet4( verts[1],  1, -1, 0, 1 );
	VectorSet4( verts[2],  1,  1, 0, 1 );
	VectorSet4( verts[3], -1,  1, 0, 1 );
	VectorSet2( coords[0], 0, 0 );
	VectorSet2( coords[1], 1, 0 );
	VectorSet2( coords[2], 1, 1 );
	VectorSet2( coords[3], 0, 1 );
	VectorSet4( color, grey, grey, grey, alpha );

	GL_State( GLS_DEPTHTEST_DISABLE | blend );
	GL_Cull( CT_TWO_SIDED );
	GL_BindToTMU( tr.whiteImage, TB_COLORMAP );
	GLSL_BindProgram( &tr.textureColorShader );
	GLSL_SetUniformMat4( &tr.textureColorShader, UNIFORM_MODELVIEWPROJECTIONMATRIX, glState.modelviewProjection );
	GLSL_SetUniformVec4( &tr.textureColorShader, UNIFORM_COLOR, color );
	RB_InstantQuad2( verts, coords );

	GL_SetProjectionMatrix( projection );
	GL_SetModelviewMatrix( modelview );
}

/*
Fraction of the disc the world left uncovered in the previous frame. The disc
is drawn once more without colour inside an occlusion query for the next one.
*/
static float RB_SunVisible( float dist, float dot, float half ) {
	float	pixels, visible = 0;
	GLuint	samples = 0;
	int		prev, cur;

	if ( !glRefConfig.occlusionQuery ) {
		return 1;
	}
	if ( !tr.sunFxQuery[0] ) {
		qglGenQueries( ARRAY_LEN( tr.sunFxQuery ), tr.sunFxQuery );
	}

	// half width on screen of the quad, in pixels
	pixels = half / ( dist * dot ) / tan( backEnd.viewParms.fovX * M_PI / 360 )
		* backEnd.viewParms.viewportWidth * 0.5f;

	prev = tr.sunFxQueryIndex;
	cur = prev ^ 1;
	if ( tr.sunFxQueryPixels[prev] > 0 ) {
		qglGetQueryObjectuiv( tr.sunFxQuery[prev], GL_QUERY_RESULT, &samples );
		if ( glRefConfig.occlusionQueryTarget == GL_SAMPLES_PASSED ) {
			visible = samples / tr.sunFxQueryPixels[prev];
		} else {
			visible = samples ? 1 : 0;
		}
	}

	tr.sunFxQueryPixels[cur] = 4 * pixels * pixels * MAX( 1, r_ext_framebuffer_multisample->integer );
	qglColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE );
	qglDepthRange( 1.0, 1.0 );
	qglBeginQuery( glRefConfig.occlusionQueryTarget, tr.sunFxQuery[cur] );
	RB_SunQuad( tr.defaultShader, dist, half, 1 );
	qglEndQuery( glRefConfig.occlusionQueryTarget );
	qglColorMask( !backEnd.colorMask[0], !backEnd.colorMask[1], !backEnd.colorMask[2], !backEnd.colorMask[3] );
	tr.sunFxQueryIndex = cur;

	return MIN( visible, 1 );
}

// Called after the world of a view is drawn
void RB_SunFx( void ) {
	const sunFile_t	*sun = &tr.sunFx;
	float	dist, dot, visible = 0, size, alpha, darken, lighten, half;
	int		msec;
	mat4_t	translation, modelview, oldModelview;

	if ( !tr.sunFxLoaded || !r_sunEffects->integer
		|| ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL )
		|| backEnd.viewParms.isPortal || backEnd.viewParms.isMirror
		|| ( tr.renderCubeFbo && backEnd.viewParms.targetFbo == tr.renderCubeFbo ) ) {
		return;
	}

	msec = backEnd.refdef.time - tr.sunFxTime;
	msec = msec < 0 || msec > 1000 ? 0 : msec;
	tr.sunFxTime = backEnd.refdef.time;

	dot = DotProduct( tr.sunFxDir, backEnd.viewParms.or.axis[0] );

	Mat4Copy( glState.modelview, oldModelview );
	Mat4Translation( backEnd.viewParms.or.origin, translation );
	Mat4Copy( backEnd.viewParms.world.modelMatrix, modelview );
	GL_SetModelviewMatrix( modelview );

	dist = backEnd.viewParms.zFar / 1.75f;		// div sqrt(3)

	// off to the side or behind, there is nothing to see
	if ( backEnd.skyRenderedThisView && dot > 0.3f ) {
		half = SunFile_SpriteTan( sun ) * dist;
		if ( half <= 0 ) {
			half = 0.021f * dist;
		}
		visible = RB_SunVisible( dist, dot, half );
		if ( tr.sunSpriteShader && sun->spriteSize > 0 ) {
			qglDepthRange( 1.0, 1.0 );
			RB_SunQuad( tr.sunSpriteShader, dist, half, 1 );
		}
	} else {
		tr.sunFxQueryPixels[0] = tr.sunFxQueryPixels[1] = 0;
	}

	// the lens flare goes on top: the stock game does not darken it
	tr.sunFxBlind = SunFile_Fade( tr.sunFxBlind,
		visible * SunFile_Ramp( dot, sun->blindMinAngle, sun->blindMaxAngle ),
		sun->blindFadeIn, sun->blindFadeOut, msec );
	tr.sunFxGlare = SunFile_Fade( tr.sunFxGlare,
		visible * SunFile_Ramp( dot, sun->glareMinAngle, sun->glareMaxAngle ),
		sun->glareFadeIn, sun->glareFadeOut, msec );
	darken = tr.sunFxBlind * sun->blindMaxDarken;
	lighten = tr.sunFxGlare * sun->glareMaxLighten;
	if ( darken > 0 ) {
		RB_SunScreen( 0, darken, GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	}
	if ( lighten > 0 ) {
		RB_SunScreen( 1, lighten, GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE );
	}

	tr.sunFxFlare = SunFile_Fade( tr.sunFxFlare, visible, sun->flareFadeIn, sun->flareFadeOut, msec );
	SunFile_Flare( sun, dot, &size, &alpha );
	alpha *= tr.sunFxFlare;
	if ( tr.sunLensShader && alpha > 0 ) {
		// size is the half width in pixels of a 640 wide screen
		qglDepthRange( 0.0, 0.0 );
		RB_SunQuad( tr.sunLensShader, dist,
			size / 320 * tan( backEnd.viewParms.fovX * M_PI / 360 ) * dist * dot, alpha );
	}
	qglDepthRange( 0.0, 1.0 );

	GL_SetModelviewMatrix( oldModelview );
}
