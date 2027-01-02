// The muzzle flash of your own weapon. The view model is a scene of the client's,
// so its flash cannot go through cgame's effects (cg_fx.c); it moves the same way.
#include "client.h"
#include "cl_flash.h"
#include "../cgame/cg_fxsim.h"

#define MAX_FLASH_PARTICLES	64
#define MAX_FLASH_FILES		16		// a flash file and what it runs, for a few weapons

typedef struct {
	char		path[MAX_QPATH];
	efxEffect_t	effect;
	qhandle_t	shaders[EFX_MAX_ITEMS];
} flashFile_t;

static flashFile_t	files[MAX_FLASH_FILES];
static int			fileCount;
static fxParticle_t	particles[MAX_FLASH_PARTICLES];
static qhandle_t	particleShader[MAX_FLASH_PARTICLES];
static int			nextParticle;

#define MAX_CASINGS	16

static fxParticle_t	casings[MAX_CASINGS];
static qhandle_t	casingModel[MAX_CASINGS];
static int			nextCasing;
// tag_flash as last drawn, in the view's own axes, so that it can be put back
// in front of whatever view the world is drawn from
static vec3_t		muzzleOrigin, muzzleAxis[3];
static int			muzzleTime;

// older than this, the gun is not being drawn: third person, a scope
#define MUZZLE_KEPT		250
static char			shellPath[MAX_QPATH];
static int			shellTime;
static vec3_t		*shellAxis;		// of the walk under way
static vec3_t		shellOrigin;
static int			firedTime;		// of the last shot

#define FLASH_LIGHT_MSEC	60

static float CL_FlashRandom( void ) {
	return ( rand() & 0x7fff ) / (float)0x7fff;
}

static int CL_FlashRegisterShader( const char *name ) {
	return re.RegisterShader( name );
}

void CL_FlashClear( void ) {
	// shader handles do not outlast the renderer, so the files are read again
	fileCount = 0;
	memset( particles, 0, sizeof( particles ) );
	memset( casings, 0, sizeof( casings ) );
	shellPath[0] = 0;
	muzzleTime = 0;
	firedTime = 0;
}

// A file is read once. When the cache is full the later ones are not drawn.
static const efxEffect_t *CL_FlashLoad( const char *path ) {
	flashFile_t	*file;
	char		*text;
	int			i, j;

	for ( i = 0; i < fileCount; i++ ) {
		if ( !Q_stricmp( files[i].path, path ) ) {
			return &files[i].effect;
		}
	}
	if ( fileCount >= MAX_FLASH_FILES ) {
		return NULL;
	}
	file = &files[fileCount++];
	Q_strncpyz( file->path, path, sizeof( file->path ) );
	memset( &file->effect, 0, sizeof( file->effect ) );
	if ( FS_ReadFile( path, (void **)&text ) <= 0 || !text ) {
		Com_Printf( "effect not found: %s\n", path );
		return &file->effect;
	}
	BG_ParseEfx( text, &file->effect );
	FS_FreeFile( text );
	for ( i = 0; i < file->effect.numPrims; i++ ) {
		const efxList_t *list = &file->effect.prims[i].lists[EFXL_SHADERS];

		for ( j = list->first; j < list->first + list->count; j++ ) {
			file->shaders[j] = FX_RegisterShader( file->effect.items[j],
				file->effect.prims[i].flags, CL_FlashRegisterShader );
		}
		// an emitter's handles are models
		list = &file->effect.prims[i].lists[EFXL_MODELS];
		for ( j = list->first; j < list->first + list->count; j++ ) {
			file->shaders[j] = re.RegisterModel( file->effect.items[j] );
		}
	}
	return &file->effect;
}

