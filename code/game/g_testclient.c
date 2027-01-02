/*
===========================================================================
g_testclient.c -- players driven from the server console.

A test client takes a client slot without a network connection and runs the
same connect, begin, menu response and usercmd paths as a real player, so
misc/load_test.py can play a match on a headless server.

  testclient add
  testclient <n> menu <menu> <response>
  testclient <n> move <forward> <right> <up>
  testclient <n> buttons [attack] [use] [melee] [ads] [reload] [crouch] [prone] [stand] [leanleft] [leanright]
  testclient <n> weapon <slot>     switch to the weapon in that slot
  testclient <n> look <pitch> <yaw>
  testclient <n> aim <other>       keep facing another client
  testclient <n> goto <other> [distance]
                                   stand next to another client
  testclient <n> walk <x> <y>      let the AI module walk it there
  testclient <n> give <weapon>     give the weapon and take it in hand
  testclient <n> place <x> <y> <z>
  testclient <n> status
  testclient <n> remove
===========================================================================
*/

#ifdef STANDALONE

#include "g_local.h"
#include "g_scr.h"
#include "g_ai.h"
#include "bg_local.h"

typedef struct {
	qboolean	active;
	usercmd_t	cmd;
	vec3_t		angles;
	int			aimAt;		// client number, or -1
	qboolean	walking;	// the AI module has the controls
} testClient_t;

static testClient_t testClients[MAX_CLIENTS];

void G_TestClientReset( void ) {
	memset( testClients, 0, sizeof( testClients ) );
	G_AI_Reset();
}

// Called from ClientConnect.  Claims the slot if it belongs to a test client.
qboolean G_TestClientConnect( int clientNum, const char *userinfo ) {
	if ( Q_stricmp( Info_ValueForKey( userinfo, "ip" ), "testclient" ) ) {
		return qfalse;
	}
	if ( !testClients[clientNum].active ) {
		testClients[clientNum].aimAt = -1;
		testClients[clientNum].active = qtrue;
	}
	return qtrue;
}

static void G_TestClientAdd( void ) {
	char		userinfo[MAX_INFO_STRING] = "";
	const char	*refused;
	int			n;

	n = trap_BotAllocateClient();
	if ( n < 0 ) {
		G_Printf( "testclient: server is full\n" );
		return;
	}

	Info_SetValueForKey( userinfo, "name", va( "testclient%i", n ) );
	Info_SetValueForKey( userinfo, "ip", "testclient" );
	Info_SetValueForKey( userinfo, "handicap", "100" );
	trap_SetUserinfo( n, userinfo );

	memset( &testClients[n], 0, sizeof( testClients[n] ) );
	testClients[n].aimAt = -1;
	testClients[n].active = qtrue;

	refused = ClientConnect( n, qtrue, qfalse );
	if ( refused ) {
		G_Printf( "testclient: connect refused: %s\n", refused );
		testClients[n].active = qfalse;
		trap_DropClient( n, "refused" );
		return;
	}
	ClientBegin( n );
	G_Printf( "testclient %i added\n", n );
}

static void G_TestClientStatus( int n ) {
	gentity_t	*ent = &g_entities[n];
	gclient_t	*cl = ent->client;
	const char	*weapon = "none";
	int			clip = 0, reserve = 0;

	if ( cl->currentWeaponSlot >= 0 ) {
		weapon = cl->weaponSlots[cl->currentWeaponSlot].name;
		clip = cl->weaponSlots[cl->currentWeaponSlot].clipAmmo;
		reserve = cl->weaponSlots[cl->currentWeaponSlot].reserveAmmo;
	}
	G_Printf( "testclient %i: team %i pm_type %i health %i weapon %s ammo %i/%i score %i origin %i %i %i\n",
		n, cl->sess.sessionTeam, cl->ps.pm_type, ent->health, weapon, clip, reserve,
		cl->ps.persistant[PERS_SCORE],
		(int)cl->ps.origin[0], (int)cl->ps.origin[1], (int)cl->ps.origin[2] );
	for ( clip = 0; clip < COD1_WEAPON_SLOT_NUM; clip++ ) {
		if ( cl->weaponSlots[clip].name[0] ) {
			G_Printf( "testclient %i: slot %i %s %i/%i\n", n, clip, cl->weaponSlots[clip].name,
				cl->weaponSlots[clip].clipAmmo, cl->weaponSlots[clip].reserveAmmo );
		}
	}
}

static void G_TestClientWalk( int n ) {
	g_aiGoal_t	goal = { G_AI_GOAL_MOVE, { 0, 0, 0 }, 16.0f };
	char		s[MAX_TOKEN_CHARS];

	trap_Argv( 3, s, sizeof( s ) );
	goal.point[0] = atof( s );
	trap_Argv( 4, s, sizeof( s ) );
	goal.point[1] = atof( s );
	G_AI_SetGoal( n, &goal );
	testClients[n].aimAt = -1;
	testClients[n].walking = qtrue;
}

