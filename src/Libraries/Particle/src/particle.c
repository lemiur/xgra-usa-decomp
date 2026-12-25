// particle.c -- particle systems: emits, moves, collides, colours and draws the particles of every kind of system

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "utility/inc/utility.h"
#include "maths/inc/mathtrig.h"
#include "x/inc/xsimple_ps2.inl"

static void ParticleSystemInitGeneric(sParticleSystem *pSystem, s32 number);
static void ParticleSystemUpdateGeneric(sParticleSystem *pSystem, f32 timeDelta);
static void ParticleSystemRenderGeneric(sParticleSystem *pSystem, sMat43 *pViewMat);
static void ParticleSystemRenderGenericWorld(sParticleSystem *pSystem, sMat43 *pViewMat);
static void ParticleSystemRenderStrips(sParticleSystem *pSystem, sMat43 *pViewMat);
static void ParticleSystemRenderBanners(sParticleSystem *pSystem, sMat43 *pViewMat);
static void ParticleSystemRenderShock(sParticleSystem *pSystem, sMat43 *pViewMat);
static void ParticleSystemRenderPoint(sParticleSystem *pSystem, sMat43 *pViewMat);
static void ParticleSystemRenderLine(sParticleSystem *pSystem, sMat43 *pViewMat);
static void ParticleSystemRenderXMD(sParticleSystem *pSystem, sMat43 *pViewMat);
static f32 ParticleSystemGetRampValue(f32 time, sParticleSystemRamp *pRamp, s32 type);
static void ParticleSystemUpdateExtents(sParticleSystem *pSystem, sVec3 *pVector);

f32 gBBf = 0.1f;
s32 gRot = 0;
f32 gz = 0.0f;
f32 gz2 = 0.0f;
f32 gAll = 0.0f;
f32 gwidthMod = 1.0f;
f32 gheightMod = 1.0f;
f32 gKill = 1.0f;
s32 gfn = 0;
f32 gPos = 1.0f;
s32 gAngg = 0;
f32 tmTestF = 1.0f;
u32 gCamDBG = 0;
sMat33 gMat;
sVec3 gAllPos;
sVec3 gforce;
sVec3 gBuildMat;

/*
================
ParticleSystemInit

Clears the class and fills the table of sines and cosines, a full circle in 1024 steps
================
*/
void ParticleSystemInit(void)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    u32 angle;

    pPSysClass->pFirst = NULL;
    pPSysClass->nextUniqueId = 0;
    pPSysClass->numActiveSystems = 0;

    pPSysClass->numSystemsRendered = 0;
    pPSysClass->numSystemsRejected = 0;

    pPSysClass->cameraNum = 0;
    pPSysClass->cameraMax = 1;
    pPSysClass->viewMatValid = 0;

    pPSysClass->updated = 0;

    for (angle = 0; angle < 1024; angle++) {
        pPSysClass->rotateTable[angle].x = sinf(angle * 0.00613592f);
        pPSysClass->rotateTable[angle].y = cosf(angle * 0.00613592f);
    }

    Vec3_Set(&pPSysClass->extentsMax[0], 0.9f, 0.6f, 1500.0f);
    Vec3_Set(&pPSysClass->extentsMin[0], 0.9f, 0.6f, 1500.0f);
}

/*
================
ParticleSystemLevelInit

Starts the particle systems of a level, and notes where the camera is
================
*/
void ParticleSystemLevelInit(sParticleSystemInstanceHeader *pInstances, sMat33 *pCameraMat, sVec3 *pCameraPos)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;

    pPSysClass->pInstances = pInstances;

    pPSysClass->pCameraMat = pCameraMat;
    pPSysClass->pCameraPos = pCameraPos;

    pPSysClass->updated = 0;
    pPSysClass->updatedTimeDelta1 = 0.0f;
    pPSysClass->updatedTimeDelta2 = 0.0f;

    ParticleSystemInstanceInit(pInstances);
}

/*
================
ParticleSystemLevelTerm

Ends all particle systems
================
*/
void ParticleSystemLevelTerm(sParticleSystemInstanceHeader *pInstances)
{
    ParticleSystemInstanceTerm(pInstances);

    ParticleSystemTerm();
}

/*
================
ParticleSystemTerm

Frees all particle systems
================
*/
void ParticleSystemTerm(void)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystem *pSystem;
    sParticleSystem *pNext;

    pSystem = pPSysClass->pFirst;

    while (pSystem) {
        pNext = pSystem->pNext;

        MemBlockFree((memHandle *) &pSystem);

        pPSysClass->numActiveSystems--;

        pSystem = pNext;
    }

    pPSysClass->pFirst = NULL;
}

/*
================
ParticleSystemInitClip

Sets how much a camera sees, for the test whether a system is in the picture
================
*/
void ParticleSystemInitClip(s32 cameraNum, s32 cameraMax, sVec3 *pExtentsMin, sVec3 *pExtentsMax)
{
    Vec3_Copy(&gPSysClass.extentsMin[cameraNum], pExtentsMin);
    Vec3_Copy(&gPSysClass.extentsMax[cameraNum], pExtentsMax);

    gPSysClass.cameraMax = cameraMax;
}

/*
================
ParticleSystemSetCamera

Notes the view matrix of a camera, and the parts of the level (sel) that it shows
================
*/
void ParticleSystemSetCamera(s32 cameraNum, u32 sel)
{
    XMatrixMode(X_VIEW);
    XGetMatrix43(&gPSysClass.viewMat[cameraNum]);

    gPSysClass.viewMatValid = 1;
    gPSysClass.selection[cameraNum] = sel;
}

/*
================
ParticleSystemAdd

Creates a particle system from its description, with its particles and vertices in one block. energy isn't 0 for the system of
another's particle. The pointer at pOriginator is cleared when the system ends
================
*/
sParticleSystem *ParticleSystemAdd(sParticleSystemDesc *pDesc, sVec3 *pPos, s32 maxParticles, sVec3 *pNormal,
        f32 energy, sParticleSystemEmitter *pEmitter, void *pOriginator, s32 flags)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystem *pSystem = NULL;
    u32 particlesOffset;
    u32 xyzOffset;
    u32 uvOffset;
    u32 RGBOffset;
    u32 edgeListOffset;
    u32 dataSize;
    s8 *pEdges;
    sVec2 *pUVs;
    s32 i;
    sVec3 basis;
    s32 widthTex;
    s32 heightTex;
    u32 ct;
    u32 realTexture;

    if (maxParticles == 0) {
        maxParticles = pDesc->maxParticles;
    }

    maxParticles = ABS(maxParticles);

    if (pDesc->pTexture == NULL || pDesc->pTexture == (sXTexture *) -1
            || pDesc->pTexture == (sXTexture *) -2) {
        realTexture = 0;
    } else {
        realTexture = 1;
    }

    particlesOffset = (sizeof(sParticleSystem) + 15) & 0xFFFFFFF0;

    if (pDesc->pTexture || pDesc->genericType == PARTICLE_POINT || pDesc->genericType == PARTICLE_LINE) {
        xyzOffset = (maxParticles * sizeof(sParticle) + particlesOffset + 15) & 0xFFFFFFF0;

        if (pDesc->animFlags & 1) {
            uvOffset = (maxParticles * 8 * sizeof(sVec3) + xyzOffset + 15) & 0xFFFFFFF0;
        } else {
            uvOffset = (maxParticles * 4 * sizeof(sVec3) + xyzOffset + 15) & 0xFFFFFFF0;
        }

        RGBOffset = (uvOffset + maxParticles * 4 * sizeof(sVec2) + 15) & 0xFFFFFFF0;
        edgeListOffset = (RGBOffset + maxParticles * 4 * sizeof(u32) + 15) & 0xFFFFFFF0;
        dataSize = (edgeListOffset + maxParticles * 4 * sizeof(s8) + 15) & 0xFFFFFFF0;

        if (!MemBlockAllocLo((memHandle *) &pSystem, dataSize)) {
            return NULL;
        }

        pSystem->pParticles = (sParticle *) ((int) pSystem + particlesOffset);
        pSystem->pXYZs = (sVec3 *) ((int) pSystem + xyzOffset);
        pSystem->pUVs = (sVec2 *) ((int) pSystem + uvOffset);
        pSystem->pRGBAs = (u32 *) ((int) pSystem + RGBOffset);
        pSystem->pEdges = (s8 *) ((int) pSystem + edgeListOffset);
    }
    if (pDesc->pXMD) {
        xyzOffset = (maxParticles * sizeof(sParticle) + particlesOffset + 15) & 0xFFFFFFF0;

        MemBlockAllocLo((memHandle *) &pSystem, xyzOffset);

        pSystem->pParticles = (sParticle *) ((int) pSystem + particlesOffset);
    }

    pSystem->numberAlive = 0;
    pSystem->maxParticles = maxParticles;
    pSystem->pDesc = pDesc;
    pSystem->uniqueId = pPSysClass->nextUniqueId++;
    pSystem->timeSinceStart = 0.0f;
    pSystem->particlesSinceStart = 0;
    pSystem->alive = 1;
    pSystem->speedScale = Vec3_Len(pNormal);
    pSystem->moveWithEmitter = pDesc->moveWithEmitter;
    pSystem->hasChild = 0;
    pSystem->decayedChild = 0;
    pSystem->stripParticle = 0;
    pSystem->stripControl = 0;
    pSystem->bannerControl = 0;
    pSystem->energyScale = 1.0f;
    pSystem->optimiseStep = 1.0f;
    pSystem->timeLastEmitted = 0.0f;
    pSystem->renderFreezeUpdate = 0;
    pSystem->distanceReject = 0.0f;
    pSystem->flags = flags;
    pSystem->velocityRampScale = 1.0f;
    pSystem->lifePointRender = 2.0f;
    pSystem->suspendLifepoint = 0.0f;
    pSystem->suspendVelocity = 0.0f;
    pSystem->suspendFlags = 0;
    pSystem->sizeScale = 1.0f;

    pSystem->renderElsewhere = 0;
    pSystem->renderBias = 0;
    pSystem->renderWorld = 0;
    pSystem->update = 1;
    pSystem->pause = 0;

    pSystem->wiggleDisable = 0;
    pSystem->updateMode = 0;

    pSystem->selection = 0;
    pSystem->selectionTest = 0;

    pSystem->emitterScale = 1.0f;

    for (ct = 0; ct < 4; ct++) {
        pSystem->render[ct] = 1;

        if (pDesc->cullFar == 0.0f && pDesc->cullNear == 0.0f) {
            pSystem->cullFlags = 0;
            pSystem->cullMin = 0;
            pSystem->cullState[ct] = PARTICLE_CULL_NEAR;
            pSystem->cullAmount[ct] = 1.0f;
            pSystem->cullDist[ct] = 0.0f;
            pSystem->zClip = 0;
        } else {
            pSystem->cullFlags = 4;
            pSystem->cullMin = pDesc->cullNear;
            pSystem->cullState[ct] = PARTICLE_CULL_NEAR;
            pSystem->cullAmount[ct] = 1.0f;
            pSystem->cullDist[ct] = 0.0f;
            pSystem->zClip = pDesc->cullFar;
        }
    }

    pSystem->cullStateWhole = PARTICLE_CULL_NEAR;
    pSystem->cullAmountWhole = 1.0f;

    if (energy != 0.0f) {
        pSystem->maxRampVel = ParticleGetMaxRampVal(pSystem->pDesc->pInitialSpeedRamp, PARTICLE_RAMP_INITIAL_SPEED);
        pSystem->parentEnergy = energy;
        pSystem->emitTime = fabsf(pDesc->emitTime);
        pSystem->decayedChild = 1;
    } else {
        pSystem->maxRampVel = 0.0f;
        pSystem->parentEnergy = 0.0f;
        pSystem->emitTime = pDesc->emitTime;
        pSystem->decayedChild = 0;
    }

    pSystem->pOriginator = pOriginator;

    pSystem->emitterRate = pSystem->pDesc->emitterRate;
    pSystem->lastEmitted = 0.0f;
    pSystem->pEmitterData = NULL;

    pSystem->pParentParticle = NULL;

    if (pEmitter) {
        pSystem->emitterData.pPos = pEmitter->pPos;
        pSystem->emitterData.pNormal = pEmitter->pNormal;
        pSystem->emitterData.pMat = pEmitter->pMat;
        pSystem->emitterData.pOldPos = pEmitter->pOldPos;

        if (pDesc->moveWithEmitter) {
            if (pSystem->flags & VEFFECT_FLAG_PLAIN_OFFSET) {
                Vec3_Copy(&pSystem->posOffset, pPos);
            } else {
                Vec3_MulMat(&pSystem->posOffset, pPos, pEmitter->pMat);
            }
            Vec3_Add(&pSystem->emitterPos, &pSystem->posOffset, pEmitter->pPos);
        } else {
            Vec3_Copy(&pSystem->emitterPos, pPos);
        }
        Vec3_Copy(&pSystem->oldEmitPosSpawn, pEmitter->pPos);
    } else {
        Vec3_Copy(&pSystem->emitterPos, pPos);
        Vec3_Copy(&pSystem->oldEmitPosSpawn, pPos);
    }

    Vec3_Copy(&pSystem->normal, pNormal);
    Vec3_Copy(&pSystem->normalOld, pNormal);
    ParticleSystemBuildMat(&pSystem->mat, &pSystem->normal);

    Vec3_Copy(&pSystem->force, &pDesc->force);
    Vec3_Copy(&pSystem->force2, &pDesc->force2);

    Vec3_Set(&pSystem->emitterDiff, 0.0f, 0.0f, 0.0f);

    if (pDesc->forceWiggleRate != 0.0f) {
        ParticleSystemWiggleInit(&pSystem->forceWiggle, &pSystem->force, pDesc->forceWiggleSize, 0);
    }
    if (pDesc->emitterWiggleRate != 0.0f) {
        ParticleSystemWiggleInit(&pSystem->emitterWiggle, &pSystem->normal, pDesc->emitterWiggleSize, 1);
    }

    if (pDesc->velocityShape == PARTICLE_SYSTEM_VELOCITY_CONE) {
        pSystem->radius = tanf(pDesc->velocityShapeData1 * RADIANS_PER_DEGREE);
    } else {
        pSystem->radius = 0.0f;
    }

    Vec3_Normalise(&pSystem->normal);
    Vec3_Set(&basis, 1.0f, 0.0f, 0.0f);
    if (fabsf(Vec3_Dot(&basis, &pSystem->normal)) > 0.999f) {
        Vec3_Set(&basis, 0.0f, 1.0f, 0.0f);
    }
    Vec3_Cross(&pSystem->v2, &pSystem->normal, &basis);
    Vec3_Cross(&pSystem->v1, &pSystem->normal, &pSystem->v2);

    if (pPSysClass->pFirst) {
        pPSysClass->pFirst->pPrev = pSystem;
    }
    pSystem->pNext = pPSysClass->pFirst;
    pSystem->pPrev = NULL;
    pPSysClass->pFirst = pSystem;

    if (pDesc->genericType == PARTICLE_ANIMATED || pDesc->genericType == PARTICLE_ANIMATED_RANDOM) {
        f32 sdiv = Math_Sqrt(pDesc->animFrames);
        s32 ssdiv = (int) sdiv;

        if (ssdiv < sdiv) {
            pSystem->animSubDiv = ssdiv + 1;
        } else {
            pSystem->animSubDiv = ssdiv;
        }
        pSystem->animSubStep = 1.0f / pSystem->animSubDiv;
        pSystem->animFrameRate = pDesc->animRate;
    }

    pSystem->widthTexMod = 0;
    pSystem->heightTexMod = 0;

    if (realTexture) {
        widthTex = XTextureGetWidth(pDesc->pTexture);
        heightTex = XTextureGetHeight(pDesc->pTexture);
        if (widthTex != heightTex) {
            pSystem->widthTexMod = widthTex / heightTex;
            pSystem->heightTexMod = heightTex / widthTex;
            if (pSystem->widthTexMod == 0) {
                pSystem->widthTexMod = 1;
            }
            if (pSystem->heightTexMod == 0) {
                pSystem->heightTexMod = 1;
            }
        } else {
            if (pDesc->pScaleWidthRamp || pDesc->pScaleHeightRamp) {
                pSystem->widthTexMod = 1;
                pSystem->heightTexMod = 1;
            } else {
                pSystem->widthTexMod = 0;
                pSystem->heightTexMod = 0;
            }
        }

        pEdges = pSystem->pEdges;
        pUVs = pSystem->pUVs;
        for (i = 0; i < maxParticles; i++) {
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
    }

    if (pDesc->pTexture && !realTexture) {
        pEdges = pSystem->pEdges;
        for (i = 0; i < maxParticles; i++) {
            *pEdges++ = 1;
            *pEdges++ = 0;
            *pEdges++ = 0;
            *pEdges++ = 0;
        }
    }

    pSystem->tint = 1.0f;

    for (i = 0; i < maxParticles; i++) {
        pSystem->pParticles[i].alive = 0;

        pSystem->pParticles[i].lifePoint = 0.0f;

        pSystem->pParticles[i].scaleWidth = 1.0f;
        pSystem->pParticles[i].scaleHeight = 1.0f;
    }

    if (pSystem->emitTime == 0.0f) {
        if (pSystem->cullFlags && gPSysClass.viewMatValid) {
            pSystem->cullStateWhole = PARTICLE_CULL_AWAY;
            pSystem->cullAmountWhole = 0.0f;

            for (ct = 0; ct < pPSysClass->cameraMax; ct++) {
                ParticleSystemCullCheck(pSystem, &gPSysClass.viewMat[ct], ct);
            }
        }
        ParticleSystemInitGeneric(pSystem, fabsf(pSystem->emitterRate));
    }

    if (pDesc->miscFlags & 4) {
        ParticleSystemSetParticlePos(pSystem, 1.0f, 0);
    }

    pPSysClass->numActiveSystems++;

    return pSystem;
}

/*
================
ParticleSystemRemove

Frees a particle system, and those of its particles that end with it. With inform the pointer to the system is cleared
================
*/
void ParticleSystemRemove(sParticleSystem *pSystem, s32 inform)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;

    if (pPSysClass->pFirst == pSystem) {
        pPSysClass->pFirst = pSystem->pNext;
    }

    if (pSystem->pPrev) {
        pSystem->pPrev->pNext = pSystem->pNext;
    }
    if (pSystem->pNext) {
        pSystem->pNext->pPrev = pSystem->pPrev;
    }

    pPSysClass->numActiveSystems--;

    if (inform) {
        if (pSystem->pOriginator && !(pSystem->flags & VEFFECT_FLAG_KEEP_POINTER)) {
            if (pSystem->pOriginator != (void *) 0xFFFFFFFF) {
                s32 **pAddr = pSystem->pOriginator;

                *pAddr = NULL;
            }
        }
    }

    if (pSystem->hasChild) {
        s32 ct;
        s32 ct2;

        for (ct = 0; ct < pSystem->maxParticles; ct++) {
            for (ct2 = 0; ct2 < pSystem->pDesc->pChildList->numChildren; ct2++) {
                if (pSystem->pParticles[ct].alive && pSystem->pParticles[ct].pChild[ct2]) {
                    if (pSystem->pParticles[ct].pChildDesc[ct2]->diesWithParent == 0.0f) {
                        ParticleSystemRemove(pSystem->pParticles[ct].pChild[ct2], 0);
                    } else {
                        pSystem->pParticles[ct].pChild[ct2]->emitTime =
                                pSystem->pParticles[ct].pChild[ct2]->timeSinceStart
                                + pSystem->pParticles[ct].pChildDesc[ct2]->diesWithParent;

                        pSystem->pParticles[ct].pChild[ct2]->moveWithEmitter = PARTICLE_MOVE_FREE;
                    }
                    pSystem->pParticles[ct].pChild[ct2] = NULL;
                }
            }
        }
    }

    MemBlockFree((memHandle *) &pSystem);
}

/*
================
ParticleSystemPause

Stops a system where it is
================
*/
void ParticleSystemPause(sParticleSystem *pSystem, u32 flags)
{
    pSystem->pause = 1;
}

/*
================
ParticleSystemResume

Lets it go on
================
*/
void ParticleSystemResume(sParticleSystem *pSystem, u32 flags)
{
    pSystem->pause = 0;
}

/*
================
ParticleSystemStop

Ends a system: at once with type 0, otherwise when its last particle has died
================
*/
void ParticleSystemStop(sParticleSystem *pSystem, s32 type, s32 cancelMove)
{
    if (type != 0) {
        pSystem->alive = 2;

        if (cancelMove) {
            u32 ct;
            sParticle *pParticle;

            if (pSystem->moveWithEmitter) {
                // leave the particles where they are now
                for (ct = 0; ct < pSystem->maxParticles; ct++) {
                    pParticle = &pSystem->pParticles[ct];

                    if (pParticle->alive) {
                        Vec3_Copy(&pParticle->position, &pParticle->worldPosition);
                        Vec3_Copy(&pParticle->oldPosition, &pParticle->oldWorldPosition);
                    }
                }
            }
            pSystem->moveWithEmitter = PARTICLE_MOVE_FREE;
            pSystem->flags |= VEFFECT_FLAG_KEEP_POINTER;
        }
        pSystem->cullFlags |= 0x20;
    } else {
        ParticleSystemRemove(pSystem, TRUE);
    }
}

