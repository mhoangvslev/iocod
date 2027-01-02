int G_WeaponSlotNumber( const char *name );

// whether asking for "slot", which holds "name", changes anything
qboolean G_SelectsSlot( int current, int slot, const char *name );

// where a thing is looked at: a brush's middle (its origin is the map's),
// anything else just above where it stands
void G_UsePoint( qboolean brush, const vec3_t origin, const vec3_t absmin,
	const vec3_t absmax, vec3_t point );
// no wall of the map between the two
qboolean G_UseSeen( const vec3_t eye, const vec3_t point, int passEntity,
	void ( *trace )( trace_t *results, const vec3_t start, const vec3_t mins,
		const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask ) );
// health after a pack worth "percent" of full health, 0 if it is not taken
int G_HealthGain( int health, int max, int percent );

// the "hint" command for a thing whose script gave it words of its own
void G_ScriptHintCommand( char *out, int size, const char *message );

// how good "point" is for the use key to somebody at "eye" looking along
// "forward": the lowest wins, -1 is out of reach or not looked at
float G_UseScore( const vec3_t eye, const vec3_t forward, const vec3_t point );

typedef enum {
	PICKUP_NONE,	// left lying
	PICKUP_AMMO,	// of a weapon already carried
	PICKUP_WEAPON
} pickup_t;

typedef enum {
	HINT_NONE,
	HINT_TAKE,	// "pick up"
	HINT_SWAP,	// for the weapon in the slot *other
	HINT_AMMO
} pickupHint_t;

// the slot an empty weapon gives way to, -1 for none with ammunition
int G_DrySwitchSlot( const char *const *held, const int *ammo, int numSlots );
// "now" rounds of a weapon whose group's other weapons hold "others", kept
// within the group's limit; never less than the "have" already there
int G_CappedAmmo( int have, int now, int others, int cap );
// what picking up a weapon already carried says; "used" is the use key
void G_PickupMessage( char *out, int size, qboolean added, qboolean used,
	qboolean clipOnly, const char *name );
void G_HintMessage( char *out, int size, pickupHint_t hint, const char *name,
	const char *current );
pickupHint_t G_PickupHint( const char *const *held, int numSlots, int current, int slot,
	const char *name, qboolean roomForAmmo, int *other );

pickup_t G_WeaponPickup( const char *const *held, int numSlots, const char *name,
	qboolean used, int *slot );
int G_NextWeaponSlot( const char *const *held, const int *ammo, int numSlots );
int G_TakeAmmo( int have, int offered, int max );
int G_PickupSlot( const char *const *held, int current, int slot, qboolean *drop );
