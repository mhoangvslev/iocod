#include "g_local.h"
#include "g_vehicle_hull.h"

/*
A collmap is a brush model around its own origin, one for each vehicle model.
The vehicle keeps its visible model, so the brushes go on a second, unseen
entity, which the client also predicts against.
*/
static void AddHull( gentity_t *vehicle, const char *brushModel ) {
	gentity_t *hull = G_Spawn();

	hull->classname = "vehicle_hull";
	hull->s.eType = ET_INVISIBLE;
	trap_SetBrushModel( hull, brushModel );
	// retail's clip brushes stop bodies, not bullets
	hull->r.contents = CONTENTS_PLAYERCLIP;
	G_SetOrigin( hull, vehicle->s.origin );
	VectorCopy( vehicle->s.angles, hull->s.apos.trBase );
	VectorCopy( vehicle->s.angles, hull->r.currentAngles );
	trap_LinkEntity( hull );
	vehicle->hull = hull;
}

void G_SolidVehicles( void ) {
	int i, j, count = level.num_entities;

	for ( i = MAX_CLIENTS; i < count; i++ ) {
		gentity_t *vehicle = &g_entities[i];

		if ( !vehicle->inuse || !vehicle->model ||
			 Q_stricmp( vehicle->classname, "script_vehicle" ) ) {
			continue;
		}
		for ( j = MAX_CLIENTS; j < count; j++ ) {
			gentity_t *map = &g_entities[j];

			if ( map->inuse && map->model && map->targetname &&
				 !Q_stricmp( map->classname, "script_vehicle_collmap" ) &&
				 !Q_stricmp( map->targetname, vehicle->model ) ) {
				AddHull( vehicle, map->model );
				break;
			}
		}
	}
}
