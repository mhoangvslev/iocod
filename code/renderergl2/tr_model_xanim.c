/*
===========================================================================
tr_model_xanim.c  --  CoD1 XANIM loader and bone evaluator

Loads xanim binary files (CoD1 V14 / 0x0E format) and provides:
  R_RegisterXAnim  -- load from VFS, return handle
  R_EvalXAnimBones -- evaluate bones at a given frame

Also owns:
  R_StoreXModelBindPose     -- cache bind-pose bones by model handle

The files are read and evaluated in qcommon/xanim_file.c, which the game
module shares.

===========================================================================
*/
#include "tr_local.h"
#include "tr_xmodel.h"

/* ===========================================================================
   Global tables
   =========================================================================== */

#define XANIM_TABLE_SIZE    1024

static xaAnim_t *s_animTable[ XANIM_TABLE_SIZE ];
static char      s_animNames[ XANIM_TABLE_SIZE ][ MAX_QPATH ];
static int       s_numAnims = 0;

/* Bind-pose table: indexed by (model->index), same size as MAX_MOD_KNOWN */
#define BIND_TABLE_SIZE     1024

static xmBone_t    *s_bindPose[  BIND_TABLE_SIZE ];
static int          s_bindCount[ BIND_TABLE_SIZE ];

/* CPU skinning data (local vertex positions) and current animated pose */
static xmSkinData_t *s_skinData[  BIND_TABLE_SIZE ];
static xmBone_t     *s_curPose[   BIND_TABLE_SIZE ];
static int           s_curCount[  BIND_TABLE_SIZE ];

/* shared work buffers for blended pose composition */
static xmBone_t       s_blendWorkA[ XMODEL_MAX_BONES * 2 ];
static xmBone_t       s_blendWorkB[ XMODEL_MAX_BONES * 2 ];
static byte           s_blendTorsoMask[ XMODEL_MAX_BONES * 2 ];

static int R_FindBoneByNames( const xmBone_t *bones, int numBones,
                              const char *const *names, int numNames );

/* ===========================================================================
   Bind-pose storage
   =========================================================================== */

void R_StoreXModelBindPose( qhandle_t modelHandle,
                             const xmBone_t *bones, int numBones )
{
    int idx = (int)modelHandle;
    if ( idx < 0 || idx >= BIND_TABLE_SIZE || numBones <= 0 ) return;

    if ( s_bindPose[idx] ) {
        ri.Free( s_bindPose[idx] );
        s_bindPose[idx]  = NULL;
        s_bindCount[idx] = 0;
    }

    s_curCount[idx]  = 0;
    s_bindPose[idx]  = (xmBone_t *)ri.Malloc( sizeof(xmBone_t) * numBones );
    Com_Memcpy( s_bindPose[idx], bones, sizeof(xmBone_t) * numBones );
    s_bindCount[idx] = numBones;
}

/* ===========================================================================
   CPU skinning data storage
   =========================================================================== */

static void R_FreeSkinData( int idx )
{
    xmSkinData_t *data = s_skinData[idx];
    int i;

    if ( !data ) return;
    for ( i = 0; i < data->numSurfaces; i++ ) {
        ri.Free( data->surfs[i].verts );
    }
    ri.Free( data->surfs );
    ri.Free( data );
    s_skinData[idx] = NULL;
}

void R_StoreXModelSkinData( qhandle_t modelHandle, xmSkinData_t *data )
{
    int idx = (int)modelHandle;
    if ( idx < 0 || idx >= BIND_TABLE_SIZE ) return;
    R_FreeSkinData( idx );
    s_skinData[idx] = data;
}

/* The zone outlives the renderer, and the next map's models take the same
   handles, so everything kept per model has to go here. */
void R_ShutdownXModels( void )
{
    int i;

    for ( i = 0; i < BIND_TABLE_SIZE; i++ ) {
        R_FreeSkinData( i );
        if ( s_bindPose[i] ) {
            ri.Free( s_bindPose[i] );
            s_bindPose[i] = NULL;
        }
        if ( s_curPose[i] ) {
            ri.Free( s_curPose[i] );
            s_curPose[i] = NULL;
        }
        s_bindCount[i] = 0;
        s_curCount[i] = 0;
    }
}

