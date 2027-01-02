#ifndef G_SCR_MATH_H
#define G_SCR_MATH_H

#include "../thirdparty/libgsc/include/gsc.h"

// What the script VM gets. The compile memory is taken out of the main block,
// so what is left for threads is the difference. The largest stock level
// scripts need more than 16 MB to compile.
#define G_SCR_MAIN_MEMORY	( 240 * 1024 * 1024 )
#define G_SCR_TEMP_MEMORY	( 64 * 1024 * 1024 )
#define G_SCR_STRING_MEMORY	( 8 * 1024 * 1024 )
#define G_SCR_MAX_THREADS	1024	// ~70 KB each; mp_foy needs over 128

// vector, trigonometry and random builtins, and the AI list while no AI exists
void G_Scr_RegisterMath( gsc_Context *ctx );

#endif
