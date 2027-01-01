// Reader for the effect files (fx/*.efx) of Call of Duty. Format: docs/effects.md
#include <stddef.h>
#include "bg_efx.h"

#define MAX_VALUES	6

typedef struct {
	const char	*name;
	int			value;
} efxName_t;

static const efxName_t types[] = {
	{ "particle", EFX_PARTICLE }, { "line", EFX_LINE }, { "tail", EFX_TAIL },
	{ "cylinder", EFX_CYLINDER }, { "emitter", EFX_EMITTER },
	{ "orientedparticle", EFX_ORIENTEDPARTICLE }, { "decal", EFX_DECAL }, { "light", EFX_LIGHT },
	{ "fxrunner", EFX_FXRUNNER }, { "sound", EFX_SOUND }, { "camerashake", EFX_CAMERASHAKE },
	{ NULL, 0 }
};

static const efxName_t primFlags[] = {
	{ "usealpha", EFXF_USEALPHA }, { "usephysics", EFXF_USEPHYSICS },
	{ "expensivephysics", EFXF_EXPENSIVEPHYSICS }, { "relative", EFXF_RELATIVE },
	{ "usemodel", EFXF_USEMODEL }, { "impactkills", EFXF_IMPACTKILLS },
	{ "setshadertime", EFXF_SETSHADERTIME }, { "emitfx", EFXF_EMITFX },
	{ "deathfx", EFXF_DEATHFX }, { "impactfx", EFXF_IMPACTFX }, { "depthhack", EFXF_DEPTHHACK },
	{ "clamprotation", EFXF_CLAMPROTATION }, { "clampvelocity", EFXF_CLAMPVELOCITY },
	{ "clampvelocityx", EFXF_CLAMPVELOCITYX }, { "clampvelocityy", EFXF_CLAMPVELOCITYY },
	{ "clampvelocityz", EFXF_CLAMPVELOCITYZ }, { "continuallighting", EFXF_CONTINUALLIGHTING },
	{ NULL, 0 }
};

static const efxName_t spawnFlagNames[] = {
	{ "evendistribution", EFXS_EVENDISTRIBUTION },
	{ "rgbcomponentinterpolation", EFXS_RGBCOMPONENTLERP },
	{ "absolutevel", EFXS_ABSOLUTEVEL }, { "absoluteaccel", EFXS_ABSOLUTEACCEL },
	{ "orgoncylinder", EFXS_ORGONCYLINDER }, { "orgonsphere", EFXS_ORGONSPHERE },
	{ "axisfromsphere", EFXS_AXISFROMSPHERE }, { "cheaporgcalc", EFXS_CHEAPORGCALC },
	{ "affectedbywind", EFXS_AFFECTEDBYWIND }, { "randrotaroundfwd", EFXS_ROTAROUNDFWD },
	{ "oppositerotation", EFXS_OPPOSITEROTATION }, { "oppositeaccel", EFXS_OPPOSITEACCEL },
	{ NULL, 0 }
};

static const efxName_t curveFlags[] = {
	{ "linear", EFXC_LINEAR }, { "nonlinear", EFXC_NONLINEAR }, { "wave", EFXC_WAVE },
	{ "random", EFXC_RANDOM }, { "clamp", EFXC_CLAMP },
	{ NULL, 0 }
};

static const efxName_t lists[] = {
	{ "shaders", EFXL_SHADERS }, { "models", EFXL_MODELS }, { "sounds", EFXL_SOUNDS },
	{ "playfx", EFXL_PLAYFX }, { "emitfx", EFXL_EMITFX }, { "impactfx", EFXL_IMPACTFX },
	{ "deathfx", EFXL_DEATHFX },
	{ NULL, 0 }
};

typedef struct {
	const char	*name;
	size_t		offset;
} efxField_t;

#define FIELD(name, member) { name, offsetof( efxPrim_t, member ) }

static const efxField_t ranges[] = {
	FIELD( "count", count ), FIELD( "life", life ), FIELD( "delay", delay ),
	FIELD( "cullrange", cullRange ), FIELD( "radius", radius ), FIELD( "height", height ),
	FIELD( "rotation", rotation ), FIELD( "rotationdelta", rotationDelta ),
	FIELD( "gravity", gravity ), FIELD( "bounce", bounce ), FIELD( "density", density ),
	FIELD( "variance", variance ), FIELD( "intensity", intensity ), FIELD( "wind", wind ),
	FIELD( "rotationaccel", rotationAccel ), FIELD( "rotationclamp", rotationClamp ),
	FIELD( "nonuniformscale", nonUniformScale ),
	{ NULL, 0 }
};