static void R_CachePoseForModel( int idx, const xmBone_t *bones, int numBones )
{
    if ( idx < 0 || idx >= BIND_TABLE_SIZE || !bones || numBones <= 0 ) {
        return;
    }

    if ( !s_curPose[idx] || s_curCount[idx] != numBones ) {
        if ( s_curPose[idx] ) {
            ri.Free( s_curPose[idx] );
        }
        s_curPose[idx]  = (xmBone_t *)ri.Malloc( sizeof(xmBone_t) * numBones );
        s_curCount[idx] = numBones;
    }

    Com_Memcpy( s_curPose[idx], bones, sizeof(xmBone_t) * numBones );
}

static void R_SkinAndTagModel( int idx, const xmBone_t *bones, int numBones )
{
    xmSkinData_t *sd;
    mdvModel_t   *mdvModel;
    int i, j;

    if ( idx < 0 || idx >= BIND_TABLE_SIZE || !bones || numBones <= 0 ) {
        return;
    }

    sd = s_skinData[idx];
    if ( !sd ) {
        return;
    }

    for ( i = 0; i < sd->numSurfaces; i++ ) {
        xmSkinSurf_t *surf = &sd->surfs[i];
        for ( j = 0; j < surf->numVerts; j++ ) {
            vec3_t worldPos, worldNormal;
            int    bi = surf->verts[j].boneIdx;

            if ( bi >= 0 && bi < numBones ) {
                const xmBone_t *b = &bones[bi];
                Quat_RotVec( b->wRot, surf->verts[j].localPos,    worldPos    );
                VectorAdd  ( b->wTrans, worldPos,                  worldPos    );
                Quat_RotVec( b->wRot, surf->verts[j].localNormal,  worldNormal );
            } else {
                VectorCopy( surf->verts[j].localPos,    worldPos    );
                VectorCopy( surf->verts[j].localNormal, worldNormal );
            }

            VectorNormalize( worldNormal );
            VectorCopy( worldPos, surf->mdvVerts[j].xyz );
            R_VaoPackNormal( surf->mdvVerts[j].normal, worldNormal );
        }
    }

    mdvModel = sd->mdvModel;
    if ( mdvModel && mdvModel->frames ) {
        mdvFrame_t *f = mdvModel->frames;

        ClearBounds( f->bounds[0], f->bounds[1] );
        for ( i = 0; i < sd->numSurfaces; i++ ) {
            for ( j = 0; j < sd->surfs[i].numVerts; j++ ) {
                AddPointToBounds( sd->surfs[i].mdvVerts[j].xyz, f->bounds[0], f->bounds[1] );
            }
        }
        VectorAdd( f->bounds[0], f->bounds[1], f->localOrigin );
        VectorScale( f->localOrigin, 0.5f, f->localOrigin );
        f->radius = RadiusFromBounds( f->bounds[0], f->bounds[1] );
    }

    if ( mdvModel && mdvModel->numTags > 0 ) {
        int tagIdx = 0;
        for ( i = 0; i < numBones && tagIdx < mdvModel->numTags; i++ ) {
            if ( Q_strncmp( bones[i].name, "tag_", 4 ) == 0 ) {
                VectorCopy( bones[i].wTrans, mdvModel->tags[tagIdx].origin );
                Quat_ToAxis( bones[i].wRot,  mdvModel->tags[tagIdx].axis   );
                tagIdx++;
            }
        }
    }
}

static void R_ComputePoseFromAnim( const xmBone_t *bindPose, int numBones,
                                   qhandle_t animHandle, float frame,
                                   xmBone_t *outBones )
{
    if ( !bindPose || !outBones || numBones <= 0 ) {
        return;
    }

    Com_Memcpy( outBones, bindPose, sizeof(xmBone_t) * numBones );

    if ( animHandle > 0 ) {
        R_EvalXAnimBones( animHandle, frame, outBones, numBones );
    } else {
        XModel_ComputeWorldBones( outBones, numBones );
    }
}

