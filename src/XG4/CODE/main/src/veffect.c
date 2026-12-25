// veffect.c -- visual effects: explosions, trails, beams, flares and glows, each kind with its setup, update and drawing

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "utility/inc/utility.h"
#include "xg4camera.h"
#include "veffect.h"
#include "x/inc/xsimple_ps2.inl"
#include "maths/inc/mathtrig.h"
#include "input/inc/input.h"
#include "maths/inc/plane.h"
#include "XAI.H"

u8 *gpScratchpad = (u8 *) 0x70000000;
f32 gHazeOffX = 0.0f;
f32 gHazeOffY = 0.0f;
f32 gHazeOOfX = 0.0f;
f32 gHazeOOfY = 0.0f;
f32 tmScal = 1.0f;
f32 tmScal2 = 1.0f;
u32 gHazeAlpha = 0;
u32 gPoSX = 100;
u32 gPoSY = 100;
f32 gElectricPause[5] = { -0.4f, -0.2f, 0.0f, 0.2f, 0.4f };
sVeffectClass gVeffectVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
sVec4 vAdditiveFadeVar[2];
sVec2 vAdditiveFadeDims;
sVec2 vAdditiveFadeCentre[2];
sVec3 aScratchVerticesVar[1024];
sVertexColour aScratchColoursVar[1024];
sVec2 aScratchTexCoordsVar[1024];
s8 aScratchEdgeFlagsVar[1024];
sVec3 gVFXTempXYZs[96];

/*
================
VeffectInit

Creates the pools for the effects and for the vertices of single sprites, and clears the haze and the fades
================
*/
void VeffectInit(void)
{
    sVeffectClass *pVeffectVar = &gVeffectVar;
    s32 ct;

    MemFragPoolCreate(&pVeffectVar->pPool, 10, VEFFECT_POOL_MAX, sizeof(sVeffect), 0);

    MemFragPoolCreate(&pVeffectVar->pPoolSprite, 10, VEFFECT_POOL_MAX, 104, 0);

    for (ct = 0; ct < 64; ct++) {
        pVeffectVar->haze[ct].size = 0.0f;
    }

    pVeffectVar->hazeZMin = 40.0f;

    pVeffectVar->showNormals = 0;

    for (ct = 0; ct < 2; ct++) {
        vAdditiveFadeVar[ct].x = 0.0f;
        vAdditiveFadeVar[ct].y = 0.0f;
        vAdditiveFadeVar[ct].z = 0.0f;
        vAdditiveFadeVar[ct].w = 0.0f;
    }
}

/*
================
VeffectAdd

Starts an effect and links it to the end of the list. veffect is a number of the level's list or, from 50 on, a pointer to the effect's resource.
pPos is relative to the parent if there is one. pOriginator is the caller's pointer to the effect, which VeffectStop clears
================
*/
sVeffect *VeffectAdd(u32 veffect, void *pParent, sVec3 *pPos, sVec3 *pNormal, s32 parentType, void *pOriginator, s32 flags)
{
    sVeffectClass *pVeffectVar = &gVeffectVar;
    sVeffect *pVeffect;
    sVeffectRes *pVeffectRes;
    s32 ct;
    sVeffectParticleSystem *pPS;
    u32 retVal = 1;

    // an effect of the list by its number, or the effect itself
    if (veffect < 50) {
        pVeffectRes = gVeffectVar.pVeffectResList->pVeffectRes[veffect];
    } else {
        pVeffectRes = (sVeffectRes *) veffect;
    }

    pVeffect = MemFragCreate(pVeffectVar->pPool);
    if (!pVeffect) {
        return NULL;
    }
    memset(pVeffect, 0, sizeof(sVeffect));

    pVeffect->flags = flags;
    pVeffect->pEdges = NULL;

    switch (pVeffectRes->type) {
    case VEFFECT_SPRITE_ANIM:
        VeffectPolySetup(pVeffect, 1, VEFFECT_SPRITE, pVeffectRes->pMiscInfo);
        break;
    case VEFFECT_SPRITE_CHAIN: {
        sVeffectSpriteChain *pChainRes = pVeffectRes->pMiscInfo;
        sVeffectSpriteChainRun *pSpriteRun;

        VeffectPolySetup(pVeffect, pChainRes->num, VEFFECT_SPRITE_CHAIN, pChainRes);
        pVeffect->spriteTime = pChainRes->segmentAddLifetime;

        pSpriteRun = pVeffect->pMiscPtr;
        pSpriteRun->timeWhenStarted = 0.0f;
        break;
    }
    case VEFFECT_SPRITE_MULTI:
    case VEFFECT_ENGINE_TRAILS: {
        sVeffectEngineTrails *pMultiRes = pVeffectRes->pMiscInfo;

        VeffectPolySetup(pVeffect, pVeffectRes->misc * pMultiRes->numEngines, pVeffectRes->type, pMultiRes);
        break;
    }
    case VEFFECT_SPRITE:
    case VEFFECT_ENGINE_GLOWS:
    case VEFFECT_GLOW_SPRITE:
        VeffectPolySetup(pVeffect, pVeffectRes->numTextures, VEFFECT_SPRITE, pVeffectRes->pMiscInfo);
        break;
    case VEFFECT_ENGINE_CONES: {
        sVeffectEngineCones *pMultiRes = pVeffectRes->pMiscInfo;

        VeffectPolySetup(pVeffect, pMultiRes->numSprites * pMultiRes->numEngines, VEFFECT_SPRITE_MULTI, pMultiRes);
        break;
    }
    case VEFFECT_SPECIAL_TRAIL: {
        sVeffectTrail *pTrailRes = pVeffectRes->pMiscInfo;

        retVal = VeffectPolySetup(pVeffect, pTrailRes->maxNodeCount, VEFFECT_SPECIAL_TRAIL, pTrailRes);
        break;
    }
    case VEFFECT_SPOT_LIGHT:
        VeffectPolySetup(pVeffect, 0, VEFFECT_SPOT_LIGHT, pVeffectRes->pMiscInfo);
        break;
    case VEFFECT_SPECIAL_AD_ELECTRIC: {
        sDestructEntry *pEntry = pParent;

        VeffectSpecialAdElectricSetup(pVeffect, pVeffectRes->pMiscInfo, pEntry);
        break;
    }
    case VEFFECT_VPT:
        VeffectPolySetup(pVeffect, pVeffectRes->numTextures, VEFFECT_VPT, pVeffectRes->pMiscInfo);
        break;
    case VEFFECT_BLOBSPLASH: {
        sVeffectBlobsplash *pRes = pVeffectRes->pMiscInfo;

        VeffectTypeBlobsplashSetup(pVeffect, pRes, pRes->numBlobs);
        break;
    }
    case VEFFECT_FLARE_SIMPLE:
        // nothing to set up
        break;
    }

    if (!retVal) {
        MemFragDelete(pVeffectVar->pPool, pVeffect);
        return NULL;
    }

    pVeffect->numParticles = pVeffectRes->numParticleSystems;
    for (ct = 0; ct < pVeffect->numParticles; ct++) {
        if (ct == 0) {
            pPS = pVeffectRes->pParticleSystem;
        }
        pVeffect->pParticleSysDef[ct] = pPS;
        pPS++;
    }

    pVeffect->numTextures = pVeffectRes->numTextures;
    pVeffect->pXTX[0] = NULL;
    for (ct = 0; ct < pVeffect->numTextures; ct++) {
        pVeffect->pXTX[ct] = pVeffectRes->pXTX[ct];
    }

    pVeffect->pMiscInfo = pVeffectRes->pMiscInfo;

    pVeffect->type = pVeffectRes->type;
    pVeffect->currentTime = 0.0f;
    pVeffect->totalTime = 0.0f;
    pVeffect->lifetime = pVeffectRes->lifetime;

    // a negative time stands for a random one, between it and its double without the sign
    if (pVeffectRes->repeater < 0.0f) {
        pVeffect->repeater = RandomGetNDRange2(-(s32) (pVeffectRes->repeater * 10.0f), -(s32) (pVeffectRes->repeater * 20.0f)) * 0.1f;
        pVeffect->repeaterType = pVeffectRes->repeater;
    } else {
        pVeffect->repeater = pVeffectRes->repeater;
        pVeffect->repeaterType = 0.0f;
    }

    pVeffect->miscTime = 0.0f;
    pVeffect->colourScale = 0xFFFFFFFF;
    pVeffect->colourOverride = 0;
    pVeffect->scale = 1.0f;

    if (flags & VEFFECT_FLAG_UPDATE_MODE1) {
        pVeffect->updateMode = 1;
    } else if (flags & VEFFECT_FLAG_UPDATE_IN_TURN) {
        pVeffect->updateMode = gVeffectVar.count % 2 + 2;
    } else {
        pVeffect->updateMode = 0;
    }

    if (flags & VEFFECT_FLAG_NOT_SORTED) {
        pVeffect->renderWorld = 0;
    } else {
        pVeffect->renderWorld = 1;
    }

    pVeffect->selectionTest = 0;
    pVeffect->selection = 0;

    if (pVeffectRes->misc & 1) {
        pVeffect->align = 1;
    } else {
        pVeffect->align = 0;
    }

    pVeffect->pParent = pParent;
    pVeffect->parentType = parentType;

    if (pVeffect->pParent) {
        if (pVeffectRes->misc & 2) {
            pVeffect->parentMatrix = 2;
        } else {
            pVeffect->parentMatrix = 1;
        }
    } else {
        pVeffect->parentMatrix = 0;
    }

    if (!pVeffectVar->pVeffectList) {
        pVeffectVar->pVeffectList = pVeffect;
        pVeffectVar->pVeffectList->pNext = NULL;
        pVeffectVar->pVeffectList->pPrev = NULL;
        pVeffectVar->pVeffectCur = pVeffectVar->pVeffectList;
    } else {
        sVeffect *pTemp = pVeffectVar->pVeffectCur;

        pVeffectVar->pVeffectCur->pNext = pVeffect;
        pVeffect->pPrev = pTemp;
        pVeffect->pNext = NULL;
        pVeffectVar->pVeffectCur = pVeffect;
    }

    if (pVeffectRes->drawOrder < 2) {
        pVeffect->drawOrder = pVeffectRes->drawOrder;
        pVeffect->culldist = 0;
    } else {
        pVeffect->drawOrder = 1;
        pVeffect->culldist = pVeffectRes->drawOrder;
    }
    pVeffect->stopMode = 0;

    Vec3_Copy(&pVeffect->norm, pNormal);
    ParticleSystemBuildMat(&pVeffect->mat, pNormal);

    if (pParent) {
        sVec3 posOffset;

        if (pPos) {
            if (pVeffect->align == 1) {
                Vec3_Copy(&posOffset, pPos);
            } else {
                Vec3_MulMat(&posOffset, pPos, &pVeffect->mat);
            }
            Vec3_Copy(&pVeffect->posOffset, pPos);
        } else {
            if (pVeffect->align == 1) {
                Vec3_Copy(&posOffset, &pVeffectRes->posOffset);
            } else {
                Vec3_MulMat(&posOffset, &pVeffectRes->posOffset, &pVeffect->mat);
            }
            Vec3_Copy(&pVeffect->posOffset, &pVeffectRes->posOffset);
        }

        switch (parentType) {
        case VEFFECT_PARENT_WEAPONSUB: {
            sWeaponSub *pSub = pParent;

            Vec3_Add(&pVeffect->pos, &pSub->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pSub->pos);
            break;
        }
        case VEFFECT_PARENT_WEAPON: {
            sWeapon *pWeapon = pParent;

            Vec3_Add(&pVeffect->pos, &pWeapon->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pWeapon->pos);
            break;
        }
        case VEFFECT_PARENT_CAMERA: {
            sXG4Camera *pCamera = pParent;

            Vec3_Add(&pVeffect->pos, &pCamera->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pCamera->pos);
            break;
        }
        case VEFFECT_PARENT_CYCLE: {
            sCycle *pCycle = pParent;

            Vec3_Add(&pVeffect->pos, &pCycle->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pCycle->pos);
            break;
        }
        case VEFFECT_PARENT_SPLINEANIM: {
            sXG4SplineAnim *pAnim = pParent;

            Vec3_Add(&pVeffect->pos, &pAnim->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pAnim->pos);
            break;
        }
        case VEFFECT_PARENT_OBJECT: {
            sObject *pObject = pParent;

            Vec3_Add(&pVeffect->pos, &pObject->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pObject->pos);
            break;
        }
        case VEFFECT_PARENT_ANIM: {
            sAnimCtrl *pAnimCtrl = pParent;

            Vec3_Add(&pVeffect->pos, &pAnimCtrl->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pAnimCtrl->pos);
            break;
        }
        case VEFFECT_PARENT_DESTRUCT: {
            sDestructEntry *pEntry = pParent;

            Vec3_Add(&pVeffect->pos, &pEntry->pIns->pos, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, &pEntry->pIns->pos);
            break;
        }
        default:
            Vec3_Add(&pVeffect->pos, pParent, &posOffset);
            Vec3_Copy(&pVeffect->parentPosOld, pParent);
            break;
        }
    } else {
        if (pPos) {
            Vec3_Copy(&pVeffect->pos, pPos);
        } else {
            Vec3_Copy(&pVeffect->pos, &pVeffectRes->posOffset);
        }
    }
    Vec3_Copy(&pVeffect->posOld, &pVeffect->pos);

    for (ct = 0; ct < pVeffect->numParticles; ct++) {
        pVeffect->commenced[ct] = 0;
        if (pVeffect->pParticleSysDef[ct]->timeCommences == 0.0f) {
            VeffectSpawnParticleSystem(pVeffect, ct);
        } else {
            pVeffect->pPsys[ct] = NULL;
        }
    }

    pVeffect->pOriginator = pOriginator;

    if (pVeffect->type == VEFFECT_SPECIAL_TRAIL) {
        pVeffect->misc = 1.0f;
    } else if (pVeffect->type == VEFFECT_SPRITE) {
        sVeffectSprite *pS = pVeffect->pMiscInfo;

        pVeffect->misc = pS->initialAngle;
    } else if (pVeffect->type == VEFFECT_ENGINE_TRAILS) {
        pVeffect->misc = pVeffectRes->misc;
    } else {
        pVeffect->misc = 0.0f;
    }
    pVeffect->misc2 = 0.0f;

    pVeffectVar->count++;

    return pVeffect;
}

/*
================
VeffectRemove

Ends an effect. Always returns 0
================
*/
s32 VeffectRemove(sVeffect *pVeffect)
{
    VeffectStop(pVeffect, 0);

    return 0;
}

/*
================
VeffectTerm

Ends all effects
================
*/
void VeffectTerm(void)
{
    sVeffectClass *pVeffectVar = &gVeffectVar;
    sVeffect *pVeffect = pVeffectVar->pVeffectList;
    sVeffect *pVeffectNext;

    while (pVeffect) {
        pVeffectNext = pVeffect->pNext;
        VeffectStop(pVeffect, 0);
        pVeffect = pVeffectNext;
    }

    pVeffectVar->pVeffectList = NULL;
}

/*
================
VeffectStopAll

Ends all effects, also those whose stopMode would keep VeffectStop from it
================
*/
void VeffectStopAll(void)
{
    sVeffectClass *pVeffectVar = &gVeffectVar;
    sVeffect *pVeffect = pVeffectVar->pVeffectList;
    sVeffect *pVeffectNext;

    while (pVeffect) {
        pVeffectNext = pVeffect->pNext;

        pVeffect->stopMode = 0;
        VeffectStop(pVeffect, 0);
        pVeffect = pVeffectNext;
    }

    pVeffectVar->pVeffectList = NULL;
}

/*
================
VeffectUpdate

Moves the effects of one update mode with their parents, starts their particle systems when the time comes, and removes those that have ended
================
*/
void VeffectUpdate(f32 timeDelta, u32 mode)
{
    sVeffectClass *pVeffectVar = &gVeffectVar;
    sVeffect *pVeffect = pVeffectVar->pVeffectList;
    s32 ct;
    sVec3 norm;

    while (pVeffect) {
        if (pVeffect->updateMode != mode) {
            pVeffect = pVeffect->pNext;
            continue;
        }

        Vec3_Copy(&pVeffect->posOld, &pVeffect->pos);

        if (pVeffect->repeater != 0.0f) {
            if (pVeffect->currentTime > fabsf(pVeffect->repeater)) {
                for (ct = 0; ct < pVeffect->numParticles; ct++) {
                    pVeffect->commenced[ct] = 0;
                    if (pVeffect->pPsys[ct]) {
                        ParticleSystemStop(pVeffect->pPsys[ct], pVeffect->pParticleSysDef[ct]->decay, 1);
                        pVeffect->pPsys[ct] = NULL;
                    }
                    pVeffect->currentTime = 0.0f;
                }

                // BUG: this was to draw a new random time, but VeffectAdd has made the time positive
                if (pVeffect->repeater < 0.0f) {
                    pVeffect->repeater = -(f32) RandomGetNDRange2(-(s32) (pVeffect->repeaterType * 10.0f), -(s32) (pVeffect->repeaterType * 20.0f));
                    pVeffect->repeater *= 0.1f;
                }
            }
        }

        if (pVeffect->pParent) {
            sVec3 *pParentPos;
            sVec3 delta;

            switch (pVeffect->parentType) {
            case VEFFECT_PARENT_WEAPONSUB: {
                sWeaponSub *pWeaponSub = pVeffect->pParent;

                pParentPos = &pWeaponSub->pos;

                if (pVeffect->parentMatrix == 2) {
                    sVec3 nm = { 0.0f, 0.0f, 1.0f };

                    Mat33_Copy(&pVeffect->mat, &pWeaponSub->matRender);
                    Vec3_MulMat(&pVeffect->norm, &nm, &pWeaponSub->matRender);
                } else if (pVeffect->parentMatrix) {
                    Vec3_Sub(&delta, pParentPos, &pVeffect->parentPosOld);

                    if (Vec3_Len(&delta) != 0.0f) {
                        Vec3_Copy(&pVeffect->norm, &delta);
                        Vec3_Normalise(&pVeffect->norm);
                        ParticleSystemBuildMat(&pVeffect->mat, &pVeffect->norm);
                    }
                }
                break;
            }
            case VEFFECT_PARENT_WEAPON: {
                sWeapon *pWeapon = pVeffect->pParent;

                pParentPos = &pWeapon->pos;

                if (pVeffect->parentMatrix) {
                    Mat33_Copy(&pVeffect->mat, &pWeapon->mat);
                }
                break;
            }
            case VEFFECT_PARENT_CYCLE: {
                sCycle *pCycle = pVeffect->pParent;

                pParentPos = &pCycle->pos;

                if (pVeffect->parentMatrix == 1) {
                    sVec3 nm = { 0.0f, 0.0f, 1.0f };

                    Mat33_Copy(&pVeffect->mat, &pCycle->mat);
                    Vec3_MulMat(&pVeffect->norm, &nm, &pCycle->mat);
                }
                if (pVeffect->parentMatrix == 2) {
                    sVec3 nm = { 0.0f, 0.0f, 1.0f };

                    Mat33_Copy(&pVeffect->mat, &pCycle->physics.baseMat);
                    Vec3_MulMat(&pVeffect->norm, &nm, &pCycle->physics.baseMat);
                }
                break;
            }
            case VEFFECT_PARENT_SPLINEANIM: {
                sXG4SplineAnim *pAnim = pVeffect->pParent;

                pParentPos = &pAnim->pos;

                if (pVeffect->parentMatrix) {
                    sVec3 nm = { 0.0f, 0.0f, 1.0f };
                    sMat33 tempMat;

                    tempMat.Xx = pAnim->mat.Xx;
                    tempMat.Xy = pAnim->mat.Xy;
                    tempMat.Xz = pAnim->mat.Xz;

                    tempMat.Yx = pAnim->mat.Yx;
                    tempMat.Yy = pAnim->mat.Yy;
                    tempMat.Yz = pAnim->mat.Yz;

                    tempMat.Zx = pAnim->mat.Zx;
                    tempMat.Zy = pAnim->mat.Zy;
                    tempMat.Zz = pAnim->mat.Zz;

                    Mat33_Copy(&pVeffect->mat, &tempMat);
                    Vec3_MulMat(&pVeffect->norm, &nm, &tempMat);
                }
                break;
            }
            case VEFFECT_PARENT_CAMERA: {
                sXG4Camera *pCamera = pVeffect->pParent;

                pParentPos = &pCamera->pos;

                if (pVeffect->parentMatrix) {
                    Mat33_Copy(&pVeffect->mat, &pCamera->mat);
                }
                break;
            }
            case VEFFECT_PARENT_OBJECT: {
                sObject *pObject = pVeffect->pParent;

                pParentPos = &pObject->pos;

                if (pVeffect->parentMatrix) {
                    Mat33_Copy(&pVeffect->mat, &pObject->mat);
                }
                break;
            }
            case VEFFECT_PARENT_ANIM: {
                sAnimCtrl *pAnimCtrl = pVeffect->pParent;

                pParentPos = &pAnimCtrl->pos;

                if (pVeffect->parentMatrix) {
                    Mat33_Copy(&pVeffect->mat, &pAnimCtrl->mat);
                }
                break;
            }
            case VEFFECT_PARENT_POS:
                pParentPos = pVeffect->pParent;

                if (pVeffect->parentMatrix) {
                    Vec3_Sub(&delta, pParentPos, &pVeffect->parentPosOld);

                    if (Vec3_Len(&delta) != 0.0f) {
                        Vec3_Copy(&pVeffect->norm, &delta);
                        Vec3_Normalise(&pVeffect->norm);
                        ParticleSystemBuildMat(&pVeffect->mat, &pVeffect->norm);
                    }
                }
                break;
            case VEFFECT_PARENT_DESTRUCT: {
                sDestructEntry *pEntry = pVeffect->pParent;

                pParentPos = &pEntry->pIns->pos;

                if (pVeffect->parentMatrix) {
                    Vec3_Sub(&delta, pParentPos, &pVeffect->parentPosOld);

                    if (Vec3_Len(&delta) != 0.0f) {
                        Vec3_Copy(&pVeffect->norm, &delta);
                        Vec3_Normalise(&pVeffect->norm);
                        ParticleSystemBuildMat(&pVeffect->mat, &pVeffect->norm);
                    }
                }
                break;
            }
            }

            {
                sVec3 posOffset;

                Vec3_Copy(&pVeffect->pos, pParentPos);

                if (pVeffect->align == 0) {
                    Vec3_MulMat(&posOffset, &pVeffect->posOffset, &pVeffect->mat);
                    Vec3_Add(&pVeffect->pos, &pVeffect->pos, &posOffset);
                } else {
                    Vec3_Add(&pVeffect->pos, &pVeffect->pos, &pVeffect->posOffset);
                }

                Vec3_Copy(&pVeffect->parentPosOld, pParentPos);
            }
        }

        if (pVeffect->type != VEFFECT_SPECIAL_TRAIL) {
            for (ct = 0; ct < pVeffect->numParticles; ct++) {
                if (pVeffect->pPsys[ct] && pVeffect->pPsys[ct]->alive != 2) {
                    if (pVeffect->pParticleSysDef[ct]->inheritNormal) {
                        Vec3_MulMat(&norm, &pVeffect->pParticleSysDef[ct]->normal, &pVeffect->mat);
                        ParticleSystemUpdateEmitterNormal(pVeffect->pPsys[ct], &norm);
                    } else {
                        sVec3 particleNormal;

                        Vec3_MulMat(&particleNormal, &pVeffect->pParticleSysDef[ct]->normal, &pVeffect->mat);
                        ParticleSystemUpdateEmitterNormal(pVeffect->pPsys[ct], &particleNormal);
                    }
                    continue;
                }

                if (pVeffect->commenced[ct] == 0 && pVeffect->currentTime > pVeffect->pParticleSysDef[ct]->timeCommences) {
                    VeffectSpawnParticleSystem(pVeffect, ct);

                    if (pVeffect->repeater != 0.0f) {
                        if (pVeffect->numParticles) {
                            // the results aren't used: nothing is done for these two any more
                            strstr(pVeffect->pParticleSysDef[0]->pDesc->pName, "steamjet");
                            strstr(pVeffect->pParticleSysDef[0]->pDesc->pName, "steamburst");
                        }
                    }
                }
            }
        }

        if (pVeffect->lifetime > 0.0f) {
            if (pVeffect->totalTime > pVeffect->lifetime) {
                sVeffect *pRemoveMe;

                pRemoveMe = pVeffect;
                pVeffect = pVeffect->pNext;
                VeffectRemove(pRemoveMe);
                continue;
            }
        }

        if (pVeffect->type) {
            switch (pVeffect->type) {
            case VEFFECT_SPECIAL_TRAIL:
                VeffectTypeSpecialTrailUpdate(pVeffect, timeDelta);
                break;
            case VEFFECT_RAIN_SNOW:
                VeffectTypeRainSnow(pVeffect);
                break;
            case VEFFECT_SPRITE_CHAIN:
                VeffectTypeSpriteChainUpdate(pVeffect, timeDelta);
                break;
            case VEFFECT_SPRITE_MULTI:
                VeffectTypeSpriteMultiUpdate(pVeffect, timeDelta);
                break;
            case VEFFECT_SPRITE_ANIM:
                VeffectTypeSpriteAnimUpdate(pVeffect, timeDelta);
                break;
            }
        }

        pVeffect->currentTime += timeDelta;
        pVeffect->totalTime += timeDelta;

        pVeffect = pVeffect->pNext;
    }
}

/*
================
VeffectRenderSub

Draws one effect according to its type. depth isn't used
================
*/
void VeffectRenderSub(sVeffect *pVeffect, s32 depth, sMat43 *pViewMat)
{
    switch (pVeffect->type) {
    case VEFFECT_ENGINE_GLOWS:
        VeffectTypeSprite_EngineGlows(pVeffect, pViewMat);
        break;
    case VEFFECT_ENGINE_CONES:
        VeffectTypeSprite_EngineCones(pVeffect, pViewMat);
        break;
    case VEFFECT_ENGINE_TRAILS:
        VeffectTypeSprite_EngineTrails(pVeffect, pViewMat);
        break;
    case VEFFECT_SPRITE:
        VeffectTypeSprite(pVeffect, pViewMat);
        break;
    case VEFFECT_SPRITE_CHAIN:
        VeffectTypeSpriteChain(pVeffect, pViewMat);
        break;
    case VEFFECT_GLOW_SPRITE:
        VeffectTypeGlowSprite(pVeffect, pViewMat);
        break;
    case VEFFECT_SPRITE_MULTI:
        VeffectTypeSpriteMulti(pVeffect, pViewMat);
        break;
    case VEFFECT_SPRITE_ANIM:
        VeffectTypeSpriteAnim(pVeffect, pViewMat);
        break;
    case VEFFECT_LASER_BEAM:
        VeffectTypeLaserBeam(pVeffect, pViewMat);
        break;
    case VEFFECT_ELECTRIC_ARC:
        VeffectTypeElectricArc(pVeffect, pViewMat);
        break;
    case VEFFECT_3D_GLOW:
        VeffectType3DGlow(pVeffect, pViewMat);
        break;
    case VEFFECT_FLARE:
        VeffectTypeFlare(pVeffect, pViewMat);
        break;
    case VEFFECT_FLARE_SIMPLE:
        VeffectTypeFlareSimple(pVeffect, pViewMat);
        break;
    case VEFFECT_SPECIAL_TRAIL:
        VeffectTypeSpecialTrail(pVeffect, pViewMat);
        break;
    case VEFFECT_RING_SHOCK_WAVE:
        VeffectTypeRingShockWave(pVeffect, pViewMat);
        break;
    case VEFFECT_SHOCK_WAVE:
    case VEFFECT_BULLET_TRACE:
        VeffectTypeShockWave(pVeffect, pViewMat);
        break;
    case VEFFECT_SPOT_LIGHT:
        VeffectTypeSpotLight(pVeffect, pViewMat);
        break;
    case VEFFECT_ORBIT:
        VeffectTypeOrbit(pVeffect, pViewMat);
        break;
    case VEFFECT_LEECH:
        VeffectTypeLeech(pVeffect, pViewMat);
        break;
    case VEFFECT_RAPIER:
        VeffectTypeRapier(pVeffect, pViewMat);
        break;
    case VEFFECT_DEATH_STRIKE:
        VeffectTypeDeathStrike(pVeffect, pViewMat);
        break;
    case VEFFECT_SPECIAL_AD_ELECTRIC:
        VeffectSpecialAdElectric(pVeffect, pViewMat);
        break;
    case VEFFECT_VPT:
        VeffectTypeVPT(pVeffect, pViewMat);
        break;
    case VEFFECT_BLOBSPLASH:
        VeffectTypeBlobsplash(pVeffect);
        break;
    }
}

/*
================
VeffectRenderSubWorld

Draws one effect with its particle systems, behind or in front of it according to drawOrder. The world's sorted list calls it
================
*/
void VeffectRenderSubWorld(sVeffect *pVeffect)
{
    sMat43 viewMat;
    s32 ct;

    if (pVeffect->drawOrder == 0) {
        for (ct = 0; ct < pVeffect->numParticles; ct++) {
            if (pVeffect->pPsys[ct]) {
                if (pVeffect->pPsys[ct]->numberAlive && pVeffect->pPsys[ct]->cullState[gPSysClass.cameraNum] != PARTICLE_CULL_AWAY) {
                    ParticleSystemRenderIndividual(pVeffect->pPsys[ct]);
                }
                pVeffect->pPsys[ct]->renderWorld = 1;
            }
        }
    }

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    XAlphaFunc(X_COMP_ALWAYS, 2);

    switch (pVeffect->type) {
    case VEFFECT_ENGINE_GLOWS:
        VeffectTypeSprite_EngineGlows(pVeffect, &viewMat);
        break;
    case VEFFECT_ENGINE_CONES:
        VeffectTypeSprite_EngineCones(pVeffect, &viewMat);
        break;
    case VEFFECT_ENGINE_TRAILS:
        VeffectTypeSprite_EngineTrails(pVeffect, &viewMat);
        break;
    case VEFFECT_SPRITE:
        VeffectTypeSprite(pVeffect, &viewMat);
        break;
    case VEFFECT_SPRITE_CHAIN:
        VeffectTypeSpriteChain(pVeffect, &viewMat);
        break;
    case VEFFECT_GLOW_SPRITE:
        VeffectTypeGlowSprite(pVeffect, &viewMat);
        break;
    case VEFFECT_SPRITE_MULTI:
        VeffectTypeSpriteMulti(pVeffect, &viewMat);
        break;
    case VEFFECT_SPRITE_ANIM:
        VeffectTypeSpriteAnim(pVeffect, &viewMat);
        break;
    case VEFFECT_LASER_BEAM:
        VeffectTypeLaserBeam(pVeffect, &viewMat);
        break;
    case VEFFECT_ELECTRIC_ARC:
        VeffectTypeElectricArc(pVeffect, &viewMat);
        break;
    case VEFFECT_3D_GLOW:
        VeffectType3DGlow(pVeffect, &viewMat);
        break;
    case VEFFECT_FLARE:
        VeffectTypeFlare(pVeffect, &viewMat);
        break;
    case VEFFECT_FLARE_SIMPLE:
        VeffectTypeFlareSimple(pVeffect, &viewMat);
        break;
    case VEFFECT_SPECIAL_TRAIL:
        VeffectTypeSpecialTrail(pVeffect, &viewMat);
        break;
    case VEFFECT_SHOCK_WAVE:
        VeffectTypeShockWave(pVeffect, &viewMat);
        break;
    case VEFFECT_RING_SHOCK_WAVE:
        VeffectTypeRingShockWave(pVeffect, &viewMat);
        break;
    case VEFFECT_SPOT_LIGHT:
        VeffectTypeSpotLight(pVeffect, &viewMat);
        break;
    case VEFFECT_ORBIT:
        VeffectTypeOrbit(pVeffect, &viewMat);
        break;
    case VEFFECT_LEECH:
        VeffectTypeLeech(pVeffect, &viewMat);
        break;
    case VEFFECT_RAPIER:
        VeffectTypeRapier(pVeffect, &viewMat);
        break;
    case VEFFECT_DEATH_STRIKE:
        VeffectTypeDeathStrike(pVeffect, &viewMat);
        break;
    case VEFFECT_BULLET_TRACE:
        VeffectTypeBulletTrace(pVeffect, &viewMat);
        break;
    case VEFFECT_SPECIAL_AD_ELECTRIC:
        VeffectSpecialAdElectric(pVeffect, &viewMat);
        break;
    case VEFFECT_VPT:
        VeffectTypeVPT(pVeffect, &viewMat);
        break;
    case VEFFECT_BLOBSPLASH:
        VeffectTypeBlobsplash(pVeffect);
        break;
    }

    if (pVeffect->drawOrder == 1) {
        for (ct = 0; ct < pVeffect->numParticles; ct++) {
            if (pVeffect->pPsys[ct]) {
                if (pVeffect->pPsys[ct]->numberAlive && pVeffect->pPsys[ct]->cullState[gPSysClass.cameraNum] != PARTICLE_CULL_AWAY) {
                    ParticleSystemRenderIndividual(pVeffect->pPsys[ct]);
                }
                pVeffect->pPsys[ct]->renderWorld = 1;
            }
        }
    }
}

/*
================
VeffectRenderAll

Draws the effects that don't go through the world's sorted list
================
*/
void VeffectRenderAll(void)
{
    sVeffectClass *pVeffectVar = &gVeffectVar;
    sVeffect *pVeffect = pVeffectVar->pVeffectList;
    sMat43 viewMat;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    XAlphaFunc(X_COMP_ALWAYS, 2);

    pVeffect = pVeffectVar->pVeffectList;

    while (pVeffect) {
        if (pVeffect->renderWorld == 0) {
            VeffectRenderSub(pVeffect, 0, &viewMat);
        }
        pVeffect = pVeffect->pNext;
    }
}

/*
================
VeffectRenderParticleSystems

Puts the particle systems that no effect has drawn into the world's sorted list, as far as the camera's selection set shows them
================
*/
void VeffectRenderParticleSystems(void)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystem *pSystem;
    u32 render;

    pSystem = pPSysClass->pFirst;
    while (pSystem) {
        if (pSystem->selectionTest) {
            if ((pSystem->selection & gXG4CameraVar.XG4Camera[gWorldRender.cameraNum].selset)
                    || (pSystem->selection == 0 && gXG4CameraVar.XG4Camera[gWorldRender.cameraNum].selset)
                    || gWorldRender.bSkipSelSets) {
                render = 1;
            } else {
                render = 0;
            }
        } else {
            render = 1;
        }

        if (render) {
            if (pSystem->numberAlive && pSystem->cullState[gPSysClass.cameraNum] != PARTICLE_CULL_AWAY) {
                if (pSystem->renderElsewhere && pSystem->renderWorld == 0) {
                    WorldRenderInsertSortObject(pSystem, ParticleSystemRenderIndividual, &pSystem->emitterPos);
                }

                pSystem->renderWorld = 0;
            }
        }

        pSystem = pSystem->pNext;
    }
}

/*
================
VeffectRender

Puts the effects into the world's sorted list, as far as the selection set and the distance to the nearest camera allow
================
*/
void VeffectRender(void)
{
    sVeffectClass *pVeffectVar = &gVeffectVar;
    sVeffect *pVeffect = pVeffectVar->pVeffectList;
    u32 render;

    while (pVeffect) {
        if (pVeffect->selectionTest) {
            if ((pVeffect->selection & gXG4CameraVar.XG4Camera[gWorldRender.cameraNum].selset)
                    || (pVeffect->selection == 0 && gXG4CameraVar.XG4Camera[gWorldRender.cameraNum].selset)
                    || gWorldRender.bSkipSelSets) {
                render = 1;
            } else {
                render = 0;
            }
        } else {
            if (pVeffect->numParticles == 0 && pVeffect->culldist) {
                sVec3 delta;
                u32 ct;
                f32 bestDist = 1000000.0f;
                f32 dist;

                for (ct = 0; ct < gXG4CameraVar.numActive; ct++) {
                    Vec3_Sub(&delta, &pVeffect->pos, &gXG4CameraVar.XG4Camera[ct].pos);

                    dist = Vec3_Len(&delta);
                    dist /= gXG4CameraVar.XG4Camera[ct].zoomCur;
                    if (dist < bestDist) {
                        bestDist = dist;
                    }
                }

                if (bestDist > pVeffect->culldist) {
                    render = 0;
                } else {
                    render = 1;
                }
            } else {
                render = 1;
            }
        }

        if (render) {
            if (pVeffect->renderWorld) {
                if (pVeffect->type == VEFFECT_SPECIAL_TRAIL) {
                    sTrailRT *trailRT = pVeffect->pRunTime;

                    WorldRenderInsertSortObject(pVeffect, VeffectRenderSubWorld, &trailRT->nodes[trailRT->nodeCount - 1].pos);
                } else {
                    WorldRenderInsertSortObject(pVeffect, VeffectRenderSubWorld, &pVeffect->pos);
                }
            }
        }

        pVeffect = pVeffect->pNext;
    }
}

/*
================
VeffectStop

Takes an effect out of the list, stops its particle systems, clears the owner's pointer to it and frees its memory. mode isn't used
================
*/
void VeffectStop(sVeffect *pVeffect, s32 mode)
{
    s32 ct;
    sVeffect *pTemp;
    s32 curMoved = 0;

    if (pVeffect) {
        if (pVeffect->stopMode == 0) {
            for (ct = 0; ct < pVeffect->numParticles; ct++) {
                if (pVeffect->pPsys[ct]) {
                    pVeffect->pPsys[ct]->renderWorld = 0;
                    ParticleSystemStop(pVeffect->pPsys[ct], pVeffect->pParticleSysDef[ct]->decay, 1);
                    pVeffect->pPsys[ct] = NULL;
                }
            }

            if (pVeffect->pPrev) {
                pTemp = pVeffect->pPrev;
                pTemp->pNext = pVeffect->pNext;
            }
            if (pVeffect->pNext) {
                pTemp = pVeffect->pNext;
                pTemp->pPrev = pVeffect->pPrev;
            }

            if (gVeffectVar.pVeffectCur == pVeffect) {
                pTemp = pVeffect->pNext;
                while (pTemp) {
                    gVeffectVar.pVeffectCur = pTemp;
                    curMoved = 1;
                    pTemp = pVeffect->pNext;    // BUG: not pTemp->pNext. It would never end, but the current effect is the last one and has no pNext
                }

                if (curMoved == 0) {
                    gVeffectVar.pVeffectCur = pVeffect->pPrev;

                    if (!gVeffectVar.pVeffectCur) {
                        gVeffectVar.pVeffectList = NULL;
                    }
                }
            }

            if (pVeffect == gVeffectVar.pVeffectList) {
                gVeffectVar.pVeffectList = pVeffect->pNext;
            }

            if (pVeffect->pOriginator) {
                s32 addr = (s32) pVeffect->pOriginator;
                s32 **pAddr = (s32 **) addr;

                *pAddr = NULL;
            }

            switch (pVeffect->type) {
            case VEFFECT_SPECIAL_TRAIL:
            case VEFFECT_SPOT_LIGHT:
                if (pVeffect->pRunTime) {
                    MemBlockFree((memHandle *) &pVeffect->pRunTime);
                }
                break;
            case VEFFECT_SPRITE:
            case VEFFECT_ENGINE_GLOWS:
            case VEFFECT_SPRITE_ANIM:
            case VEFFECT_GLOW_SPRITE:
            case VEFFECT_VPT:
                if (pVeffect->numTextures < 2) {
                    MemFragDelete(gVeffectVar.pPoolSprite, pVeffect->pEdges);
                    break;
                }
                // with several textures the effect has a block of its own
            case VEFFECT_SPRITE_CHAIN:
            case VEFFECT_SPRITE_MULTI:
            case VEFFECT_ENGINE_CONES:
                MemBlockFree((memHandle *) &pVeffect->pEdges);
                break;
            case VEFFECT_ENGINE_TRAILS:
                if (pVeffect->pUVs) {
                    MemBlockFree((memHandle *) &pVeffect->pUVs);
                }
                break;
            case VEFFECT_SPECIAL_AD_ELECTRIC:
            case VEFFECT_BLOBSPLASH:
                if (pVeffect->pEdges) {
                    MemBlockFree((memHandle *) &pVeffect->pEdges);
                }
                break;
            }

            MemFragDelete(gVeffectVar.pPool, pVeffect);

            gVeffectVar.count--;

            pVeffect = NULL;
        }
    }
}

/*
================
VeffectSpawnParticleSystem

Starts particle system ct of an effect
================
*/
void VeffectSpawnParticleSystem(sVeffect *pVeffect, s32 ct)
{
    sVec3 particleNormal;
    sParticleSystemEmitter emit;
    sVec3 particlePos;
    sMat33 mat;

    emit.pMat = &pVeffect->mat;
    emit.pNormal = &pVeffect->norm;
    emit.pPos = &pVeffect->pos;
    emit.pOldPos = &pVeffect->posOld;

    Vec3_MulMat(&particleNormal, &pVeffect->pParticleSysDef[ct]->normal, &pVeffect->mat);

    ParticleSystemBuildMat(&mat, &particleNormal);
    Vec3_MulMat(&particlePos, &pVeffect->pParticleSysDef[ct]->posOffset, &mat);

    if (pVeffect->pParticleSysDef[ct]->inheritNormal == 2) {
        Vec3_Copy(&particlePos, &pVeffect->pParticleSysDef[ct]->posOffset);
        pVeffect->flags |= VEFFECT_FLAG_PLAIN_OFFSET;
    }

    if (pVeffect->pParticleSysDef[ct]->inheritNormal == 10) {
        Vec3_Copy(&particlePos, &pVeffect->pParticleSysDef[ct]->posOffset);
    }

    if (pVeffect->pParticleSysDef[ct]->pDesc->moveWithEmitter == PARTICLE_MOVE_FREE) {
        Vec3_Add(&particlePos, &particlePos, &pVeffect->pos);
    }

    if (pVeffect->pParticleSysDef[ct]->pDesc->emitterType >= PARTICLE_SYSTEM_EMITTER_CAMERA) {
        pVeffect->pPsys[ct] = ParticleSystemAdd(pVeffect->pParticleSysDef[ct]->pDesc, pVeffect->pParent,
                pVeffect->pParticleSysDef[ct]->maxParticles, &particleNormal, 0.0f, &emit, &pVeffect->pPsys[ct], pVeffect->flags);
    } else {
        pVeffect->pPsys[ct] = ParticleSystemAdd(pVeffect->pParticleSysDef[ct]->pDesc, &particlePos,
                pVeffect->pParticleSysDef[ct]->maxParticles, &particleNormal, 0.0f, &emit, &pVeffect->pPsys[ct], pVeffect->flags);
    }

    if (pVeffect->pPsys[ct]) {
        pVeffect->pPsys[ct]->renderElsewhere = pVeffect->renderWorld;
        pVeffect->pPsys[ct]->renderBias = ct;

        pVeffect->pPsys[ct]->renderFreezeUpdate = 1;

        pVeffect->pPsys[ct]->updateMode = pVeffect->updateMode;

        pVeffect->pPsys[ct]->selection = pVeffect->selection;
        pVeffect->pPsys[ct]->selectionTest = pVeffect->selectionTest;
    }

    pVeffect->commenced[ct] = 1;
}

/*
================
VeffectMatrixBuild

Sets the effect's matrix so that its z axis is pNormal, which is normalised on the way
================
*/
void VeffectMatrixBuild(sVeffect *pVeffect, sVec3 *pNormal)
{
    sVec3 world;
    sVec3 basisX;
    sVec3 basisY;

    Vec3_Normalise(pNormal);
    Vec3_Set(&world, 1.0f, 0.0f, 0.0f);

    if (fabsf(Vec3_Dot(&world, pNormal)) > 0.999f) {
        Vec3_Set(&world, 0.0f, 1.0f, 0.0f);
        Vec3_Cross(&basisX, pNormal, &world);
        Vec3_Cross(&basisY, pNormal, &basisX);
    } else {
        Vec3_Cross(&basisY, pNormal, &world);
        Vec3_Cross(&basisX, pNormal, &basisY);
    }

    Mat33_SetWithBasisVectors(&pVeffect->mat, &basisX, &basisY, pNormal);
}

/*
================
VeffectOffsetModify

Moves the emitter of one of the effect's particle systems. For any other component nothing happens: the offset that is worked out isn't stored
================
*/
void VeffectOffsetModify(sVeffect *pVeffect, sVec3 *pPos, s32 component)
{
    sVec3 offset;

    if (component < pVeffect->numParticles) {
        ParticleSystemUpdateEmitterPosition(pVeffect->pPsys[component], pPos);
    } else {
        Vec3_MulMat(&offset, pPos, &pVeffect->mat);
    }
}

/*
================
VeffectInstanceSfx

Empty in this release
================
*/
void VeffectInstanceSfx(sVeffectInstance *pInstance)
{
}

/*
================
VeffectInstanceInit

Starts the effects that are placed in the level
================
*/
void VeffectInstanceInit(sVeffectInstanceHeader *pInstanceDesc)
{
    s32 ct;
    s32 ct2;

    if (pInstanceDesc) {
        sVeffectInstance *pInstance = pInstanceDesc->pVeffectInstances[0];

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            pInstance->pVeffect = VeffectAdd((u32) pInstance->pVeffectRes, NULL, &pInstance->pos, &pInstance->norm, VEFFECT_PARENT_POS,
                    &pInstance->pVeffect, VEFFECT_FLAG_UPDATE_IN_TURN);

            VeffectInstanceSfx(pInstance);

            pInstance->pVeffect->selection = pInstance->selection;
            pInstance->pVeffect->selectionTest = 1;

            for (ct2 = 0; ct2 < pInstance->pVeffect->numParticles; ct2++) {
                if (pInstance->cullFlags) {
                    pInstance->pVeffect->pPsys[ct2]->renderFreezeUpdate = 0;
                }

                pInstance->pVeffect->pPsys[ct2]->selection = pInstance->selection;
                pInstance->pVeffect->pPsys[ct2]->selectionTest = 1;
            }

            pInstance++;
        }
    }
}

/*
================
VeffectInstanceTerm

Ends the effects that are placed in the level
================
*/
void VeffectInstanceTerm(sVeffectInstanceHeader *pInstanceDesc)
{
    s32 ct;

    if (pInstanceDesc) {
        sVeffectInstance *pInstance = pInstanceDesc->pVeffectInstances[0];

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            if (pInstance->pVeffect) {
                VeffectStop(pInstance->pVeffect, 0);
            }
            pInstance++;
        }
    }
}

/*
================
VeffectLevelInit

Starts the effects of a level
================
*/
void VeffectLevelInit(sVeffectInstanceHeader *pInstances)
{
    sVeffectClass *pVeffectVars = &gVeffectVar;

    pVeffectVars->pInstances = pInstances;

    VeffectInstanceInit(pInstances);
}

/*
================
VeffectLevelTerm

Ends the effects of a level
================
*/
void VeffectLevelTerm(sVeffectInstanceHeader *pInstances)
{
    VeffectInstanceTerm(pInstances);
}

/*
================
VeffectAdditiveInit

Sets the size and the centre of the full-screen fades for the number of players
================
*/
void VeffectAdditiveInit(void)
{
    switch (gGameVar.raceInfo.numHumanPlayers) {
    case 0:
    case 1:
        vAdditiveFadeDims.y = tanf(XGetFloat(X_FLOAT_FOV) / 2.0f * ONE_DEGREE) * 2.0f;
        vAdditiveFadeDims.x = vAdditiveFadeDims.y * XGetFloat(X_FLOAT_ASPECT_RATIO);
        vAdditiveFadeCentre[0].y = 0.0f;
        break;
    case 2:
        vAdditiveFadeCentre[0].y = 0.0f;
        vAdditiveFadeCentre[1].y = 0.0f;
        vAdditiveFadeDims.x = 3.5f;
        vAdditiveFadeDims.y = 1.0f;
        break;
    case 3:
    case 4:
        vAdditiveFadeDims.y = 1.0f;
        vAdditiveFadeDims.x = 1.75f;
        vAdditiveFadeCentre[0].y = 0.0f;
        vAdditiveFadeCentre[1].y = 0.0f;
        // BUG: there are only two centres, so these two write into gVFXTempXYZs
        vAdditiveFadeCentre[2].y = 0.0f;
        vAdditiveFadeCentre[3].y = 0.0f;
        break;
    }
}

/*
================
VeffectTypeLensflare

Draws a lens flare: a row of additive sprites on the line from the light through the middle of the screen, and a white-out when the light is near the
middle
================
*/
void VeffectTypeLensflare(sVeffect *pVeffect)
{
    sVeffectLensflare *pFlareInfo;
    sVeffectLensflareTex *pTexInfo;
    sVec4 lightPos = { 0 };
    sVec4 endPos;
    sVec3 finalPos;
    sVec3 rgbaMod;
    f32 dist;
    sXSprite spr;
    sXTexture *pTexture;
    f32 posX;
    f32 posY;
    s32 ct;
    f32 wd;
    f32 ht;
    sMat44 viewMat;
    sMat44 projMat;
    sMat44 finalMat;

    lightPos.w = 1.0f;

    Vec3_Copy((sVec3 *) &lightPos, &pVeffect->pos);

    pFlareInfo = pVeffect->pMiscInfo;
    pTexInfo = &pFlareInfo->texInfo;

    XMatrixMode(X_VIEW);
    XGetMatrix44(&viewMat);

    XMatrixMode(X_PROJECTION);
    XGetMatrix44(&projMat);

    Mat44_Mul(&finalMat, &viewMat, &projMat);

    Vec4_MulMat(&endPos, &lightPos, &finalMat);

    if (endPos.w != 0.0f) {
        finalPos.x = endPos.x / endPos.w;
        finalPos.y = endPos.y / endPos.w;
        finalPos.z = endPos.z / endPos.w;
    } else {
        finalPos.x = endPos.x;
        finalPos.y = endPos.y;
        finalPos.z = endPos.z;
    }

    if (endPos.w <= 0.0f) {
        return;
    }

    finalPos.z = 0.0f;

    dist = Vec3_Len(&finalPos);

    if (dist > 1.0f) {
        return;
    }

    Vec3_Normalise(&finalPos);

    spr.texture[0].x = 0.0f;
    spr.texture[0].y = 0.0f;
    spr.texture[1].x = 1.0f;
    spr.texture[1].y = 0.0f;
    spr.texture[2].x = 1.0f;
    spr.texture[2].y = 1.0f;
    spr.texture[3].x = 0.0f;
    spr.texture[3].y = 1.0f;

    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);

    XDepthMask(false);

    for (ct = 0; ct < pVeffect->numTextures; ct++) {
        pTexture = pVeffect->pXTX[ct];

        XSetTexture(0, pTexture);

        posX = finalPos.x * 320.0f * dist + 320.0f;
        posY = 240.0f - finalPos.y * 240.0f * dist;

        posX -= finalPos.x * (dist * 320.0f) * pTexInfo->scale;
        posY += finalPos.y * (dist * 240.0f) * pTexInfo->scale;

        spr.r = (u8) (pTexInfo->rgba.x - dist * pTexInfo->rgba.x);
        spr.g = (u8) (pTexInfo->rgba.y - dist * pTexInfo->rgba.y);
        spr.b = (u8) (pTexInfo->rgba.z - dist * pTexInfo->rgba.z);
        spr.a = 0;

        if (pTexInfo->rotate != 0.0f) {
            s32 angle = (int) (512.0f - pTexInfo->rotate * dist);
            f32 sd;
            f32 cd;

            sd = -gPSysClass.rotateTable[angle].y;
            cd = gPSysClass.rotateTable[angle].x;
            wd = XTextureGetWidth(pTexture) * cd + XTextureGetHeight(pTexture) * sd;
            ht = XTextureGetHeight(pTexture) * cd - XTextureGetWidth(pTexture) * sd;
            wd /= 2.0f;
            ht /= 2.0f;
        } else {
            wd = XTextureGetWidth(pTexture) * pTexInfo->size * 0.5f;
            ht = XTextureGetHeight(pTexture) * pTexInfo->size * 0.5f;
        }

        if (pTexInfo->scaleOverZ != 0.0f) {
            if (endPos.w < ABS(pTexInfo->scaleOverZ)) {
                wd *= 1.0f - endPos.w / ABS(pTexInfo->scaleOverZ);
                ht *= 1.0f - endPos.w / ABS(pTexInfo->scaleOverZ);
            } else {
                return;
            }
        }

        if (pFlareInfo->fadeOverTime != 0.0f) {
            if (pVeffect->totalTime < pFlareInfo->fadeOverTime) {
                rgbaMod.x = spr.r * pVeffect->totalTime / pFlareInfo->fadeOverTime;
                rgbaMod.y = spr.g * pVeffect->totalTime / pFlareInfo->fadeOverTime;
                rgbaMod.z = spr.b * pVeffect->totalTime / pFlareInfo->fadeOverTime;

                spr.r -= (u8) rgbaMod.x;
                spr.g -= (u8) rgbaMod.y;
                spr.b -= (u8) rgbaMod.z;
            } else {
                return;
            }
        }

        if (pFlareInfo->fadeOverZ != 0.0f) {
            if (endPos.w < pFlareInfo->fadeOverZ) {
                rgbaMod.x = spr.r * endPos.w / pFlareInfo->fadeOverZ;
                rgbaMod.y = spr.g * endPos.w / pFlareInfo->fadeOverZ;
                rgbaMod.z = spr.b * endPos.w / pFlareInfo->fadeOverZ;

                spr.r -= (u8) rgbaMod.x;
                spr.g -= (u8) rgbaMod.y;
                spr.b -= (u8) rgbaMod.z;
            } else {
                return;
            }
        }

        spr.pos[0].x = posX - wd;
        spr.pos[0].y = posY + ht;
        spr.pos[0].z = 0.9999f;
        spr.pos[1].x = posX - ht;
        spr.pos[1].y = posY - wd;
        spr.pos[1].z = 0.9999f;
        spr.pos[2].x = posX + wd;
        spr.pos[2].y = posY - ht;
        spr.pos[2].z = 0.9999f;
        spr.pos[3].x = posX + ht;
        spr.pos[3].y = posY + wd;
        spr.pos[3].z = 0.9999f;

        XSprite(&spr);
        pTexInfo++;
    }

    if (pFlareInfo->whiteOut != 0.0f) {
        XSetTexture(0, NULL);

        rgbaMod.x = 255.0f - dist * 255.0f / 0.3f;
        rgbaMod.y = 255.0f - dist * 255.0f / 0.3f;
        rgbaMod.z = 255.0f - dist * 255.0f / 0.3f;

        spr.a = 0;

        if (rgbaMod.x >= 0.0f && rgbaMod.y >= 0.0f && rgbaMod.z >= 0.0f) {
            spr.r = (u8) rgbaMod.x;
            spr.g = (u8) rgbaMod.y;
            spr.b = (u8) rgbaMod.z;
            spr.a = 0;

            if (pFlareInfo->fadeOverTime != 0.0f) {
                if (pVeffect->totalTime < pFlareInfo->fadeOverTime) {
                    rgbaMod.x = spr.r * pVeffect->totalTime / pFlareInfo->fadeOverTime;
                    rgbaMod.y = spr.g * pVeffect->totalTime / pFlareInfo->fadeOverTime;
                    rgbaMod.z = spr.b * pVeffect->totalTime / pFlareInfo->fadeOverTime;

                    spr.r -= (u8) rgbaMod.x;
                    spr.g -= (u8) rgbaMod.y;
                    spr.b -= (u8) rgbaMod.z;
                }
            }

            if (pFlareInfo->fadeOverZ != 0.0f) {
                if (endPos.w < pFlareInfo->fadeOverZ) {
                    rgbaMod.x = spr.r * endPos.w / pFlareInfo->fadeOverZ;
                    rgbaMod.y = spr.g * endPos.w / pFlareInfo->fadeOverZ;
                    rgbaMod.z = spr.b * endPos.w / pFlareInfo->fadeOverZ;

                    spr.r -= (u8) rgbaMod.x;
                    spr.g -= (u8) rgbaMod.y;
                    spr.b -= (u8) rgbaMod.z;
                }
            }

            spr.r *= (u8) pFlareInfo->whiteOut;
            spr.g *= (u8) pFlareInfo->whiteOut;
            spr.b *= (u8) pFlareInfo->whiteOut;

            spr.pos[0].x = 0.0f;
            spr.pos[0].y = 0.0f;
            spr.pos[0].z = 0.9999f;
            spr.pos[1].x = 640.0f;
            spr.pos[1].y = 0.0f;
            spr.pos[1].z = 0.9999f;
            spr.pos[2].x = 640.0f;
            spr.pos[2].y = 480.0f;
            spr.pos[2].z = 0.9999f;
            spr.pos[3].x = 0.0f;
            spr.pos[3].y = 480.0f;
            spr.pos[3].z = 0.9999f;
            XSprite(&spr);
        }
    }

    XDisable(X_BLEND);
}

/*
================
VeffectTypeGlow

Draws an additive glow around a light, as sprites on the screen
================
*/
void VeffectTypeGlow(sVeffect *pVeffect)
{
    sVeffectGlow *pGlowInfo;
    sVeffectGlowTex *pTexInfo;
    sVec4 lightPos = { 0 };
    sVec4 endPos;
    sVec3 finalPos;
    sVec3 rgbaMod;
    f32 dist;
    sXSprite spr;
    sXTexture *pTexture;
    f32 posX;
    f32 posY;
    s32 ct;
    f32 wd;
    f32 ht;
    sMat44 viewMat;
    sMat44 projMat;
    sMat44 finalMat;

    lightPos.w = 1.0f;

    Vec3_Copy((sVec3 *) &lightPos, &pVeffect->pos);

    pGlowInfo = pVeffect->pMiscInfo;
    pTexInfo = &pGlowInfo->texInfo;

    XMatrixMode(X_VIEW);
    XGetMatrix44(&viewMat);

    XMatrixMode(X_PROJECTION);
    XGetMatrix44(&projMat);

    Mat44_Mul(&finalMat, &viewMat, &projMat);

    Vec4_MulMat(&endPos, &lightPos, &finalMat);

    finalPos.x = endPos.x / endPos.w;
    finalPos.y = endPos.y / endPos.w;
    finalPos.z = endPos.z / endPos.w;

    if (endPos.z <= 0.0f) {
        return;
    }

    finalPos.z = 0.0f;

    dist = Vec3_Len(&finalPos);

    if (dist > 1.2f) {
        return;
    }

    Vec3_Normalise(&finalPos);

    spr.texture[0].x = 0.0f;
    spr.texture[0].y = 0.0f;
    spr.texture[1].x = 1.0f;
    spr.texture[1].y = 0.0f;
    spr.texture[2].x = 1.0f;
    spr.texture[2].y = 1.0f;
    spr.texture[3].x = 0.0f;
    spr.texture[3].y = 1.0f;

    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);

    for (ct = 0; ct < pVeffect->numTextures; ct++) {
        pTexture = pVeffect->pXTX[ct];

        XSetTexture(0, NULL);

        posX = finalPos.x * 320.0f * dist + 320.0f;
        posY = 240.0f - finalPos.y * 240.0f * dist;

        spr.r = (u8) pTexInfo->rgba.x;
        spr.g = (u8) pTexInfo->rgba.y;
        spr.b = (u8) pTexInfo->rgba.z;
        spr.a = 0;

        if (pTexInfo->dotpVisible != 2.0f) {
            sVec3 camNorm = { 0.0f, 0.0f, 1.0f };
            f32 dotp;

            Vec3_MulMat(&camNorm, &camNorm, XG4CameraGetMatrix(WorldRenderGetActiveCamera()));

            dotp = Vec3_Dot(&pVeffect->norm, &camNorm);

            if (pTexInfo->fadeInOut != 0.0f) {
                f32 fadeRange = pTexInfo->dotpVisible - pTexInfo->fadeInOut;

                if (dotp < pTexInfo->fadeInOut && dotp > pTexInfo->dotpVisible) {
                    f32 sf = (dotp - pTexInfo->fadeInOut) / fadeRange;

                    // BUG: sf lies between 0 and 1, so that the cast makes it 0 and the glow goes out instead of fading
                    spr.r *= (u8) sf;
                    spr.g *= (u8) sf;
                    spr.b *= (u8) sf;
                }
                if (dotp > pTexInfo->fadeInOut) {
                    return;
                }
            } else {
                if (dotp > pTexInfo->dotpVisible) {
                    return;
                }
            }
        }

        if (pTexInfo->rotate != 0.0f) {
            s32 angle = (int) (512.0f - pTexInfo->rotate * dist);
            f32 sd;
            f32 cd;

            sd = -gPSysClass.rotateTable[angle].y;
            cd = gPSysClass.rotateTable[angle].x;
            wd = XTextureGetWidth(pTexture) * cd + XTextureGetHeight(pTexture) * sd;
            ht = XTextureGetHeight(pTexture) * cd - XTextureGetWidth(pTexture) * sd;
            wd /= 2.0f;
            ht /= 2.0f;
        } else {
            wd = XTextureGetWidth(pTexture) * pTexInfo->size * 0.5f;
            ht = XTextureGetHeight(pTexture) * pTexInfo->size * 0.5f;
        }

        if (pTexInfo->scaleOverZ != 0.0f) {
            if (endPos.w < ABS(pTexInfo->scaleOverZ)) {
                wd *= 1.0f - endPos.w / ABS(pTexInfo->scaleOverZ);
                ht *= 1.0f - endPos.w / ABS(pTexInfo->scaleOverZ);
            } else {
                return;
            }
        }

        if (pGlowInfo->fadeOverTime != 0.0f) {
            if (pVeffect->totalTime < pGlowInfo->fadeOverTime) {
                rgbaMod.x = spr.r * pVeffect->totalTime / pGlowInfo->fadeOverTime;
                rgbaMod.y = spr.g * pVeffect->totalTime / pGlowInfo->fadeOverTime;
                rgbaMod.z = spr.b * pVeffect->totalTime / pGlowInfo->fadeOverTime;

                spr.r -= (u8) rgbaMod.x;
                spr.g -= (u8) rgbaMod.y;
                spr.b -= (u8) rgbaMod.z;
            } else {
                return;
            }
        }

        if (pGlowInfo->fadeOverZ != 0.0f) {
            if (endPos.w < pGlowInfo->fadeOverZ) {
                rgbaMod.x = spr.r * endPos.w / pGlowInfo->fadeOverZ;
                rgbaMod.y = spr.g * endPos.w / pGlowInfo->fadeOverZ;
                rgbaMod.z = spr.b * endPos.w / pGlowInfo->fadeOverZ;

                spr.r -= (u8) rgbaMod.x;
                spr.g -= (u8) rgbaMod.y;
                spr.b -= (u8) rgbaMod.z;
            } else {
                return;
            }
        }

        spr.pos[0].x = posX - wd;
        spr.pos[0].y = posY + ht;
        spr.pos[0].z = 0.2f;
        spr.pos[1].x = posX - ht;
        spr.pos[1].y = posY - wd;
        spr.pos[1].z = 0.2f;
        spr.pos[2].x = posX + wd;
        spr.pos[2].y = posY - ht;
        spr.pos[2].z = 0.2f;
        spr.pos[3].x = posX + ht;
        spr.pos[3].y = posY + wd;
        spr.pos[3].z = 0.2f;

        XSprite(&spr);
        pTexInfo++;
    }

    XDisable(X_BLEND);
}

/*
================
VeffectTypeGlowSprite

Draws a glow as sprites in the world that face the camera, each fading with the angle, the time and the distance
================
*/
void VeffectTypeGlowSprite(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectLightsSprite *pLightsSpriteInfo;
    sVeffectLightsSpriteTex *pLightsSpriteTexInfo;
    sVec4 lightPos = { 0 };
    sVec3 rgbaMod;
    f32 dist;
    sXTexture *pTexture;
    s32 ct;
    f32 wd;    // never read
    f32 ht;    // never read
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 sd;
    f32 cd;
    sVec3 *pXYZs;
    s32 *pRGBAs;
    sVec3 vector;
    u32 colour;

    lightPos.w = 1.0f;

    pXYZs = pVeffect->pXYZs;
    pRGBAs = (s32 *) pVeffect->pRGBAs;

    pLightsSpriteInfo = pVeffect->pMiscInfo;
    pLightsSpriteTexInfo = &pLightsSpriteInfo->texInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();

    XEnable(X_BLEND);
    XBlendFunc(0, pLightsSpriteTexInfo->blend);
    XEnable(X_CLIPPING);
    XDepthMask(false);
    XDisable(X_LIGHTING);

    Vec3_Sub(&vector, &pVeffect->pos, XG4CameraGetPos(WorldRenderGetActiveCamera()));
    dist = Vec3_Len(&vector);

    for (ct = 0; ct < pVeffect->numTextures; ct++) {
        pTexture = pVeffect->pXTX[ct];

        XSetTexture(0, pTexture);

        r = (int) pLightsSpriteTexInfo->rgba.x;
        g = (int) pLightsSpriteTexInfo->rgba.y;
        b = (int) pLightsSpriteTexInfo->rgba.z;
        a = (int) pLightsSpriteTexInfo->rgba.w;

        if (pLightsSpriteTexInfo->dotpVisible != 2.0f) {
            sVec3 camNorm = { 0.0f, 0.0f, 1.0f };
            f32 dotp;

            Vec3_MulMat(&camNorm, &camNorm, XG4CameraGetMatrix(WorldRenderGetActiveCamera()));

            dotp = Vec3_Dot(&pVeffect->norm, &camNorm);

            if (pLightsSpriteTexInfo->fadeInOut != 0.0f) {
                f32 fadeRange = pLightsSpriteTexInfo->dotpVisible - pLightsSpriteTexInfo->fadeInOut;

                if (dotp > pLightsSpriteTexInfo->fadeInOut && dotp < pLightsSpriteTexInfo->dotpVisible) {
                    f32 sf;

                    sf = (ABS(dotp) - ABS(pLightsSpriteTexInfo->dotpVisible)) / fadeRange;
                    r = (int) (r * sf);
                    g = (int) (g * sf);
                    b = (int) (b * sf);
                }
                if (dotp > pLightsSpriteTexInfo->dotpVisible) {
                    continue;
                }
            } else {
                if (dotp > pLightsSpriteTexInfo->dotpVisible) {
                    continue;
                }
            }
        }

        if (pLightsSpriteTexInfo->rotate != 0.0f) {
            s32 angle = (int) (512.0f - pLightsSpriteTexInfo->rotate * dist);
            f32 sd;
            f32 cd;

            sd = -gPSysClass.rotateTable[angle].y;
            cd = gPSysClass.rotateTable[angle].x;
            wd = XTextureGetWidth(pTexture) * cd + XTextureGetHeight(pTexture) * sd;
            ht = XTextureGetHeight(pTexture) * cd - XTextureGetWidth(pTexture) * sd;
            wd /= 2.0f;
            ht /= 2.0f;
        } else {
            cd = 1.0f;
            sd = 0.0f;
            wd = XTextureGetWidth(pTexture) * pLightsSpriteTexInfo->size * 0.5f;
            ht = XTextureGetHeight(pTexture) * pLightsSpriteTexInfo->size * 0.5f;
        }

        if (pLightsSpriteTexInfo->scaleOverZ != 0.0f) {
            if (dist < ABS(pLightsSpriteTexInfo->scaleOverZ)) {
                wd *= 1.0f - dist / ABS(pLightsSpriteTexInfo->scaleOverZ);
                ht *= 1.0f - dist / ABS(pLightsSpriteTexInfo->scaleOverZ);
            } else {
                continue;
            }
        }

        if (pLightsSpriteInfo->fadeOverTime != 0.0f) {
            if (pVeffect->totalTime < pLightsSpriteInfo->fadeOverTime) {
                rgbaMod.x = r * pVeffect->totalTime / pLightsSpriteInfo->fadeOverTime;
                rgbaMod.y = g * pVeffect->totalTime / pLightsSpriteInfo->fadeOverTime;
                rgbaMod.z = b * pVeffect->totalTime / pLightsSpriteInfo->fadeOverTime;

                r -= (u8) rgbaMod.x;
                g -= (u8) rgbaMod.y;
                b -= (u8) rgbaMod.z;
            } else {
                continue;
            }
        }

        if (pLightsSpriteInfo->fadeOverZ != 0.0f) {
            if (dist < pLightsSpriteInfo->fadeOverZ) {
                rgbaMod.x = r * dist / pLightsSpriteInfo->fadeOverZ;
                rgbaMod.y = g * dist / pLightsSpriteInfo->fadeOverZ;
                rgbaMod.z = b * dist / pLightsSpriteInfo->fadeOverZ;

                r -= (u8) rgbaMod.x;
                g -= (u8) rgbaMod.y;
                b -= (u8) rgbaMod.z;
            } else {
                continue;
            }
        }

        if (pLightsSpriteTexInfo->blend == 4) {
            f32 alpha = a / 255.0f;

            colour = (u8) (r * alpha) | ((u8) (g * alpha) << 8) | ((u8) (b * alpha) << 16)
                    | (a << 24);
        } else {
            colour = r | (g << 8) | (b << 16) | (a << 24);
        }

        Vec3_MulMat43(&vector, &pVeffect->pos, pViewMat);

        pXYZs->x = vector.x + pLightsSpriteTexInfo->size * cd + -pLightsSpriteTexInfo->size * -sd;
        pXYZs->y = vector.y + pLightsSpriteTexInfo->size * sd + -pLightsSpriteTexInfo->size * cd;
        pXYZs->z = vector.z;
        pXYZs++;
        pXYZs->x = vector.x + -pLightsSpriteTexInfo->size * cd + -pLightsSpriteTexInfo->size * -sd;
        pXYZs->y = vector.y + -pLightsSpriteTexInfo->size * sd + -pLightsSpriteTexInfo->size * cd;
        pXYZs->z = vector.z;
        pXYZs++;
        pXYZs->x = vector.x + pLightsSpriteTexInfo->size * cd + pLightsSpriteTexInfo->size * -sd;
        pXYZs->y = vector.y + pLightsSpriteTexInfo->size * sd + pLightsSpriteTexInfo->size * cd;
        pXYZs->z = vector.z;
        pXYZs++;
        pXYZs->x = vector.x + -pLightsSpriteTexInfo->size * cd + pLightsSpriteTexInfo->size * -sd;
        pXYZs->y = vector.y + -pLightsSpriteTexInfo->size * sd + pLightsSpriteTexInfo->size * cd;
        pXYZs->z = vector.z;
        pXYZs++;

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        pLightsSpriteTexInfo++;

        XVertexPointer((f32 *) pVeffect->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pVeffect->pRGBAs, 4);
        XTexCoordPointer(0, (f32 *) pVeffect->pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pVeffect->pEdges, 1);

        XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        pXYZs = pVeffect->pXYZs;
        pRGBAs = (s32 *) pVeffect->pRGBAs;
    }

    XDepthMask(true);
    XDisable(X_CLIPPING);
    XDisable(X_BLEND);

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

f32 AB_UVscaler = 33.3f;
f32 AB_MAX_U = 33.3f;

/*
================
VeffectUpdateEngineTrail_UVs

Spreads the texture along the trails of the six engines. numPolys isn't used
================
*/
void VeffectUpdateEngineTrail_UVs(sVeffect *pVeffect, s32 numPolys)
{
    s32 numVerts = 12;
    f32 u;
    f32 u_step = AB_UVscaler / numVerts;
    s32 engine;
    u8 i;

    for (engine = 0; engine < 6; engine++) {
        s32 start = engine * numVerts;

        pVeffect->pUVs[start].x = 1.0f;
        pVeffect->pUVs[start].y = 0.0f;

        u = 1.0f;
        for (i = start + 1; i < start + numVerts; i++) {
            if (!(i & 1)) {
                u -= u_step;
            }
            pVeffect->pUVs[i].x = u;
            pVeffect->pUVs[i].y = pVeffect->pUVs[i - 1].y == 1.0f ? 0.0f : 1.0f;
        }
    }
}

f32 VFX_DEBUG_MAXDIST_TRAILS_BOOSTERS = 6000.0f;
f32 VFX_DEBUG_MAXDIST_TRAILS_STREAMERS = 4000.0f;
f32 VFX_DEBUG_MAXDIST_CONES_BURNERS = 1500.0f;
f32 VFX_DEBUG_MAXDIST_CONES_BOOSTERS = 1000.0f;
f32 VFX_DEBUG_MAXDIST_CONES_STREAMERS = 500.0f;

/*
================
VeffectCheckCameraVisibility

Whether one of the first two cameras sees the bike from behind
================
*/
u8 VeffectCheckCameraVisibility(sCycle *pCycle)
{
    u32 ct;

    for (ct = 0; ct < 2; ct++) {
        if (XG4CameraActive(ct) == true) {
            sVec3 v;
            sVec3 dir = { 0.0f, 0.0f, 1.0f };

            Vec3_Sub(&v, &pCycle->pos, XG4CameraGetPos(ct));
            Vec3_MulMat(&dir, &dir, &pCycle->mat);
            Vec3_Normalise(&v);

            if (Vec3_Dot(&dir, &v) > 0.0f) {
                return 1;
            }
        }
    }

    return 0;
}

/*
================
VeffectCheckDistanceVisibility

Whether the camera being drawn sees the bike from behind and near enough. maxDist and distOut are squares of distances
================
*/
u8 VeffectCheckDistanceVisibility(sCycle *pCycle, f32 *distOut, f32 maxDist)
{
    sVec3 v;
    sVec3 dir = { 0.0f, 0.0f, 1.0f };
    f32 dist;
    sVec3 *pWorldCamPos = WorldRenderGetActiveCameraPos();

    Vec3_Sub(&v, &pCycle->pos, pWorldCamPos);
    dist = Vec3_LenSquared(&v);

    if (distOut) {
        *distOut = dist;
    }

    if (dist > maxDist) {
        return 0;
    }

    Vec3_MulMat(&dir, &dir, &pCycle->mat);
    Vec3_Normalise(&v);

    if (Vec3_Dot(&dir, &v) <= 0.0f) {
        return 0;
    }

    return 1;
}

/*
================
VeffectCheckTrailsDistance

Whether the bike is near enough to the camera being drawn. maxDist is the square of a distance
================
*/
u8 VeffectCheckTrailsDistance(sCycle *pCycle, f32 maxDist)
{
    sVec3 v;
    sVec3 *pWorldCamPos = WorldRenderGetActiveCameraPos();

    Vec3_Sub(&v, &pCycle->pos, pWorldCamPos);

    if (Vec3_LenSquared(&v) > maxDist) {
        return 0;
    }

    return 1;
}

/*
================
VeffectInitEngineTrails

Lays the trails of some engines flat across the bike, before they start to follow it
================
*/
void VeffectInitEngineTrails(sVeffect *pVeffect, s32 startEngine, s32 endEngine)
{
    sVeffectEngineTrails *pSpriteInfo = pVeffect->pMiscInfo;
    sMat33 mat;
    sVec3 *pXYZs = pVeffect->pXYZs;
    f32 tempColour;
    s32 ET_VERTS;
    f32 ET_HALF_VERTS;
    f32 x;
    f32 x_step;
    f32 oldX;
    s32 engine;
    u8 i;

    ET_VERTS = (s32) pVeffect->misc;
    ET_HALF_VERTS = ET_VERTS / 2.0f;

    x_step = 1.0f / ET_HALF_VERTS;

    ParticleSystemBuildMat(&mat, &pSpriteInfo->norm);

    Mat33_Mul(&mat, &mat, &pVeffect->mat);

    for (engine = startEngine; engine < endEngine; engine++) {
        sVec3 offset;
        s32 v = engine * 16;

        Vec3_MulMat(&offset, &pSpriteInfo->offset[engine], &pVeffect->mat);

        pXYZs[v].x = 1.0f;
        pXYZs[v].y = 0.0f;
        pXYZs[v].z = 0.0f;

        oldX = pXYZs[v].x;

        pXYZs[v].x *= pSpriteInfo->size[engine];
        Vec3_MulMat(&pXYZs[v], &pXYZs[v], &mat);
        Vec3_Add(&pXYZs[v], &pXYZs[v], &pVeffect->pos);
        Vec3_Add(&pXYZs[v], &pXYZs[v], &offset);

        x = 1.0f;
        for (i = v + 1; i < v + ET_VERTS; i++) {
            if (!(i & 1)) {
                x -= x_step;
            }

            pXYZs[i].x = oldX < 0.0f ? x : -x;
            pXYZs[i].y = 0.0f;
            pXYZs[i].z = 0.0f;

            oldX = pXYZs[i].x;

            pXYZs[i].x *= pSpriteInfo->size[engine];
            Vec3_MulMat(&pXYZs[i], &pXYZs[i], &mat);
            Vec3_Add(&pXYZs[i], &pXYZs[i], &pVeffect->pos);
            Vec3_Add(&pXYZs[i], &pXYZs[i], &offset);
        }

        tempColour = pSpriteInfo->RGBA1.w;

        x = 0.0f;
        for (i = 0; i < 16; i++) {
            if (i > 4) {
                if (!(i & 1)) {
                    x += 1.0f;
                }
            }

            pVeffect->pUVs[i + v].x += 1.0f / AB_UVscaler;

            tempColour -= x * (tempColour / 12.0f);

            pVeffect->pRGBAs[i + v] = (u8) pSpriteInfo->RGBA1.x | ((u8) pSpriteInfo->RGBA1.y << 8) | ((u8) pSpriteInfo->RGBA1.z << 16)
                    | ((u8) tempColour << 24);
        }
    }
}

f32 gSPEED_SCALER = 0.1f;

/*
================
VeffectTypeSprite_EngineTrails

Draws the trails behind a bike's engines. Each frame the vertices move on by one pair, and a new pair starts at the engine
================
*/
void VeffectTypeSprite_EngineTrails(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectEngineTrails *pSpriteInfo = pVeffect->pMiscInfo;
    sCycle *pCycle = pVeffect->pParent;
    f32 dist;
    f32 currentSpeed = gAIVar.raceAIBikeDetails[pCycle->cycleNo].currentSpeed;
    s32 numEngines = pSpriteInfo->numEngines;

    if (pCycle->physics.controlMode == PHYSICS_CONTROL_ON) {
        currentSpeed = pCycle->physics.speed;
    }

    if (currentSpeed < AB_MinSpeed) {
        pVeffect->last_rendered = 0;
        return;
    }

    if (!VeffectCheckDistanceVisibility(pCycle, &dist, 160000.0f)) {
        pVeffect->last_rendered = 0;
        return;
    }

    if (dist > VFX_DEBUG_MAXDIST_TRAILS_STREAMERS) {
        numEngines -= 2;
    }

    if (dist > VFX_DEBUG_MAXDIST_TRAILS_BOOSTERS) {
        numEngines -= 2;
    }

    if (pVeffect->last_rendered == 0) {
        VeffectInitEngineTrails(pVeffect, 0, numEngines);

        pVeffect->last_rendered = numEngines;
        return;
    }

    if (pVeffect->last_rendered < numEngines) {
        VeffectInitEngineTrails(pVeffect, pVeffect->last_rendered, numEngines);
    }

    pVeffect->last_rendered = numEngines;

    if (pVeffect && pVeffect->misc != 0.0f) {
        sMat33 mat;
        sVec3 *pXYZs;
        u8 *pEdges;
        u32 *pRGBAs;
        sVec2 *pUVs;
        f32 cappedSpeed;
        s32 engine;

        pXYZs = pVeffect->pXYZs;
        pUVs = pVeffect->pUVs;

        XMatrixMode(X_VIEW);
        XPushMatrix();
        XLoadIdentity();

        XDisable(X_LIGHTING);
        XDepthMask(false);
        XDisable(X_CULL_FACE);
        XEnable(X_BLEND);

        XBlendFunc(0, pSpriteInfo->blendFunc);
        XEnable(X_CLIPPING);

        XSetTexture(0, pVeffect->pXTX[0]);

        cappedSpeed = MIN(currentSpeed, 1.0f);
        cappedSpeed += gSPEED_SCALER;

        ParticleSystemBuildMat(&mat, &pSpriteInfo->norm);
        Mat33_Mul(&mat, &mat, &pVeffect->mat);

        for (engine = 0; engine < numEngines; engine++) {
            sVec3 offset;
            s32 v = engine * 16;
            u8 i;

            Vec3_MulMat(&offset, &pSpriteInfo->offset[engine], &pVeffect->mat);

            for (i = v + 15; i >= v + 2; i--) {
                pXYZs[i] = pXYZs[i - 2];
            }

            pXYZs[v].x = gPSysClass.rotateTable[pSpriteInfo->Angle1[engine]].x;
            pXYZs[v].y = gPSysClass.rotateTable[pSpriteInfo->Angle1[engine]].y;
            pXYZs[v].z = 0.0f;

            pXYZs[v + 1].x = gPSysClass.rotateTable[pSpriteInfo->Angle2[engine]].x;
            pXYZs[v + 1].y = gPSysClass.rotateTable[pSpriteInfo->Angle2[engine]].y;
            pXYZs[v + 1].z = 0.0f;

            pXYZs[v].x *= pSpriteInfo->size[engine];
            pXYZs[v].y *= pSpriteInfo->size[engine];

            pXYZs[v + 1].x *= pSpriteInfo->size[engine];
            pXYZs[v + 1].y *= pSpriteInfo->size[engine];

            pXYZs[v].x *= cappedSpeed;
            pXYZs[v].y *= cappedSpeed;

            pXYZs[v + 1].x *= cappedSpeed;
            pXYZs[v + 1].y *= cappedSpeed;

            Vec3_MulMat(&pXYZs[v], &pXYZs[v], &mat);
            Vec3_MulMat(&pXYZs[v + 1], &pXYZs[v + 1], &mat);

            Vec3_Add(&pXYZs[v], &pXYZs[v], &pVeffect->pos);
            Vec3_Add(&pXYZs[v + 1], &pXYZs[v + 1], &pVeffect->pos);

            Vec3_Add(&pXYZs[v], &pXYZs[v], &offset);
            Vec3_Add(&pXYZs[v + 1], &pXYZs[v + 1], &offset);

            for (i = v; i < v + 16; i++) {
                Vec3_MulMat43(&gVFXTempXYZs[i], &pXYZs[i], pViewMat);

                if (pUVs[engine * 16].x >= AB_MAX_U) {
                    pUVs[i].x -= AB_MAX_U;
                }
            }

            pEdges = (u8 *) pVeffect->pEdges + v;
            pRGBAs = pVeffect->pRGBAs + v;

            XVertexPointer((f32 *) &gVFXTempXYZs[v], sizeof(sVec3));
            XColorPointer((u8 *) pRGBAs, 4);
            XTexCoordPointer(0, (f32 *) &pVeffect->pUVs[v], sizeof(sVec2));
            XEdgeFlagPointer((s8 *) pEdges, 1);

            XDrawArrays(X_TRIANGLE_STRIP, 0, 16);
        }

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XDisable(X_CLIPPING);
        XDepthMask(false);

        XMatrixMode(X_VIEW);
        XPopMatrix();
    }
}

/*
================
MATH_LookAtPoint

Builds the matrix whose z axis points against dir
================
*/
void MATH_LookAtPoint(sMat33 *mat, sVec3 dir)
{
    sVec3 x;
    sVec3 y;
    f32 AXIAL_DEGENERACY_THRESHOLD = 0.8f;

    Vec3_Normalise(&dir);

    if (fabsf(dir.y) > AXIAL_DEGENERACY_THRESHOLD) {
        x.x = 1.0f;
        x.y = 0.0f;
        x.z = 0.0f;
        Vec3_Cross(&y, &dir, &x);
        Vec3_Cross(&x, &dir, &y);
    } else {
        y.x = 0.0f;
        y.y = 1.0f;
        y.z = 0.0f;

        Vec3_Cross(&x, &y, &dir);
        Vec3_Cross(&y, &dir, &x);
    }

    x.x = -x.x;
    x.y = -x.y;
    x.z = -x.z;

    dir.x = -dir.x;
    dir.y = -dir.y;
    dir.z = -dir.z;

    mat->Xx = x.x;
    mat->Xy = x.y;
    mat->Xz = x.z;

    mat->Yx = y.x;
    mat->Yy = y.y;
    mat->Yz = y.z;

    mat->Zx = dir.x;
    mat->Zy = dir.y;
    mat->Zz = dir.z;
}

f32 AB_FINAL_SCALER = 1.2f;
f32 AB_FINAL_SCALER2 = 0.5f;
f32 AB_FINAL_SCALER3 = 1.5f;
f32 gSPRITE_COUNT = 1.0f;
f32 AB_MIN_SCALE = 1.25f;
f32 AB_SCALE_THE_SCALER_DOT_COM = 0.75f;

/*
================
VeffectInitEngineCones

Empty in this release
================
*/
void VeffectInitEngineCones(sVeffect *pVeffect, f32 currentSpeed)
{
}

/*
================
VeffectTypeSprite_EngineCones

Draws the cones of light behind a bike's engines, longer and brighter the faster it goes
================
*/
void VeffectTypeSprite_EngineCones(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectEngineCones *pSpriteInfo = pVeffect->pMiscInfo;
    sCycle *pCycle = pVeffect->pParent;
    s32 numEngines = pSpriteInfo->numEngines;
    s32 numSprites = pSpriteInfo->numSprites;
    f32 currentSpeed;
    f32 cappedSpeed;
    f32 dist;

    currentSpeed = gAIVar.raceAIBikeDetails[pCycle->cycleNo].currentSpeed;

    if (pCycle->physics.controlMode == PHYSICS_CONTROL_ON) {
        currentSpeed = pCycle->physics.speed;
    }

    if (currentSpeed < AB_MinSpeed) {
        return;
    }

    if (!VeffectCheckDistanceVisibility(pCycle, &dist, VFX_DEBUG_MAXDIST_CONES_BURNERS)) {
        return;
    }

    if (dist > VFX_DEBUG_MAXDIST_CONES_STREAMERS) {
        numEngines -= 2;
    }

    if (dist > VFX_DEBUG_MAXDIST_CONES_BOOSTERS) {
        numEngines -= 2;
    }

    cappedSpeed = MIN(currentSpeed, 1.0f);

    currentSpeed *= AB_MIN_SCALE;

    {
        f32 cd;
        f32 sd;
        f32 lifePoint;
        u32 colour;
        f32 tempColour;
        f32 size;
        s32 sprite;
        s16 widthMod = 0;
        s16 heightMod = 0;
        sVec3 *pXYZs;
        s32 *pRGBAs;
        sMat33 matt;
        sVec3 offset;
        sCycle *pCycle;
        s32 engine;
        sVec3 trailDir;
        sVec3 tdir[6];
        f32 coneLengthOffset[6];
        s32 width;
        s32 height;

        XMatrixMode(X_VIEW);
        XPushMatrix();
        XLoadIdentity();

        XDisable(X_LIGHTING);
        XDepthMask(false);
        XDisable(X_CULL_FACE);
        XEnable(X_BLEND);

        lifePoint = pVeffect->totalTime / ABS(pVeffect->lifetime);

        pXYZs = pVeffect->pXYZs;
        pRGBAs = (s32 *) pVeffect->pRGBAs;

        pCycle = pVeffect->pParent;

        width = XTextureGetWidth(pVeffect->pXTX[0]);
        height = XTextureGetHeight(pVeffect->pXTX[0]);
        widthMod = width / height;
        heightMod = height / width;
        if (widthMod == 0) {
            widthMod = 1;
        }
        if (heightMod == 0) {
            heightMod = 1;
        }

        if (lifePoint < 0.0f) {
            lifePoint = 0.0f;
        }
        if (lifePoint > 1.0f) {
            lifePoint = 1.0f;
        }

        XBlendFunc(0, pSpriteInfo->blendFunc);

        XSetTexture(0, pVeffect->pXTX[0]);

        ParticleSystemBuildMat(&matt, &pSpriteInfo->norm);

        Mat33_Mul(&matt, &matt, &pVeffect->mat);

        for (engine = 0; engine < numEngines; engine++) {
            for (sprite = 0; sprite < numSprites; sprite++) {
                pVeffect->misc = pSpriteInfo->initialAngle;

                sd = gPSysClass.rotateTable[(u32) pVeffect->misc].x;
                cd = gPSysClass.rotateTable[(u32) pVeffect->misc].y;

                size = pSpriteInfo->sizeEnd[engine].x * AB_FINAL_SCALER2;
                size *= MAX(pSpriteInfo->scale[sprite], currentSpeed);

                if (pSpriteInfo->align == 0) {
                    sVec3 conePos;
                    sVec3 tempVec;
                    sVec3 vector[4];
                    sVeffect *pTrail;

                    pTrail = pCycle->veffectInfo.pEngineTrailRight[0];

                    Vec3_MulMat(&offset, &pSpriteInfo->offset[engine], &pVeffect->mat);

                    tempVec.z = 0.0f;

                    Vec3_Add(&conePos, &offset, &pVeffect->pos);

                    if (sprite == 0 && engine == 0) {
                        Vec3_Sub(&trailDir, &pTrail->pXYZs[2], &pTrail->pXYZs[0]);
                        Vec3_Normalise(&trailDir);
                    }

                    Vec3_Copy(&tdir[sprite], &trailDir);

                    coneLengthOffset[sprite] = (1.0f - pSpriteInfo->scale[sprite]) * cappedSpeed;

                    Vec3_Scale(&tdir[sprite], coneLengthOffset[sprite] * pSpriteInfo->sizeEnd[engine].y * AB_FINAL_SCALER3);
                    Vec3_Add(&conePos, &conePos, &tdir[sprite]);

                    {
                        f32 sd_hmod = size * sd * heightMod;
                        f32 cd_hmod = size * cd * heightMod;
                        f32 sd_wmod = size * sd * widthMod;
                        f32 cd_wmod = size * cd * widthMod;

                        tempVec.x = cd_wmod + sd_hmod;
                        tempVec.y = sd_wmod - cd_hmod;
                        Vec3_MulMat(&vector[0], &tempVec, &matt);

                        tempVec.x = sd_hmod - cd_wmod;
                        tempVec.y = -sd_wmod - cd_hmod;
                        Vec3_MulMat(&vector[1], &tempVec, &matt);

                        tempVec.x = cd_wmod - sd_hmod;
                        tempVec.y = sd_wmod + cd_hmod;
                        Vec3_MulMat(&vector[2], &tempVec, &matt);

                        tempVec.x = -sd_hmod - cd_wmod;
                        tempVec.y = cd_hmod - sd_wmod;
                        Vec3_MulMat(&vector[3], &tempVec, &matt);
                    }

                    Vec3_Add(&vector[0], &vector[0], &conePos);
                    Vec3_Add(&vector[1], &vector[1], &conePos);
                    Vec3_Add(&vector[2], &vector[2], &conePos);
                    Vec3_Add(&vector[3], &vector[3], &conePos);

                    Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
                    Vec3_MulMat43(&vector[1], &vector[1], pViewMat);
                    Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
                    Vec3_MulMat43(&vector[3], &vector[3], pViewMat);

                    pXYZs->x = vector[0].x;
                    pXYZs->y = vector[0].y;
                    pXYZs->z = vector[0].z;
                    pXYZs++;

                    pXYZs->x = vector[1].x;
                    pXYZs->y = vector[1].y;
                    pXYZs->z = vector[1].z;
                    pXYZs++;

                    pXYZs->x = vector[2].x;
                    pXYZs->y = vector[2].y;
                    pXYZs->z = vector[2].z;
                    pXYZs++;

                    pXYZs->x = vector[3].x;
                    pXYZs->y = vector[3].y;
                    pXYZs->z = vector[3].z;
                    pXYZs++;

                    if (engine == 0) {
                        tempColour = pSpriteInfo->RGBA1.w * cappedSpeed;

                        tempColour *= (1.0f - coneLengthOffset[sprite]) * AB_SCALE_THE_SCALER_DOT_COM;

                        colour = (u8) pSpriteInfo->RGBA1.x | ((u8) pSpriteInfo->RGBA1.y << 8) | ((u8) pSpriteInfo->RGBA1.z << 16)
                                | ((u8) tempColour << 24);
                    }
                }

                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
            }
        }

        XEnable(X_CLIPPING);

        XVertexPointer((f32 *) pVeffect->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pVeffect->pRGBAs, 4);
        XTexCoordPointer(0, (f32 *) pVeffect->pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pVeffect->pEdges, 1);

        XDrawArrays(X_TRIANGLE_STRIP, 0, 4 * numSprites * numEngines);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XDisable(X_CLIPPING);

        XEnable(X_CULL_FACE);
        XDepthMask(true);
        XMatrixMode(X_VIEW);
        XPopMatrix();
    }
}

/*
================
VeffectTypeSprite_EngineGlows

Draws the glows at a bike's engines, brighter the faster it goes
================
*/
void VeffectTypeSprite_EngineGlows(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectSprite *pSpriteInfo;
    f32 cd;
    f32 sd;
    f32 lifePoint;
    u32 colour;
    sVec4 tempColour;
    f32 size;
    s32 ct;
    s16 widthMod = 0;
    s16 heightMod = 0;
    sVec3 *pXYZs;
    s32 *pRGBAs;
    sVec3 *pTempXYZs;
    sVec2 *pTempUVs;
    s32 *pTempRGBAs;
    f32 currentSpeed;
    sCycle *pCycle;

    pXYZs = pVeffect->pXYZs;
    pRGBAs = (s32 *) pVeffect->pRGBAs;

    pTempXYZs = pVeffect->pXYZs;
    pTempUVs = pVeffect->pUVs;
    pTempRGBAs = (s32 *) pVeffect->pRGBAs;

    pCycle = pVeffect->pParent;

    if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].bikeFlags & BIKE_FLAG_START_SPLINE) {
        return;
    }

    if (!VeffectCheckDistanceVisibility(pCycle, NULL, 10000.0f)) {
        return;
    }

    if (gAIDEBUG_BreakPoint) {
        return;
    }

    currentSpeed = gAIVar.raceAIBikeDetails[pCycle->cycleNo].currentSpeed;

    if (pCycle->physics.controlMode == PHYSICS_CONTROL_ON) {
        currentSpeed = pCycle->physics.speed;
    }

    if (currentSpeed < AB_MinSpeed) {
        return;
    }

    pSpriteInfo = pVeffect->pMiscInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();
    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);
    XEnable(X_BLEND);

    lifePoint = pVeffect->totalTime / ABS(pVeffect->lifetime);
    if (lifePoint < 0.0f) {
        lifePoint = 0.0f;
    }
    if (lifePoint > 1.0f) {
        lifePoint = 1.0f;
    }

    for (ct = 0; ct < pVeffect->numTextures; ct++) {
        sVec3 offset;
        s32 width;
        s32 height;

        width = XTextureGetWidth(pVeffect->pXTX[ct]);
        height = XTextureGetHeight(pVeffect->pXTX[ct]);
        widthMod = width / height;
        heightMod = height / width;
        if (widthMod == 0) {
            widthMod = 1;
        }
        if (heightMod == 0) {
            heightMod = 1;
        }
        XBlendFunc(0, pSpriteInfo->blendFunc);

        XSetTexture(0, pVeffect->pXTX[ct]);

        tempColour.x = pSpriteInfo->RGBA1.x;
        tempColour.y = pSpriteInfo->RGBA1.y;
        tempColour.z = pSpriteInfo->RGBA1.z;
        tempColour.w = pSpriteInfo->RGBA1.w * currentSpeed;

        colour = (u8) tempColour.x | ((u8) tempColour.y << 8) | ((u8) tempColour.z << 16)
                | ((u8) tempColour.w << 24);

        pVeffect->misc = pSpriteInfo->initialAngle;

        sd = gPSysClass.rotateTable[(u32) pVeffect->misc].x;
        cd = gPSysClass.rotateTable[(u32) pVeffect->misc].y;

        size = pSpriteInfo->sizeStart.x * (1.0f - lifePoint) + pSpriteInfo->sizeEnd.x * lifePoint * pVeffect->scale;

        if (pSpriteInfo->align == 0) {
            sVec3 glowPos;
            sVec3 vector[4];
            sVec3 tempVec;
            sMat33 matt;

            ParticleSystemBuildMat(&matt, &pSpriteInfo->norm);

            Mat33_Mul(&matt, &matt, &pVeffect->mat);

            Vec3_MulMat(&offset, &pSpriteInfo->offset, &pVeffect->mat);

            tempVec.z = 0.0f;

            Vec3_Add(&glowPos, &offset, &pVeffect->pos);

            tempVec.x = size * cd * widthMod + -size * -sd * heightMod;
            tempVec.y = size * sd * widthMod + -size * cd * heightMod;
            Vec3_MulMat(&vector[0], &tempVec, &matt);

            tempVec.x = -size * cd * widthMod + -size * -sd * heightMod;
            tempVec.y = -size * sd * widthMod + -size * cd * heightMod;
            Vec3_MulMat(&vector[1], &tempVec, &matt);

            tempVec.x = size * cd * widthMod + size * -sd * heightMod;
            tempVec.y = size * sd * widthMod + size * cd * heightMod;
            Vec3_MulMat(&vector[2], &tempVec, &matt);

            tempVec.x = -size * cd * widthMod + size * -sd * heightMod;
            tempVec.y = -size * sd * widthMod + size * cd * heightMod;
            Vec3_MulMat(&vector[3], &tempVec, &matt);

            Vec3_Add(&vector[0], &vector[0], &glowPos);
            Vec3_Add(&vector[1], &vector[1], &glowPos);
            Vec3_Add(&vector[2], &vector[2], &glowPos);
            Vec3_Add(&vector[3], &vector[3], &glowPos);

            Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
            Vec3_MulMat43(&vector[1], &vector[1], pViewMat);
            Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
            Vec3_MulMat43(&vector[3], &vector[3], pViewMat);

            pXYZs->x = vector[0].x;
            pXYZs->y = vector[0].y;
            pXYZs->z = vector[0].z;
            pXYZs++;

            pXYZs->x = vector[1].x;
            pXYZs->y = vector[1].y;
            pXYZs->z = vector[1].z;
            pXYZs++;

            pXYZs->x = vector[2].x;
            pXYZs->y = vector[2].y;
            pXYZs->z = vector[2].z;
            pXYZs++;

            pXYZs->x = vector[3].x;
            pXYZs->y = vector[3].y;
            pXYZs->z = vector[3].z;
            pXYZs++;
        }

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        XEnable(X_CLIPPING);

        XVertexPointer((f32 *) pTempXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pTempRGBAs, 4);
        XTexCoordPointer(0, (f32 *) pTempUVs, sizeof(sVec2));
        XEdgeFlagPointer(pVeffect->pEdges, 1);

        XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XDisable(X_CLIPPING);

        pTempXYZs += 4;
        pTempRGBAs += 4;
        pTempUVs += 4;
    }

    XEnable(X_CULL_FACE);
    XDepthMask(true);
    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectTypeSprite

Draws the sprites of an effect, one for each texture. They turn, and change size and colour over the lifetime; align 0 puts them into a plane of the
effect, otherwise they face the camera
================
*/
void VeffectTypeSprite(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectSprite *pSpriteInfo;
    f32 cd;
    f32 sd;
    sVec3 vector;
    u32 colour;
    f32 lifePoint;
    sVec4 tempColour;
    f32 sizeX;
    f32 sizeY;
    s32 ct;
    s16 widthMod;
    s16 heightMod;
    sVec3 *pXYZs;
    s32 *pRGBAs;
    sVec3 *pTempXYZs;
    u8 *pTempEdges;
    sVec2 *pTempUVs;
    s32 *pTempRGBAs;
    s32 *pMisc;

    widthMod = 0;
    heightMod = 0;

    pXYZs = pVeffect->pXYZs;
    pRGBAs = (s32 *) pVeffect->pRGBAs;

    pTempXYZs = pVeffect->pXYZs;
    pTempEdges = (u8 *) pVeffect->pEdges;
    pTempUVs = pVeffect->pUVs;
    pTempRGBAs = (s32 *) pVeffect->pRGBAs;
    pMisc = pVeffect->pRunTime;

    pSpriteInfo = pVeffect->pMiscInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();
    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);
    XEnable(X_BLEND);

    // the fog is off here in any case
    if (gWorldRender.bFog == true) {
        XEnable(X_FOG);
    }
    XDisable(X_FOG);

    XSetTexture(0, NULL);

    for (ct = 0; ct < pVeffect->numTextures; ct++) {
        sVec3 offset;
        s32 width;
        s32 height;

        width = XTextureGetWidth(pVeffect->pXTX[ct]);
        height = XTextureGetHeight(pVeffect->pXTX[ct]);
        widthMod = width / height;
        heightMod = height / width;
        if (widthMod == 0) {
            widthMod = 1;
        }
        if (heightMod == 0) {
            heightMod = 1;
        }
        XBlendFunc(0, pSpriteInfo->blendFunc);

        XSetTexture(0, pVeffect->pXTX[ct]);

        lifePoint = pVeffect->totalTime / ABS(pVeffect->lifetime);
        if (lifePoint < 0.0f) {
            lifePoint = 0.0f;
        }
        if (lifePoint > 1.0f) {
            lifePoint = 1.0f;
        }

        if (pSpriteInfo->rgbaEndPoint < 0.0f) {
            lifePoint = pVeffect->totalTime / ABS(pSpriteInfo->rgbaEndPoint);

            if (lifePoint < 0.0f) {
                lifePoint = 0.0f;
            }

            if (lifePoint > 1.0f) {
                f32 randScale;

                randScale = RandomGetNDRange2(0, 100);
                randScale *= 0.01f;

                pVeffect->totalTime -= ABS(pSpriteInfo->rgbaEndPoint) * randScale;
                lifePoint = 1.0f;
            }

            tempColour.x = pSpriteInfo->RGBA1.x * (1.0f - lifePoint) + pSpriteInfo->RGBA2.x * lifePoint;
            tempColour.y = pSpriteInfo->RGBA1.y * (1.0f - lifePoint) + pSpriteInfo->RGBA2.y * lifePoint;
            tempColour.z = pSpriteInfo->RGBA1.z * (1.0f - lifePoint) + pSpriteInfo->RGBA2.z * lifePoint;
            tempColour.w = pSpriteInfo->RGBA1.w * (1.0f - lifePoint) + pSpriteInfo->RGBA2.w * lifePoint;
        } else {
            lifePoint = pVeffect->totalTime / ABS(pVeffect->lifetime);

            if (lifePoint < 0.0f) {
                lifePoint = 0.0f;
            }
            if (lifePoint > 1.0f) {
                lifePoint = 1.0f;
            }

            tempColour.x = pSpriteInfo->RGBA1.x * (1.0f - lifePoint) + pSpriteInfo->RGBA2.x * lifePoint;
            tempColour.y = pSpriteInfo->RGBA1.y * (1.0f - lifePoint) + pSpriteInfo->RGBA2.y * lifePoint;
            tempColour.z = pSpriteInfo->RGBA1.z * (1.0f - lifePoint) + pSpriteInfo->RGBA2.z * lifePoint;
            tempColour.w = pSpriteInfo->RGBA1.w * (1.0f - lifePoint) + pSpriteInfo->RGBA2.w * lifePoint;
        }

        if (pSpriteInfo->blendFunc == X_BLEND_ADDITIVE) {
            f32 alpha = tempColour.w / 255.0f;

            colour = (u8) (tempColour.x * alpha) | ((u8) (tempColour.y * alpha) << 8)
                    | ((u8) (tempColour.z * alpha) << 16) | ((u8) tempColour.w << 24);
        } else {
            colour = (u8) tempColour.x | ((u8) tempColour.y << 8)
                    | ((u8) tempColour.z << 16) | ((u8) tempColour.w << 24);
        }

        if (pSpriteInfo->rotate == 0.0f) {
            if (pSpriteInfo->initialAngle < 0) {
                *pMisc = VeffectRandom(0.0f, -pSpriteInfo->initialAngle);
            } else {
                *pMisc = pSpriteInfo->initialAngle;
            }
        } else {
            *pMisc += (int) pSpriteInfo->rotate;
            if (*pMisc < 0) {
                *pMisc = 1024.0f - abs(*pMisc);
            }
            if (*pMisc > 1023.0f) {
                *pMisc -= 1023;
            }
        }

        sd = gPSysClass.rotateTable[*pMisc].x;
        cd = gPSysClass.rotateTable[*pMisc].y;

        if (lifePoint < 0.0f) {
            sizeX = pSpriteInfo->sizeEnd.x;    // BUG: sizeY isn't set here. It does no harm, because lifePoint isn't below 0
        } else if (lifePoint >= pSpriteInfo->sizeEndPoint) {
            sizeX = pSpriteInfo->sizeEnd.x;
            sizeY = pSpriteInfo->sizeEnd.y;
        } else {
            sizeX = pSpriteInfo->sizeStart.x * (pSpriteInfo->sizeEndPoint - lifePoint)
                    + pSpriteInfo->sizeEnd.x * lifePoint;
            sizeY = pSpriteInfo->sizeStart.y * (pSpriteInfo->sizeEndPoint - lifePoint)
                    + pSpriteInfo->sizeEnd.y * lifePoint;
        }

        if (pVeffect->scale != 1.0f) {
            sizeX *= pVeffect->scale;
            sizeY *= pVeffect->scale;
        }

        if (pSpriteInfo->align == 0) {
            sVec3 vect[4];
            sVec3 tempVec;
            sMat33 matt;

            ParticleSystemBuildMat(&matt, &pSpriteInfo->norm);

            Mat33_Mul(&matt, &matt, &pVeffect->mat);

            Vec3_MulMat(&offset, &pSpriteInfo->offset, &pVeffect->mat);

            tempVec.z = 0.0f;
            tempVec.y = 0.0f;

            tempVec.x = sizeX * cd * widthMod + -sizeY * -sd * heightMod;
            tempVec.y = sizeX * sd * widthMod + -sizeY * cd * heightMod;
            Vec3_MulMat(&vect[0], &tempVec, &matt);

            tempVec.x = -sizeX * cd * widthMod + -sizeY * -sd * heightMod;
            tempVec.y = -sizeX * sd * widthMod + -sizeY * cd * heightMod;
            Vec3_MulMat(&vect[1], &tempVec, &matt);

            Vec3_Add(&vect[0], &vect[0], &pVeffect->pos);
            Vec3_Add(&vect[1], &vect[1], &pVeffect->pos);

            Vec3_Add(&vect[0], &vect[0], &offset);
            Vec3_Add(&vect[1], &vect[1], &offset);

            Vec3_MulMat43(&vect[0], &vect[0], pViewMat);
            Vec3_MulMat43(&vect[1], &vect[1], pViewMat);

            tempVec.x = sizeX * cd * widthMod + sizeY * -sd * heightMod;
            tempVec.y = sizeX * sd * widthMod + sizeY * cd * heightMod;
            Vec3_MulMat(&vect[2], &tempVec, &matt);

            tempVec.x = -sizeX * cd * widthMod + sizeY * -sd * heightMod;
            tempVec.y = -sizeX * sd * widthMod + sizeY * cd * heightMod;
            Vec3_MulMat(&vect[3], &tempVec, &matt);

            Vec3_Add(&vect[2], &vect[2], &pVeffect->pos);
            Vec3_Add(&vect[3], &vect[3], &pVeffect->pos);

            Vec3_Add(&vect[2], &vect[2], &offset);
            Vec3_Add(&vect[3], &vect[3], &offset);

            Vec3_MulMat43(&vect[2], &vect[2], pViewMat);
            Vec3_MulMat43(&vect[3], &vect[3], pViewMat);

            pXYZs->x = vect[0].x;
            pXYZs->y = vect[0].y;
            pXYZs->z = vect[0].z;
            pXYZs++;

            pXYZs->x = vect[1].x;
            pXYZs->y = vect[1].y;
            pXYZs->z = vect[1].z;
            pXYZs++;

            pXYZs->x = vect[2].x;
            pXYZs->y = vect[2].y;
            pXYZs->z = vect[2].z;
            pXYZs++;

            pXYZs->x = vect[3].x;
            pXYZs->y = vect[3].y;
            pXYZs->z = vect[3].z;
            pXYZs++;
        } else {
            Vec3_MulMat(&offset, &pSpriteInfo->offset, &pVeffect->mat);
            Vec3_Add(&vector, &pVeffect->pos, &offset);
            Vec3_MulMat43(&vector, &vector, pViewMat);

            pXYZs->x = vector.x + sizeX * cd * widthMod + -sizeY * -sd * heightMod;
            pXYZs->y = vector.y + sizeX * sd * widthMod + -sizeY * cd * heightMod;
            pXYZs->z = vector.z;
            pXYZs++;
            pXYZs->x = vector.x + -sizeX * cd * widthMod + -sizeY * -sd * heightMod;
            pXYZs->y = vector.y + -sizeX * sd * widthMod + -sizeY * cd * heightMod;
            pXYZs->z = vector.z;
            pXYZs++;
            pXYZs->x = vector.x + sizeX * cd * widthMod + sizeY * -sd * heightMod;
            pXYZs->y = vector.y + sizeX * sd * widthMod + sizeY * cd * heightMod;
            pXYZs->z = vector.z;
            pXYZs++;
            pXYZs->x = vector.x + -sizeX * cd * widthMod + sizeY * -sd * heightMod;
            pXYZs->y = vector.y + -sizeX * sd * widthMod + sizeY * cd * heightMod;
            pXYZs->z = vector.z;
            pXYZs++;
        }

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        XEnable(X_CLIPPING);

        XVertexPointer((f32 *) pTempXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pTempRGBAs, 4);
        XTexCoordPointer(0, (f32 *) pTempUVs, sizeof(sVec2));
        XEdgeFlagPointer((s8 *) pTempEdges, 1);

        XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XDisable(X_CLIPPING);

        pTempXYZs += 4;
        pTempRGBAs += 4;
        pTempUVs += 4;
        pTempEdges += 4;
        pMisc++;

        pSpriteInfo = (sVeffectSprite *) (pVeffect->pMiscInfo + (ct + 1) * sizeof(sVeffectSprite));
    }

    if (gWorldRender.bFog == true) {
        XEnable(X_FOG);
    }

    XEnable(X_CULL_FACE);
    XDepthMask(true);
    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectTypeVPT

Draws sprites that face the camera and may blink
================
*/
void VeffectTypeVPT(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectVPT *pVPTInfo;
    sVeffectVPTRun *pVPTRun;
    sVec3 vector;
    u32 colour;
    s32 ct;
    sVec3 *pXYZs;
    s32 *pRGBAs;
    sVec3 *pTempXYZs;
    u8 *pTempEdges;
    sVec2 *pTempUVs;
    s32 *pTempRGBAs;

    pXYZs = pVeffect->pXYZs;
    pRGBAs = (s32 *) pVeffect->pRGBAs;

    pTempXYZs = pVeffect->pXYZs;
    pTempEdges = (u8 *) pVeffect->pEdges;
    pTempUVs = pVeffect->pUVs;
    pTempRGBAs = (s32 *) pVeffect->pRGBAs;

    pVPTRun = pVeffect->pRunTime;

    pVPTInfo = pVeffect->pMiscInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();
    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);
    XEnable(X_BLEND);
    XSetTexture(0, NULL);

    for (ct = 0; ct < pVeffect->numTextures; ct++) {
        sVec3 offset;

        XBlendFunc(0, pVPTInfo->blendFunc);

        XSetTexture(0, pVeffect->pXTX[ct]);

        // a type other than 0 makes it blink: it is the time in milliseconds between going on and off
        if (pVPTInfo->type) {
            if (gGameVar.gameTimeMS > pVPTRun->time) {
                pVPTRun->time = gGameVar.gameTimeMS + pVPTInfo->type;

                if (pVPTRun->mode) {
                    pVPTRun->mode = 0;
                } else {
                    pVPTRun->mode = 1;
                }
            }

            if (pVPTRun->mode) {
                if (pVPTInfo->blendFunc == X_BLEND_ADDITIVE) {
                    f32 alpha = pVPTInfo->RGBA.w / 255.0f;

                    colour = (u8) (pVPTInfo->RGBA.x * alpha) | ((u8) (pVPTInfo->RGBA.y * alpha) << 8) | ((u8) (pVPTInfo->RGBA.z * alpha) << 16)
                            | ((u8) alpha << 24);
                } else {
                    colour = (u8) pVPTInfo->RGBA.x | ((u8) pVPTInfo->RGBA.y << 8) | ((u8) pVPTInfo->RGBA.z << 16)
                            | ((u8) pVPTInfo->RGBA.w << 24);
                }
            } else {
                colour = 0;
            }
        } else {
            if (pVPTInfo->blendFunc == X_BLEND_ADDITIVE) {
                f32 alpha = pVPTInfo->RGBA.w / 255.0f;

                colour = (u8) (pVPTInfo->RGBA.x * alpha) | ((u8) (pVPTInfo->RGBA.y * alpha) << 8) | ((u8) (pVPTInfo->RGBA.z * alpha) << 16)
                        | ((u8) alpha << 24);
            } else {
                colour = (u8) pVPTInfo->RGBA.x | ((u8) pVPTInfo->RGBA.y << 8) | ((u8) pVPTInfo->RGBA.z << 16)
                        | ((u8) pVPTInfo->RGBA.w << 24);
            }
        }

        Vec3_MulMat(&offset, &pVPTInfo->offset, &pVeffect->mat);
        Vec3_Add(&vector, &pVeffect->pos, &offset);
        Vec3_MulMat43(&vector, &vector, pViewMat);

        pXYZs->x = vector.x + pVPTInfo->size.x;
        pXYZs->y = vector.y - pVPTInfo->size.y;
        pXYZs->z = vector.z;
        pXYZs++;
        pXYZs->x = vector.x - pVPTInfo->size.x;
        pXYZs->y = vector.y - pVPTInfo->size.y;
        pXYZs->z = vector.z;
        pXYZs++;
        pXYZs->x = vector.x + pVPTInfo->size.x;
        pXYZs->y = vector.y + pVPTInfo->size.y;
        pXYZs->z = vector.z;
        pXYZs++;
        pXYZs->x = vector.x - pVPTInfo->size.x;
        pXYZs->y = vector.y + pVPTInfo->size.y;
        pXYZs->z = vector.z;
        pXYZs++;

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        XEnable(X_CLIPPING);

        XVertexPointer((f32 *) pTempXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pTempRGBAs, 4);
        XTexCoordPointer(0, (f32 *) pTempUVs, sizeof(sVec2));
        XEdgeFlagPointer((s8 *) pTempEdges, 1);

        XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XDisable(X_CLIPPING);

        pTempXYZs += 4;
        pTempRGBAs += 4;
        pTempUVs += 4;
        pTempEdges += 4;
        pVPTRun++;

        pVPTInfo = (sVeffectVPT *) (pVeffect->pMiscInfo + (ct + 1) * sizeof(sVeffectVPT));
    }

    XEnable(X_CULL_FACE);
    XDepthMask(true);
    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectTypeSpriteChain

Draws a ribbon. With type 0 it leads from pos to posTarget, otherwise through the points that VeffectTypeSpriteChainUpdate records
================
*/
void VeffectTypeSpriteChain(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectSpriteChain *pSpriteInfo;
    f32 cd;
    f32 sd;
    sVec3 originOffset;
    sVec3 vector;
    u32 colour;
    f32 lifePoint;
    sVec4 tempColour;
    s32 ct;
    sVec3 curPos;
    sVec3 curPosStep;
    f32 spriteLen;
    sVeffectSpriteChainRun *pSpriteRun;
    sVec3 *pXYZs;
    s32 *pRGBAs;

    pXYZs = pVeffect->pXYZs;
    pRGBAs = (s32 *) pVeffect->pRGBAs;
    pSpriteRun = pVeffect->pMiscPtr;

    pSpriteInfo = pVeffect->pMiscInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();
    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);

    XBlendFunc(0, pSpriteInfo->blendFunc);
    XEnable(X_BLEND);

    XSetTexture(0, pVeffect->pXTX[0]);

    if (pSpriteInfo->lifetime <= 0.0f) {
        if (pSpriteInfo->blendFunc == X_BLEND_ADDITIVE) {
            f32 alpha = pSpriteInfo->RGBA1.w / 255.0f;

            colour = (u8) (pSpriteInfo->RGBA1.x * alpha)
                    | ((u8) (pSpriteInfo->RGBA1.y * alpha) << 8)
                    | ((u8) (pSpriteInfo->RGBA1.z * alpha) << 16)
                    | ((u8) pSpriteInfo->RGBA1.w << 24);
        } else {
            colour = (u8) pSpriteInfo->RGBA1.x | ((u8) pSpriteInfo->RGBA1.y << 8)
                    | ((u8) pSpriteInfo->RGBA1.z << 16) | ((u8) pSpriteInfo->RGBA1.w << 24);
        }
    }

    if (pVeffect->colourScale) {
        colour &= pVeffect->colourScale;
    }
    if (pVeffect->colourOverride) {
        colour = pVeffect->colourOverride;
    }

    sd = gPSysClass.rotateTable[0].x;
    cd = gPSysClass.rotateTable[0].y;

    originOffset.x = cd - sd;
    originOffset.y = sd + cd;

    if (pSpriteInfo->type == 0) {
        f32 stepScal;
        sVec3 normalised;

        pVeffect->misc2 = pSpriteInfo->num;

        stepScal = 1.0f / pSpriteInfo->num;
        Vec3_Sub(&curPosStep, &pVeffect->posTarget, &pVeffect->pos);
        Vec3_Scale(&curPosStep, stepScal);
        spriteLen = Vec3_Len(&curPosStep);

        Vec3_NormCopy(&normalised, &curPosStep);
        ParticleSystemBuildMat(&pVeffect->mat, &normalised);
    }

    for (ct = 0; ct < pVeffect->misc2; ct++) {
        if (pSpriteInfo->lifetime > 0.0f) {
            lifePoint = (pVeffect->currentTime - pSpriteRun->timeWhenStarted) / pSpriteRun->lifetime;
            if (lifePoint < 0.0f) {
                lifePoint = 0.0f;
            }
            if (lifePoint > 1.0f) {
                lifePoint = 1.0f;
            }
            tempColour.x = pSpriteInfo->RGBA1.x * (1.0f - lifePoint) + pSpriteInfo->RGBA2.x * lifePoint;
            tempColour.y = pSpriteInfo->RGBA1.y * (1.0f - lifePoint) + pSpriteInfo->RGBA2.y * lifePoint;
            tempColour.z = pSpriteInfo->RGBA1.z * (1.0f - lifePoint) + pSpriteInfo->RGBA2.z * lifePoint;
            tempColour.w = pSpriteInfo->RGBA1.w * (1.0f - lifePoint) + pSpriteInfo->RGBA2.w * lifePoint;

            if (pSpriteInfo->blendFunc == X_BLEND_ADDITIVE) {
                f32 alpha = tempColour.w / 255.0f;

                colour = (u8) (tempColour.x * alpha) | ((u8) (tempColour.y * alpha) << 8)
                        | ((u8) (tempColour.z * alpha) << 16) | ((u8) tempColour.w << 24);
            } else {
                colour = (u8) tempColour.x | ((u8) tempColour.y << 8)
                        | ((u8) tempColour.z << 16) | ((u8) tempColour.w << 24);
            }
        }

        if (pVeffect->colourScale) {
            colour &= pVeffect->colourScale;
        }
        if (pVeffect->colourOverride) {
            colour = pVeffect->colourOverride;
        }

        if (pSpriteInfo->align == 0) {
            sVec3 vector[4];
            sVec3 tempVec;
            sMat33 matt;
            sMat33 mattLocal;

            Vec3_MulMat(&tempVec, &pSpriteInfo->norm, &pVeffect->mat);

            ParticleSystemBuildMat(&mattLocal, &pSpriteInfo->norm);

            Mat33_Mul(&matt, &mattLocal, &pVeffect->mat);

            if (ct == 0) {
                tempVec.z = 0.0f;
                tempVec.x = -originOffset.y * pSpriteInfo->width;
                tempVec.y = 0.0f;
                Vec3_MulMat(&vector[2], &tempVec, &matt);

                tempVec.x = originOffset.x * pSpriteInfo->width;
                tempVec.y = 0.0f;
                Vec3_MulMat(&vector[3], &tempVec, &matt);

                Vec3_Copy(&curPos, &pVeffect->pos);

                Vec3_Add(&vector[2], &vector[2], &curPos);
                Vec3_Add(&vector[3], &vector[3], &curPos);

                Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
                Vec3_MulMat43(&vector[3], &vector[3], pViewMat);
            } else {
                if (pSpriteInfo->type == 0) {
                    if (ct == pSpriteInfo->num - 1) {
                        Vec3_Copy(&curPos, &pVeffect->posTarget);
                    } else {
                        Vec3_Add(&curPos, &curPos, &curPosStep);
                    }
                } else {
                    Vec3_Copy(&curPos, &pSpriteRun->position);
                }
            }

            if (pSpriteInfo->type == 0) {
                tempVec.z = 0.0f;
                tempVec.y = 0.0f;
                tempVec.x = -originOffset.x * pSpriteInfo->width;

                if (ct == pSpriteInfo->num - 1) {
                    tempVec.y = 0.0f;
                } else {
                    tempVec.y = originOffset.y * spriteLen;
                    Vec3_Add(&tempVec, &tempVec, &pSpriteRun->wobble);
                }
                Vec3_MulMat(&vector[0], &tempVec, &matt);

                tempVec.x = originOffset.y * pSpriteInfo->width;
                if (ct == pSpriteInfo->num - 1) {
                    tempVec.y = 0.0f;
                } else {
                    tempVec.y = originOffset.x * spriteLen;
                    Vec3_Add(&tempVec, &tempVec, &pSpriteRun->wobble);
                }
                Vec3_MulMat(&vector[1], &tempVec, &matt);
            } else {
                tempVec.z = 0.0f;
                tempVec.y = 0.0f;
                tempVec.x = -originOffset.x * pSpriteInfo->width;
                Vec3_MulMat(&vector[0], &tempVec, &matt);

                tempVec.x = originOffset.y * pSpriteInfo->width;
                Vec3_MulMat(&vector[1], &tempVec, &matt);

                if (ct == 0) {
                    Vec3_Copy(&curPos, &pSpriteRun->position);
                }
            }

            Vec3_Add(&vector[0], &vector[0], &curPos);
            Vec3_Add(&vector[1], &vector[1], &curPos);

            Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
            Vec3_MulMat43(&vector[1], &vector[1], pViewMat);

            if (ct == 0) {
                pXYZs->x = vector[0].x;
                pXYZs->y = vector[0].y;
                pXYZs->z = vector[0].z;
                pXYZs++;

                pXYZs->x = vector[1].x;
                pXYZs->y = vector[1].y;
                pXYZs->z = vector[1].z;
                pXYZs++;

                pXYZs->x = vector[2].x;
                pXYZs->y = vector[2].y;
                pXYZs->z = vector[2].z;
                pXYZs++;

                pXYZs->x = vector[3].x;
                pXYZs->y = vector[3].y;
                pXYZs->z = vector[3].z;
                pXYZs++;

                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
            } else {
                sVec3 *pTempXYZ = pXYZs - 4;
                u32 *pRGBAPrev = (u32 *) (pRGBAs - 4);

                pXYZs->x = vector[0].x;
                pXYZs->y = vector[0].y;
                pXYZs->z = vector[0].z;
                pXYZs++;

                pXYZs->x = vector[1].x;
                pXYZs->y = vector[1].y;
                pXYZs->z = vector[1].z;
                pXYZs++;

                pXYZs->x = pTempXYZ->x;
                pXYZs->y = pTempXYZ->y;
                pXYZs->z = pTempXYZ->z;
                pXYZs++;
                pTempXYZ++;

                pXYZs->x = pTempXYZ->x;
                pXYZs->y = pTempXYZ->y;
                pXYZs->z = pTempXYZ->z;
                pXYZs++;

                *pRGBAs++ = colour;
                *pRGBAs++ = colour;

                *pRGBAs++ = *pRGBAPrev;
                pRGBAPrev++;
                *pRGBAs++ = *pRGBAPrev;
            }
        } else {
            Vec3_MulMat43(&vector, &pVeffect->pos, pViewMat);

            pXYZs->x = vector.x - originOffset.x;
            pXYZs->y = vector.y + originOffset.y;
            pXYZs->z = vector.z;
            pXYZs++;

            pXYZs->x = vector.x - originOffset.y;
            pXYZs->y = vector.y - originOffset.x;
            pXYZs->z = vector.z;
            pXYZs++;

            pXYZs->x = vector.x + originOffset.y;
            pXYZs->y = vector.y + originOffset.x;
            pXYZs->z = vector.z;
            pXYZs++;

            pXYZs->x = vector.x + originOffset.x;
            pXYZs->y = vector.y - originOffset.y;
            pXYZs->z = vector.z;
            pXYZs++;

            *pRGBAs++ = colour;
            *pRGBAs++ = colour;
            *pRGBAs++ = colour;
            *pRGBAs++ = colour;
        }

        pSpriteRun++;
    }

    pVeffect->misc = 0.0f;

    XEnable(X_CLIPPING);

    XVertexPointer((f32 *) pVeffect->pXYZs, sizeof(sVec3));
    XColorPointer((u8 *) pVeffect->pRGBAs, 4);
    XTexCoordPointer(0, (f32 *) pVeffect->pUVs, sizeof(sVec2));
    XEdgeFlagPointer(pVeffect->pEdges, 1);

    XDrawArrays(X_TRIANGLE_STRIP, 0, (int) (pVeffect->misc2 * 4.0f));

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    XEdgeFlagPointer(NULL, 0);

    XDisable(X_CLIPPING);
    XEnable(X_CULL_FACE);
    XDepthMask(true);

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectTypeSpriteChainUpdate

Makes the ribbon wobble and gives it one more point at a time. When all points are in use the oldest one goes. With stopMode 2 it ends itself after a
while
================
*/
void VeffectTypeSpriteChainUpdate(sVeffect *pVeffect, f32 timeDelta)
{
    sVeffectSpriteChain *pSpriteInfo;
    s32 ct;
    sVeffectSpriteChainRun *pSpriteRun;

    pSpriteRun = pVeffect->pMiscPtr;
    pSpriteInfo = pVeffect->pMiscInfo;

    if (pSpriteInfo->randomFacRat != 0.0f) {
        if (pVeffect->totalTime > pVeffect->miscTime) {
            pVeffect->miscTime = pVeffect->totalTime + pSpriteInfo->randomFacRat;

            for (ct = 0; ct < pSpriteInfo->num; ct++) {
                pSpriteRun->wobble.x = VeffectRandom(-pSpriteInfo->randomFac.x, pSpriteInfo->randomFac.x);
                pSpriteRun->wobble.y = VeffectRandom(-pSpriteInfo->randomFac.y, pSpriteInfo->randomFac.y);
                pSpriteRun->wobble.z = VeffectRandom(-pSpriteInfo->randomFac.z, pSpriteInfo->randomFac.z);

                pSpriteRun++;
            }
        }
    }

    if (pVeffect->spriteTime != 0.0f) {
        if (pVeffect->stopMode == 2) {
            if (pVeffect->totalTime > pVeffect->spriteTime) {
                pVeffect->spriteTime = pVeffect->totalTime + pSpriteInfo->segmentAddLifetime * pVeffect->misc2;
                pVeffect->stopMode = 3;
            }
        }
        if (pVeffect->stopMode == 3) {
            if (pVeffect->totalTime > pVeffect->spriteTime) {
                pVeffect->stopMode = 0;
                VeffectRemove(pVeffect);
                return;
            }
        }

        if (pVeffect->totalTime > pVeffect->spriteTime) {
            pSpriteRun = pVeffect->pMiscPtr;
            pVeffect->spriteTime = pVeffect->totalTime + pSpriteInfo->segmentAddLifetime;

            pVeffect->misc2++;

            if (pVeffect->misc2 > pSpriteInfo->num) {
                s32 offset;
                memHandle *pBlockStart;
                memHandle *pBlockDest;

                pBlockStart = (memHandle *) (pSpriteRun + 1);
                pBlockDest = (memHandle *) pSpriteRun;

                pVeffect->misc2 = pSpriteInfo->num;

                Vec3_Copy(&pVeffect->pos, &pSpriteRun->position);

                offset = (int) ((pVeffect->misc2 - 1.0f) * 36.0f);    // 36 is the size of a sVeffectSpriteChainRun
                pSpriteRun = (sVeffectSpriteChainRun *) ((int) pVeffect->pMiscPtr + offset);

                pSpriteRun->timeWhenStarted = pVeffect->currentTime;
                pSpriteRun->lifetime = pSpriteInfo->lifetime;

                MemBlockMove32(pBlockDest, pBlockStart, (pSpriteInfo->num - 1) * sizeof(sVeffectSpriteChainRun));
            } else {
                s32 offset;
                sVeffectSpriteChainRun *pSpriteRunPrev;

                offset = (int) ((pVeffect->misc2 - 2.0f) * 36.0f);
                pSpriteRunPrev = (sVeffectSpriteChainRun *) ((int) pVeffect->pMiscPtr + offset);
                pSpriteRun = &pSpriteRunPrev[1];

                Vec3_Copy(&pSpriteRun->position, &pSpriteRunPrev->position);

                pSpriteRun->timeWhenStarted = pVeffect->currentTime;
                pSpriteRun->lifetime = pSpriteInfo->lifetime;
            }
        }
    }
}

/*
================
VeffectSpriteUVScroll

Scrolls the texture coordinates of a sprite: of all four corners for the first one, of the first two for one that continues a ribbon
================
*/
void VeffectSpriteUVScroll(sVec2 *pUVs, sVec2 *pScroll, s32 polyNum)
{
    sVec2 *pTempUVs = pUVs;

    if (polyNum == 0) {
        if (pScroll->y != 0.0f) {
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
        }
        if (pScroll->x != 0.0f) {
            pTempUVs = pUVs;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
        }
        return;
    }

    if (pScroll->y != 0.0f) {
        pTempUVs->y += pScroll->y;
        if (pTempUVs->y < 0.0f) {
            pTempUVs->y = 1.0f;
        }
        if (pTempUVs->y > 1.0f) {
            pTempUVs->y = 0.0f;
        }
        pTempUVs++;
        pTempUVs->y += pScroll->y;
        if (pTempUVs->y < 0.0f) {
            pTempUVs->y = 1.0f;
        }
        if (pTempUVs->y > 1.0f) {
            pTempUVs->y = 0.0f;
        }
        pTempUVs++;
    }
    if (pScroll->x != 0.0f) {
        pTempUVs = pUVs;
        pTempUVs->x += pScroll->x;
        if (pTempUVs->x < 0.0f) {
            pTempUVs->x = 1.0f;
        }
        if (pTempUVs->x > 1.0f) {
            pTempUVs->x = 0.0f;
        }
        pTempUVs++;
        pTempUVs->x += pScroll->x;
        if (pTempUVs->x < 0.0f) {
            pTempUVs->x = 1.0f;
        }
        if (pTempUVs->x > 1.0f) {
            pTempUVs->x = 0.0f;
        }
        pTempUVs++;
    }
}

/*
================
VeffectTypeSpriteMulti

Draws several sprites at one place, each turned further by rotateOffset and pulled out of shape by VeffectTypeSpriteMultiUpdate
================
*/
void VeffectTypeSpriteMulti(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectSpriteMulti *pSpriteInfo;
    f32 cd;
    f32 sd;
    sVec3 originOffset;
    sVec3 vector;
    u32 colour;
    f32 lifePoint;
    sVec4 tempColour;
    s32 ct;
    f32 sizeX;
    f32 sizeY;
    sVec3 *pDistort;
    sVec3 *pXYZs;
    s32 *pRGBAs;

    pDistort = pVeffect->pMiscPtr;

    pXYZs = pVeffect->pXYZs;
    pRGBAs = (s32 *) pVeffect->pRGBAs;

    if (pVeffect->misc != 0.0f) {
        // nothing under this test in the release
    }

    pSpriteInfo = pVeffect->pMiscInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();

    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);

    XBlendFunc(0, pSpriteInfo->sprite.blendFunc);
    XEnable(X_BLEND);

    XSetTexture(0, pVeffect->pXTX[0]);

    lifePoint = pVeffect->totalTime / ABS(pVeffect->lifetime);
    if (lifePoint < 0.0f) {
        lifePoint = 0.0f;
    }
    if (lifePoint > 1.0f) {
        lifePoint = 1.0f;
    }
    tempColour.x = pSpriteInfo->sprite.RGBA1.x * (1.0f - lifePoint) + pSpriteInfo->sprite.RGBA2.x * lifePoint;
    tempColour.y = pSpriteInfo->sprite.RGBA1.y * (1.0f - lifePoint) + pSpriteInfo->sprite.RGBA2.y * lifePoint;
    tempColour.z = pSpriteInfo->sprite.RGBA1.z * (1.0f - lifePoint) + pSpriteInfo->sprite.RGBA2.z * lifePoint;
    tempColour.w = pSpriteInfo->sprite.RGBA1.w * (1.0f - lifePoint) + pSpriteInfo->sprite.RGBA2.w * lifePoint;

    if (pSpriteInfo->sprite.blendFunc == X_BLEND_ADDITIVE) {
        f32 alpha;

        alpha = tempColour.w / 255.0f;
        colour = (u8) tempColour.w | ((u8) (tempColour.z * alpha) << 8)
                | ((u8) (tempColour.y * alpha) << 16) | ((u8) (tempColour.x * alpha) << 24);
    } else {
        colour = (u8) tempColour.w | ((u8) tempColour.z << 8) | ((u8) tempColour.y << 16)
                | ((u8) tempColour.x << 24);
    }

    sizeX = pSpriteInfo->sprite.sizeStart.x * (1.0f - lifePoint) + pSpriteInfo->sprite.sizeEnd.x * lifePoint;
    sizeY = pSpriteInfo->sprite.sizeStart.y * (1.0f - lifePoint) + pSpriteInfo->sprite.sizeEnd.y * lifePoint;

    for (ct = 0; ct < pSpriteInfo->numSprites; ct++) {
        s32 rotate;

        rotate = ct * pSpriteInfo->rotateOffset;
        sd = gPSysClass.rotateTable[rotate].x;
        cd = gPSysClass.rotateTable[rotate].y;

        originOffset.x = cd * sizeX + -sd * sizeX;
        originOffset.y = sd * sizeY + cd * sizeY;

        if (pSpriteInfo->sprite.align == 0) {
            sVec3 vector[4];
            sVec3 tempVec;
            sMat33 matt;
            sVec3 stv = { 0 };

            ParticleSystemBuildMat(&matt, &pSpriteInfo->sprite.norm);

            Mat33_Mul(&matt, &matt, &pVeffect->mat);

            tempVec.z = 0.0f;
            tempVec.y = 0.0f;

            tempVec.x = -originOffset.x;
            tempVec.y = originOffset.y;
            Vec3_MulMat(&vector[0], &tempVec, &matt);

            tempVec.x = -originOffset.y;
            tempVec.y = -originOffset.x;
            Vec3_MulMat(&vector[1], &tempVec, &matt);

            stv.x = cd * sizeX;
            stv.y = -sd * sizeY;

            Vec3_Add(&vector[0], &vector[0], &pVeffect->pos);
            Vec3_Add(&vector[1], &vector[1], &pVeffect->pos);

            Vec3_Add(&vector[0], &vector[0], &stv);
            Vec3_Add(&vector[1], &vector[1], &stv);

            Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
            Vec3_MulMat43(&vector[1], &vector[1], pViewMat);

            tempVec.x = originOffset.y * pDistort->x;
            tempVec.y = originOffset.x * pDistort->y;
            Vec3_MulMat(&vector[2], &tempVec, &matt);

            tempVec.x = originOffset.x * (1.0f - (pDistort->x - 1.0f));
            tempVec.y = -originOffset.y * (1.0f - (pDistort->y - 1.0f));
            Vec3_MulMat(&vector[3], &tempVec, &matt);

            Vec3_Add(&vector[2], &vector[2], &pVeffect->pos);
            Vec3_Add(&vector[3], &vector[3], &pVeffect->pos);

            Vec3_Add(&vector[2], &vector[2], &stv);
            Vec3_Add(&vector[3], &vector[3], &stv);

            Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
            Vec3_MulMat43(&vector[3], &vector[3], pViewMat);

            pXYZs->x = vector[0].x;
            pXYZs->y = vector[0].y;
            pXYZs->z = vector[0].z;
            pXYZs++;

            pXYZs->x = vector[1].x;
            pXYZs->y = vector[1].y;
            pXYZs->z = vector[1].z;
            pXYZs++;

            pXYZs->x = vector[2].x;
            pXYZs->y = vector[2].y;
            pXYZs->z = vector[2].z;
            pXYZs++;

            pXYZs->x = vector[3].x;
            pXYZs->y = vector[3].y;
            pXYZs->z = vector[3].z;
            pXYZs++;
        } else {
            Vec3_MulMat43(&vector, &pVeffect->pos, pViewMat);

            pXYZs->x = vector.x - originOffset.x;
            pXYZs->y = vector.y + originOffset.y;
            pXYZs->z = vector.z;
            pXYZs++;

            pXYZs->x = vector.x - originOffset.y;
            pXYZs->y = vector.y - originOffset.x;
            pXYZs->z = vector.z;
            pXYZs++;

            pXYZs->x = vector.x + originOffset.y;
            pXYZs->y = vector.y + originOffset.x;
            pXYZs->z = vector.z;
            pXYZs++;

            pXYZs->x = vector.x + originOffset.x;
            pXYZs->y = vector.y - originOffset.y;
            pXYZs->z = vector.z;
            pXYZs++;
        }

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        pDistort++;
    }

    pVeffect->misc = 0.0f;

    XEnable(X_CLIPPING);

    XVertexPointer((f32 *) pVeffect->pXYZs, sizeof(sVec3));
    XColorPointer((u8 *) pVeffect->pRGBAs, 4);
    XTexCoordPointer(0, (f32 *) pVeffect->pUVs, sizeof(sVec2));
    XEdgeFlagPointer(pVeffect->pEdges, 1);

    XDrawArrays(X_TRIANGLE_STRIP, 0, pSpriteInfo->numSprites * 4);

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    XEdgeFlagPointer(NULL, 0);

    XDisable(X_CLIPPING);
    XEnable(X_CULL_FACE);
    XDepthMask(true);
    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectTypeSpriteMultiUpdate

Gives each of the sprites a new random distortion when its time is over
================
*/
void VeffectTypeSpriteMultiUpdate(sVeffect *pVeffect, f32 timeDelta)
{
    sVeffectSpriteMulti *pSpriteMulti = pVeffect->pMiscInfo;
    sVec3 *pDistort = pVeffect->pMiscPtr;
    s32 ct;
    f32 distortRangeX;
    f32 distortRangeY;

    distortRangeX = 1.0f - pSpriteMulti->distort.x;
    distortRangeY = 1.0f - pSpriteMulti->distort.y;

    if (pVeffect->currentTime > pVeffect->miscTime) {
        pVeffect->miscTime = pVeffect->currentTime + pSpriteMulti->flickerRate;
        if (pVeffect->misc != 0.0f) {
            pVeffect->misc = 0.0f;
        } else {
            pVeffect->misc = 1.0f;
        }
    }

    for (ct = 0; ct < pSpriteMulti->numSprites; ct++) {
        if (pVeffect->currentTime > pDistort->z) {
            pDistort->z = pVeffect->spriteTime + pSpriteMulti->distort.z;

            if (distortRangeX > 0.0f) {
                pDistort->x = VeffectRandom(1.0f, distortRangeX);
            } else {
                pDistort->x = VeffectRandom(1.0f, 1.0f - distortRangeX);
            }

            pDistort->y = VeffectRandom(distortRangeY, -distortRangeY) + 1.0f;
        }

        pDistort++;
    }
}

/*
================
VeffectTypeSpriteAnim

Draws a sprite with one of the effect's textures, the current frame of the animation
================
*/
void VeffectTypeSpriteAnim(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectSpriteAnim *pSpriteInfo;
    f32 cd;
    f32 sd;
    sVec3 originOffset;
    u32 colour;
    f32 lifePoint;
    sVec4 tempColour;
    f32 sizeX;
    f32 sizeY;
    sVec3 vector[4];
    sVec3 tempVec;
    sMat33 matt;
    sVec3 *pXYZs;
    s32 *pRGBAs;

    pXYZs = pVeffect->pXYZs;
    pRGBAs = (s32 *) pVeffect->pRGBAs;

    pSpriteInfo = pVeffect->pMiscInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();
    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);

    XBlendFunc(0, pSpriteInfo->blendFunc);
    XEnable(X_BLEND);

    XSetTexture(0, pVeffect->pXTX[(int) pVeffect->misc]);

    lifePoint = pVeffect->totalTime / ABS(pVeffect->lifetime);
    if (lifePoint < 0.0f) {
        lifePoint = 0.0f;
    }
    if (lifePoint > 1.0f) {
        lifePoint = 1.0f;
    }
    tempColour.x = pSpriteInfo->RGBA1.x * (1.0f - lifePoint) + pSpriteInfo->RGBA2.x * lifePoint;
    tempColour.y = pSpriteInfo->RGBA1.y * (1.0f - lifePoint) + pSpriteInfo->RGBA2.y * lifePoint;
    tempColour.z = pSpriteInfo->RGBA1.z * (1.0f - lifePoint) + pSpriteInfo->RGBA2.z * lifePoint;
    tempColour.w = pSpriteInfo->RGBA1.w * (1.0f - lifePoint) + pSpriteInfo->RGBA2.w * lifePoint;

    if (pSpriteInfo->blendFunc == X_BLEND_ADDITIVE) {
        f32 alpha;

        alpha = tempColour.w / 255.0f;
        colour = (u8) tempColour.w | ((u8) (tempColour.z * alpha) << 8)
                | ((u8) (tempColour.y * alpha) << 16) | ((u8) (tempColour.x * alpha) << 24);
    } else {
        colour = (u8) tempColour.w | ((u8) tempColour.z << 8) | ((u8) tempColour.y << 16)
                | ((u8) tempColour.x << 24);
    }

    sizeX = pSpriteInfo->sizeStart.x * (1.0f - lifePoint) + pSpriteInfo->sizeEnd.x * lifePoint;
    sizeY = pSpriteInfo->sizeStart.y * (1.0f - lifePoint) + pSpriteInfo->sizeEnd.y * lifePoint;

    sd = gPSysClass.rotateTable[pSpriteInfo->initialAngle].x;
    cd = gPSysClass.rotateTable[pSpriteInfo->initialAngle].y;

    originOffset.x = cd * sizeX + -sd * sizeX;
    originOffset.y = sd * sizeY + cd * sizeY;

    if (pSpriteInfo->align == 0) {
        ParticleSystemBuildMat(&matt, &pSpriteInfo->norm);

        Mat33_Mul(&matt, &matt, &pVeffect->mat);

        tempVec.z = 0.0f;
        tempVec.y = 0.0f;

        tempVec.x = -originOffset.x;
        tempVec.y = originOffset.y;
        Vec3_MulMat(&vector[0], &tempVec, &matt);

        tempVec.x = -originOffset.y;
        tempVec.y = -originOffset.x;
        Vec3_MulMat(&vector[1], &tempVec, &matt);

        Vec3_Add(&vector[0], &vector[0], &pVeffect->pos);
        Vec3_Add(&vector[1], &vector[1], &pVeffect->pos);

        Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
        Vec3_MulMat43(&vector[1], &vector[1], pViewMat);

        tempVec.x = originOffset.y;
        tempVec.y = originOffset.x;
        Vec3_MulMat(&vector[2], &tempVec, &matt);

        tempVec.x = originOffset.x;
        tempVec.y = -originOffset.y;
        Vec3_MulMat(&vector[3], &tempVec, &matt);

        Vec3_Add(&vector[2], &vector[2], &pVeffect->pos);
        Vec3_Add(&vector[3], &vector[3], &pVeffect->pos);

        Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
        Vec3_MulMat43(&vector[3], &vector[3], pViewMat);

        pXYZs->x = vector[0].x;
        pXYZs->y = vector[0].y;
        pXYZs->z = vector[0].z;
        pXYZs++;

        pXYZs->x = vector[1].x;
        pXYZs->y = vector[1].y;
        pXYZs->z = vector[1].z;
        pXYZs++;

        pXYZs->x = vector[2].x;
        pXYZs->y = vector[2].y;
        pXYZs->z = vector[2].z;
        pXYZs++;

        pXYZs->x = vector[3].x;
        pXYZs->y = vector[3].y;
        pXYZs->z = vector[3].z;
        pXYZs++;
    } else {
        Vec3_MulMat43(&vector[0], &pVeffect->pos, pViewMat);

        pXYZs->x = vector[0].x - originOffset.x;
        pXYZs->y = vector[0].y + originOffset.y;
        pXYZs->z = vector[0].z;
        pXYZs++;

        pXYZs->x = vector[0].x - originOffset.y;
        pXYZs->y = vector[0].y - originOffset.x;
        pXYZs->z = vector[0].z;
        pXYZs++;

        pXYZs->x = vector[0].x + originOffset.y;
        pXYZs->y = vector[0].y + originOffset.x;
        pXYZs->z = vector[0].z;
        pXYZs++;

        pXYZs->x = vector[0].x + originOffset.x;
        pXYZs->y = vector[0].y - originOffset.y;
        pXYZs->z = vector[0].z;
        pXYZs++;
    }

    *pRGBAs++ = colour;
    *pRGBAs++ = colour;
    *pRGBAs++ = colour;
    *pRGBAs++ = colour;

    XEnable(X_CLIPPING);

    XVertexPointer((f32 *) pVeffect->pXYZs, sizeof(sVec3));
    XColorPointer((u8 *) pVeffect->pRGBAs, 4);
    XTexCoordPointer(0, (f32 *) pVeffect->pUVs, sizeof(sVec2));
    XEdgeFlagPointer(pVeffect->pEdges, 1);

    XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    XEdgeFlagPointer(NULL, 0);

    XDisable(X_CLIPPING);
    XEnable(X_CULL_FACE);
    XDepthMask(true);
    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectTypeSpriteAnimUpdate

Goes on to the next frame: mode 0 starts again after the last one, mode 1 runs back
================
*/
void VeffectTypeSpriteAnimUpdate(sVeffect *pVeffect, f32 timeDelta)
{
    sVeffectSpriteAnim *pSpriteAnim = pVeffect->pMiscInfo;

    if (pVeffect->currentTime > pVeffect->miscTime) {
        pVeffect->miscTime = pVeffect->currentTime + pSpriteAnim->timeBetweenFrames;

        if (pSpriteAnim->mode == 1) {
            if (pVeffect->misc2 == 0.0f) {
                pVeffect->misc++;
                if (pVeffect->misc == pSpriteAnim->numFrames) {
                    pVeffect->misc--;
                    pVeffect->misc2 = 1.0f;
                }
            } else {
                pVeffect->misc--;
                if (pVeffect->misc < 0.0f) {
                    pVeffect->misc = 0.0f;
                    pVeffect->misc2 = 0.0f;
                }
            }
        }

        if (pSpriteAnim->mode == 0) {
            pVeffect->misc++;
            if (pVeffect->misc == pSpriteAnim->numFrames) {
                pVeffect->misc = 0.0f;
            }
        }
    }
}

/*
================
VeffectBikeExplosion

Blows up a bike. Mode 0 starts the large explosion, any other mode goes on with it: six smaller ones fly off one after the other, bounce on the ground
and come to rest. When the large one has ended the bike counts as dead. time is in milliseconds
================
*/
void VeffectBikeExplosion(void *pParent, f32 time, s32 mode)
{
    sCycle *pCycle = pParent;
    s32 ct;
    sVeffectBikeExplosion *pExpl = &pCycle->status.explosion;
    sVec3 bikeNormal = { 0.0f, 1.0f, 0.0f };

    if (!pCycle->pCycleResVeffect->pExplosion) {
        if (pCycle->status.alive != CYCLE_DEAD) {
            pCycle->status.alive = CYCLE_DEAD;
            gAIVar.numBikesAlive--;
            XAIUpdateRacePos(0);
        }
    } else {
        Vec3_MulMat(&bikeNormal, &bikeNormal, &pCycle->mat);

        if (mode == 0) {
            sCycleVR2 *pCycleVR2 = &pCycle->pCycleResVeffect->pExplosion->vr;

            pExpl->bikeTime = time;
            pExpl->pBikeExplosion =
                    VeffectAdd((u32) pCycleVR2->pVeffect, &pCycle->pos, &pCycleVR2->offset, &bikeNormal, VEFFECT_PARENT_POS,
                            &pExpl->pBikeExplosion, 0);

            pExpl->bikeSubStart[0] = 250.0f;
            pExpl->bikeSubStart[1] = 650.0f;
            pExpl->bikeSubStart[2] = 1250.0f;
            pExpl->bikeSubStart[3] = 450.0f;
            pExpl->bikeSubStart[4] = 2250.0f;
            pExpl->bikeSubStart[5] = 2850.0f;

            for (ct = 0; ct < 6; ct++) {
                pExpl->pBikeSubExplosion[ct] = NULL;
                pExpl->pBikeSubExplosionSmoke[ct] = NULL;
                pExpl->bikeSubMode[ct] = 0;
                Vec3_Copy(&pExpl->bikeSubPos[ct], &pCycle->pos);
            }

            pExpl->active = 1;
        } else {
            if (pExpl->active) {
                sCycleVR2 *pCycleVR2 = &pCycle->pCycleResVeffect->pExplosion->vr + 1;    // the second of the num entries

                for (ct = 0; ct < 6; ct++) {
                    if (pExpl->bikeSubStart[ct] + pExpl->bikeTime < time && pExpl->bikeSubMode[ct] == 0) {
                        sVec3 offset = { 0 };

                        pExpl->pBikeSubExplosion[ct] =
                                VeffectAdd((u32) pCycleVR2->pVeffect, &pExpl->bikeSubPos[ct], &offset, &bikeNormal, VEFFECT_PARENT_POS,
                                        NULL, 0);
                        pExpl->bikeSubMode[ct] = 1;

                        if (ct % 2) {
                            pExpl->bikeSubAcc[ct].x = VeffectRandom(0.0f, 1.25f);
                        } else {
                            pExpl->bikeSubAcc[ct].x = VeffectRandom(-1.25f, 0.0f);
                        }
                        pExpl->bikeSubAcc[ct].y = VeffectRandom(0.3f, 1.2f);
                        pExpl->bikeSubAcc[ct].z = VeffectRandom(-1.25f, 1.25f);

                        Vec3_Scale(&pExpl->bikeSubAcc[ct], 0.5f);
                    }
                }

                for (ct = 0; ct < 6; ct++) {
                    if (pExpl->bikeSubMode[ct] == 1) {
                        sVec3 grav = { 0.0f, 0.01f, 0.0f };

                        Vec3_Add(&pExpl->bikeSubAcc[ct], &pExpl->bikeSubAcc[ct], &grav);

                        Vec3_Add(&pExpl->bikeSubPos[ct], &pExpl->bikeSubPos[ct], &pExpl->bikeSubAcc[ct]);
                        Vec3_Scale(&pExpl->bikeSubAcc[ct], 0.96f);

                        if (pExpl->bikeSubPos[ct].y < pCycle->pos.y) {
                            pExpl->bikeSubPos[ct].y = pCycle->pos.y;
                            pExpl->bikeSubAcc[ct].y = -pExpl->bikeSubAcc[ct].y;

                            if (ABS(pExpl->bikeSubAcc[ct].y) < 0.01f) {
                                Vec3_Set(&pExpl->bikeSubAcc[ct], 0.0f, 0.0f, 0.0f);

                                if (pExpl->pBikeSubExplosion[ct]) {
                                    VeffectStop(pExpl->pBikeSubExplosion[ct], 0);
                                    pExpl->pBikeSubExplosion[ct] = NULL;
                                    pExpl->bikeSubMode[ct] = 2;
                                }
                            }
                        }
                    }
                }
            }

            if (!pExpl->pBikeExplosion) {
                for (ct = 0; ct < 6; ct++) {
                    if (pExpl->pBikeSubExplosion[ct]) {
                        VeffectStop(pExpl->pBikeSubExplosion[ct], 0);
                        pExpl->pBikeSubExplosion[ct] = NULL;
                    }
                    if (pExpl->pBikeSubExplosionSmoke[ct]) {
                        VeffectStop(pExpl->pBikeSubExplosionSmoke[ct], 0);
                        pExpl->pBikeSubExplosionSmoke[ct] = NULL;
                        pExpl->bikeSubMode[ct] = 0;
                    }
                }
                pExpl->active = 0;
                if (pCycle->status.alive != CYCLE_DEAD) {
                    pCycle->status.alive = CYCLE_DEAD;
                    gAIVar.numBikesAlive--;
                    XAIUpdateRacePos(0);
                }
            }
        }
    }
}

/*
================
VeffectTypeRainSnow

Adapts rain or snow to the camera: the rate to the angle between its direction and the camera's, and the force to the way the camera turns
================
*/
void VeffectTypeRainSnow(sVeffect *pVeffect)
{
    sVec3 camDir = { 0.0f, 0.0f, 1.0f };
    sVec3 wld = { 0.0f, 0.0f, 1.0f };
    f32 dp;
    f32 rate;
    f32 dplr;

    Vec3_MulMat(&camDir, &camDir, XG4CameraGetMatrix(WorldRenderGetActiveCamera()));

    dp = Vec3_Dot(&camDir, &pVeffect->norm);

    ParticleSystemUpdateEmitterRate(pVeffect->pPsys[0], (1.0f - dp) / 2.0f);

    camDir.x = 0.0f;
    camDir.y = 0.0f;
    camDir.z = 1.0f;
    Vec3_MulMat(&camDir, &camDir, XG4CameraGetMatrix(WorldRenderGetActiveCamera()));
    dplr = Vec3_Dot(&camDir, &wld);

    rate = pVeffect->misc - dplr;
    rate *= 256.0f;

    // from here on wld is the force on the particles, and camDir what the turn of the camera adds to it
    Vec3_Copy(&wld, &pVeffect->pPsys[0]->pDesc->force);
    Vec3_Scale(&wld, 1.0f - fabsf(dp));

    camDir.x = rate;
    camDir.y = 0.0f;
    camDir.z = 0.0f;
    Vec3_Add(&wld, &wld, &camDir);

    pVeffect->misc = dplr;

    ParticleSystemUpdateForce(pVeffect->pPsys[0], &wld, 0);
}

/*
================
VeffectUpdateParams

Passes a value on to one particle system of the effect. The bits of flags say what it is (rate, lifetime, speed, size), as far as the system allows it
================
*/
void VeffectUpdateParams(sVeffect *pVeffect, s32 whichComponent, f32 value, s32 flags)
{
    if (flags & 1) {
        if (pVeffect->pParticleSysDef[whichComponent]->emitterControl & 1) {
            ParticleSystemUpdateEmitterRate(pVeffect->pPsys[whichComponent], value);
        }
    }

    if (flags & 2) {
        if (pVeffect->pParticleSysDef[whichComponent]->emitterControl & 2) {
            ParticleSystemUpdateEmitterLifetime(pVeffect->pPsys[whichComponent], value);
        }
    }

    if (flags & 4) {
        if (pVeffect->pParticleSysDef[whichComponent]->emitterControl & 4) {
            ParticleSystemUpdateVelocityScale(pVeffect->pPsys[whichComponent], value);
        }
    }

    if (flags & 8) {
        if (pVeffect->pParticleSysDef[whichComponent]->emitterControl & 8) {
            ParticleSystemUpdateSizeScale(pVeffect->pPsys[whichComponent], value, 2.0f);
        }
    }
    if (flags & 0x10) {
        if (pVeffect->pParticleSysDef[whichComponent]->emitterControl & 0x10) {
            ParticleSystemUpdateSizeScale(pVeffect->pPsys[whichComponent], value, 1.0f);
        }
    }
}

/*
================
VeffectPolySetup

Allocates and fills what an effect of this type needs for numPolys sprites: edge flags, texture coordinates, colours, vertices and the data of its
own.
Returns 0 only when there is no memory for a trail
================
*/
u32 VeffectPolySetup(sVeffect *pVeffect, s32 numPolys, s32 type, void *ptr)
{
    s8 *pEdges;
    sVec2 *pUVs;

    switch (type) {
    case VEFFECT_SPOT_LIGHT:
        pVeffect->pRunTime = NULL;
        MemBlockAllocLo((memHandle *) &pVeffect->pRunTime, sizeof(sSpotLightVfxRT));
        memset(pVeffect->pRunTime, 0, sizeof(sSpotLightVfxRT));
        return 1;
    case VEFFECT_SPECIAL_TRAIL: {
        sTrailRT *trailRT;
        u32 size = numPolys * sizeof(sTrailNodeRT) + sizeof(sTrailRT);

        pVeffect->pRunTime = NULL;
        if (!MemBlockAllocLo((memHandle *) &pVeffect->pRunTime, size)) {
            DebugPrintf(0xDFFFFFFF, "failed to allocate %d bytes for SPECIAL_TRAILS\n", size);
            return 0;
        }
        memset(pVeffect->pRunTime, 0, size);
        trailRT = pVeffect->pRunTime;
        trailRT->nodeCount = 0;
        trailRT->nodes = (sTrailNodeRT *) ((s8 *) pVeffect->pRunTime + sizeof(sTrailRT));
        Vec3_Zero(&trailRT->vAABBMax);
        Vec3_Zero(&trailRT->vAABBMin);
        break;
    }
    case VEFFECT_ENGINE_TRAILS: {
        s32 sizeUVs = numPolys * sizeof(sVec2);
        s32 sizeRGBAs = numPolys * sizeof(u32);
        s32 sizeXYZs = numPolys * sizeof(sVec3);
        s32 sizeEdges = numPolys;
        s32 size;

        size = sizeUVs + sizeRGBAs + sizeXYZs + sizeEdges;

        pVeffect->pUVs = NULL;

        MemBlockAllocLo((memHandle *) &pVeffect->pUVs, size);
        LOST_MACRO();

        memset(pVeffect->pUVs, 0, size);
        pVeffect->pRGBAs = (u32 *) ((s8 *) pVeffect->pUVs + sizeUVs);
        pVeffect->pXYZs = (sVec3 *) ((s8 *) pVeffect->pRGBAs + sizeRGBAs);
        pVeffect->pEdges = (s8 *) pVeffect->pXYZs + sizeXYZs;

        VeffectUpdateEngineTrail_UVs(pVeffect, numPolys);
        return 1;
    }
    case VEFFECT_SPRITE:
    case VEFFECT_SPRITE_ANIM:
    case VEFFECT_GLOW_SPRITE:
    case VEFFECT_VPT: {
        s32 ct;
        s32 *pMisc;

        if (numPolys == 1) {
            pVeffect->pEdges = MemFragCreate(gVeffectVar.pPoolSprite);
            pVeffect->pUVs = (sVec2 *) (pVeffect->pEdges + 4);
            pVeffect->pRGBAs = (u32 *) (pVeffect->pUVs + 4);
            pVeffect->pXYZs = (sVec3 *) (pVeffect->pRGBAs + 4);
            pVeffect->pRunTime = pVeffect->pXYZs + 4;
        } else {
            s32 size;

            if (type == 33) {
                size = numPolys * 120;
            } else {
                size = numPolys * 116;
            }

            MemBlockAllocLo((memHandle *) &pVeffect->pEdges, size);

            pVeffect->pUVs = (sVec2 *) &pVeffect->pEdges[numPolys * 4];
            pVeffect->pRGBAs = (u32 *) &pVeffect->pUVs[numPolys * 4];
            pVeffect->pXYZs = (sVec3 *) &pVeffect->pRGBAs[numPolys * 4];
            pVeffect->pRunTime = &pVeffect->pXYZs[numPolys * 4];

            if (type == 33) {
                memset(pVeffect->pRunTime, 0, sizeof(sVeffectVPTRun));    // BUG: clears only the first of the numPolys
            }
        }

        pEdges = pVeffect->pEdges;
        pUVs = pVeffect->pUVs;
        pMisc = pVeffect->pRunTime;

        for (ct = 0; ct < numPolys; ct++) {
            *pEdges++ = 1;
            *pEdges++ = 0;
            *pEdges++ = 0;
            *pEdges++ = 0;

            pUVs->x = 0.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 0.0f;
            pUVs->y = 1.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 1.0f;
            pUVs++;

            *pMisc++ = 0;
        }
        return 1;
    }
    case VEFFECT_SPRITE_MULTI: {
        s32 ct;
        sVec3 *pDistort;

        MemBlockAllocLo((memHandle *) &pVeffect->pEdges, numPolys * 116);

        pVeffect->pMiscPtr = &pVeffect->pEdges[numPolys * 104];
        pDistort = pVeffect->pMiscPtr;

        pVeffect->pUVs = (sVec2 *) &pVeffect->pEdges[numPolys * 4];
        pVeffect->pRGBAs = (u32 *) &pVeffect->pUVs[numPolys * 4];
        pVeffect->pXYZs = (sVec3 *) &pVeffect->pRGBAs[numPolys * 4];
        pVeffect->pRunTime = &pVeffect->pXYZs[numPolys * 4];

        pEdges = pVeffect->pEdges;
        pUVs = pVeffect->pUVs;

        for (ct = 0; ct < numPolys; ct++) {
            *pEdges++ = 1;
            *pEdges++ = 0;
            *pEdges++ = 0;
            *pEdges++ = 0;

            pUVs->x = 0.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 0.0f;
            pUVs->y = 1.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 1.0f;
            pUVs++;

            pDistort->x = 1.0f;
            pDistort->y = 1.0f;
            pDistort->z = 0.0f;
            pDistort++;
        }
        return 1;
    }
    default: {
        s32 ct;
        sVeffectSpriteChainRun *pSpriteRun;

        MemBlockAllocLo((memHandle *) &pVeffect->pEdges, numPolys * 140);

        pVeffect->pMiscPtr = &pVeffect->pEdges[numPolys * 104];
        pSpriteRun = pVeffect->pMiscPtr;

        pVeffect->pUVs = (sVec2 *) &pVeffect->pEdges[numPolys * 4];
        pVeffect->pRGBAs = (u32 *) &pVeffect->pUVs[numPolys * 4];
        pVeffect->pXYZs = (sVec3 *) &pVeffect->pRGBAs[numPolys * 4];

        pEdges = pVeffect->pEdges;
        pUVs = pVeffect->pUVs;

        for (ct = 0; ct < numPolys; ct++) {
            *pEdges++ = 1;
            *pEdges++ = 0;
            *pEdges++ = 0;
            *pEdges++ = 0;

            pUVs->x = 0.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 0.0f;
            pUVs->y = 1.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 1.0f;
            pUVs++;

            if (ct == 0) {
                sVeffectSpriteChain *pSpriteInfo = ptr;

                pSpriteRun->active = 1;
                pSpriteRun->lifetime = pSpriteInfo->lifetime;
            } else {
                pSpriteRun->active = 0;
                pSpriteRun->lifetime = 0.0f;
            }

            pSpriteRun->position.x = 0.0f;
            pSpriteRun->position.y = 0.0f;
            pSpriteRun->position.z = 0.0f;
            pSpriteRun->wobble.x = 0.0f;
            pSpriteRun->wobble.y = 0.0f;
            pSpriteRun->wobble.z = 0.0f;
            pSpriteRun++;
        }
        break;
    }
    }

    return 1;
}

/*
================
VeffectNormalArrow

Draws a normal as an arrow, for debugging
================
*/
void VeffectNormalArrow(sMat33 *pMat, sVec3 *pPos)
{
    sVec3 arrow[3];
    s32 r;
    s32 b;

    arrow[0].x = 0.0f;
    arrow[0].y = 0.0f;
    arrow[0].z = 6.4f;

    arrow[1].x = -1.6f;
    arrow[1].y = 0.0f;
    arrow[1].z = 4.8f;

    arrow[2].x = 1.6f;
    arrow[2].y = 0.0f;
    arrow[2].z = 4.8f;

    r = 64;
    b = 255;

    Vec3_MulMat(&arrow[0], &arrow[0], pMat);
    Vec3_MulMat(&arrow[1], &arrow[1], pMat);
    Vec3_MulMat(&arrow[2], &arrow[2], pMat);

    Vec3_Add(&arrow[0], &arrow[0], pPos);
    Vec3_Add(&arrow[1], &arrow[1], pPos);
    Vec3_Add(&arrow[2], &arrow[2], pPos);

    XBegin(X_LINES);
    XColor((unsigned char) r, 64, (unsigned char) b, 255);
    XVertex(pPos->x, pPos->y, pPos->z);
    XVertex(arrow[0].x, arrow[0].y, arrow[0].z);

    XVertex(arrow[0].x, arrow[0].y, arrow[0].z);
    XVertex(arrow[1].x, arrow[1].y, arrow[1].z);

    XVertex(arrow[0].x, arrow[0].y, arrow[0].z);
    XVertex(arrow[2].x, arrow[2].y, arrow[2].z);
    XEnd();
}

/*
================
PointToLineDistance

The distance of a point from a line whose direction has the length 1
================
*/
f32 PointToLineDistance(sVec3 *pvPoint, sVec3 *pvLinePoint, sVec3 *pvLineDirection)
{
    sVec3 vSightLine;
    sVec3 vDistance;

    Vec3_Sub(&vSightLine, pvPoint, pvLinePoint);
    Vec3_Cross(&vDistance, &vSightLine, pvLineDirection);

    return Vec3_Len(&vDistance);
}

/*
================
CheatCylinderRadius

Works out the radius along which a cylinder looks widest from the camera, so that a flat strip can stand for it. It is zero when the camera is on the
axis or in the cylinder
================
*/
void CheatCylinderRadius(sVec3 *pvCameraPos, sVec3 *pvCylinderAxisPoint, sVec3 *pvCylinderAxisDirection,
        f32 cylinderRadius, sVec3 *pvRadius)
{
    sVec3 vSightLine;

    Vec3_Sub(&vSightLine, pvCameraPos, pvCylinderAxisPoint);
    Vec3_Cross(pvRadius, pvCylinderAxisDirection, &vSightLine);

    if (Vec3_LenSquared(pvRadius) > 0.000797f) {
        f32 distanceViewerToAxis;
        f32 distanceViewerToCylinderSq;

        Vec3_Normalise(pvRadius);

        distanceViewerToAxis = PointToLineDistance(pvCameraPos, pvCylinderAxisPoint, pvCylinderAxisDirection);

        distanceViewerToCylinderSq = Math_Sqr(distanceViewerToAxis) - Math_Sqr(cylinderRadius);
        if (distanceViewerToCylinderSq > 0.000797f) {
            Vec3_Scale(pvRadius, distanceViewerToAxis * cylinderRadius / sqrtf(distanceViewerToCylinderSq));
        } else {
            Vec3_Zero(pvRadius);
        }
        return;
    }

    Vec3_Zero(pvRadius);
}

/*
================
HzRotatedRadius

The point of the unit circle around an axis at the given angle
================
*/
void HzRotatedRadius(sVec3 *pvAxis, f32 angle, sVec3 *pvRadius)
{
    f32 angSin = sinf(angle);
    f32 angCos = cosf(angle);

    if (pvAxis->y < 0.999203f) {
        sVec3 vXR;
        sVec3 vYR;

        vXR.x = -pvAxis->z;
        vXR.y = 0.0f;
        vXR.z = pvAxis->x;
        Vec3_NormaliseAcc(&vXR);
        Vec3_Cross(&vYR, &vXR, pvAxis);

        pvRadius->x = angCos * vXR.x + angSin * vYR.x;
        pvRadius->y = angCos * vXR.y + angSin * vYR.y;
        pvRadius->z = angCos * vXR.z + angSin * vYR.z;
    } else {
        pvRadius->x = angCos;
        pvRadius->y = 0.0f;
        pvRadius->z = angSin;
    }
}

/*
================
MidPointFractalize

Makes a line of samples rougher: doubles their number by putting one between each two, adds noise to all of them, and does it again with less noise
for nIterations.
Returns the number of samples. While the race is paused the noise is a constant, so that nothing moves
================
*/
int MidPointFractalize(f32 *destSamples, f32 *sourceSamples, int nSourceSamples, f32 noiseAmplitude, f32 fractalFactor, int nIterations)
{
    int ct = 0;

    if (gGameVar.bRacePaused) {
        for (ct = nSourceSamples - 1; ct > 0; ct--) {
            destSamples[ct * 2 - 1] = (sourceSamples[ct] + sourceSamples[ct - 1]) * 0.5f + (-noiseAmplitude + noiseAmplitude * 0.5f);
            destSamples[ct * 2] = sourceSamples[ct] + (-noiseAmplitude + noiseAmplitude * 0.5f);
        }

        destSamples[nSourceSamples * 2 - 1] = (sourceSamples[0] + sourceSamples[nSourceSamples - 1]) * 0.5f
                + (-noiseAmplitude + noiseAmplitude * 0.5f);
        destSamples[0] = sourceSamples[0] + (-noiseAmplitude + noiseAmplitude * 0.5f);
    } else {
        for (ct = nSourceSamples - 1; ct > 0; ct--) {
            destSamples[ct * 2 - 1] = (sourceSamples[ct] + sourceSamples[ct - 1]) * 0.5f + VeffectRandom(-noiseAmplitude, noiseAmplitude);
            destSamples[ct * 2] = sourceSamples[ct] + VeffectRandom(-noiseAmplitude, noiseAmplitude);
        }

        destSamples[nSourceSamples * 2 - 1] = (sourceSamples[0] + sourceSamples[nSourceSamples - 1]) * 0.5f
                + VeffectRandom(-noiseAmplitude, noiseAmplitude);
        destSamples[0] = sourceSamples[0] + VeffectRandom(-noiseAmplitude, noiseAmplitude);
    }

    if (nIterations == 1) {
        return nSourceSamples * 2;
    } else {
        return MidPointFractalize(destSamples, destSamples, nSourceSamples * 2, fractalFactor * noiseAmplitude, fractalFactor, nIterations - 1);
    }
}

/*
================
GetFloat32RampValue

The value of a ramp at a time, interpolated between the entries on both sides of it
================
*/
f32 GetFloat32RampValue(f32 time, sFloat32Ramp *pRamp)
{
    s32 entry;
    f32 value;
    f32 delta;
    f32 offset;

    if (pRamp->entriesNumber == 1) {
        return pRamp->pEntries[0].value;
    }

    for (entry = 0; entry < pRamp->entriesNumber - 1; entry++) {
        if (time <= pRamp->pEntries[entry + 1].time) {
            delta = pRamp->pEntries[entry + 1].time - pRamp->pEntries[entry].time;
            offset = time - pRamp->pEntries[entry].time;
            offset /= delta;
            value = (pRamp->pEntries[entry + 1].value - pRamp->pEntries[entry].value) * offset + pRamp->pEntries[entry].value;
            return value;
        }
    }

    return pRamp->pEntries[pRamp->entriesNumber - 1].value;
}

/*
================
VeffectTypeLaserBeam

Draws a laser beam as a strip that faces the camera, blurred over the way of the last frame, with a glow at its head
================
*/
void VeffectTypeLaserBeam(sVeffect *pVeffect, sMat43 *pViewMat)
{
    int ct;
    sVec3 vCameraPos;
    sVec3 vSightLine;
    sVec3 vBeamDirection;
    sVec3 vBeamRadius;
    f32 frameDisplacement;
    f32 t[4];
    f32 minT;
    u8 r[4];
    u8 g[4];
    u8 b[4];
    sVeffectLaserBeam *pLB;

    pLB = pVeffect->pMiscInfo;

    Vec3_Copy(&vCameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

    frameDisplacement = Vec3_Distance(&pVeffect->pos, &pVeffect->posOld);

    Vec3_Sub(&vBeamDirection, &pVeffect->pos, &pVeffect->posOld);
    Vec3_Normalise(&vBeamDirection);

    Vec3_Sub(&vSightLine, &vCameraPos, &pVeffect->pos);

    CheatCylinderRadius(&vCameraPos, &pVeffect->pos, &vBeamDirection, pLB->beamRadius, &vBeamRadius);

    t[0] = -frameDisplacement - pLB->beamLength;
    t[3] = 0.0f;

    if (pLB->beamLength > frameDisplacement) {
        t[1] = -pLB->beamLength;
        t[2] = -frameDisplacement;

        r[0] = 0;
        r[1] = r[2] = pLB->r;
        r[3] = 0;

        g[0] = 0;
        g[1] = g[2] = pLB->g;
        g[3] = 0;

        b[0] = 0;
        b[1] = b[2] = pLB->b;
        b[3] = 0;
    } else {
        f32 blurAttenuation = pLB->beamLength / frameDisplacement;

        t[1] = -frameDisplacement;
        t[2] = -pLB->beamLength;

        r[0] = 0;
        r[1] = r[2] = pLB->r * blurAttenuation;
        r[3] = 0;

        g[0] = 0;
        g[1] = g[2] = pLB->g * blurAttenuation;
        g[3] = 0;

        b[0] = 0;
        b[1] = b[2] = pLB->b * blurAttenuation;
        b[3] = 0;
    }

    if (pVeffect->pParent && pVeffect->parentType == VEFFECT_PARENT_WEAPONSUB && ((sWeaponSub *) pVeffect->pParent)->pOwner) {
        minT = Vec3_Dot(&((sWeapon *) ((sWeaponSub *) pVeffect->pParent)->pOwner)->pos, &vBeamDirection)
                - Vec3_Dot(&pVeffect->pos, &vBeamDirection);
    } else {
        minT = -FLT_MAX;
    }

    t[0] = MAX(minT, t[0]);
    t[1] = MAX(minT + 1.0f, t[1]);
    t[2] = MAX(minT + 2.0f, t[2]);
    t[3] = MAX(minT + 3.0f, t[3]);

    XDepthMask(false);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);
    XSetTexture(0, pVeffect->pXTX[0]);
    XDisable(X_LIGHTING);
    XEnable(X_CLIPPING);

    XBegin(X_TRIANGLE_STRIP);

    for (ct = 0; ct < 4; ct++) {
        XColor(r[ct], g[ct], b[ct], 255);
        XTexCoord(0, t[ct], 0.0f);
        XVertex(pVeffect->pos.x + t[ct] * vBeamDirection.x - vBeamRadius.x,
                pVeffect->pos.y + t[ct] * vBeamDirection.y - vBeamRadius.y,
                pVeffect->pos.z + t[ct] * vBeamDirection.z - vBeamRadius.z);

        XTexCoord(0, t[ct], 1.0f);

        XVertex(pVeffect->pos.x + t[ct] * vBeamDirection.x + vBeamRadius.x,
                pVeffect->pos.y + t[ct] * vBeamDirection.y + vBeamRadius.y,
                pVeffect->pos.z + t[ct] * vBeamDirection.z + vBeamRadius.z);
    }

    XEnd();

    {
        sVec4 col;

        col.x = pLB->r / 255.0f;
        col.y = pLB->g / 255.0f;
        col.z = pLB->b / 255.0f;
        col.w = pLB->a / 255.0f;
        DrawGlowPpSimple(&pVeffect->pos, 1.0f, &col, pLB->beamRadius * 1.25f, NONE, pVeffect->pXTX[1]);
    }

    XDisable(X_CLIPPING);
}

/*
================
VeffectType3DGlow

Draws a glow with depth: one additive layer for each texture, one behind the other along the line of sight and smaller the farther back
================
*/
void VeffectType3DGlow(sVeffect *pVeffect, sMat43 *pViewMat)
{
    int passCt;
    f32 distanceCam2Pos;
    f32 passDistance = 0.0f;
    f32 passScale;
    sVec3 vCameraPos;
    sVec3 vSightLine;
    sVec3 vTX;
    sVec3 vTY;
    sVec3 vTXS;
    sVec3 vTYS;
    sVec3 dS;
    sVeffect3DGlow *p3DG;

    p3DG = pVeffect->pMiscInfo;

    Vec3_Copy(&vCameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

    Vec3_Sub(&vSightLine, &vCameraPos, &pVeffect->pos);

    distanceCam2Pos = Vec3_LenAcc(&vSightLine);

    Vec3_Scale(&vSightLine, 1.0f / distanceCam2Pos);

    Vec3_Copy(&vTY, &pVeffect->norm);
    Vec3_ScaleAdd(&vTY, &vSightLine, -Vec3_Dot(&pVeffect->norm, &vSightLine));

    if (Vec3_Dot(&vTY, &vTY) > 0.0f) {
        Vec3_NormaliseAcc(&vTY);
    } else {
        if (vSightLine.y < 1.0f) {
            vTY.x = 0.0f;
            vTY.y = vSightLine.z;
            vTY.z = -vSightLine.y;
            Vec3_NormaliseAcc(&vTY);
        } else {
            vTY.x = -vSightLine.z;
            vTY.y = 0.0f;
            vTY.z = vSightLine.x;
            Vec3_NormaliseAcc(&vTY);
        }
    }
    Vec3_Cross(&vTX, &vTY, &vSightLine);
    Vec3_NormaliseAcc(&vTX);

    Vec3_Scale(&vTX, p3DG->sizeX);
    Vec3_Scale(&vTY, p3DG->sizeY);

    passDistance = p3DG->sizeX * -0.5f;

    XEnable(X_CLIPPING);
    XDepthMask(false);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);
    XDisable(X_LIGHTING);

    for (passCt = 0; passCt < pVeffect->numTextures; passCt++) {
        passDistance += p3DG->sizeX / pVeffect->numTextures;

        XSetTexture(0, pVeffect->pXTX[passCt]);

        XBegin(X_TRIANGLE_STRIP);

        XColor(p3DG->r, p3DG->g, p3DG->b, p3DG->a);

        passScale = 1.0f - passDistance / distanceCam2Pos;
        Vec3_ScaleCopy(&vTXS, &vTX, passScale);
        Vec3_ScaleCopy(&vTYS, &vTY, passScale);
        Vec3_ScaleCopy(&dS, &vSightLine, -passDistance);

        XTexCoord(0, 0.0f, 0.0f);
        XVertex(pVeffect->pos.x - vTXS.x - vTYS.x + dS.x, pVeffect->pos.y - vTXS.y - vTYS.y + dS.y,
                pVeffect->pos.z - vTXS.z - vTYS.z + dS.z);

        XTexCoord(0, 1.0f, 0.0f);
        XVertex(pVeffect->pos.x + vTXS.x - vTYS.x + dS.x, pVeffect->pos.y + vTXS.y - vTYS.y + dS.y,
                pVeffect->pos.z + vTXS.z - vTYS.z + dS.z);

        XTexCoord(0, 0.0f, 1.0f);
        XVertex(pVeffect->pos.x - vTXS.x + vTYS.x + dS.x, pVeffect->pos.y - vTXS.y + vTYS.y + dS.y,
                pVeffect->pos.z - vTXS.z + vTYS.z + dS.z);

        XTexCoord(0, 1.0f, 1.0f);
        XVertex(pVeffect->pos.x + vTXS.x + vTYS.x + dS.x, pVeffect->pos.y + vTXS.y + vTYS.y + dS.y,
                pVeffect->pos.z + vTXS.z + vTYS.z + dS.z);

        XEdgeFlag(1);

        XEnd();
    }

    XDisable(X_CLIPPING);
}

/*
================
ScreenBlender

Fills a player's part of the screen with a colour
================
*/
void ScreenBlender(u8 red, u8 green, u8 blue, u8 alpha, eXBlendFunc blendFunc, u32 screen)
{
    f32 sizeY;
    f32 sizeX;
    f32 fovFix;

    if (red != 0 || green != 0 || blue != 0) {
        fovFix = WeatherGetFOVValue(XG4CameraGetFOV(screen));
        sizeX = vAdditiveFadeDims.x / fovFix;
        sizeY = vAdditiveFadeDims.y / fovFix;

        XMatrixMode(X_VIEW);

        XPushMatrix();
        XLoadIdentity();

        XEnable(X_CLIPPING);
        XEnable(X_BLEND);
        XDisable(X_DEPTH_TEST);
        XDepthMask(false);
        XSetTexture(0, NULL);
        XDisable(X_LIGHTING);

        XBlendFunc(0, blendFunc);

        XBegin(X_TRIANGLE_STRIP);

        XColor(red, green, blue, alpha);

        XVertex(-0.5f * sizeX, vAdditiveFadeCentre[screen].y + -0.5f * sizeY, 1.0f);

        XVertex(0.5f * sizeX, vAdditiveFadeCentre[screen].y + -0.5f * sizeY, 1.0f);

        XVertex(-0.5f * sizeX, vAdditiveFadeCentre[screen].y + 0.5f * sizeY, 1.0f);

        XVertex(0.5f * sizeX, vAdditiveFadeCentre[screen].y + 0.5f * sizeY, 1.0f);

        XEnd();

        XDisable(X_CLIPPING);
        XEnable(X_DEPTH_TEST);
        XMatrixMode(X_VIEW);
        XPopMatrix();
    }
}

/*
================
RenderAdditiveFade

Adds the fade that has been collected for a screen to its picture
================
*/
void RenderAdditiveFade(u32 screen)
{
    ScreenBlender(MIN(vAdditiveFadeVar[screen].x, 1.0f) * 255.0f, MIN(vAdditiveFadeVar[screen].y, 1.0f) * 255.0f,
            MIN(vAdditiveFadeVar[screen].z, 1.0f) * 255.0f, MIN(vAdditiveFadeVar[screen].w, 1.0f) * 255.0f,
            X_BLEND_ADDITIVE, screen);
}

/*
================
ResetAdditiveFade

Clears the fade of a screen
================
*/
void ResetAdditiveFade(u32 screen)
{
    vAdditiveFadeVar[screen].x = 0.0f;
    vAdditiveFadeVar[screen].y = 0.0f;
    vAdditiveFadeVar[screen].z = 0.0f;
    vAdditiveFadeVar[screen].w = 0.0f;
}

/*
================
AdditiveFadePp

Adds a colour to the fade of a screen
================
*/
void AdditiveFadePp(f32 red, f32 green, f32 blue, f32 alpha, u32 screen)
{
    vAdditiveFadeVar[screen].x += red;
    vAdditiveFadeVar[screen].y += green;
    vAdditiveFadeVar[screen].z += blue;
    vAdditiveFadeVar[screen].w += alpha;
}

/*
================
Dazzle

Brightens the whole screen for a light at pvPos, unless it is behind the camera
================
*/
void Dazzle(f32 intensity, sVec4 *pColour, sVec3 *pvPos, eZFadeMode intensityFade)
{
    sMat43 viewMat;
    sVec3 vCenter;
    f32 I;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    Vec3_MulMat43(&vCenter, pvPos, &viewMat);

    if (vCenter.z > 0.0f) {
        switch (intensityFade) {
        case NONE:
            I = intensity;
            break;
        case INV_Z:
            I = intensity / vCenter.z;
            break;
        case INV_SQRT_Z:
            I = intensity / sqrtf(vCenter.z);
            break;
        }

        if (I > 1.0f / 256.0f) {
            AdditiveFadePp(I * pColour->x, I * pColour->y, I * pColour->z, I * pColour->w, gWorldRender.cameraNum);
        }
    }
}

/*
================
DrawStripGlow2DPp

Draws a glowing strip between two points of the plane at distance 1 from the camera. It is made of two halves along its axis and reaches beyond both
ends
================
*/
void DrawStripGlow2DPp(sVec2 *pvNodePos0, sVec2 *pvNodePos1, f32 intensity0, f32 intensity1, f32 radius0, f32 radius1, sXTexture *pTexture)
{
    sVec2 vSegment;
    sVec2 vNormal;
    sVec2 vRadius0;
    sVec2 vRadius1;
    u8 intensity;

    Vec2_Sub(&vSegment, pvNodePos1, pvNodePos0);
    vNormal.x = vSegment.y;
    vNormal.y = -vSegment.x;
    Vec2_Normalise(&vNormal);

    Vec2_Copy(&vRadius0, &vNormal);
    Vec2_Scale(&vRadius0, radius0);
    Vec2_Copy(&vRadius1, &vNormal);
    Vec2_Scale(&vRadius1, radius1);

    XMatrixMode(X_VIEW);

    XPushMatrix();
    XLoadIdentity();

    XEnable(X_CLIPPING);
    XSetTexture(0, pTexture);
    XDepthMask(false);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);
    XDisable(X_DEPTH_TEST);
    XDisable(X_CULL_FACE);
    XDisable(X_LIGHTING);

    // one side of the strip
    XBegin(X_TRIANGLE_STRIP);

    intensity = (u8) (MIN(intensity0, 1.0f) * 255.0f);
    XColor(intensity, intensity, intensity, 255);

    XTexCoord(0, 0.0f, 0.5f);
    XVertex(pvNodePos0->x + vRadius0.y, pvNodePos0->y - vRadius0.x, 1.0f);

    XTexCoord(0, 0.0f, 1.0f);
    XVertex(pvNodePos0->x + vRadius0.x + vRadius0.y, pvNodePos0->y + vRadius0.y - vRadius0.x, 1.0f);

    XTexCoord(0, 0.5f, 0.5f);
    XVertex(pvNodePos0->x, pvNodePos0->y, 1.0f);

    XTexCoord(0, 0.5f, 1.0f);
    XVertex(pvNodePos0->x + vRadius0.x, pvNodePos0->y + vRadius0.y, 1.0f);

    intensity = (u8) (MIN(intensity1, 1.0f) * 255.0f);
    XColor(intensity, intensity, intensity, 255);

    XTexCoord(0, 0.5f, 0.5f);
    XVertex(pvNodePos1->x, pvNodePos1->y, 1.0f);

    XTexCoord(0, 0.5f, 1.0f);
    XVertex(pvNodePos1->x + vRadius1.x, pvNodePos1->y + vRadius1.y, 1.0f);

    XTexCoord(0, 1.0f, 0.5f);
    XVertex(pvNodePos1->x - vRadius1.y, pvNodePos1->y + vRadius1.x, 1.0f);

    XTexCoord(0, 1.0f, 1.0f);
    XVertex(pvNodePos1->x + vRadius1.x - vRadius1.y, pvNodePos1->y + vRadius1.y + vRadius1.x, 1.0f);

    XEnd();

    // the other side
    XBegin(X_TRIANGLE_STRIP);

    intensity = (u8) (MIN(intensity0, 1.0f) * 255.0f);
    XColor(intensity, intensity, intensity, 255);

    XTexCoord(0, 0.0f, 0.0f);
    XVertex(pvNodePos0->x - vRadius0.x + vRadius0.y, pvNodePos0->y - vRadius0.y - vRadius0.x, 1.0f);

    XTexCoord(0, 0.0f, 0.5f);
    XVertex(pvNodePos0->x + vRadius0.y, pvNodePos0->y - vRadius0.x, 1.0f);

    XTexCoord(0, 0.5f, 0.0f);
    XVertex(pvNodePos0->x - vRadius0.x, pvNodePos0->y - vRadius0.y, 1.0f);

    XTexCoord(0, 0.5f, 0.5f);
    XVertex(pvNodePos0->x, pvNodePos0->y, 1.0f);

    intensity = (u8) (MIN(intensity1, 1.0f) * 255.0f);
    XColor(intensity, intensity, intensity, 255);

    XTexCoord(0, 0.5f, 0.0f);
    XVertex(pvNodePos1->x - vRadius1.x, pvNodePos1->y - vRadius1.y, 1.0f);

    XTexCoord(0, 0.5f, 0.5f);
    XVertex(pvNodePos1->x, pvNodePos1->y, 1.0f);

    XTexCoord(0, 1.0f, 0.0f);
    XVertex(pvNodePos1->x - vRadius1.x - vRadius1.y, pvNodePos1->y - vRadius1.y + vRadius1.x, 1.0f);

    XTexCoord(0, 1.0f, 0.5f);
    XVertex(pvNodePos1->x - vRadius1.y, pvNodePos1->y + vRadius1.x, 1.0f);

    XEnd();

    XEnable(X_DEPTH_TEST);
    XDisable(X_CLIPPING);

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
DrawStripGlow3DPp

Draws a glowing strip between two points of the world, cut off at the near plane
================
*/
void DrawStripGlow3DPp(sVec3 *pvNodePos0, sVec3 *pvNodePos1, f32 radius, eZFadeMode radiusFade, f32 intensity, eZFadeMode intensityFade,
        sXTexture *pTexture)
{
    f32 nearPlaneZ = 1.0f;
    f32 invZ0;
    f32 invZ1;
    sMat43 viewMat;
    sVec3 vNodeViewerSpace0;
    sVec3 vNodeViewerSpace1;
    sVec2 vNode2D0;
    sVec2 vNode2D1;
    f32 radius0;
    f32 radius1;
    f32 intensity0;
    f32 intensity1;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    Vec3_MulMat43(&vNodeViewerSpace0, pvNodePos0, &viewMat);
    Vec3_MulMat43(&vNodeViewerSpace1, pvNodePos1, &viewMat);

    // cut the strip off at the near plane
    if (vNodeViewerSpace0.z > nearPlaneZ) {
        if (vNodeViewerSpace1.z < nearPlaneZ) {
            f32 fCut = (nearPlaneZ - vNodeViewerSpace1.z) / (vNodeViewerSpace0.z - vNodeViewerSpace1.z);

            vNodeViewerSpace1.x = (1.0f - fCut) * vNodeViewerSpace1.x + fCut * vNodeViewerSpace0.x;
            vNodeViewerSpace1.y = (1.0f - fCut) * vNodeViewerSpace1.y + fCut * vNodeViewerSpace0.y;
            vNodeViewerSpace1.z = nearPlaneZ;
        }
    } else if (vNodeViewerSpace1.z > 0.000797f) {
        f32 fCut;

        if (vNodeViewerSpace1.z - vNodeViewerSpace0.z != 0.0f) {
            fCut = (nearPlaneZ - vNodeViewerSpace0.z) / (vNodeViewerSpace1.z - vNodeViewerSpace0.z);
        } else {
            fCut = 1.0f;
        }

        vNodeViewerSpace0.x = (1.0f - fCut) * vNodeViewerSpace0.x + fCut * vNodeViewerSpace1.x;
        vNodeViewerSpace0.y = (1.0f - fCut) * vNodeViewerSpace0.y + fCut * vNodeViewerSpace1.y;
        vNodeViewerSpace0.z = nearPlaneZ;
    } else {
        return;
    }

    invZ0 = 1.0f / vNodeViewerSpace0.z;
    vNode2D0.x = vNodeViewerSpace0.x * invZ0;
    vNode2D0.y = vNodeViewerSpace0.y * invZ0;

    invZ1 = 1.0f / vNodeViewerSpace1.z;
    vNode2D1.x = vNodeViewerSpace1.x * invZ1;
    vNode2D1.y = vNodeViewerSpace1.y * invZ1;

    switch (intensityFade) {
    case INV_Z:
        intensity0 = intensity * invZ0;
        intensity1 = intensity * invZ1;
        break;
    case INV_SQRT_Z:
        intensity0 = intensity * sqrtf(invZ0);
        intensity1 = intensity * sqrtf(invZ1);
        break;
    case NONE:
    default:
        intensity0 = intensity;
        intensity1 = intensity;
        break;
    }

    switch (radiusFade) {
    case INV_Z:
        radius0 = radius * invZ0;
        radius1 = radius * invZ1;
        break;
    case INV_SQRT_Z:
        radius0 = radius * sqrtf(invZ0);
        radius1 = radius * sqrtf(invZ1);
        break;
    case NONE:
    default:
        radius0 = radius;
        radius1 = radius;
        break;
    }

    DrawStripGlow2DPp(&vNode2D0, &vNode2D1, intensity0, intensity1, radius0, radius1, pTexture);
}

/*
================
DrawGlowPp

Draws a white glow at a point of the world, over everything in front of it
================
*/
void DrawGlowPp(sVec3 *pvPos, f32 intensity, eZFadeMode intensityFade, f32 radius, eZFadeMode radiusFade, sXTexture *pTexture)
{
    sMat43 viewMat;
    sVec3 vCenter;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);
    XPushMatrix();
    XLoadIdentity();

    Vec3_MulMat43(&vCenter, pvPos, &viewMat);

    if (vCenter.z > 0.0f) {
        u32 I = 0;

        switch (intensityFade) {
        case NONE:
            I = (u8) MIN(intensity * 255.0f, 255.0f);
            break;
        case INV_Z:
            I = (u8) MIN(intensity * 255.0f / vCenter.z, 255.0f);
            break;
        case INV_SQRT_Z:
            I = (u8) MIN(intensity * 255.0f / sqrtf(vCenter.z), 255.0f);
            break;
        }

        switch (radiusFade) {
        case NONE:
            break;
        case INV_Z:
            radius /= vCenter.z;
            break;
        case INV_SQRT_Z:
            radius /= sqrtf(vCenter.z);
            break;
        }

        XEnable(X_CLIPPING);
        XSetTexture(0, pTexture);
        XDepthMask(false);
        XBlendFunc(0, X_BLEND_ADDITIVE);
        XEnable(X_BLEND);
        XDisable(X_DEPTH_TEST);
        XDisable(X_CULL_FACE);

        XBegin(X_TRIANGLE_STRIP);
        XDisable(X_LIGHTING);

        XColor(I, I, I, 255);
        XTexCoord(0, 0.0f, 0.0f);
        XVertex(vCenter.x - radius, vCenter.y - radius, vCenter.z);

        XTexCoord(0, 1.0f, 0.0f);
        XVertex(vCenter.x + radius, vCenter.y - radius, vCenter.z);

        XTexCoord(0, 0.0f, 1.0f);
        XVertex(vCenter.x - radius, vCenter.y + radius, vCenter.z);

        XTexCoord(0, 1.0f, 1.0f);
        XVertex(vCenter.x + radius, vCenter.y + radius, vCenter.z);

        XEnd();

        XEnable(X_DEPTH_TEST);
        XDisable(X_CLIPPING);
    }

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
DrawGlowPpSimple

Draws a coloured glow at a point of the world, hidden by what is in front of it. The vertices are put together in the scratchpad
================
*/
void DrawGlowPpSimple(sVec3 *pvPos, f32 intensity, sVec4 *pColour, f32 radius, eZFadeMode radiusFade, sXTexture *pTexture)
{
    sMat43 viewMat;
    sVec3 vCenter;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);
    XPushMatrix();
    XLoadIdentity();

    Vec3_MulMat43(&vCenter, pvPos, &viewMat);

    if (vCenter.z > 0.0f) {
        u32 I;
        u32 r;
        u32 g;
        u32 b;
        u32 a;
        sVec3 *pXYZs = (sVec3 *) gpScratchpad;
        u8 *pEdges = (u8 *) (pXYZs + 36);
        sVec2 *pUVs = (sVec2 *) (pEdges + 36);
        u32 *pRGBAs = (u32 *) (pUVs + 36);

        I = (u8) MIN(intensity * 255.0f, 255.0f);

        switch (radiusFade) {
        case NONE:
            break;
        case INV_Z:
            radius /= vCenter.z;
            break;
        case INV_SQRT_Z:
            radius /= vCenter.z / sqrtf(vCenter.z);
            break;
        case INV_CUSTOM:
            radius /= vCenter.z * 0.5f;
            break;
        }

        XEnable(X_CLIPPING);
        XSetTexture(0, pTexture);
        XDepthMask(false);
        XBlendFunc(0, X_BLEND_ADDITIVE);
        XEnable(X_BLEND);
        XEnable(X_DEPTH_TEST);
        XDisable(X_CULL_FACE);
        XDisable(X_LIGHTING);

        pXYZs[0].x = pXYZs[2].x = vCenter.x - radius;
        pXYZs[0].y = pXYZs[1].y = vCenter.y - radius;
        pXYZs[1].x = pXYZs[3].x = vCenter.x + radius;
        pXYZs[2].y = pXYZs[3].y = vCenter.y + radius;
        pXYZs[0].z = pXYZs[1].z = pXYZs[2].z = pXYZs[3].z = vCenter.z;

        r = pColour->x * I;
        g = pColour->y * I;
        b = pColour->z * I;
        a = pColour->w * 255.0f;

        I = r + (g << 8) + (b << 16) + (a << 24);

        pRGBAs[0] = pRGBAs[1] = pRGBAs[2] = pRGBAs[3] = I;

        *(u32 *) pEdges = 1;    // four flags at once: 1, 0, 0, 0

        pUVs[0].x = pUVs[0].y = pUVs[1].y = pUVs[2].x = 0.0f;
        pUVs[1].x = pUVs[2].y = pUVs[3].x = pUVs[3].y = 1.0f;

        XVertexPointer((f32 *) pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pUVs, sizeof(sVec2));
        XEdgeFlagPointer((s8 *) pEdges, 1);
        XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

        XDisable(X_CLIPPING);
    }

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
XDrawArraysHack

Draws a triangle strip in pieces of at most 240 vertices. Each piece begins with the last two of the one before
================
*/
void XDrawArraysHack(eXPrimitive prim, s32 first, s32 count)
{
    if (count > 240) {
        XDrawArrays(prim, first, 240);
        XDrawArraysHack(prim, first + 238, count - 238);
    } else {
        XDrawArrays(prim, first, count);
    }
}

/*
================
DrawElectricBolt

Draws a bolt of electricity as a strip that faces the camera. displacements has how far each node lies off the straight line;
they are shifted so that the bolt begins and ends on the line. With a flareIntensity the whole bolt glows as well
================
*/
void DrawElectricBolt(sElectricBoltParameters *pEBP, f32 *displacements, f32 maxAbsDisplacement, f32 flareIntensity)
{
    s32 visresult;
    sVec3 vAABBMin;
    sVec3 vAABBMax;
    int ct = 0;
    int nSegments;
    sVec3 boltDirection;
    sVec3 cameraPos;
    sVec3 pos2Camera;
    sVec3 boltUnitRadius;
    sVec3 boltRadius;
    sVec3 boltStep;
    sVec3 boltRndS;
    f32 distanceToTarget;
    f32 nodeDisplacement = 0.0f;
    u8 nodeI = 0;
    sVec3 nodePos;
    f32 displacementCorrection;
    f32 intensityCorrection;
    sElectricBoltParameters sproutEBP;    // unused in the original as well

    Vec3_Copy(&cameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

    Vec3_Sub(&boltDirection, &pEBP->target, &pEBP->source);
    distanceToTarget = Vec3_Len(&boltDirection);
    Vec3_NormaliseAcc(&boltDirection);

    nSegments = MIN(127, (int) (distanceToTarget / pEBP->segmentLength) + 1);

    if (nSegments <= 0) {
        return;
    }

    Vec3_Sub(&pos2Camera, &cameraPos, &pEBP->source);

    CheatCylinderRadius(&cameraPos, &pEBP->source, &boltDirection, pEBP->radius, &boltRadius);

    Vec3_Copy(&boltUnitRadius, &boltRadius);
    Vec3_Normalise(&boltUnitRadius);

    Vec3_ScaleCopy(&boltStep, &boltDirection, distanceToTarget / nSegments);

    displacementCorrection = (displacements[0] - displacements[nSegments]) / nSegments;
    intensityCorrection = (pEBP->endIntensity - pEBP->startIntensity) / nSegments;

    for (ct = 0; ct < nSegments + 1; ct++) {
        nodeDisplacement = displacements[ct] + ct * displacementCorrection - displacements[0];
        nodeI = (u8) ((pEBP->startIntensity + ct * intensityCorrection) * 255.0f);

        Vec3_ScaleCopy(&boltRndS, &boltUnitRadius, nodeDisplacement);

        aScratchColoursVar[ct * 2].r = aScratchColoursVar[ct * 2 + 1].r = aScratchColoursVar[ct * 2].g = aScratchColoursVar[ct * 2 + 1].g
                = aScratchColoursVar[ct * 2].b = aScratchColoursVar[ct * 2 + 1].b = nodeI;
        aScratchColoursVar[ct * 2].a = aScratchColoursVar[ct * 2 + 1].a = 255;
        aScratchTexCoordsVar[ct * 2].x = aScratchTexCoordsVar[ct * 2].y = aScratchTexCoordsVar[ct * 2 + 1].x = 0.0f;
        aScratchTexCoordsVar[ct * 2 + 1].y = 1.0f;

        Vec3_Add(&nodePos, &pEBP->source, &boltRndS);
        Vec3_ScaleAdd(&nodePos, &boltStep, ct);

        Vec3_Sub(&aScratchVerticesVar[ct * 2], &nodePos, &boltRadius);
        Vec3_Add(&aScratchVerticesVar[ct * 2 + 1], &nodePos, &boltRadius);
    }

    vAABBMin.x = MIN(pEBP->target.x, pEBP->source.x) - boltRadius.x - maxAbsDisplacement * boltUnitRadius.x;
    vAABBMin.y = MIN(pEBP->target.y, pEBP->source.y) - boltRadius.y - maxAbsDisplacement * boltUnitRadius.y;
    vAABBMin.z = MIN(pEBP->target.z, pEBP->source.z) - boltRadius.z - maxAbsDisplacement * boltUnitRadius.z;
    vAABBMax.x = MAX(pEBP->target.x, pEBP->source.x) + boltRadius.x + maxAbsDisplacement * boltUnitRadius.x;
    vAABBMax.y = MAX(pEBP->target.y, pEBP->source.y) + boltRadius.y + maxAbsDisplacement * boltUnitRadius.y;
    vAABBMax.z = MAX(pEBP->target.z, pEBP->source.z) + boltRadius.z + maxAbsDisplacement * boltUnitRadius.z;

    visresult = WorldCullVisibilityAABB(&vAABBMin, &vAABBMax);

    if (visresult) {
        if (visresult == INTERSECTION) {
            XEnable(X_CLIPPING);
        } else if (visresult == ALL_IN) {
            XDisable(X_CLIPPING);
        }

        XDepthMask(false);
        XEnable(X_DEPTH_TEST);
        XDisable(X_CULL_FACE);
        XBlendFunc(0, X_BLEND_ADDITIVE);
        XEnable(X_BLEND);
        XDisable(X_LIGHTING);
        XSetTexture(0, pEBP->pBoltTexture);

        XTexCoordPointer(0, (f32 *) aScratchTexCoordsVar, sizeof(sVec2));
        XColorPointer((u8 *) aScratchColoursVar, sizeof(sVertexColour));
        XEdgeFlagPointer(NULL, 0);
        XVertexPointer((f32 *) aScratchVerticesVar, sizeof(sVec3));

        XDrawArraysHack(X_TRIANGLE_STRIP, 0, nSegments * 2 + 2);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);

        XDisable(X_CLIPPING);
    }

    if (flareIntensity > 0.01f) {
        DrawStripGlow3DPp(&pEBP->source, &pEBP->target, 0.5f, NONE, flareIntensity, INV_SQRT_Z, pEBP->pGlowTexture);
    }
}

/*
================
VeffectTypeElectricArc

Draws one or two bolts from the effect to its target, with a glow at each end and a flash of the screen in the first half second
================
*/
void VeffectTypeElectricArc(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVec3 vAABBMin;
    sVec3 vAABBMax;
    sVec3 tgtDespRel = { 0.0f, -0.5f, 0.0f };
    sVec3 tgtBoxXRel = { 0.5f, 0.0f, 0.0f };
    sVec3 tgtBoxYRel = { 0.0f, 1.0f, 0.0f };
    sVec3 tgtBoxZRel = { 0.0f, 0.0f, 3.0f };
    sVec3 tgtDesp;
    sVec3 tgtBoxX;
    sVec3 tgtBoxY;
    sVec3 tgtBoxZ;
    int i = 0;
    sVec3 arcDirection;
    f32 ttg;
    sVec3 ttgVec;
    f32 *brws0;
    f32 *brws;
    sElectricBoltParameters eBP;

    ttg = MIN(pVeffect->currentTime + pVeffect->currentTime, 1.0f);

    brws0 = (f32 *) gpScratchpad;
    brws = brws0 + 256;

    Vec3_MulMat(&tgtDesp, &tgtDespRel, &pVeffect->matTarget);
    Vec3_MulMat(&tgtBoxX, &tgtBoxXRel, &pVeffect->matTarget);
    Vec3_MulMat(&tgtBoxY, &tgtBoxYRel, &pVeffect->matTarget);
    Vec3_MulMat(&tgtBoxZ, &tgtBoxZRel, &pVeffect->matTarget);

    // ttgVec is just posTarget
    Vec3_Sub(&ttgVec, &pVeffect->posTarget, &pVeffect->pos);

    Vec3_AddEq(&ttgVec, &pVeffect->pos);

    Vec3_Sub(&arcDirection, &ttgVec, &pVeffect->pos);
    Vec3_Len(&arcDirection);    // the result isn't used
    Vec3_NormaliseAcc(&arcDirection);

    Vec3_Copy(&eBP.source, &pVeffect->pos);
    Vec3_Copy(&eBP.target, &ttgVec);
    Vec3_AddEq(&eBP.target, &tgtDesp);

    Vec3_Copy(&eBP.targetBoxX, &tgtBoxX);
    Vec3_Copy(&eBP.targetBoxY, &tgtBoxY);
    Vec3_Copy(&eBP.targetBoxZ, &tgtBoxZ);

    vAABBMin.x = MIN(eBP.target.x, eBP.source.x) - fabsf(tgtBoxX.x) * 0.5f - fabsf(tgtBoxY.x) * 0.5f - fabsf(tgtBoxZ.x) * 0.5f - 2.0f;
    vAABBMin.y = MIN(eBP.target.y, eBP.source.y) - fabsf(tgtBoxX.y) * 0.5f - fabsf(tgtBoxY.y) * 0.5f - fabsf(tgtBoxZ.y) * 0.5f - 2.0f;
    vAABBMin.z = MIN(eBP.target.z, eBP.source.z) - fabsf(tgtBoxX.z) * 0.5f - fabsf(tgtBoxY.z) * 0.5f - fabsf(tgtBoxZ.z) * 0.5f - 2.0f;

    vAABBMax.x = MAX(eBP.target.x, eBP.source.x) + fabsf(tgtBoxX.x) * 0.5f + fabsf(tgtBoxY.x) * 0.5f + fabsf(tgtBoxZ.x) * 0.5f + 2.0f;
    vAABBMax.y = MAX(eBP.target.y, eBP.source.y) + fabsf(tgtBoxX.y) * 0.5f + fabsf(tgtBoxY.y) * 0.5f + fabsf(tgtBoxZ.y) * 0.5f + 2.0f;
    vAABBMax.z = MAX(eBP.target.z, eBP.source.z) + fabsf(tgtBoxX.z) * 0.5f + fabsf(tgtBoxY.z) * 0.5f + fabsf(tgtBoxZ.z) * 0.5f + 2.0f;

    if (!WorldCullVisibilityAABB(&vAABBMin, &vAABBMax)) {
        return;
    }

    eBP.radius = 0.25f;
    eBP.segmentLength = 0.125f;
    eBP.startIntensity = 0.75f;
    eBP.endIntensity = 0.45f;

    eBP.maxSprouts = 5;
    eBP.sproutRadiusFactor = 0.95f;
    eBP.sproutSegmentLengthFactor = 0.75f;
    eBP.sproutIntensityFactor = 0.5f;
    eBP.pBoltTexture = pVeffect->pXTX[0];
    eBP.pGlowTexture = pVeffect->pXTX[2];

    brws0[0] = brws0[1] = 0.0f;
    MidPointFractalize(brws0, brws0, 2, 0.5f, 0.5f, 3);

    for (i = 0; i < 16; i++) {
        brws0[i] = sinf(i * 0.25f + pVeffect->currentTime * 6.0f + brws0[i]) * 0.75f + brws0[i];
    }

    MidPointFractalize(brws, brws0, 16, 0.03125f, 0.5f, 5);
    DrawElectricBolt(&eBP, brws, 2.5f, 1.0f);

    if (pVeffect->numTextures >= 5) {
        brws0[0] = brws0[1] = 0.0f;
        MidPointFractalize(brws0, brws0, 2, 0.5f, 0.5f, 3);

        for (i = 0; i < 16; i++) {
            brws0[i] = sinf(i * 0.25f + 1.6f + pVeffect->currentTime * 6.0f + brws0[i]) * 0.75f + brws0[i];
        }

        MidPointFractalize(brws, brws0, 16, 0.03125f, 0.5f, 5);

        eBP.segmentLength = 0.0625f;
        eBP.startIntensity = 0.65f;
        eBP.endIntensity = 0.45f;

        eBP.maxSprouts = 0;
        eBP.sproutRadiusFactor = 0.0f;
        eBP.sproutSegmentLengthFactor = 0.0f;
        eBP.sproutIntensityFactor = 0.0f;
        eBP.pBoltTexture = pVeffect->pXTX[0];
        eBP.pGlowTexture = pVeffect->pXTX[2];
        DrawElectricBolt(&eBP, brws, 2.0f, 0.0f);
    }

    if (pVeffect->misc2 == 0.0f) {
        DrawGlowPp(&pVeffect->pos, 4.0f, NONE, 0.4f, INV_Z, pVeffect->pXTX[1]);
    }

    DrawGlowPp(&eBP.target, 0.1f, NONE, 4.0f, INV_Z, pVeffect->pXTX[1]);

    if (ttg < 1.0f) {
        f32 fadeIntensity = 1.0f - sqrtf(sqrtf(ttg));

        AdditiveFadePp(fadeIntensity, fadeIntensity, fadeIntensity, fadeIntensity, gWorldRender.cameraNum);
    }
}

/*
================
VeffectTypeSpecialTrail

Draws a trail: a strip through its nodes that changes its width and fades with the age of each node
================
*/
void VeffectTypeSpecialTrail(sVeffect *pVeffect, sMat43 *pViewMat)
{
    s32 visresult;
    s32 temp;
    f32 maxWidth;
    sVec3 vAABBMin;
    sVec3 vAABBMax;
    sVeffectTrail *pRTRes = pVeffect->pMiscInfo;
    sTrailRT *trailRT = pVeffect->pRunTime;

    maxWidth = MAX(pRTRes->startWidth, pRTRes->endWidth);

    vAABBMin.x = trailRT->vAABBMin.x - maxWidth;
    vAABBMin.y = trailRT->vAABBMin.y - maxWidth;
    vAABBMin.z = trailRT->vAABBMin.z - maxWidth;

    vAABBMax.x = trailRT->vAABBMax.x + maxWidth;
    vAABBMax.y = trailRT->vAABBMax.y + maxWidth;
    vAABBMax.z = trailRT->vAABBMax.z + maxWidth;

    visresult = WorldCullVisibilityAABB(&vAABBMin, &vAABBMax);

    if (visresult) {
        unsigned int ct = 0;
        sVec3 cameraPos;
        sVec3 radiusVec;
        f32 nodeAge = 0.0f;
        f32 sizeFade;
        f32 alphaFade;
        f32 engineLightI;
        f32 invNodeLifeTime = 1.0f / pRTRes->nodeLifeTime;
        sVec3 *pNodePos;

        if (trailRT->nodeCount < 2) {
            return;
        }

        Vec3_Copy(&cameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

        for (ct = 0; ct < trailRT->nodeCount; ct++) {
            pNodePos = &trailRT->nodes[ct].pos;

            nodeAge = pVeffect->currentTime - trailRT->nodes[ct].spawnTime;

            if (nodeAge < pRTRes->nodeLifeTime) {
                sizeFade = nodeAge * invNodeLifeTime;
            } else {
                sizeFade = 1.0f;
            }

            switch (pRTRes->type) {
            case CYLINDER:
                CheatCylinderRadius(&cameraPos, pNodePos, &trailRT->nodes[ct].direction,
                        (pRTRes->endWidth - pRTRes->startWidth) * sizeFade + pRTRes->startWidth, &radiusVec);
                break;
            case XPIRAL:
                HzRotatedRadius(&trailRT->nodes[ct].direction, trailRT->nodes[ct].spawnTime * 32.0f, &radiusVec);
                Vec3_Scale(&radiusVec, (pRTRes->endWidth - pRTRes->startWidth) * sizeFade + pRTRes->startWidth);
                break;
            case PLANAR: {
                sVec3 vNorm = { 0.0f, 0.0f, 0.0f };

                if (ct) {
                    Vec3_Sub(&vNorm, &trailRT->nodes[ct].pos, &trailRT->nodes[ct - 1].pos);
                } else {
                    Vec3_Sub(&vNorm, &trailRT->nodes[1].pos, &trailRT->nodes[0].pos);
                }

                Vec3_Cross(&radiusVec, &vNorm, &trailRT->nodes[ct].direction);
                Vec3_Normalise(&radiusVec);
                Vec3_Scale(&radiusVec, (pRTRes->endWidth - pRTRes->startWidth) * sizeFade + pRTRes->startWidth);
                break;
            }
            }

            if (ct == trailRT->nodeCount - 1) {
                alphaFade = 0.0f;
            } else if (pRTRes->intensityRamp) {
                alphaFade = GetFloat32RampValue(nodeAge * invNodeLifeTime, pRTRes->intensityRamp) * trailRT->nodes[ct].intensity;
            } else {
                alphaFade = MIN((2.0f - 2.0f * sqrtf(sizeFade)) * trailRT->nodes[ct].intensity, 1.0f);
            }

            if (nodeAge > 0.0f) {
                engineLightI = pRTRes->engineLight / (nodeAge * nodeAge);
                engineLightI = MIN(engineLightI, 0.6f);
            } else {
                engineLightI = 0.0f;
            }

            temp = ct * 2;    // the first of the node's two vertices

            if (pRTRes->blendFunction == X_BLEND_ADDITIVE) {
                if (ct == 0) {
                    aScratchColoursVar[temp].r = aScratchColoursVar[temp + 1].r = (u8) (alphaFade * 255.0f);
                    aScratchColoursVar[temp].g = aScratchColoursVar[temp + 1].g = (u8) (alphaFade * 255.0f);
                    aScratchColoursVar[temp].b = aScratchColoursVar[temp + 1].b = (u8) (alphaFade * 255.0f);
                } else {
                    aScratchColoursVar[temp].r = aScratchColoursVar[temp + 1].r = (u8) (pRTRes->r * alphaFade);
                    aScratchColoursVar[temp].g = aScratchColoursVar[temp + 1].g = (u8) (pRTRes->g * alphaFade);
                    aScratchColoursVar[temp].b = aScratchColoursVar[temp + 1].b = (u8) (pRTRes->b * alphaFade);
                }
            } else {
                aScratchColoursVar[temp].r = aScratchColoursVar[temp + 1].r = (u8) (pRTRes->r * engineLightI) + 100;
                aScratchColoursVar[temp].g = aScratchColoursVar[temp + 1].g = (u8) (pRTRes->g * engineLightI) + 100;
                aScratchColoursVar[temp].b = aScratchColoursVar[temp + 1].b = (u8) (pRTRes->b * engineLightI) + 100;
                aScratchColoursVar[temp].a = aScratchColoursVar[temp + 1].a = (u8) (alphaFade * 255.0f);
            }

            if (pRTRes->blendFunction == X_BLEND_ADDITIVE) {
                if (ct == 0) {
                    aScratchTexCoordsVar[temp].y = 0.0f;
                    aScratchTexCoordsVar[temp + 1].y = 0.0f;
                } else {
                    aScratchTexCoordsVar[temp].y = (f32) (ct % 8) / 7.0f + 0.5f;
                    aScratchTexCoordsVar[temp + 1].y = (f32) (ct % 8) / 7.0f + 0.5f;
                }
            } else {
                aScratchTexCoordsVar[temp].y = (f32) (ct % 8) / 7.0f;
                aScratchTexCoordsVar[temp + 1].y = (f32) (ct % 8) / 7.0f;
            }

            aScratchTexCoordsVar[temp].x = 0.0f;
            aScratchTexCoordsVar[temp + 1].x = 1.0f;

            Vec3_Sub(&aScratchVerticesVar[temp], pNodePos, &radiusVec);
            Vec3_Add(&aScratchVerticesVar[temp + 1], pNodePos, &radiusVec);
        }

        if (visresult == INTERSECTION) {
            XEnable(X_CLIPPING);
        } else if (visresult == ALL_IN) {
            XDisable(X_CLIPPING);
        }

        XDepthOffset(0.0f);
        XDepthMask(false);
        XEnable(X_BLEND);
        XBlendFunc(0, pRTRes->blendFunction);
        XSetTexture(0, pVeffect->pXTX[0]);
        XSetTexture(1, NULL);
        XSetTexture(2, NULL);
        XSetTexture(3, NULL);
        XTexClamp(X_CLAMP_REPEAT);
        XDisable(X_LIGHTING);

        XTexCoordPointer(0, (f32 *) aScratchTexCoordsVar, sizeof(sVec2));
        XColorPointer((u8 *) aScratchColoursVar, sizeof(sVertexColour));
        XEdgeFlagPointer(NULL, 0);
        XVertexPointer((f32 *) aScratchVerticesVar, sizeof(sVec3));

        XNormalPointer(NULL, 0);

        XDrawArraysHack(X_TRIANGLE_STRIP, 0, trailRT->nodeCount * 2);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);

        XDepthOffset(0.0f);

        XDisable(X_CLIPPING);
    }
}

/*
================
TrailPurgeOldNodes

Drops the nodes that are older than nodeLifeTime
================
*/
void TrailPurgeOldNodes(sVeffect *pVeffect)
{
    sVeffectTrail *pRTRes = pVeffect->pMiscInfo;
    sTrailRT *trailRT = pVeffect->pRunTime;

    while (trailRT->nodeCount > 0
            && trailRT->nodes[trailRT->nodeCount - 1].spawnTime < pVeffect->currentTime - pRTRes->nodeLifeTime) {
        trailRT->nodeCount--;
    }
}

/*
================
TrailRTAddNode

Puts a new node at the head of the trail and enlarges the trail's box. When the trail is full the oldest node goes
================
*/
void TrailRTAddNode(sVeffect *pVeffect, sVec3 *pPos, sVec3 *pDirection, f32 intensity, f32 spawnTime, sTrailRT *trailRT, u32 maxNodeCount)
{
    int ct;
    sVeffectTrail *pRTRes = pVeffect->pMiscInfo;

    if (trailRT->nodeCount) {
        trailRT->vAABBMin.x = MIN(pPos->x, trailRT->vAABBMin.x);
        trailRT->vAABBMin.y = MIN(pPos->y, trailRT->vAABBMin.y);
        trailRT->vAABBMin.z = MIN(pPos->z, trailRT->vAABBMin.z);

        trailRT->vAABBMax.x = MAX(pPos->x, trailRT->vAABBMax.x);
        trailRT->vAABBMax.y = MAX(pPos->y, trailRT->vAABBMax.y);
        trailRT->vAABBMax.z = MAX(pPos->z, trailRT->vAABBMax.z);
    } else {
        trailRT->vAABBMin.x = pPos->x;
        trailRT->vAABBMin.y = pPos->y;
        trailRT->vAABBMin.z = pPos->z;

        trailRT->vAABBMax.x = pPos->x;
        trailRT->vAABBMax.y = pPos->y;
        trailRT->vAABBMax.z = pPos->z;
    }

    if (trailRT->nodeCount >= maxNodeCount) {
        trailRT->nodeCount--;
    }

    trailRT->nodeCount++;
    for (ct = trailRT->nodeCount - 1; ct > 0; ct--) {
        Vec3_Copy(&trailRT->nodes[ct].pos, &trailRT->nodes[ct - 1].pos);
        Vec3_Copy(&trailRT->nodes[ct].direction, &trailRT->nodes[ct - 1].direction);
        trailRT->nodes[ct].spawnTime = trailRT->nodes[ct - 1].spawnTime;
        trailRT->nodes[ct].intensity = trailRT->nodes[ct - 1].intensity;
    }

    Vec3_Copy(&trailRT->nodes[0].pos, pPos);
    if (pRTRes->type == CYLINDER && trailRT->nodeCount > 1) {
        Vec3_Sub(&trailRT->nodes[0].direction, &trailRT->nodes[0].pos, &trailRT->nodes[1].pos);
        Vec3_Normalise(&trailRT->nodes[0].direction);
    } else {
        Vec3_Copy(&trailRT->nodes[0].direction, pDirection);
    }

    trailRT->nodes[0].spawnTime = spawnTime;
    trailRT->nodes[0].intensity = intensity;
}

/*
================
DirectionCmp

Whether two directions agree. threshold is the smallest cosine of the angle between them. Opposite directions agree as well
================
*/
int DirectionCmp(sVec3 *pD0, sVec3 *pD1, f32 threshold)
{
    f32 dot = Vec3_Dot(pD0, pD1);
    f32 d02 = Vec3_Dot(pD0, pD0);
    f32 d12 = Vec3_Dot(pD1, pD1);

    return dot * dot >= threshold * threshold * d02 * d12;
}

/*
================
TrailProcessPosition

Lets the trail follow the effect: the head moves along, or gets a new node behind it when the direction changes or nodeTime is over
================
*/
void TrailProcessPosition(sVeffect *pVeffect, sTrailRT *trailRT, f32 nodeTime, u32 maxNodeCount)
{
    sVec3 *pPos = &pVeffect->pos;
    sVec3 *pDirection = &pVeffect->norm;
    f32 intensity = pVeffect->misc;
    f32 spawnTime = pVeffect->currentTime;

    if (trailRT->nodeCount < 2) {
        TrailRTAddNode(pVeffect, pPos, pDirection, intensity, spawnTime, trailRT, maxNodeCount);
    } else {
        if (Vec3_Distance(&trailRT->nodes[0].pos, pPos) > 0.01f) {
            if (DirectionCmp(&trailRT->nodes[0].direction, pDirection, 0.99f)) {
                if (spawnTime - trailRT->nodes[0].spawnTime < nodeTime) {
                    Vec3_Copy(&trailRT->nodes[0].pos, pPos);
                    Vec3_Copy(&trailRT->nodes[0].direction, pDirection);
                    trailRT->nodes[0].intensity = intensity;
                } else {
                    TrailRTAddNode(pVeffect, pPos, pDirection, intensity, spawnTime, trailRT, maxNodeCount);
                }
            } else {
                TrailRTAddNode(pVeffect, pPos, pDirection, intensity, spawnTime, trailRT, maxNodeCount);
            }
        }
    }
}

/*
================
VeffectTypeSpecialTrailUpdate

Updates a trail. With stopMode 2 it gets no more nodes, and the effect ends with the last one
================
*/
void VeffectTypeSpecialTrailUpdate(sVeffect *pVeffect, f32 timeDelta)
{
    sVeffectTrail *pRTRes = pVeffect->pMiscInfo;
    sTrailRT *trailRT = pVeffect->pRunTime;

    TrailPurgeOldNodes(pVeffect);

    if (pVeffect->stopMode != 2) {
        switch (pRTRes->type) {
        case XPIRAL:
            TrailProcessPosition(pVeffect, trailRT, 0.01f, pRTRes->maxNodeCount);
            break;
        case CYLINDER:
        case PLANAR:
            TrailProcessPosition(pVeffect, trailRT, 0.025f, pRTRes->maxNodeCount);
            break;
        }
    } else {
        if (trailRT->nodeCount == 0) {
            pVeffect->stopMode = 0;
            VeffectRemove(pVeffect);
        }
    }
}

/*
================
VeffectTypeFlare

Draws a flare: a glow whose size and brightness may follow ramps over the time, and which dazzles
================
*/
void VeffectTypeFlare(sVeffect *pVeffect, sMat43 *pViewMat)
{
    f32 intensity;
    f32 radius;
    sVeffectFlare *pFlare = pVeffect->pMiscInfo;
    f32 time = pVeffect->currentTime;

    if (pVeffect->repeater > 0.0f) {
        time = fmodf(time, pVeffect->repeater);
    }

    if (pFlare->intensityRamp) {
        intensity = GetFloat32RampValue(time, pFlare->intensityRamp);
    } else {
        intensity = pVeffect->misc;
    }

    if (pFlare->radiusRamp) {
        radius = GetFloat32RampValue(time, pFlare->radiusRamp);
    } else {
        radius = pVeffect->misc2;
    }

    DrawGlowPp(&pVeffect->pos, intensity, pFlare->intensityFadeMode, radius, pFlare->radiusFadeMode, pVeffect->pXTX[0]);

    Dazzle(GetFloat32RampValue(time, pFlare->dazzleIntensityRamp), &pFlare->dazzleColour, &pVeffect->pos, pFlare->dazzleIntensityFadeMode);
}

/*
================
VeffectTypeFlareSimple

Draws a flare as a single coloured glow, with the brightness misc and the size misc2
================
*/
void VeffectTypeFlareSimple(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVeffectFlareSimple *pFlare = pVeffect->pMiscInfo;

    DrawGlowPpSimple(&pVeffect->pos, pVeffect->misc, &pFlare->colour, pVeffect->misc2 * pFlare->radius, pFlare->radiusFadeMode, pVeffect->pXTX[0]);
}

/*
================
DrawEllipticShockWave

Draws a shock wave as an ellipsoid, brightest at its poles, with a glowing strip through its middle.
From inside it the wave isn't drawn; it brightens the screen instead
================
*/
void DrawEllipticShockWave(sVec3 *pvCenter, f32 xRadius, f32 yRadius, int nHzSegments, int nVtSegments, f32 intensity, sXTexture *pTexture,
        f32 sZoom, f32 tZoom, sXTexture *pGlowTexture)
{
    s32 visresult;
    f32 maxRadius = MAX(yRadius, xRadius);
    sVec3 vAABBMin;
    sVec3 vAABBMax;

    vAABBMin.x = pvCenter->x - maxRadius;
    vAABBMin.y = pvCenter->y - maxRadius;
    vAABBMin.z = pvCenter->z - maxRadius;

    vAABBMax.x = pvCenter->x + maxRadius;
    vAABBMax.y = pvCenter->y + maxRadius;
    vAABBMax.z = pvCenter->z + maxRadius;

    visresult = WorldCullVisibilityAABB(&vAABBMin, &vAABBMax);

    if (visresult) {
        int i;
        int j;
        f32 distance;
        sMat43 viewMat;
        sVec3 vCenterRel;

        XMatrixMode(X_VIEW);
        XGetMatrix43(&viewMat);
        XPushMatrix();
        XLoadIdentity();

        Vec3_MulMat43(&vCenterRel, pvCenter, &viewMat);
        distance = Vec3_Len(&vCenterRel);

        XTranslate(vCenterRel.x, vCenterRel.y, vCenterRel.z);

        if (visresult == INTERSECTION) {
            XEnable(X_CLIPPING);
        } else if (visresult == ALL_IN) {
            XDisable(X_CLIPPING);
        }

        XDepthMask(false);
        XDisable(X_CULL_FACE);
        XDisable(X_FOG);

        XEnable(X_BLEND);
        XBlendFunc(0, X_BLEND_ADDITIVE);
        XDisable(X_LIGHTING);

        XSetTexture(0, pTexture);

        if (xRadius <= distance) {
            XBegin(X_TRIANGLE_STRIP);

            for (i = 0; i < nVtSegments; i++) {
                f32 a0;
                f32 a1;
                f32 gradient0;
                f32 gradient1;
                f32 xRadius0;
                f32 xRadius1;
                u8 I0;
                u8 I1;
                sVec3 vVtx0;
                sVec3 vVtx1;

                a0 = ((f32) i / nVtSegments - 0.5f) * PI;
                a1 = (((f32) i + 1.0f) / nVtSegments - 0.5f) * PI;

                gradient0 = MAX(fabsf(a0) * 2.0f / PI, 0.0f);
                gradient1 = MAX(fabsf(a1) * 2.0f / PI, 0.0f);

                xRadius0 = xRadius * cosf(a0);
                xRadius1 = xRadius * cosf(a1);

                I0 = (u8) MIN(255.0f * intensity * gradient0, 255.0f);
                I1 = (u8) MIN(255.0f * intensity * gradient1, 255.0f);

                vVtx0.y = yRadius * sinf(a0);
                vVtx1.y = yRadius * sinf(a1);

                if (I0 > 1 || I1 > 1) {
                    for (j = 0; j < nHzSegments + 1; j++) {
                        f32 b;

                        b = (f32) j * 2.0f / nHzSegments * PI;

                        vVtx1.x = xRadius1 * cosf(b);
                        vVtx1.z = xRadius1 * sinf(b);

                        XColor(I1, I1, I1, 255);
                        XTexCoord(0, sZoom * b / (2.0f * PI), tZoom * a1 / PI);
                        XVertex(vVtx1.x, vVtx1.y, vVtx1.z);

                        vVtx0.x = xRadius0 * cosf(b);
                        vVtx0.z = xRadius0 * sinf(b);

                        XTexCoord(0, sZoom * b / (2.0f * PI), tZoom * a0 / PI);
                        XColor(I0, I0, I0, 255);
                        XVertex(vVtx0.x, vVtx0.y, vVtx0.z);
                    }
                }
            }

            XEnd();

            {
                sVec3 l;
                sVec3 r;
                f32 glowXRadius;
                f32 glowYRadius;

                Vec3_Copy(&l, &vCenterRel);
                Vec3_Copy(&r, &vCenterRel);

                glowXRadius = 2.0f * xRadius * distance / sqrtf(distance * distance - xRadius * xRadius);
                glowYRadius = 64.0f * yRadius * distance / sqrtf(distance * distance - xRadius * xRadius);

                l.x -= glowXRadius;
                r.x += glowXRadius;

                DrawStripGlow3DPp(&l, &r, glowYRadius, INV_Z, (f32) pow(intensity, 1.0f / 64.0f) * 0.35f, NONE, pGlowTexture);
            }
        }

        if (distance < xRadius) {
            f32 partialIntensity = 0.0f;

            if (vCenterRel.z > 0.0f) {
                partialIntensity = 0.5f * intensity * (distance + xRadius) / xRadius;
            } else {
                partialIntensity = 0.5f * intensity * (xRadius - distance) / xRadius;
            }

            AdditiveFadePp(partialIntensity, partialIntensity * 0.8f, partialIntensity * 0.7f, partialIntensity, gWorldRender.cameraNum);
        }

        XDisable(X_CLIPPING);

        XMatrixMode(X_VIEW);
        XPopMatrix();
    }
}

/*
================
VeffectTypeShockWave

Draws three shock waves that start one after the other and grow with the square of the time, and the glow of the explosion
================
*/
void VeffectTypeShockWave(sVeffect *pVeffect, sMat43 *pViewMat)
{
    f32 time;
    f32 radius;
    f32 radiusY;

    time = pVeffect->currentTime;
    radius = time * 300.0f * time;
    radiusY = time * 8.0f;

    if (time > 0.0f && time < 6.0f) {
        DrawEllipticShockWave(&pVeffect->pos, radius, radiusY, 16, 16, 8.0f / radius * MAX(6.0f - time, 0.0f), pVeffect->pXTX[0], 8.0f, 1.0f,
                pVeffect->pXTX[1]);
    }

    time = pVeffect->currentTime - 0.1f;
    radius = time * 250.0f * time;
    radiusY = time * 8.0f;

    if (time > 0.0f && time < 6.0f) {
        DrawEllipticShockWave(&pVeffect->pos, radius, radiusY, 16, 16, 8.0f / radius * MAX(6.0f - time, 0.0f), pVeffect->pXTX[0], 8.0f, 1.0f,
                pVeffect->pXTX[1]);
    }

    time = pVeffect->currentTime - 0.5f;
    radius = time * 750.0f * time;
    radiusY = fabsf(time) * 8.0f;

    if (time > 0.0f && time < 6.0f) {
        DrawEllipticShockWave(&pVeffect->pos, radius, radiusY, 32, 32, MAX(2.0f - time, 0.0f), pVeffect->pXTX[0], 8.0f, 1.0f, pVeffect->pXTX[1]);
    }

    time = pVeffect->currentTime;

    DrawGlowPp(&pVeffect->pos, MAX(1.0f - time, 0.0f) * 8.0f, INV_SQRT_Z, 4.0f, INV_SQRT_Z, pVeffect->pXTX[2]);
}

/*
================
DrawRingShockWave

Draws a flat ring around pvNormal, from radius1 to radius2
================
*/
void DrawRingShockWave(sVec3 *pvCenter, sVec3 *pvNormal, f32 radius1, f32 radius2, int nSegments, f32 intensity, sXTexture *pTexture,
        f32 sZoom, f32 phase)
{
    s32 visresult;
    sVec3 vAABBMin;
    sVec3 vAABBMax;
    sVec3 vXRadius = { 1.0f, 0.0f, 0.0f };
    sVec3 vYRadius = { 0.0f, 0.0f, 1.0f };
    sVec3 vVtx1;
    sVec3 vVtx2;

    vAABBMin.x = pvCenter->x - radius2;
    vAABBMin.y = pvCenter->y - radius2;
    vAABBMin.z = pvCenter->z - radius2;

    vAABBMax.x = pvCenter->x + radius2;
    vAABBMax.y = pvCenter->y + radius2;
    vAABBMax.z = pvCenter->z + radius2;

    visresult = WorldCullVisibilityAABB(&vAABBMin, &vAABBMax);

    if (visresult) {
        int i;
        u8 I1 = (u8) MIN(intensity * 255.0f, 255.0f);
        u8 I2 = (u8) MIN(intensity * 255.0f, 255.0f);

        if (fabsf(pvNormal->y) < 1.0f - 0.000797f) {
            Vec3_Cross(&vXRadius, pvNormal, &vYRadius);
            Vec3_Normalise(&vXRadius);
            Vec3_Cross(&vYRadius, pvNormal, &vXRadius);
        }

        if (visresult == INTERSECTION) {
            XEnable(X_CLIPPING);
        } else if (visresult == ALL_IN) {
            XDisable(X_CLIPPING);
        }

        XDepthMask(false);
        XDisable(X_DEPTH_TEST);
        XDisable(X_CULL_FACE);
        XDisable(X_FOG);

        XEnable(X_BLEND);
        XDisable(X_LIGHTING);
        XBlendFunc(0, X_BLEND_ADDITIVE);

        XSetTexture(0, pTexture);

        XBegin(X_TRIANGLE_STRIP);

        for (i = 0; i < nSegments + 1; i++) {
            f32 b;
            float cosb;
            float sinb;

            b = (f32) i * 2.0f / nSegments * PI;
            cosb = cosf(b);
            sinb = sinf(b);

            Vec3_Copy(&vVtx1, pvCenter);
            Vec3_ScaleAdd(&vVtx1, &vXRadius, radius1 * cosb);
            Vec3_ScaleAdd(&vVtx1, &vYRadius, radius1 * sinb);

            XColor(I1, I1, I1, 255);
            XTexCoord(0, sZoom * b / (2.0f * PI), phase);
            XVertex(vVtx1.x, vVtx1.y, vVtx1.z);

            Vec3_Copy(&vVtx2, pvCenter);
            Vec3_ScaleAdd(&vVtx2, &vXRadius, radius2 * cosb);
            Vec3_ScaleAdd(&vVtx2, &vYRadius, radius2 * sinb);

            XTexCoord(0, sZoom * b / (2.0f * PI), phase + 1.0f);
            XColor(I2, I2, I2, 255);
            XVertex(vVtx2.x, vVtx2.y, vVtx2.z);
        }

        XEnd();

        XEnable(X_DEPTH_TEST);
        XDisable(X_CLIPPING);
    }
}

/*
================
VeffectTypeRingShockWave

Draws a ring whose radii and brightness follow ramps over the time
================
*/
void VeffectTypeRingShockWave(sVeffect *pVeffect, sMat43 *pViewMat)
{
    float radius1;
    float radius2;
    sRingShockWave *pRSW = pVeffect->pMiscInfo;
    f32 time = pVeffect->currentTime;
    f32 intensity;

    if (pVeffect->repeater > 0.0f) {
        time = fmodf(time, pVeffect->repeater);
    }

    radius1 = GetFloat32RampValue(time, pRSW->radius1Ramp);
    radius2 = GetFloat32RampValue(time, pRSW->radius2Ramp);
    intensity = GetFloat32RampValue(time, pRSW->intensityRamp);

    DrawRingShockWave(&pVeffect->pos, &pVeffect->norm, radius1, radius2, 32, intensity * 0.5f, pVeffect->pXTX[0], 8.0f, 0.0f);
}

/*
================
VeffectTypeBulletTrace

Draws the trace of a bullet as a strip that faces the camera, with three colours from its head to its end. misc is the time of the shot and misc2 the
speed of the gun
================
*/
void VeffectTypeBulletTrace(sVeffect *pVeffect, sMat43 *pViewMat)
{
    int ct;
    sVec3 vCameraPos;
    sVec3 vSightLine;
    sVec3 vTraceLine;
    sVec3 vTraceDirection;
    sVec3 vTraceRadius;
    f32 minT;
    f32 t[3];
    u8 r[3];
    u8 g[3];
    u8 b[3];
    u8 a[3];
    sVeffectBulletTrace *pBT;

    pBT = pVeffect->pMiscInfo;

    Vec3_Copy(&vCameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

    Vec3_Sub(&vTraceLine, &pVeffect->posTarget, &pVeffect->pos);
    Vec3_Copy(&vTraceDirection, &vTraceLine);
    Vec3_Normalise(&vTraceDirection);

    Vec3_Sub(&vSightLine, &vCameraPos, &pVeffect->pos);

    CheatCylinderRadius(&vCameraPos, &pVeffect->pos, &vTraceDirection, pBT->traceRadius, &vTraceRadius);

    // the bullet begins at the gun, which moves on with the speed misc2
    minT = pVeffect->misc2 * pVeffect->currentTime;

    t[0] = MAX(minT, (pBT->velocity + pVeffect->misc2) * (pVeffect->currentTime - pVeffect->misc));
    t[2] = MAX(minT, (pBT->velocity + pVeffect->misc2) * (pVeffect->currentTime - pVeffect->misc - pBT->persistence2));
    t[1] = (t[0] + t[2]) * 0.5f;

    r[0] = pBT->r0;
    r[1] = pBT->r1;
    r[2] = pBT->r2;
    g[0] = pBT->g0;
    g[1] = pBT->g1;
    g[2] = pBT->g2;
    b[0] = pBT->b0;
    b[1] = pBT->b1;
    b[2] = pBT->b2;
    a[0] = pBT->a0;
    a[1] = pBT->a1;
    a[2] = pBT->a2;

    XDepthMask(false);
    XBlendFunc(0, pBT->blendFunc);
    XEnable(X_BLEND);
    XDisable(X_LIGHTING);
    XSetTexture(0, pVeffect->pXTX[0]);
    XEnable(X_CLIPPING);

    XBegin(X_TRIANGLE_STRIP);

    for (ct = 0; ct < 3; ct++) {
        XColor(r[ct], g[ct], b[ct], a[ct]);
        XTexCoord(0, t[ct], 0.0f);
        XVertex(pVeffect->pos.x + t[ct] * vTraceDirection.x - vTraceRadius.x,
                pVeffect->pos.y + t[ct] * vTraceDirection.y - vTraceRadius.y,
                pVeffect->pos.z + t[ct] * vTraceDirection.z - vTraceRadius.z);

        XTexCoord(0, t[ct], 1.0f);
        XVertex(pVeffect->pos.x + t[ct] * vTraceDirection.x + vTraceRadius.x,
                pVeffect->pos.y + t[ct] * vTraceDirection.y + vTraceRadius.y,
                pVeffect->pos.z + t[ct] * vTraceDirection.z + vTraceRadius.z);
    }

    XEnd();

    XDisable(X_CLIPPING);
}

/*
================
VeffectTypeSpotLight

Draws the spot of a light where its ray meets the ground, larger and darker the farther away that is
================
*/
void VeffectTypeSpotLight(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sSpotLightVfx *pSL = pVeffect->pMiscInfo;
    sSpotLightVfxRT *pSLRT = pVeffect->pRunTime;
    int mtlId = 0;
    f32 time = pVeffect->currentTime;
    f32 distance;
    f32 intensity;
    u8 intensity8;
    sVec3 vPoi;
    sVec3 vNorm = { 0.0f, -1.0f, 0.0f };
    sVec3 vEnd = { 0.0f, -10.0f, 0.0f };
    sVec3 vX = { 1.0f, 0.0f, 0.0f };
    sVec3 vZ = { 0.0f, 0.0f, 1.0f };

    Vec3_ScaleCopy(&vEnd, &pSLRT->vDirection, 10.0f);
    Vec3_Add(&vEnd, &vEnd, &pVeffect->pos);

    if (XG4ColRayCast(&pVeffect->pos, &vEnd, &vPoi, &vNorm, &mtlId)) {
        distance = Vec3_Distance(&pVeffect->pos, &vPoi);

        if (distance < 0.000797f) {
            return;
        }

        if (fabsf(vNorm.y) < 1.0f - 0.000797f) {
            Vec3_Cross(&vX, &vNorm, &vZ);
            Vec3_Normalise(&vX);
            Vec3_Cross(&vZ, &vNorm, &vX);
        }

        Vec3_Scale(&vX, pSL->radius * distance);
        Vec3_Scale(&vZ, pSL->radius * distance);

        if (pVeffect->repeater > 0.0f) {
            time = fmodf(time, pVeffect->repeater);
        }

        intensity = GetFloat32RampValue(time, pSL->intensityRamp);

        intensity8 = (u8) MIN(intensity * 255.0f / (distance * distance), 255.0f);

        XEnable(X_CLIPPING);
        XSetTexture(0, pVeffect->pXTX[0]);
        XDepthMask(false);
        XBlendFunc(0, X_BLEND_ADDITIVE);
        XEnable(X_BLEND);
        XDisable(X_LIGHTING);
        XDisable(X_DEPTH_TEST);
        XDisable(X_CULL_FACE);

        XBegin(X_TRIANGLE_STRIP);

        XColor(intensity8, intensity8, intensity8, 255);
        XTexCoord(0, 0.0f, 0.0f);
        XVertex(vPoi.x - vX.x - vZ.x, vPoi.y - vX.y - vZ.y, vPoi.z - vX.z - vZ.z);

        XTexCoord(0, 1.0f, 0.0f);
        XVertex(vPoi.x + vX.x - vZ.x, vPoi.y + vX.y - vZ.y, vPoi.z + vX.z - vZ.z);

        XTexCoord(0, 0.0f, 1.0f);
        XVertex(vPoi.x - vX.x + vZ.x, vPoi.y - vX.y + vZ.y, vPoi.z - vX.z + vZ.z);

        XTexCoord(0, 1.0f, 1.0f);
        XVertex(vPoi.x + vX.x + vZ.x, vPoi.y + vX.y + vZ.y, vPoi.z + vX.z + vZ.z);

        XEnd();

        XEnable(X_DEPTH_TEST);
        XDisable(X_CLIPPING);
    }
}

/*
================
DrawOrbit

Draws a strip around pvNormal that begins at the angle phase, is lenght turns long and fades towards its end
================
*/
void DrawOrbit(sVec3 *pvCenter, sVec3 *pvNormal, f32 radius1, f32 radius2, f32 lenght, int nSegments, f32 intensity, sXTexture *pTexture,
        f32 width, f32 phase)
{
    s32 visresult;
    sVec3 vAABBMin;
    sVec3 vAABBMax;
    sVec3 vXRadius = { 1.0f, 0.0f, 0.0f };
    sVec3 vYRadius = { 0.0f, 0.0f, 1.0f };
    sVec3 vVtx1;
    sVec3 vVtx2;

    vAABBMin.x = pvCenter->x - radius1;
    vAABBMin.y = pvCenter->y - radius1;
    vAABBMin.z = pvCenter->z - radius1;

    vAABBMax.x = pvCenter->x + radius1;
    vAABBMax.y = pvCenter->y + radius1;
    vAABBMax.z = pvCenter->z + radius1;

    visresult = WorldCullVisibilityAABB(&vAABBMin, &vAABBMax);

    if (visresult) {
        int i;
        u8 I1;
        u8 I2;

        if (fabsf(pvNormal->y) < 1.0f - 0.000797f) {
            Vec3_Cross(&vXRadius, pvNormal, &vYRadius);
            Vec3_Normalise(&vXRadius);
            Vec3_Cross(&vYRadius, pvNormal, &vXRadius);
        }

        if (visresult == INTERSECTION) {
            XEnable(X_CLIPPING);
        } else if (visresult == ALL_IN) {
            XDisable(X_CLIPPING);
        }

        XDepthMask(false);
        XDisable(X_CULL_FACE);
        XDisable(X_FOG);

        XEnable(X_BLEND);
        XDisable(X_LIGHTING);
        XBlendFunc(0, X_BLEND_ADDITIVE);

        XSetTexture(0, pTexture);

        XBegin(X_TRIANGLE_STRIP);

        for (i = 0; i < nSegments + 1; i++) {
            f32 b;
            float cosb;
            float sinb;

            b = lenght * 2.0f * i / nSegments * PI + phase;
            cosb = cosf(b);
            sinb = sinf(b);

            I1 = I2 = MIN(255.0f * intensity * Math_Sqr(1.0f - (f32) i / nSegments), 255.0f);

            Vec3_Copy(&vVtx1, pvCenter);
            Vec3_ScaleAdd(&vVtx1, &vXRadius, radius1 * cosb);
            Vec3_ScaleAdd(&vVtx1, &vYRadius, radius2 * sinb);

            XColor(I1, I1, I1, 255);
            XTexCoord(0, 0.5f, 0.0f);
            XVertex(vVtx1.x, vVtx1.y, vVtx1.z);

            Vec3_Copy(&vVtx2, pvCenter);
            Vec3_ScaleAdd(&vVtx2, &vXRadius, (radius1 + width) * cosb);
            Vec3_ScaleAdd(&vVtx2, &vYRadius, (radius2 + width) * sinb);

            XTexCoord(0, 0.5f, 1.0f);
            XColor(I2, I2, I2, 255);
            XVertex(vVtx2.x, vVtx2.y, vVtx2.z);
        }

        XEnd();

        XDisable(X_CLIPPING);
    }
}

/*
================
VeffectTypeOrbit

Draws three streaks that circle the effect at right angles to one another, while their planes turn as well
================
*/
void VeffectTypeOrbit(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVec3 vNorm = { 1.0f, 0.0f, 0.0f };
    sVec3 vNorm2 = { 0.0f, 1.0f, 0.0f };
    sVec3 vNorm3 = { 0.0f, 0.0f, 1.0f };
    sVec3 vAxis1 = { 0.0f, 1.0f, 0.0f };
    sVec3 vAxis2 = { sqrtf(0.25f), -sqrtf(0.25f), sqrtf(0.5f) };
    sVec3 vNormR;
    sVec3 vNormR2;
    sVec3 vNormR3;
    sMat33 rot;
    f32 time = pVeffect->currentTime;

    if (pVeffect->repeater > 0.0f) {
        time = fmodf(time, pVeffect->repeater);
    }

    Mat33_SetRotY(&rot, time * 15120.0f);
    Vec3_MulMat(&vNormR, &vNorm, &rot);

    Mat33_SetRotX(&rot, time * 17680.0f + 5000.0f);
    Vec3_MulMat(&vNormR2, &vNorm2, &rot);

    Mat33_SetRotX(&rot, time * 16500.0f + 10000.0f);
    Vec3_MulMat(&vNormR3, &vNorm3, &rot);

    DrawOrbit(&pVeffect->pos, &vNormR, 0.0f, 0.5f, 0.5f, 32, 1.0f, pVeffect->pXTX[0], 0.48f, time * 42.0f);
    DrawOrbit(&pVeffect->pos, &vNormR2, 0.0f, 0.5f, 0.5f, 32, 1.0f, pVeffect->pXTX[0], 0.48f, time * 40.0f + 0.5f);
    DrawOrbit(&pVeffect->pos, &vNormR3, 0.0f, 0.5f, 0.5f, 32, 1.0f, pVeffect->pXTX[0], 0.48f, time * 44.0f + 1.0f);
}

/*
================
DrawLeechArc

Draws a band from one point to another that faces the camera, thin at both ends. With p it follows a circle of the radius p, bent towards pPDirection.
The vertices are put together in the scratchpad
================
*/
void DrawLeechArc(sVec3 *pSource, sVec3 *pTarget, int nSegments, f32 zoom, f32 phase, f32 width, f32 intensity, sXTexture *pTexture, f32 p,
        sVec3 *pPDirection)
{
    sVec3 *pXYZs = (sVec3 *) gpScratchpad;
    u8 *pEdges = (u8 *) (pXYZs + 36);
    sVec2 *pUVs = (sVec2 *) (pEdges + 36);
    u32 *pRGBAs = (u32 *) (pUVs + 36);
    sVec3 *pXYZ = pXYZs;
    u8 *pEdge = pEdges;
    sVec2 *pUV = pUVs;
    u32 *pRGBA = pRGBAs;
    int ct;
    sVec3 vCameraPos;
    sVec3 vSightLine;
    sVec3 vArcDirection;
    sVec3 vArcRadius;
    u32 I;
    f32 distance;
    f32 pd;
    f32 temp = 0.0f;
    s32 numVertices = 0;

    if (gXG4CameraVar.pCurrRenderCam->cameraMode == XG4CAMERA_MODE_COCKPIT) {
        intensity *= 0.25f;
    }

    I = (u8) MIN(intensity * 255.0f, 255.0f);

    Vec3_Copy(&vCameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

    distance = Vec3_Distance(pTarget, pSource);

    Vec3_Sub(&vArcDirection, pTarget, pSource);
    Vec3_Normalise(&vArcDirection);

    Vec3_Sub(&vSightLine, &vCameraPos, pSource);

    CheatCylinderRadius(&vCameraPos, pSource, &vArcDirection, width, &vArcRadius);

    temp = p * p - (distance * 0.5f) * (distance * 0.5f);

    if (temp > 0.0f) {
        pd = sqrtf(temp);
    } else {
        pd = 1.0f;
    }

    phase -= floorf(phase);

    XSetTexture(0, pTexture);
    XEnable(X_CLIPPING);

    for (ct = 0; ct < nSegments + 1; ct++) {
        f32 l = ct * distance / nSegments;
        f32 rf = 0.2f;
        f32 pD = 0.0f;

        if (ct > 0 && ct < nSegments) {
            rf = 1.0f;
        }

        if (p > 0.0f) {
            temp = p * p - Math_Sqr(l - distance * 0.5f);

            if (temp > 0.0f) {
                pD = sqrtf(temp) - pd;
            } else {
                pD = 1.0f;
            }
        }

        *pRGBA = I + (I << 8) + (I << 16) + 0xFF000000;
        pUV->x = zoom * l + phase;
        pUV->y = 0.0f;
        pXYZ->x = pSource->x + l * vArcDirection.x - rf * vArcRadius.x + pD * pPDirection->x;
        pXYZ->y = pSource->y + l * vArcDirection.y - rf * vArcRadius.y + pD * pPDirection->y;
        pXYZ->z = pSource->z + l * vArcDirection.z - rf * vArcRadius.z + pD * pPDirection->z;

        if (ct == 0 && nSegments) {
            *pEdge++ = 1;
        } else {
            *pEdge++ = 0;
        }

        pRGBA++;
        pUV++;
        pXYZ++;

        *pRGBA = I + (I << 8) + (I << 16) + 0xFF000000;
        pUV->x = zoom * l + phase;
        pUV->y = 1.0f;
        pXYZ->x = pSource->x + l * vArcDirection.x + rf * vArcRadius.x + pD * pPDirection->x;
        pXYZ->y = pSource->y + l * vArcDirection.y + rf * vArcRadius.y + pD * pPDirection->y;
        pXYZ->z = pSource->z + l * vArcDirection.z + rf * vArcRadius.z + pD * pPDirection->z;
        *pEdge++ = 0;

        pRGBA++;
        pUV++;
        pXYZ++;
        numVertices += 2;
    }

    XVertexPointer((f32 *) pXYZs, sizeof(sVec3));
    XColorPointer((u8 *) pRGBAs, sizeof(u32));
    XTexCoordPointer(0, (f32 *) pUVs, sizeof(sVec2));
    XEdgeFlagPointer((s8 *) pEdges, 1);
    XDrawArrays(X_TRIANGLE_STRIP, 0, numVertices);
}

/*
================
VeffectTypeLeech

Draws the leech beam from the bike to its target. misc 1 is the beam that has caught something: it is thicker, and arcs run over the target;
misc2 1 draws arcs over the bike itself
================
*/
void VeffectTypeLeech(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVec3 vSourceXRel = { 0.0f, -0.25f, 1.75f };
    sVec3 vSource0Rel = { 0.0f, -0.25f, 2.25f };
    sVec3 vSource1Rel = { 0.5f, -0.5f, -2.0f };
    sVec3 vSource2Rel = { -0.5f, -0.5f, -2.0f };
    sVec3 vSource3Rel = { -0.25f, 0.0f, -2.0f };
    sVec3 vSource4Rel = { 0.25f, 0.0f, -2.0f };
    sVec3 vPDx = { 0.0f, 0.0f, 0.0f };
    sVec3 vPD1 = { 1.0f, 0.0f, 0.0f };
    sVec3 vPD2 = { 1.0f, 0.0f, 0.0f };
    sVec3 vPD3 = { 1.0f, 0.0f, 0.0f };
    sVec3 vPD4 = { 1.0f, 0.0f, 0.0f };
    sVec3 vN = { 0.0f, 0.0f, 1.0f };
    sVec3 vTmp0;
    sVec3 vTmp1;
    sVec3 vTmp2;
    sVec3 vSourceX;
    sVec3 vSource0;
    sVec3 vSource1;
    sVec3 vSource2;
    sVec3 vSource3;
    sVec3 vSource4;
    float time = pVeffect->currentTime;

    Vec3_MulMat(&vSourceX, &vSourceXRel, &pVeffect->mat);
    Vec3_AddEq(&vSourceX, &pVeffect->pos);
    Vec3_MulMat(&vSource0, &vSource0Rel, &pVeffect->mat);
    Vec3_AddEq(&vSource0, &pVeffect->pos);
    Vec3_MulMat(&vSource1, &vSource1Rel, &pVeffect->mat);
    Vec3_AddEq(&vSource1, &pVeffect->pos);
    Vec3_MulMat(&vSource2, &vSource2Rel, &pVeffect->mat);
    Vec3_AddEq(&vSource2, &pVeffect->pos);
    Vec3_MulMat(&vSource3, &vSource3Rel, &pVeffect->mat);
    Vec3_AddEq(&vSource3, &pVeffect->pos);
    Vec3_MulMat(&vSource4, &vSource4Rel, &pVeffect->mat);
    Vec3_AddEq(&vSource4, &pVeffect->pos);

    Vec3_Sub(&vTmp0, &vSource0Rel, &vSource1Rel);
    Vec3_Cross(&vTmp1, &vN, &vTmp0);
    Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
    Vec3_MulMat(&vPD1, &vTmp2, &pVeffect->mat);
    Vec3_Normalise(&vPD1);

    Vec3_Sub(&vTmp0, &vSource0Rel, &vSource2Rel);
    Vec3_Cross(&vTmp1, &vN, &vTmp0);
    Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
    Vec3_MulMat(&vPD2, &vTmp2, &pVeffect->mat);
    Vec3_Normalise(&vPD2);

    Vec3_Sub(&vTmp0, &vSource0Rel, &vSource3Rel);
    Vec3_Cross(&vTmp1, &vN, &vTmp0);
    Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
    Vec3_MulMat(&vPD3, &vTmp2, &pVeffect->mat);
    Vec3_Normalise(&vPD3);

    Vec3_Sub(&vTmp0, &vSource0Rel, &vSource4Rel);
    Vec3_Cross(&vTmp1, &vN, &vTmp0);
    Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
    Vec3_MulMat(&vPD4, &vTmp2, &pVeffect->mat);
    Vec3_Normalise(&vPD4);

    XDepthMask(false);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);
    XDisable(X_LIGHTING);

    XTexClamp(X_CLAMP_REPEAT);
    XEnable(X_CLIPPING);

    if (pVeffect->misc == 1.0f) {
        f32 sf = sinf(time * 6.0f);

        DrawLeechArc(&vSourceX, &pVeffect->posTarget, 16, 0.025f, time * 0.5f, sf * 0.1f + 0.6f, 0.125f, pVeffect->pXTX[0], 0.0f, &vPDx);
        DrawLeechArc(&vSourceX, &pVeffect->posTarget, 16, 0.05f, time * 1.5f, sf * 0.1f + 0.5f, 0.25f, pVeffect->pXTX[0], 0.0f, &vPDx);
        DrawLeechArc(&vSourceX, &pVeffect->posTarget, 16, 0.1f, time * 4.0f, sf * 0.06f + 0.3f, 0.33f, pVeffect->pXTX[0], 0.0f, &vPDx);
        DrawLeechArc(&vSourceX, &pVeffect->posTarget, 16, 0.5f, time * -8.0f, 0.2f, 0.5f, pVeffect->pXTX[1], 0.0f, &vPDx);

        if (gXG4CameraVar.pCurrRenderCam->cameraMode == XG4CAMERA_MODE_COCKPIT) {
            DrawStripGlow3DPp(&pVeffect->pos, &pVeffect->posTarget, 0.5f, NONE, sf * 0.05f + 0.3f, INV_SQRT_Z, pVeffect->pXTX[2]);
        } else {
            DrawStripGlow3DPp(&pVeffect->pos, &pVeffect->posTarget, 0.5f, NONE, sf * 0.15f + 0.5f, INV_SQRT_Z, pVeffect->pXTX[2]);
        }
    } else {
        f32 sf = sinf(time * 6.0f);

        DrawLeechArc(&vSourceX, &pVeffect->posTarget, 16, 0.5f, time * -8.0f, 0.15f, 0.25f, pVeffect->pXTX[1], 0.0f, &vPDx);

        if (gXG4CameraVar.pCurrRenderCam->cameraMode == XG4CAMERA_MODE_COCKPIT) {
            DrawStripGlow3DPp(&pVeffect->pos, &pVeffect->posTarget, 0.5f, NONE, sf * 0.01f + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
        } else {
            DrawStripGlow3DPp(&pVeffect->pos, &pVeffect->posTarget, 0.5f, NONE, sf * 0.1f + 0.5f, INV_SQRT_Z, pVeffect->pXTX[2]);
        }
    }

    if (pVeffect->misc2 == 1.0f) {
        f32 sf = sinf(time * 6.0f);
        f32 f = time * -8.0f;
        f32 f2 = time * 4.0f;

        DrawLeechArc(&vSource1, &vSource0, 10, 0.5f, f, 0.1f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD1);
        DrawLeechArc(&vSource2, &vSource0, 10, 0.5f, f, 0.1f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD2);
        DrawLeechArc(&vSource3, &vSource0, 10, 0.5f, f, 0.1f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD3);
        DrawLeechArc(&vSource4, &vSource0, 10, 0.5f, f, 0.1f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD4);

        DrawLeechArc(&vSource1, &vSource0, 10, 0.5f, f2, sf * 0.04f + 0.2f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD1);
        DrawLeechArc(&vSource2, &vSource0, 10, 0.5f, f2, sf * 0.04f + 0.2f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD2);
        DrawLeechArc(&vSource3, &vSource0, 10, 0.5f, f2, sf * 0.04f + 0.2f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD3);
        DrawLeechArc(&vSource4, &vSource0, 10, 0.5f, f2, sf * 0.04f + 0.2f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD4);

        if (gXG4CameraVar.pCurrRenderCam->cameraMode == XG4CAMERA_MODE_COCKPIT) {
            DrawStripGlow3DPp(&vSource1, &vSource0, 0.5f, NONE, sf * 0.12f + 0.18f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource2, &vSource0, 0.5f, NONE, sf * 0.12f + 0.18f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource3, &vSource0, 0.5f, NONE, sf * 0.12f + 0.18f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource4, &vSource0, 0.5f, NONE, sf * 0.12f + 0.18f, INV_SQRT_Z, pVeffect->pXTX[2]);
        } else {
            DrawStripGlow3DPp(&vSource1, &vSource0, 0.5f, NONE, sf * 0.12f + 0.38f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource2, &vSource0, 0.5f, NONE, sf * 0.12f + 0.38f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource3, &vSource0, 0.5f, NONE, sf * 0.12f + 0.38f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource4, &vSource0, 0.5f, NONE, sf * 0.12f + 0.38f, INV_SQRT_Z, pVeffect->pXTX[2]);
        }
    }

    if (pVeffect->misc == 1.0f) {
        f32 sf = sinf(time * 6.0f) * 0.04f;
        f32 f = time * -8.0f;
        f32 f2 = time * 4.0f;
        sVec3 vTSource0Rel = { 0.0f, -0.25f, 1.0f };
        sVec3 vTSource1Rel = { 0.5f, -0.5f, -2.0f };
        sVec3 vTSource2Rel = { -0.5f, -0.5f, -2.0f };
        sVec3 vTSource3Rel = { -0.25f, 0.0f, -2.0f };
        sVec3 vTSource4Rel = { 0.25f, 0.0f, -2.0f };

        Vec3_MulMat(&vSource0, &vTSource0Rel, &pVeffect->mat);
        Vec3_AddEq(&vSource0, &pVeffect->posTarget);
        Vec3_MulMat(&vSource1, &vTSource1Rel, &pVeffect->mat);
        Vec3_AddEq(&vSource1, &pVeffect->posTarget);
        Vec3_MulMat(&vSource2, &vTSource2Rel, &pVeffect->mat);
        Vec3_AddEq(&vSource2, &pVeffect->posTarget);
        Vec3_MulMat(&vSource3, &vTSource3Rel, &pVeffect->mat);
        Vec3_AddEq(&vSource3, &pVeffect->posTarget);
        Vec3_MulMat(&vSource4, &vTSource4Rel, &pVeffect->mat);
        Vec3_AddEq(&vSource4, &pVeffect->posTarget);

        Vec3_Sub(&vTmp0, &vTSource0Rel, &vTSource1Rel);
        Vec3_Cross(&vTmp1, &vN, &vTmp0);
        Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
        Vec3_MulMat(&vPD1, &vTmp2, &pVeffect->mat);
        Vec3_Normalise(&vPD1);

        Vec3_Sub(&vTmp0, &vTSource0Rel, &vTSource2Rel);
        Vec3_Cross(&vTmp1, &vN, &vTmp0);
        Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
        Vec3_MulMat(&vPD2, &vTmp2, &pVeffect->mat);
        Vec3_Normalise(&vPD2);

        Vec3_Sub(&vTmp0, &vTSource0Rel, &vTSource3Rel);
        Vec3_Cross(&vTmp1, &vN, &vTmp0);
        Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
        Vec3_MulMat(&vPD3, &vTmp2, &pVeffect->mat);
        Vec3_Normalise(&vPD3);

        Vec3_Sub(&vTmp0, &vTSource0Rel, &vTSource4Rel);
        Vec3_Cross(&vTmp1, &vN, &vTmp0);
        Vec3_Cross(&vTmp2, &vTmp0, &vTmp1);
        Vec3_MulMat(&vPD4, &vTmp2, &pVeffect->mat);
        Vec3_Normalise(&vPD4);

        DrawLeechArc(&vSource1, &vSource0, 10, 0.5f, f, 0.2f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD1);
        DrawLeechArc(&vSource2, &vSource0, 10, 0.5f, f, 0.2f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD2);
        DrawLeechArc(&vSource3, &vSource0, 10, 0.5f, f, 0.2f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD3);
        DrawLeechArc(&vSource4, &vSource0, 10, 0.5f, f, 0.2f, 0.5f, pVeffect->pXTX[1], 3.0f, &vPD4);

        DrawLeechArc(&vSource1, &vSource0, 10, 0.5f, f2, sf + 0.4f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD1);
        DrawLeechArc(&vSource2, &vSource0, 10, 0.5f, f2, sf + 0.4f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD2);
        DrawLeechArc(&vSource3, &vSource0, 10, 0.5f, f2, sf + 0.4f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD3);
        DrawLeechArc(&vSource4, &vSource0, 10, 0.5f, f2, sf + 0.4f, 0.33f, pVeffect->pXTX[0], 3.0f, &vPD4);

        if (gXG4CameraVar.pCurrRenderCam->cameraMode == XG4CAMERA_MODE_COCKPIT) {
            DrawStripGlow3DPp(&vSource1, &vSource0, 0.5f, NONE, sf * 0.3f + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource2, &vSource0, 0.5f, NONE, sf * 0.3f + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource3, &vSource0, 0.5f, NONE, sf * 0.3f + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource4, &vSource0, 0.5f, NONE, sf * 0.3f + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
        } else {
            DrawStripGlow3DPp(&vSource1, &vSource0, 0.5f, NONE, sf + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource2, &vSource0, 0.5f, NONE, sf + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource3, &vSource0, 0.5f, NONE, sf + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
            DrawStripGlow3DPp(&vSource4, &vSource0, 0.5f, NONE, sf + 0.1f, INV_SQRT_Z, pVeffect->pXTX[2]);
        }
    }

    XDisable(X_CLIPPING);
}

/*
================
DrawBeamSegment

Draws a straight piece of a beam that faces the camera and goes from one colour to another
================
*/
void DrawBeamSegment(sVec3 *pSource, sVec3 *pTarget, f32 width, sVec4 *pColour0, sVec4 *pColour1, f32 zoom, f32 phase, sXTexture *pTexture)
{
    sVec3 vCameraPos;
    sVec3 vSightLine;
    sVec3 vBeamDirection;
    sVec3 vBeamRadius;
    f32 distance;
    u8 r0 = (u8) MIN(pColour0->x * 255.0f, 255.0f);
    u8 g0 = (u8) MIN(pColour0->y * 255.0f, 255.0f);
    u8 b0 = (u8) MIN(pColour0->z * 255.0f, 255.0f);
    u8 a0 = (u8) MIN(pColour0->w * 255.0f, 255.0f);
    u8 r1 = (u8) MIN(pColour1->x * 255.0f, 255.0f);
    u8 g1 = (u8) MIN(pColour1->y * 255.0f, 255.0f);
    u8 b1 = (u8) MIN(pColour1->z * 255.0f, 255.0f);
    u8 a1 = (u8) MIN(pColour1->w * 255.0f, 255.0f);

    Vec3_Copy(&vCameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

    distance = Vec3_Distance(pTarget, pSource);

    Vec3_Sub(&vBeamDirection, pTarget, pSource);
    Vec3_Normalise(&vBeamDirection);

    Vec3_Sub(&vSightLine, &vCameraPos, pSource);

    CheatCylinderRadius(&vCameraPos, pSource, &vBeamDirection, width, &vBeamRadius);

    XDepthMask(false);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);
    XDisable(X_LIGHTING);
    XSetTexture(0, pTexture);
    XTexClamp(X_CLAMP_REPEAT);

    XEnable(X_CLIPPING);

    XBegin(X_TRIANGLE_STRIP);

    XColor(r0, g0, b0, a0);
    XTexCoord(0, phase, 0.0f);
    XVertex(pSource->x - vBeamRadius.x, pSource->y - vBeamRadius.y, pSource->z - vBeamRadius.z);

    XTexCoord(0, phase, 1.0f);
    XVertex(pSource->x + vBeamRadius.x, pSource->y + vBeamRadius.y, pSource->z + vBeamRadius.z);

    XColor(r1, g1, b1, a1);
    XTexCoord(0, distance / zoom + phase, 0.0f);
    XVertex(pTarget->x - vBeamRadius.x, pTarget->y - vBeamRadius.y, pTarget->z - vBeamRadius.z);

    XTexCoord(0, distance / zoom + phase, 1.0f);
    XVertex(pTarget->x + vBeamRadius.x, pTarget->y + vBeamRadius.y, pTarget->z + vBeamRadius.z);

    XEnd();

    XDisable(X_CLIPPING);
}

/*
================
DrawDeathStrikeBeam

Draws a beam that faces the camera and grows out of the dark at its source
================
*/
void DrawDeathStrikeBeam(sVec3 *pSource, sVec3 *pTarget, f32 width, sVec4 *pColour, f32 zoom, f32 phase, sXTexture *pTexture)
{
    sVec3 vCameraPos;
    sVec3 vSightLine;
    sVec3 vBeamDirection;
    sVec3 vBeamRadius;
    f32 distance;
    u8 r = (u8) MIN(pColour->x * 255.0f, 255.0f);
    u8 g = (u8) MIN(pColour->y * 255.0f, 255.0f);
    u8 b = (u8) MIN(pColour->z * 255.0f, 255.0f);
    u8 a = (u8) MIN(pColour->w * 255.0f, 255.0f);

    phase -= floorf(phase);

    Vec3_Copy(&vCameraPos, XG4CameraGetPos(WorldRenderGetActiveCamera()));

    distance = Vec3_Distance(pTarget, pSource);

    Vec3_Sub(&vBeamDirection, pTarget, pSource);
    Vec3_Normalise(&vBeamDirection);

    Vec3_Sub(&vSightLine, &vCameraPos, pSource);

    CheatCylinderRadius(&vCameraPos, pSource, &vBeamDirection, width, &vBeamRadius);

    XDepthMask(false);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);
    XDisable(X_LIGHTING);
    XSetTexture(0, pTexture);
    XTexClamp(X_CLAMP_REPEAT);

    XEnable(X_CLIPPING);

    XBegin(X_TRIANGLE_STRIP);

    XColor(0, 0, 0, a);
    XTexCoord(0, phase, 0.0f);
    XVertex(pSource->x - vBeamRadius.x, pSource->y - vBeamRadius.y, pSource->z - vBeamRadius.z);

    XTexCoord(0, phase, 1.0f);
    XVertex(pSource->x + vBeamRadius.x, pSource->y + vBeamRadius.y, pSource->z + vBeamRadius.z);

    XColor(r, g, b, a);
    XTexCoord(0, distance / zoom + phase, 0.0f);
    XVertex(pTarget->x - vBeamRadius.x, pTarget->y - vBeamRadius.y, pTarget->z - vBeamRadius.z);

    XTexCoord(0, distance / zoom + phase, 1.0f);
    XVertex(pTarget->x + vBeamRadius.x, pTarget->y + vBeamRadius.y, pTarget->z + vBeamRadius.z);

    XEnd();

    XDisable(X_CLIPPING);
}

/*
================
DrawDSWave

Draws a flat ring around pvNormal, from radius1 to radius2, that is dark at its outer edge
================
*/
void DrawDSWave(sVec3 *pvCenter, sVec3 *pvNormal, f32 radius1, f32 radius2, int nSegments, f32 intensity, sXTexture *pTexture,
        f32 sZoom, f32 phase)
{
    s32 visresult;
    sVec3 vAABBMin;
    sVec3 vAABBMax;
    sVec3 vXRadius = { 1.0f, 0.0f, 0.0f };
    sVec3 vYRadius = { 0.0f, 0.0f, 1.0f };
    sVec3 vVtx1;
    sVec3 vVtx2;

    vAABBMin.x = pvCenter->x - radius2;
    vAABBMin.y = pvCenter->y - radius2;
    vAABBMin.z = pvCenter->z - radius2;

    vAABBMax.x = pvCenter->x + radius2;
    vAABBMax.y = pvCenter->y + radius2;
    vAABBMax.z = pvCenter->z + radius2;

    visresult = WorldCullVisibilityAABB(&vAABBMin, &vAABBMax);

    if (visresult) {
        int i;
        u8 I1 = (u8) MIN(intensity * 255.0f, 255.0f);
        u8 I2 = 0;

        if (fabsf(pvNormal->y) < 1.0f - 0.000797f) {
            Vec3_Cross(&vXRadius, pvNormal, &vYRadius);
            Vec3_Normalise(&vXRadius);
            Vec3_Cross(&vYRadius, pvNormal, &vXRadius);
        }

        if (visresult == INTERSECTION) {
            XEnable(X_CLIPPING);
        } else if (visresult == ALL_IN) {
            XDisable(X_CLIPPING);
        }

        XDepthMask(false);
        XDisable(X_DEPTH_TEST);
        XDisable(X_CULL_FACE);
        XDisable(X_FOG);

        XEnable(X_BLEND);
        XDisable(X_LIGHTING);
        XBlendFunc(0, X_BLEND_ADDITIVE);

        XSetTexture(0, pTexture);
        XTexClamp(X_CLAMP_REPEAT);

        XBegin(X_TRIANGLE_STRIP);

        for (i = 0; i < nSegments + 1; i++) {
            f32 b;
            float cosb;
            float sinb;

            b = (f32) i * 2.0f / nSegments * PI;
            cosb = cosf(b);
            sinb = sinf(b);

            Vec3_Copy(&vVtx1, pvCenter);
            Vec3_ScaleAdd(&vVtx1, &vXRadius, radius1 * cosb);
            Vec3_ScaleAdd(&vVtx1, &vYRadius, radius1 * sinb);

            XColor(I1, I1, I1, 255);
            XTexCoord(0, sZoom * b / (2.0f * PI), phase);
            XVertex(vVtx1.x, vVtx1.y, vVtx1.z);

            Vec3_Copy(&vVtx2, pvCenter);
            Vec3_ScaleAdd(&vVtx2, &vXRadius, radius2 * cosb);
            Vec3_ScaleAdd(&vVtx2, &vYRadius, radius2 * sinb);

            XTexCoord(0, sZoom * b / (2.0f * PI), phase + 1.0f);
            XColor(I2, I2, I2, 255);
            XVertex(vVtx2.x, vVtx2.y, vVtx2.z);
        }

        XEnd();

        XEnable(X_DEPTH_TEST);
        XDisable(X_CLIPPING);
    }
}

/*
================
VeffectTypeDeathStrike

Draws the strike of the Deathstrike weapon: beams that grow during the first second, a ring at the target,
and a short bolt that runs along the beam and through the target
================
*/
void VeffectTypeDeathStrike(sVeffect *pVeffect, sMat43 *pViewMat)
{
    float time = MIN(pVeffect->currentTime, 1.0f);
    float time2 = time * time;
    float time4 = time2 * time2;
    float phase2 = pVeffect->currentTime * pVeffect->currentTime;
    sVec4 colour0 = { time * 0.1f, time * 0.1f, time * 0.1f, 1.0f };
    sVec4 colour1 = { 0.0f, time2, time2, 1.0f };
    sVec3 vNorm;

    Vec3_Sub(&vNorm, &pVeffect->posTarget, &pVeffect->pos);
    Vec3_Normalise(&vNorm);

    DrawDeathStrikeBeam(&pVeffect->pos, &pVeffect->posTarget, (1.0f - time) * 6.0f + 0.05f, &colour1, 40.0f, time4 * 20.0f, pVeffect->pXTX[1]);
    DrawStripGlow3DPp(&pVeffect->pos, &pVeffect->posTarget, 5.0f, INV_SQRT_Z, time2 * 0.25f, NONE, pVeffect->pXTX[2]);
    DrawStripGlow3DPp(&pVeffect->pos, &pVeffect->posTarget, 0.5f, INV_SQRT_Z, time2 * 0.25f, NONE, pVeffect->pXTX[2]);

    DrawDeathStrikeBeam(&pVeffect->pos, &pVeffect->posTarget, 10.0f, &colour0, 40.0f, phase2, pVeffect->pXTX[0]);
    DrawDeathStrikeBeam(&pVeffect->pos, &pVeffect->posTarget, 8.0f, &colour0, 40.0f, phase2 * 1.3f + 0.5f, pVeffect->pXTX[0]);
    DrawDeathStrikeBeam(&pVeffect->pos, &pVeffect->posTarget, 6.0f, &colour0, 40.0f, phase2 * 1.75f + 1.3f, pVeffect->pXTX[0]);
    DrawDeathStrikeBeam(&pVeffect->pos, &pVeffect->posTarget, 4.0f, &colour0, 40.0f, phase2 * 2.0f, pVeffect->pXTX[1]);

    DrawDSWave(&pVeffect->posTarget, &vNorm, 0.0f, 10.0f, 32, 0.25f, pVeffect->pXTX[3], 2.0f, time * 2.0f);

    {
        sVec4 colour2 = { 1.0f, 1.0f, 1.0f, 1.0f };
        f32 timel = (pVeffect->currentTime - 1.0f) * 5.0f;
        sVec3 posTargetL = pVeffect->posTarget;
        sVec3 pos = pVeffect->posTarget;

        Vec3_ScaleAdd(&posTargetL, &vNorm, (timel - 1.0f) * 32.0f);
        Vec3_ScaleAdd(&pos, &vNorm, (timel - 1.0f) * 32.0f - 4.0f);

        DrawDeathStrikeBeam(&pos, &posTargetL, 1.0f, &colour2, 40.0f, time4 * 20.0f, pVeffect->pXTX[1]);
        DrawDeathStrikeBeam(&pos, &posTargetL, 0.5f, &colour2, 40.0f, time4 * 10.0f, pVeffect->pXTX[1]);
        DrawStripGlow3DPp(&pos, &posTargetL, 4.0f, INV_SQRT_Z, 0.25f, NONE, pVeffect->pXTX[2]);
        DrawStripGlow3DPp(&pos, &posTargetL, 1.0f, INV_SQRT_Z, 0.25f, NONE, pVeffect->pXTX[2]);
    }
}

/*
================
VeffectTypeRapier

Draws the blade of the Rapier, misc units long
================
*/
void VeffectTypeRapier(sVeffect *pVeffect, sMat43 *pViewMat)
{
    sVec4 colour0 = { 1.0f, 1.0f, 1.0f, 1.0f };
    sVec4 colour1 = { 1.0f - pVeffect->misc * 0.5f, 1.0f - pVeffect->misc * 0.5f, 1.0f - pVeffect->misc * 0.5f, 1.0f };

    sVec3 vGlowPos = pVeffect->pos;
    sVec3 vTargetPos = pVeffect->pos;
    sVec3 vTargetPos2 = pVeffect->pos;

    Vec3_ScaleAdd(&vTargetPos, &pVeffect->norm, pVeffect->misc);
    Vec3_ScaleAdd(&vTargetPos2, &pVeffect->norm, pVeffect->misc * 0.75f);
    Vec3_ScaleAdd(&vGlowPos, &pVeffect->norm, pVeffect->misc * 0.375f);

    DrawBeamSegment(&vTargetPos2, &pVeffect->pos, 0.16f, &colour1, &colour0, 0.5f, 0.0f, pVeffect->pXTX[0]);
    DrawBeamSegment(&vTargetPos, &pVeffect->pos, 0.32f, &colour1, &colour0, 1.0f, 0.0f, pVeffect->pXTX[0]);

    DrawStripGlow3DPp(&vTargetPos, &vGlowPos, 0.64f, INV_SQRT_Z, 0.36f, NONE, pVeffect->pXTX[1]);
}

u16 gShadHazeRGBA[4] = { 258, 258, 258, 70 };
f32 gShadZedStart = 1000.0f;
f32 gShadZedAdd = 2000.0f;
f32 gShadZedAcc = 0.25f;
f32 gShadHazeTime = 20.0f;
f32 gShadHazeRandX = 20.0f;
f32 gShadHazeRandY = 4.0f;
f32 gShadHazeRandS = 60.0f;
sVec2 gShadHazeOff = { -0.5f, 0.0f };

/*
================
VeffectHazeFullscreen

Makes the air shimmer for a single player: draws pieces of the picture again a little displaced. Those that leave the screen at the top
start again at the bottom. Nothing in the game sets hazeSeverity, so it doesn't happen
================
*/
void VeffectHazeFullscreen(s32 cam, s32 numPlayers)
{
    sVeffectClass *pVeffectVars = &gVeffectVar;
    sXG4Camera *pCamera = &gXG4CameraVar.XG4Camera[cam];
    f32 x;
    f32 y;
    f32 z;
    sXSprite spr;
    f32 f;
    f32 g;
    f32 h;
    f32 yy;
    f32 gg;
    f32 offX = 0.0f;
    f32 offY = 0.0f;
    f32 oofX = 0.0f;
    f32 oofY = 0.0f;
    f32 divY = 1.0f;
    s32 ct;

    if (pVeffectVars->hazeSeverity == 0.0f) {
        return;
    }

    if (numPlayers >= 2) {
        return;
    }

    offX = -(f32) pCamera->XScissorRect.x;
    offY = -(f32) pCamera->XScissorRect.y * 2.0f;

    XEnable(X_BLEND);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XDisable(X_FOG);
    XEnable(X_TEXTURE_PASS_0);
    XEnable(X_DEPTH_TEST);
    XEnable(X_CLIPPING);
    XDepthMask(false);
    XDisable(X_LIGHTING);
    XSetTexture(0, (sXTexture *) -1);    // the picture that is being drawn
    XTexClamp(X_CLAMP_CLAMP);

    for (ct = 0; ct < 64; ct++) {
        g = pVeffectVars->haze[ct].size;
        h = g * 0.5f;

        f = (RandomGetND2() & 0x3FF) / 1023.0f;
        pVeffectVars->haze[ct].pos.x += f * gShadHazeRandX - gShadHazeRandX * 0.5f;
        f = (RandomGetND2() & 0x3FF) / 1023.0f;
        pVeffectVars->haze[ct].pos.y += pVeffectVars->haze[ct].speed;

        f = (RandomGetND2() & 0x3FF) / 1023.0f;
        y = pVeffectVars->haze[ct].pos.y;
        f = (RandomGetND2() & 0x3FF) / 1023.0f;
        x = pVeffectVars->haze[ct].pos.x;
        gShadHazeTime += 0.002f;

        yy = 2.0f;

        // one that has left the screen starts again at its lower edge
        if (y - yy < 0.0f || x < 0.0f || x - g > 639.0f || pVeffectVars->haze[ct].size == 0.0f) {
            f = (RandomGetND2() & 0x3FF) / 1023.0f;
            pVeffectVars->haze[ct].pos.x = f * pCamera->XScissorRect.width - g;
            pVeffectVars->haze[ct].pos.y = pCamera->XScissorRect.height;
            f = (RandomGetND2() & 0x3FF) / 1023.0f;
            g = pVeffectVars->haze[ct].size = f * gShadHazeRandS + gShadHazeRandS;
            f = (RandomGetND2() & 0x3FF) / 1023.0f;
            x = pVeffectVars->haze[ct].pos.x + f * 4.0f - 2.0f;
            f = (RandomGetND2() & 0x3FF) / 1023.0f;
            y = pVeffectVars->haze[ct].pos.y + f * 4.0f - 2.0f;
            f = (RandomGetND2() & 0x7FFF) / 32767.0f;
            pVeffectVars->haze[ct].speed = -(gShadHazeRandY * f + gShadHazeRandY);
            f = (RandomGetND2() & 0x7FFF) / 32767.0f;
            pVeffectVars->haze[ct].pos.z = pVeffectVars->hazeZMin + f * gShadZedAdd;
        }

        gg = g * pVeffectVars->hazeSeverity;

        z = pVeffectVars->haze[ct].pos.z;
        spr.texture[0].x = (x + gg + oofX) * divY;
        spr.texture[0].y = (y + h + 0.5f + oofY) * divY;
        spr.texture[1].x = (x + oofX) * divY;
        spr.texture[1].y = (y + h + 0.5f + oofY) * divY;
        spr.texture[2].x = (x + oofX) * divY;
        spr.texture[2].y = (y + 0.5f + oofY) * divY;
        spr.texture[3].x = (x + gg + oofX) * divY;
        spr.texture[3].y = (y + 0.5f + oofY) * divY;
        x += gShadHazeOff.x;
        y += gShadHazeOff.y;
        spr.pos[0].x = x + g + offX;
        spr.pos[0].y = y + h + offY;
        spr.pos[0].z = z;
        spr.pos[1].x = x + offX;
        spr.pos[1].y = y + h + offY;
        spr.pos[1].z = z;
        spr.pos[2].x = x + offX;
        spr.pos[2].y = y - yy + offY;
        spr.pos[2].z = z;
        spr.pos[3].x = x + g + offX;
        spr.pos[3].y = y - yy + offY;
        spr.pos[3].z = z;
        spr.r = gShadHazeRGBA[0];
        spr.g = gShadHazeRGBA[1];
        spr.b = gShadHazeRGBA[2];
        spr.a = gShadHazeRGBA[3];

        XSprite(&spr);
    }

    XDepthMask(true);
}

/*
================
VeffectSpecialAdElectricBeamSetup

Starts one crackle: a bolt from any place in the object to any other, with a random lifetime
================
*/
void VeffectSpecialAdElectricBeamSetup(sVeffectSpecialAdElectricRun *pRun, sVeffectSpecialAdElectric *pElectric, sDestructEntry *pEntry)
{
    pRun->active = 1;

    pRun->lifetime = RandomGetNDRange2(pElectric->lifetimemin, pElectric->lifetimemax);
    pRun->timeWhenStarted = gGameVar.gameTimeMS;
    pRun->timeWhenEnds = gGameVar.gameTimeMS + pRun->lifetime;

    // from any place in the object to any other
    pRun->startpos.x = VeffectRandom(-pEntry->pIns->dimensions.x, pEntry->pIns->dimensions.x);
    pRun->startpos.y = VeffectRandom(-pEntry->pIns->dimensions.y, pEntry->pIns->dimensions.y);
    pRun->startpos.z = VeffectRandom(-pEntry->pIns->dimensions.z, pEntry->pIns->dimensions.z);

    Vec3_MulMat(&pRun->startpos, &pRun->startpos, &pEntry->pIns->mat);
    Vec3_Add(&pRun->startpos, &pRun->startpos, &pEntry->pIns->pos);

    pRun->endpos.x = VeffectRandom(-pEntry->pIns->dimensions.x, pEntry->pIns->dimensions.x);
    pRun->endpos.y = VeffectRandom(-pEntry->pIns->dimensions.y, pEntry->pIns->dimensions.y);
    pRun->endpos.z = VeffectRandom(-pEntry->pIns->dimensions.z, pEntry->pIns->dimensions.z);

    Vec3_MulMat(&pRun->endpos, &pRun->endpos, &pEntry->pIns->mat);
    Vec3_Add(&pRun->endpos, &pRun->endpos, &pEntry->pIns->pos);

    pRun->wobble.x = 0.0f;
    pRun->wobble.y = 0.0f;
    pRun->wobble.z = 0.0f;

    pRun->colourGlobal = 1.0f;
}

/*
================
VeffectSpecialAdElectricSetup

Allocates what the crackles of an advertising board need, fills in what stays the same, and starts them
================
*/
void VeffectSpecialAdElectricSetup(sVeffect *pVeffect, void *pRes, sDestructEntry *pEntry)
{
    u32 ct;
    u32 ct2;
    s32 numVertices;
    u32 offsetUV;
    u32 offsetRGBA;
    u32 offsetXYZ;
    u32 offsetMiscPtr;
    u32 numPolys;
    u8 *pEdges;
    sVec2 *pUVs;
    sVeffectSpecialAdElectricRun *pRun;

    numPolys = ((sVeffectSpecialAdElectric *) pRes)->numBeamParts;
    numVertices = numPolys * 2 + 2;

    numPolys *= ((sVeffectSpecialAdElectric *) pRes)->numCrackles;
    numVertices *= ((sVeffectSpecialAdElectric *) pRes)->numCrackles;

    offsetUV = (numVertices + 15) & 0xFFFFFFF0;
    offsetRGBA = (offsetUV + numVertices * sizeof(sVec2) + 15) & 0xFFFFFFF0;
    offsetXYZ = (offsetRGBA + numVertices * sizeof(u32) + 15) & 0xFFFFFFF0;
    offsetMiscPtr = (offsetXYZ + numVertices * sizeof(sVec3) + 15) & 0xFFFFFFF0;

    // from here on numPolys is the size of the whole block
    numPolys = (offsetMiscPtr + numPolys * sizeof(sVeffectSpecialAdElectricRun) + 15) & 0xFFFFFFF0;

    MemBlockAllocLo((memHandle *) &pVeffect->pEdges, numPolys);

    pVeffect->pMiscPtr = pVeffect->pEdges + offsetMiscPtr;
    pRun = pVeffect->pMiscPtr;

    pVeffect->pUVs = (sVec2 *) (pVeffect->pEdges + offsetUV);
    pVeffect->pRGBAs = (u32 *) (pVeffect->pEdges + offsetRGBA);
    pVeffect->pXYZs = (sVec3 *) (pVeffect->pEdges + offsetXYZ);

    pEdges = (u8 *) pVeffect->pEdges;
    pUVs = pVeffect->pUVs;

    for (ct2 = 0; ct2 < ((sVeffectSpecialAdElectric *) pRes)->numCrackles; ct2++) {
        for (ct = 0; ct < ((sVeffectSpecialAdElectric *) pRes)->numBeamParts; ct++) {
            if (ct == 0) {
                *pEdges++ = 1;
                *pEdges++ = 0;
                *pEdges++ = 0;
                *pEdges++ = 0;
                pUVs->x = 1.0f;
                pUVs->y = 0.0f;
                pUVs++;
                pUVs->x = 0.0f;
                pUVs->y = 0.0f;
                pUVs++;
                pUVs->x = 1.0f;
                pUVs->y = 1.0f;
                pUVs++;
                pUVs->x = 0.0f;
                pUVs->y = 1.0f;
                pUVs++;
            } else {
                if (ct & 1) {
                    *pEdges++ = 0;
                    *pEdges++ = 0;
                    pUVs->x = 1.0f;
                    pUVs->y = 0.0f;
                    pUVs++;
                    pUVs->x = 0.0f;
                    pUVs->y = 0.0f;
                    pUVs++;
                } else {
                    *pEdges++ = 0;
                    *pEdges++ = 0;
                    pUVs->x = 1.0f;
                    pUVs->y = 1.0f;
                    pUVs++;
                    pUVs->x = 0.0f;
                    pUVs->y = 1.0f;
                    pUVs++;
                }
            }
        }

        VeffectSpecialAdElectricBeamSetup(pRun, pRes, pEntry);
        pRun++;
    }

    SoundPlayExplosionAdBoard(&pVeffect->pos);
}

/*
================
VeffectSpecialAdElectric

Draws the crackles of an advertising board. One whose time is over starts again somewhere else, and all of them fade when the effect ends
================
*/
void VeffectSpecialAdElectric(sVeffect *pVeffect, sMat43 *pViewMat)
{
    f32 cd;
    f32 sd;
    sVec3 originOffset;
    u32 colour;
    f32 lifePoint;
    sVec4 tempColour;
    u32 ct;
    sVec3 curPos;
    sVec3 curPosStep;
    f32 spriteLen;
    sVeffectSpecialAdElectricRun *pRun;
    sVeffectSpecialAdElectric *pElectric;
    s32 numVertices;
    u32 beamCt;
    f32 colourGlobal = 1.0f;
    sVec3 *pXYZs = pVeffect->pXYZs;
    u8 *pEdges = (u8 *) pVeffect->pEdges;
    sVec2 *pUVs = pVeffect->pUVs;
    s32 *pRGBAs = (s32 *) pVeffect->pRGBAs;
    sVec3 *pXYZsTemp = pXYZs;
    sVec2 *pUVsTemp = pUVs;
    s32 *pRGBAsTemp = pRGBAs;

    pRun = pVeffect->pMiscPtr;
    pElectric = pVeffect->pMiscInfo;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();

    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);

    XBlendFunc(0, pElectric->blend);
    XEnable(X_BLEND);
    XEnable(X_CLIPPING);

    XSetTexture(0, pVeffect->pXTX[0]);

    sd = gPSysClass.rotateTable[0].x;
    cd = gPSysClass.rotateTable[0].y;

    originOffset.x = cd - sd;
    originOffset.y = sd + cd;

    if (pVeffect->totalTime > pElectric->globalFade) {
        colourGlobal -= (pVeffect->totalTime - pElectric->globalFade) / (pVeffect->lifetime - pElectric->globalFade);
        if (colourGlobal < 0.0f) {
            colourGlobal = 0.0f;
        }
    }

    for (beamCt = 0; beamCt < pElectric->numCrackles; beamCt++) {
        sVec3 vector[4];
        sVec3 tempVec;
        sVec3 norm = { 0.0f, 0.0f, 1.0f };
        f32 stepScal;
        sVec3 normalised;

        numVertices = pElectric->numBeamParts * 2 + 2;

        if (gGameVar.gameTimeMS > pRun->timeWhenEnds) {
            sDestructEntry *pEntry = pVeffect->pParent;

            VeffectSpecialAdElectricBeamSetup(pRun, pElectric, pEntry);
        }

        pRun->colourGlobal = colourGlobal;

        stepScal = 1.0f / pElectric->numBeamParts;
        Vec3_Sub(&curPosStep, &pRun->endpos, &pRun->startpos);
        Vec3_Scale(&curPosStep, stepScal);
        spriteLen = Vec3_Len(&curPosStep);

        Vec3_NormCopy(&normalised, &curPosStep);
        ParticleSystemBuildMat(&pRun->mat, &normalised);

        for (ct = 0; ct < pElectric->numBeamParts; ct++) {
            lifePoint = (gGameVar.gameTimeMS - pRun->timeWhenStarted) / pRun->lifetime;
            if (lifePoint < 0.0f) {
                lifePoint = 0.0f;
            }
            if (lifePoint > 1.0f) {
                lifePoint = 1.0f;
            }

            tempColour.x = pElectric->RGBA1.x * (1.0f - lifePoint) + pElectric->RGBA2.x * lifePoint;
            tempColour.y = pElectric->RGBA1.y * (1.0f - lifePoint) + pElectric->RGBA2.y * lifePoint;
            tempColour.z = pElectric->RGBA1.z * (1.0f - lifePoint) + pElectric->RGBA2.z * lifePoint;
            tempColour.w = pElectric->RGBA1.w * (1.0f - lifePoint) + pElectric->RGBA2.w * lifePoint;

            tempColour.w *= pRun->colourGlobal;

            if (pElectric->blend == X_BLEND_ADDITIVE) {
                f32 alpha = tempColour.w / 255.0f;

                colour = (u8) (tempColour.x * alpha) | ((u8) (tempColour.y * alpha) << 8)
                        | ((u8) (tempColour.z * alpha) << 16) | ((u8) tempColour.w << 24);
            } else {
                colour = (u8) tempColour.x | ((u8) tempColour.y << 8)
                        | ((u8) tempColour.z << 16) | ((u8) tempColour.w << 24);
            }

            pRun->wobble.x = VeffectRandom(-pElectric->deviation.x, pElectric->deviation.x);
            pRun->wobble.y = VeffectRandom(-pElectric->deviation.y, pElectric->deviation.y);
            pRun->wobble.z = VeffectRandom(-pElectric->deviation.z, pElectric->deviation.z);
            Vec3_Scale(&pRun->wobble, spriteLen);

            if (ct == 0) {
                tempVec.z = 0.0f;
                tempVec.x = -originOffset.y * pElectric->width;
                tempVec.y = 0.0f;
                Vec3_MulMat(&vector[0], &tempVec, &pRun->mat);

                tempVec.x = originOffset.x * pElectric->width;
                tempVec.y = 0.0f;
                Vec3_MulMat(&vector[1], &tempVec, &pRun->mat);

                Vec3_Copy(&curPos, &pRun->startpos);

                Vec3_Add(&vector[0], &vector[0], &curPos);
                Vec3_Add(&vector[1], &vector[1], &curPos);

                Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
                Vec3_MulMat43(&vector[1], &vector[1], pViewMat);
            } else {
                Vec3_Add(&curPos, &curPos, &curPosStep);
            }

            tempVec.y = 0.0f;
            tempVec.x = -originOffset.x * pElectric->width;
            tempVec.z = originOffset.y * spriteLen;
            Vec3_Add(&tempVec, &tempVec, &pRun->wobble);
            Vec3_MulMat(&vector[2], &tempVec, &pRun->mat);

            tempVec.x = originOffset.y * pElectric->width;
            tempVec.z = originOffset.x * spriteLen;
            Vec3_Add(&tempVec, &tempVec, &pRun->wobble);
            Vec3_MulMat(&vector[3], &tempVec, &pRun->mat);

            Vec3_Add(&vector[2], &vector[2], &curPos);
            Vec3_Add(&vector[3], &vector[3], &curPos);

            Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
            Vec3_MulMat43(&vector[3], &vector[3], pViewMat);

            if (ct == 0) {
                pXYZs->x = vector[0].x;
                pXYZs->y = vector[0].y;
                pXYZs->z = vector[0].z;
                pXYZs++;

                pXYZs->x = vector[1].x;
                pXYZs->y = vector[1].y;
                pXYZs->z = vector[1].z;
                pXYZs++;

                pXYZs->x = vector[2].x;
                pXYZs->y = vector[2].y;
                pXYZs->z = vector[2].z;
                pXYZs++;

                pXYZs->x = vector[3].x;
                pXYZs->y = vector[3].y;
                pXYZs->z = vector[3].z;
                pXYZs++;

                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
                *pRGBAs++ = colour;
                *pRGBAs++ = colour;

                pUVs += 4;
            } else {
                pXYZs->x = vector[2].x;
                pXYZs->y = vector[2].y;
                pXYZs->z = vector[2].z;
                pXYZs++;

                pXYZs->x = vector[3].x;
                pXYZs->y = vector[3].y;
                pXYZs->z = vector[3].z;
                pXYZs++;

                *pRGBAs++ = colour;
                *pRGBAs++ = colour;

                pUVs += 2;
            }
        }

        XVertexPointer((f32 *) pXYZsTemp, sizeof(sVec3));
        XColorPointer((u8 *) pRGBAsTemp, 4);
        XTexCoordPointer(0, (f32 *) pUVsTemp, sizeof(sVec2));
        XEdgeFlagPointer((s8 *) pEdges, 1);

        XDrawArrays(X_TRIANGLE_STRIP, 0, numVertices);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        pXYZsTemp = pXYZs;
        pRGBAsTemp = pRGBAs;
        pUVsTemp = pUVs;

        pRun++;
    }

    XDisable(X_CLIPPING);

    XEnable(X_CULL_FACE);
    XDepthMask(true);

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectTypeBlobsplashSetup

Allocates the splashes of a blob effect and puts each at a random place on the screen
================
*/
void VeffectTypeBlobsplashSetup(sVeffect *pVeffect, void *pRes, u32 numBlobs)
{
    s8 *pEdges;
    sVec2 *pUVs;
    u32 ct;
    sVeffectBlobsplashRun *pRun;

    // three polygons with four corners each for a blob
    MemBlockAllocLo((memHandle *) &pVeffect->pEdges,
            numBlobs * (12 * (sizeof(s8) + sizeof(sVec2) + sizeof(u32) + sizeof(sVec3)) + sizeof(sVeffectBlobsplashRun)));

    pVeffect->pUVs = (sVec2 *) (pVeffect->pEdges + numBlobs * 12);
    pVeffect->pRGBAs = (u32 *) (pVeffect->pUVs + numBlobs * 12);
    pVeffect->pXYZs = (sVec3 *) (pVeffect->pRGBAs + numBlobs * 12);
    pVeffect->pRunTime = pVeffect->pXYZs + numBlobs * 12;

    memset(pVeffect->pRunTime, 0, numBlobs * sizeof(sVeffectBlobsplashRun));

    pEdges = pVeffect->pEdges;
    pUVs = pVeffect->pUVs;
    pRun = pVeffect->pRunTime;

    for (ct = 0; ct < numBlobs; ct++) {
        s32 ct2;

        for (ct2 = 0; ct2 < 3; ct2++) {
            *pEdges++ = 1;
            *pEdges++ = 0;
            *pEdges++ = 0;
            *pEdges++ = 0;

            pUVs->x = 0.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 0.0f;
            pUVs->y = 1.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 1.0f;
            pUVs++;
        }

        pRun->pos.z = 40.0f;
        pRun->pos.x = pRun->pos.z * VeffectRandom(-0.5f, 0.5f);
        pRun->pos.y = pRun->pos.z * VeffectRandom(-0.5f, 0.5f);

        pRun->width.x = VeffectRandom(((sVeffectBlobsplash *) pRes)->widthMax.x, ((sVeffectBlobsplash *) pRes)->widthMax.x * 0.5f);
        pRun->width.y = VeffectRandom(((sVeffectBlobsplash *) pRes)->widthMax.y, ((sVeffectBlobsplash *) pRes)->widthMax.y * 0.5f);
        pRun->height.x = VeffectRandom(((sVeffectBlobsplash *) pRes)->heightMax.x, ((sVeffectBlobsplash *) pRes)->heightMax.x * 0.5f);
        pRun->height.y = VeffectRandom(((sVeffectBlobsplash *) pRes)->heightMax.y, ((sVeffectBlobsplash *) pRes)->heightMax.y * 0.5f);

        pRun->time = gGameVar.gameTimeMS
                + (u32) VeffectRandom(((sVeffectBlobsplash *) pRes)->durationMax, ((sVeffectBlobsplash *) pRes)->durationMin);

        pRun++;
    }
}

/*
================
VeffectTypeBlobsplash

Draws splashes on the screen, eight-sided pieces of the picture behind them. One whose time is over fades and starts again somewhere else
================
*/
void VeffectTypeBlobsplash(sVeffect *pVeffect)
{
    u32 ct;
    sVec3 *pXYZs = pVeffect->pXYZs;
    sVec2 *pUVs = pVeffect->pUVs;
    u32 *pRGBAs = pVeffect->pRGBAs;
    u32 done = 0;
    sVeffectBlobsplash *pBlobsplash = pVeffect->pMiscInfo;
    sVeffectBlobsplashRun *pRun = pVeffect->pRunTime;
    f32 alphaMod = 1.0f;
    f32 centreX;
    f32 centreY;
    f32 uvStop;
    f32 fovFix;
    f32 fovFixZ;
    f32 fovDivisorX;
    f32 fovDivisorY;

    fovDivisorX = 55.0f / gXG4CameraVar.XG4Camera[gWorldRender.cameraNum].fov;
    fovFix = fovDivisorX;
    fovDivisorY = XGetFloat(X_FLOAT_ASPECT_RATIO) * fovDivisorX;

    if (gMainVar.BasicTVMode == X_TV_MODE_PAL) {
        centreX = 0.5f;
        centreY = 0.5f;
        uvStop = 1.0f;
    } else {
        centreX = 0.5f;
        centreY = 0.44f;
        fovDivisorY *= 0.875f;
        fovDivisorX *= 0.96f;
        uvStop = 0.87f;
    }

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();

    // the blobs fade away in the last half second
    if (pVeffect->lifetime > 0.0f) {
        if (pVeffect->totalTime > pVeffect->lifetime - 0.5f) {
            alphaMod = pVeffect->totalTime - (pVeffect->lifetime - 0.5f);
            alphaMod *= 2.0f;
            alphaMod = 1.0f - alphaMod;
            if (alphaMod < 0.0f) {
                alphaMod = 0.0f;
            }
        }
    }

    for (ct = 0; ct < pBlobsplash->numBlobs; ct++) {
        f32 optValue1;
        f32 optValue2;
        f32 optValue3;
        f32 optValue4;
        f32 optValue5;
        f32 optValue6;
        f32 optValue7;
        f32 optValue8;
        u32 colour;
        f32 alpha;

        alpha = 255.0f;

        if (gGameVar.gameTimeMS > pRun->time - 300) {
            alpha = gGameVar.gameTimeMS - (pRun->time - 300);
            alpha /= 1.176f;
            alpha = 255.0f - alpha;

            if (alpha > 255.0f) {
                alpha = 255.0f;
            }

            if (alpha < 0.0f) {
                alpha = 0.0f;
            }

            if (gGameVar.gameTimeMS >= pRun->time) {
                pRun->pos.z = 40.0f;
                pRun->pos.x = pRun->pos.z * VeffectRandom(-0.5f, 0.5f);
                pRun->pos.y = pRun->pos.z * VeffectRandom(-0.5f, 0.5f);
                pRun->time = gGameVar.gameTimeMS + (u32) VeffectRandom(pBlobsplash->durationMax, pBlobsplash->durationMin);

                alpha = 0.0f;
            }
        }

        colour = ((u32) (alpha * alphaMod) << 24) + 0x00FFFFFF;

        fovFixZ = pRun->pos.z * fovFix;

        // the corners of the octagon: half its width and height, and a third of that
        optValue1 = pRun->width.x / 3.0f;
        optValue2 = pRun->width.y / 3.0f;
        optValue3 = pRun->height.x;
        optValue4 = pRun->height.y;
        optValue5 = pRun->height.x / 3.0f;
        optValue6 = pRun->height.y / 3.0f;
        optValue7 = pRun->width.x;
        optValue8 = pRun->width.y;

        done += 3;

        pXYZs->x = pRun->pos.x - optValue1;
        pXYZs->y = pRun->pos.y + optValue3;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x + optValue1;
        pXYZs->y = pRun->pos.y + optValue3;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x + optValue8;
        pXYZs->y = pRun->pos.y - optValue6;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x + optValue8;
        pXYZs->y = pRun->pos.y + optValue5;
        pXYZs->z = fovFixZ;
        pXYZs++;

        pUVs->x = centreX + (pRun->pos.x - optValue1) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y - optValue3) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x + optValue1) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y - optValue3) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x + optValue8) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y + optValue6) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x + optValue8) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y - optValue5) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        pXYZs->x = pRun->pos.x - optValue1;
        pXYZs->y = pRun->pos.y + optValue3;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x + optValue8;
        pXYZs->y = pRun->pos.y - optValue6;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x - optValue1;
        pXYZs->y = pRun->pos.y - optValue4;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x + optValue2;
        pXYZs->y = pRun->pos.y - optValue4;
        pXYZs->z = fovFixZ;
        pXYZs++;

        pUVs->x = centreX + (pRun->pos.x - optValue1) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y - optValue3) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x + optValue8) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y + optValue6) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x - optValue1) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y + optValue4) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x + optValue2) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y + optValue4) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        pXYZs->x = pRun->pos.x - optValue1;
        pXYZs->y = pRun->pos.y - optValue4;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x - optValue7;
        pXYZs->y = pRun->pos.y - optValue6;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x - optValue1;
        pXYZs->y = pRun->pos.y + optValue3;
        pXYZs->z = fovFixZ;
        pXYZs++;
        pXYZs->x = pRun->pos.x - optValue7;
        pXYZs->y = pRun->pos.y + optValue5;
        pXYZs->z = fovFixZ;
        pXYZs++;

        pUVs->x = centreX + (pRun->pos.x - optValue1) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y + optValue4) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x - optValue7) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y + optValue6) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x - optValue1) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y - optValue3) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;
        pUVs->x = centreX + (pRun->pos.x - optValue7) / fovFixZ * fovDivisorX;
        pUVs->y = centreY - (pRun->pos.y - optValue5) / fovFixZ * fovDivisorY;
        if (pUVs->y > uvStop) {
            pUVs->y = uvStop;
        }
        pUVs++;

        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;
        *pRGBAs++ = colour;

        pRun++;
    }

    if (done) {
        XSetTexture(0, NULL);

        XDisable(X_LIGHTING);
        XDepthMask(false);
        XDisable(X_CULL_FACE);
        XDisable(X_DEPTH_TEST);

        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XSetTexture(0, (sXTexture *) -1);    // the picture that is being drawn

        XVertexPointer((f32 *) pVeffect->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pVeffect->pRGBAs, 4);
        XTexCoordPointer(0, (f32 *) pVeffect->pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pVeffect->pEdges, 1);

        XTexClamp(X_CLAMP_CLAMP);

        XDrawArrays(X_TRIANGLE_STRIP, 0, done * 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XEnable(X_CULL_FACE);
        XDepthMask(true);
        XEnable(X_DEPTH_TEST);
    }

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VeffectShowNormals

Draws the axes of all effects within 200 units of the first camera, for debugging
================
*/
void VeffectShowNormals(void)
{
    sVec3 delta;
    sVeffect *pVeffect = gVeffectVar.pVeffectList;

    if (gVeffectVar.showNormals) {
        while (pVeffect) {
            Vec3_Sub(&delta, &pVeffect->pos, &gXG4CameraVar.XG4Camera[0].pos);

            if (Vec3_Len(&delta) < 200.0f) {
                VeffectNormal(pVeffect);
            }

            pVeffect = pVeffect->pNext;
        }
    }
}

/*
================
VeffectNormal

Draws the axes of an effect, the z axis with an arrow head
================
*/
void VeffectNormal(sVeffect *pVeffect)
{
    sVec3 pos;
    sMat33 mat;
    sVec3 normEnd = { 0.0f, 0.0f, 4.0f };
    sVec3 normLeft = { -1.0f, 0.0f, 3.0f };
    sVec3 normRight = { 1.0f, 0.0f, 3.0f };
    sVec3 up = { 0.0f, 3.0f, 0.0f };
    sVec3 right = { 2.0f, 0.0f, 0.0f };
    sVec3 vertices[8];
    sVec3 thick = { 0.03f, 0.03f, 0.03f };

    Mat33_Copy(&mat, &pVeffect->mat);
    Vec3_Copy(&pos, &pVeffect->pos);

    Vec3_MulMat(&normEnd, &normEnd, &mat);
    Vec3_MulMat(&normLeft, &normLeft, &mat);
    Vec3_MulMat(&normRight, &normRight, &mat);
    Vec3_Add(&normEnd, &normEnd, &pos);
    Vec3_Add(&normLeft, &normLeft, &pos);
    Vec3_Add(&normRight, &normRight, &pos);

    Vec3_MulMat(&up, &up, &mat);
    Vec3_MulMat(&right, &right, &mat);
    Vec3_Add(&up, &up, &pos);
    Vec3_Add(&right, &right, &pos);

    // BUG: nothing sets the vertices
    XG4CameraDebugDrawLine(&vertices[0], &vertices[5], &thick, 0xFFFFFFFF);
    XG4CameraDebugDrawLine(&vertices[1], &vertices[6], &thick, 0xFFFFFFFF);
    XG4CameraDebugDrawLine(&vertices[2], &vertices[7], &thick, 0xFFFFFFFF);
    XG4CameraDebugDrawLine(&vertices[3], &vertices[4], &thick, 0xFFFFFFFF);

    thick.x = 0.02f;
    thick.y = 0.02f;
    thick.z = 0.02f;
    XG4CameraDebugDrawLine(&pos, &normEnd, &thick, 0xFFFF4040);
    XG4CameraDebugDrawLine(&normEnd, &normLeft, &thick, 0xFFFF4040);
    XG4CameraDebugDrawLine(&normEnd, &normRight, &thick, 0xFFFF4040);

    XG4CameraDebugDrawLine(&pos, &up, &thick, 0xFF40FF40);

    XG4CameraDebugDrawLine(&pos, &right, &thick, 0xFF4040FF);
}

/*
================
VeffectSetupSpecialFullScreen

Allocates the four turning layers of a level's special texture, if it has one
================
*/
void VeffectSetupSpecialFullScreen(void)
{
    s8 *pEdges;
    sVec2 *pUVs;

    gVeffectVar.pSpecialEdges = NULL;

    if (gLevelVar.pLevelRes->pTextureSpecial) {
        u32 ct;

        // 16 edge flags, 16 texture coordinates, 16 colours and 16 vertices
        MemBlockAllocLo((memHandle *) &gVeffectVar.pSpecialEdges, 416);

        gVeffectVar.pSpecialUVs = (sVec2 *) (gVeffectVar.pSpecialEdges + 16);
        gVeffectVar.pSpecialRGBAs = (u32 *) (gVeffectVar.pSpecialEdges + 144);
        gVeffectVar.pSpecialXYZs = (sVec3 *) (gVeffectVar.pSpecialEdges + 208);

        pEdges = gVeffectVar.pSpecialEdges;
        pUVs = gVeffectVar.pSpecialUVs;

        for (ct = 0; ct < 4; ct++) {
            *pEdges++ = 1;
            *pEdges++ = 0;
            *pEdges++ = 0;
            *pEdges++ = 0;

            pUVs->x = 0.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 0.0f;
            pUVs->y = 1.0f;
            pUVs++;
            pUVs->x = 1.0f;
            pUVs->y = 1.0f;
            pUVs++;

            gVeffectVar.specialRot[ct] = VeffectRandom(0.0f, 1023.0f);
        }

        gVeffectVar.specialUVScroll.x = 0.0f;
        gVeffectVar.specialUVScroll.y = 0.0f;
    }

    gVeffectVar.specialFlag = 0;
}

/*
================
VeffectTermSpecialFullScreen

Frees the layers of the special texture
================
*/
void VeffectTermSpecialFullScreen(void)
{
    if (gLevelVar.pLevelRes->pTextureSpecial) {
        MemBlockFree((memHandle *) &gVeffectVar.pSpecialEdges);
        gVeffectVar.pSpecialEdges = NULL;
    }
}

/*
================
VeffectRenderSpecialFullScreen

Draws the fade of the screen and, while the camera flies over the track before a race, the level's special texture in four layers.
Some scenes of four levels are left out
================
*/
void VeffectRenderSpecialFullScreen(u32 screen)
{
    sVec3 *pXYZs = gVeffectVar.pSpecialXYZs;
    s32 *pRGBAs = (s32 *) gVeffectVar.pSpecialRGBAs;
    u32 ct;

    RenderAdditiveFade(screen);
    ResetAdditiveFade(screen);

    if (!gLevelVar.pLevelRes->pTextureSpecial) {
        return;
    }

    if (gGameVar.gameState != GAME_STATE_RACEFLYBY) {
        return;
    }

    if (gGameVar.raceInfo.levelNo == 17 || gGameVar.raceInfo.levelNo == 18) {
        if (gXG4CameraVar.introScene >= 5 && gXG4CameraVar.introScene <= 7) {
            return;
        }
    }

    if (gGameVar.raceInfo.levelNo == 19 || gGameVar.raceInfo.levelNo == 20) {
        if (gXG4CameraVar.introScene == 6 || gXG4CameraVar.introScene == 7) {
            return;
        }
    }

    if (gVeffectVar.specialFlag) {
        for (ct = 0; ct < 4; ct++) {
            gVeffectVar.specialRot[ct] = VeffectRandom(0.0f, 1023.0f);
        }
        gVeffectVar.specialFlag = 0;
    }

    XSetTexture(0, gLevelVar.pLevelRes->pTextureSpecial);

    XDisable(X_LIGHTING);
    XDepthMask(false);
    XDisable(X_CULL_FACE);

    XEnable(X_BLEND);
    XEnable(X_CLIPPING);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XTexClamp(X_CLAMP_REPEAT);

    XDisable(X_DEPTH_TEST);

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();

    gVeffectVar.specialUVScroll.x += 0.0016f;
    if (gVeffectVar.specialUVScroll.x > 1.0f) {
        gVeffectVar.specialUVScroll.x = 0.0f;
    }
    if (gVeffectVar.specialUVScroll.y > 1.0f) {
        gVeffectVar.specialUVScroll.y = 0.0f;
    }

    for (ct = 0; ct < 4; ct++) {
        sVec3 pos;
        f32 cd;
        f32 sd;
        f32 sizeY = 10.0f;

        sd = gPSysClass.rotateTable[gVeffectVar.specialRot[ct]].x;
        cd = gPSysClass.rotateTable[gVeffectVar.specialRot[ct]].y;

        pos.z = ct * 2.0f + 20.0f;

        pXYZs->x = sizeY * cd + -sizeY * -sd;
        pXYZs->y = sizeY * sd + -sizeY * cd;
        pXYZs->z = pos.z;
        pXYZs++;
        pXYZs->x = -sizeY * cd + -sizeY * -sd;
        pXYZs->y = -sizeY * sd + -sizeY * cd;
        pXYZs->z = pos.z;
        pXYZs++;
        pXYZs->x = sizeY * cd + sizeY * -sd;
        pXYZs->y = sizeY * sd + sizeY * cd;
        pXYZs->z = pos.z;
        pXYZs++;
        pXYZs->x = -sizeY * cd + sizeY * -sd;
        pXYZs->y = -sizeY * sd + sizeY * cd;
        pXYZs->z = pos.z;
        pXYZs++;

        *pRGBAs = 0xFF808080;
        pRGBAs++;
        *pRGBAs = 0xFF808080;
        pRGBAs++;
        *pRGBAs = 0xFF808080;
        pRGBAs++;
        *pRGBAs = 0xFF808080;
        pRGBAs++;
    }

    XVertexPointer((f32 *) gVeffectVar.pSpecialXYZs, sizeof(sVec3));
    XColorPointer((u8 *) gVeffectVar.pSpecialRGBAs, 4);
    XTexCoordPointer(0, (f32 *) gVeffectVar.pSpecialUVs, sizeof(sVec2));
    XEdgeFlagPointer(gVeffectVar.pSpecialEdges, 1);

    XMatrixMode(X_TEXTURE0);
    XLoadIdentity();
    XTranslate(gVeffectVar.specialUVScroll.x, gVeffectVar.specialUVScroll.y, 0.0f);
    XEnable(X_TEXTURE_MATRIX_0);

    XDrawArrays(X_TRIANGLE_STRIP, 0, 16);

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    XEdgeFlagPointer(NULL, 0);

    XDisable(X_TEXTURE_MATRIX_0);
    XEnable(X_CULL_FACE);
    XDisable(X_CLIPPING);
    XDepthMask(true);

    XMatrixMode(X_VIEW);
    XPopMatrix();
}
