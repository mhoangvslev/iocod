// after g_local.h, which has no include guard

// sends the element's command unless this client just got the very same one:
// beginning in a level sends every element twice over in one frame
void G_HudSendElement( int clientNum, int id, const char *cmd, int time );
// what was sent no longer stands, after a delete or reset
void G_HudForgetSent( void );
void G_HudSendToAll( const gclient_t *clients, int maxclients, const char *cmd );