static int R_FindTorsoRootBone( const xmBone_t *bones, int numBones,
                                const char *torsoRootBone )
{
    static const char *fallbackRoots[] = {
        "bip01 spine2",
        "bip01 spine3",
        "bip01 spine4",
        "j_spineupper",
        "tag_torso",
        "spine2",
        "spine"
    };

    if ( torsoRootBone && torsoRootBone[0] ) {
        const char *singleRoot[1];
        singleRoot[0] = torsoRootBone;
        return R_FindBoneByNames( bones, numBones, singleRoot, 1 );
    }

    return R_FindBoneByNames( bones, numBones,
                              fallbackRoots, (int)ARRAY_LEN( fallbackRoots ) );
}

static void R_BuildTorsoMask( const xmBone_t *bones, int numBones, int torsoRoot,
                              byte *maskOut )
{
    int i;

    if ( !maskOut || numBones <= 0 ) {
        return;
    }

    Com_Memset( maskOut, 0, (size_t)numBones );
    if ( !bones || torsoRoot < 0 || torsoRoot >= numBones ) {
        return;
    }

    for ( i = 0; i < numBones; ++i ) {
        int p = i;
        int safety = numBones;
        while ( p >= 0 && p < numBones && safety-- > 0 ) {
            if ( p == torsoRoot ) {
                maskOut[i] = 1;
                break;
            }
            p = bones[p].parent;
        }
    }
}

static void R_ComposeBlendedPose( const xmBone_t *bindPose, int numBones,
                                  qhandle_t legsAnimHandle, float legsFrame,
                                  qhandle_t torsoAnimHandle, float torsoFrame,
                                  const char *torsoRootBone,
                                  xmBone_t *outBones )
{
    int i;
    int torsoRoot;

    if ( !bindPose || !outBones || numBones <= 0 ) {
        return;
    }

    R_ComputePoseFromAnim( bindPose, numBones, legsAnimHandle, legsFrame, s_blendWorkA );

    if ( torsoAnimHandle <= 0 ) {
        Com_Memcpy( outBones, s_blendWorkA, sizeof(xmBone_t) * numBones );
        return;
    }

    R_ComputePoseFromAnim( bindPose, numBones, torsoAnimHandle, torsoFrame, s_blendWorkB );

    torsoRoot = R_FindTorsoRootBone( bindPose, numBones, torsoRootBone );
    if ( torsoRoot < 0 ) {
        Com_Memcpy( outBones, s_blendWorkA, sizeof(xmBone_t) * numBones );
        return;
    }

    R_BuildTorsoMask( bindPose, numBones, torsoRoot, s_blendTorsoMask );

    Com_Memcpy( outBones, s_blendWorkA, sizeof(xmBone_t) * numBones );
    for ( i = 0; i < numBones; ++i ) {
        if ( s_blendTorsoMask[i] ) {
            Vector4Copy( s_blendWorkB[i].lRot, outBones[i].lRot );
        }
    }

    XModel_ComputeWorldBones( outBones, numBones );
}

/* ===========================================================================
   R_UpdateXModelPose
   Evaluates the animation at 'frame', re-skins all vertices in-place, and
   updates the mdvTag array so re.LerpTag returns animated positions.
   =========================================================================== */

void R_UpdateXModelPose( qhandle_t modelHandle, qhandle_t animHandle, float frame )
{
    int      idx = (int)modelHandle;
    int      numBones;
    xmBone_t workBones[XMODEL_MAX_BONES];

    if ( idx < 0 || idx >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[idx] || s_bindCount[idx] <= 0 ) return;

    numBones = s_bindCount[idx];

    R_ComputePoseFromAnim( s_bindPose[idx], numBones, animHandle, frame, workBones );
    R_CachePoseForModel( idx, workBones, numBones );
    R_SkinAndTagModel( idx, workBones, numBones );
}

