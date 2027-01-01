// What becomes of the body a player leaves behind (cloneplayer, respawn).
#ifndef G_CORPSE_H
#define G_CORPSE_H

// msec before the body is removed, 0 to leave it until its place in the body
// queue is needed for a newer one
int			G_CorpseRemovalDelay( void );

// whether shots can damage the body, of a player who died with this health
qboolean	G_CorpseTakesDamage( int health );

#endif
