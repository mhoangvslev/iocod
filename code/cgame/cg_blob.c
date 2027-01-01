#include "../qcommon/q_shared.h"
#include "cg_blob.h"

qboolean CG_DamageBlobShows( qhandle_t shader, float damage, int elapsed, int duration ) {
	// a sprite without its shader is drawn as a grey square over the whole view
	return shader && damage && elapsed > 0 && elapsed < duration;
}