/* a gun's model: its own clip at frame (0 for none), then aimed (pitch and yaw
   in model space) */
void R_AimXModelPose( qhandle_t modelHandle, qhandle_t animHandle, float frame,
                      const vec3_t angles )
{
    int      idx = (int)modelHandle;
    int      numBones;
    xmBone_t workBones[XMODEL_MAX_BONES];

    if ( idx < 0 || idx >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[idx] || s_bindCount[idx] <= 0 ) return;

    numBones = s_bindCount[idx];

    R_ComputePoseFromAnim( s_bindPose[idx], numBones, animHandle, frame, workBones );
    XModel_KeepTranslations( workBones, s_bindPose[idx], numBones );
    XModel_AimGun( workBones, numBones, angles );
    R_CachePoseForModel( idx, workBones, numBones );
    R_SkinAndTagModel( idx, workBones, numBones );
}

/* four clips of a gunner mixed (bg_gunner.h) */
void R_BlendPlayerPose( qhandle_t modelHandle, const int *anims, const float *frames,
                        const float *weights )
{
    int      idx = (int)modelHandle;
    int      numBones;
    xmBone_t workBones[XMODEL_MAX_BONES];

    if ( idx < 0 || idx >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[idx] || s_bindCount[idx] <= 0 ) return;

    numBones = s_bindCount[idx];

    XAnim_WeightedPose( s_bindPose[idx], numBones, R_EvalXAnimBones, anims, frames, weights,
                        4, workBones );
    R_CachePoseForModel( idx, workBones, numBones );
    R_SkinAndTagModel( idx, workBones, numBones );
}

/* ===========================================================================
   R_UpdatePlayerPose
   The same for a player animation (pb_*), whose translations are offsets from
   the bind pose.
   =========================================================================== */

void R_UpdatePlayerPose( qhandle_t modelHandle, const xmPosePart_t *legs,
                         const xmPosePart_t *torso, const xmTurn_t *turn )
{
    int      idx = (int)modelHandle;
    int      numBones;
    xmBone_t workBones[XMODEL_MAX_BONES];

    if ( idx < 0 || idx >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[idx] || s_bindCount[idx] <= 0 ) return;

    numBones = s_bindCount[idx];

    XModel_BlendedPlayerPose( s_bindPose[idx], numBones, R_EvalXAnimBones, legs, torso,
                              workBones );
    if ( turn ) {
        XModel_PlayerTurn( workBones, numBones, turn );
    }
    R_CachePoseForModel( idx, workBones, numBones );
    R_SkinAndTagModel( idx, workBones, numBones );
}

void R_UpdateXModelPoseBlend( qhandle_t modelHandle,
                              qhandle_t legsAnimHandle, float legsFrame,
                              qhandle_t torsoAnimHandle, float torsoFrame,
                              const char *torsoRootBone )
{
    int      idx = (int)modelHandle;
    int      numBones;
    xmBone_t workBones[XMODEL_MAX_BONES];

    if ( idx < 0 || idx >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[idx] || s_bindCount[idx] <= 0 ) return;

    numBones = s_bindCount[idx];

    R_ComposeBlendedPose( s_bindPose[idx], numBones,
                          legsAnimHandle, legsFrame,
                          torsoAnimHandle, torsoFrame,
                          torsoRootBone, workBones );
    R_CachePoseForModel( idx, workBones, numBones );
    R_SkinAndTagModel( idx, workBones, numBones );
}

/* ===========================================================================
   R_AttachXModelPose
   Skins an attached model (head, gear, weapon) on the pose its parent was
   last given.  Draw it with the parent's origin and axis.
   =========================================================================== */