// Takes the moves and view of this frame from the AI; buttons stay as set
static void G_TestClientSteer( int n ) {
	testClient_t	*tc = &testClients[n];
	playerState_t	*ps = &g_entities[n].client->ps;
	g_aiBody_t		body;
	usercmd_t		cmd;
	int				i;

	VectorCopy( ps->origin, body.origin );
	body.viewHeight = ps->viewheight;
	VectorCopy( ps->viewangles, body.viewAngles );
	memcpy( body.deltaAngles, ps->delta_angles, sizeof( body.deltaAngles ) );

	if ( G_AI_Think( n, &body, &cmd ) == G_AI_DONE ) {
		tc->walking = qfalse;
		G_Printf( "testclient %i: arrived\n", n );
	}
	tc->cmd.forwardmove = cmd.forwardmove;
	tc->cmd.rightmove = cmd.rightmove;
	tc->cmd.upmove = cmd.upmove;
	for ( i = 0; i < 3; i++ ) {
		tc->angles[i] = SHORT2ANGLE( cmd.angles[i] + ps->delta_angles[i] );
	}
}

// Returns the client number in argument arg, or -1 if it is not in the game
static int G_TestClientOther( int arg ) {
	char	s[MAX_TOKEN_CHARS];
	int		n;

	trap_Argv( arg, s, sizeof( s ) );
	n = atoi( s );
	if ( !s[0] || n < 0 || n >= level.maxclients || !g_entities[n].inuse ) {
		return -1;
	}
	return n;
}

// a distance of 0 means as near as there is room
static void G_TestClientGoto( int n, int other, float distance ) {
	static const float	distances[] = { 96.0f, 48.0f, 160.0f, 256.0f };
	gentity_t	*ent = &g_entities[n];
	gentity_t	*to = &g_entities[other];
	int			i;

	// sixty-four directions at each distance
	for ( i = 0; i < ( distance > 0 ? 1 : ARRAY_LEN( distances ) ) * 64; i++ ) {
		float	angle = ( i % 64 ) * M_PI / 32.0f;
		float	length = distance > 0 ? distance : distances[i / 64];
		vec3_t	from, spot;
		trace_t	tr;

		// a step up, so that uneven ground does not count as an obstacle
		VectorCopy( to->client->ps.origin, from );
		from[2] += STEPSIZE;
		VectorCopy( from, spot );
		spot[0] += length * cos( angle );
		spot[1] += length * sin( angle );
		// clear line from the other player, and room to stand
		trap_Trace( &tr, from, ent->r.mins, ent->r.maxs, spot,
			other, MASK_PLAYERSOLID );
		if ( tr.fraction < 1.0f || tr.startsolid ) {
			continue;
		}
		G_SetOrigin( ent, spot );
		VectorCopy( spot, ent->client->ps.origin );
		VectorClear( ent->client->ps.velocity );
		trap_LinkEntity( ent );
		return;
	}
	G_Printf( "testclient: no room next to client %i\n", other );
}

