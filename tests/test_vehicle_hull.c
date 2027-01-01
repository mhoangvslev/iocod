// A parked vehicle is solid where its collmap brushes say
#include "g_local.h"
#include "g_vehicle_hull.h"
#include "test.h"

gentity_t g_entities[MAX_GENTITIES];
level_locals_t level;

static char brushModel[16];
static int linked;

gentity_t *G_Spawn(void) {
	gentity_t *ent = &g_entities[level.num_entities++];

	ent->inuse = qtrue;
	return ent;
}
void G_SetOrigin(gentity_t *ent, vec3_t origin) { VectorCopy(origin, ent->r.currentOrigin); }
void trap_SetBrushModel(gentity_t *ent, const char *name) {
	(void)ent;
	Q_strncpyz(brushModel, name, sizeof(brushModel));
}
void trap_LinkEntity(gentity_t *ent) { (void)ent; linked++; }

static gentity_t *Add(char *classname, char *model, char *targetname) {
	gentity_t *ent = G_Spawn();

	ent->classname = classname;
	ent->model = model;
	ent->targetname = targetname;
	return ent;
}

int main(void) {
	gentity_t *tank, *other, *hull;

	level.num_entities = MAX_CLIENTS;
	// the collmap may come before or after the vehicles that use it
	tank = Add("script_vehicle", "xmodel/tank", "tank1");
	VectorSet(tank->s.origin, 10, 20, 30);
	VectorSet(tank->s.angles, 0, 90, 0);
	other = Add("script_vehicle", "xmodel/boat", NULL);
	Add("script_vehicle_collmap", "*7", "xmodel/tank");
	Add("script_model", "xmodel/tank", NULL);

	G_SolidVehicles();

	hull = tank->hull;
	CHECK(hull != NULL);
	CHECK(linked == 1);
	CHECK(!other->hull);
	if (hull) {
		CHECK(!strcmp(brushModel, "*7"));
		CHECK(hull->s.eType == ET_INVISIBLE);
		CHECK(hull->r.contents == CONTENTS_PLAYERCLIP);
		CHECK(hull->r.currentOrigin[2] == 30);
		CHECK(hull->r.currentAngles[YAW] == 90 && hull->s.apos.trBase[YAW] == 90);
	}
	return TEST_RESULT();
}
