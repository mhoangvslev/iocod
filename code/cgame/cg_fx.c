// Draws the effects scripts play. Sprites, tails, lights and effect runners so far:
// see docs/effects.md for what is left out.
#include "cg_local.h"
#include "cg_fx.h"
#include "cg_shake.h"
#include "cg_fxsim.h"
#include "cg_fxsound.h"
#include "../qcommon/bg_smokefill.h"

#define MAX_FX_FILES		128
#define MAX_FX_PARTICLES	1024
#define MAX_FX_DEPTH		4		// effects that play other effects

typedef struct {
	char		name[MAX_QPATH];
	qboolean	loaded;
	efxEffect_t	effect;
	qhandle_t	shaders[EFX_MAX_ITEMS];
} fxFile_t;

static fxFile_t		fxFiles[MAX_FX_FILES];
static int			fxFileCount;
static fxParticle_t	particles[MAX_FX_PARTICLES];
static qhandle_t	particleShader[MAX_FX_PARTICLES];
static vec3_t		particleNormal[MAX_FX_PARTICLES];	// of a decal's surface
static int			particleCloud[MAX_FX_PARTICLES];	// smoke volume it is part of, 0 for none
static int			cloudCount;
static int			nextParticle;
static vec3_t		particleLast[MAX_FX_PARTICLES];	// where a casing was a frame ago
static fxSounds_t	fxSounds;

// clouds that fill the space, in place of their effect's puffs (g_smokeFill)
#define MAX_FILLS	8

typedef struct {
	int			cloud;		// as particleCloud has it, 0 for a free one
	int			born;
	qboolean	drawn;		// the renderer took it this frame
	smokeFill_t	fill;
} fxFill_t;

static fxFill_t	fills[MAX_FILLS];
static int		nextFill;

static float FX_Random( void ) {
	return random();
}

void CG_InitFx( void ) {
	memset( fxFiles, 0, sizeof( fxFiles ) );
	memset( particles, 0, sizeof( particles ) );
	CG_ShakeClear();
	fxFileCount = 0;
	cloudCount = 0;
	memset( fills, 0, sizeof( fills ) );
	nextFill = 0;
	nextParticle = 0;
	FX_ClearSounds( &fxSounds );
}

static int CG_RegisterFxShader( const char *name ) {
	return trap_R_RegisterShader( name );
}

static void CG_LoadFx( fxFile_t *file ) {
	static char		text[32768];
	fileHandle_t	f;
	int				i, j, length;
	efxList_t		*list;

	length = trap_FS_FOpenFile( file->name, &f, FS_READ );
	if ( !f ) {
		CG_Printf( "effect not found: %s\n", file->name );
		return;
	}
	if ( length >= sizeof( text ) ) {
		CG_Printf( "effect too big: %s\n", file->name );
		trap_FS_FCloseFile( f );
		return;
	}
	trap_FS_Read( text, length, f );
	text[length] = '\0';
	trap_FS_FCloseFile( f );

	file->loaded = BG_ParseEfx( text, &file->effect );
	for ( i = 0; i < file->effect.numPrims; i++ ) {
		list = &file->effect.prims[i].lists[EFXL_SHADERS];
		for ( j = list->first; j < list->first + list->count; j++ ) {
			file->shaders[j] = FX_RegisterShader( file->effect.items[j],
				file->effect.prims[i].flags, CG_RegisterFxShader );
		}
		// an emitter's handles are models
		list = &file->effect.prims[i].lists[EFXL_MODELS];
		for ( j = list->first; j < list->first + list->count; j++ ) {
			file->shaders[j] = trap_R_RegisterModel( file->effect.items[j] );
		}
	}
}

// A file is read once. One that cannot be read stays in the list, unloaded.
static fxFile_t *CG_FindFx( const char *path ) {
	fxFile_t	*file;
	int			i;

	for ( i = 0; i < fxFileCount; i++ ) {
		if ( !Q_stricmp( fxFiles[i].name, path ) ) {
			return &fxFiles[i];
		}
	}
	if ( fxFileCount >= MAX_FX_FILES ) {
		return NULL;
	}
	file = &fxFiles[fxFileCount++];
	Q_strncpyz( file->name, path, sizeof( file->name ) );
	CG_LoadFx( file );
	return file;
}

