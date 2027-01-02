// game[] and pers[] as text, so that they outlive the script context:
// {4:namei5;...} with i integer, f float, v vector, s string, { } array
#include <stdio.h>
#include <stdlib.h>

#include "../qcommon/q_shared.h"
#include "g_scr_persist.h"

#define MAX_PERSIST_DEPTH 8

typedef struct {
	char *out;
	int size, len;
	qboolean full;
} persistOut_t;

static void Put( persistOut_t *p, const char *text, int len ) {
	if ( p->full || p->len + len >= p->size ) {
		p->full = qtrue;
		return;
	}
	memcpy( p->out + p->len, text, len );
	p->len += len;
	p->out[p->len] = '\0';
}

static void PutString( persistOut_t *p, const char *text ) {
	char head[16];
	int len = strlen( text );

	Put( p, head, Com_sprintf( head, sizeof( head ), "%i:", len ) );
	Put( p, text, len );
}

// entities, HUD elements and the like are tagged "#...": they die with the round
static qboolean IsData( gsc_Context *ctx, int obj ) {
	const char *tag = gsc_object_get_tag( ctx, obj );

	return !tag || tag[0] != '#';
}

static void SaveObject( gsc_Context *ctx, int obj, persistOut_t *p, int depth ) {
	const char *name;
	int i;

	Put( p, "{", 1 );
	for ( i = 0; ( name = gsc_object_field_name( ctx, obj, i ) ) != NULL; i++ ) {
		char buf[64];
		int type, value;

		gsc_object_get_field( ctx, obj, name );
		value = gsc_top( ctx ) - 1;
		type = gsc_type( ctx, -1 );
		if ( type == GSC_TYPE_INTEGER || type == GSC_TYPE_BOOLEAN ) {
			PutString( p, name );
			Put( p, buf, Com_sprintf( buf, sizeof( buf ), "i%lld;", (long long)gsc_to_int( ctx, -1 ) ) );
		} else if ( type == GSC_TYPE_FLOAT ) {
			PutString( p, name );
			Put( p, buf, Com_sprintf( buf, sizeof( buf ), "f%.9g;", gsc_to_float( ctx, -1 ) ) );
		} else if ( type == GSC_TYPE_VECTOR ) {
			PutString( p, name );
			Put( p, "v", 1 );
			PutString( p, gsc_to_string( ctx, -1 ) );
		} else if ( type == GSC_TYPE_STRING || type == GSC_TYPE_INTERNED_STRING ) {
			PutString( p, name );
			Put( p, "s", 1 );
			PutString( p, gsc_to_string( ctx, -1 ) );
		} else if ( type == GSC_TYPE_OBJECT && IsData( ctx, value ) && depth < MAX_PERSIST_DEPTH ) {
			PutString( p, name );
			SaveObject( ctx, value, p, depth + 1 );
		}
		gsc_pop( ctx, 1 );
	}
	Put( p, "}", 1 );
}

qboolean G_ScrPersist_Save( gsc_Context *ctx, int obj, char *out, int size ) {
	persistOut_t p = { out, size, 0, qfalse };

	if ( size > 0 ) {
		out[0] = '\0';
	}
	SaveObject( ctx, obj, &p, 0 );
	return !p.full;
}

// "<length>:<bytes>" into a terminated copy; NULL if the text is not that
static char *GetString( const char **text ) {
	char *end, *copy;
	long len = strtol( *text, &end, 10 );

	if ( end == *text || *end != ':' || len < 0 || len > (long)strlen( end + 1 ) ) {
		return NULL;
	}
	copy = malloc( len + 1 );
	if ( copy ) {
		memcpy( copy, end + 1, len );
		copy[len] = '\0';
		*text = end + 1 + len;
	}
	return copy;
}

static qboolean LoadObject( gsc_Context *ctx, int obj, const char **text, int depth ) {
	if ( **text != '{' || depth > MAX_PERSIST_DEPTH ) {
		return qfalse;
	}
	( *text )++;
	while ( **text != '}' ) {
		char *name = GetString( text );
		qboolean ok = qtrue;
		char type;

		if ( !name ) {
			return qfalse;
		}
		type = **text;
		if ( type == '{' ) {
			gsc_add_object( ctx );
			ok = LoadObject( ctx, gsc_top( ctx ) - 1, text, depth + 1 );
		} else {
			( *text )++;
			if ( type == 'i' ) {
				gsc_add_int( ctx, strtoll( *text, (char **)text, 10 ) );
				ok = *( *text )++ == ';';
			} else if ( type == 'f' ) {
				gsc_add_float( ctx, strtod( *text, (char **)text ) );
				ok = *( *text )++ == ';';
			} else {
				char *value = GetString( text );
				vec3_t v;

				if ( value && type == 's' ) {
					gsc_add_string( ctx, value );
				} else if ( value && type == 'v' && sscanf( value, "(%f, %f, %f)", &v[0], &v[1], &v[2] ) == 3 ) {
					gsc_add_vec3( ctx, v );
				} else {
					ok = qfalse;
					gsc_add_int( ctx, 0 );
				}
				free( value );
			}
		}
		gsc_object_set_field( ctx, obj, name );
		free( name );
		if ( !ok ) {
			return qfalse;
		}
	}
	( *text )++;
	return qtrue;
}

void G_ScrPersist_Load( gsc_Context *ctx, int obj, const char *text ) {
	LoadObject( ctx, obj, &text, 0 );
}

qboolean G_ScrPersist_Append( char *all, int size, int slot, const char *block ) {
	char head[32];
	int used = strlen( all );
	int len = strlen( block );
	int headLen = Com_sprintf( head, sizeof( head ), "%i %i:", slot, len );

	if ( used + headLen + len >= size ) {
		return qfalse;
	}
	memcpy( all + used, head, headLen );
	memcpy( all + used + headLen, block, len + 1 );
	return qtrue;
}

qboolean G_ScrPersist_Find( const char *all, int slot, char *out, int size ) {
	while ( *all ) {
		char *end;
		long at = strtol( all, &end, 10 );
		long len;

		if ( *end != ' ' ) {
			break;
		}
		len = strtol( end + 1, &end, 10 );
		if ( *end != ':' || len < 0 || len > (long)strlen( end + 1 ) ) {
			break;
		}
		if ( at == slot && len < size ) {
			memcpy( out, end + 1, len );
			out[len] = '\0';
			return qtrue;
		}
		all = end + 1 + len;
	}
	return qfalse;
}
