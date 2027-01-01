#include "q_shared.h"
#include "fs_gamedir.h"

/*
Returns the entry that names dir, preferring the exact spelling, or dir itself
if there is none.
*/
const char *FS_MatchGameDir( char **entries, int numEntries, const char *dir ) {
	const char	*match = NULL;
	int			i;

	for ( i = 0; i < numEntries; i++ ) {
		if ( !strcmp( entries[i], dir ) ) {
			return entries[i];
		}
		if ( !match && !Q_stricmp( entries[i], dir ) ) {
			match = entries[i];
		}
	}
	return match ? match : dir;
}
