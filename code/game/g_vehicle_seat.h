// Jeeps and tanks people sit in.  See docs/vehicles.md.
#ifndef G_VEHICLE_SEAT_H
#define G_VEHICLE_SEAT_H

struct gentity_s;

// called for every script_vehicle as it spawns, with its vehicletype
void	G_InitVehicleSeats( struct gentity_s *vehicle, const char *vehicleType );
// the vehicle with a free seat this player looks at and could get into, or NULL
struct gentity_s	*G_VehicleSeatAimedAt( struct gentity_s *player );
// names it to the player's client for the hint; after G_VehicleGunHint
void	G_VehicleSeatHint( struct gentity_s *player );
// into the first free seat, the driver's first
void	G_VehicleSeatEnter( struct gentity_s *vehicle, struct gentity_s *player );
// to the next (dir 1) or previous (-1) free seat
void	G_VehicleSeatChange( struct gentity_s *player, int dir );
// out, if in one, and then returns qtrue
int		G_VehicleSeatLeave( struct gentity_s *player );

#endif
