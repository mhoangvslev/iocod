// Stages for stock materials that have no shader script
#include "tr_local.h"

// Materials blended by their texture's alpha, told apart by name alone
qboolean R_ImplicitNameIsBlend( const char *name ) {
	return Q_stristr( name, "decals/" ) || Q_stristr( name, "decal@" ) || Q_stristr( name, "transparents/" )
		// terrain overlays: dirt_blend@riverbank, dirt_blend@roadgutter
		|| Q_stristr( name, "_blend@" );
}

// A blended overlay (decals, glass). lightmaps is indexed by lightmapIndex.
void R_ImplicitBlendStage( shaderStage_t *stage, image_t *image, image_t **lightmaps, int lightmapIndex ) {
	stage->bundle[TB_DIFFUSEMAP].image[0] = image;
	stage->active = qtrue;
	stage->alphaGen = AGEN_SKIP;
	stage->stateBits = GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;

	stage->bundle[TB_DIFFUSEMAP].tcGen = TCGEN_TEXTURE;

	if ( lightmapIndex >= 0 ) {
		// Lit like the wall underneath. The vertex colour of a lightmapped surface
		// carries no light; its alpha still fades the overlay.
		stage->bundle[TB_LIGHTMAP].image[0] = lightmaps[lightmapIndex];
		stage->bundle[TB_LIGHTMAP].isLightmap = qtrue;
		stage->bundle[TB_LIGHTMAP].tcGen = TCGEN_LIGHTMAP;
		stage->rgbGen = CGEN_IDENTITY;
		stage->alphaGen = AGEN_VERTEX;
	} else if ( lightmapIndex == LIGHTMAP_BY_VERTEX ) {
		stage->rgbGen = CGEN_EXACT_VERTEX;
	} else {
		stage->rgbGen = CGEN_IDENTITY_LIGHTING;
	}
}