static void CG_SpawnFx( const char *path, const vec3_t origin, vec3_t axis[3], int time, int depth,
	const char *root, int cloud ) {
	fxFile_t		*file;
	const efxPrim_t	*prim;
	const efxList_t	*list;
	fxParticle_t	*particle;
	char			child[MAX_QPATH];
	int				i, j, count, delay;

	file = CG_FindFx( path );
	if ( !file || !file->loaded ) {
		return;
	}
	for ( i = 0; i < file->effect.numPrims; i++ ) {
		prim = &file->effect.prims[i];
		count = FX_SpawnCount( prim, FX_Random );

		if ( prim->type == EFX_FXRUNNER ) {
			list = &prim->lists[EFXL_PLAYFX];
			if ( depth >= MAX_FX_DEPTH || !list->count ) {
				continue;
			}
			delay = prim->delay.set ? (int)prim->delay.min : 0;
			for ( j = 0; j < count && j < 8; j++ ) {
				FX_EffectPath( file->effect.items[list->first + rand() % list->count], child, sizeof( child ) );
				CG_SpawnFx( child, origin, axis, time + delay, depth + 1, root, cloud );
			}
			continue;
		}

		// of the emitters, those that throw a model, as shell casings are
		if ( prim->type == EFX_CAMERASHAKE ) {
			// some files give the strength as "bounce"
			delay = prim->delay.set ? (int)prim->delay.min : 0;
			CG_ShakeAdd( origin, prim->intensity.set ? prim->intensity.min : prim->bounce.min,
				prim->radius.min, prim->life.set ? (int)prim->life.min : 0, time + delay );
			continue;
		}
#ifdef STANDALONE
		if ( prim->type == EFX_SOUND ) {
			for ( j = 0; j < count && j < 8; j++ ) {
				FX_QueueSound( &fxSounds, &file->effect, prim, origin, time, FX_Random );
			}
			continue;
		}
#endif

		if ( prim->type != EFX_PARTICLE && prim->type != EFX_ORIENTEDPARTICLE &&
			prim->type != EFX_TAIL && prim->type != EFX_LIGHT && prim->type != EFX_DECAL &&
			!( prim->type == EFX_EMITTER && ( prim->flags & EFXF_USEMODEL ) ) ) {
			continue;
		}
		for ( j = 0; j < count && j < 64; j++ ) {
			particle = &particles[nextParticle];
			FX_SpawnParticle( particle, prim, origin, axis, time, FX_Random );
			FX_SpreadDelay( particle, prim, time, j, count < 64 ? count : 64 );
			list = &prim->lists[prim->type == EFX_EMITTER ? EFXL_MODELS : EFXL_SHADERS];
			particleShader[nextParticle] = list->count ? file->shaders[list->first + particle->item] : 0;
			VectorCopy( particle->origin, particleLast[nextParticle] );
			VectorCopy( axis[0], particleNormal[nextParticle] );
			particleCloud[nextParticle] = FX_IsSmokeCloudPuff( root, prim ) ? cloud : 0;
			// when full, the oldest is replaced
			nextParticle = ( nextParticle + 1 ) % MAX_FX_PARTICLES;
		}
	}
}

// nothing solid of the map between the two
static qboolean CG_SmokeOpen( const vec3_t from, const vec3_t to ) {
	trace_t	trace;

	trap_CM_BoxTrace( &trace, from, to, NULL, NULL, 0, CONTENTS_SOLID );
	return trace.fraction == 1.0f && !trace.startsolid;
}

static void CG_StartFill( int cloud, const vec3_t origin ) {
	fxFill_t	*f = &fills[nextFill];

	nextFill = ( nextFill + 1 ) % MAX_FILLS;
	f->cloud = cloud;
	f->born = cg.time;
	f->drawn = qfalse;
	BG_SmokeFill( &f->fill, origin, SMOKEFILL_BUDGET, CG_SmokeOpen );
}

static void CG_AddFills( void ) {
	static byte		density[SMOKEFILL_VOXELS];
	smokeVolume_t	volume;
	int				i;

	for ( i = 0; i < MAX_FILLS; i++ ) {
		fxFill_t	*f = &fills[i];

		// one that has run out stays, so that no stray puff of its effect shows
		if ( !f->cloud || !BG_SmokeFillDensity( &f->fill, cg.time - f->born, density ) ) {
			continue;
		}
		VectorCopy( f->fill.mins, volume.mins );
		volume.cellSize = SMOKEFILL_CELL;
		volume.density = density;
		volume.cubes = cg_smokeFillDebug.integer;
		f->drawn = trap_R_AddSmokeVolumeToScene( &volume );
	}
}