void R_AttachXModelPose( qhandle_t modelHandle, qhandle_t parentHandle, const char *tagName )
{
    int      idx    = (int)modelHandle;
    int      parent = (int)parentHandle;
    int      numBones;
    xmBone_t workBones[XMODEL_MAX_BONES];

    if ( idx < 0 || idx >= BIND_TABLE_SIZE || parent < 0 || parent >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[idx] || s_bindCount[idx] <= 0 || !s_curPose[parent] ) return;

    numBones = s_bindCount[idx];
    Com_Memcpy( workBones, s_bindPose[idx], sizeof(xmBone_t) * numBones );
    XModel_AttachBones( s_curPose[parent], s_curCount[parent], workBones, numBones, tagName );
    R_CachePoseForModel( idx, workBones, numBones );
    R_SkinAndTagModel( idx, workBones, numBones );
}

/*
====================
R_XModelLerpTag
====================
*/
int R_XModelLerpTag( orientation_t *tag, qhandle_t handle,
                      int startFrame, int endFrame,
                      float frac, const char *tagName )
{
    int      idx = (int)handle;
    int      i;
    xmBone_t *pose;
    int      count;

    if ( idx < 0 || idx >= BIND_TABLE_SIZE ) return 0;

    /* Prefer the current animated pose if available */
    if ( s_curPose[idx] && s_curCount[idx] > 0 ) {
        pose  = s_curPose[idx];
        count = s_curCount[idx];
    } else if ( s_bindPose[idx] && s_bindCount[idx] > 0 ) {
        pose  = s_bindPose[idx];
        count = s_bindCount[idx];
    } else {
        return 0;
    }

    for ( i = 0; i < count; i++ ) {
        if ( !Q_stricmp( pose[i].name, tagName ) ) {
            VectorCopy( pose[i].wTrans, tag->origin );
            Quat_ToAxis( pose[i].wRot,  tag->axis   );
            return 1;
        }
    }

    return 0;
}

/* ===========================================================================
   R_RegisterXAnim
   =========================================================================== */

qhandle_t R_RegisterXAnim( const char *name )
{
    void     *buf;
    int       fSize, i;
    char      path[MAX_QPATH];
    xaAnim_t *anim;

    if ( !name || !name[0] ) return 0;

    /* ---- cache lookup ---- */
    for ( i = 0; i < s_numAnims; i++ ) {
        if ( !Q_stricmp( s_animNames[i], name ) )
            return (qhandle_t)( i + 1 );
    }

    if ( s_numAnims >= XANIM_TABLE_SIZE ) {
        ri.Printf( PRINT_WARNING, "R_RegisterXAnim: table full, cannot load '%s'\n", name );
        return 0;
    }

    /* ---- build path ---- */
    if ( Q_strncmp( name, "xanim/", 6 ) == 0 )
        Q_strncpyz( path, name, sizeof(path) );
    else
        Com_sprintf( path, sizeof(path), "xanim/%s", name );

    fSize = ri.FS_ReadFile( path, &buf );
    if ( !buf ) {
        ri.Printf( PRINT_DEVELOPER, "R_RegisterXAnim: could not load '%s'\n", path );
        return 0;
    }
    anim = XAnim_Read( (const byte *)buf, fSize, ri.Malloc, ri.Free );
    ri.FS_FreeFile( buf );
    if ( !anim ) {
        ri.Printf( PRINT_WARNING, "R_RegisterXAnim: bad file '%s'\n", path );
        return 0;
    }

    /* ---- store in table ---- */
    Q_strncpyz( s_animNames[s_numAnims], name, MAX_QPATH );
    s_animTable[s_numAnims] = anim;
    s_numAnims++;

    ri.Printf( PRINT_DEVELOPER,
               "R_RegisterXAnim: '%s'  frames=%d parts=%d fps=%d%s\n",
               name, anim->numFrames, anim->numParts, anim->framerate,
               ( anim->flags & 0x1 ) ? " [loop]" : "" );

    return (qhandle_t)s_numAnims;  /* 1-based */
}

/* ===========================================================================
   R_XAnimNumFrames / R_XAnimFramerate
   =========================================================================== */

int R_XAnimNumFrames( qhandle_t h )
{
    int idx = (int)h - 1;
    if ( idx < 0 || idx >= s_numAnims || !s_animTable[idx] ) return 0;
    return s_animTable[idx]->numFrames;
}