/*
================
ParticleSystemCullCheck

Works out for a camera whether a system is near enough: cullState is 0 for that, 1 where it is thinned out and 2 beyond
================
*/
void ParticleSystemCullCheck(sParticleSystem *pSystem, sMat43 *pViewMat, s32 camera)
{
    sVec3 emitterPos;

    if (pSystem->cullFlags) {
        if (pSystem->selectionTest) {
            if (!(pSystem->selection & gPSysClass.selection[camera])) {
                if (!(pSystem->cullFlags & 1)) {
                    pSystem->cullState[camera] = PARTICLE_CULL_AWAY;
                    return;
                }
            }
        }
        if (!(pSystem->cullFlags & 1)) {
            Vec3_MulMat43(&emitterPos, &pSystem->emitterPos, pViewMat);
            pSystem->cullDist[camera] = emitterPos.z;

            if ((pSystem->cullDist[camera] > pSystem->zClip && pSystem->zClip) || pSystem->cullDist[camera] < -50.0f) {
                pSystem->cullState[camera] = PARTICLE_CULL_AWAY;
            } else if (pSystem->cullDist[camera] > pSystem->cullMin) {
                f32 diff;

                diff = pSystem->zClip - pSystem->cullMin;
                pSystem->cullState[camera] = PARTICLE_CULL_THINNED;
                pSystem->cullAmount[camera] = 1.0f - (pSystem->cullDist[camera] - pSystem->cullMin) / diff;
            } else {
                pSystem->cullState[camera] = PARTICLE_CULL_NEAR;
            }
        }
        if (pSystem->render[camera]) {
            if (pSystem->cullState[camera] < pSystem->cullStateWhole) {
                pSystem->cullStateWhole = pSystem->cullState[camera];
            }
            if (pSystem->cullAmount[camera] > pSystem->cullAmountWhole) {
                pSystem->cullAmountWhole = pSystem->cullAmount[camera];
            }
        }
    }
}

/*
================
ParticleSystemUpdate

Updates all systems whose updateMode is mode. One that no camera sees only gets older
================
*/
void ParticleSystemUpdate(f32 timeDelta, u32 mode)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystem *pSystem;
    sParticleSystem *pNext;
    u32 ct;
    u32 renderIt;
    sMat43 viewMat;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);

    pPSysClass->timeDelta = timeDelta;

    pPSysClass->numSystemsRendered = 0;
    pPSysClass->numSystemsRejected = 0;

    pSystem = pPSysClass->pFirst;
    while (pSystem) {
        if (pSystem->updateMode != mode) {
            pSystem = pSystem->pNext;
            continue;
        }

        renderIt = 0;
        if (!pSystem->pause) {
            if (gPSysClass.viewMatValid) {
                if (pSystem->cullFlags) {
                    pSystem->cullStateWhole = PARTICLE_CULL_AWAY;
                    pSystem->cullAmountWhole = 0.0f;
                }
                for (ct = 0; ct < pPSysClass->cameraMax; ct++) {
                    if (pSystem->selectionTest) {
                        if (!(pSystem->selection & gPSysClass.selection[ct])) {
                            if (!(pSystem->cullFlags & 1)) {
                                pSystem->render[ct] = 0;
                            }
                        }
                    }
                    if (pSystem->cullFlags) {
                        ParticleSystemCullCheck(pSystem, &gPSysClass.viewMat[ct], ct);
                    }
                    renderIt |= pSystem->render[ct];
                }
                if (renderIt) {
                    pSystem->update = 1;
                } else {
                    pSystem->update = 0;
                }
            } else {
                pSystem->update = 1;
            }
        } else {
            pSystem->update = 0;
        }

        if (pSystem->cullStateWhole != PARTICLE_CULL_AWAY && pSystem->update) {
            if (!(pSystem->flags & VEFFECT_FLAG_ONLY_AGES)) {
                ParticleSystemUpdateGeneric(pSystem, timeDelta * pSystem->optimiseStep);
            }
        } else {
            ParticleSystemUpdateLifetimes(pSystem, timeDelta * pSystem->optimiseStep);
        }

        pNext = pSystem->pNext;

        if (!pSystem->alive) {
            // the system of a particle: the particle forgets it
            if (pSystem->pParentParticle) {
                u32 ct;

                for (ct = 0; ct < 2; ct++) {
                    if (pSystem == pSystem->pParentParticle->pChild[ct]) {
                        pSystem->pParentParticle->childSystemId[ct] = -1;
                        break;
                    }
                }
                ParticleSystemRemove(pSystem, TRUE);
            } else {
                ParticleSystemRemove(pSystem, TRUE);
            }
        }

        pSystem = pNext;
    }
}

/*
================
ParticleSystemUpdateUser

Updates one system
================
*/
void ParticleSystemUpdateUser(sParticleSystem *pSystem, f32 timeDelta)
{
    ParticleSystemUpdateGeneric(pSystem, timeDelta * pSystem->optimiseStep);

    if (!pSystem->alive) {
        // both ways are the same here
        if (pSystem->pParentParticle) {
            ParticleSystemRemove(pSystem, TRUE);
        } else {
            ParticleSystemRemove(pSystem, TRUE);
        }
    }
}

/*
================
ParticleSystemRender

Draws all systems, the ones made of models last
================
*/
void ParticleSystemRender(void)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    sParticleSystem *pSystem;
    sMat43 viewMat;

    pPSysClass->numSystemsRejected = 0;
    pPSysClass->numSystemsRendered = 0;

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);
    XPushMatrix();
    XLoadIdentity();

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();
    XDisable(X_CLIPPING);

    XAlphaFunc(X_COMP_ALWAYS, 2);

    pSystem = pPSysClass->pFirst;
    while (pSystem) {
        pDesc = pSystem->pDesc;

        if (!pSystem->renderElsewhere && pSystem->cullState[pPSysClass->cameraNum] != PARTICLE_CULL_AWAY) {
            switch (pDesc->genericType) {
            case PARTICLE_GENERIC:
            case PARTICLE_ANIMATED:
            case PARTICLE_ANIMATED_RANDOM:
                ParticleSystemRenderGeneric(pSystem, &viewMat);
                break;
            case PARTICLE_STRIP:
                ParticleSystemRenderStrips(pSystem, &viewMat);
                break;
            case PARTICLE_SHOCK:
                ParticleSystemRenderShock(pSystem, &viewMat);
                break;
            case PARTICLE_BANNER:
                ParticleSystemRenderBanners(pSystem, &viewMat);
                break;
            case PARTICLE_POINT:
                ParticleSystemRenderPoint(pSystem, &viewMat);
                break;
            case PARTICLE_LINE:
                ParticleSystemRenderLine(pSystem, &viewMat);
                break;
            case PARTICLE_XMD:
                break;
            case PARTICLE_GENERIC_WORLD:
                ParticleSystemRenderGenericWorld(pSystem, &viewMat);
                break;
            }
        }
        pSystem = pSystem->pNext;
    }
    XMatrixMode(X_VIEW);
    XPopMatrix();
    XMatrixMode(X_MODEL);
    XPopMatrix();

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);
    XPushMatrix();

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();

    pSystem = pPSysClass->pFirst;
    while (pSystem) {
        pDesc = pSystem->pDesc;

        switch (pDesc->genericType) {
        case PARTICLE_XMD:
            ParticleSystemRenderXMD(pSystem, &viewMat);
            break;
        default:
            break;
        }

        pSystem->emitterDiff.x = 0.0f;
        pSystem->emitterDiff.y = 0.0f;
        pSystem->emitterDiff.z = 0.0f;

        pSystem = pSystem->pNext;
    }

    XMatrixMode(X_VIEW);
    XPopMatrix();
    XMatrixMode(X_MODEL);
    XPopMatrix();

    XEnable(X_CLIPPING);
}

/*
================
ParticleSystemRenderIndividual

Draws one system
================
*/
void ParticleSystemRenderIndividual(sParticleSystem *pSystem)
{
    sMat43 viewMat;

    if (pSystem->numberAlive > 0) {
        XMatrixMode(X_VIEW);
        XGetMatrix43(&viewMat);

        if (pSystem->pDesc->genericType == PARTICLE_XMD) {
            XPushMatrix();
            XAlphaFunc(X_COMP_GEQUAL, 2);

            XMatrixMode(X_MODEL);
            XPushMatrix();
            XLoadIdentity();

            ParticleSystemRenderXMD(pSystem, &viewMat);
        } else {
            XPushMatrix();
            XLoadIdentity();

            XMatrixMode(X_MODEL);
            XPushMatrix();
            XLoadIdentity();
            XAlphaFunc(X_COMP_ALWAYS, 2);

            switch (pSystem->pDesc->genericType) {
            case PARTICLE_GENERIC:
            case PARTICLE_ANIMATED:
            case PARTICLE_ANIMATED_RANDOM:
                ParticleSystemRenderGeneric(pSystem, &viewMat);
                break;
            case PARTICLE_STRIP:
                ParticleSystemRenderStrips(pSystem, &viewMat);
                break;
            case PARTICLE_SHOCK:
                ParticleSystemRenderShock(pSystem, &viewMat);
                break;
            case PARTICLE_BANNER:
                ParticleSystemRenderBanners(pSystem, &viewMat);
                break;
            case PARTICLE_POINT:
                ParticleSystemRenderPoint(pSystem, &viewMat);
                break;
            case PARTICLE_LINE:
                ParticleSystemRenderLine(pSystem, &viewMat);
                break;
            case PARTICLE_XMD:
                break;
            case PARTICLE_GENERIC_WORLD:
                ParticleSystemRenderGenericWorld(pSystem, &viewMat);
                break;
            }
        }

        pSystem->emitterDiff.x = 0.0f;
        pSystem->emitterDiff.y = 0.0f;
        pSystem->emitterDiff.z = 0.0f;

        XMatrixMode(X_VIEW);
        XPopMatrix();
        XMatrixMode(X_MODEL);
        XPopMatrix();
    }
}

/*
================
ParticleSystemUpdateEmitter

Gives the next particle an emitter of its own
================
*/
void ParticleSystemUpdateEmitter(sParticleSystem *pSystem, sParticleSystemEmitter *pEmit)
{
    pSystem->pEmitterData = pEmit;
}

/*
================
ParticleSystemUpdateEmitterRate

Changes how many particles come, as a part of what the description says
================
*/
void ParticleSystemUpdateEmitterRate(sParticleSystem *pSystem, f32 rateScale)
{
    f32 newRate = pSystem->pDesc->emitterRate * rateScale;

    if (newRate != pSystem->emitterRate) {
        pSystem->emitterRate = newRate;
    }
}

/*
================
ParticleSystemUpdateForce

Changes one of the two forces
================
*/
void ParticleSystemUpdateForce(sParticleSystem *pSystem, sVec3 *pForce, s32 whichforce)
{
    if (whichforce == 0) {
        Vec3_Copy(&pSystem->force, pForce);
    } else {
        Vec3_Copy(&pSystem->force2, pForce);
    }
}

/*
================
ParticleSystemUpdateEmitterLifetime

Changes how long new particles live
================
*/
void ParticleSystemUpdateEmitterLifetime(sParticleSystem *pSystem, f32 lifetimeScale)
{
    pSystem->energyScale = lifetimeScale;
}

/*
================
ParticleSystemUpdateVelocityScale

Changes how fast the particles are
================
*/
void ParticleSystemUpdateVelocityScale(sParticleSystem *pSystem, f32 scale)
{
    pSystem->velocityRampScale = scale;
}

/*
================
ParticleSystemUpdateSizeScale

Changes how large the particles are: new ones with mode 1, all with mode 2
================
*/
void ParticleSystemUpdateSizeScale(sParticleSystem *pSystem, f32 scale, f32 mode)
{
    if (mode == 2.0f) {
        sParticle *pParticle;
        s32 ct;

        pSystem->sizeScale = scale;

        for (ct = 0; ct < pSystem->maxParticles; ct++) {
            pParticle = &pSystem->pParticles[ct];

            if (pParticle->alive) {
                pParticle->sizeScale = scale;
            }
        }
    }

    if (mode == 1.0f) {
        pSystem->sizeScale = scale;
    }
}

/*
================
ParticleSystemUpdateEmitterPosition

Moves the emitter
================
*/
void ParticleSystemUpdateEmitterPosition(sParticleSystem *pSystem, sVec3 *pPosition)
{
    Vec3_Copy(&pSystem->emitterPos, pPosition);

    if (pSystem->pDesc->moveWithEmitter) {
        if (pSystem->pDesc->miscFlags & 0x200) {
            Vec3_Copy(&pSystem->emitterPos, &pSystem->posOffset);
        } else {
            sVec3 offset;

            Vec3_MulMat(&offset, &pSystem->posOffset, pSystem->emitterData.pMat);
            Vec3_Add(&pSystem->emitterPos, &pSystem->emitterPos, &offset);
        }
    }
}

/*
================
ParticleSystemUpdateEmitterNormal

Turns the emitter, and works out the two vectors at right angles to it
================
*/
void ParticleSystemUpdateEmitterNormal(sParticleSystem *pSystem, sVec3 *pNormal)
{
    sVec3 basis;

    Vec3_Copy(&pSystem->normalOld, &pSystem->normal);

    if (pSystem->pDesc->miscFlags & 0x80) {
        // the emitter has a matrix of its own
        Mat33_Copy(&pSystem->mat, pSystem->emitterData.pMat);
        Vec3_Set(&basis, 0.0f, 0.0f, 1.0f);
        Vec3_MulMat(&pSystem->normal, &basis, &pSystem->mat);
    } else {
        Vec3_Copy(&pSystem->normal, pNormal);

        Vec3_Normalise(&pSystem->normal);
        Vec3_Set(&basis, 1.0f, 0.0f, 0.0f);
        if (fabsf(Vec3_Dot(&basis, &pSystem->normal)) > 0.999f) {
            Vec3_Set(&basis, 0.0f, 1.0f, 0.0f);
        }
        Vec3_Cross(&pSystem->v2, &pSystem->normal, &basis);
        Vec3_Cross(&pSystem->v1, &pSystem->normal, &pSystem->v2);

        ParticleSystemBuildMat(&pSystem->mat, &pSystem->normal);
    }
}

/*
================
ParticleSystemRandom

A random number from min to max
================
*/
static inline f32 ParticleSystemRandom(f32 min, f32 max)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    u32 number;

    pPSysClass->seed = pPSysClass->seed * 1664525 + 1013904223;
    number = pPSysClass->seed ^ (pPSysClass->seed >> 10);
    number &= 0xFFFF;

    return min + (max - min) * (number / 65535.0f);
}

/*
================
ParticleSystemParticleAlloc

Finds a particle that isn't in use. Strips and banners take them in turn
================
*/
static sParticle *ParticleSystemParticleAlloc(sParticleSystem *pSystem)
{
    sParticleSystemDesc *pDesc;
    sParticle *pParticle;
    s32 i;

    pDesc = pSystem->pDesc;

    if (pSystem->flags & VEFFECT_FLAG_FEWER_FAR) {
        // the farther away the camera, the fewer particles
        sVec3 diff;
        f32 len;

        Vec3_Sub(&diff, &pSystem->emitterPos, gPSysClass.pCameraPos);
        len = Vec3_Len(&diff);
        if (len > 50.0f) {
            pSystem->distanceReject += 1.0f - 50.0f / len;

            if (pSystem->distanceReject >= 1.0f) {
                pSystem->distanceReject -= 1.0f;
                return NULL;
            }
        }
    }

    if (pSystem->cullFlags & 4) {
        if (pSystem->cullStateWhole == PARTICLE_CULL_THINNED) {
            if (ParticleSystemRandom(0.0f, 1.0f) > pSystem->cullAmountWhole) {
                return NULL;
            }
        }
    }

    if (pDesc->genericType != PARTICLE_STRIP && pDesc->genericType != PARTICLE_BANNER) {
        for (i = 0; i < pSystem->maxParticles; i++) {
            if (pSystem->pParticles[i].alive == 0) {
                pParticle = &pSystem->pParticles[i];
                pParticle->alive = 1;
                pParticle->culled = 0;
                pParticle->misc = -1;

                pParticle->pChild[0] = NULL;
                pParticle->pChild[1] = NULL;
                pParticle->pChildDesc[0] = NULL;
                pParticle->pChildDesc[1] = NULL;

                pSystem->numberAlive++;

                if (pDesc->localColours > 0.0f) {
                    pParticle->localColour.x = ParticleSystemRandom(fabsf(pDesc->localColours), 255.0f);
                    pParticle->localColour.y = ParticleSystemRandom(fabsf(pDesc->localColours), 255.0f);
                    pParticle->localColour.z = ParticleSystemRandom(fabsf(pDesc->localColours), 255.0f);
                } else {
                    if (pDesc->localColours < 0.0f) {
                        pParticle->localColour.x = ParticleSystemRandom(fabsf(pDesc->localColours), 255.0f);
                        pParticle->localColour.y = 0.0f;
                        pParticle->localColour.z = 0.0f;
                    }
                }
                pSystem->stripParticle = i;
                pParticle->num = i;

                pParticle->pEmitterData = pSystem->pEmitterData;

                ParticleColourIndex(pParticle, pDesc, pSystem);

                Vec3_Copy(&pParticle->worldPosition, &pSystem->emitterPos);
                Vec3_Copy(&pParticle->finalPos, &pSystem->emitterPos);

                if (pDesc->pXMD) {
                    u16 xScale;    // our name
                    u16 yScale;

                    yScale = ParticleSystemRandom(0.0f, 1023.0f);
                    xScale = ParticleSystemRandom(0.0f, 1023.0f);
                    pParticle->animFrameTime = (yScale << 16) + xScale;
                }

                if (pDesc->miscFlags & 0x100) {
                    Mat33_Copy(&pParticle->mat, &pSystem->mat);
                }

                return pParticle;
            }
        }
    } else {
        if (pDesc->genericType == PARTICLE_BANNER && pSystem->pParticles[pSystem->stripParticle].alive) {
            return NULL;
        }

        pParticle = &pSystem->pParticles[pSystem->stripParticle];
        pParticle->alive = 1;
        pParticle->culled = 0;
        pParticle->misc = -1;

        pParticle->num = pSystem->stripParticle;

        pParticle->pChild[0] = NULL;
        pParticle->pChild[1] = NULL;
        pParticle->pChildDesc[0] = NULL;
        pParticle->pChildDesc[1] = NULL;

        Mat33_Copy(&pParticle->mat, pSystem->emitterData.pMat);

        pSystem->numberAlive++;

        pSystem->stripParticle++;
        if (pSystem->stripParticle == pSystem->maxParticles) {
            pSystem->stripParticle = 0;
        }

        pSystem->bannerControl++;
        if (pSystem->bannerControl >= pSystem->maxParticles) {
            pSystem->bannerControl = 0;
        }

        pParticle->pEmitterData = pSystem->pEmitterData;

        ParticleColourIndex(pParticle, pDesc, pSystem);

        return pParticle;
    }

    return NULL;
}

/*
================
ParticleColourIndex

How bright a particle is, from a list: a u16 with the number of entries and then a byte for each
================
*/
void ParticleColourIndex(sParticle *pParticle, sParticleSystemDesc *pDesc, sParticleSystem *pSystem)
{
    if (pDesc->pColourIndex) {
        u16 *pIndex;
        u16 index;
        s32 addr;
        u8 *pActualValue;

        pIndex = (u16 *) pDesc->pColourIndex;

        index = *pIndex;
        index = pSystem->particlesSinceStart % index;

        addr = (int) ((u8 *) pDesc->pColourIndex + (index + 2));
        pActualValue = (u8 *) addr;

        pParticle->colourIndexMod = *pActualValue / 255.0f;
    } else {
        pParticle->colourIndexMod = 1.0f;
    }
}

/*
================
ParticleSystemParticleFree

Ends a particle. In a strip or a banner the next one becomes the first
================
*/
static void ParticleSystemParticleFree(sParticleSystem *pSystem, sParticle *pParticle)
{
    if (pParticle->alive == 0) {
        return;
    }

    pParticle->alive = 0;

    if (pSystem->pDesc->genericType == PARTICLE_STRIP || pSystem->pDesc->genericType == PARTICLE_BANNER) {
        if (pParticle->misc != -1) {
            sParticle *pNextMaster;

            pNextMaster = &pSystem->pParticles[pParticle->misc];

            pNextMaster->misc = pParticle->misc + 1;

            if (pNextMaster->misc == pSystem->maxParticles) {
                pNextMaster->misc = 0;
            }

            pSystem->stripControl = pParticle->misc;
        }
    }

    pSystem->numberAlive--;
}

