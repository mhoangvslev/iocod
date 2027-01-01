// When the engine itself puts a dead player back in the game
// The engine's share of counting a death (PERS_KILLED)
void G_EngineCountDeath( int *deaths );
qboolean G_ForceRespawnDue( qboolean scripted, int seconds, int now, int diedAt );
