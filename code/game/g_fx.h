// Effects played by scripts: names go to the clients once, each play is an event
#include "../qcommon/q_shared.h"

// The script's handle of an effect, 1 up; 0 when there is no room
int G_FxRegister( const char *name );
void G_FxReset( void );
// forward may be NULL: up
void G_FxPlay( int handle, const vec3_t origin, const vec3_t forward );
// a missile's explosion effect, at the missile, facing away from what it hit:
// its weapon file's, else the impact table's for its type and the surface
struct gentity_s;
void G_FxExplode( const struct gentity_s *missile, const vec3_t normal, int surfaceFlags );
// where a bullet of a weapon of this class hits the world or a player
void G_FxBulletImpact( const char *weaponClass, const vec3_t origin, const vec3_t normal, int surfaceFlags );
