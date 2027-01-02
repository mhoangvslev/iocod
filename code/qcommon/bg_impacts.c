#include "bg_impacts.h"

// bits 20 to 24 of surfaceFlags, from 1 up
static const char *surfaceNames[] = {
	"bark", "brick", "carpet", "cloth", "concrete", "dirt", "flesh", "foliage",
	"glass", "grass", "gravel", "ice", "metal", "mud", "paper", "plaster",
	"rock", "sand", "snow", "water", "wood", "asphalt"
};

static impact_t *Find( const impactTable_t *table, const char *type, const char *surface ) {
	int		i;

	for ( i = 0; i < table->count; i++ ) {
		const impact_t *entry = &table->entries[i];

		if ( !Q_stricmp( entry->type, type ) && !Q_stricmp( entry->surface, surface ) ) {
			return (impact_t *)entry;
		}
	}
	return NULL;
}

// the next comma separated field of a line, without spaces around it
static void Field( const char **line, const char *end, char *out, int size ) {
	const char	*from = *line, *to;
	int			len;

	for ( to = from; to < end && *to != ','; to++ ) {
	}
	*line = to < end ? to + 1 : end;
	while ( from < to && (unsigned char)*from <= ' ' ) {
		from++;
	}
	while ( to > from && (unsigned char)to[-1] <= ' ' ) {
		to--;
	}
	len = (int)( to - from );
	if ( len > size - 1 ) {
		len = size - 1;
	}
	memcpy( out, from, len );
	out[len] = 0;
}

void BG_ImpactExplodeType( char *out, int size, const char *projExplosionType ) {
	// the two types UO's tables name differently
	if ( !Q_stricmp( projExplosionType, "smoke" ) ) {
		Q_strncpyz( out, "smoke_grenade_explode", size );
	} else if ( !Q_stricmp( projExplosionType, "molotov" ) ) {
		Q_strncpyz( out, "molotov_explode_normal", size );
	} else {
		Com_sprintf( out, size, "%s_explode", projExplosionType );
	}
}

void BG_ParseImpacts( const char *text, impactTable_t *table ) {
	while ( *text ) {
		const char	*end = text + strcspn( text, "\n" );
		const char	*line = text;
		impact_t	row, *entry;
		char		*c;

		text = *end ? end + 1 : end;
		if ( *line == '#' || *line == '"' ) {
			continue;
		}
		Field( &line, end, row.type, sizeof( row.type ) );
		Field( &line, end, row.surface, sizeof( row.surface ) );
		Field( &line, end, row.effect, sizeof( row.effect ) );
		if ( !row.type[0] || !row.surface[0] ) {
			continue;
		}
		for ( c = row.effect; *c; c++ ) {
			if ( *c == '\\' ) {
				*c = '/';
			}
		}
		entry = Find( table, row.type, row.surface );
		if ( !entry ) {
			if ( table->count >= MAX_IMPACTS ) {
				continue;
			}
			entry = &table->entries[table->count++];
		}
		*entry = row;
	}
}

const char *BG_ImpactEffect( const impactTable_t *table, const char *type, int surfaceFlags ) {
	int				surface = ( surfaceFlags >> 20 ) & 31;
	const impact_t	*entry = NULL;

	if ( surface >= 1 && surface <= ARRAY_LEN( surfaceNames ) ) {
		entry = Find( table, type, surfaceNames[surface - 1] );
	}
	if ( !entry ) {
		entry = Find( table, type, "default" );
	}
	return entry && entry->effect[0] ? entry->effect : NULL;
}

const char *BG_SurfaceName( int surfaceFlags ) {
	int	surface = ( surfaceFlags >> 20 ) & 31;

	return surface >= 1 && surface <= ARRAY_LEN( surfaceNames ) ?
		surfaceNames[surface - 1] : "default";
}

qboolean BG_BlastFallback( char *out, int size, const char *alias ) {
	const char	*surface = strstr( alias, "_explode_" );

	if ( !surface || !strcmp( surface, "_explode_default" ) ) {
		return qfalse;
	}
	Com_sprintf( out, size, "%.*s_explode_default", (int)( surface - alias ), alias );
	return qtrue;
}
