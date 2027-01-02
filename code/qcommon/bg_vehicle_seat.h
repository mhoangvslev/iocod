// Seats in jeeps and tanks, as client and server share them.  Include
// q_shared.h first.
#ifndef BG_VEHICLE_SEAT_H
#define BG_VEHICLE_SEAT_H

// the scripts' seat numbers; 0 is a gun manned on foot (the Flak 88)
#define SEAT_DRIVER		1
#define SEAT_GUNNER		2
#define SEAT_PASSENGER	3

// which vehicle a use hint is about
typedef enum {
	VEHICLE_FLAK88,
	VEHICLE_JEEP,
	VEHICLE_SHERMAN,
	VEHICLE_HORCH,
	VEHICLE_PANZERIV,
	VEHICLE_KINDS
} vehicleKind_t;

const char	*BG_VehicleHintString( int kind );

// where a seat's view is: a tag of the model and an offset from it, forward,
// left and up.  tank: the model has no passenger's tag
const char	*BG_VehicleSeatEye( int seat, qboolean tank, vec3_t offset );

// the HUD's picture of which seat one is in, over the vehicle's outline
const char	*BG_VehicleSeatIcon( int seat, qboolean tank );

// how far up (640x480) an ammo counter ownerdraw moves in this seat
int			BG_VehicleAmmoRaise( int ownerDraw, int seat );

// a sitting passenger's eye above their feet
#define PASSENGER_VIEWHEIGHT	32

#endif
