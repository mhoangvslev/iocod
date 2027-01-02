// CoD xanim files: reading them and posing a skeleton with one.  Shared by the
// renderer and the game module.  Include q_shared.h first.
#ifndef XANIM_FILE_H
#define XANIM_FILE_H

#include "xpose.h"

// the keys of one bone's rotation (rots) or translation (trans)
typedef struct {
	int		numKeys;
	int		*frames;
	vec4_t	*rots;
} xaRotTrack_t;

typedef struct {
	int		numKeys;
	int		*frames;
	vec3_t	*trans;
} xaTransTrack_t;

typedef struct {
	char			partName[64];	// the bone
	xaRotTrack_t	rotTrack;
	xaTransTrack_t	transTrack;
} xaPartAnim_t;

typedef struct {
	int				numFrames;		// with the wrap frame of a loop
	int				numParts;
	int				framerate;
	int				flags;			// 0x01 loop, 0x02 delta
	xaPartAnim_t	*parts;
	float			distance;		// tag_origin travels, start to end
} xaAnim_t;

typedef void *( *xaAlloc_t )( int size );
typedef void ( *xaRelease_t )( void *ptr );

// NULL if the buffer is not an animation
xaAnim_t	*XAnim_Read( const byte *buf, int len, xaAlloc_t alloc, xaRelease_t release );
void		XAnim_Free( xaAnim_t *anim, xaRelease_t release );

// The bones with keys take the animation's local transform at a frame, which
// may fall between two; the others keep theirs.  Returns the parts that matched
// a bone, and recomputes the model-space transforms.
int			XAnim_Eval( const xaAnim_t *anim, float frame, xmBone_t *bones, int numBones );


// Two animations at once: a channel both key is their mean, a channel one keys
// is that one's.  Takes up to XMODEL_MAX_BONES * 2 bones.
void		XAnim_EvalMixed( const xaAnim_t *a, float aFrame, const xaAnim_t *b, float bFrame,
				xmBone_t *bones, int numBones );


// Moves `bones` back toward the pose `from`: t is 0 for all of `from`, 1 for none.
void		XModel_BlendPose( xmBone_t *bones, const xmBone_t *from, int numBones, float t );

#endif