/*
================
ParticleSystemRandomVelocity

Gives a new particle a direction by the shape of the system, and a speed. The shapes with _NR spread the particles evenly
================
*/
static void ParticleSystemRandomVelocity(sParticleSystemDesc *pDesc, sParticleSystem *pSystem,
        sParticle *pParticle)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    f32 theta;
    f32 r;
    f32 x;
    f32 y;
    f32 z;
    u32 angle;

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_OWN_EMITTER) {
        Vec3_Set(&pParticle->velocity, 0.0f, 0.0f, 0.0f);
        return;
    }

    switch (pDesc->velocityShape) {
    case PARTICLE_SYSTEM_VELOCITY_SPHERE:
    case PARTICLE_SYSTEM_VELOCITY_SPHERE_NR:
        if (pDesc->velocityShape == PARTICLE_SYSTEM_VELOCITY_SPHERE) {
            x = ParticleSystemRandom(-1.0f, 1.0f);
            y = ParticleSystemRandom(-1.0f, 1.0f);
            z = ParticleSystemRandom(-1.0f, 1.0f);
        } else {
            s32 step;
            f32 yVel;

            step = pParticle->num * 1024 / pSystem->pDesc->totalParticles;
            x = -gPSysClass.rotateTable[step].y;
            z = gPSysClass.rotateTable[step].x;

            step = (int) (pSystem->pDesc->velocityMisc - 1.0f) / 2;

            if (pSystem->pDesc->velocityMisc < 0.0f) {
                y = ParticleSystemRandom(-1.0f, 1.0f);
            } else {
                yVel = pParticle->num % (int) pSystem->pDesc->velocityMisc;

                if (step > yVel) {
                    yVel = -(1.0f - yVel / step);
                } else {
                    yVel = (yVel - step) / step;
                }
                y = yVel;
            }
        }

        Vec3_Set(&pParticle->velocity, x, y, z);
        Vec3_Normalise(&pParticle->velocity);
        Vec3_Scale(&pParticle->velocity,
                ParticleSystemGetRampValue(ParticleSystemRandom(0.0f, 1.0f), pDesc->pInitialSpeedRamp, PARTICLE_RAMP_INITIAL_SPEED));
        Vec3_Scale(&pParticle->velocity, pSystem->speedScale);
        break;
    case PARTICLE_SYSTEM_VELOCITY_HEMISPHERE:
    case PARTICLE_SYSTEM_VELOCITY_HEMISPHERE_NR:
        if (pDesc->velocityShape == PARTICLE_SYSTEM_VELOCITY_HEMISPHERE) {
            x = ParticleSystemRandom(-1.0f, 1.0f);
            y = ParticleSystemRandom(0.0f, 1.0f);
            z = ParticleSystemRandom(-1.0f, 1.0f);
        } else {
            s32 step;
            f32 yVel;

            step = pParticle->num * 1024 / pSystem->pDesc->totalParticles;
            x = -gPSysClass.rotateTable[step].y;
            z = gPSysClass.rotateTable[step].x;

            if (pSystem->pDesc->velocityMisc < 0.0f) {
                y = ParticleSystemRandom(0.0f, 1.0f);
            } else {
                yVel = pParticle->num % (int) pSystem->pDesc->velocityMisc;
                yVel /= pSystem->pDesc->velocityMisc - 1.0f;
                y = yVel;
            }
        }

        Vec3_Set(&pParticle->velocity, pSystem->normal.x * y + pSystem->v1.x * x + pSystem->v2.x * z,
                pSystem->normal.y * y + pSystem->v1.y * x + pSystem->v2.y * z,
                pSystem->normal.z * y + pSystem->v1.z * x + pSystem->v2.z * z);

        Vec3_Normalise(&pParticle->velocity);

        Vec3_Scale(&pParticle->velocity,
                ParticleSystemGetRampValue(ParticleSystemRandom(0.0f, 1.0f), pDesc->pInitialSpeedRamp, PARTICLE_RAMP_INITIAL_SPEED));
        Vec3_Scale(&pParticle->velocity, pSystem->speedScale);
        break;
    case PARTICLE_SYSTEM_VELOCITY_CONE:
    case PARTICLE_SYSTEM_VELOCITY_CONE_NR:
        theta = ParticleSystemRandom(0.0f, 1023.0f);
        angle = (int) theta;
        angle &= 0xFFFF;

        r = ParticleSystemRandom(0.0f, pSystem->radius);

        x = r * pPSysClass->rotateTable[angle].y;
        y = r * pPSysClass->rotateTable[angle].x;

        Vec3_Set(&pParticle->velocity, pSystem->normal.x + pSystem->v1.x * x + pSystem->v2.x * y,
                pSystem->normal.y + pSystem->v1.y * x + pSystem->v2.y * y,
                pSystem->normal.z + pSystem->v1.z * x + pSystem->v2.z * y);

        Vec3_Normalise(&pParticle->velocity);

        if (pSystem->decayedChild) {
            f32 rampScale =
                    ParticleSystemGetRampValue(ParticleSystemRandom(0.0f, 1.0f), pDesc->pInitialSpeedRamp, PARTICLE_RAMP_INITIAL_SPEED);

            rampScale /= pSystem->maxRampVel;
            Vec3_Scale(&pParticle->velocity, rampScale * pSystem->speedScale);
        } else {
            Vec3_Scale(&pParticle->velocity,
                    ParticleSystemGetRampValue(ParticleSystemRandom(0.0f, 1.0f), pDesc->pInitialSpeedRamp, PARTICLE_RAMP_INITIAL_SPEED));
            Vec3_Scale(&pParticle->velocity, pSystem->speedScale);
        }
        break;
    default:
        break;
    }
}

/*
================
ParticleSystemRandomPosition

Gives a new particle a position by the shape of the emitter
================
*/
static void ParticleSystemRandomPosition(sParticleSystemDesc *pDesc, sParticleSystem *pSystem, sParticle *pParticle)
{
    sVec3 random;

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_EMITTER) {
        ParticleSystemUpdateEmitterPosition(pSystem, pSystem->emitterData.pPos);
    }

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_OWN_EMITTER) {
        Vec3_Copy(&pParticle->position, pParticle->pEmitterData->pPos);
        Vec3_Copy(&pParticle->basePos, &pParticle->position);
        Vec3_Copy(&pParticle->oldPosition, &pParticle->position);
        return;
    }

    switch (pDesc->emitterType) {
    case PARTICLE_SYSTEM_EMITTER_POINT:
        if (pSystem->moveWithEmitter != PARTICLE_MOVE_ATTACHED && pSystem->moveWithEmitter != PARTICLE_MOVE_FOLLOW) {
            Vec3_Copy(&pParticle->position, &pSystem->emitterPos);
        } else {
            Vec3_Set(&pParticle->position, 0.0f, 0.0f, 0.0f);
        }

        Vec3_Copy(&pParticle->basePos, &pSystem->emitterPos);
        break;
    case PARTICLE_SYSTEM_EMITTER_BOX:
        Vec3_Set(&random, ParticleSystemRandom(-pDesc->emitterShapeVector.x, pDesc->emitterShapeVector.x),
                ParticleSystemRandom(-pDesc->emitterShapeVector.y, pDesc->emitterShapeVector.y),
                ParticleSystemRandom(-pDesc->emitterShapeVector.z, pDesc->emitterShapeVector.z));
        Vec3_Scale(&random, pSystem->emitterScale);

        if (pSystem->moveWithEmitter != PARTICLE_MOVE_ATTACHED && pSystem->moveWithEmitter != PARTICLE_MOVE_FOLLOW) {
            Vec3_Add(&pParticle->position, &random, &pSystem->emitterPos);
        } else {
            Vec3_Copy(&pParticle->position, &random);
        }

        Vec3_Copy(&pParticle->basePos, &pSystem->emitterPos);
        break;
    case PARTICLE_SYSTEM_EMITTER_SPHERE:
        Vec3_Set(&random, ParticleSystemRandom(-1.0f, 1.0f), ParticleSystemRandom(-1.0f, 1.0f),
                ParticleSystemRandom(-1.0f, 1.0f));

        Vec3_Normalise(&random);
        if (pDesc->emitterShapeData1 == pDesc->emitterShapeData2) {
            Vec3_Scale(&random, pDesc->emitterShapeData1);
        } else {
            Vec3_Scale(&random, pDesc->emitterShapeData2 + ParticleSystemRandom(0.0f, 1.0f)
                    * (pDesc->emitterShapeData1 - pDesc->emitterShapeData2));
        }
        if (pSystem->moveWithEmitter != PARTICLE_MOVE_ATTACHED && pSystem->moveWithEmitter != PARTICLE_MOVE_FOLLOW) {
            Vec3_Add(&pParticle->position, &random, &pSystem->emitterPos);
        } else {
            Vec3_Copy(&pParticle->position, &random);
        }
        Vec3_Copy(&pParticle->basePos, &pSystem->emitterPos);
        break;
    case PARTICLE_SYSTEM_EMITTER_CAMERA:
    case PARTICLE_SYSTEM_EMITTER_CAMERA_WORLD: {
        f32 yPosBottom = pDesc->emitterShapeData2 - pDesc->emitterShapeVector.y;
        f32 yPosTop = pDesc->emitterShapeData2 + pDesc->emitterShapeVector.y;

        Vec3_Set(&pParticle->position,
                ParticleSystemRandom(-pDesc->emitterShapeVector.x, pDesc->emitterShapeVector.x),
                ParticleSystemRandom(yPosBottom, yPosTop),
                ParticleSystemRandom(pDesc->emitterShapeData1, pDesc->emitterShapeVector.z));
    }

        break;
    default:
        break;
    }

    if (pSystem->pDesc->genericType == PARTICLE_BANNER) {
        sMat33 tempMat;
        sVec3 offset = (sVec3) { 0.0f, 0.0f, pParticle->num };

        ParticleSystemBuildMat(&tempMat, &pSystem->normal);

        Vec3_MulMat(&offset, &offset, &tempMat);
        Vec3_Add(&pParticle->position, &pParticle->position, &offset);
    }

    Vec3_Copy(&pParticle->oldPosition, &pParticle->position);
}

/*
================
ParticleSystemGetRampValue

The value of a ramp at a time from 0 to 1. type says which ramp it is, for the value when there is none
================
*/
static inline f32 ParticleSystemGetRampValue(f32 time, sParticleSystemRamp *pRamp, s32 type)
{
    s32 entry;
    f32 value;
    f32 delta;
    f32 offset;

    if (!pRamp) {
        switch (type) {
        case PARTICLE_RAMP_INITIAL_SPEED:
        case PARTICLE_RAMP_SIZE:
        case PARTICLE_RAMP_ENERGY:
        case PARTICLE_RAMP_VELOCITY:
            value = 1.0f;
            break;
        case PARTICLE_RAMP_ROTATION:
        case PARTICLE_RAMP_FORCE2:
        case PARTICLE_RAMP_LOCAL_FORCE:
        case PARTICLE_RAMP_FOLLOW_EMITTER:
        case 9:
        case 10:
        default:
            value = 0.0f;
            break;
        }
        return value;
    }

    if (pRamp->entries == 1) {
        return pRamp->pEntries[0].value;
    }

    entry = 0;
    while (pRamp->entries - 1 > entry) {
        if (time <= pRamp->pEntries[entry + 1].time) {
            delta = pRamp->pEntries[entry + 1].time - pRamp->pEntries[entry].time;
            offset = time - pRamp->pEntries[entry].time;
            value = offset / delta;
            value = (pRamp->pEntries[entry + 1].value - pRamp->pEntries[entry].value) * value
                    + pRamp->pEntries[entry].value;
            return value;
        }

        entry++;
    }

    return pRamp->pEntries[pRamp->entries - 1].value;
}

/*
================
ParticleSystemGetRampColour

The colour of a ramp at a time from 0 to 1
================
*/
static inline void ParticleSystemGetRampColour(f32 time, sParticleSystemColourRamp *pRamp, sVec4 *pResult)
{
    s32 entry;
    f32 value;
    f32 delta;
    f32 offset;

    if (pRamp->entries == 1) {
        pResult->x = pRamp->pEntries[0].colour.x;
        pResult->y = pRamp->pEntries[0].colour.y;
        pResult->z = pRamp->pEntries[0].colour.z;
        pResult->w = pRamp->pEntries[0].colour.w;
    } else {
        entry = 0;
        while (pRamp->entries - 1 > entry) {
            if (time <= pRamp->pEntries[entry + 1].time) {
                delta = pRamp->pEntries[entry + 1].time - pRamp->pEntries[entry].time;
                offset = time - pRamp->pEntries[entry].time;
                value = offset / delta;
                pResult->x = (pRamp->pEntries[entry + 1].colour.x - pRamp->pEntries[entry].colour.x) * value
                        + pRamp->pEntries[entry].colour.x;
                pResult->y = (pRamp->pEntries[entry + 1].colour.y - pRamp->pEntries[entry].colour.y) * value
                        + pRamp->pEntries[entry].colour.y;
                pResult->z = (pRamp->pEntries[entry + 1].colour.z - pRamp->pEntries[entry].colour.z) * value
                        + pRamp->pEntries[entry].colour.z;
                pResult->w = (pRamp->pEntries[entry + 1].colour.w - pRamp->pEntries[entry].colour.w) * value
                        + pRamp->pEntries[entry].colour.w;
                return;
            }

            entry++;
        }

        pResult->x = pRamp->pEntries[pRamp->entries - 1].colour.x;
        pResult->y = pRamp->pEntries[pRamp->entries - 1].colour.y;
        pResult->z = pRamp->pEntries[pRamp->entries - 1].colour.z;
        pResult->w = pRamp->pEntries[pRamp->entries - 1].colour.w;
    }
}

/*
================
ParticleSystemSetParticlePos

Starts a system as if it had been there for a while: spreads the particles over their lifetime. With mode 1 those it has already
================
*/
void ParticleSystemSetParticlePos(sParticleSystem *pSystem, f32 scale, s32 mode)
{
    s32 totalParticles;
    s32 ct = 0;
    f32 lifepointSc = 0.0f;
    s32 iterations = 0;
    s32 totalSteps;
    f32 timeDelta;

    if (gPSysClass.timeDelta == 0.0f) {
        timeDelta = 0.017f;
    } else {
        timeDelta = gPSysClass.timeDelta;
    }

    while (ct == 0) {
        lifepointSc += pSystem->emitterRate * timeDelta;
        ct = lifepointSc;
        iterations++;
    }

    totalSteps = (ParticleGetMaxRampVal(pSystem->pDesc->pInitialEnergyRamp, PARTICLE_RAMP_ENERGY) / timeDelta);

    if (mode == 0) {
        totalParticles = totalSteps / iterations;
        if (totalParticles > pSystem->maxParticles) {
            totalParticles = pSystem->maxParticles;
        }
        ParticleSystemInitGeneric(pSystem, totalParticles);
    } else {
        totalParticles = pSystem->numberAlive;
    }

    lifepointSc = scale / totalParticles;

    for (ct = 0; ct < totalParticles; ct++) {
        sParticle *pParticle = &pSystem->pParticles[ct];
        sVec3 totalOffset;

        if (mode == 1) {
            ParticleSystemRandomVelocity(pSystem->pDesc, pSystem, pParticle);
        }

        pParticle->lifePoint = scale - lifepointSc * ct;
        pParticle->energy *= scale - pParticle->lifePoint;

        Vec3_ScaleCopy(&totalOffset, &pParticle->velocity, timeDelta * totalSteps * pParticle->lifePoint);

        Vec3_Add(&pParticle->position, &pParticle->position, &totalOffset);
    }
}

/*
================
ParticleSystemInitGeneric

Emits a number of particles
================
*/
static void ParticleSystemInitGeneric(sParticleSystem *pSystem, s32 number)
{
    sParticleSystemDesc *pDesc;
    sParticle *pParticle;
    u32 i;
    s32 newParticles = 0;

    pDesc = pSystem->pDesc;

    if (pSystem->alive == 2) {
        return;
    }

    // the results aren't used
    Vec3_Len(&pSystem->force);
    ParticleSystemGetRampValue(0.0f, pDesc->pLocalForceRamp, PARTICLE_RAMP_LOCAL_FORCE);

    for (i = 0; i < number; i++) {
        pParticle = ParticleSystemParticleAlloc(pSystem);

        if (pParticle) {
            ParticleSystemRandomVelocity(pDesc, pSystem, pParticle);
            ParticleSystemRandomPosition(pDesc, pSystem, pParticle);

            pParticle->offsetPos.x = 0.0f;
            pParticle->offsetPos.y = 0.0f;
            pParticle->offsetPos.z = 0.0f;

            pParticle->size = ParticleSystemGetRampValue(0.0f, pDesc->pSizeRamp, PARTICLE_RAMP_SIZE);

            pParticle->initialSize = ParticleSystemRandom(1.0f, pDesc->initialSize);
            pParticle->size *= pParticle->initialSize;

            if (pDesc->genericType == PARTICLE_ANIMATED || pDesc->genericType == PARTICLE_ANIMATED_RANDOM) {
                pParticle->size /= pSystem->animSubDiv;
            }

            pParticle->sizeScale = pSystem->sizeScale;
            pParticle->size *= pSystem->sizeScale;

            pParticle->localColourTime = 0.0f;
            pParticle->tint = pSystem->tint;

            pParticle->energy =
                    ParticleSystemGetRampValue(ParticleSystemRandom(0.0f, 1.0f), pDesc->pInitialEnergyRamp, PARTICLE_RAMP_ENERGY);

            pParticle->energy *= pSystem->energyScale;

            if (pSystem->parentEnergy != 0.0f) {
                pParticle->energy *= pSystem->parentEnergy;
            }
            pParticle->initialEnergy = pParticle->energy;

            if (pDesc->angle == PARTICLE_SYSTEM_ANGLE_RANDOM) {
                pParticle->angle = (s32) ParticleSystemRandom(0.0f, 1023.0f);
            } else if (pDesc->angle == PARTICLE_SYSTEM_ANGLE_FIXED) {
                pParticle->angle = pDesc->initialAngle;
            } else {
                pParticle->angle = 0.0f;
            }

            if (pDesc->genericType == PARTICLE_GENERIC_WORLD) {
                pParticle->miscF = ParticleSystemRandom(0.0f, 100.0f) * 0.01f;
            }

            pParticle->rotationSpeed =
                    ParticleSystemGetRampValue(ParticleSystemRandom(0.0f, 1.0f), pDesc->pRotationSpeedRamp, PARTICLE_RAMP_ROTATION);

            pParticle->childSystemId[0] = 0;
            pParticle->childSystemId[1] = 0;
            pParticle->pChild[0] = NULL;
            pParticle->pChild[1] = NULL;

            pParticle->pTexture = pDesc->pTexture;

            if (pDesc->pXMD) {
                u32 addr;

                addr = (s32) ParticleSystemRandom(0.0f, pDesc->pXMD->num - 1);

                pParticle->pXMD = pDesc->pXMD->pXMD[addr];
            }

            if (pDesc->genericType == PARTICLE_STRIP && pSystem->particlesSinceStart == 0) {
                pSystem->pParticles->misc = 1;
            }

            if (pDesc->genericType == PARTICLE_BANNER && pSystem->particlesSinceStart == 0) {
                pSystem->pParticles->misc = 1;
            }

            if (pDesc->animFlags & 2) {
                pParticle->animFrameNum = 0;
                pParticle->animFrameNumPrev = 0;
            }

            if (pDesc->animFlags & 4) {
                pParticle->animFrameNum = pDesc->animFrames - 1;
                pParticle->animFrameNumPrev = pDesc->animFrames - 1;
            }

            if (pDesc->genericType == PARTICLE_ANIMATED_RANDOM) {
                if (pDesc->animFlags & 0x20) {
                    pParticle->animFrameNum = pSystem->animFrameSet;
                } else {
                    pParticle->animFrameNum = ParticleSystemRandom(0.0f, pDesc->animFrames - 1);
                }
            }

            if (!pDesc->pXMD) {
                pParticle->animFrameTime = 0.0f;
            }

            pParticle->localForce.x = 0.0f;
            pParticle->localForce.y = 0.0f;
            pParticle->localForce.z = 0.0f;

            switch (pDesc->localForceType) {
            case 0:
                pParticle->localForceType = 0;
                break;
            case 1:
                if (ParticleSystemRandom(0.0f, 100.0f) <= pDesc->localForce) {
                    f32 maxVal = ParticleGetMaxRampVal(pDesc->pLocalForceRamp, PARTICLE_RAMP_LOCAL_FORCE);

                    pParticle->localForce.x = ParticleSystemRandom(-maxVal, maxVal);
                    pParticle->localForce.y = ParticleSystemRandom(-maxVal, maxVal);
                    pParticle->localForce.z = ParticleSystemRandom(-maxVal, maxVal);
                    pParticle->localForceType = 1;
                } else {
                    pParticle->localForceType = 0;
                }
                break;
            case 2:
            case 3:
                if (ParticleSystemRandom(0.0f, 100.0f) <= pDesc->localForce) {
                    pParticle->localForce.x = 0.0f;
                    pParticle->localForce.y = ParticleSystemGetRampValue(0.0f, pDesc->pLocalForceRamp, PARTICLE_RAMP_LOCAL_FORCE);
                    pParticle->localForce.z = pDesc->localForceMisc;
                    pParticle->localForceType = pDesc->localForceType;
                } else {
                    pParticle->localForceType = 0;
                }
                break;
            case 4:
                if (ParticleSystemRandom(0.0f, 100.0f) <= pDesc->localForce) {
                    f32 maxVal = ParticleGetMaxRampVal(pDesc->pLocalForceRamp, PARTICLE_RAMP_LOCAL_FORCE);

                    pParticle->localForce.x = -maxVal * gPSysClass.rotateTable[pDesc->localForceMisc].y;
                    pParticle->localForce.y = maxVal * gPSysClass.rotateTable[pDesc->localForceMisc].x;
                    pParticle->localForce.z = 0.0f;
                    pParticle->localForceType = 1;
                }
                break;
            }

            newParticles++;

            if (pDesc->genericType == PARTICLE_STRIP && pSystem->particlesSinceStart == 0) {
                pSystem->pParticles->misc = 1;
            }
        } else {
            break;
        }
    }

    pSystem->particlesSinceStart += newParticles;
    pSystem->timeLastEmitted = pSystem->timeSinceStart;
}

