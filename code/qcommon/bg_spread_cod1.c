// Hip fire spread, worked out the way the stock game does it
#include "q_shared.h"
#include "bg_spread_cod1.h"

#define AIM_SPREAD_MAX  255.0f
#define AIR_DECAY       0.5f
#define AIR_ADD         2.56f	// a second

float BG_AimSpreadStep( const weaponDef_t *def, float scale, const aimSpread_t *in ) {
	float decay = def->hipSpreadDecayRate;
	float add = 0;

	if ( decay == 0 ) {
		return 0;
	}

	if ( in->airborne ) {
		decay *= AIR_DECAY;
	} else if ( in->prone ) {
		decay *= def->hipSpreadProneDecay;
	} else if ( in->ducked ) {
		decay *= def->hipSpreadDuckedDecay;
	}

	if ( !in->ads ) {
		add = in->turnDelta * def->hipSpreadTurnAdd * 0.01f;
		if ( in->moving ) {
			add += def->hipSpreadMoveAdd * in->frametime;
		}
		if ( in->airborne ) {
			add += AIR_ADD * in->frametime;
		}
	}

	scale += ( add - decay * in->frametime ) * AIM_SPREAD_MAX;
	return Com_Clamp( 0, AIM_SPREAD_MAX, scale );
}

float BG_AimSpreadFire( const weaponDef_t *def, float scale, qboolean ads ) {
	if ( !ads ) {
		scale += def->hipSpreadFireAdd * AIM_SPREAD_MAX;
	}
	return Com_Clamp( 0, AIM_SPREAD_MAX, scale );
}

float BG_AimSpread( const weaponDef_t *def, float scale, qboolean prone, qboolean ducked, qboolean ads ) {
	float min, max, stance;

	if ( ads ) {
		stance = prone ? def->adsSpreadProne : ducked ? def->adsSpreadDucked : 0;
		min = stance > 0 ? stance : def->adsSpread;
	} else {
		stance = prone ? def->hipSpreadProneMin : ducked ? def->hipSpreadDuckedMin : 0;
		min = stance > 0 ? stance : def->hipSpreadStandMin;
	}
	max = def->hipSpreadMax > min ? def->hipSpreadMax : min;

	return min + ( max - min ) * Com_Clamp( 0, AIM_SPREAD_MAX, scale ) / AIM_SPREAD_MAX;
}