void CG_SmokeShot( const vec3_t from, const vec3_t to ) {
	int	i;

	for ( i = 0; i < MAX_FILLS; i++ ) {
		if ( fills[i].cloud ) {
			BG_SmokeFillShoot( &fills[i].fill, from, to, cg.time - fills[i].born );
		}
	}
}

// whether the puffs of the cloud are stood in for by a fill
static qboolean CG_CloudIsFilled( int cloud ) {
	int	i;

	for ( i = 0; i < MAX_FILLS; i++ ) {
		if ( fills[i].cloud == cloud ) {
			return fills[i].drawn;
		}
	}
	return qfalse;
}

void CG_PlayFxFile( const char *path, const vec3_t origin, vec3_t axis[3] ) {
	char	full[MAX_QPATH];

	FX_EffectPath( path, full, sizeof( full ) );
	CG_SpawnFx( full, origin, axis, cg.time, 0, full, 0 );
}

void CG_PlayFx( int handle, const vec3_t origin, const vec3_t forward ) {
	const char	*name;
	vec3_t		axis[3];

	if ( handle < 1 || handle > MAX_SCRIPT_EFFECTS ) {
		return;
	}
	name = CG_ConfigString( CS_EFFECTS + handle - 1 );
	if ( !name[0] ) {
		return;
	}
	VectorCopy( forward, axis[0] );
	if ( !VectorNormalize( axis[0] ) ) {
		VectorSet( axis[0], 0, 0, 1 );
	}
	PerpendicularVector( axis[1], axis[0] );
	CrossProduct( axis[0], axis[1], axis[2] );
	CG_SpawnFx( name, origin, axis, cg.time, 0, name, ++cloudCount );
	if ( cgs.smokeFill && BG_IsSmokeGrenade( name ) ) {
		CG_StartFill( cloudCount, origin );
	}
}

// False if the renderer cannot draw it as part of a cloud, and a plain sprite is wanted
static qboolean CG_AddSmoke( int cloud, qhandle_t shader, const fxState_t *state ) {
	smokeBlob_t	blob;

	blob.cloud = cloud;
	blob.shader = shader;
	VectorCopy( state->origin, blob.origin );
	blob.radius = state->size;
	blob.rotation = state->rotation;
	blob.alpha = Com_Clamp( 0, 1, state->alpha );
	VectorCopy( state->rgb, blob.rgb );
	return trap_R_AddSmokeToScene( &blob );
}

// size is half the width
static void CG_AddQuad( qhandle_t shader, const vec3_t corner0, const vec3_t corner1,
	const vec3_t corner2, const vec3_t corner3, const fxState_t *state ) {
	polyVert_t	verts[4];
	int			i, j;

	VectorCopy( corner0, verts[0].xyz );
	VectorCopy( corner1, verts[1].xyz );
	VectorCopy( corner2, verts[2].xyz );
	VectorCopy( corner3, verts[3].xyz );
	for ( i = 0; i < 4; i++ ) {
		verts[i].st[0] = ( i == 1 || i == 2 ) ? 1 : 0;
		verts[i].st[1] = i >= 2 ? 1 : 0;
		for ( j = 0; j < 3; j++ ) {
			verts[i].modulate[j] = 255 * Com_Clamp( 0, 1, state->rgb[j] );
		}
		verts[i].modulate[3] = 255 * Com_Clamp( 0, 1, state->alpha );
	}
	trap_R_AddPolyToScene( shader, 4, verts );
}

