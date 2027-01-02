/*
===========================================================================
bg_soundalias.c -- sound alias files

A comma separated table: the first row that names the columns "name" and
"file" is the header, every later row is one alias. Columns may be in any
order. Rows starting with # or with an empty first field are comments.
Behaviour follows the retail engine, see docs/sound.md.
===========================================================================
*/
#include <stdlib.h>
#include "bg_soundalias.h"

#define SA_MAX_ENTRIES	16384
#define SA_MAX_COLUMNS	256
#define SA_MAX_FIELDS	8192	// longest row

static soundAlias_t	saEntries[SA_MAX_ENTRIES];
static int			saCount;

typedef enum {
	COL_UNKNOWN, COL_NAME, COL_SEQUENCE, COL_FILE, COL_VOL_MIN, COL_VOL_MAX,
	COL_PITCH_MIN, COL_PITCH_MAX, COL_DIST_MIN, COL_DIST_MAX, COL_CHANNEL,
	COL_TYPE, COL_LOOP, COL_PROBABILITY, COL_LOADSPEC, COL_MASTERSLAVE,
	COL_LOD_MIN, COL_LOD_MAX, COL_COUNT
} saColumn_t;

static const char *columnNames[COL_COUNT] = {
	"", "name", "sequence", "file", "vol_min", "vol_max",
	"pitch_min", "pitch_max", "dist_min", "dist_max", "channel",
	"type", "loop", "probability", "loadspec", "masterslave",
	"lod_min", "lod_max"
};

static const char *channelNames[SA_NUM_CHANNELS] = {
	"auto", "menu", "weapon", "voice", "item", "body", "local", "music",
	"announcer", "shellshock"
};

static int saLoad;

void SA_Clear( void ) {
	saCount = 0;
	saLoad++;
}

int SA_Count( void ) {
	return saCount;
}

// A word of the list, bounded by spaces or the ends
static qboolean SA_HasWord( const char *list, const char *word ) {
	const char	*p;
	int			len = strlen( word );

	for ( p = strstr( list, word ); p; p = strstr( p + 1, word ) ) {
		if ( ( p == list || (unsigned char)p[-1] <= ' ' ) && (unsigned char)p[len] <= ' ' ) {
			return qtrue;
		}
	}
	return qfalse;
}

qboolean SA_LoadspecMatches( const char *loadspec, const char *map, const char *game ) {
	char		list[1024];
	const char	*p;
	qboolean	all = qfalse;

	if ( !loadspec[0] ) {
		return qtrue;
	}
	Q_strncpyz( list, loadspec, sizeof( list ) );
	Q_strlwr( list );

	if ( list[0] == '!' ) {
		// everything but what is listed
		if ( !strcmp( map, "menu" ) && !strstr( list, "menu" ) ) {
			return qfalse;
		}
		p = strstr( list, "all_" );
		if ( p && !strncmp( p, "all_mp", 6 ) ) {
			return qfalse;
		}
		p = strstr( list, "game_" );
		if ( game[0] && p && !strncmp( p + 5, game, strlen( game ) ) ) {
			return qfalse;
		}
		return !SA_HasWord( list + 1, map );
	}

	if ( SA_HasWord( list, map ) ) {
		return qtrue;
	}
	if ( !strcmp( map, "menu" ) && !strstr( list, "menu" ) ) {
		return qfalse;
	}
	p = strstr( list, "all_" );
	if ( p ) {
		if ( strncmp( p, "all_mp", 6 ) ) {
			return qfalse;
		}
		all = qtrue;
	}
	p = strstr( list, "game_" );
	if ( game[0] && p ) {
		return !strncmp( p + 5, game, strlen( game ) );
	}
	return all;
}

// Split the next row into fields, in buffer. Returns the text after the row.
static const char *SA_ReadRow( const char *text, char *buffer, int size, char **fields, int *numFields ) {
	int			used = 0, count = 0;
	qboolean	quoted = qfalse;
	char		c;

	fields[0] = buffer;
	for ( ; *text; text++ ) {
		c = *text;
		if ( quoted ) {
			if ( c == '"' ) {
				if ( text[1] != '"' ) {
					quoted = qfalse;
					continue;
				}
				text++;
			} else if ( c == '\n' ) {
				text++;
				break;	// an unclosed quote ends with its line
			}
		} else if ( c == '"' ) {
			quoted = qtrue;
			continue;
		} else if ( c == '\n' ) {
			text++;
			break;
		} else if ( c == '\r' ) {
			continue;
		} else if ( c == ',' ) {
			if ( count < SA_MAX_COLUMNS - 1 && used < size - 1 ) {
				buffer[used++] = '\0';
				fields[++count] = buffer + used;
			}
			continue;
		}
		if ( used < size - 1 ) {
			buffer[used++] = c;
		}
	}
	buffer[used] = '\0';
	*numFields = count + 1;
	return text;
}

