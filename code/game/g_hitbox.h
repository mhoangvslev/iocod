// Bullets against players' skeletons: each is posed here as clients draw them,
// and a bullet is tested against the boxes of the bones (xpose.h).
#pragma once

#ifdef STANDALONE

// follows each live player's movement, once a server frame
// an entity event about what a player does with their weapon
void G_HitboxEvent( const gentity_t *ent, int event );
void G_HitboxFrame( void );
void G_HitboxShutdown( void );

// trap_Trace for a bullet: players are hit on their bones, not their boxes, and
// the part hit is left for G_CalcHitLocFromPoint (g_hitloc.h)
void G_BulletTrace( trace_t *tr, vec3_t start, vec3_t end, gentity_t *attacker );

#endif
