// CoD shader stages give their second texture unit after "nextbundle"
#ifndef TR_NEXTBUNDLE_H
#define TR_NEXTBUNDLE_H

#include "../qcommon/q_shared.h"

// Reads the rest of a stage after "nextbundle", its closing brace included.
// True if the second unit is the lightmap.
qboolean R_ParseNextBundle( char **text );

#endif
