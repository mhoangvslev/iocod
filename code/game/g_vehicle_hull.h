/* What makes a parked vehicle solid. See docs/vehicles.md. */
#ifndef G_VEHICLE_HULL_H
#define G_VEHICLE_HULL_H

/* Gives each script_vehicle the collision brushes of the
   script_vehicle_collmap named after its model. Call after all entities spawned. */
void G_SolidVehicles( void );

#endif
