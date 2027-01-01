#include "tr_nextbundle.h"

qboolean R_ParseNextBundle( char **text ) {
	qboolean lightmap = qfalse;
	int      depth = 0;

	while ( 1 ) {
		char *token = COM_ParseExt( text, qtrue );

		if ( !token[0] ) {
			break;
		}
		if ( token[0] == '{' ) {
			depth++;
		} else if ( token[0] == '}' ) {
			if ( depth-- == 0 ) {
				break;
			}
		} else if ( !Q_stricmp( token, "$lightmap" ) ) {
			lightmap = qtrue;
		}
	}
	return lightmap;
}
