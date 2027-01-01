// "nextbundle" in a shader stage: the stock overlays are lit through it
#include "test.h"
#include "../code/renderercommon/tr_nextbundle.h"

static qboolean Parse( const char *stage, const char *after ) {
	char     *p = (char *)stage;
	qboolean  lit = R_ParseNextBundle( &p );

	CHECK( !strcmp( COM_ParseExt( &p, qtrue ), after ) );
	return lit;
}

int main( void ) {
	CHECK( Parse( "\n map $lightmap\n }\n next", "next" ) );
	CHECK( Parse( "\n map $LIGHTMAP\n blendFunc filter\n }\n next", "next" ) );
	CHECK( !Parse( "\n map textures/water.jpg\n tcMod scroll 1 1\n }\n next", "next" ) );
	CHECK( !Parse( "\n map $dlight\n blendFunc filter\n }\n next", "next" ) );
	CHECK( !Parse( "\n }\n next", "next" ) );
	return TEST_RESULT();
}
