// The view from the Flak 88 is where the stock game has it: viewpos there reads
// -146 5957 62 on the gun at -171 5915 -7 that faces 281
#include <math.h>
#include "q_shared.h"
#include "bg_vehicle_gun.h"
#include "test.h"

int main( void ) {
	vec3_t	gun = { -171, 5915, -7 }, eye;

	BG_VehicleGunEye( gun, 281, eye );
	CHECK( fabs( eye[0] + 146 ) < 1 && fabs( eye[1] - 5957 ) < 1 && fabs( eye[2] - 62 ) < 0.1f );
	return TEST_RESULT();
}
