// A gun that is a vehicle to the scripts (the Flak 88), as client and server
// share it.  Include q_shared.h first.
#ifndef BG_VEHICLE_GUN_H
#define BG_VEHICLE_GUN_H

// where the gunner's view is, from the gun's origin and the way it points
void	BG_VehicleGunEye( const vec3_t gun, float yaw, vec3_t eye );
// the gunner's mark: two bars as x, y, width, height on a 640x480 screen
void	BG_VehicleGunMark( float rects[2][4] );
// the same for the machine gun of a jeep or tank
void	BG_VehicleMGMark( float rects[2][4] );
// the icon under the use hint, the same way
void	BG_VehicleGunHintIcon( float rect[4] );

#endif