void Svcmd_TestClient_f( void ) {
	char	arg[MAX_TOKEN_CHARS];
	char	verb[MAX_TOKEN_CHARS];
	testClient_t	*tc;
	int		n, i;

	trap_Argv( 1, arg, sizeof( arg ) );
	if ( !Q_stricmp( arg, "add" ) ) {
		G_TestClientAdd();
		return;
	}

	n = atoi( arg );
	if ( !arg[0] || n < 0 || n >= level.maxclients || !testClients[n].active ) {
		G_Printf( "testclient: no test client '%s'\n", arg );
		return;
	}
	tc = &testClients[n];
	trap_Argv( 2, verb, sizeof( verb ) );

	// taking the controls back ends a walk
	if ( !Q_stricmp( verb, "move" ) || !Q_stricmp( verb, "look" )
			|| !Q_stricmp( verb, "aim" ) || !Q_stricmp( verb, "goto" ) ) {
		tc->walking = qfalse;
	}

	if ( !Q_stricmp( verb, "menu" ) ) {
		char	menu[MAX_TOKEN_CHARS];
		char	response[MAX_TOKEN_CHARS];

		trap_Argv( 3, menu, sizeof( menu ) );
		trap_Argv( 4, response, sizeof( response ) );
		G_Scr_PlayerMenuResponse( n, menu, response );
	} else if ( !Q_stricmp( verb, "move" ) ) {
		trap_Argv( 3, arg, sizeof( arg ) );
		tc->cmd.forwardmove = Com_Clamp( -127, 127, atoi( arg ) );
		trap_Argv( 4, arg, sizeof( arg ) );
		tc->cmd.rightmove = Com_Clamp( -127, 127, atoi( arg ) );
		trap_Argv( 5, arg, sizeof( arg ) );
		tc->cmd.upmove = Com_Clamp( -127, 127, atoi( arg ) );
	} else if ( !Q_stricmp( verb, "buttons" ) ) {
		tc->cmd.buttons = 0;
		for ( i = 3; i < trap_Argc(); i++ ) {
			trap_Argv( i, arg, sizeof( arg ) );
			if ( !Q_stricmp( arg, "attack" ) ) {
				tc->cmd.buttons |= BUTTON_ATTACK;
			} else if ( !Q_stricmp( arg, "use" ) ) {
				tc->cmd.buttons |= BUTTON_USE_HOLDABLE;
			} else if ( !Q_stricmp( arg, "melee" ) ) {
				tc->cmd.buttons |= BUTTON_MELEE;
			} else if ( !Q_stricmp( arg, "ads" ) ) {
				tc->cmd.buttons |= BUTTON_ADS;
			} else if ( !Q_stricmp( arg, "reload" ) ) {
				tc->cmd.buttons |= BUTTON_RELOAD;
			} else if ( !Q_stricmp( arg, "crouch" ) ) {
				tc->cmd.buttons |= BUTTON_CROUCH;
			} else if ( !Q_stricmp( arg, "prone" ) ) {
				tc->cmd.buttons |= BUTTON_PRONE;
			} else if ( !Q_stricmp( arg, "stand" ) ) {
				tc->cmd.buttons |= BUTTON_STAND;
			} else if ( !Q_stricmp( arg, "leanleft" ) ) {
				tc->cmd.buttons |= BUTTON_LEAN_LEFT;
			} else if ( !Q_stricmp( arg, "leanright" ) ) {
				tc->cmd.buttons |= BUTTON_LEAN_RIGHT;
			}
		}
	} else if ( !Q_stricmp( verb, "weapon" ) ) {
		trap_Argv( 3, arg, sizeof( arg ) );
		i = atoi( arg );
		if ( i >= 0 && i < COD1_WEAPON_SLOT_NUM
			&& g_entities[n].client->weaponSlots[i].name[0] ) {
			G_SendSlotWeapon( &g_entities[n], i );
		}
	} else if ( !Q_stricmp( verb, "look" ) ) {
		tc->aimAt = -1;
		trap_Argv( 3, arg, sizeof( arg ) );
		tc->angles[PITCH] = atof( arg );
		trap_Argv( 4, arg, sizeof( arg ) );
		tc->angles[YAW] = atof( arg );
	} else if ( !Q_stricmp( verb, "aim" ) ) {
		tc->aimAt = G_TestClientOther( 3 );
	} else if ( !Q_stricmp( verb, "goto" ) ) {
		int other = G_TestClientOther( 3 );
		if ( other >= 0 && other != n ) {
			trap_Argv( 4, arg, sizeof( arg ) );
			G_TestClientGoto( n, other, atof( arg ) );
		}
	} else if ( !Q_stricmp( verb, "walk" ) ) {
		G_TestClientWalk( n );
	} else if ( !Q_stricmp( verb, "give" ) ) {
		trap_Argv( 3, arg, sizeof( arg ) );
		if ( !G_Scr_GiveWeaponInHand( &g_entities[n], arg ) ) {
			G_Printf( "testclient: cannot give '%s'\n", arg );
		}
	} else if ( !Q_stricmp( verb, "place" ) ) {
		vec3_t	spot;

		for ( i = 0; i < 3; i++ ) {
			trap_Argv( 3 + i, arg, sizeof( arg ) );
			spot[i] = atof( arg );
		}
		G_SetOrigin( &g_entities[n], spot );
		VectorCopy( spot, g_entities[n].client->ps.origin );
		VectorClear( g_entities[n].client->ps.velocity );
		trap_LinkEntity( &g_entities[n] );
	} else if ( !Q_stricmp( verb, "status" ) ) {
		G_TestClientStatus( n );
	} else if ( !Q_stricmp( verb, "remove" ) ) {
		tc->active = qfalse;
		trap_DropClient( n, "removed" );
	} else {
		G_Printf( "testclient: unknown command '%s'\n", verb );
	}
}

/*
Sends each test client's usercmd and drains the commands the server queued
for it.  Called once per server frame.
*/
void G_TestClientFrame( void ) {
	char	message[MAX_STRING_CHARS];
	int		n, i;

	for ( n = 0; n < level.maxclients; n++ ) {
		testClient_t	*tc = &testClients[n];
		gentity_t		*ent = &g_entities[n];

		if ( !tc->active ) {
			continue;
		}
		if ( !ent->inuse || ent->client->pers.connected != CON_CONNECTED ) {
			continue;
		}

		// these overflow and drop the client if nobody reads them
		while ( trap_BotGetServerCommand( n, message, sizeof( message ) ) ) {
			if ( trap_Cvar_VariableIntegerValue( "developer" ) ) {
				G_Printf( "testclient %i got: %s\n", n, message );
			}
		}

		if ( tc->aimAt >= 0 && g_entities[tc->aimAt].inuse ) {
			vec3_t	dir;

			VectorSubtract( g_entities[tc->aimAt].client->ps.origin, ent->client->ps.origin, dir );
			vectoangles( dir, tc->angles );
		}

		if ( tc->walking ) {
			G_TestClientSteer( n );
		}

		for ( i = 0; i < 3; i++ ) {
			tc->cmd.angles[i] = ANGLE2SHORT( tc->angles[i] ) - ent->client->ps.delta_angles[i];
		}
		tc->cmd.serverTime = level.time;
		tc->cmd.weapon = ent->client->ps.weapon;
		trap_BotUserCommand( n, &tc->cmd );
	}
}

#endif // STANDALONE
