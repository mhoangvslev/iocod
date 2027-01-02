// Effects played by scripts: names go to the clients once, each play is an event
#include "../qcommon/q_shared.h"
#include "../qcommon/bg_weapon_cod1.h"

// The script's handle of an effect, 1 up; 0 when there is no room
int G_FxRegister( const char *name );
void G_FxReset( void );
// forward may be NULL: up
// tell clients of a bullet that goes through smoke that fills the space
void G_SmokeShot( const vec3_t from, const vec3_t to );

void G_FxPlay( int handle, const vec3_t origin, const vec3_t forward );
// a missile's explosion effect, at the missile, facing away from what it hit:
// its weapon file's, else the impact table's for its type and the surface
struct gentity_s;
// how a missile looks in flight and what it does when it blows up, from its weapon
void G_FxMissile( struct gentity_s *missile, const weaponDef_t *weapon );
// the missile blows up: its effect and sound play, and it is no longer drawn
void G_FxExplode( struct gentity_s *missile, const vec3_t normal, int surfaceFlags );
// where a bullet of a weapon of this class hits the world or a player
// G_FxExplode for a missile that hit nothing just now: the surface is the one under it
void G_FxExplodeAtRest( struct gentity_s *missile, const vec3_t normal );
void G_FxBulletImpact( const char *weaponClass, const vec3_t origin, const vec3_t normal, int surfaceFlags );
