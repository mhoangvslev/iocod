// Stages for stock materials that have no shader script
#include "tr_local.h"

// Materials blended by their texture's alpha, told apart by name alone
qboolean R_ImplicitNameIsBlend( const char *name ) {
	return Q_stristr( name, "decals/" ) || Q_stristr( name, "decal@" ) || Q_stristr( name, "transparents/" )
		// terrain overlays: dirt_blend@riverbank, dirt_blend@roadgutter
		|| Q_stristr( name, "_blend@" )
		// vehicle windows: glass_blend_in@, glass_blend_out_broken@
		|| Q_stristr( name, "glass_blend" );
}

// The alpha test of a material cut out by its alpha, 0 if it is not one
unsigned R_ImplicitCutoutTest( const char *name ) {
	// the material type may carry options: foliage_masked_cullnone@...
	if ( !Q_stristr( name, "_masked@" ) && !Q_stristr( name, "_masked_cullnone" )
		&& !Q_stristr( name, "fence" ) && !Q_stristr( name, "wiremesh" ) && !Q_stristr( name, "barbed" )
		&& !Q_stristr( name, "foliage_detail@" ) ) {
		return 0;
	}
	// CoD foliage images store the mask inverted: leaves are alpha 0, the
	// empty part of the card is about 0.86
	return Q_stristr( name, "foliage_masked" ) || Q_stristr( name, "foliage_detail@" )
		? GLS_ATEST_LT_80 : GLS_ATEST_GE_80;
}

// A prop that only casts a shadow when the map is compiled
qboolean R_IsShadowCasterModel( const char *name ) {
	return !Q_stricmpn( name, "xmodel/shadow_", 14 );
}

// A blended overlay (decals, glass). lightmaps is indexed by lightmapIndex.
void R_ImplicitBlendStage( shaderStage_t *stage, image_t *image, image_t **lightmaps, int lightmapIndex ) {
	stage->bundle[TB_DIFFUSEMAP].image[0] = image;
	stage->active = qtrue;
	stage->alphaGen = AGEN_SKIP;
	stage->stateBits = GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;

	stage->bundle[TB_DIFFUSEMAP].tcGen = TCGEN_TEXTURE;

	if ( lightmapIndex >= 0 ) {
		// Lit and tinted like the wall underneath; the vertex alpha fades the overlay
		stage->bundle[TB_LIGHTMAP].image[0] = lightmaps[lightmapIndex];
		stage->bundle[TB_LIGHTMAP].isLightmap = qtrue;
		stage->bundle[TB_LIGHTMAP].tcGen = TCGEN_LIGHTMAP;
		stage->rgbGen = CGEN_EXACT_VERTEX;
		stage->alphaGen = AGEN_VERTEX;
	} else if ( lightmapIndex == LIGHTMAP_BY_VERTEX ) {
		stage->rgbGen = CGEN_EXACT_VERTEX;
	} else {
		stage->rgbGen = CGEN_IDENTITY_LIGHTING;
	}
}

// A solid lightmapped surface: the lightmap, then the texture on top of it
void R_ImplicitLightmapStages( shaderStage_t *stages, image_t *image, image_t *lightmap ) {
	stages[0].bundle[TB_DIFFUSEMAP].image[0] = lightmap;
	stages[0].bundle[TB_DIFFUSEMAP].isLightmap = qtrue;
	stages[0].active = qtrue;
	stages[0].rgbGen = CGEN_IDENTITY;	// lightmaps are scaled on creation for identitylight
	stages[0].stateBits = GLS_DEFAULT;

	stages[1].bundle[TB_DIFFUSEMAP].image[0] = image;
	stages[1].active = qtrue;
	stages[1].rgbGen = CGEN_EXACT_VERTEX;	// the map's tint, as in stock
	stages[1].alphaGen = AGEN_SKIP;
	stages[1].stateBits |= GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO;
}

// A model skin is lit per vertex whatever its script asks for, as in stock. The
// exception is a material type (shadertypes/model/<type>.stype, typeText) that is
// drawn full bright: the shades of lit lamps.
void R_SkinStages( shaderStage_t *stages, const char *typeText ) {
	qboolean fullBright = typeText && Q_stristr( typeText, "identityLighting" )
		&& !Q_stristr( typeText, "lightingDiffuse" );
	int stage;

	for ( stage = 0; stage < MAX_SHADER_STAGES && stages[stage].active; stage++ ) {
		stages[stage].rgbGen = fullBright ? CGEN_IDENTITY_LIGHTING : CGEN_EXACT_VERTEX;
		if ( stages[stage].alphaGen == AGEN_IDENTITY ) {
			stages[stage].alphaGen = AGEN_SKIP;
		}
	}
}