/*
================
ParticleSystemUpdateLifetimes

Lets a system that no camera sees get older: it emits, moves with its emitter and ends, but the particles don't move
================
*/
void ParticleSystemUpdateLifetimes(sParticleSystem *pSystem, f32 timeDelta)
{
    sParticle *pParticle;
    u32 i;
    u32 done;
    s32 finishedEmitting;
    s32 numAlive;
    s32 particles;

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED || pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW
            || pSystem->moveWithEmitter == PARTICLE_MOVE_OWN_EMITTER) {
        ParticleSystemUpdateEmitterPosition(pSystem, pSystem->emitterData.pPos);
    }

    if (pSystem->cullFlags & 0x10) {
        ParticleSystemRemove(pSystem, TRUE);
        return;
    }

    if (pSystem->emitTime < 0.0f) {
        if (pSystem->emitterRate >= 0.0f && !(pSystem->cullFlags & 0x20)) {
            if (pSystem->numberAlive) {
                return;
            }
        }
    }

    pSystem->timeSinceStart += timeDelta;

    finishedEmitting = pSystem->alive == 2;

    if (pSystem->emitTime >= 0.0f) {
        if (pSystem->timeSinceStart >= pSystem->emitTime) {
            finishedEmitting = 1;
        }
    }

    if (pSystem->pDesc->totalParticles) {
        if (pSystem->particlesSinceStart >= pSystem->pDesc->totalParticles) {
            finishedEmitting = 1;
            pSystem->alive = 2;
        }
    }

    if (pSystem->numberAlive == 0 && pSystem->alive == 2) {
        ParticleSystemRemove(pSystem, TRUE);
        return;
    }

    if (!finishedEmitting) {
        if (pSystem->pDesc->moveWithEmitter == PARTICLE_MOVE_OWN_EMITTER) {
            if (pSystem->pEmitterData) {
                ParticleSystemInitGeneric(pSystem, 1);
                pSystem->lastEmitted = timeDelta;
                pSystem->pEmitterData = NULL;
            }
        } else {
            if (pSystem->emitterRate >= 0.0f) {
                particles = (s32) ((pSystem->timeSinceStart - pSystem->timeLastEmitted) * pSystem->emitterRate);
                if (particles > 0) {
                    ParticleSystemInitGeneric(pSystem, particles);
                }
            } else {
                if (pSystem->lastEmitted > fabsf(pSystem->emitterRate)) {
                    ParticleSystemInitGeneric(pSystem, 1);
                    pSystem->lastEmitted = 0.0f;
                }
                pSystem->lastEmitted += timeDelta;
            }
        }
    }

    numAlive = pSystem->numberAlive;
    done = 0;    // it isn't counted up here

    for (i = 0; i < pSystem->maxParticles && done < numAlive; i++) {
        pParticle = &pSystem->pParticles[i];

        if (pParticle->alive) {
            if (!(pSystem->suspendFlags & 1)) {
                if (pSystem->suspendFlags & 4) {
                    pParticle->energy -= timeDelta * pSystem->suspendLifepoint;
                } else {
                    pParticle->energy -= timeDelta;
                }

                pParticle->lifePoint = 1.0f - pParticle->energy / pParticle->initialEnergy;
            }

            if (pSystem->suspendFlags & 2) {
                pParticle->lifePoint = 1.0f - pParticle->lifePoint;
            }

            if (pParticle->energy < 0.0f) {
                ParticleChildRemove(pSystem, pParticle);
                ParticleSystemParticleFree(pSystem, pParticle);
            }

            if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED) {
                if ((pSystem->pDesc->miscFlags & 0x80) || (pSystem->pDesc->miscFlags & 0x800)) {
                    sVec3 emPos;

                    Vec3_MulMat(&emPos, &pSystem->posOffset, pSystem->emitterData.pMat);
                    Vec3_Add(&emPos, &emPos, pSystem->emitterData.pPos);
                    Vec3_Add(&pParticle->finalPos, &pParticle->position, &emPos);
                } else {
                    Vec3_Add(&pParticle->finalPos, &pParticle->position, pSystem->emitterData.pPos);
                }
            } else if (pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW) {
                f32 scaleFac =
                        ParticleSystemGetRampValue(pParticle->lifePoint, pSystem->pDesc->pFollowEmitterRamp, PARTICLE_RAMP_FOLLOW_EMITTER);
                sVec3 diffPos;

                Vec3_ScaleCopy(&diffPos, &pSystem->emitterDiff, scaleFac);

                Vec3_Add(&pParticle->basePos, &pParticle->basePos, &diffPos);

                Vec3_Add(&pParticle->finalPos, &pParticle->position, &pParticle->basePos);
            } else {
                Vec3_Copy(&pParticle->finalPos, &pParticle->position);
            }

            Vec3_Copy(&pParticle->oldWorldPosition, &pParticle->worldPosition);
            Vec3_Copy(&pParticle->worldPosition, &pParticle->finalPos);
        }
    }

    if (pSystem->emitTime >= 0.0f) {
        if (pSystem->numberAlive <= 0 && pSystem->timeSinceStart > pSystem->emitTime) {
            pSystem->alive = 0;
        }
    }
}

/*
================
ParticleSystemEmit

Emits the particles that are due. A rate below 0 is the time between two of them
================
*/
void ParticleSystemEmit(sParticleSystem *pSystem, u32 finishedEmitting, f32 timeDelta)
{
    u32 particles;

    if (!finishedEmitting) {
        if (pSystem->pDesc->moveWithEmitter == PARTICLE_MOVE_OWN_EMITTER) {
            if (pSystem->pEmitterData) {
                ParticleSystemInitGeneric(pSystem, 1);
                pSystem->lastEmitted = timeDelta;
                pSystem->pEmitterData = NULL;
            }
        } else {
            if (pSystem->emitterRate >= 0.0f) {
                particles = (s32) ((pSystem->timeSinceStart - pSystem->timeLastEmitted) * pSystem->emitterRate);
                if (particles) {
                    ParticleSystemInitGeneric(pSystem, particles);
                }
            } else {
                if (pSystem->lastEmitted > fabsf(pSystem->emitterRate)) {
                    ParticleSystemInitGeneric(pSystem, 1);
                    pSystem->lastEmitted = 0.0f;
                }
                pSystem->lastEmitted += timeDelta;
            }
        }
    }
}

/*
================
ParticleSystemUpdateGeneric

Updates a system: emits, ages and moves the particles, and works out their size, colour and angle
================
*/
static void ParticleSystemUpdateGeneric(sParticleSystem *pSystem, f32 timeDelta)
{
    sParticleSystemDesc *pDesc;
    sParticle *pParticle;
    s32 i;
    s32 done;
    sVec3 velocity;
    f32 resistance;
    sVec4 colour;
    s32 numAlive;
    s32 finishedEmitting;
    sVec3 force;
    sVec3 force2;
    f32 force2timedelta;
    sVec3 forceFinal;
    f32 scaleWidthHeight;
    sMat33 rotMat;
    sVec3 pOff;
    sMat33 invRotMat;

    finishedEmitting = 0;

    pDesc = pSystem->pDesc;

    pSystem->timeSinceStart += timeDelta;

    if (pSystem->emitTime < 0.0f) {
        // nothing under this test in the release
    } else {
        if (pSystem->timeSinceStart < pSystem->emitTime) {
            // nothing under this test in the release
        } else {
            finishedEmitting = 1;
        }
    }

    if (pDesc->totalParticles) {
        if (pSystem->particlesSinceStart >= pDesc->totalParticles) {
            finishedEmitting = 1;
            pSystem->alive = 2;
        }
    }

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED || pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW
            || pSystem->moveWithEmitter == PARTICLE_MOVE_OWN_EMITTER) {
        ParticleSystemEmit(pSystem, finishedEmitting, timeDelta);

        ParticleSystemUpdateEmitterPosition(pSystem, pSystem->emitterData.pPos);
    }

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_EMITTER) {
        ParticleSystemEmit(pSystem, finishedEmitting, timeDelta);
    }

    if (pDesc->clampToNormal != 0.0f) {
        ParticleSystemBuildMat(&rotMat, &pSystem->normalOld);

        Mat33_CopyTransp(&invRotMat, &rotMat);
    }

    Vec3_Copy(&force, &pSystem->force);
    ParticleSystemWiggleCalc(&pSystem->forceWiggle, pDesc->forceWiggleRate, pDesc->forceWiggleSize, &force, NULL,
            timeDelta);
    Vec3_Scale(&force, timeDelta);

    if (pDesc->miscFlags & 0x20) {
        if (!(pDesc->miscFlags & 0x100)) {
            Vec3_MulMat(&forceFinal, &force, &pSystem->mat);
        }
    } else {
        Vec3_Copy(&forceFinal, &force);
    }

    force2timedelta = timeDelta / 0.017f;

    if (!pSystem->wiggleDisable) {
        if (ParticleSystemWiggleCalc(&pSystem->emitterWiggle, pDesc->emitterWiggleRate, pDesc->emitterWiggleSize,
                &pSystem->normal, pSystem, timeDelta)) {
            ParticleSystemBuildMat(&pSystem->mat, &pSystem->normal);
        }
    }

    numAlive = pSystem->numberAlive;

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_FREE) {
        ParticleSystemEmit(pSystem, finishedEmitting, timeDelta);
    }

    if (numAlive == 0 && pSystem->alive == 2) {
        ParticleSystemRemove(pSystem, TRUE);
        return;
    }

    if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED || pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW) {
        Vec3_Sub(&pSystem->emitterDiff, pSystem->emitterData.pPos, pSystem->emitterData.pOldPos);
    }

    if (pDesc->miscFlags & 0x400) {
        sVec3 nml = { 0.0f, 0.0f, 1.0f };

        Vec3_MulMat(&nml, &nml, gPSysClass.pCameraMat);
        scaleWidthHeight = ABS(Vec3_Dot(&nml, &pSystem->normal));
    }

    done = 0;
    for (i = 0; i < pSystem->maxParticles && done < numAlive; i++) {
        pParticle = &pSystem->pParticles[i];
        pEddiesDEBUGParticle = pParticle;

        if (pParticle->alive) {
            if (pDesc->genericType == PARTICLE_ANIMATED) {
                pParticle->animFrameTime += timeDelta;
                if (pParticle->animFrameTime > pSystem->animFrameRate) {
                    pParticle->animFrameTime = 0.0f;
                    pParticle->animFrameNumPrev = pParticle->animFrameNum;

                    if (pDesc->animFlags & 4) {
                        pParticle->animFrameNum--;
                        if (pParticle->animFrameNum < 0) {
                            pParticle->animFrameNum = pDesc->animFrames - 1;
                        }
                    }
                    if (pDesc->animFlags & 2) {
                        pParticle->animFrameNum++;
                        if (pParticle->animFrameNum >= pDesc->animFrames) {
                            pParticle->animFrameNum = 0;
                        }
                    }
                    if (pDesc->animFlags & 8) {
                        pParticle->animFrameNum = (s32) ParticleSystemRandom(0.0f, pDesc->animFrames - 1.0f);
                    }
                }
            }

            if (pDesc->clampToNormal != 0.0f) {
                Vec3_MulMat(&pOff, &pParticle->position, &invRotMat);

                Vec3_MulMat(&pParticle->position, &pOff, &pSystem->mat);

                Vec3_MulMat(&pOff, &pParticle->velocity, &invRotMat);
                Vec3_MulMat(&pParticle->velocity, &pOff, &pSystem->mat);
            }

            if (!(pSystem->suspendFlags & 1)) {
                if (pSystem->suspendFlags & 4) {
                    pParticle->energy -= timeDelta * pSystem->suspendLifepoint;
                } else {
                    pParticle->energy -= timeDelta;
                }

                pParticle->lifePoint = 1.0f - pParticle->energy / pParticle->initialEnergy;
            }

            if (pSystem->suspendFlags & 2) {
                pParticle->lifePoint = 1.0f - pParticle->lifePoint;
            }

            if (pDesc->pseudoCollision != 0.0f) {
                if (pParticle->lifePoint > pDesc->pseudoCollision && pParticle->misc) {
                    f32 sd;
                    f32 cd;
                    f32 len;
                    s32 ran;

                    ran = (s32) ParticleSystemRandom(0.0f, 1023.0f);
                    sd = -gPSysClass.rotateTable[ran].y;
                    cd = gPSysClass.rotateTable[ran].x;

                    len = Vec3_Len(&pParticle->velocity);

                    if (len != 0.0f) {
                        Vec3_NormCopy(&pParticle->normal, &pParticle->velocity);
                        ParticleSystemBuildMat(&pParticle->mat, &pParticle->normal);

                        pParticle->velocity.x = sd * len;
                        pParticle->velocity.z = -(len * pDesc->elasticity);
                        pParticle->velocity.y = cd * len;

                        Vec3_MulMat(&pParticle->velocity, &pParticle->velocity, &pParticle->mat);
                    }

                    pParticle->misc = 0;
                }
            }

            if (pParticle->energy < 0.0f) {
                ParticleChildRemove(pSystem, pParticle);

                ParticleSystemParticleFree(pSystem, pParticle);
            } else if (!pSystem->renderFreezeUpdate || pSystem->update) {
                if (pParticle->localForceType == 2) {
                    f32 sd;
                    f32 cd;
                    sVec3 normVel;
                    sMat33 matt;

                    pParticle->localForce.y =
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pLocalForceRamp, PARTICLE_RAMP_LOCAL_FORCE);

                    Vec3_Sub(&pParticle->position, &pParticle->position, &pParticle->offsetPos);

                    sd = -gPSysClass.rotateTable[(s32) pParticle->localForce.x].y;
                    cd = gPSysClass.rotateTable[(s32) pParticle->localForce.x].x;

                    pParticle->localForce.x += pDesc->localForceMisc;

                    if (pParticle->localForce.x > 1023.0f) {
                        pParticle->localForce.x -= 1024.0f;
                    }
                    if (pParticle->localForce.x < 0.0f) {
                        pParticle->localForce.x += 1024.0f;
                    }

                    Vec3_NormCopy(&normVel, &pParticle->velocity);
                    ParticleSystemBuildMat(&matt, &normVel);

                    normVel.x = cd * pParticle->localForce.y;
                    normVel.y = sd * pParticle->localForce.y;
                    normVel.z = 0.0f;

                    Vec3_MulMat(&normVel, &normVel, &matt);
                    Vec3_Copy(&pParticle->offsetPos, &normVel);
                    Vec3_Add(&pParticle->position, &pParticle->position, &pParticle->offsetPos);
                } else if (pParticle->localForceType == 3) {
                    sVec3 normVel;
                    sVec3 localForce;
                    sMat33 matt;

                    localForce.x =
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pLocalForceRamp, PARTICLE_RAMP_LOCAL_FORCE);
                    localForce.y = 0.0f;
                    localForce.z = 0.0f;

                    Vec3_NormCopy(&normVel, &pParticle->velocity);
                    ParticleSystemBuildMat(&matt, &normVel);

                    Vec3_MulMat(&localForce, &localForce, &matt);
                    Vec3_Add(&pParticle->velocity, &pParticle->velocity, &localForce);
                } else if (pParticle->localForceType == 1 || pParticle->localForceType == 4) {
                    sVec3 newForce;

                    Vec3_Copy(&newForce, &pParticle->localForce);
                    Vec3_Scale(&newForce,
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pLocalForceRamp, PARTICLE_RAMP_LOCAL_FORCE));

                    // BUG: the scaled newForce isn't used
                    Vec3_Add(&pParticle->velocity, &pParticle->velocity, &pParticle->localForce);
                }

                if (pParticle->pEmitterData) {
                    Vec3_Copy(&pParticle->position, pParticle->pEmitterData->pPos);
                }

                Vec3_Copy(&pParticle->oldPosition, &pParticle->position);
                Vec3_Copy(&velocity, &pParticle->velocity);

                if (pDesc->pVelocityRamp) {
                    Vec3_Scale(&velocity, ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pVelocityRamp,
                            PARTICLE_RAMP_VELOCITY));
                    Vec3_Scale(&velocity, pSystem->velocityRampScale);
                }

                if (pSystem->suspendVelocity != 0.0f) {
                    velocity.x *= 1.0f - pSystem->suspendVelocity;
                    velocity.y *= 1.0f - pSystem->suspendVelocity;
                    velocity.z *= 1.0f - pSystem->suspendVelocity;
                }

                Vec3_Scale(&velocity, timeDelta);
                Vec3_Add(&pParticle->position, &pParticle->oldPosition, &velocity);

                if (pParticle->pEmitterData) {
                    Vec3_Copy(&pParticle->position, pParticle->pEmitterData->pPos);
                }

                resistance = pDesc->resistance;
                resistance *= timeDelta;
                resistance = 1.0f - resistance;
                Vec3_Scale(&pParticle->velocity, resistance);

                if (pDesc->miscFlags & 0x100) {
                    Vec3_MulMat(&forceFinal, &force, &pParticle->mat);
                }
                Vec3_Add(&pParticle->velocity, &pParticle->velocity, &forceFinal);

                if (pDesc->pForce2Ramp) {
                    Vec3_ScaleCopy(&force2, &pSystem->force2,
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pForce2Ramp, PARTICLE_RAMP_FORCE2));
                    Vec3_Scale(&force2, force2timedelta);

                    if (pDesc->miscFlags & 0x40) {
                        if (pDesc->miscFlags & 0x100) {
                            Vec3_MulMat(&force2, &force2, &pParticle->mat);
                        } else {
                            Vec3_MulMat(&force2, &force2, &pSystem->mat);
                        }
                    }

                    Vec3_Add(&pParticle->velocity, &pParticle->velocity, &force2);
                }

                pParticle->size = ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pSizeRamp, PARTICLE_RAMP_SIZE);
                pParticle->size *= pParticle->initialSize;

                if (pDesc->genericType == PARTICLE_ANIMATED || pDesc->genericType == PARTICLE_ANIMATED_RANDOM) {
                    pParticle->size /= pSystem->animSubDiv;
                }
                pParticle->size *= pParticle->sizeScale;

                if (pDesc->pScaleWidthRamp) {
                    pParticle->scaleWidth =
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pScaleWidthRamp, PARTICLE_RAMP_SIZE);
                }
                if (pDesc->pScaleHeightRamp) {
                    pParticle->scaleHeight =
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pScaleHeightRamp, PARTICLE_RAMP_SIZE);
                }

                ParticleSystemGetRampColour(pParticle->lifePoint, pDesc->pColourRamp, &colour);

                if (pDesc->localColours != 0.0f && pDesc->genericType != PARTICLE_LINE) {
                    pParticle->localColourTime += timeDelta;
                    if (pParticle->localColourTime > pDesc->localColoursTime) {
                        sVec3 newLc;
                        f32 steps;

                        pParticle->localColourTime -= pDesc->localColoursTime;
                        newLc.x = ParticleSystemRandom(pDesc->localColours, 255.0f);
                        newLc.y = ParticleSystemRandom(pDesc->localColours, 255.0f);
                        newLc.z = ParticleSystemRandom(pDesc->localColours, 255.0f);

                        Vec3_Sub(&pParticle->localColourMod, &newLc, &pParticle->localColour);

                        steps = (pDesc->localColoursTime - pParticle->localColourTime) / timeDelta;

                        pParticle->localColourMod.x /= steps;
                        pParticle->localColourMod.y /= steps;
                        pParticle->localColourMod.z /= steps;
                    }

                    if (pDesc->localColours > 0.0f) {
                        Vec3_Add(&pParticle->localColour, &pParticle->localColour, &pParticle->localColourMod);

                        if (pParticle->localColour.x > 255.0f) {
                            pParticle->localColour.x = 255.0f;
                        }
                        if (pParticle->localColour.y > 255.0f) {
                            pParticle->localColour.y = 255.0f;
                        }
                        if (pParticle->localColour.z > 255.0f) {
                            pParticle->localColour.z = 255.0f;
                        }
                        if (pParticle->localColour.x < 0.0f) {
                            pParticle->localColour.x = 0.0f;
                        }
                        if (pParticle->localColour.y < 0.0f) {
                            pParticle->localColour.y = 0.0f;
                        }
                        if (pParticle->localColour.z < 0.0f) {
                            pParticle->localColour.z = 0.0f;
                        }

                        colour.x *= pParticle->localColour.x / 255.0f;
                        colour.y *= pParticle->localColour.y / 255.0f;
                        colour.z *= pParticle->localColour.z / 255.0f;
                    } else {
                        colour.x *= pParticle->localColour.x / 255.0f;
                        colour.y *= pParticle->localColour.x / 255.0f;
                        colour.z *= pParticle->localColour.x / 255.0f;
                    }
                }

                if (pDesc->pColourIndex) {
                    colour.x *= pParticle->colourIndexMod;
                    colour.y *= pParticle->colourIndexMod;
                    colour.z *= pParticle->colourIndexMod;
                }

                if (pDesc->blendFunc == X_BLEND_ADDITIVE || pDesc->blendFunc == X_BLEND_SUBTRACTIVE
                        || pDesc->blendFunc == X_BLEND_DSTALPHACHANNEL) {
                    f32 alpha = colour.w * 255.0f;

                    pParticle->colour = (s32) (colour.x * alpha)
                            | ((s32) (colour.y * alpha) << 8)
                            | ((s32) (colour.z * alpha) << 16) | ((s32) alpha << 24);
                } else {
                    pParticle->colour = (s32) (colour.x * 255.0f)
                            | ((s32) (colour.y * 255.0f) << 8)
                            | ((s32) (colour.z * 255.0f) << 16)
                            | ((s32) (colour.w * 255.0f) << 24);
                }

                if (pDesc->angle == PARTICLE_SYSTEM_ANGLE_ROTATE) {
                    pParticle->rotationSpeed =
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pRotationSpeedRamp, PARTICLE_RAMP_ROTATION);
                }

                pParticle->angle += (s32) (pParticle->rotationSpeed * timeDelta);

                if (pDesc->miscFlags & 0x400) {
                    pParticle->angle = scaleWidthHeight * 256.0f;
                }

                pParticle->angle &= 0x3FF;

                if (pDesc->pXMD) {
                    s16 yScale;    // our name
                    s16 xScale;    // our name

                    yScale = (s32) pParticle->animFrameTime >> 16;
                    pParticle->animFrameNum += pParticle->rotationSpeed * yScale * timeDelta / 1024.0f;
                    pParticle->animFrameNum &= 0x3FF;

                    xScale = (s32) pParticle->animFrameTime;
                    pParticle->animFrameNumPrev += pParticle->rotationSpeed * xScale * timeDelta / 1024.0f;
                    pParticle->animFrameNumPrev &= 0x3FF;
                }

                ParticleChildSpawn(pSystem, pParticle);

                if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED) {
                    if ((pSystem->pDesc->miscFlags & 0x80) || (pSystem->pDesc->miscFlags & 0x800)) {
                        sVec3 emPos;

                        Vec3_MulMat(&emPos, &pSystem->posOffset, pSystem->emitterData.pMat);
                        Vec3_Add(&emPos, &emPos, pSystem->emitterData.pPos);
                        Vec3_Add(&pParticle->finalPos, &pParticle->position, &emPos);
                    } else {
                        Vec3_Add(&pParticle->finalPos, &pParticle->position, pSystem->emitterData.pPos);
                    }
                } else if (pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW) {
                    f32 scaleFac =
                            ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pFollowEmitterRamp, PARTICLE_RAMP_FOLLOW_EMITTER);
                    sVec3 diffPos;

                    Vec3_ScaleCopy(&diffPos, &pSystem->emitterDiff, scaleFac);

                    Vec3_Add(&pParticle->basePos, &pParticle->basePos, &diffPos);

                    Vec3_Add(&pParticle->finalPos, &pParticle->position, &pParticle->basePos);
                } else {
                    Vec3_Copy(&pParticle->finalPos, &pParticle->position);
                }

                Vec3_Copy(&pParticle->oldWorldPosition, &pParticle->worldPosition);
                Vec3_Copy(&pParticle->worldPosition, &pParticle->finalPos);
            }

            done++;
        }
    }

    if (pSystem->suspendFlags & 2) {
        pSystem->suspendFlags &= ~2;
    }

    if (pSystem->emitTime >= 0.0f) {
        if (pSystem->numberAlive <= 0 && pSystem->timeSinceStart > pSystem->emitTime) {
            pSystem->alive = 0;
        }
    }
}

