// Server commands for the sounds scripts play. See docs/sound.md.
#ifndef G_SOUND_H
#define G_SOUND_H

#include "../qcommon/q_shared.h"

// 'snd "<alias>"' for the client's own ears, or with an entity and a place in
// the world. qfalse if the name cannot be sent.
qboolean G_SoundCommand( char *out, int size, const char *alias, int entnum, const float *origin );

#endif
