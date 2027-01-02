#include "cg_fxsim.h"

static float Pick( const efxRange_t *range, float fallback, fxRandom_t rnd ) {
	if ( !range->set ) {
		return fallback;
	}
	return range->min + ( range->max - range->min ) * rnd();
}

static void PickVector( const efxVecRange_t *range, float fallback, vec3_t out, fxRandom_t rnd ) {
	int		i;

	for ( i = 0; i < 3; i++ ) {
		out[i] = range->set ? range->min[i] + ( range->max[i] - range->min[i] ) * rnd() : fallback;
	}
}

static void PickCurve( const efxCurve_t *curve, fxCurve_t *out, fxRandom_t rnd ) {
	out->start = Pick( &curve->start, 1.0f, rnd );
	out->end = Pick( &curve->end, out->start, rnd );
	out->parm = Pick( &curve->parm, 0.0f, rnd );
	out->flags = curve->flags;
}

// from effect space to the world: x along the effect's direction
static void ToWorld( const vec3_t in, vec3_t axis[3], vec3_t out ) {
	int		i;

	for ( i = 0; i < 3; i++ ) {
		out[i] = in[0] * axis[0][i] + in[1] * axis[1][i] + in[2] * axis[2][i];
	}
}

int FX_SpawnCount( const efxPrim_t *prim, fxRandom_t rnd ) {
	return (int)( Pick( &prim->count, 1.0f, rnd ) + 0.5f );
}

void FX_SpawnParticle( fxParticle_t *particle, const efxPrim_t *prim, const vec3_t origin,
	vec3_t axis[3], int time, fxRandom_t rnd ) {
	vec3_t		local, offset;
	float		yaw, z, flat, radius;
	int			count;

	memset( particle, 0, sizeof( *particle ) );
	particle->prim = prim;
	particle->born = time + (int)Pick( &prim->delay, 0.0f, rnd );
	particle->moved = particle->born;
	particle->life = (int)Pick( &prim->life, 50.0f, rnd );

	PickVector( &prim->origin, 0.0f, local, rnd );
	ToWorld( local, axis, offset );
	VectorAdd( origin, offset, particle->origin );

	if ( prim->spawnFlags & ( EFXS_ORGONSPHERE | EFXS_ORGONCYLINDER ) ) {
		radius = Pick( &prim->radius, 0.0f, rnd );
		yaw = rnd() * 2.0f * M_PI;
		if ( prim->spawnFlags & EFXS_ORGONSPHERE ) {
			z = rnd() * 2.0f - 1.0f;
			flat = sqrt( 1.0f - z * z );
			VectorSet( local, z * radius, cos( yaw ) * flat * radius, sin( yaw ) * flat * radius );
		} else {
			z = ( rnd() - 0.5f ) * Pick( &prim->height, 0.0f, rnd );
			VectorSet( local, z, cos( yaw ) * radius, sin( yaw ) * radius );
		}
		ToWorld( local, axis, offset );
		VectorAdd( particle->origin, offset, particle->origin );
	}

	PickVector( &prim->velocity, 0.0f, local, rnd );
	if ( prim->spawnFlags & EFXS_ABSOLUTEVEL ) {
		VectorCopy( local, particle->velocity );
	} else {
		ToWorld( local, axis, particle->velocity );
	}
	PickVector( &prim->acceleration, 0.0f, local, rnd );
	if ( prim->spawnFlags & EFXS_ABSOLUTEACCEL ) {
		VectorCopy( local, particle->acceleration );
	} else {
		ToWorld( local, axis, particle->acceleration );
	}
	// negative gravity pulls down
	particle->acceleration[2] += Pick( &prim->gravity, 0.0f, rnd );

	PickVector( &prim->rgbStart, 1.0f, particle->rgbStart, rnd );
	if ( prim->rgbEnd.set ) {
		PickVector( &prim->rgbEnd, 1.0f, particle->rgbEnd, rnd );
	} else {
		VectorCopy( particle->rgbStart, particle->rgbEnd );
	}
	particle->rgbParm = Pick( &prim->rgbParm, 0.0f, rnd );
	PickCurve( &prim->alpha, &particle->alpha, rnd );
	PickCurve( &prim->size, &particle->size, rnd );
	PickCurve( &prim->length, &particle->length, rnd );
	particle->rotation = Pick( &prim->rotation, 0.0f, rnd );
	particle->rotationDelta = Pick( &prim->rotationDelta, 0.0f, rnd );

	PickVector( &prim->angle, 0.0f, particle->angles, rnd );
	PickVector( &prim->angleDelta, 0.0f, particle->angleDelta, rnd );

	count = prim->lists[prim->type == EFX_EMITTER ? EFXL_MODELS : EFXL_SHADERS].count;
	if ( count > 0 ) {
		particle->item = (int)( rnd() * count );
		if ( particle->item >= count ) {
			particle->item = count - 1;
		}
	}
}