/*
================
ParticleChildSpawn

Starts the systems that a particle has of its own, when it is old enough
================
*/
void ParticleChildSpawn(sParticleSystem *pSystem, sParticle *pParticle)
{
    s32 ct2;
    sParticleChildDesc *pChildDesc;

    if (pSystem->pDesc->pChildList) {
        if (pParticle->pChild[0] || pParticle->pChild[1] || pParticle->pChildDesc[0] || pParticle->pChildDesc[1]) {
            Vec3_NormCopy(&pParticle->normal, &pParticle->velocity);
            ParticleSystemBuildMat(&pParticle->mat, &pParticle->normal);
        }

        for (ct2 = 0; ct2 < pSystem->pDesc->pChildList->numChildren; ct2++) {
            if (pSystem->pDesc->pChildList && !pParticle->pChild[ct2]) {
                pChildDesc = &pSystem->pDesc->pChildList->children[ct2];

                if (pChildDesc->timeWhenSpawns >= 0.0f) {
                    if (pParticle->lifePoint > pChildDesc->timeWhenSpawns) {
                        if (ParticleSystemRandom(0.0f, 100.0f) <= pChildDesc->percentage
                                && pParticle->childSystemId[ct2] != -1) {
                            if (pChildDesc->pDesc->moveWithEmitter) {
                                sParticleSystemEmitter emit;
                                sVec3 offset = { 0 };

                                if (Vec3_Len(&pParticle->velocity) != 0.0f) {
                                    Vec3_NormCopy(&pParticle->normal, &pParticle->velocity);
                                } else {
                                    Vec3_Set(&pParticle->normal, 0.0f, 1.0f, 0.0f);
                                }

                                ParticleSystemBuildMat(&pParticle->mat, &pParticle->normal);

                                emit.pMat = &pParticle->mat;
                                emit.pNormal = &pParticle->normal;
                                emit.pPos = &pParticle->worldPosition;
                                emit.pOldPos = &pParticle->oldPosition;

                                pParticle->pChild[ct2] =
                                        ParticleSystemAdd(pChildDesc->pDesc, &offset, pChildDesc->maxParticles,
                                                &pSystem->normal, 1.0f, &emit, &pParticle->pChild[ct2], pSystem->flags);
                                pParticle->pChild[ct2]->pParentParticle = pParticle;
                                pParticle->pChild[ct2]->zClip = pSystem->zClip;
                                pParticle->pChild[ct2]->renderWorld = pSystem->renderWorld;
                                pParticle->pChild[ct2]->renderElsewhere = pSystem->renderWorld;
                                pSystem->hasChild = 1;

                                pParticle->pChild[ct2]->flags &= ~VEFFECT_FLAG_KEEP_POINTER;
                            } else {
                                pParticle->pChild[ct2] =
                                        ParticleSystemAdd(pChildDesc->pDesc, &pParticle->position,
                                                pChildDesc->maxParticles, &pSystem->normal, 1.0f, NULL,
                                                &pParticle->pChild[ct2], pSystem->flags);
                                pParticle->pChild[ct2]->pParentParticle = pParticle;
                                pParticle->pChild[ct2]->renderWorld = pSystem->renderWorld;
                                pParticle->pChild[ct2]->renderElsewhere = pSystem->renderWorld;
                                pSystem->hasChild = 1;

                                pParticle->pChild[ct2]->flags &= ~VEFFECT_FLAG_KEEP_POINTER;
                            }
                        } else {
                            pParticle->childSystemId[ct2] = -1;
                        }

                        pParticle->pChildDesc[ct2] = pChildDesc;
                    }
                }
                pChildDesc++;    // no effect: it is set anew for every child
            }
        }
    }
}

/*
================
ParticleChildRemove

Ends the systems of a particle, at once or when their last particle has died
================
*/
void ParticleChildRemove(sParticleSystem *pSystem, sParticle *pParticle)
{
    s32 ct2;
    s32 ct;

    if (pSystem->hasChild) {
        for (ct2 = 0; ct2 < pSystem->pDesc->pChildList->numChildren; ct2++) {
            if (pParticle->pChild[ct2]) {
                if (pParticle->pChildDesc[ct2]->diesWithParent == 0.0f) {
                    pParticle->pChild[ct2]->pParentParticle = NULL;
                    pParticle->childSystemId[ct2] = -1;
                    ParticleSystemRemove(pParticle->pChild[ct2], 0);
                } else {
                    sParticle *pChildParticle;

                    // the child lives on: its particles stay where they are
                    pParticle->pChild[ct2]->moveWithEmitter = PARTICLE_MOVE_FREE;

                    for (ct = 0; ct < pParticle->pChild[ct2]->maxParticles; ct++) {
                        pChildParticle = &pParticle->pChild[ct2]->pParticles[ct];

                        if (pChildParticle->alive) {
                            Vec3_Copy(&pChildParticle->position, &pChildParticle->worldPosition);
                            Vec3_Copy(&pChildParticle->oldPosition, &pChildParticle->oldWorldPosition);
                        }
                    }

                    pParticle->pChild[ct2]->pParentParticle = NULL;
                    pParticle->childSystemId[ct2] = -1;
                    pParticle->pChild[ct2]->flags |= VEFFECT_FLAG_KEEP_POINTER;
                }
            }

            pParticle->pChild[ct2] = NULL;
        }
    }
}

/*
================
ParticleSystemRenderGeneric

Draws particles as squares that face the camera, with the pictures of an animation if they have one
================
*/
static void ParticleSystemRenderGeneric(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    s32 i;
    s32 done;
    s32 done2;
    sVec3 *pXYZ;
    u32 *pRGBA;
    sVec2 *pUVs;
    sVec2 *pBlendUVs;
    sVec2 *pBlendUVs2;
    sParticle *pParticle;
    f32 sd;
    f32 cd;
    sVec3 velocity;
    sVec2 originOffset;
    s32 scaled;
    s32 render;
    s32 ct;
    s32 iterations;
    s32 disconEnd;
    s32 disconStart;
    s32 renderDisconStart;
    s32 renderDisconEnd;
    s32 renderIterations;
    sVec3 vector[256];

    done2 = 0;

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;
    pUVs = pSystem->pUVs;
    pBlendUVs = pSystem->pUVs;

    scaled = 0;

    iterations = 1;
    disconEnd = -1;
    disconStart = 0;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    if (pDesc->genericType == PARTICLE_ANIMATED) {
        pBlendUVs2 = &pBlendUVs[pDesc->maxParticles * 8];
        pBlendUVs = pBlendUVs2;
    }

    if (pDesc->pScaleWidthRamp || pDesc->pScaleHeightRamp || pSystem->widthTexMod) {
        scaled = 1;
    }

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    if (pDesc->miscFlags & 2) {
        sParticle *pTest = NULL;

        done = 0;
        for (i = 0; i < pSystem->maxParticles && disconEnd == -1; i++) {
            pParticle = &pSystem->pParticles[i];
            if (pParticle->alive) {
                if (!pTest) {
                    pTest = &pSystem->pParticles[i];
                } else {
                    if (pParticle->lifePoint > pTest->lifePoint) {
                        disconStart = i;
                        disconEnd = pSystem->maxParticles;
                    }
                    pTest = pParticle;
                }
            }
        }

        if (disconEnd == -1) {
            disconStart = 0;
            disconEnd = pSystem->maxParticles;
        }
        iterations = 2;
    } else {
        done = 0;
        disconStart = 0;
        disconEnd = pSystem->maxParticles;
        iterations = 1;
    }

    renderDisconStart = disconStart;
    renderDisconEnd = disconEnd;
    renderIterations = iterations;

    // first the places in view space and the extents
    for (ct = 0; ct < iterations; ct++) {
        for (i = disconStart; i < disconEnd && done < pSystem->numberAlive; i++) {
            pParticle = &pSystem->pParticles[i];

            if (pParticle->alive) {
                if (pParticle->lifePoint > pSystem->lifePointRender) {
                    continue;
                }

                Vec3_MulMat43(&vector[done], &pParticle->finalPos, pViewMat);
                ParticleSystemUpdateExtents(pSystem, &vector[done]);

                done++;
            }
        }

        disconEnd = disconStart;
        disconStart = 0;
    }

    done = 0;

    disconStart = renderDisconStart;
    disconEnd = renderDisconEnd;
    iterations = renderIterations;

    render = ParticleSystemTestExtents(pSystem);

    pSystem->render[gPSysClass.cameraNum] = render;

    if (!render) {
        return;
    }

    for (ct = 0; ct < iterations; ct++) {
        for (i = disconStart; i < disconEnd && done < pSystem->numberAlive; i++) {
            pParticle = &pSystem->pParticles[i];

            if (pParticle->alive) {
                if (vector[done2].z < 0.0f) {
                    done2++;
                    continue;
                }

                if (pDesc->angle == PARTICLE_SYSTEM_ANGLE_MOTION) {
                    Vec3_MulMat(&velocity, &pParticle->velocity, (sMat33 *) pViewMat);

                    if (velocity.x == 0.0f && velocity.y == 0.0f) {
                        originOffset.x = pParticle->size;
                        originOffset.y = -pParticle->size;
                    } else {
                        velocity.z = 0.0f;
                        Vec3_Normalise(&velocity);
                        Vec3_Scale(&velocity, pParticle->size);
                        originOffset.x = velocity.x + velocity.y;
                        originOffset.y = -(velocity.y - velocity.x);
                    }
                } else {
                    sd = pPSysClass->rotateTable[pParticle->angle].x;
                    cd = pPSysClass->rotateTable[pParticle->angle].y;

                    if (scaled) {
                        f32 optValue1;
                        f32 optValue2;
                        f32 optValue3;
                        f32 optValue4;

                        // both arms are the same
                        if (pSystem->pDesc->miscFlags & 0x400) {
                            optValue1 = pParticle->size * cd * pParticle->scaleWidth * pSystem->widthTexMod;
                            optValue2 = pParticle->size * sd * pParticle->scaleHeight * pSystem->heightTexMod;
                            optValue3 = pParticle->size * sd * pParticle->scaleWidth * pSystem->widthTexMod;
                            optValue4 = pParticle->size * cd * pParticle->scaleHeight * pSystem->heightTexMod;
                        } else {
                            optValue1 = pParticle->size * cd * pParticle->scaleWidth * pSystem->widthTexMod;
                            optValue2 = pParticle->size * sd * pParticle->scaleHeight * pSystem->heightTexMod;
                            optValue3 = pParticle->size * sd * pParticle->scaleWidth * pSystem->widthTexMod;
                            optValue4 = pParticle->size * cd * pParticle->scaleHeight * pSystem->heightTexMod;
                        }

                        pXYZ->x = vector[done2].x + optValue1 + optValue2;
                        pXYZ->y = vector[done2].y + optValue3 - optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                        pXYZ->x = vector[done2].x - optValue1 + optValue2;
                        pXYZ->y = vector[done2].y - optValue3 - optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                        pXYZ->x = vector[done2].x + optValue1 - optValue2;
                        pXYZ->y = vector[done2].y + optValue3 + optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                        pXYZ->x = vector[done2].x - optValue1 - optValue2;
                        pXYZ->y = vector[done2].y - optValue3 + optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                    } else {
                        f32 optValue1 = pParticle->size * cd;
                        f32 optValue2 = pParticle->size * sd;

                        originOffset.x = optValue1 - optValue2;
                        originOffset.y = optValue2 + optValue1;
                    }
                }

                if (scaled == 0) {
                    pXYZ->x = vector[done2].x - originOffset.x;
                    pXYZ->y = vector[done2].y + originOffset.y;
                    pXYZ->z = vector[done2].z;
                    pXYZ++;

                    pXYZ->x = vector[done2].x - originOffset.y;
                    pXYZ->y = vector[done2].y - originOffset.x;
                    pXYZ->z = vector[done2].z;
                    pXYZ++;

                    pXYZ->x = vector[done2].x + originOffset.y;
                    pXYZ->y = vector[done2].y + originOffset.x;
                    pXYZ->z = vector[done2].z;
                    pXYZ++;

                    pXYZ->x = vector[done2].x + originOffset.x;
                    pXYZ->y = vector[done2].y - originOffset.y;
                    pXYZ->z = vector[done2].z;
                    pXYZ++;
                }

                {
                    u8 col[4];

                    *(u32 *) col = pParticle->colour;

                    col[0] = (s32) (col[0] * pSystem->tint);
                    col[1] = (s32) (col[1] * pSystem->tint);
                    col[2] = (s32) (col[2] * pSystem->tint);
                    col[3] = (s32) (col[3] * pSystem->tint);

                    *pRGBA++ = *(u32 *) col;
                    *pRGBA++ = *(u32 *) col;
                    *pRGBA++ = *(u32 *) col;
                    *pRGBA++ = *(u32 *) col;
                }

                if (pDesc->genericType == PARTICLE_ANIMATED || pDesc->genericType == PARTICLE_ANIMATED_RANDOM) {
                    s32 tileTemp;
                    sVec2 tileOffset;

                    tileTemp = pParticle->animFrameNum / pSystem->animSubDiv;
                    tileOffset.y = 1.0f - pSystem->animSubStep - pSystem->animSubStep * tileTemp;
                    tileTemp = pParticle->animFrameNum % pSystem->animSubDiv;
                    tileOffset.x = pSystem->animSubStep * tileTemp;

                    pUVs->x = tileOffset.x;
                    pUVs->y = tileOffset.y;
                    pUVs++;

                    pUVs->x = tileOffset.x + pSystem->animSubStep;
                    pUVs->y = tileOffset.y;
                    pUVs++;

                    pUVs->x = tileOffset.x;
                    pUVs->y = tileOffset.y + pSystem->animSubStep;
                    pUVs++;

                    pUVs->x = tileOffset.x + pSystem->animSubStep;
                    pUVs->y = tileOffset.y + pSystem->animSubStep;
                    pUVs++;

                    if (pDesc->animFlags & 1) {
                        tileTemp = pParticle->animFrameNumPrev / pSystem->animSubDiv;
                        tileOffset.y = 1.0f - pSystem->animSubStep - pSystem->animSubStep * tileTemp;
                        tileTemp = pParticle->animFrameNumPrev % pSystem->animSubDiv;
                        tileOffset.x = pSystem->animSubStep * tileTemp;

                        pBlendUVs->x = tileOffset.x;
                        pBlendUVs->y = tileOffset.y;
                        pBlendUVs++;

                        pBlendUVs->x = tileOffset.x + pSystem->animSubStep;
                        pBlendUVs->y = tileOffset.y;
                        pBlendUVs++;

                        pBlendUVs->x = tileOffset.x;
                        pBlendUVs->y = tileOffset.y + pSystem->animSubStep;
                        pBlendUVs++;

                        pBlendUVs->x = tileOffset.x + pSystem->animSubStep;
                        pBlendUVs->y = tileOffset.y + pSystem->animSubStep;
                        pBlendUVs++;
                    }
                }

                // no texture of its own: the picture that is being drawn, as it is behind the particle
                if (pDesc->pTexture == (sXTexture *) -1) {
                    pUVs->x = (vector[done2].x - originOffset.x) / vector[done2].z + 0.5f;
                    pUVs->y = 0.5f - (vector[done2].y + originOffset.y) / vector[done2].z
                            * XGetFloat(X_FLOAT_ASPECT_RATIO);
                    pUVs++;

                    pUVs->x = (vector[done2].x - originOffset.x) / vector[done2].z + 0.5f;
                    pUVs->y = 0.5f - (vector[done2].y - originOffset.y) / vector[done2].z
                            * XGetFloat(X_FLOAT_ASPECT_RATIO);
                    pUVs++;

                    pUVs->x = (vector[done2].x + originOffset.x) / vector[done2].z + 0.5f;
                    pUVs->y = 0.5f - (vector[done2].y + originOffset.y) / vector[done2].z
                            * XGetFloat(X_FLOAT_ASPECT_RATIO);
                    pUVs++;

                    pUVs->x = (vector[done2].x + originOffset.x) / vector[done2].z + 0.5f;
                    pUVs->y = 0.5f - (vector[done2].y - originOffset.y) / vector[done2].z
                            * XGetFloat(X_FLOAT_ASPECT_RATIO);
                    pUVs++;
                }

                done2++;
                done++;
            }
        }

        disconEnd = disconStart;
        disconStart = 0;
    }

    XDisable(X_LIGHTING);
    if (render == 1) {
        XEnable(X_CLIPPING);
    }
    XDepthMask(false);
    XDisable(X_CULL_FACE);
    XEnable(X_BLEND);
    XBlendFunc(0, pDesc->blendFunc);

    if (pDesc->miscFlags & 0x10) {
        XDisable(X_DEPTH_TEST);
    } else {
        XEnable(X_DEPTH_TEST);
    }

    XDisable(X_FOG);

    XSetTexture(0, pDesc->pTexture);

    XEnable(X_TEXTURE_PASS_0);

    if (pDesc->animFlags & 1) {
        XEnable(X_TEXTURE_PASS_1);
        XBlendFunc(1, X_BLEND_DSTALPHACHANNEL);
        XSetTexture(1, pDesc->pTexture);
    }

    XVertexPointer((f32 *) pSystem->pXYZs, sizeof(sVec3));
    XColorPointer((u8 *) pSystem->pRGBAs, sizeof(u32));
    XTexCoordPointer(0, (f32 *) pSystem->pUVs, sizeof(sVec2));
    XEdgeFlagPointer(pSystem->pEdges, sizeof(s8));

    if (pDesc->animFlags & 1) {
        XTexCoordPointer(1, (f32 *) pBlendUVs2, sizeof(sVec2));
    }

    // BUG: render is an array, so this is always true. render[cameraNum] is meant
    if (pSystem->render && done) {
        XTexClamp(X_CLAMP_CLAMP);
        XDrawArrays(X_TRIANGLE_STRIP, 0, done * 4);
    }

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    if (pDesc->animFlags & 1) {
        XTexCoordPointer(1, NULL, 0);
    }
    XEdgeFlagPointer(NULL, 0);

    XDepthMask(true);
    if (render == 1) {
        XDisable(X_CLIPPING);
    }
    XDisable(X_BLEND);

    if (pDesc->miscFlags & 0x10) {
        XEnable(X_DEPTH_TEST);
    }

    if (pDesc->animFlags & 1) {
        XDisable(X_TEXTURE_PASS_1);
        XDisable(X_TEXTURE_PASS_0);
    }
}

