// Puts a spawn point on the ground, as retail's placeSpawnpoint() does
qboolean G_PlaceSpawnpoint( vec3_t origin, int passEntityNum, int contentMask, int *groundEntityNum );

// Rests a vehicle's origin on the ground under it
void G_DropVehicle( vec3_t origin, int passEntityNum, int contentMask );

// Rests a pickup placed by the map on the floor; spawnflags 1 leaves it hanging
void G_DropPlacedWeapon( vec3_t origin, int spawnflags, int passEntityNum, int contentMask );