// How far a value is from its start to its end, 0 to 1, at a part of the life
static float Progress( int flags, float parm, float age ) {
	float	turn = parm * 0.01f;

	if ( flags & EFXC_CLAMP ) {
		return turn > 0 && age < turn ? age / turn : 1.0f;
	}
	if ( flags & EFXC_NONLINEAR ) {
		return age <= turn || turn >= 1.0f ? 0.0f : ( age - turn ) / ( 1.0f - turn );
	}
	return flags & ( EFXC_LINEAR | EFXC_WAVE | EFXC_RANDOM ) ? age : 0.0f;
}

// our dynamic lights add far more than retail's do: measured on the MG42's flash
// over snow, where this brought it near
#define LIGHT_SCALE		0.25f

static float Value( const fxCurve_t *curve, float age ) {
	return curve->start + ( curve->end - curve->start ) * Progress( curve->flags, curve->parm, age );
}

qboolean FX_Evaluate( const fxParticle_t *particle, int time, fxState_t *state ) {
	float	seconds, moving, age, part;
	int		i;

	if ( time < particle->born || time >= particle->born + particle->life ) {
		return qfalse;
	}
	seconds = ( time - particle->born ) * 0.001f;
	age = (float)( time - particle->born ) / particle->life;
	// since the last bounce, which is what the path is reckoned from
	moving = ( time - particle->moved ) * 0.001f;
	part = Progress( particle->prim->rgbFlags, particle->rgbParm, age );

	for ( i = 0; i < 3; i++ ) {
		state->origin[i] = particle->origin[i] + particle->velocity[i] * moving
			+ 0.5f * particle->acceleration[i] * moving * moving;
		state->velocity[i] = particle->velocity[i] + particle->acceleration[i] * moving;
		state->angles[i] = particle->angles[i] + particle->angleDelta[i] * moving;
		state->rgb[i] = particle->rgbStart[i] + ( particle->rgbEnd[i] - particle->rgbStart[i] ) * part;
	}
	state->alpha = Value( &particle->alpha, age );
	state->size = Value( &particle->size, age );
	state->length = Value( &particle->length, age );
	state->rotation = particle->rotation + particle->rotationDelta * seconds;

	switch ( particle->prim->type ) {
	case EFX_PARTICLE:
	case EFX_ORIENTEDPARTICLE:
	case EFX_TAIL:
		// without useAlpha the colour fades: added shaders ignore vertex alpha
		if ( !( particle->prim->flags & EFXF_USEALPHA ) ) {
			VectorScale( state->rgb, Com_Clamp( 0, 1, state->alpha ), state->rgb );
		}
		break;
	case EFX_LIGHT:
		VectorScale( state->rgb, LIGHT_SCALE, state->rgb );
		break;
	default:
		break;
	}
	return qtrue;
}

// units a second below which a bounce is not seen
#define REST_SPEED	40.0f

void FX_Bounce( fxParticle_t *particle, int time, const vec3_t hit, const vec3_t normal ) {
	float	moving = ( time - particle->moved ) * 0.001f;
	float	keep = particle->prim->bounce.set ? particle->prim->bounce.min : 0.0f;
	vec3_t	velocity;

	VectorMA( particle->velocity, moving, particle->acceleration, velocity );
	VectorMA( velocity, -2.0f * DotProduct( velocity, normal ), normal, velocity );
	VectorScale( velocity, keep, particle->velocity );
	VectorMA( particle->angles, moving, particle->angleDelta, particle->angles );
	VectorCopy( hit, particle->origin );
	particle->moved = time;
	if ( VectorLength( particle->velocity ) < REST_SPEED ) {
		VectorClear( particle->velocity );
		VectorClear( particle->acceleration );
		VectorClear( particle->angleDelta );
	}
}

void FX_ModelAxis( const fxState_t *state, vec3_t axis[3] ) {
	int	i;

	AnglesToAxis( state->angles, axis );
	for ( i = 0; i < 3; i++ ) {
		VectorScale( axis[i], state->size, axis[i] );
	}
}

void FX_TailCorners( const fxState_t *state, const vec3_t vieworg, vec3_t corner[4] ) {
	vec3_t	direction, end, toView, side;

	VectorCopy( state->velocity, direction );
	if ( !VectorNormalize( direction ) ) {
		VectorSet( direction, 0, 0, 1 );
	}
	VectorMA( state->origin, -state->length, direction, end );
	VectorSubtract( vieworg, state->origin, toView );
	// this way round and not the other: see the test
	CrossProduct( toView, direction, side );
	VectorNormalize( side );
	VectorMA( state->origin, state->size, side, corner[0] );
	VectorMA( state->origin, -state->size, side, corner[1] );
	VectorMA( end, -state->size, side, corner[2] );
	VectorMA( end, state->size, side, corner[3] );
}