/*
================
ParticleSystemRenderGenericWorld

Draws particles as squares that lie along their direction
================
*/
static void ParticleSystemRenderGenericWorld(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    s32 i;
    s32 done;
    s32 done2;
    sVec3 *pXYZ;
    u32 *pRGBA;
    sVec2 *pBlendUVs;
    sVec2 *pBlendUVs2;
    sParticle *pParticle;
    f32 sd;
    f32 cd;
    sVec3 velocity;
    sVec2 originOffset;
    s32 scaled;
    s32 render;
    s32 ct;
    s32 iterations;
    s32 disconEnd;
    s32 disconStart;
    s32 renderDisconStart;
    s32 renderDisconEnd;
    s32 renderIterations;
    sVec3 vector[256];

    done2 = 0;

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;
    pBlendUVs = pSystem->pUVs;

    scaled = 0;

    iterations = 1;
    disconEnd = -1;
    disconStart = 0;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    if (pDesc->genericType == PARTICLE_ANIMATED) {
        pBlendUVs2 = &pBlendUVs[pDesc->maxParticles * 8];
    }

    if (pDesc->pScaleWidthRamp || pDesc->pScaleHeightRamp || pSystem->widthTexMod) {
        scaled = 1;
    }

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    if (pDesc->miscFlags & 2) {
        sParticle *pTest = NULL;

        done = 0;
        for (i = 0; i < pSystem->maxParticles && disconEnd == -1; i++) {
            pParticle = &pSystem->pParticles[i];
            if (pParticle->alive) {
                if (!pTest) {
                    pTest = &pSystem->pParticles[i];
                } else {
                    if (pParticle->lifePoint > pTest->lifePoint) {
                        disconStart = i;
                        disconEnd = pSystem->maxParticles;
                    }
                    pTest = pParticle;
                }
            }
        }

        if (disconEnd == -1) {
            disconStart = 0;
            disconEnd = pSystem->maxParticles;
        }
        iterations = 2;
    } else {
        done = 0;
        disconStart = 0;
        disconEnd = pSystem->maxParticles;
        iterations = 1;
    }

    renderDisconStart = disconStart;
    renderDisconEnd = disconEnd;
    renderIterations = iterations;

    // first the places in view space and the extents
    for (ct = 0; ct < iterations; ct++) {
        for (i = disconStart; i < disconEnd && done < pSystem->numberAlive; i++) {
            pParticle = &pSystem->pParticles[i];

            if (pParticle->alive) {
                if (pParticle->lifePoint > pSystem->lifePointRender) {
                    continue;
                }

                Vec3_MulMat43(&vector[done], &pParticle->finalPos, pViewMat);
                ParticleSystemUpdateExtents(pSystem, &vector[done]);

                done++;
            }
        }

        disconEnd = disconStart;
        disconStart = 0;
    }

    done = 0;

    disconStart = renderDisconStart;
    disconEnd = renderDisconEnd;
    iterations = renderIterations;

    render = ParticleSystemTestExtents(pSystem);

    if (!render) {
        return;
    }

    for (ct = 0; ct < iterations; ct++) {
        for (i = disconStart; i < disconEnd && done < pSystem->numberAlive; i++) {
            pParticle = &pSystem->pParticles[i];

            if (pParticle->alive) {
                if (vector[done2].z < 0.0f) {
                    done2++;
                    continue;
                }

                if (pDesc->angle == PARTICLE_SYSTEM_ANGLE_MOTION) {
                    Vec3_MulMat(&velocity, &pParticle->velocity, (sMat33 *) pViewMat);

                    if (velocity.x == 0.0f && velocity.y == 0.0f) {
                        originOffset.x = pParticle->size;
                        originOffset.y = -pParticle->size;
                    } else {
                        velocity.z = 0.0f;
                        Vec3_Normalise(&velocity);
                        Vec3_Scale(&velocity, pParticle->size);
                        originOffset.x = velocity.x + velocity.y;
                        originOffset.y = -(velocity.y - velocity.x);
                    }
                } else {
                    sd = pPSysClass->rotateTable[pParticle->angle].x;
                    cd = pPSysClass->rotateTable[pParticle->angle].y;

                    if (scaled) {
                        f32 optValue1;
                        f32 optValue2;
                        f32 optValue3;
                        f32 optValue4;

                        optValue1 = pParticle->size * cd * pParticle->scaleWidth * pSystem->widthTexMod;
                        optValue2 = pParticle->size * sd * pParticle->scaleHeight * pSystem->heightTexMod;
                        optValue3 = pParticle->size * sd * pParticle->scaleWidth * pSystem->widthTexMod;
                        optValue4 = pParticle->size * cd * pParticle->scaleHeight * pSystem->heightTexMod;

                        pXYZ->x = vector[done2].x + optValue1 + optValue2;
                        pXYZ->y = vector[done2].y + optValue3 - optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                        pXYZ->x = vector[done2].x - optValue1 + optValue2;
                        pXYZ->y = vector[done2].y - optValue3 - optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                        pXYZ->x = vector[done2].x + optValue1 - optValue2;
                        pXYZ->y = vector[done2].y + optValue3 + optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                        pXYZ->x = vector[done2].x - optValue1 - optValue2;
                        pXYZ->y = vector[done2].y - optValue3 + optValue4;
                        pXYZ->z = vector[done2].z;
                        pXYZ++;
                    } else {
                        f32 optValue1 = pParticle->size * cd;
                        f32 optValue2 = pParticle->size * sd;

                        originOffset.x = optValue1 - optValue2;
                        originOffset.y = optValue2 + optValue1;
                    }
                }

                if (scaled == 0) {
                    sVec3 tempVec;

                    Vec3_NormCopy(&pParticle->normal, &pParticle->velocity);

                    ParticleSystemBuildMat(&pParticle->mat, &pParticle->normal);

                    tempVec.x = pParticle->miscF * originOffset.y;
                    tempVec.z = -originOffset.x;
                    tempVec.y = (1.0f - pParticle->miscF) * originOffset.y;

                    Vec3_MulMat(&tempVec, &tempVec, &pParticle->mat);
                    Vec3_Add(&tempVec, &tempVec, &pParticle->finalPos);
                    Vec3_MulMat43(&tempVec, &tempVec, pViewMat);
                    pXYZ->x = tempVec.x;
                    pXYZ->y = tempVec.y;
                    pXYZ->z = tempVec.z;
                    pXYZ++;

                    tempVec.x = pParticle->miscF * -originOffset.x;
                    tempVec.z = -originOffset.y;
                    tempVec.y = (1.0f - pParticle->miscF) * -originOffset.x;

                    Vec3_MulMat(&tempVec, &tempVec, &pParticle->mat);
                    Vec3_Add(&tempVec, &tempVec, &pParticle->finalPos);
                    Vec3_MulMat43(&tempVec, &tempVec, pViewMat);
                    pXYZ->x = tempVec.x;
                    pXYZ->y = tempVec.y;
                    pXYZ->z = tempVec.z;
                    pXYZ++;

                    tempVec.x = pParticle->miscF * originOffset.x;
                    tempVec.z = originOffset.y;
                    tempVec.y = (1.0f - pParticle->miscF) * originOffset.x;

                    Vec3_MulMat(&tempVec, &tempVec, &pParticle->mat);
                    Vec3_Add(&tempVec, &tempVec, &pParticle->finalPos);
                    Vec3_MulMat43(&tempVec, &tempVec, pViewMat);
                    pXYZ->x = tempVec.x;
                    pXYZ->y = tempVec.y;
                    pXYZ->z = tempVec.z;
                    pXYZ++;

                    tempVec.x = pParticle->miscF * -originOffset.y;
                    tempVec.z = originOffset.x;
                    tempVec.y = (1.0f - pParticle->miscF) * -originOffset.y;

                    Vec3_MulMat(&tempVec, &tempVec, &pParticle->mat);
                    Vec3_Add(&tempVec, &tempVec, &pParticle->finalPos);
                    Vec3_MulMat43(&tempVec, &tempVec, pViewMat);
                    pXYZ->x = tempVec.x;
                    pXYZ->y = tempVec.y;
                    pXYZ->z = tempVec.z;
                    pXYZ++;
                }

                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;

                done2++;
                done++;
            }
        }

        disconEnd = disconStart;
        disconStart = 0;
    }

    XDisable(X_LIGHTING);
    if (render == 1) {
        XEnable(X_CLIPPING);
    }
    XDepthMask(false);
    XDisable(X_CULL_FACE);
    XEnable(X_BLEND);
    XBlendFunc(0, pDesc->blendFunc);

    if (pDesc->miscFlags & 0x10) {
        XDisable(X_DEPTH_TEST);
    }

    XDisable(X_FOG);

    XSetTexture(0, pDesc->pTexture);

    XEnable(X_TEXTURE_PASS_0);

    if (pDesc->animFlags & 1) {
        XEnable(X_TEXTURE_PASS_1);
        XBlendFunc(1, X_BLEND_DSTALPHACHANNEL);
        XSetTexture(1, pDesc->pTexture);
    }

    XVertexPointer((f32 *) pSystem->pXYZs, sizeof(sVec3));
    XColorPointer((u8 *) pSystem->pRGBAs, sizeof(u32));
    XTexCoordPointer(0, (f32 *) pSystem->pUVs, sizeof(sVec2));
    XEdgeFlagPointer(pSystem->pEdges, sizeof(s8));

    if (pDesc->animFlags & 1) {
        XTexCoordPointer(1, (f32 *) pBlendUVs2, sizeof(sVec2));
    }

    // BUG: render is an array, so this is always true. render[cameraNum] is meant
    if (pSystem->render) {
        XTexClamp(X_CLAMP_CLAMP);
        XDrawArrays(X_TRIANGLE_STRIP, 0, done * 4);
    }

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);
    if (pDesc->animFlags & 1) {
        XTexCoordPointer(1, NULL, 0);
    }
    XEdgeFlagPointer(NULL, 0);

    XDepthMask(true);
    if (render == 1) {
        XDisable(X_CLIPPING);
    }
    XDisable(X_BLEND);

    if (pDesc->miscFlags & 0x10) {
        XEnable(X_DEPTH_TEST);
    }

    if (pDesc->animFlags & 1) {
        XDisable(X_TEXTURE_PASS_1);
        XDisable(X_TEXTURE_PASS_0);
    }
}

/*
================
ParticleSystemRenderStrips

Draws particles as a band: each is joined to the one before it
================
*/
static void ParticleSystemRenderStrips(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    sVec3 *pXYZ;
    u32 *pRGBA;
    sVec2 *pUVs;

    pUVs = pSystem->pUVs;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    XDisable(X_LIGHTING);

    XDepthMask(false);
    XBlendFunc(0, pDesc->blendFunc);
    XEnable(X_BLEND);

    if (!(pDesc->miscFlags & 1)) {
        XDisable(X_CULL_FACE);
    }

    XSetTexture(0, pDesc->pTexture);
    XEnable(X_TEXTURE_PASS_0);

    XSetTexture(0, pDesc->pTexture);

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;

    ParticleSystemRenderStripLoop(pSystem, pSystem->stripControl, pSystem->maxParticles, pViewMat, 0);

    ParticleSystemRenderStripLoop(pSystem, 0, pSystem->stripControl, pViewMat, 1);

    pSystem->pXYZs = pXYZ;
    pSystem->pRGBAs = pRGBA;

    if (ParticleSystemTestExtents(pSystem)) {
        XVertexPointer((f32 *) pSystem->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pSystem->pRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pSystem->pEdges, sizeof(s8));

        // BUG: render is an array, so this is always true. render[cameraNum] is meant
        if (pSystem->render) {
            XDrawArrays(X_TRIANGLE_STRIP, 0, pSystem->numberAlive * 4);
        }
        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);
    }

    XDepthMask(true);

    if (!(pDesc->miscFlags & 1)) {
        XEnable(X_CULL_FACE);
    }

    XDisable(X_BLEND);
    XDisable(X_TEXTURE_PASS_0);
}

/*
================
ParticleSystemRenderStripLoop

Builds the vertices of a band from start to end. It starts anew where the oldest particle is, first with which 0, then the rest with 1
================
*/
void ParticleSystemRenderStripLoop(sParticleSystem *pSystem, s32 start, s32 end, sMat43 *pViewMat, s32 which)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    s32 i;
    sVec3 vector[4];
    sVec3 *pXYZ;
    u32 *pRGBA;
    sParticle *pParticle;
    f32 sd;
    f32 cd;
    sVec2 originOffset;
    sVec3 *pTempXYZ;

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;

    for (i = start; i < end; i++) {
        pParticle = &pSystem->pParticles[i];

        if (pParticle->alive) {
            {
                sVec3 tempVec;

                sd = -pPSysClass->rotateTable[pParticle->angle].y;
                cd = pPSysClass->rotateTable[pParticle->angle].x;

                originOffset.x = pParticle->size * cd + pParticle->size * -sd;
                originOffset.y = pParticle->size * sd + pParticle->size * cd;

                tempVec.z = 0.0f;
                tempVec.y = 0.0f;

                if (i == pSystem->stripControl && which == 0) {
                    tempVec.x = -originOffset.x;
                    tempVec.y = 0.0f;
                    tempVec.z = originOffset.y;
                    Vec3_MulMat(&vector[0], &tempVec, &pParticle->mat);

                    tempVec.x = -originOffset.y;
                    tempVec.y = 0.0f;
                    tempVec.z = -originOffset.x;
                    Vec3_MulMat(&vector[1], &tempVec, &pParticle->mat);

                    Vec3_Add(&vector[0], &vector[0], &pParticle->position);
                    Vec3_Add(&vector[1], &vector[1], &pParticle->position);

                    Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
                    Vec3_MulMat43(&vector[1], &vector[1], pViewMat);
                }

                tempVec.x = originOffset.y;
                tempVec.y = 0.0f;
                tempVec.z = originOffset.x;
                Vec3_MulMat(&vector[2], &tempVec, &pParticle->mat);

                tempVec.x = originOffset.x;
                tempVec.y = 0.0f;
                tempVec.z = -originOffset.y;
                Vec3_MulMat(&vector[3], &tempVec, &pParticle->mat);

                Vec3_Add(&vector[2], &vector[2], &pParticle->position);
                Vec3_Add(&vector[3], &vector[3], &pParticle->position);

                Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
                Vec3_MulMat43(&vector[3], &vector[3], pViewMat);
            }

            if (i == pSystem->stripControl && which == 0) {
                pXYZ->x = vector[0].x;
                pXYZ->y = vector[0].y;
                pXYZ->z = vector[0].z;
                pXYZ++;

                pXYZ->x = vector[1].x;
                pXYZ->y = vector[1].y;
                pXYZ->z = vector[1].z;
                pXYZ++;

                pXYZ->x = vector[2].x;
                pXYZ->y = vector[2].y;
                pXYZ->z = vector[2].z;
                pXYZ++;

                pXYZ->x = vector[3].x;
                pXYZ->y = vector[3].y;
                pXYZ->z = vector[3].z;
                pXYZ++;

                ParticleSystemUpdateExtents(pSystem, &vector[0]);
                ParticleSystemUpdateExtents(pSystem, &vector[1]);
                ParticleSystemUpdateExtents(pSystem, &vector[2]);
                ParticleSystemUpdateExtents(pSystem, &vector[3]);

                *pRGBA++ = 0;
                *pRGBA++ = 0;
                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;
            } else {
                u32 *pRGBAPrev = pRGBA - 2;

                pTempXYZ = pXYZ - 2;

                pXYZ->x = pTempXYZ->x;
                pXYZ->y = pTempXYZ->y;
                pXYZ->z = pTempXYZ->z;
                pXYZ++;
                pTempXYZ++;

                pXYZ->x = pTempXYZ->x;
                pXYZ->y = pTempXYZ->y;
                pXYZ->z = pTempXYZ->z;
                pXYZ++;

                pXYZ->x = vector[2].x;
                pXYZ->y = vector[2].y;
                pXYZ->z = vector[2].z;
                pXYZ++;

                pXYZ->x = vector[3].x;
                pXYZ->y = vector[3].y;
                pXYZ->z = vector[3].z;
                pXYZ++;

                ParticleSystemUpdateExtents(pSystem, &vector[2]);
                ParticleSystemUpdateExtents(pSystem, &vector[3]);

                *pRGBA++ = *pRGBAPrev;
                pRGBAPrev++;
                *pRGBA++ = *pRGBAPrev;

                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;
            }
        }
    }

    if (which == 0) {
        pSystem->pXYZs = pXYZ;
        pSystem->pRGBAs = pRGBA;
    }
}

/*
================
ParticleSystemRenderBanners

Draws particles as a banner: a band whose direction is that of the system
================
*/
static void ParticleSystemRenderBanners(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    sVec3 *pXYZ;
    u32 *pRGBA;
    sVec2 *pUVs;

    pUVs = pSystem->pUVs;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    XDisable(X_LIGHTING);

    XDepthMask(false);
    XBlendFunc(0, pDesc->blendFunc);
    XEnable(X_BLEND);

    if (!(pDesc->miscFlags & 1)) {
        XDisable(X_CULL_FACE);
    }

    XSetTexture(0, pDesc->pTexture);
    XEnable(X_TEXTURE_PASS_0);

    XSetTexture(0, pDesc->pTexture);

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;

    ParticleSystemRenderBannerLoop(pSystem, pSystem->stripControl, pSystem->maxParticles, pViewMat, 0);

    ParticleSystemRenderBannerLoop(pSystem, 0, pSystem->stripControl, pViewMat, 1);

    pSystem->pXYZs = pXYZ;
    pSystem->pRGBAs = pRGBA;

    if (ParticleSystemTestExtents(pSystem)) {
        XVertexPointer((f32 *) pSystem->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pSystem->pRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pSystem->pEdges, sizeof(s8));

        // BUG: render is an array, so this is always true. render[cameraNum] is meant
        if (pSystem->render) {
            XDrawArrays(X_TRIANGLE_STRIP, 0, pSystem->numberAlive * 4);
        }

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);
    }

    XDepthMask(true);

    if (!(pDesc->miscFlags & 1)) {
        XEnable(X_CULL_FACE);
    }

    XDisable(X_BLEND);
}

/*
================
ParticleSystemRenderBannerLoop

Builds the vertices of a banner from start to end
================
*/
void ParticleSystemRenderBannerLoop(sParticleSystem *pSystem, s32 start, s32 end, sMat43 *pViewMat, s32 which)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    s32 i;
    sVec3 vector[4];
    sVec3 *pXYZ;
    u32 *pRGBA;
    sParticle *pParticle;
    f32 sd;
    f32 cd;
    sVec2 originOffset;
    sVec3 *pTempXYZ;
    sMat33 tempMat;

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;

    ParticleSystemBuildMat(&tempMat, &pSystem->normal);

    for (i = start; i < end; i++) {
        pParticle = &pSystem->pParticles[i];

        if (pParticle->alive) {
            {
                sVec3 tempVec;

                sd = -pPSysClass->rotateTable[pParticle->angle].y;
                cd = pPSysClass->rotateTable[pParticle->angle].x;

                tempVec.z = 0.0f;
                tempVec.y = 0.0f;

                if (which && i == 0) {
                    originOffset.x = pParticle->size * cd + pParticle->size * -sd;
                    originOffset.y = pParticle->size * sd + pParticle->size * cd;

                    tempVec.x = -originOffset.x;
                    tempVec.z = originOffset.y;
                    Vec3_MulMat(&vector[0], &tempVec, &tempMat);

                    tempVec.x = -originOffset.y;
                    tempVec.z = -originOffset.x;
                    Vec3_MulMat(&vector[1], &tempVec, &tempMat);

                    Vec3_Add(&vector[0], &vector[0], &pParticle->position);
                    Vec3_Add(&vector[1], &vector[1], &pParticle->position);

                    Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
                    Vec3_MulMat43(&vector[1], &vector[1], pViewMat);
                }

                originOffset.x = pParticle->size * cd + pParticle->size * -sd;
                originOffset.y = pParticle->size * sd + pParticle->size * cd;

                tempVec.x = originOffset.y;
                tempVec.z = originOffset.x;
                Vec3_MulMat(&vector[2], &tempVec, &tempMat);

                tempVec.x = originOffset.x;
                tempVec.z = -originOffset.y;
                Vec3_MulMat(&vector[3], &tempVec, &tempMat);

                Vec3_Add(&vector[2], &vector[2], &pParticle->position);
                Vec3_Add(&vector[3], &vector[3], &pParticle->position);

                Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
                Vec3_MulMat43(&vector[3], &vector[3], pViewMat);
            }

            if (which && i == 0) {
                pXYZ->x = vector[0].x;
                pXYZ->y = vector[0].y;
                pXYZ->z = vector[0].z;
                pXYZ++;

                pXYZ->x = vector[1].x;
                pXYZ->y = vector[1].y;
                pXYZ->z = vector[1].z;
                pXYZ++;

                pXYZ->x = vector[2].x;
                pXYZ->y = vector[2].y;
                pXYZ->z = vector[2].z;
                pXYZ++;

                pXYZ->x = vector[3].x;
                pXYZ->y = vector[3].y;
                pXYZ->z = vector[3].z;
                pXYZ++;

                ParticleSystemUpdateExtents(pSystem, &vector[0]);
                ParticleSystemUpdateExtents(pSystem, &vector[1]);
                ParticleSystemUpdateExtents(pSystem, &vector[2]);
                ParticleSystemUpdateExtents(pSystem, &vector[3]);
            } else {
                pTempXYZ = pXYZ - 2;

                pXYZ->x = pTempXYZ->x;
                pXYZ->y = pTempXYZ->y;
                pXYZ->z = pTempXYZ->z;
                pXYZ++;
                pTempXYZ++;

                pXYZ->x = pTempXYZ->x;
                pXYZ->y = pTempXYZ->y;
                pXYZ->z = pTempXYZ->z;
                pXYZ++;

                pXYZ->x = vector[2].x;
                pXYZ->y = vector[2].y;
                pXYZ->z = vector[2].z;
                pXYZ++;

                pXYZ->x = vector[3].x;
                pXYZ->y = vector[3].y;
                pXYZ->z = vector[3].z;

                ParticleSystemUpdateExtents(pSystem, &vector[2]);
                ParticleSystemUpdateExtents(pSystem, &vector[3]);

                pXYZ++;
            }

            *pRGBA++ = pParticle->colour;
            *pRGBA++ = pParticle->colour;
            *pRGBA++ = pParticle->colour;
            *pRGBA++ = pParticle->colour;
        }
    }

    if (which == 0) {
        pSystem->pXYZs = pXYZ;
        pSystem->pRGBAs = pRGBA;
    }
}

