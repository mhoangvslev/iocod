// On a map gun the stock game looks from the gun: in first person that is the
// view; in third person the camera follows the player from there.
#include "cg_guncamera.h"

void CG_GunCamera( qboolean onGun, qboolean thirdPerson, int viewheight, gunCamera_t *out ) {
	out->gunView = onGun && !thirdPerson;
	out->lift = onGun ? 0.0f : (float)viewheight;
}
