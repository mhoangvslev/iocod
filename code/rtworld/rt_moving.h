// What the game works out about the things that move, before it hands them to the tracer
#ifndef RT_MOVING_H
#define RT_MOVING_H

#include <stdint.h>

// A vertex whose first lightmap coordinate holds this has a normal, packed, in the second
#define RT_HAS_NORMAL 0xFFFFFFFFu

// Three signed bytes, as GLSL's unpackSnorm4x8 reads them
uint32_t RT_PackNormal(const float normal[3]);

// The light an additive surface of an effect gives off, laid out as the tracer takes a flash:
// position, reach, colour and a spare. points holds numPoints corners of it, colour is the
// average of its picture times the effect's tint. Returns 0 for what is too small or too dim.
int RT_GlowLight(const float (*points)[3], int numPoints, const float colour[3], float light[8]);

// Adds a light to a list, or folds it into one already close to it: an explosion is many sprites.
// When the list is full the weakest gives way.
void RT_AddLight(float (*list)[8], int *count, int max, const float light[8]);

#endif