/*
================
ParticleSystemRenderShock

Draws particles as squares that lie across the system's direction
================
*/
static void ParticleSystemRenderShock(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    s32 i;
    sVec3 vector[4];
    sVec3 *pXYZ;
    u32 *pRGBA;
    sVec2 *pUVs;
    sParticle *pParticle;
    f32 sd;
    f32 cd;
    sVec2 originOffset;
    sMat33 rotMat;
    sMat33 mat;

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;
    pUVs = pSystem->pUVs;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    XDisable(X_LIGHTING);

    XDepthMask(false);

    if (!(pDesc->miscFlags & 1)) {
        XDisable(X_CULL_FACE);
    }

    XBlendFunc(0, pDesc->blendFunc);
    XEnable(X_BLEND);
    XSetTexture(0, pDesc->pTexture);
    XEnable(X_TEXTURE_PASS_0);

    XSetTexture(0, pDesc->pTexture);

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    ParticleSystemBuildMat(&mat, &pSystem->normal);

    // BUG: Yz and Zz are put in Xz too
    rotMat.Xx = pViewMat->Xx;
    rotMat.Xy = pViewMat->Xy;
    rotMat.Xz = pViewMat->Xz;
    rotMat.Yx = pViewMat->Yx;
    rotMat.Yy = pViewMat->Yy;
    rotMat.Xz = pViewMat->Yz;
    rotMat.Zx = pViewMat->Zx;
    rotMat.Zy = pViewMat->Zy;
    rotMat.Xz = pViewMat->Zz;

    for (i = 0; i < pSystem->maxParticles; i++) {
        pParticle = &pSystem->pParticles[i];

        if (pParticle->alive) {
            sVec3 tempVec;

            if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED || pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW) {
                Vec3_Add(&vector[0], &pParticle->position, pSystem->emitterData.pPos);

                Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
            } else {
                sd = -pPSysClass->rotateTable[pParticle->angle].y;
                cd = pPSysClass->rotateTable[pParticle->angle].x;

                originOffset.x = pParticle->size * cd + pParticle->size * -sd;
                originOffset.y = pParticle->size * sd + pParticle->size * cd;
            }

            tempVec.z = 0.0f;

            tempVec.x = -originOffset.x;
            tempVec.y = originOffset.y;
            Vec3_MulMat(&vector[0], &tempVec, &mat);

            tempVec.x = -originOffset.y;
            tempVec.y = -originOffset.x;
            Vec3_MulMat(&vector[1], &tempVec, &mat);

            Vec3_Add(&vector[0], &vector[0], &pParticle->position);
            Vec3_Add(&vector[1], &vector[1], &pParticle->position);

            Vec3_MulMat43(&vector[0], &vector[0], pViewMat);
            Vec3_MulMat43(&vector[1], &vector[1], pViewMat);

            tempVec.x = originOffset.y;
            tempVec.y = originOffset.x;
            Vec3_MulMat(&vector[2], &tempVec, &mat);

            tempVec.x = originOffset.x;
            tempVec.y = -originOffset.y;
            Vec3_MulMat(&vector[3], &tempVec, &mat);

            Vec3_Add(&vector[2], &vector[2], &pParticle->position);
            Vec3_Add(&vector[3], &vector[3], &pParticle->position);

            Vec3_MulMat43(&vector[2], &vector[2], pViewMat);
            Vec3_MulMat43(&vector[3], &vector[3], pViewMat);

            pXYZ->x = vector[0].x;
            pXYZ->y = vector[0].y;
            pXYZ->z = vector[0].z;
            pXYZ++;

            pXYZ->x = vector[1].x;
            pXYZ->y = vector[1].y;
            pXYZ->z = vector[1].z;
            pXYZ++;

            pXYZ->x = vector[2].x;
            pXYZ->y = vector[2].y;
            pXYZ->z = vector[2].z;
            pXYZ++;

            pXYZ->x = vector[3].x;
            pXYZ->y = vector[3].y;
            pXYZ->z = vector[3].z;
            pXYZ++;

            ParticleSystemUpdateExtents(pSystem, &vector[0]);
            ParticleSystemUpdateExtents(pSystem, &vector[1]);
            ParticleSystemUpdateExtents(pSystem, &vector[2]);
            ParticleSystemUpdateExtents(pSystem, &vector[3]);

            *pRGBA++ = pParticle->colour;
            *pRGBA++ = pParticle->colour;
            *pRGBA++ = pParticle->colour;
            *pRGBA++ = pParticle->colour;
        }
    }

    if (ParticleSystemTestExtents(pSystem)) {
        XVertexPointer((f32 *) pSystem->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pSystem->pRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pSystem->pEdges, sizeof(s8));

        // BUG: render is an array, so this is always true. render[cameraNum] is meant
        if (pSystem->render) {
            XDrawArrays(X_TRIANGLE_STRIP, 0, pSystem->numberAlive * 4);
        }

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);
    }

    XDepthMask(true);

    if (!(pDesc->miscFlags & 1)) {
        XEnable(X_CULL_FACE);
    }

    XDisable(X_BLEND);
}

/*
================
ParticleSystemRenderPoint

Draws particles as points
================
*/
static void ParticleSystemRenderPoint(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    s32 i;
    s32 done;
    sVec3 vector;
    sVec3 *pXYZ;
    u32 *pRGBA;
    sParticle *pParticle;
    f32 sd;
    f32 cd;
    sVec3 velocity;
    sVec2 originOffset;
    sMat33 rotMat;
    s32 stride;

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    XDisable(X_LIGHTING);

    XDepthMask(false);
    XBlendFunc(0, pDesc->blendFunc);
    XEnable(X_BLEND);

    XSetTexture(0, NULL);
    XDisable(X_TEXTURE_PASS_0);

    for (i = 0, done = 0; i < pSystem->maxParticles && done < pSystem->numberAlive; i++) {
        pParticle = &pSystem->pParticles[i];

        if (pParticle->alive) {
            if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED) {
                Vec3_Add(&vector, &pParticle->position, pSystem->emitterData.pPos);
                Vec3_MulMat43(&vector, &vector, pViewMat);
            } else {
                if (pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW) {
                    f32 scaleFac = ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pFollowEmitterRamp, PARTICLE_RAMP_FOLLOW_EMITTER);
                    sVec3 diffPos;

                    Vec3_ScaleCopy(&diffPos, &pSystem->emitterDiff, scaleFac);

                    Vec3_Add(&pParticle->basePos, &pParticle->basePos, &diffPos);

                    Vec3_Add(&vector, &pParticle->position, &pParticle->basePos);

                    Vec3_MulMat43(&vector, &vector, pViewMat);
                } else {
                    if (pDesc->emitterType == PARTICLE_SYSTEM_EMITTER_CAMERA) {
                        Vec3_MulMat(&vector, &pParticle->position, pPSysClass->pCameraMat);
                        Vec3_Add(&vector, &vector, pPSysClass->pCameraPos);

                        Vec3_MulMat43(&vector, &vector, pViewMat);
                    } else {
                        if (pDesc->emitterType == PARTICLE_SYSTEM_EMITTER_CAMERA_WORLD) {
                            Vec3_MulMat(&vector, &pParticle->position, pPSysClass->pCameraMat);
                            Vec3_Add(&vector, &vector, pPSysClass->pCameraPos);

                            vector.y = pParticle->position.y + pPSysClass->pCameraPos->y;

                            Vec3_MulMat43(&vector, &vector, pViewMat);
                        } else {
                            Vec3_MulMat43(&vector, &pParticle->position, pViewMat);
                        }
                    }
                }
            }
            if (pParticle->size != 0.0f) {
                if (pDesc->angle == PARTICLE_SYSTEM_ANGLE_MOTION) {
                    // BUG: nothing has set rotMat, and it is no sMat43
                    Vec3_MulMat43(&velocity, &pParticle->velocity, (sMat43 *) &rotMat);

                    if (velocity.x == 0.0f && velocity.y == 0.0f) {
                        originOffset.x = pParticle->size;
                        originOffset.y = -pParticle->size;
                    } else {
                        velocity.z = 0.0f;
                        Vec3_Normalise(&velocity);
                        Vec3_Scale(&velocity, pParticle->size);
                        originOffset.x = velocity.x + velocity.y;
                        originOffset.y = -(velocity.y - velocity.x);
                    }
                } else {
                    sd = -pPSysClass->rotateTable[pParticle->angle].y;
                    cd = pPSysClass->rotateTable[pParticle->angle].x;
                    originOffset.x = pParticle->size * cd + pParticle->size * -sd;
                    originOffset.y = pParticle->size * sd + pParticle->size * cd;
                }

                stride = 4;

                pXYZ->x = vector.x - originOffset.x;
                pXYZ->y = vector.y + originOffset.y;
                pXYZ->z = vector.z;
                pXYZ++;

                pXYZ->x = vector.x - originOffset.y;
                pXYZ->y = vector.y - originOffset.x;
                pXYZ->z = vector.z;
                pXYZ++;

                pXYZ->x = vector.x + originOffset.y;
                pXYZ->y = vector.y + originOffset.x;
                pXYZ->z = vector.z;
                pXYZ++;

                pXYZ->x = vector.x + originOffset.x;
                pXYZ->y = vector.y - originOffset.y;
                pXYZ->z = vector.z;
                pXYZ++;

                ParticleSystemUpdateExtents(pSystem, pXYZ - 4);
                ParticleSystemUpdateExtents(pSystem, pXYZ - 3);
                ParticleSystemUpdateExtents(pSystem, pXYZ - 2);
                ParticleSystemUpdateExtents(pSystem, pXYZ - 1);

                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;
                *pRGBA++ = pParticle->colour;
            } else {
                stride = 1;

                pXYZ->x = vector.x;
                pXYZ->y = vector.y;
                pXYZ->z = vector.z;
                pXYZ++;

                ParticleSystemUpdateExtents(pSystem, pXYZ - 1);

                *pRGBA = pParticle->colour;
                pRGBA++;
            }

            done++;
        }
    }

    if (ParticleSystemTestExtents(pSystem)) {
        XVertexPointer((f32 *) pSystem->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pSystem->pRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pSystem->pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pSystem->pEdges, sizeof(s8));

        // BUG: render is an array, so this is always true. render[cameraNum] is meant
        if (pSystem->render) {
            XDrawArrays(X_POINTS, 0, pSystem->numberAlive * stride);
        }

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);
    }

    XDepthMask(true);
    XDisable(X_BLEND);
}

/*
================
ParticleSystemRenderLine

Draws particles as lines along the way that they have come
================
*/
static void ParticleSystemRenderLine(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    s32 i;
    s32 done;
    sVec3 vector;
    sVec3 vector2;
    sVec3 *pXYZ;
    u32 *pRGBA;
    sParticle *pParticle;
    sVec2 originOffset;
    s32 stride;
    u32 newColour;
    u32 newColourTemp;

    pXYZ = pSystem->pXYZs;
    pRGBA = pSystem->pRGBAs;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    XDisable(X_LIGHTING);

    XDepthMask(false);
    XBlendFunc(0, pDesc->blendFunc);
    XEnable(X_BLEND);

    XSetTexture(0, NULL);
    XDisable(X_TEXTURE_PASS_0);

    for (i = 0, done = 0; i < pSystem->maxParticles && done < pSystem->numberAlive; i++) {
        pParticle = &pSystem->pParticles[i];

        if (pParticle->alive) {
            originOffset.x = 0.0f;
            originOffset.y = 0.0f;

            if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED) {
                Vec3_Add(&vector, &pParticle->position, pSystem->emitterData.pPos);

                Vec3_Sub(&pParticle->normal, &pParticle->position, &pParticle->oldPosition);
                Vec3_Normalise(&pParticle->normal);
                Vec3_ScaleCopy(&vector2, &pParticle->normal, pParticle->size);
                Vec3_Sub(&vector2, &vector, &vector2);

                Vec3_MulMat43(&vector, &vector, pViewMat);
                Vec3_MulMat43(&vector2, &vector2, pViewMat);
            } else {
                if (pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW) {
                    f32 scaleFac = ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pFollowEmitterRamp, PARTICLE_RAMP_FOLLOW_EMITTER);
                    sVec3 diffPos;

                    Vec3_ScaleCopy(&diffPos, &pSystem->emitterDiff, scaleFac);

                    Vec3_Add(&pParticle->basePos, &pParticle->basePos, &diffPos);

                    Vec3_Add(&vector, &pParticle->position, &pParticle->basePos);

                    Vec3_Sub(&pParticle->normal, &pParticle->position, &pParticle->oldPosition);
                    Vec3_Normalise(&pParticle->normal);
                    Vec3_ScaleCopy(&vector2, &pParticle->normal, pParticle->size);
                    Vec3_Sub(&vector2, &vector, &vector2);

                    Vec3_MulMat43(&vector, &vector, pViewMat);
                    Vec3_MulMat43(&vector2, &vector2, pViewMat);
                } else {
                    if (pDesc->emitterType == PARTICLE_SYSTEM_EMITTER_CAMERA) {
                        Vec3_MulMat(&vector, &pParticle->position, pPSysClass->pCameraMat);
                        Vec3_Add(&vector, &vector, pPSysClass->pCameraPos);

                        Vec3_MulMat43(&vector, &vector, pViewMat);

                        Vec3_Copy(&vector2, &vector);
                        vector2.y += pParticle->size;
                    } else {
                        if (pDesc->emitterType == PARTICLE_SYSTEM_EMITTER_CAMERA_WORLD) {
                            Vec3_Add(&vector, &pParticle->position, pPSysClass->pCameraPos);
                            vector.x += originOffset.x;
                            vector.y += originOffset.y;

                            Vec3_MulMat43(&vector, &vector, pViewMat);

                            Vec3_Add(&vector2, &pParticle->position, pPSysClass->pCameraPos);
                            vector2.y += pParticle->size;
                            vector2.x -= originOffset.x;
                            vector2.y -= originOffset.y;
                            Vec3_MulMat43(&vector2, &vector2, pViewMat);
                        } else {
                            Vec3_Sub(&pParticle->normal, &pParticle->position, &pParticle->oldPosition);
                            Vec3_Normalise(&pParticle->normal);
                            Vec3_ScaleCopy(&vector2, &pParticle->normal, pParticle->size);
                            Vec3_Add(&vector2, &pParticle->position, &vector2);

                            Vec3_MulMat43(&vector, &pParticle->position, pViewMat);
                            Vec3_MulMat43(&vector2, &vector2, pViewMat);
                        }
                    }
                }
            }
            stride = 2;

            pXYZ->x = vector.x;
            pXYZ->y = vector.y;
            pXYZ->z = vector.z;
            pXYZ++;

            pXYZ->x = vector2.x;
            pXYZ->y = vector2.y;
            pXYZ->z = vector2.z;
            pXYZ++;

            ParticleSystemUpdateExtents(pSystem, pXYZ - 2);
            ParticleSystemUpdateExtents(pSystem, pXYZ - 1);

            if (pDesc->localColours >= 0.0f) {
                *pRGBA = pParticle->colour;
                pRGBA++;

                newColourTemp = (u32) pDesc->localColours;

                newColour = newColourTemp * (pParticle->colour & 0xFF) / 255
                        + ((newColourTemp * ((pParticle->colour & 0xFF00) >> 8) / 255) << 8)
                        + ((newColourTemp * ((pParticle->colour & 0xFF0000) >> 16) / 255) << 16)
                        + ((newColourTemp * ((pParticle->colour & ~0xFFFFFF) >> 24) / 255) << 24);

                *pRGBA = newColour;
                pRGBA++;
            } else {
                newColourTemp = (u32) fabsf(pDesc->localColours);

                newColour = newColourTemp * (pParticle->colour & 0xFF) / 255
                        + ((newColourTemp * ((pParticle->colour & 0xFF00) >> 8) / 255) << 8)
                        + ((newColourTemp * ((pParticle->colour & 0xFF0000) >> 16) / 255) << 16)
                        + ((newColourTemp * ((pParticle->colour & ~0xFFFFFF) >> 24) / 255) << 24);

                *pRGBA = newColour;
                pRGBA++;

                *pRGBA = pParticle->colour;
                pRGBA++;
            }

            done++;
        }
    }

    if (ParticleSystemTestExtents(pSystem)) {
        XVertexPointer((f32 *) pSystem->pXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pSystem->pRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pSystem->pUVs, sizeof(sVec2));
        XEdgeFlagPointer(pSystem->pEdges, sizeof(s8));

        // BUG: render is an array, so this is always true. render[cameraNum] is meant
        if (pSystem->render) {
            XDrawArrays(X_LINES, 0, pSystem->numberAlive * stride);
        }

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);
    }

    XDepthMask(true);
    XDisable(X_BLEND);
}