static const efxField_t vectors[] = {
	FIELD( "origin", origin ), FIELD( "origin2", origin2 ), FIELD( "velocity", velocity ),
	FIELD( "acceleration", acceleration ), FIELD( "angle", angle ),
	FIELD( "angledelta", angleDelta ), FIELD( "velocityclamp", velocityClamp ),
	{ NULL, 0 }
};

static const efxField_t curves[] = {
	FIELD( "alpha", alpha ), FIELD( "size", size ), FIELD( "size2", size2 ),
	FIELD( "length", length ),
	{ NULL, 0 }
};

// one line of the file, or the opening of a block or list
typedef struct {
	char	key[EFX_NAME_LEN];
	char	values[MAX_VALUES][EFX_NAME_LEN];
	int		numValues;		// can be more than were kept
	char	opens;			// '{', '[' or 0
} efxLine_t;

static const efxName_t *FindName( const efxName_t *table, const char *name ) {
	for ( ; table->name; table++ ) {
		if ( !Q_stricmp( table->name, name ) ) {
			return table;
		}
	}
	return NULL;
}

static const efxField_t *FindField( const efxField_t *table, const char *name ) {
	for ( ; table->name; table++ ) {
		if ( !Q_stricmp( table->name, name ) ) {
			return table;
		}
	}
	return NULL;
}

// False at the end of the text. A line holding only "}" or "]" comes back as its key.
static qboolean ReadLine( char **text, efxLine_t *line ) {
	char	*token, *next;

	memset( line, 0, sizeof( *line ) );
	token = COM_ParseExt( text, qtrue );
	if ( !token[0] ) {
		return qfalse;
	}
	Q_strncpyz( line->key, token, sizeof( line->key ) );

	while ( ( token = COM_ParseExt( text, qfalse ) )[0] ) {
		if ( line->numValues < MAX_VALUES ) {
			Q_strncpyz( line->values[line->numValues], token, sizeof( line->values[0] ) );
		}
		line->numValues++;
	}

	if ( !line->numValues ) {
		next = *text;
		if ( next ) {
			token = COM_ParseExt( &next, qtrue );
			if ( !strcmp( token, "{" ) || !strcmp( token, "[" ) ) {
				line->opens = token[0];
				*text = next;
			}
		}
	}
	return qtrue;
}

// Reads past the end of a block or list that has just been opened
static void SkipNested( char **text ) {
	int		depth = 1;
	char	*token;

	while ( depth && ( token = COM_ParseExt( text, qtrue ) )[0] ) {
		if ( !strcmp( token, "{" ) || !strcmp( token, "[" ) ) {
			depth++;
		} else if ( !strcmp( token, "}" ) || !strcmp( token, "]" ) ) {
			depth--;
		}
	}
}

static int ParseFlags( const efxLine_t *line, const efxName_t *table, efxEffect_t *effect ) {
	const efxName_t	*name;
	int				i, flags = 0;

	for ( i = 0; i < line->numValues && i < MAX_VALUES; i++ ) {
		name = FindName( table, line->values[i] );
		if ( name ) {
			flags |= name->value;
		} else {
			effect->numSkipped++;
		}
	}
	return flags;
}

// "a" is that value, "a b" is a value between the two
static void ParseRange( const efxLine_t *line, efxRange_t *range, efxEffect_t *effect ) {
	if ( line->numValues < 1 || line->numValues > 2 ) {
		effect->numSkipped++;
		return;
	}
	range->min = atof( line->values[0] );
	range->max = line->numValues == 2 ? atof( line->values[1] ) : range->min;
	range->set = qtrue;
}

// three numbers are one vector, six are the two ends of a range
static void ParseVector( const efxLine_t *line, efxVecRange_t *range, efxEffect_t *effect ) {
	int		i, second;

	if ( line->numValues != 3 && line->numValues != 6 ) {
		effect->numSkipped++;
		return;
	}
	second = line->numValues == 6 ? 3 : 0;
	for ( i = 0; i < 3; i++ ) {
		range->min[i] = atof( line->values[i] );
		range->max[i] = atof( line->values[second + i] );
	}
	range->set = qtrue;
}

