// A stock material without a shader script, blended because of its name (a decal)
#include "../code/renderergl2/tr_local.h"
#include "test.h"

int main( void ) {
	static image_t image, lightmap;
	static image_t *lightmaps[2] = { NULL, &lightmap };
	static shaderStage_t stage;

	// on a lightmapped wall: lit by the lightmap like the wall, and tinted by the
	// vertex colour like it
	R_ImplicitBlendStage( &stage, &image, lightmaps, 1 );
	CHECK( stage.active );
	CHECK( stage.bundle[TB_DIFFUSEMAP].image[0] == &image );
	CHECK( stage.bundle[TB_LIGHTMAP].image[0] == &lightmap );
	CHECK( stage.bundle[TB_LIGHTMAP].isLightmap );
	CHECK( stage.bundle[TB_LIGHTMAP].tcGen == TCGEN_LIGHTMAP );
	CHECK( stage.bundle[TB_DIFFUSEMAP].tcGen == TCGEN_TEXTURE );
	CHECK( stage.rgbGen == CGEN_EXACT_VERTEX );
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

	// the car windows on mp_carentan are model skins with see-through glass
	CHECK( R_ImplicitNameIsBlend( "skins/glass_blend_in_broken@civcar_windows" ) );
	CHECK( R_ImplicitNameIsBlend( "skins/glass_blend_out@ford" ) );
	// cut-out materials. Foliage keeps its mask inverted: leaves are alpha 0
	CHECK( R_ImplicitCutoutTest( "skins/foliage_detail@grassblades" ) == GLS_ATEST_LT_80 );
	CHECK( R_ImplicitCutoutTest( "skins/foliage_masked@pine" ) == GLS_ATEST_LT_80 );
	CHECK( R_ImplicitCutoutTest( "textures/common/metal_masked@grate" ) == GLS_ATEST_GE_80 );
	CHECK( R_ImplicitCutoutTest( "textures/france/fence_wood" ) == GLS_ATEST_GE_80 );
	CHECK( R_ImplicitCutoutTest( "textures/ardennes/terrain/snow@road_bastogne2" ) == 0 );

	// shadow models stand inside the visible tree and are only there to cast its
	// shadow into the lightmap
	CHECK( R_IsShadowCasterModel( "xmodel/shadow_tree_wintertree2" ) );
	CHECK( !R_IsShadowCasterModel( "xmodel/tree_wintertree2" ) );

	// solid ground and walls: stock darkens them by the vertex colour too, or the
	// snow at the south spawn of mp_foy ends in a step against its overlay
	static shaderStage_t wall[2];
	R_ImplicitLightmapStages( wall, &image, &lightmap );
	CHECK( wall[0].active && wall[0].bundle[TB_DIFFUSEMAP].image[0] == &lightmap );
	CHECK( wall[0].bundle[TB_DIFFUSEMAP].isLightmap );
	CHECK( wall[0].rgbGen == CGEN_IDENTITY );
	CHECK( wall[1].active && wall[1].bundle[TB_DIFFUSEMAP].image[0] == &image );
	CHECK( wall[1].rgbGen == CGEN_EXACT_VERTEX );
	CHECK( wall[1].alphaGen == AGEN_SKIP );
	CHECK( wall[1].stateBits == ( GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO ) );
	return TEST_RESULT();
}
