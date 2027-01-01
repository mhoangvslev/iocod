// Sound aliases: soundaliases/*.csv gives each sound name one or more files and
// how to play them. See docs/sound.md.
#ifndef BG_SOUNDALIAS_H
#define BG_SOUNDALIAS_H

#include "q_shared.h"

typedef enum {
	SA_CHANNEL_AUTO,
	SA_CHANNEL_MENU,
	SA_CHANNEL_WEAPON,
	SA_CHANNEL_VOICE,
	SA_CHANNEL_ITEM,
	SA_CHANNEL_BODY,
	SA_CHANNEL_LOCAL,
	SA_CHANNEL_MUSIC,
	SA_CHANNEL_ANNOUNCER,
	SA_CHANNEL_SHELLSHOCK,
	SA_NUM_CHANNELS
} saChannel_t;

typedef struct soundAlias_s {
	char		name[64];
	char		file[128];		// below sound/
	char		source[64];		// the alias file this row came from
	int			sequence;
	float		volMin, volMax;
	float		pitchMin, pitchMax;
	float		distMin, distMax;	// full volume within distMin, not started beyond distMax
	float		lodMin, lodMax;		// listener distance this row is for, lodMin < 0: any
	float		probability;
	float		slaveVolume;		// volume while a master sound plays
	saChannel_t	channel;
	qboolean	streamed;
	qboolean	looping;
	qboolean	master, slave;
	int			lastPlayed;
} soundAlias_t;

void SA_Clear( void );

// Whether a row's loadspec column includes this map. game is the directory the
// map's BSP is in ("main", "uo"). "menu" is the map name for the menus.
qboolean SA_LoadspecMatches( const char *loadspec, const char *map, const char *game );

// Add the rows of one alias file that belong to this map
void SA_AddFile( const char *fileName, const char *text, const char *map, const char *game );

// The file system as the engine has it, handed in so that tests can fake it
typedef struct {
	// NULL if there is no such file, else its text, to give back to release
	char	*(*read)( const char *path );
	void	(*release)( char *text );
	// the names of the files of a directory with this ending
	char	**(*list)( const char *dir, const char *ext, int *count );
	void	(*freeList)( char **files );
} saFiles_t;

// Clear, add the alias files the map uses and finish
void SA_LoadMap( const char *map, const char *game, const saFiles_t *files );

// Call once after the last SA_AddFile, before looking anything up
void SA_Finish( void );

int SA_Count( void );

// The first row of a name (case does not matter), NULL if there is none.
// The other rows of the name follow it; count, if given, gets their number.
const soundAlias_t *SA_Find( const char *name, int *count );

// One row to play for a listener this far away (negative: distance unknown).
// roll returns a number from 0 up to but not including 1.
const soundAlias_t *SA_Pick( const char *name, float distance, float (*roll)( void ) );

// What one looping sound plays. Zero it before first use.
typedef struct {
	char				name[64];
	const soundAlias_t	*alias;
	int					load;			// which SA_Clear the row belongs to
	float				volume, pitch;
} soundLoop_t;

// The row a loop plays, drawn when the loop starts or its name changes
const soundAlias_t *SA_Loop( soundLoop_t *loop, const char *name, float (*roll)( void ) );

// Gain from distance: 1 up to distMin, falling in a straight line to 0 at distMax
float SA_Falloff( float distance, float distMin, float distMax );

// Volume and pitch of one play, roll from 0 to 1
float SA_Volume( const soundAlias_t *alias, float roll );
float SA_Pitch( const soundAlias_t *alias, float roll );

#endif