/*
================
ParticleSystemRenderXMD

Draws particles as models
================
*/
static void ParticleSystemRenderXMD(sParticleSystem *pSystem, sMat43 *pViewMat)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystemDesc *pDesc;
    s32 i;
    s32 done;
    sParticle *pParticle;
    sVec3 particlePos;
    sMat33 rotMat;
    sVec3 rotNorm;
    s32 ct;
    s32 iterations;
    s32 disconEnd;
    s32 disconStart;

    iterations = 1;
    disconEnd = -1;
    disconStart = 0;

    if (pSystem->numberAlive <= 0) {
        return;
    }
    pDesc = pSystem->pDesc;

    Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    Vec3_MulMat43(&pSystem->maxExtent[pPSysClass->cameraNum], &pSystem->emitterPos, pViewMat);
    if (pSystem->maxExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->maxExtent[pPSysClass->cameraNum].x /= pSystem->maxExtent[pPSysClass->cameraNum].z;
        pSystem->maxExtent[pPSysClass->cameraNum].y /= pSystem->maxExtent[pPSysClass->cameraNum].z;
    }
    if (pSystem->minExtent[pPSysClass->cameraNum].z != 0.0f) {
        pSystem->minExtent[pPSysClass->cameraNum].x /= pSystem->minExtent[pPSysClass->cameraNum].z;
        pSystem->minExtent[pPSysClass->cameraNum].y /= pSystem->minExtent[pPSysClass->cameraNum].z;
    }

    XEnable(X_BLEND);
    XEnable(X_CLIPPING);

    // BUG: Yz and Zz are put in Xz too
    rotMat.Xx = pViewMat->Xx;
    rotMat.Xy = pViewMat->Xy;
    rotMat.Xz = pViewMat->Xz;
    rotMat.Yx = pViewMat->Yx;
    rotMat.Yy = pViewMat->Yy;
    rotMat.Xz = pViewMat->Yz;
    rotMat.Zx = pViewMat->Zx;
    rotMat.Zy = pViewMat->Zy;
    rotMat.Xz = pViewMat->Zz;

    if (pDesc->miscFlags & 2) {
        sParticle *pTest = NULL;

        done = 0;
        for (i = 0; i < pSystem->maxParticles && disconEnd == -1; i++) {
            pParticle = &pSystem->pParticles[i];
            if (pParticle->alive) {
                if (!pTest) {
                    pTest = &pSystem->pParticles[i];
                } else {
                    if (pParticle->lifePoint > pTest->lifePoint) {
                        disconStart = i;
                        disconEnd = pSystem->maxParticles;
                    }
                    pTest = pParticle;
                }
            }
        }

        if (disconEnd == -1) {
            disconStart = 0;
            disconEnd = pSystem->maxParticles;
        }
        iterations = 2;
    } else {
        done = 0;
        disconStart = 0;
        disconEnd = pSystem->maxParticles;
        iterations = 1;
    }

    for (ct = 0; ct < iterations; ct++) {
        for (i = disconStart; i < disconEnd && done < pSystem->numberAlive; i++) {
            pParticle = &pSystem->pParticles[i];

            if (pParticle->alive) {
                if (pParticle->lifePoint > pSystem->lifePointRender) {
                    continue;
                }

                Vec3_MulMat43(&pSystem->minExtent[pPSysClass->cameraNum], &pParticle->position, pViewMat);

                if (pSystem->moveWithEmitter == PARTICLE_MOVE_ATTACHED) {
                    Vec3_Add(&particlePos, &pParticle->position, pSystem->emitterData.pPos);
                } else {
                    if (pSystem->moveWithEmitter == PARTICLE_MOVE_FOLLOW) {
                        f32 scaleFac =
                                ParticleSystemGetRampValue(pParticle->lifePoint, pDesc->pFollowEmitterRamp, PARTICLE_RAMP_FOLLOW_EMITTER);
                        sVec3 diffPos;

                        Vec3_ScaleCopy(&diffPos, &pSystem->emitterDiff, scaleFac);

                        Vec3_Add(&pParticle->basePos, &pParticle->basePos, &diffPos);

                        Vec3_Add(&particlePos, &pParticle->position, &pParticle->basePos);
                    } else {
                        if (pDesc->emitterType != PARTICLE_SYSTEM_EMITTER_CAMERA) {
                            if (pDesc->emitterType != PARTICLE_SYSTEM_EMITTER_CAMERA_WORLD) {
                                Vec3_Copy(&particlePos, &pParticle->position);
                            }
                        }
                    }
                }
                Vec3_MulMat43(&rotNorm, &particlePos, pViewMat);
                if (rotNorm.z < 0.0f) {
                    continue;
                }

                if (pDesc->angle == PARTICLE_SYSTEM_ANGLE_MOTION) {
                    Vec3_NormCopy(&pParticle->normal, &pParticle->velocity);
                    ParticleSystemBuildMat(&pParticle->mat, &pParticle->normal);
                } else {
                    ParticleSystemBuildMat(&pParticle->mat, &pSystem->normal);
                    rotNorm.x = pParticle->angle << 6;
                    rotNorm.y = pParticle->animFrameNum << 6;
                    rotNorm.z = pParticle->animFrameNumPrev << 6;

                    Mat33_SetRotXYZ(&rotMat, rotNorm.x, rotNorm.y, rotNorm.z);

                    Mat33_Mul(&pParticle->mat, &rotMat, &pParticle->mat);
                }

                XMatrixMode(X_MODEL);
                XPushMatrix();
                XTranslate(particlePos.x, particlePos.y, particlePos.z);

                XScale(pParticle->size * pParticle->scaleWidth, pParticle->size * pParticle->scaleHeight,
                        pParticle->size);

                XMultMatrix33(&pParticle->mat);
                XRenderObject(pParticle->pXMD);
                XPopMatrix();

                done++;
            }
        }

        disconEnd = disconStart;
        disconStart = 0;
    }

    XDisable(X_BLEND);
    XDisable(X_CLIPPING);
}

/*
================
ParticleGetMaxRampVal

The largest value of a ramp
================
*/
f32 ParticleGetMaxRampVal(sParticleSystemRamp *pRamp, s32 type)
{
    s32 ct;
    f32 maxRamp = 0.0f;

    if (!pRamp) {
        f32 value = 0.0f;

        switch (type) {
        case PARTICLE_RAMP_INITIAL_SPEED:
        case PARTICLE_RAMP_SIZE:
        case PARTICLE_RAMP_ENERGY:
        case PARTICLE_RAMP_VELOCITY:
            value = 1.0f;
            break;
        case PARTICLE_RAMP_ROTATION:
        case PARTICLE_RAMP_FORCE2:
        case PARTICLE_RAMP_LOCAL_FORCE:
        case PARTICLE_RAMP_FOLLOW_EMITTER:
            value = 0.0f;
            break;
        }
        return value;
    }

    for (ct = 0; ct < pRamp->entries; ct++) {
        if (pRamp->pEntries[ct].value > maxRamp) {
            maxRamp = pRamp->pEntries[ct].value;
        }
    }

    return maxRamp;
}

/*
================
ParticleGetMinRampVal

The smallest value of a ramp
================
*/
f32 ParticleGetMinRampVal(sParticleSystemRamp *pRamp, s32 type)
{
    s32 ct;
    f32 minRamp = 0.0f;

    if (!pRamp) {
        return 1.0f;
    }

    for (ct = 0; ct < pRamp->entries; ct++) {
        if (ct == 0) {
            minRamp = pRamp->pEntries[ct].value;
        } else {
            if (pRamp->pEntries[ct].value < minRamp) {
                minRamp = pRamp->pEntries[ct].value;
            }
        }
    }

    return minRamp;
}

/*
================
ParticleSystemInstanceInit

Creates the systems of a level
================
*/
void ParticleSystemInstanceInit(sParticleSystemInstanceHeader *pInstanceDesc)
{
    s32 ct;

    if (pInstanceDesc) {
        sParticleSystemInstance *pInstance = pInstanceDesc->pSystemInstances[0];

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            pInstance->pSystem =
                    ParticleSystemAdd(pInstance->pDesc, &pInstance->pos, pInstance->maxParticles, &pInstance->normal,
                            0.0f, NULL, &pInstance->pSystem, 0);

            pInstance++;
        }
    }
}

/*
================
ParticleSystemInstanceTerm

Ends the systems of a level
================
*/
void ParticleSystemInstanceTerm(sParticleSystemInstanceHeader *pInstanceDesc)
{
    s32 ct;

    if (pInstanceDesc) {
        sParticleSystemInstance *pInstance = pInstanceDesc->pSystemInstances[0];

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            if (pInstance->pSystem) {
                ParticleSystemStop(pInstance->pSystem, 0, 0);
            }
            pInstance++;
        }
    }
}

/*
================
ParticleSystemGet

Finds a system by its id. NULL if there is none
================
*/
sParticleSystem *ParticleSystemGet(s32 uniqueId)
{
    s32 ct;
    sParticleSystem *pSystem = gPSysClass.pFirst;

    for (ct = 0; ct < gPSysClass.numActiveSystems; ct++) {
        if (pSystem->uniqueId == uniqueId) {
            break;
        }
        pSystem = pSystem->pNext;
    }

    return pSystem;
}

/*
================
ParticleSystemWiggleMat

Makes a matrix whose z axis is pDirection
================
*/
void ParticleSystemWiggleMat(sMat33 *pTempMat, sVec3 *pDirection)
{
    sVec3 dir;
    sVec3 up = { 0.0f, 1.0f, 0.0f };
    sVec3 right;

    Vec3_NormCopy(&dir, pDirection);

    if (fabsf(Vec3_Dot(&up, &dir)) > 0.999f) {
        up.y = 0.0f;
        up.z = 1.0f;
    }

    Vec3_Cross(&right, &dir, &up);

    Vec3_Cross(&up, &right, &dir);

    pTempMat->Xx = right.x;
    pTempMat->Xy = right.y;
    pTempMat->Xz = right.z;

    pTempMat->Yx = up.x;
    pTempMat->Yy = up.y;
    pTempMat->Yz = up.z;

    pTempMat->Zx = dir.x;
    pTempMat->Zy = dir.y;
    pTempMat->Zz = dir.z;
}

/*
================
ParticleSystemWiggleCalc

Lets a direction wander around where it was at first: with a size below 0 in a circle, otherwise from one random place to
the next. Returns whether it does
================
*/
s32 ParticleSystemWiggleCalc(sParticleWiggle *pWiggle, f32 rate, f32 size, sVec3 *pDir, sParticleSystem *pSystem,
        f32 timeDelta)
{
    if (size != 0.0f && rate != 0.0f) {
        {
            sMat33 tempMat2;
            f32 lr;
            f32 ud;
            sVec3 confirm = { 0.0f, 0.0f, 1.0f };

            if (size < 0.0f) {
                sVec3 normm;
                sMat33 matt;

                lr = gPSysClass.rotateTable[(int) pWiggle->wiggleAngle].x;
                ud = gPSysClass.rotateTable[(int) pWiggle->wiggleAngle].y;

                pWiggle->wiggleAngle += rate;
                if (pWiggle->wiggleAngle > 1023.0f) {
                    pWiggle->wiggleAngle -= 1024.0f;
                }

                normm.x = lr;
                normm.y = ud;
                normm.z = 0.0f;
                ParticleSystemBuildMat(&matt, &normm);

                Mat33_Mul(&tempMat2, &matt, (sMat33 *) pWiggle);
            } else {
                if (pWiggle->wiggleTime > rate) {
                    pWiggle->wiggleTime = 0.0f;
                    pWiggle->wiggleSizeOld = pWiggle->wiggleSize;
                    pWiggle->wiggleSize = ParticleSystemRandom(0.0f, size);

                    pWiggle->wiggleAngleOld = pWiggle->wiggleAngle;
                    pWiggle->wiggleAngle = ParticleSystemRandom(0.0f, 1023.0f);
                } else if (pWiggle->wiggleTime < 0.0f) {
                    pWiggle->wiggleTime = 0.0f;
                }
                {
                    s32 sizeDif;
                    s32 angleDif;
                    s32 angle;

                    sizeDif = (int) (pWiggle->wiggleSizeOld - pWiggle->wiggleSize);
                    angleDif = (int) (pWiggle->wiggleAngleOld - pWiggle->wiggleAngle);

                    angle = (int) (pWiggle->wiggleAngleOld - angleDif * pWiggle->wiggleTime / rate);

                    lr = gPSysClass.rotateTable[angle].x
                            * (pWiggle->wiggleSizeOld - sizeDif * pWiggle->wiggleTime / rate);
                    ud = gPSysClass.rotateTable[angle].y
                            * (pWiggle->wiggleSizeOld - sizeDif * pWiggle->wiggleTime / rate);

                    Mat33_SetRotXYZ(&tempMat2, lr, ud, 0);
                    Mat33_Mul(&tempMat2, (sMat33 *) pWiggle, &tempMat2);
                }
            }

            if (pSystem) {
                Vec3_Copy(&pSystem->normalOld, pDir);
            }

            Vec3_MulMat(pDir, &confirm, &tempMat2);

            Vec3_Scale(pDir, pWiggle->len);
            pWiggle->wiggleTime += timeDelta;
        }
        return 1;
    }

    return 0;
}

/*
================
ParticleSystemWiggleInit

Prepares a direction for that
================
*/
void ParticleSystemWiggleInit(sParticleWiggle *pWiggle, sVec3 *pVec, f32 size, s32 type)
{
    pWiggle->wiggleAngle = 0.0f;
    pWiggle->wiggleAngleOld = 0.0f;
    pWiggle->wiggleTime = 0.0f;
    pWiggle->wiggleSizeOld = 0.0f;

    pWiggle->type = type;
    pWiggle->len = Vec3_Len(pVec);

    ParticleSystemWiggleMat((sMat33 *) pWiggle, pVec);

    pWiggle->wiggleSize = ParticleSystemRandom(0.0f, size);

    pWiggle->wiggleAngle = ParticleSystemRandom(0.0f, 1023.0f);
}

/*
================
ParticleSystemAdjustRate

Makes a system run ten times as fast
================
*/
void ParticleSystemAdjustRate(sParticleSystem *pSystem)
{
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sVec3 diff;

    Vec3_MulMat(&norm, &norm, gPSysClass.pCameraMat);

    Vec3_Sub(&diff, &pSystem->emitterPos, gPSysClass.pCameraPos);
    Vec3_Normalise(&diff);

    Vec3_Dot(&norm, &diff);    // the result isn't used

    pSystem->optimiseStep = 10.0f;
}

/*
================
ParticleSystemTestExtents

Whether the camera sees the system: 0 not at all, 1 if it is across an edge and 2 if it is wholly inside
================
*/
s32 ParticleSystemTestExtents(sParticleSystem *pSystem)
{
    sParticleSystemClass *pClass = &gPSysClass;

    if (pSystem->pDesc->miscFlags & 0x1000) {
        return 1;
    }

    pSystem->render[pClass->cameraNum] = 0;

    if (pSystem->selectionTest) {
        if (!(pSystem->selection & pClass->selection[pClass->cameraNum])) {
            if (!(pSystem->cullFlags & 1)) {
                return 0;
            }
        }
    }

    // wholly outside
    if (pSystem->maxExtent[pClass->cameraNum].z < 0.0f) {
        pClass->numSystemsRejected++;
        return 0;
    }

    if (pSystem->maxExtent[pClass->cameraNum].x < pClass->extentsMin[pClass->cameraNum].x) {
        pClass->numSystemsRejected++;
        return 0;
    }

    if (pSystem->minExtent[pClass->cameraNum].x > pClass->extentsMax[pClass->cameraNum].x) {
        pClass->numSystemsRejected++;
        return 0;
    }

    if (pSystem->minExtent[pClass->cameraNum].y > pClass->extentsMax[pClass->cameraNum].y) {
        pClass->numSystemsRejected++;
        return 0;
    }

    if (pSystem->maxExtent[pClass->cameraNum].y < pClass->extentsMin[pClass->cameraNum].y) {
        pClass->numSystemsRejected++;
        return 0;
    }

    if (pSystem->zClip != 0.0f) {
        if (pSystem->minExtent[pClass->cameraNum].z > pSystem->zClip) {
            pClass->numSystemsRejected++;
            return 0;
        }
    }

    pSystem->render[pClass->cameraNum] = 1;

    // across an edge
    if (pSystem->maxExtent[pClass->cameraNum].x > pClass->extentsMin[pClass->cameraNum].x
            && pSystem->minExtent[pClass->cameraNum].x < pClass->extentsMin[pClass->cameraNum].x) {
        pClass->numSystemsRendered++;
        return 1;
    }

    if (pSystem->minExtent[pClass->cameraNum].x < pClass->extentsMax[pClass->cameraNum].x
            && pSystem->maxExtent[pClass->cameraNum].x > pClass->extentsMax[pClass->cameraNum].x) {
        pClass->numSystemsRendered++;
        return 1;
    }

    if (pSystem->maxExtent[pClass->cameraNum].y < pClass->extentsMax[pClass->cameraNum].y
            && pSystem->minExtent[pClass->cameraNum].y < pClass->extentsMin[pClass->cameraNum].y) {
        pClass->numSystemsRendered++;
        return 1;
    }

    if (pSystem->minExtent[pClass->cameraNum].y > pClass->extentsMin[pClass->cameraNum].y
            && pSystem->maxExtent[pClass->cameraNum].y > pClass->extentsMax[pClass->cameraNum].y) {
        pClass->numSystemsRendered++;
        return 1;
    }

    if (pSystem->maxExtent[pClass->cameraNum].z > 0.0f && pSystem->minExtent[pClass->cameraNum].z < 0.0f) {
        pClass->numSystemsRendered++;
        return 1;
    }

    // wholly inside
    pSystem->render[pClass->cameraNum] = 1;
    pClass->numSystemsRendered++;
    return 2;
}

/*
================
ParticleSystemBuildMat

Makes a matrix whose z axis is pNorm
================
*/
void ParticleSystemBuildMat(sMat33 *pMat, sVec3 *pNorm)
{
    sVec3 world;
    sVec3 basisX;
    sVec3 basisY;

    Vec3_Set(&world, 1.0f, 0.0f, 0.0f);

    if (fabsf(Vec3_Dot(&world, pNorm)) > 0.999f) {
        Vec3_Set(&world, 0.0f, 1.0f, 0.0f);
        Vec3_Cross(&basisX, pNorm, &world);
        Vec3_Cross(&basisY, pNorm, &basisX);
    } else {
        Vec3_Cross(&basisY, pNorm, &world);
        Vec3_Cross(&basisX, pNorm, &basisY);
    }

    Mat33_SetWithBasisVectors(pMat, &basisX, &basisY, pNorm);
}

/*
================
ParticleNormalArrow

Draws the direction of a particle as an &arrow[0], in the editor for particles
================
*/
void ParticleNormalArrow(sMat33 *pMat, sParticle *pParticle)
{
    sVec3 arrow[3];
    s32 r;
    s32 b;

    if (!gPeditVars.pCurEdited) {
        return;
    }

    arrow[0].x = 0.0f;
    arrow[0].y = 0.0f;
    arrow[0].z = 3.2f;

    arrow[1].x = -0.8f;
    arrow[1].y = 0.0f;
    arrow[1].z = 2.4f;

    arrow[2].x = 0.8f;
    arrow[2].y = 0.0f;
    arrow[2].z = 2.4f;

    r = 64;
    b = 255;

    Vec3_MulMat(&arrow[0], &arrow[0], pMat);
    Vec3_MulMat(&arrow[1], &arrow[1], pMat);
    Vec3_MulMat(&arrow[2], &arrow[2], pMat);

    Vec3_Add(&arrow[0], &arrow[0], &pParticle->position);
    Vec3_Add(&arrow[1], &arrow[1], &pParticle->position);
    Vec3_Add(&arrow[2], &arrow[2], &pParticle->position);

    XBegin(X_LINES);
    XColor(r, 64, b, 255);
    XVertex(pParticle->position.x, pParticle->position.y, pParticle->position.z);
    XVertex(arrow[0].x, arrow[0].y, arrow[0].z);

    XVertex(arrow[0].x, arrow[0].y, arrow[0].z);
    XVertex(arrow[1].x, arrow[1].y, arrow[1].z);

    XVertex(arrow[0].x, arrow[0].y, arrow[0].z);
    XVertex(arrow[2].x, arrow[2].y, arrow[2].z);
    XEnd();
}

/*
================
ParticleSystemSort

Sorts the systems by their distance from the camera
================
*/
void ParticleSystemSort(void)
{
    sParticleSystemClass *pPSysClass = &gPSysClass;
    sParticleSystem *pSystem;
    sParticleSystem *pSystemTemp;
    sParticleSystem *pNewList;
    sParticleSystem *pNewListTemp;
    sVec3 delta;
    sParticleSystem *pNewListHead;

    pNewListHead = NULL;

    pSystem = pPSysClass->pFirst;

    if (!pSystem) {
        return;
    }

    while (pSystem) {
        Vec3_Sub(&delta, pPSysClass->pCameraPos, &pSystem->emitterPos);
        pSystem->camDist = Vec3_Len(&delta);
        pSystem = pSystem->pNext;
    }

    pSystem = pPSysClass->pFirst;
    pSystemTemp = pPSysClass->pFirst;
    pNewList = pSystem;
    pNewListTemp = pSystem->pNext;
    pNewListHead = pSystem;
    while (pSystem) {
        while (pNewListTemp) {
            if (pSystem->camDist < pNewListTemp->camDist) {
                pSystemTemp = pSystem;

                if (pSystemTemp->pPrev) {
                    pSystemTemp->pPrev->pNext = pSystemTemp->pNext;
                }
                if (pSystemTemp->pNext) {
                    pSystemTemp->pNext->pPrev = pSystemTemp->pPrev;
                }

                pNewList->pNext = pSystemTemp;
                pSystemTemp->pPrev = pNewList;
                pSystemTemp->pNext = NULL;
                pNewListHead = NULL;
                break;
            }
            pNewListTemp = pNewListTemp->pNext;
        }

        if (pNewListHead) {
            sParticleSystem *pOldHead = pNewList;

            pNewList = pNewListHead;
            pNewListHead->pPrev = NULL;
            pNewListHead->pNext = pOldHead;
            pOldHead->pPrev = pNewListHead;
        }

        pSystem = pSystem->pNext;
        pNewListTemp = pNewList;
        pNewListHead = pNewList;
    }
    pPSysClass->pFirst = pNewListHead;
}

/*
================
ParticleSystemUpdateExtents

Makes the extents of a system large enough for a point
================
*/
static inline void ParticleSystemUpdateExtents(sParticleSystem *pSystem, sVec3 *pVector)
{
    sParticleSystemClass *pClass = &gPSysClass;
    sVec3 testExtent;

    Vec3_Copy(&testExtent, pVector);
    if (pVector->z != 0.0f) {
        testExtent.x = pVector->x / fabsf(pVector->z);
        testExtent.y = pVector->y / fabsf(pVector->z);
    }

    if (testExtent.x > pSystem->maxExtent[pClass->cameraNum].x) {
        pSystem->maxExtent[pClass->cameraNum].x = testExtent.x;
    }
    if (testExtent.y > pSystem->maxExtent[pClass->cameraNum].y) {
        pSystem->maxExtent[pClass->cameraNum].y = testExtent.y;
    }
    if (testExtent.z > pSystem->maxExtent[pClass->cameraNum].z) {
        pSystem->maxExtent[pClass->cameraNum].z = testExtent.z;
    }
    if (testExtent.x < pSystem->minExtent[pClass->cameraNum].x) {
        pSystem->minExtent[pClass->cameraNum].x = testExtent.x;
    }
    if (testExtent.y < pSystem->minExtent[pClass->cameraNum].y) {
        pSystem->minExtent[pClass->cameraNum].y = testExtent.y;
    }
    if (testExtent.z < pSystem->minExtent[pClass->cameraNum].z) {
        pSystem->minExtent[pClass->cameraNum].z = testExtent.z;
    }
}
