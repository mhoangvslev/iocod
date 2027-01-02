// Script messages (iprintln and iprintlnbold) in the player's language
void CG_LoadScriptMessages( void );
void CG_FormatScriptMessage( const char *msg, char *out, int outSize );
// A chat line from a script: what follows \x15 is translated
void CG_TranslateChat( char *text, int size );
