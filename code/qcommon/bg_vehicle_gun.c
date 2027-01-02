#include "q_shared.h"
#include "bg_vehicle_gun.h"

void BG_VehicleGunEye( const vec3_t gun, float yaw, vec3_t eye ) {
	// measured in the stock game: 36 behind the gun, 33 to its left and 69 up
	vec3_t	angles = { 0, 0, 0 }, forward, right;

	angles[YAW] = yaw;
	AngleVectors( angles, forward, right, NULL );
	VectorMA( gun, -36, forward, eye );
	VectorMA( eye, -33, right, eye );
	eye[2] += 69;
}
