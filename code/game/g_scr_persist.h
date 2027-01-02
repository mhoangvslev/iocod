// What map_restart(true) keeps for the next round: game[] and each player's pers[]
#include "../thirdparty/libgsc/include/gsc.h"

// Writes the fields of the object at obj (a stack index) into out. Numbers, strings,
// vectors and arrays are kept; entities, HUD elements and functions are not.
// False if it does not fit.
qboolean G_ScrPersist_Save( gsc_Context *ctx, int obj, char *out, int size );
// Sets the saved fields on the object at obj, over what it has
void G_ScrPersist_Load( gsc_Context *ctx, int obj, const char *text );
// A block per slot (-1 for game[], else the client number) in one text
qboolean G_ScrPersist_Append( char *all, int size, int slot, const char *block );
qboolean G_ScrPersist_Find( const char *all, int slot, char *out, int size );