void FX_EffectPath( const char *name, char *out, int outSize ) {
	Com_sprintf( out, outSize, "%s%s", Q_stricmpn( name, "fx/", 3 ) ? "fx/" : "", name );
	COM_DefaultExtension( out, outSize, ".efx" );
	// as in some stock weapon files: name.efx.efx
	if ( strlen( out ) > 8 && !Q_stricmp( out + strlen( out ) - 8, ".efx.efx" ) ) {
		out[strlen( out ) - 4] = 0;
	}
}

// smaller ones are embers and sparks
#define FX_SMALLEST_PUFF	16.0f

qboolean FX_IsSmokeCloudPuff( const char *root, const efxPrim_t *prim ) {
	const char	*file = strrchr( root, '/' );

	file = file ? file + 1 : root;
	return Q_stristr( file, "grenadesmoke" ) != NULL
		&& ( prim->type == EFX_PARTICLE || prim->type == EFX_ORIENTEDPARTICLE )
		&& ( prim->flags & EFXF_USEALPHA )
		&& MAX( prim->size.start.max, prim->size.end.max ) >= FX_SMALLEST_PUFF;
}

int FX_RegisterShader( const char *name, int primFlags, int (*registerShader)( const char *name ) ) {
	char	image[MAX_QPATH];
	int		shader;

	shader = registerShader( name );
	if ( shader ) {
		return shader;
	}
	Com_sprintf( image, sizeof( image ), "%s%s%s", primFlags & EFXF_USEALPHA ? "$b/" : "$a/",
		Q_stricmpn( name, "gfx/", 4 ) ? "gfx/efx_assets/" : "", name );
	return registerShader( image );
}

// The stock trail emitters give no density that takes effect: retail makes a child
// every 12 ms while the rocket flies, those of one frame in one place
int FX_TrailDue( int *last, int now ) {
	int		count;

	for ( count = 0; *last < now && count < 64; count++ ) {
		*last += 12;
	}
	if ( *last < now ) {
		*last = now;
	}
	return count;
}

void FX_SpreadDelay( fxParticle_t *particle, const efxPrim_t *prim, int time, int index, int count ) {
	if ( !( prim->spawnFlags & EFXS_EVENDISTRIBUTION ) || !prim->delay.set || count < 1 ) {
		return;
	}
	particle->born = time + (int)( prim->delay.min + ( prim->delay.max - prim->delay.min ) * index / count );
}

void FX_Place( fxState_t *state, const vec3_t origin, vec3_t axis[3] ) {
	vec3_t	local;

	VectorCopy( state->origin, local );
	ToWorld( local, axis, state->origin );
	VectorAdd( state->origin, origin, state->origin );
	VectorCopy( state->velocity, local );
	ToWorld( local, axis, state->velocity );
}

static void Walk( const char *path, int time, int depth, fxLoad_t load, fxSpawn_t spawn, fxRandom_t rnd ) {
	const efxEffect_t	*effect = load( path );
	char				child[MAX_QPATH];
	int					i, j, count;

	if ( !effect ) {
		return;
	}
	for ( i = 0; i < effect->numPrims; i++ ) {
		const efxPrim_t	*prim = &effect->prims[i];
		const efxList_t	*list = &prim->lists[EFXL_PLAYFX];
		int				delay;

		if ( prim->type != EFX_FXRUNNER ) {
			spawn( effect, prim, time );
			continue;
		}
		if ( depth >= 4 || !list->count ) {
			continue;
		}
		delay = prim->delay.set ? (int)prim->delay.min : 0;
		count = FX_SpawnCount( prim, rnd );
		for ( j = 0; j < count && j < 8; j++ ) {
			int	item = list->first + (int)( rnd() * list->count );

			if ( item >= list->first + list->count ) {
				item = list->first + list->count - 1;
			}
			FX_EffectPath( effect->items[item], child, sizeof( child ) );
			Walk( child, time + delay, depth + 1, load, spawn, rnd );
		}
	}
}

void FX_Walk( const char *path, int time, fxLoad_t load, fxSpawn_t spawn, fxRandom_t rnd ) {
	Walk( path, time, 0, load, spawn, rnd );
}

void FX_TagPlace( const vec3_t origin, vec3_t axis[3], const vec3_t tagOrigin, vec3_t tagAxis[3],
	vec3_t outOrigin, vec3_t outAxis[3] ) {
	int	i;

	VectorCopy( origin, outOrigin );
	for ( i = 0; i < 3; i++ ) {
		VectorMA( outOrigin, tagOrigin[i], axis[i], outOrigin );
	}
	MatrixMultiply( tagAxis, axis, outAxis );
}
