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

void BG_VehicleGunMark( float rects[2][4] ) {
	static const float	stock[2][4] = { { 300, 240, 40, 2 }, { 319, 242, 2, 16 } };

	memcpy( rects, stock, sizeof( stock ) );
}

void BG_VehicleMGMark( float rects[2][4] ) {
	static const float	stock[2][4] = { { 310, 240, 20, 1 }, { 319.5f, 241, 1, 9 } };

	memcpy( rects, stock, sizeof( stock ) );
}

void BG_VehicleGunHintIcon( float rect[4] ) {
	static const float	stock[4] = { 300, 324, 40, 40 };

	memcpy( rect, stock, sizeof( stock ) );
}
