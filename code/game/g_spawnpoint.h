// Puts a spawn point on the ground, as retail's placeSpawnpoint() does
qboolean G_PlaceSpawnpoint( vec3_t origin, int passEntityNum, int contentMask, int *groundEntityNum );

// Rests a vehicle's origin on the ground under it
void G_DropVehicle( vec3_t origin, int passEntityNum, int contentMask );
