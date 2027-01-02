#include "g_scr_level.h"

static void RunMain( gsc_Context *ctx, const char *script )
{
	int status = gsc_call( ctx, script, "main", 0 );

	if ( status != GSC_OK && status != GSC_NOT_FOUND ) {
		Com_Printf( "GSC: error in %s::main (status %d)\n", script, status );
	}
	// one startup tick only: gametype scripts spawn threads that never finish
	gsc_update( ctx, 0.0f );
}

void G_Scr_RunLevelMains( gsc_Context *ctx, const char *mapScript, qboolean mapOk,
		const char *gametypeScript, qboolean gametypeOk )
{
	// The map goes first: the gametype deletes the entities of other gametypes
	// and some maps copy those, as mp_foy does with its wrecked bunkers
	if ( mapOk ) {
		RunMain( ctx, mapScript );
	}
	if ( gametypeOk ) {
		RunMain( ctx, gametypeScript );
	}
}

static char heldScript[MAX_QPATH];

void G_Scr_HoldLevelMain( const char *script )
{
	Q_strncpyz( heldScript, script ? script : "", sizeof( heldScript ) );
}

void G_Scr_RunHeldLevelMain( gsc_Context *ctx )
{
	char script[MAX_QPATH];

	if ( !heldScript[0] ) {
		return;
	}
	Q_strncpyz( script, heldScript, sizeof( script ) );
	heldScript[0] = '\0';
	RunMain( ctx, script );
}

void G_Scr_SetModelState( entityState_t *s, qboolean isClient, char *model )
{
	// the clients draw what the entity state names; players have their own
	if ( !isClient ) {
		s->modelindex = G_ModelIndex( model );
	}
}