static void SA_Range( float *min, float *max ) {
	float t;

	if ( *min > *max ) {
		t = *min;
		*min = *max;
		*max = t;
	}
}

// set while reading the files beneath Call of Duty: only what it lacks is kept
static qboolean saUpgradesOnly;

static qboolean SA_IsUpgrade( const char *name ) {
	return !Q_stricmpn( name, "step_sprint_", 12 ) || !Q_stricmp( name, "gear_rattle_sprint" )
		|| !Q_stricmp( name, "fatigue_breath" );
}

static void SA_AddRow( const char *fileName, const saColumn_t *columns, int numColumns,
		char **fields, int numFields, const char *map, const char *game ) {
	soundAlias_t	a;
	const char		*loadspec = "";
	qboolean		haveVolMax = qfalse, havePitchMax = qfalse;
	const char		*v;
	int				i, c;

	Com_Memset( &a, 0, sizeof( a ) );
	Q_strncpyz( a.source, fileName, sizeof( a.source ) );
	a.volMin = a.volMax = 1;
	a.pitchMin = a.pitchMax = 1;
	a.distMin = 120;
	a.lodMin = a.lodMax = -1;
	a.probability = 1;
	a.slaveVolume = 1;

	for ( i = 0; i < numColumns && i < numFields; i++ ) {
		v = fields[i];
		if ( !v[0] ) {
			continue;
		}
		switch ( columns[i] ) {
		case COL_NAME:		Q_strncpyz( a.name, v, sizeof( a.name ) ); break;
		case COL_FILE:		Q_strncpyz( a.file, v, sizeof( a.file ) ); break;
		case COL_SEQUENCE:	a.sequence = atoi( v ); break;
		case COL_VOL_MIN:
			a.volMin = atof( v );
			if ( !haveVolMax ) {
				a.volMax = a.volMin;
			}
			break;
		case COL_VOL_MAX:	a.volMax = atof( v ); haveVolMax = qtrue; break;
		case COL_PITCH_MIN:
			a.pitchMin = atof( v );
			if ( !havePitchMax ) {
				a.pitchMax = a.pitchMin;
			}
			break;
		case COL_PITCH_MAX:	a.pitchMax = atof( v ); havePitchMax = qtrue; break;
		case COL_DIST_MIN:	a.distMin = atof( v ); break;
		case COL_DIST_MAX:	a.distMax = atof( v ); break;
		case COL_CHANNEL:
			for ( c = 0; c < SA_NUM_CHANNELS; c++ ) {
				if ( !Q_stricmp( v, channelNames[c] ) ) {
					a.channel = c;
					break;
				}
			}
			if ( c == SA_NUM_CHANNELS ) {
				Com_Printf( "WARNING: %s: unknown sound channel '%s'\n", fileName, v );
			}
			break;
		case COL_TYPE:		a.streamed = !Q_stricmp( v, "streamed" ); break;
		case COL_LOOP:		a.looping = !Q_stricmp( v, "looping" ); break;
		case COL_PROBABILITY:	a.probability = atof( v ); break;
		case COL_LOADSPEC:	loadspec = v; break;
		case COL_MASTERSLAVE:
			// a number makes it a slave; retail's data has typos that give 0
			a.master = !Q_stricmp( v, "master" );
			a.slave = !a.master;
			if ( a.slave ) {
				a.slaveVolume = atof( v );
			}
			break;
		case COL_LOD_MIN:	a.lodMin = atof( v ); break;
		case COL_LOD_MAX:	a.lodMax = atof( v ); break;
		default:			break;
		}
	}

	if ( !a.name[0] || !a.file[0] || ( saUpgradesOnly && !SA_IsUpgrade( a.name ) ) ) {
		return;
	}
	if ( !SA_LoadspecMatches( loadspec, map, game ) ) {
		return;
	}
	SA_Range( &a.volMin, &a.volMax );
	SA_Range( &a.pitchMin, &a.pitchMax );
	if ( a.distMax == 0 ) {
		a.distMax = a.distMin * 5;
	}

	if ( saCount == SA_MAX_ENTRIES ) {
		Com_Printf( "WARNING: %s: too many sound aliases\n", fileName );
		return;
	}
	saEntries[saCount++] = a;
}

