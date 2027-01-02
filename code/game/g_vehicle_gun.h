// A gun a player can man that is a vehicle to the scripts: the Flak 88
// (script_vehicle whose definition is artillery).  See docs/vehicles.md.
#ifndef G_VEHICLE_GUN_H
#define G_VEHICLE_GUN_H

struct gentity_s;

#define VEHICLE_GUN_RANGE	128.0f	// from the eye to the gun's collision

// called for every script_vehicle as it spawns, with its vehicletype and the
// map's "harc", degrees it may turn either side (0 for no limit of its own)
void	G_InitVehicleGun( struct gentity_s *vehicle, const char *vehicleType, float harc );
// the free gun this player is looking at and could get on, NULL for none
struct gentity_s	*G_VehicleGunAimedAt( struct gentity_s *player );
void	G_VehicleGunMount( struct gentity_s *vehicle, struct gentity_s *player );
// tells the player's client which gun that is, for the hint
void	G_VehicleGunHint( struct gentity_s *player );
// off the gun if on one of these, and then returns qtrue
int		G_VehicleGunDismount( struct gentity_s *player );

// the scripts' FireTurret, isTurretReady and get_fire_time (msec left to reload)
qboolean G_VehicleGunFire( struct gentity_s *vehicle );
qboolean G_VehicleGunReady( struct gentity_s *vehicle );
int G_VehicleGunFireTime( struct gentity_s *vehicle );
#endif