static void CG_AddSprite( qhandle_t shader, const fxState_t *state ) {
	vec3_t	left, up, corner[4];
	float	angle, c, s;
	int		i;

	angle = DEG2RAD( state->rotation );
	c = cos( angle ) * state->size;
	s = sin( angle ) * state->size;
	for ( i = 0; i < 3; i++ ) {
		left[i] = c * cg.refdef.viewaxis[1][i] + s * cg.refdef.viewaxis[2][i];
		up[i] = c * cg.refdef.viewaxis[2][i] - s * cg.refdef.viewaxis[1][i];
		corner[0][i] = state->origin[i] + left[i] + up[i];
		corner[1][i] = state->origin[i] - left[i] + up[i];
		corner[2][i] = state->origin[i] - left[i] - up[i];
		corner[3][i] = state->origin[i] + left[i] - up[i];
	}
	CG_AddQuad( shader, corner[0], corner[1], corner[2], corner[3], state );
}

// a strip that trails behind the particle, turned to face the viewer
static void CG_AddTail( qhandle_t shader, const fxState_t *state ) {
	vec3_t	corner[4];

	FX_TailCorners( state, cg.refdef.vieworg, corner );
	CG_AddQuad( shader, corner[0], corner[1], corner[2], corner[3], state );
}

// A casing: a model that falls, and with physics bounces off the world
static void CG_AddFxModel( int i, fxState_t *state ) {
	refEntity_t	ent;
	trace_t		trace;
	vec3_t		hit;

	if ( particles[i].prim->flags & EFXF_USEPHYSICS ) {
		CG_Trace( &trace, particleLast[i], NULL, NULL, state->origin, -1, CONTENTS_SOLID );
		if ( trace.fraction < 1.0f && !trace.startsolid ) {
			VectorMA( trace.endpos, 0.5f, trace.plane.normal, hit );
			FX_Bounce( &particles[i], cg.time, hit, trace.plane.normal );
			FX_Evaluate( &particles[i], cg.time, state );
		}
		VectorCopy( state->origin, particleLast[i] );
	}
	memset( &ent, 0, sizeof( ent ) );
	ent.reType = RT_MODEL;
	ent.hModel = particleShader[i];
	VectorCopy( state->origin, ent.origin );
	VectorCopy( state->origin, ent.oldorigin );
	FX_ModelAxis( state, ent.axis );
	ent.nonNormalizedAxes = qtrue;
	// lit from just above: a casing at rest has its origin on the ground
	ent.renderfx = RF_LIGHTING_ORIGIN;
	VectorCopy( state->origin, ent.lightingOrigin );
	ent.lightingOrigin[2] += 8.0f;
	trap_R_AddRefEntityToScene( &ent );
}

void CG_AddFx( void ) {
	fxState_t	state;
	int			i;
#ifdef STANDALONE
	fxSound_t	sound;

	while ( FX_NextSound( &fxSounds, cg.time, &sound ) ) {
		trap_S_PlayAlias( sound.alias, sound.origin, ENTITYNUM_WORLD );
	}
#endif

	CG_AddFills();

	for ( i = 0; i < MAX_FX_PARTICLES; i++ ) {
		if ( !particles[i].prim || !FX_Evaluate( &particles[i], cg.time, &state ) ) {
			continue;
		}
		if ( particles[i].prim->type == EFX_LIGHT ) {
#ifdef STANDALONE		// the mission pack has no ray tracing check
			FX_LightColour( state.rgb, CG_RayTracing() );
#endif
			trap_R_AddLightToScene( state.origin, state.size, state.rgb[0], state.rgb[1], state.rgb[2] );
		} else if ( !particleShader[i] ) {
			continue;
		} else if ( particles[i].prim->type == EFX_EMITTER ) {
			CG_AddFxModel( i, &state );
		} else if ( particles[i].prim->type == EFX_DECAL ) {
			// left on the surface once; cg_marks draws it from now on
			CG_ImpactMarkFor( particleShader[i], state.origin, particleNormal[i], state.rotation,
				state.rgb[0], state.rgb[1], state.rgb[2], Com_Clamp( 0, 1, state.alpha ),
				qtrue, state.size, qfalse, particles[i].life );
			particles[i].prim = NULL;
		} else if ( particles[i].prim->type == EFX_TAIL ) {
			CG_AddTail( particleShader[i], &state );
		} else if ( particleCloud[i] && CG_CloudIsFilled( particleCloud[i] ) ) {
			continue;
		} else if ( particleCloud[i] && cg_volumetricSmoke.integer
			&& CG_AddSmoke( particleCloud[i], particleShader[i], &state ) ) {
			continue;
		} else {
			CG_AddSprite( particleShader[i], &state );
		}
	}
}
