// The muzzle flash of your own weapon. The view model is a scene of the client's,
// so its flash cannot go through cgame's effects (cg_fx.c); it moves the same way.
#include "client.h"
#include "cl_flash.h"
#include "../cgame/cg_fxsim.h"

#define MAX_FLASH_PARTICLES	64

static efxEffect_t	effect;
static char			effectPath[MAX_QPATH];
static qhandle_t	shaders[EFX_MAX_ITEMS];
static fxParticle_t	particles[MAX_FLASH_PARTICLES];
static qhandle_t	particleShader[MAX_FLASH_PARTICLES];
static int			nextParticle;

static float CL_FlashRandom( void ) {
	return ( rand() & 0x7fff ) / (float)0x7fff;
}

static int CL_FlashRegisterShader( const char *name ) {
	return re.RegisterShader( name );
}

void CL_FlashClear( void ) {
	// shader handles do not outlast the renderer, so the file is read again
	effectPath[0] = '\0';
	memset( particles, 0, sizeof( particles ) );
}

static void CL_FlashLoad( const char *path ) {
	char	*text;
	int		i, j;

	// particles of the weapon before point into the effect that is about to go
	CL_FlashClear();
	Q_strncpyz( effectPath, path, sizeof( effectPath ) );
	memset( &effect, 0, sizeof( effect ) );
	if ( FS_ReadFile( path, (void **)&text ) <= 0 || !text ) {
		Com_Printf( "effect not found: %s\n", path );
		return;
	}
	BG_ParseEfx( text, &effect );
	FS_FreeFile( text );
	for ( i = 0; i < effect.numPrims; i++ ) {
		const efxList_t *list = &effect.prims[i].lists[EFXL_SHADERS];

		for ( j = list->first; j < list->first + list->count; j++ ) {
			shaders[j] = FX_RegisterShader( effect.items[j], effect.prims[i].flags,
				CL_FlashRegisterShader );
		}
	}
}

void CL_FlashFire( const char *path, int time ) {
	vec3_t	none = { 0, 0, 0 };
	vec3_t	forward[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	char	full[MAX_QPATH];
	int		i, j;

	if ( !path[0] ) {
		return;
	}
	FX_EffectPath( path, full, sizeof( full ) );
	if ( Q_stricmp( full, effectPath ) ) {
		CL_FlashLoad( full );
	}
	for ( i = 0; i < effect.numPrims; i++ ) {
		const efxPrim_t *prim = &effect.prims[i];
		const efxList_t *list = &prim->lists[EFXL_SHADERS];
		int count = FX_SpawnCount( prim, CL_FlashRandom );

		if ( !list->count || ( prim->type != EFX_PARTICLE &&
				prim->type != EFX_ORIENTEDPARTICLE && prim->type != EFX_TAIL ) ) {
			continue;
		}
		for ( j = 0; j < count && j < 16; j++ ) {
			fxParticle_t *particle = &particles[nextParticle];

			FX_SpawnParticle( particle, prim, none, forward, time, CL_FlashRandom );
			FX_SpreadDelay( particle, prim, time, j, count < 16 ? count : 16 );
			particleShader[nextParticle] = shaders[list->first + particle->item];
			nextParticle = ( nextParticle + 1 ) % MAX_FLASH_PARTICLES;
		}
	}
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