qboolean R_XAnimDelta( qhandle_t h, vec3_t offset, float *yaw )
{
    int idx = (int)h - 1;
    if ( idx < 0 || idx >= s_numAnims || !s_animTable[idx] ) return qfalse;
    VectorCopy( s_animTable[idx]->deltaOffset, offset );
    *yaw = s_animTable[idx]->deltaYaw;
    return qtrue;
}

int R_XAnimFramerate( qhandle_t h )
{
    int idx = (int)h - 1;
    if ( idx < 0 || idx >= s_numAnims || !s_animTable[idx] ) return 30;
    return s_animTable[idx]->framerate;
}

float R_XAnimDistance( qhandle_t h )
{
    int idx = (int)h - 1;
    if ( idx < 0 || idx >= s_numAnims || !s_animTable[idx] ) return 0.0f;
    return s_animTable[idx]->distance;
}

/* ===========================================================================
   R_UpdateDObjPose
   DObj-equivalent: combines hand + gun bones into one skeleton, parents
   the gun model's root bones to tag_weapon in the hand model, evaluates
   the animation once against all bones, then CPU-skins each model in-place.

   Both entities must be rendered at the SAME origin/axis — the DObj bone
   evaluation places gun vertices in the correct position relative to the
   shared entity origin, with the tag_weapon offset already baked in.

   Name-merging: CoD1 gun models root their skeleton at a bone named
   "tag_weapon" — the same tag that exists in the hand model.  If we naively
   add the gun's root as a child of the hand's tag_weapon, R_EvalXAnimBones
   would apply the animation's "tag_weapon" track to BOTH bones, doubling the
   rotation for every gun bone.  Instead, any gun root bone whose name already
   exists in the hand skeleton is MERGED with that hand bone: the gun bone's
   children are re-parented directly to the matching hand bone without adding
   a duplicate entry.
   =========================================================================== */

/* Static work buffer — avoids per-frame allocation; safe for single-threaded use */
static xmBone_t s_dobjWork[ XMODEL_MAX_BONES * 2 ];

/* Per-frame gun bone remap and local view for skinning */
static int      s_gunRemap[ XMODEL_MAX_BONES ];  /* gun-local idx → combined idx */
static xmBone_t s_gunBones[ XMODEL_MAX_BONES ];  /* gun-local view after evaluation */

static int R_FindBoneByNames( const xmBone_t *bones, int numBones,
                              const char *const *names, int numNames )
{
    int i, n;

    if ( !bones || numBones <= 0 || !names || numNames <= 0 ) {
        return -1;
    }

    for ( n = 0; n < numNames; ++n ) {
        if ( !names[n] || !names[n][0] ) {
            continue;
        }

        for ( i = 0; i < numBones; ++i ) {
            if ( !Q_stricmp( bones[i].name, names[n] ) ) {
                return i;
            }
        }
    }

    return -1;
}

static int R_SelectDObjAttachParent( const xmBone_t *handBones, int numH )
{
    static const char *weaponAttachTags[] = {
        "tag_weapon",
        "tag_weapon_right",
        "tag_weapon_left",
        "tag_flash",
        "tag_barrel"
    };

    return R_FindBoneByNames( handBones, numH,
                              weaponAttachTags, (int)ARRAY_LEN( weaponAttachTags ) );
}

/*
 * R_BuildDObjSkeleton
 *
 * Merges hand and gun bind-pose bones into s_dobjWork[0..total-1] and
 * fills s_gunRemap[0..numG-1] with the mapping from gun-local bone index
 * to combined-skeleton index.
 *
 * Gun root bones whose names already appear in the hand skeleton are merged
 * (no duplicate added); their children are re-parented to the matching hand
 * bone.  Gun root bones with no matching hand bone are parented to
 * tagWeapon (the hand's weapon attachment tag).
 *
 * Returns the combined bone count.
 */
