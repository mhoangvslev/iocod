// Reloading, as United Offensive's PM_Weapon does it (docs/weapons-and-damage.md)
#include "q_shared.h"
#include "bg_reload_cod1.h"

static int Msec( float seconds ) {
	return (int)( seconds * 1000.0f + 0.5f );
}

qboolean BG_WeaponCanReload( const weaponDef_t *def, int clip, int reserve ) {
	if ( reserve <= 0 || clip >= def->clipSize ) {
		return qfalse;
	}
	if ( def->noPartialReload ) {
		if ( def->reloadAmmoAdd && def->reloadAmmoAdd < def->clipSize ) {
			return def->clipSize - clip >= def->reloadAmmoAdd;
		}
		return clip == 0;
	}
	return qtrue;
}

static qboolean Starting( const reload_t *reload ) {
	return reload->state == RELOAD_START || reload->state == RELOAD_START_LAST;
}

static int AddRounds( const weaponDef_t *def, const reload_t *reload, int *clip, int *reserve ) {
	int add = def->clipSize - *clip;
	int group = Starting( reload ) ? def->reloadStartAdd : def->reloadAmmoAdd;

	if ( Starting( reload ) && !group ) {
		return 0;
	}
	if ( add > *reserve ) {
		add = *reserve;
	}
	if ( group && group < def->clipSize && add > group ) {
		add = group;
	}
	if ( add <= 0 ) {
		return 0;
	}
	*clip += add;
	*reserve -= add;
	return RELOAD_EV_ADD;
}

static int BeginLoop( const weaponDef_t *def, reload_t *reload, int clip ) {
	qboolean	empty = !clip && !Q_stricmp( def->weaponType, "bullet" );
	int			add = Msec( def->reloadAddTime );

	reload->state = RELOAD_LOOP;
	reload->time = Msec( empty ? def->reloadEmptyTime : def->reloadTime );
	if ( reload->time <= 0 ) {
		reload->time = 1;
	}
	reload->addTime = ( add && add < reload->time ) ? add : reload->time;
	return RELOAD_EV_LOOP;
}

static int Begin( const weaponDef_t *def, reload_t *reload, int clip ) {
	int time, add;

	if ( !def->segmentedReload || !def->reloadStartTime ) {
		return BeginLoop( def, reload, clip );
	}
	time = Msec( def->reloadStartTime );
	add = Msec( def->reloadStartAddTime );
	reload->state = RELOAD_START;
	reload->time = time;
	reload->addTime = add < time ? add : time;
	return RELOAD_EV_START;
}

// the state's time is over: another group, the closing move, or ready
static int Next( const weaponDef_t *def, reload_t *reload, int clip, int reserve ) {
	if ( reload->state != RELOAD_END && def->segmentedReload ) {
		qboolean more = reload->state == RELOAD_START || reload->state == RELOAD_LOOP
			|| ( reload->state == RELOAD_START_LAST && !clip );

		if ( more && BG_WeaponCanReload( def, clip, reserve ) ) {
			return BeginLoop( def, reload, clip );
		}
		if ( def->reloadEndTime ) {
			reload->state = RELOAD_END;
			reload->time = Msec( def->reloadEndTime );
			return RELOAD_EV_END;
		}
	}
	reload->state = RELOAD_NONE;
	reload->time = 0;
	return RELOAD_EV_DONE;
}

int BG_ReloadStep( const weaponDef_t *def, reload_t *reload, int *clip, int *reserve, int msec,
	qboolean want, qboolean interrupt, qboolean ready ) {
	int events = 0;

	if ( reload->state == RELOAD_NONE ) {
		// an empty weapon reloads by itself
		if ( ready && ( want || !*clip ) && BG_WeaponCanReload( def, *clip, *reserve ) ) {
			return Begin( def, reload, *clip );
		}
		return 0;
	}

	if ( interrupt && def->segmentedReload ) {
		if ( reload->state == RELOAD_LOOP ) {
			reload->state = RELOAD_LOOP_LAST;
		} else if ( reload->state == RELOAD_START ) {
			reload->state = RELOAD_START_LAST;
		}
	}

	reload->time -= msec;
	if ( reload->addTime > 0 ) {
		reload->addTime -= msec;
		if ( reload->addTime <= 0 ) {
			reload->addTime = 0;
			events |= AddRounds( def, reload, clip, reserve );
		}
	}
	if ( reload->time <= 0 ) {
		events |= Next( def, reload, *clip, *reserve );
	}
	return events;
}

// a magazine's own time, or the closing move of a round by round reload
qboolean BG_ReloadSightsUp( const weaponDef_t *def, const reload_t *reload ) {
	qboolean last = def->segmentedReload ? reload->state == RELOAD_END
		: reload->state == RELOAD_LOOP || reload->state == RELOAD_LOOP_LAST;

	return reload->state == RELOAD_NONE ||
		( last && reload->time <= Msec( def->adsReloadTransTime ) );
}

const char *BG_ReloadEventSound( const weaponDef_t *def, int events, int clip ) {
	if ( events & RELOAD_EV_START ) {
		return def->reloadStartSound;
	}
	if ( events & RELOAD_EV_LOOP ) {
		return !clip && def->reloadEmptySound[0] ? def->reloadEmptySound : def->reloadSound;
	}
	return events & RELOAD_EV_END ? def->reloadEndSound : "";
}
