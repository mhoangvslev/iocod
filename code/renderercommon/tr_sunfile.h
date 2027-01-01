// Call of Duty sun effects: the scripts/<name>.sun file named by a sky shader's "sunfile"
#ifndef TR_SUNFILE_H
#define TR_SUNFILE_H

#include "../qcommon/q_shared.h"

typedef struct {
	char  spriteShader[MAX_QPATH];
	float spriteSize;
	char  flareShader[MAX_QPATH];
	// flare half width, in pixels of a 640 wide screen, grows from minSize by maxSize
	float flareMinSize, flareMaxSize;
	float flareMinAngle, flareMaxAngle;		// degrees between the view and the sun
	float flareMaxAlpha;
	float flareFadeIn, flareFadeOut;		// seconds
	float blindMinAngle, blindMaxAngle, blindMaxDarken, blindFadeIn, blindFadeOut;
	float glareMinAngle, glareMaxAngle, glareMaxLighten, glareFadeIn, glareFadeOut;
} sunFile_t;

// false if the text holds no sun setting
qboolean SunFile_Parse( const char *text, sunFile_t *sun );

// 0 outside minAngle, 1 inside maxAngle, linear in the cosine between; dot = view . sun
float SunFile_Ramp( float dot, float minAngle, float maxAngle );

// moves current towards target, taking fadeIn or fadeOut seconds for a step of 1
float SunFile_Fade( float current, float target, float fadeIn, float fadeOut, int msec );

void SunFile_Flare( const sunFile_t *sun, float dot, float *halfSize, float *alpha );

// half width of the sun disc as a tangent of the angle it covers
float SunFile_SpriteTan( const sunFile_t *sun );

#endif