static int R_BuildDObjSkeleton( const xmBone_t *handBones, int numH,
                                const xmBone_t *gunBones,  int numG )
{
    int i, j;
    int total = numH;
    int tagWeapon;

    Com_Memcpy( s_dobjWork, handBones, sizeof(xmBone_t) * numH );

    if ( numG <= 0 ) {
        return total;
    }

    tagWeapon = R_SelectDObjAttachParent( s_dobjWork, numH );

    /* Process gun bones in order (parent index is always < bone index) */
    for ( i = 0; i < numG && i < XMODEL_MAX_BONES; i++ ) {
        const xmBone_t *gb = &gunBones[i];

        if ( gb->parent < 0 ) {
            /* Gun root bone: check if a hand bone with the same name exists */
            int handMatch = -1;
            for ( j = 0; j < numH; j++ ) {
                if ( !Q_stricmp( s_dobjWork[j].name, gb->name ) ) {
                    handMatch = j;
                    break;
                }
            }
            if ( handMatch >= 0 ) {
                /* Merge: reuse the hand bone — no new entry */
                s_gunRemap[i] = handMatch;
            } else {
                /* New root: attach to the hand's weapon tag */
                if ( total >= XMODEL_MAX_BONES * 2 ) {
                    s_gunRemap[i] = -1;
                    continue;
                }
                s_dobjWork[total] = *gb;
                s_dobjWork[total].parent = tagWeapon;
                s_gunRemap[i] = total++;
            }
        } else {
            /* Non-root bone: parent was already remapped (parent < i) */
            int gp = gb->parent;
            int parentCombined = ( gp >= 0 && gp < i ) ? s_gunRemap[gp] : -1;
            if ( total >= XMODEL_MAX_BONES * 2 ) {
                s_gunRemap[i] = -1;
                continue;
            }
            s_dobjWork[total] = *gb;
            s_dobjWork[total].parent = parentCombined;
            s_gunRemap[i] = total++;
        }
    }

    return total;
}

/*
 * R_GunBonesFromCombined
 *
 * After the combined skeleton has been evaluated, build a gun-local bone
 * array (indexed 0..numG-1) by pulling each bone from its combined-space
 * position via s_gunRemap.  This is the array passed to R_SkinAndTagModel
 * so that gun skin-data boneIdx values (which are gun-local) map correctly.
 */
static void R_GunBonesFromCombined( int numG, int total )
{
    int i;
    for ( i = 0; i < numG && i < XMODEL_MAX_BONES; i++ ) {
        int ci = s_gunRemap[i];
        if ( ci >= 0 && ci < total ) {
            s_gunBones[i] = s_dobjWork[ci];
        }
    }
}

/* the view model's pose as last drawn, and the one it is fading from */
static xmBone_t s_dobjLast[ XMODEL_MAX_BONES * 2 ];
static xmBone_t s_dobjHeld[ XMODEL_MAX_BONES * 2 ];
static int      s_dobjLastCount, s_dobjHeldCount;

void R_HoldDObjPose( void )
{
    Com_Memcpy( s_dobjHeld, s_dobjLast, sizeof(xmBone_t) * s_dobjLastCount );
    s_dobjHeldCount = s_dobjLastCount;
}