void SA_AddFile( const char *fileName, const char *text, const char *map, const char *game ) {
	static char		buffer[SA_MAX_FIELDS];
	char			*fields[SA_MAX_COLUMNS];
	saColumn_t		columns[SA_MAX_COLUMNS];
	int				numColumns = 0;
	int				numFields, i, c;
	qboolean		haveName, haveFile;

	while ( *text ) {
		text = SA_ReadRow( text, buffer, sizeof( buffer ), fields, &numFields );
		if ( !fields[0][0] || fields[0][0] == '#' ) {
			continue;
		}
		if ( numColumns ) {
			SA_AddRow( fileName, columns, numColumns, fields, numFields, map, game );
			continue;
		}
		haveName = haveFile = qfalse;
		for ( i = 0; i < numFields; i++ ) {
			columns[i] = COL_UNKNOWN;
			for ( c = COL_NAME; c < COL_COUNT; c++ ) {
				if ( !Q_stricmp( fields[i], columnNames[c] ) ) {
					columns[i] = c;
					break;
				}
			}
			haveName |= columns[i] == COL_NAME;
			haveFile |= columns[i] == COL_FILE;
		}
		if ( !haveName || !haveFile ) {
			Com_Printf( "WARNING: %s: no 'name' and 'file' columns\n", fileName );
			return;
		}
		numColumns = numFields;
	}
}

// by name, then sequence, then file name with the later file first
static int SA_Compare( const void *pa, const void *pb ) {
	const soundAlias_t	*a = pa, *b = pb;
	int					r = Q_stricmp( a->name, b->name );

	if ( !r ) {
		r = a->sequence - b->sequence;
	}
	if ( !r ) {
		r = Q_stricmp( b->source, a->source );
	}
	return r;
}

void SA_Finish( void ) {
	int i, kept = 0;

	qsort( saEntries, saCount, sizeof( saEntries[0] ), SA_Compare );
	for ( i = 0; i < saCount; i++ ) {
		if ( kept && !Q_stricmp( saEntries[i].name, saEntries[kept - 1].name )
				&& saEntries[i].sequence == saEntries[kept - 1].sequence ) {
			continue;
		}
		saEntries[kept++] = saEntries[i];
	}
	saCount = kept;
}

static soundAlias_t *SA_FindRows( const char *name, int *count ) {
	int low = 0, high = saCount, mid, end;

	// the first row that does not sort before name
	while ( low < high ) {
		mid = ( low + high ) / 2;
		if ( Q_stricmp( saEntries[mid].name, name ) < 0 ) {
			low = mid + 1;
		} else {
			high = mid;
		}
	}
	for ( end = low; end < saCount && !Q_stricmp( saEntries[end].name, name ); end++ ) {
	}
	*count = end - low;
	return end > low ? &saEntries[low] : NULL;
}

const soundAlias_t *SA_Find( const char *name, int *count ) {
	int n;
	soundAlias_t *rows = SA_FindRows( name, &n );

	if ( count ) {
		*count = n;
	}
	return rows;
}

static qboolean SA_InRange( const soundAlias_t *a, float distance ) {
	if ( a->lodMin < 0 ) {
		return qtrue;
	}
	if ( distance < 0 ) {
		return a->lodMin <= 0;
	}
	return distance >= a->lodMin && distance < a->lodMax;
}

// A weighted draw over the rows in range, leaving out those played at skip
static soundAlias_t *SA_Draw( soundAlias_t *rows, int count, float distance, int skip,
		float (*roll)( void ) ) {
	soundAlias_t	*chosen = NULL;
	float			total = 0;
	int				i;

	for ( i = 0; i < count; i++ ) {
		if ( !SA_InRange( &rows[i], distance ) || rows[i].lastPlayed == skip ) {
			continue;
		}
		total += rows[i].probability;
		if ( !chosen || roll() * total < rows[i].probability ) {
			chosen = &rows[i];
		}
	}
	return chosen;
}