static void CL_FlashSpawn( const efxEffect_t *effect, const efxPrim_t *prim, int time ) {
	const efxList_t	*list = &prim->lists[EFXL_SHADERS];
	const qhandle_t	*shaders = NULL;
	vec3_t			none = { 0, 0, 0 };
	vec3_t			forward[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	int				i, j, count;

	for ( i = 0; i < fileCount; i++ ) {
		if ( effect == &files[i].effect ) {
			shaders = files[i].shaders;
		}
	}
	if ( !shaders || ( prim->type != EFX_LIGHT && ( !list->count || ( prim->type != EFX_PARTICLE &&
			prim->type != EFX_ORIENTEDPARTICLE && prim->type != EFX_TAIL ) ) ) ) {
		return;
	}
	count = FX_SpawnCount( prim, CL_FlashRandom );
	for ( j = 0; j < count && j < 16; j++ ) {
		fxParticle_t *particle = &particles[nextParticle];

		FX_SpawnParticle( particle, prim, none, forward, time, CL_FlashRandom );
		FX_SpreadDelay( particle, prim, time, j, count < 16 ? count : 16 );
		particleShader[nextParticle] = list->count ? shaders[list->first + particle->item] : 0;
		nextParticle = ( nextParticle + 1 ) % MAX_FLASH_PARTICLES;
	}
}

void CL_FlashFire( const char *path, int time ) {
	char	full[MAX_QPATH];

	if ( !path[0] ) {
		return;
	}
	firedTime = time;
	FX_EffectPath( path, full, sizeof( full ) );
	FX_Walk( full, time, CL_FlashLoad, CL_FlashSpawn, CL_FlashRandom );
}

static void CL_FlashQuad( qhandle_t shader, vec3_t corner[4], const fxState_t *state ) {
	polyVert_t	verts[4];
	int			i, j;

	for ( i = 0; i < 4; i++ ) {
		VectorCopy( corner[i], verts[i].xyz );
		verts[i].st[0] = ( i == 1 || i == 2 ) ? 1 : 0;
		verts[i].st[1] = i >= 2 ? 1 : 0;
		for ( j = 0; j < 3; j++ ) {
			verts[i].modulate[j] = 255 * Com_Clamp( 0, 1, state->rgb[j] );
		}
		verts[i].modulate[3] = 255 * Com_Clamp( 0, 1, state->alpha );
	}
	re.AddPolyToScene( shader, 4, verts, 1 );
}

void CL_FlashAdd( const vec3_t origin, vec3_t axis[3], vec3_t viewAxis[3], int time ) {
	int	i, k;

	// ray tracing lights the surroundings with the shot
	if ( time >= firedTime && time - firedTime < FLASH_LIGHT_MSEC && firedTime &&
			Cvar_VariableIntegerValue( "r_rayTracing" ) ) {
		re.AddLightToScene( origin, 350, 1.0f, 0.7f, 0.35f );
	}

	for ( i = 0; i < MAX_FLASH_PARTICLES; i++ ) {
		fxState_t	state;
		vec3_t		left, up, corner[4];

		if ( !particles[i].prim || !particleShader[i] ||
				!FX_Evaluate( &particles[i], time, &state ) ) {
			continue;
		}
		FX_Place( &state, origin, axis );
		if ( particles[i].prim->type == EFX_TAIL ) {
			vec3_t	direction, end, side;

			VectorCopy( state.velocity, direction );
			if ( !VectorNormalize( direction ) ) {
				VectorCopy( axis[0], direction );
			}
			VectorMA( state.origin, -state.length, direction, end );
			CrossProduct( direction, viewAxis[0], side );
			VectorNormalize( side );
			VectorMA( state.origin, state.size, side, corner[0] );
			VectorMA( state.origin, -state.size, side, corner[1] );
			VectorMA( end, -state.size, side, corner[2] );
			VectorMA( end, state.size, side, corner[3] );
		} else {
			float c = cos( DEG2RAD( state.rotation ) ) * state.size;
			float s = sin( DEG2RAD( state.rotation ) ) * state.size;

			for ( k = 0; k < 3; k++ ) {
				left[k] = c * viewAxis[1][k] + s * viewAxis[2][k];
				up[k] = c * viewAxis[2][k] - s * viewAxis[1][k];
				corner[0][k] = state.origin[k] + left[k] + up[k];
				corner[1][k] = state.origin[k] - left[k] + up[k];
				corner[2][k] = state.origin[k] - left[k] - up[k];
				corner[3][k] = state.origin[k] + left[k] - up[k];
			}
		}
		CL_FlashQuad( particleShader[i], corner, &state );
	}
}

static void CL_ShellSpawn( const efxEffect_t *effect, const efxPrim_t *prim, int time ) {
	const efxList_t	*list = &prim->lists[EFXL_MODELS];
	int				i;

	if ( prim->type != EFX_EMITTER || !( prim->flags & EFXF_USEMODEL ) || !list->count ) {
		return;
	}
	for ( i = 0; i < fileCount; i++ ) {
		if ( effect == &files[i].effect ) {
			FX_SpawnParticle( &casings[nextCasing], prim, shellOrigin, shellAxis, time, CL_FlashRandom );
			casingModel[nextCasing] = files[i].shaders[list->first + casings[nextCasing].item];
			nextCasing = ( nextCasing + 1 ) % MAX_CASINGS;
		}
	}
}

void CL_ShellFire( const char *path, int time ) {
	Q_strncpyz( shellPath, path, sizeof( shellPath ) );
	shellTime = time;
}

void CL_ShellAdd( const vec3_t brass, vec3_t axis[3], const vec3_t camera, int time ) {
	char	full[MAX_QPATH];
	int		i;

	if ( shellPath[0] && brass ) {
		VectorSubtract( brass, camera, shellOrigin );
		shellAxis = axis;
		FX_EffectPath( shellPath, full, sizeof( full ) );
		FX_Walk( full, shellTime, CL_FlashLoad, CL_ShellSpawn, CL_FlashRandom );
	}
	shellPath[0] = 0;

	for ( i = 0; i < MAX_CASINGS; i++ ) {
		refEntity_t	ent;
		fxState_t	state;

		if ( !casings[i].prim || !casingModel[i] || !FX_Evaluate( &casings[i], time, &state ) ) {
			continue;
		}
		memset( &ent, 0, sizeof( ent ) );
		ent.reType = RT_MODEL;
		ent.hModel = casingModel[i];
		ent.renderfx = RF_DEPTHHACK | RF_LIGHTING_ORIGIN | RF_MAP_LIGHT;
		VectorCopy( camera, ent.lightingOrigin );
		VectorAdd( camera, state.origin, ent.origin );
		VectorCopy( ent.origin, ent.oldorigin );
		FX_ModelAxis( &state, ent.axis );
		ent.nonNormalizedAxes = qtrue;
		re.AddRefEntityToScene( &ent );
	}
}

void CL_FlashMuzzle( const vec3_t origin, vec3_t axis[3], const vec3_t camera,
	vec3_t viewAxis[3], int time ) {
	vec3_t	offset;
	int		i, j;

	VectorSubtract( origin, camera, offset );
	for ( i = 0; i < 3; i++ ) {
		muzzleOrigin[i] = DotProduct( offset, viewAxis[i] );
		for ( j = 0; j < 3; j++ ) {
			muzzleAxis[j][i] = DotProduct( axis[j], viewAxis[i] );
		}
	}
	muzzleTime = time;
}

void CL_FlashLights( const vec3_t camera, vec3_t viewAxis[3], int time ) {
	vec3_t	origin, axis[3];
	int		i, j;

	// ray tracing lights with the shot itself, in CL_FlashAdd
	if ( !muzzleTime || time - muzzleTime > MUZZLE_KEPT ||
			Cvar_VariableIntegerValue( "r_rayTracing" ) ) {
		return;
	}
	VectorCopy( camera, origin );
	for ( i = 0; i < 3; i++ ) {
		VectorMA( origin, muzzleOrigin[i], viewAxis[i], origin );
		VectorClear( axis[i] );
		for ( j = 0; j < 3; j++ ) {
			VectorMA( axis[i], muzzleAxis[i][j], viewAxis[j], axis[i] );
		}
	}
	for ( i = 0; i < MAX_FLASH_PARTICLES; i++ ) {
		fxState_t	state;

		if ( !particles[i].prim || particles[i].prim->type != EFX_LIGHT ||
				!FX_Evaluate( &particles[i], time, &state ) ) {
			continue;
		}
		FX_Place( &state, origin, axis );
		re.AddLightToScene( state.origin, state.size, state.rgb[0], state.rgb[1], state.rgb[2] );
	}
}