void R_UpdateDObjPose( qhandle_t handModel, qhandle_t gunModel,
                        qhandle_t animHandle, float frame,
                        qhandle_t overlayHandle, float overlayFrame,
                        float fade )
{
    int handIdx = (int)handModel;
    int gunIdx  = (int)gunModel;
    int numH, numG, total;

    if ( handIdx < 0 || handIdx >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[handIdx] || s_bindCount[handIdx] <= 0 ) return;

    numH = s_bindCount[handIdx];
    numG = 0;
    if ( gunIdx >= 0 && gunIdx < BIND_TABLE_SIZE &&
         s_bindPose[gunIdx] && s_bindCount[gunIdx] > 0 ) {
        numG = s_bindCount[gunIdx];
        if ( numG > XMODEL_MAX_BONES ) numG = XMODEL_MAX_BONES;
    }

    total = R_BuildDObjSkeleton( s_bindPose[handIdx], numH,
                                  numG > 0 ? s_bindPose[gunIdx] : NULL, numG );

    /* the aiming animation plays with the weapon's: see XAnim_EvalMixed */
    if ( animHandle > 0 && animHandle <= s_numAnims &&
         overlayHandle > 0 && overlayHandle <= s_numAnims ) {
        XAnim_EvalMixed( s_animTable[animHandle - 1], frame,
                         s_animTable[overlayHandle - 1], overlayFrame, s_dobjWork, total );
    } else if ( animHandle > 0 || overlayHandle > 0 ) {
        R_EvalXAnimBones( animHandle > 0 ? animHandle : overlayHandle,
                          animHandle > 0 ? frame : overlayFrame, s_dobjWork, total );
    } else {
        XModel_ComputeWorldBones( s_dobjWork, total );
    }

    /* the same skeleton as the held pose's, or the weapon has changed */
    if ( fade < 1.0f && total == s_dobjHeldCount ) {
        XModel_BlendPose( s_dobjWork, s_dobjHeld, total, fade );
    }
    Com_Memcpy( s_dobjLast, s_dobjWork, sizeof(xmBone_t) * total );
    s_dobjLastCount = total;

    R_CachePoseForModel( handIdx, s_dobjWork, numH );
    R_SkinAndTagModel( handIdx, s_dobjWork, numH );

    if ( numG > 0 ) {
        R_GunBonesFromCombined( numG, total );
        R_CachePoseForModel( gunIdx, s_gunBones, numG );
        R_SkinAndTagModel( gunIdx, s_gunBones, numG );
    }
}

void R_UpdateDObjPoseBlend( qhandle_t handModel, qhandle_t gunModel,
                            qhandle_t legsAnimHandle, float legsFrame,
                            qhandle_t torsoAnimHandle, float torsoFrame,
                            const char *torsoRootBone )
{
    int handIdx = (int)handModel;
    int gunIdx  = (int)gunModel;
    int numH, numG, total;

    if ( handIdx < 0 || handIdx >= BIND_TABLE_SIZE ) return;
    if ( !s_bindPose[handIdx] || s_bindCount[handIdx] <= 0 ) return;

    numH = s_bindCount[handIdx];
    numG = 0;
    if ( gunIdx >= 0 && gunIdx < BIND_TABLE_SIZE &&
         s_bindPose[gunIdx] && s_bindCount[gunIdx] > 0 ) {
        numG = s_bindCount[gunIdx];
        if ( numG > XMODEL_MAX_BONES ) numG = XMODEL_MAX_BONES;
    }

    total = R_BuildDObjSkeleton( s_bindPose[handIdx], numH,
                                  numG > 0 ? s_bindPose[gunIdx] : NULL, numG );

    R_ComposeBlendedPose( s_dobjWork, total,
                          legsAnimHandle, legsFrame,
                          torsoAnimHandle, torsoFrame,
                          torsoRootBone, s_dobjWork );

    R_CachePoseForModel( handIdx, s_dobjWork, numH );
    R_SkinAndTagModel( handIdx, s_dobjWork, numH );

    if ( numG > 0 ) {
        R_GunBonesFromCombined( numG, total );
        R_CachePoseForModel( gunIdx, s_gunBones, numG );
        R_SkinAndTagModel( gunIdx, s_gunBones, numG );
    }
}

/* ===========================================================================
   R_EvalXAnimBones
   =========================================================================== */

void R_EvalXAnimBones( qhandle_t animHandle, float frame,
                       xmBone_t *inOutBones, int numBones )
{
    const xaAnim_t *anim;
    int             matched;

    if ( animHandle <= 0 || animHandle > s_numAnims ) return;
    anim = s_animTable[ (int)animHandle - 1 ];
    if ( !anim ) return;

    matched = XAnim_Eval( anim, frame, inOutBones, numBones );

    if ( ri.Cvar_Get( "xanim_debug", "0", 0 )->integer ) {
        ri.Printf( PRINT_ALL, "R_EvalXAnimBones: anim=%d frame=%d matched=%d/%d\n",
                 animHandle, (int)frame, matched, anim->numParts );
    }
}
