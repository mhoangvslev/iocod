// self viewkick(force, source). See docs/scripting.md.
#ifndef G_SCR_VIEWKICK_H
#define G_SCR_VIEWKICK_H

// Queues the view kick of a hit from source, without taking health. force is
// retail's 0 to 127, a percentage of the player's full health.
void G_ScrViewKick( gentity_t *ent, float force, const vec3_t source );

#endif
