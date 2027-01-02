// A stock material without a shader script, blended because of its name (a decal)
#include "../code/renderergl2/tr_local.h"
#include "test.h"

int main( void ) {
	static image_t image, lightmap;
	static image_t *lightmaps[2] = { NULL, &lightmap };
	static shaderStage_t stage;

	// on a lightmapped wall: lit by the lightmap like the wall, not by the
	// vertex colour, which is full white there
	R_ImplicitBlendStage( &stage, &image, lightmaps, 1 );
	CHECK( stage.active );
	CHECK( stage.bundle[TB_DIFFUSEMAP].image[0] == &image );
	CHECK( stage.bundle[TB_LIGHTMAP].image[0] == &lightmap );
	CHECK( stage.bundle[TB_LIGHTMAP].isLightmap );
	CHECK( stage.bundle[TB_LIGHTMAP].tcGen == TCGEN_LIGHTMAP );
	CHECK( stage.bundle[TB_DIFFUSEMAP].tcGen == TCGEN_TEXTURE );
	CHECK( stage.rgbGen == CGEN_IDENTITY );
	// the vertex alpha still fades overlays, as before
	CHECK( stage.alphaGen == AGEN_VERTEX );
	CHECK( stage.stateBits == ( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA ) );

	// lit by vertex colour
	memset( &stage, 0, sizeof( stage ) );
	R_ImplicitBlendStage( &stage, &image, lightmaps, LIGHTMAP_BY_VERTEX );
	CHECK( !stage.bundle[TB_LIGHTMAP].isLightmap );
	CHECK( stage.rgbGen == CGEN_EXACT_VERTEX );
	CHECK( stage.alphaGen == AGEN_SKIP );

	// fullbright
	memset( &stage, 0, sizeof( stage ) );
	R_ImplicitBlendStage( &stage, &image, lightmaps, LIGHTMAP_WHITEIMAGE );
	CHECK( !stage.bundle[TB_LIGHTMAP].isLightmap );
	CHECK( stage.rgbGen == CGEN_IDENTITY_LIGHTING );

	// which names are blended. The snow parts of the river banks and road gutters
	// on mp_foy are alpha 0, so those are overlays too
	CHECK( R_ImplicitNameIsBlend( "textures/ardennes/terrain/dirt_blend@riverbank_foy" ) );
	CHECK( R_ImplicitNameIsBlend( "textures/ardennes/terrain/dirt_blend@roadgutter_b2" ) );
	CHECK( R_ImplicitNameIsBlend( "textures/decals/decal@walltrim" ) );
	CHECK( R_ImplicitNameIsBlend( "textures/france/decals/crack" ) );
	CHECK( R_ImplicitNameIsBlend( "textures/transparents/glass" ) );
	CHECK( !R_ImplicitNameIsBlend( "textures/ardennes/terrain/snow@road_bastogne2" ) );

	// a model skin is lit by the map, whatever its script asks for
	memset( &stage, 0, sizeof( stage ) );
	stage.active = qtrue;
	stage.alphaGen = AGEN_IDENTITY;
	R_SkinStages( &stage, NULL );
	CHECK( stage.rgbGen == CGEN_EXACT_VERTEX );
	CHECK( stage.alphaGen == AGEN_SKIP );
	R_SkinStages( &stage, "{ { map $texturename rgbGen lightingDiffuse } }" );
	CHECK( stage.rgbGen == CGEN_EXACT_VERTEX );

	// unless its material type is a lamp: those are full bright
	R_SkinStages( &stage, "{ { map $texturename rgbGen identityLighting } }" );
	CHECK( stage.rgbGen == CGEN_IDENTITY_LIGHTING );
	return TEST_RESULT();
}
