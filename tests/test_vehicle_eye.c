// The view from the Flak 88 is where the stock game has it: viewpos there reads
// -146 5957 62 on the gun at -171 5915 -7 that faces 281
#include <math.h>
#include "q_shared.h"
#include "bg_vehicle_gun.h"
#include "test.h"

int main( void ) {
	vec3_t	gun = { -171, 5915, -7 }, eye;
	float	mark[2][4];

	BG_VehicleGunEye( gun, 281, eye );
	CHECK( fabs( eye[0] + 146 ) < 1 && fabs( eye[1] - 5957 ) < 1 && fabs( eye[2] - 62 ) < 0.1f );

	// the dark T at the middle of the screen, as stock draws it in 640x480
	BG_VehicleGunMark( mark );
	CHECK( mark[0][0] == 300 && mark[0][1] == 240 && mark[0][2] == 40 && mark[0][3] == 2 );
	CHECK( mark[1][0] == 319 && mark[1][1] == 242 && mark[1][2] == 2 && mark[1][3] == 16 );
	// the hand under the use hint, as x, y, width, height
	BG_VehicleGunHintIcon( mark[0] );
	CHECK( mark[0][0] == 300 && mark[0][1] == 324 && mark[0][2] == 40 && mark[0][3] == 40 );
	return TEST_RESULT();
}