const soundAlias_t *SA_Pick( const char *name, float distance, float (*roll)( void ) ) {
	soundAlias_t	*rows, *chosen, *other;
	int				count, i, inRange = 0, newest = 0;

	rows = SA_FindRows( name, &count );
	// only United Offensive has sprint steps
	if ( !count && !Q_stricmpn( name, "step_sprint_", 12 ) ) {
		rows = SA_FindRows( va( "step_run_%s", name + 12 ), &count );
	}
	for ( i = 0; i < count; i++ ) {
		if ( SA_InRange( &rows[i], distance ) ) {
			inRange++;
			if ( rows[i].lastPlayed > newest ) {
				newest = rows[i].lastPlayed;
			}
		}
	}

	chosen = SA_Draw( rows, count, distance, -1, roll );
	if ( !chosen ) {
		return NULL;
	}
	if ( inRange > 2 && newest && chosen->lastPlayed == newest ) {
		other = SA_Draw( rows, count, distance, newest, roll );
		if ( other ) {
			chosen = other;
		}
	}
	chosen->lastPlayed = newest + 1;
	return chosen;
}

static void SA_LoadFile( const char *name, const char *map, const char *game, const saFiles_t *files ) {
	char	path[MAX_QPATH];
	char	*text;

	Com_sprintf( path, sizeof( path ), "soundaliases/%s", name );
	text = files->read( path );
	if ( !text ) {
		Com_Printf( S_COLOR_YELLOW "WARNING: no sound alias file %s\n", path );
		return;
	}
	SA_AddFile( name, text, map, game );
	files->release( text );
}

// United Offensive's sprint sounds, which Call of Duty has no rows for. Without
// that game's files there is nothing to read
static void SA_LoadUpgrades( const char *map, const saFiles_t *files ) {
	static const char	*names[] = { "generic_mp_sound.csv", "surface_gmi_sound.csv",
		"gmi_sound.csv" };
	char				*text;
	int					i;

	saUpgradesOnly = qtrue;
	for ( i = 0; i < ARRAY_LEN( names ); i++ ) {
		text = files->read( va( "soundaliases/%s", names[i] ) );
		if ( text ) {
			SA_AddFile( names[i], text, map, "uo" );
			files->release( text );
		}
	}
	saUpgradesOnly = qfalse;
}

// soundloadspecs/mp/<map>.csv names the alias files a map uses, one a line
void SA_LoadMap( const char *map, const char *game, const saFiles_t *files ) {
	char	path[MAX_QPATH];
	char	name[MAX_QPATH];
	char	*spec, *p;
	int		len;

	SA_Clear();

	Com_sprintf( path, sizeof( path ), "soundloadspecs/mp/%s.csv", map );
	spec = files->read( path );
	if ( !spec ) {
		spec = files->read( "soundloadspecs/mp/default.csv" );
	}
	if ( spec ) {
		for ( p = spec; *p; p += len ) {
			len = strcspn( p, "\r\n" );
			if ( len && *p != '#' && *p != '"' && len < sizeof( name ) ) {
				Q_strncpyz( name, p, len + 1 );
				name[strcspn( name, ", \t" )] = '\0';
				SA_LoadFile( name, map, game, files );
			}
			len += strspn( p + len, "\r\n" );
		}
		files->release( spec );
	} else {
		// Call of Duty without United Offensive has no load specs: read every file
		char	**names;
		int		i, count;

		names = files->list( "soundaliases", ".csv", &count );
		for ( i = 0; i < count; i++ ) {
			SA_LoadFile( names[i], map, game, files );
		}
		files->freeList( names );
	}
	SA_LoadUpgrades( map, files );
	SA_Finish();
}

float SA_Falloff( float distance, float distMin, float distMax ) {
	if ( distance <= distMin ) {
		return 1;
	}
	if ( distance >= distMax ) {
		return 0;
	}
	return 1 - ( distance - distMin ) / ( distMax - distMin );
}

// retail scales every alias volume by 0.8
float SA_Volume( const soundAlias_t *alias, float roll ) {
	return ( alias->volMin + roll * ( alias->volMax - alias->volMin ) ) * 0.8f;
}

float SA_Pitch( const soundAlias_t *alias, float roll ) {
	return alias->pitchMin + roll * ( alias->pitchMax - alias->pitchMin );
}

const soundAlias_t *SA_Loop( soundLoop_t *loop, const char *name, float (*roll)( void ) ) {
	if ( loop->load != saLoad || Q_stricmp( loop->name, name ) ) {
		Q_strncpyz( loop->name, name, sizeof( loop->name ) );
		loop->load = saLoad;
		loop->alias = SA_Pick( name, -1, roll );
		if ( loop->alias ) {
			loop->volume = SA_Volume( loop->alias, roll() );
			loop->pitch = SA_Pitch( loop->alias, roll() );
		}
	}
	return loop->alias;
}
