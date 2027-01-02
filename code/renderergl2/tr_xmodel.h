/*
===========================================================================
tr_xmodel.h  --  Shared types and inline utilities for CoD1 xmodel/xanim

Included by tr_model_xmodel.c and tr_model_xanim.c.
===========================================================================
*/
#pragma once
#include "../qcommon/xmodel_file.h"
#include "../qcommon/xanim_file.h"

/* ===========================================================================
   Per-bone collision bounds (XBoneInfo from CoD)
   Loaded from xmodel file after LOD materials.
   =========================================================================== */

typedef struct {
    vec3_t bounds[2];       /* [0]=mins, [1]=maxs (bone-local) */
    vec3_t offset;          /* center = (mins+maxs)*0.5 */
    float  radiusSquared;   /* squared radius from center to corner */
} xmBoneInfo_t;

/* ===========================================================================
   Collision triangle (plane + texture basis vectors)
   Each tri: plane(4f) + svec(4f) + tvec(4f) = 48 bytes
   =========================================================================== */

typedef struct {
    vec4_t plane;   /* normal(3) + dist(1) */
    vec4_t svec;    /* texture S axis */
    vec4_t tvec;    /* texture T axis */
} xmCollTri_t;

/* ===========================================================================
   Collision surface — a group of collision tris attached to a bone
   =========================================================================== */

typedef struct {
    xmCollTri_t *collTris;
    int          numCollTris;
    vec3_t       mins;
    vec3_t       maxs;
    int          boneIdx;
    int          contents;
    int          surfFlags;
} xmCollSurf_t;

/* ===========================================================================
   Complete collision data for one xmodel
   =========================================================================== */

typedef struct {
    xmCollSurf_t *surfs;
    int           numSurfs;
    xmBoneInfo_t *boneInfo;
    int           numBoneInfos;
    vec3_t        mins;
    vec3_t        maxs;
} xmCollData_t;

/* ===========================================================================
   Quaternion math  (Hamilton: q = [w, x, y, z])
   =========================================================================== */

/* Hamiltonian quaternion to 3x3 axis matrix */
static inline void Quat_ToAxis( const vec4_t q, vec3_t axis[3] )
{
    float w = q[0], x = q[1], y = q[2], z = q[3];
    float x2 = x + x, y2 = y + y, z2 = z + z;
    float xx = x * x2, xy = x * y2, xz = x * z2;
    float yy = y * y2, yz = y * z2, zz = z * z2;
    float wx = w * x2, wy = w * y2, wz = w * z2;

    axis[0][0] = 1.0f - (yy + zz);
    axis[0][1] = xy + wz;
    axis[0][2] = xz - wy;

    axis[1][0] = xy - wz;
    axis[1][1] = 1.0f - (xx + zz);
    axis[1][2] = yz + wx;

    axis[2][0] = xz + wy;
    axis[2][1] = yz - wx;
    axis[2][2] = 1.0f - (xx + yy);
}

/* the rest needs the renderer's types */
#ifdef TR_LOCAL_H

/* ===========================================================================
   CPU skinning data  (per-vertex local position for re-skinning each frame)
   =========================================================================== */

typedef struct {
    vec3_t  localPos;      /* vertex position in bone-local space */
    vec3_t  localNormal;   /* normal in bone-local space */
    int     boneIdx;       /* which bone this vertex is weighted to */
} xmSkinVert_t;

typedef struct {
    int          numVerts;
    xmSkinVert_t *verts;      /* ri.Malloc'd */
    mdvVertex_t  *mdvVerts;   /* into mdvModel Hunk -- updated in-place each frame */
} xmSkinSurf_t;

typedef struct {
    int           numSurfaces;
    xmSkinSurf_t *surfs;      /* ri.Malloc'd */
    mdvModel_t   *mdvModel;   /* pointer into Hunk -- tags updated in-place */
} xmSkinData_t;

/* ===========================================================================
   Shared function declarations (defined in tr_model_xanim.c)
   =========================================================================== */

/* Store a copy of the bind-pose bones for a loaded xmodel.
 * Called by R_RegisterXModel after xmodelparts is parsed. */
void R_StoreXModelBindPose( qhandle_t modelHandle,
                             const xmBone_t *bones, int numBones );

/* Store per-vertex local skinning data for CPU re-skinning.
 * Called by R_RegisterXModel after XModel_LoadSurfs. */
void R_StoreXModelSkinData( qhandle_t modelHandle, xmSkinData_t *data );
void R_ShutdownXModels( void );

/* Evaluate animation at 'frame', CPU-skin all vertices and update mdvTags.
 * Safe to call every frame before AddRefEntityToScene. */
void R_UpdateXModelPose( qhandle_t modelHandle, qhandle_t animHandle, float frame );

/* Evaluate independent lower/upper-body animation tracks and blend them by
 * hierarchy from torsoRootBone (inclusive), then CPU-skin and update mdvTags. */
void R_UpdateXModelPoseBlend( qhandle_t modelHandle,
                              qhandle_t legsAnimHandle, float legsFrame,
                              qhandle_t torsoAnimHandle, float torsoFrame,
                              const char *torsoRootBone );

/* DObj-equivalent: combine hand + gun into one skeleton, parent gun root to
 * tag_weapon, evaluate animation once, CPU-skin both models.
 * Render BOTH entities at the same origin/axis after calling this. */
void R_UpdateDObjPose( qhandle_t handModel, qhandle_t gunModel,
                        qhandle_t animHandle, float frame, qhandle_t overlayHandle, float overlayFrame,
                        float fade );
void R_HoldDObjPose( void );

/* DObj-equivalent blended update: evaluate lower + upper anim tracks on the
 * combined skeleton and blend from torsoRootBone before skinning both models. */
void R_UpdateDObjPoseBlend( qhandle_t handModel, qhandle_t gunModel,
                            qhandle_t legsAnimHandle, float legsFrame,
                            qhandle_t torsoAnimHandle, float torsoFrame,
                            const char *torsoRootBone );

/* Look up a bone by name in the current animated pose (or bind-pose fallback)
 * and return its world-space orientation.  Returns 1 if found, 0 otherwise. */
int R_XModelLerpTag( orientation_t *tag, qhandle_t handle,
                      int startFrame, int endFrame,
                      float frac, const char *tagName );

/* Load an xanim binary file.  Path may omit the "xanim/" prefix.
 * Returns a non-zero handle on success, 0 on failure. */
qhandle_t R_RegisterXAnim( const char *name );

/* Evaluate an animation at the given (possibly fractional) frame.
 * inOutBones must be pre-filled with the bind-pose local transforms (lTrans, lRot).
 * Animation data overrides only bones whose names match part names in the anim.
 * World transforms (wTrans, wRot) are recomputed on return.
 * numBones: number of entries in inOutBones. */
void R_EvalXAnimBones( qhandle_t animHandle, float frame,
                       xmBone_t *inOutBones, int numBones );

/* Return total frame count for the animation (0 if handle invalid). */
int  R_XAnimNumFrames( qhandle_t animHandle );

/* Return frames-per-second for the animation (30 if handle invalid). */
int  R_XAnimFramerate( qhandle_t animHandle );
float R_XAnimDistance( qhandle_t animHandle );

#endif /* TR_LOCAL_H */
