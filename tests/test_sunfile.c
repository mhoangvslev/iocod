// The .sun file of a Call of Duty sky and the rules the stock game applies to it
#include <math.h>
#include "test.h"
#include "../code/renderercommon/tr_sunfile.h"

#define NEAR(a, b) (fabs((a) - (b)) < 0.001)

static const char *file =
	"r_sunsprite_shader \"gfx/sun/test\"\n"
	"r_sunsprite_size \"16\"\n"
	"r_sunflare_shader \"gfx/sun/test_flare\"\n"
	"r_sunflare_min_size \"100\"\n"
	"r_sunflare_min_angle \"60\"\n"
	"r_sunflare_max_size \"800\"\n"
	"r_sunflare_max_angle \"0\"\n"
	"r_sunflare_max_alpha \"0.5\"\n"
	"r_sunflare_fadein \"1\"\n"
	"r_sunflare_fadeout \"2\"\n"
	"r_sunblind_max_darken \".3\"\n"
	"r_sunglare_max_lighten \".1\"\n";

int main( void ) {
	sunFile_t sun;
	float     size, alpha;

	CHECK( !SunFile_Parse( "", &sun ) );
	CHECK( SunFile_Parse( file, &sun ) );
	CHECK( !strcmp( sun.spriteShader, "gfx/sun/test" ) );
	CHECK( !strcmp( sun.flareShader, "gfx/sun/test_flare" ) );
	CHECK( sun.spriteSize == 16 && sun.flareMaxSize == 800 );
	CHECK( NEAR( sun.blindMaxDarken, 0.3f ) && NEAR( sun.glareMaxLighten, 0.1f ) );

	// 60 degrees is cosine 0.5, 0 degrees is 1
	CHECK( SunFile_Ramp( 0.4f, 60, 0 ) == 0 );
	CHECK( NEAR( SunFile_Ramp( 0.75f, 60, 0 ), 0.5f ) );
	CHECK( SunFile_Ramp( 1.0f, 60, 0 ) == 1 );

	SunFile_Flare( &sun, 0.4f, &size, &alpha );
	CHECK( alpha == 0 );
	SunFile_Flare( &sun, 0.75f, &size, &alpha );
	CHECK( NEAR( size, ( 100 + 800 * 0.5f ) * 0.5f ) && NEAR( alpha, 0.25f ) );

	CHECK( NEAR( SunFile_Fade( 0, 1, 1, 2, 250 ), 0.25f ) );
	CHECK( NEAR( SunFile_Fade( 1, 0, 1, 2, 500 ), 0.75f ) );
	CHECK( SunFile_Fade( 0.9f, 1, 1, 2, 500 ) == 1 );
	CHECK( SunFile_Fade( 0.1f, 0, 1, 2, 500 ) == 0 );
	CHECK( SunFile_Fade( 0, 1, 0, 0, 16 ) == 1 );

	CHECK( NEAR( SunFile_SpriteTan( &sun ), 0.020977f ) );

	return TEST_RESULT();
}
