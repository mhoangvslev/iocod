// Draws another player from the models the server's character script gave them
// (CS_CHARACTERS): the body posed by a stock animation, the head, gear and
// weapon skinned on that pose.  Standing idle only so far.
#include "cg_local.h"

#ifdef STANDALONE

#include "../game/bg_character.h"

typedef struct {
	char		text[MAX_INFO_STRING];		// CS_CHARACTERS as last read
	character_t	character;
	qhandle_t	models[CHARACTER_MAX_PARTS];
} cgCharacter_t;

static cgCharacter_t characters[MAX_CLIENTS];

static cgCharacter_t *CG_CharacterForClient( int clientNum ) {
	cgCharacter_t	*c = &characters[clientNum];
	const char		*text = CG_ConfigString( CS_CHARACTERS + clientNum );
	int				i;

	// a new map or renderer forgets the handles; cg_t is cleared with them
	if ( !strcmp( c->text, text ) && cg.charactersLoaded[clientNum] ) {
		return c;
	}
	cg.charactersLoaded[clientNum] = qtrue;
	Q_strncpyz( c->text, text, sizeof( c->text ) );
	BG_CharacterDecode( c->text, &c->character );

	for ( i = 0; i < c->character.numParts; i++ ) {
		// each client gets its own copy: the pose is held in the model
		c->models[i] = trap_R_RegisterModel( va( "%s?%i",
			CG_ConfigString( CS_MODELS + c->character.parts[i].model ), clientNum ) );
	}
	return c;
}

void CG_DrawCharacter( centity_t *cent ) {
	const entityState_t	*es = &cent->currentState;
	cgCharacter_t		*c;
	refEntity_t			ent;
	vec3_t				angles;
	qhandle_t			anim;
	int					i, frames;
	float				frame = 0.0f;

	// no death animations yet
	if ( es->eFlags & ( EF_NODRAW | EF_DEAD ) ) {
		return;
	}
	c = CG_CharacterForClient( es->clientNum );
	if ( !c->character.numParts || !c->models[0] ) {
		return;
	}

	anim = trap_R_RegisterXAnim( "pb_stand_alert" );
	frames = trap_R_XAnimNumFrames( anim );
	if ( frames > 1 ) {
		frame = fmod( cg.time * 0.001 * trap_R_XAnimFramerate( anim ), frames );
	}
	trap_R_UpdateXModelPose( c->models[0], anim, frame );

	memset( &ent, 0, sizeof( ent ) );
	ent.reType = RT_MODEL;
	ent.renderfx = RF_LIGHTING_ORIGIN;
	VectorCopy( cent->lerpOrigin, ent.origin );
	VectorCopy( cent->lerpOrigin, ent.oldorigin );
	VectorCopy( cent->lerpOrigin, ent.lightingOrigin );
	VectorClear( angles );
	angles[YAW] = cent->lerpAngles[YAW];
	AnglesToAxis( angles, ent.axis );

	for ( i = 0; i < c->character.numParts; i++ ) {
		if ( !c->models[i] ) {
			continue;
		}
		if ( i ) {
			trap_R_AttachXModelPose( c->models[i], c->models[0], c->character.parts[i].tag );
		}
		ent.hModel = c->models[i];
		trap_R_AddRefEntityToScene( &ent );
	}
}

#endif // STANDALONE
