int G_WeaponSlotNumber( const char *name );

typedef enum {
	PICKUP_NONE,	// left lying
	PICKUP_AMMO,	// of a weapon already carried
	PICKUP_WEAPON
} pickup_t;

pickup_t G_WeaponPickup( const char *const *held, int numSlots, const char *name,
	qboolean used, int *slot );
int G_NextWeaponSlot( const char *const *held, const int *ammo, int numSlots );
int G_TakeAmmo( int have, int offered, int max );
int G_PickupSlot( const char *const *held, int current, int slot, qboolean *drop );