static void ParseCurve( char **text, efxCurve_t *curve, efxEffect_t *effect ) {
	efxLine_t	line;

	while ( ReadLine( text, &line ) && strcmp( line.key, "}" ) ) {
		if ( line.opens ) {
			SkipNested( text );
			effect->numSkipped++;
		} else if ( !Q_stricmp( line.key, "start" ) ) {
			ParseRange( &line, &curve->start, effect );
		} else if ( !Q_stricmp( line.key, "end" ) ) {
			ParseRange( &line, &curve->end, effect );
		} else if ( !Q_stricmp( line.key, "parm" ) ) {
			ParseRange( &line, &curve->parm, effect );
		} else if ( !Q_stricmp( line.key, "flags" ) ) {
			curve->flags = ParseFlags( &line, curveFlags, effect );
		} else {
			effect->numSkipped++;
		}
	}
}

static void ParseColor( char **text, efxPrim_t *prim, efxEffect_t *effect ) {
	efxLine_t	line;

	while ( ReadLine( text, &line ) && strcmp( line.key, "}" ) ) {
		if ( line.opens ) {
			SkipNested( text );
			effect->numSkipped++;
		} else if ( !Q_stricmp( line.key, "start" ) ) {
			ParseVector( &line, &prim->rgbStart, effect );
		} else if ( !Q_stricmp( line.key, "end" ) ) {
			ParseVector( &line, &prim->rgbEnd, effect );
		} else if ( !Q_stricmp( line.key, "parm" ) ) {
			ParseRange( &line, &prim->rgbParm, effect );
		} else if ( !Q_stricmp( line.key, "flags" ) ) {
			prim->rgbFlags = ParseFlags( &line, curveFlags, effect );
		} else {
			effect->numSkipped++;
		}
	}
}

static void ParseList( char **text, efxList_t *list, efxEffect_t *effect ) {
	efxLine_t	line;

	list->first = effect->numItems;
	list->count = 0;
	while ( ReadLine( text, &line ) && strcmp( line.key, "]" ) ) {
		if ( effect->numItems >= EFX_MAX_ITEMS ) {
			effect->numSkipped++;
			continue;
		}
		Q_strncpyz( effect->items[effect->numItems++], line.key, EFX_NAME_LEN );
		list->count++;
	}
}

static void ParsePrimitive( char **text, efxPrim_t *prim, efxEffect_t *effect ) {
	const efxName_t		*name;
	const efxField_t	*field;
	efxLine_t			line;

	while ( ReadLine( text, &line ) && strcmp( line.key, "}" ) ) {
		if ( line.opens == '[' && ( name = FindName( lists, line.key ) ) != NULL ) {
			ParseList( text, &prim->lists[name->value], effect );
		} else if ( line.opens == '{' && !Q_stricmp( line.key, "rgb" ) ) {
			ParseColor( text, prim, effect );
		} else if ( line.opens == '{' && ( field = FindField( curves, line.key ) ) != NULL ) {
			ParseCurve( text, (efxCurve_t *)( (byte *)prim + field->offset ), effect );
		} else if ( line.opens ) {
			SkipNested( text );
			effect->numSkipped++;
		} else if ( !Q_stricmp( line.key, "flags" ) ) {
			prim->flags = ParseFlags( &line, primFlags, effect );
		} else if ( !Q_stricmp( line.key, "spawnflags" ) ) {
			prim->spawnFlags = ParseFlags( &line, spawnFlagNames, effect );
		} else if ( ( field = FindField( ranges, line.key ) ) != NULL ) {
			ParseRange( &line, (efxRange_t *)( (byte *)prim + field->offset ), effect );
		} else if ( ( field = FindField( vectors, line.key ) ) != NULL ) {
			ParseVector( &line, (efxVecRange_t *)( (byte *)prim + field->offset ), effect );
		} else if ( Q_stricmp( line.key, "name" ) ) {	// only a label for the editor
			effect->numSkipped++;
		}
	}
}

qboolean BG_ParseEfx( const char *text, efxEffect_t *effect ) {
	// COM_ParseExt only moves the pointer, it does not write to the text
	char			*cursor = (char *)text;
	const efxName_t	*type;
	efxLine_t		line;

	memset( effect, 0, sizeof( *effect ) );
	while ( ReadLine( &cursor, &line ) ) {
		if ( line.opens != '{' ) {
			effect->numSkipped++;
			continue;
		}
		type = FindName( types, line.key );
		if ( !type || effect->numPrims >= EFX_MAX_PRIMS ) {
			SkipNested( &cursor );
			effect->numSkipped++;
			continue;
		}
		effect->prims[effect->numPrims].type = type->value;
		ParsePrimitive( &cursor, &effect->prims[effect->numPrims], effect );
		effect->numPrims++;
	}
	return effect->numPrims > 0;
}
