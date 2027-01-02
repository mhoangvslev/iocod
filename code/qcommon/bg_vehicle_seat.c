#include "q_shared.h"
#include "bg_vehicle_seat.h"

const char *BG_VehicleHintString( int kind ) {
	static const char	*hints[VEHICLE_KINDS] = {
		"GMI_VEHICLE_FLAK88_HINT", "GMI_VEHICLE_JEEP_HINT", "GMI_VEHICLE_SHERMAN_HINT",
		"GMI_VEHICLE_HORCH_HINT", "GMI_VEHICLE_PANZERIV_HINT"
	};

	return kind >= 0 && kind < VEHICLE_KINDS ? hints[kind] : "";
}

// as the stock game has them, measured on the Willys and the Sherman
const char *BG_VehicleSeatEye( int seat, qboolean tank, vec3_t offset ) {
	VectorClear( offset );
	if ( seat == SEAT_GUNNER ) {
		return "tag_secondary_view";
	}
	if ( tank ) {
		VectorSet( offset, 0, -9, -23 );
		return "tag_chasecam";
	}
	VectorSet( offset, -11, 0, 32 );
	return seat == SEAT_PASSENGER ? "tag_passenger" : "tag_player";
}

const char *BG_VehicleSeatIcon( int seat, qboolean tank ) {
	if ( tank ) {
		return seat == SEAT_GUNNER ? "gfx/hud/hud@tank_machinegun" : "gfx/hud/hud@tank_maingun";
	}
	return seat == SEAT_GUNNER ? "gfx/hud/hud@jeep_gunner_1" :
		seat == SEAT_PASSENGER ? "gfx/hud/hud@jeep_passenger_1" : "gfx/hud/hud@jeep_driver_1";
}

int BG_VehicleAmmoRaise( int ownerDraw, int seat ) {
	if ( seat != SEAT_PASSENGER ) {
		return 0;
	}
	// the stock places: the backdrop 21 up, the counts and the fire mode 20
	return ownerDraw == 6 ? 21 : ownerDraw == 5 || ownerDraw == 83 ? 20 : 0;
}
