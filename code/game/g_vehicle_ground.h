// How a parked vehicle rests on uneven ground.
#ifndef G_VEHICLE_GROUND_H
#define G_VEHICLE_GROUND_H

#include "../qcommon/q_shared.h"
#include "../qcommon/xmodel_file.h"

/* Tilts the vehicle, and moves it up or down, so that it lies along the ground
 * under its wheel tags.  angles[YAW] says which way it faces and origin where it
 * roughly stands.  Leaves both alone for a model with too few wheels. */
void G_FitVehicleToGround( vec3_t origin, vec3_t angles, const xmBone_t *bones, int numBones,
		int passEntityNum, int contentMask );

/* The same for a model by name, "xmodel/...". */
void G_FitVehicleModelToGround( vec3_t origin, vec3_t angles, const char *model,
		int passEntityNum, int contentMask );

#endif
