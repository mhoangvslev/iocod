/* UO's vehicle definition files, vehicles/<vehicletype>. See docs/vehicles.md. */
#ifndef G_VEHICLE_DEF_H
#define G_VEHICLE_DEF_H

#include "../qcommon/q_shared.h"

/* Speeds and accelerations are held in inches per second; the files give mph. */
typedef struct {
	char	type[32];
	int		steerWheels;
	int		texureScroll;			/* the game's spelling */
	float	texureScrollScale;
	int		quadBarrel;
	int		hasGunner;
	int		numPassengers;
	char	useHintString[MAX_QPATH];

	float	maxSpeed, accel, rotRate, rotAccel;
	float	maxBodyPitch, maxBodyRoll, suspensionTravel;
	float	accelFwdRollDegrees, accelSideRollDegrees, accelSpringTension;
	float	stepsize;

	float	minsX, minsY, minsZ, maxsX, maxsY, maxsZ;
	float	collisionFrontDist, collisionBackDist;
	float	collisionDamage, collisionSpeed;
	int		bulletDamage, grenadeDamage, projectileDamage;
	float	dmgScaleFront, dmgScaleSide, dmgScaleBehind, dmgScaleUnder, dmgScaleBullet;

	char	turretWeapon[MAX_QPATH], turretAltWeapon[MAX_QPATH];
	float	turretHorizSpanLeft, turretHorizSpanRight;
	float	turretVertSpanUp, turretVertSpanDown, turretRotRate;
	char	turretGunnerWeapon[MAX_QPATH];
	float	turretGunnerHorizSpanLeft, turretGunnerHorizSpanRight;
	float	turretGunnerVertSpanUp, turretGunnerVertSpanDown, turretGunnerRotRate;

	char	lowIdleSnd[MAX_QPATH], highIdleSnd[MAX_QPATH];
	char	lowEngineSnd[MAX_QPATH], highEngineSnd[MAX_QPATH];
	float	engineSndSpeed;
	char	turretSpinSnd[MAX_QPATH], turretStopSnd[MAX_QPATH], impactSnd[MAX_QPATH];
} vehicleDef_t;

/* Reads vehicles/<name>. Keys the file lacks stay zero and unknown ones are skipped. */
qboolean G_LoadVehicleDef( const char *name, vehicleDef_t *out );

/* Whether a parked vehicle of this type is moved down (or up) onto the ground. */
qboolean G_VehicleDrops( const char *name );

#endif
