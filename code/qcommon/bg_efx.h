// Reader for the effect files (fx/*.efx) of Call of Duty. Format: docs/effects.md
#ifndef BG_EFX_H
#define BG_EFX_H

#include "q_shared.h"

#define EFX_MAX_PRIMS	32
#define EFX_MAX_ITEMS	96		// shader, model, sound and child effect names of one effect
#define EFX_NAME_LEN	64

typedef enum {
	EFX_PARTICLE, EFX_LINE, EFX_TAIL, EFX_CYLINDER, EFX_EMITTER, EFX_ORIENTEDPARTICLE,
	EFX_DECAL, EFX_LIGHT, EFX_FXRUNNER, EFX_SOUND, EFX_CAMERASHAKE, EFX_NUM_TYPES
} efxType_t;

// "flags" of a primitive
#define EFXF_USEALPHA			0x00001
#define EFXF_USEPHYSICS			0x00002
#define EFXF_EXPENSIVEPHYSICS	0x00004
#define EFXF_RELATIVE			0x00008
#define EFXF_USEMODEL			0x00010
#define EFXF_IMPACTKILLS		0x00020
#define EFXF_SETSHADERTIME		0x00040
#define EFXF_EMITFX				0x00080
#define EFXF_DEATHFX			0x00100
#define EFXF_IMPACTFX			0x00200
#define EFXF_DEPTHHACK			0x00400
#define EFXF_CLAMPROTATION		0x00800
#define EFXF_CLAMPVELOCITY		0x01000
#define EFXF_CLAMPVELOCITYX		0x02000
#define EFXF_CLAMPVELOCITYY		0x04000
#define EFXF_CLAMPVELOCITYZ		0x08000
#define EFXF_CONTINUALLIGHTING	0x10000

// "spawnflags" of a primitive
#define EFXS_EVENDISTRIBUTION	0x0001
#define EFXS_RGBCOMPONENTLERP	0x0002
#define EFXS_ABSOLUTEVEL		0x0004
#define EFXS_ABSOLUTEACCEL		0x0008
#define EFXS_ORGONCYLINDER		0x0010
#define EFXS_ORGONSPHERE		0x0020
#define EFXS_AXISFROMSPHERE		0x0040
#define EFXS_CHEAPORGCALC		0x0080
#define EFXS_AFFECTEDBYWIND		0x0100
#define EFXS_ROTAROUNDFWD		0x0200
#define EFXS_OPPOSITEROTATION	0x0400
#define EFXS_OPPOSITEACCEL		0x0800

// "flags" inside rgb, alpha, size, size2 and length
#define EFXC_LINEAR		0x01
#define EFXC_NONLINEAR	0x02
#define EFXC_WAVE		0x04
#define EFXC_RANDOM		0x08
#define EFXC_CLAMP		0x10

// A value picked between min and max. "set" is false when the file does not give it.
typedef struct {
	float		min, max;
	qboolean	set;
} efxRange_t;

typedef struct {
	vec3_t		min, max;
	qboolean	set;
} efxVecRange_t;

// How a value changes over the life of a primitive
typedef struct {
	efxRange_t	start, end, parm;
	int			flags;
} efxCurve_t;

typedef enum {
	EFXL_SHADERS, EFXL_MODELS, EFXL_SOUNDS, EFXL_PLAYFX, EFXL_EMITFX, EFXL_IMPACTFX, EFXL_DEATHFX,
	EFXL_NUM_LISTS
} efxListType_t;

typedef struct {
	int		first, count;		// into efxEffect_t.items
} efxList_t;

typedef struct {
	efxType_t		type;
	int				flags, spawnFlags;

	efxRange_t		count, life, delay, cullRange, radius, height, rotation, rotationDelta,
					gravity, bounce, density, variance, intensity, wind,
					rotationAccel, rotationClamp, nonUniformScale;
	efxVecRange_t	origin, origin2, velocity, acceleration, angle, angleDelta,
					velocityClamp;

	efxVecRange_t	rgbStart, rgbEnd;
	efxRange_t		rgbParm;
	int				rgbFlags;
	efxCurve_t		alpha, size, size2, length;

	efxList_t		lists[EFXL_NUM_LISTS];
} efxPrim_t;

typedef struct {
	int			numPrims, numItems;
	int			numSkipped;		// keys, blocks and entries that were not taken in
	efxPrim_t	prims[EFX_MAX_PRIMS];
	char		items[EFX_MAX_ITEMS][EFX_NAME_LEN];
} efxEffect_t;

// Fills effect from the text of an .efx file. False if the file holds no primitive.
qboolean BG_ParseEfx( const char *text, efxEffect_t *effect );

#endif
