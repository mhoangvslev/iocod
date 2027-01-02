// Call of Duty takes United Offensive's upgrades when both are installed
#ifndef FS_UNDERLAY_H
#define FS_UNDERLAY_H

#include "q_shared.h"

#define FS_UNDERLAY_GAME "uo"

// whether United Offensive's packs go beneath the game being started
qboolean FS_UnderlayWanted( const char *game, const char *basegame, const char *mod );

// whether those packs answer for this file, opened by name or found by listing
qboolean FS_UnderlayServes( const char *name, qboolean listing );

#endif
