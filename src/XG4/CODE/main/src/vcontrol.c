// vcontrol.c -- objects of a level that a function controls, such as meteors

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "xg4camera.h"
#include "utility.h"

sVControlClass gVControlVar;

/*
================
VControlAdd

Starts what a level's description says. Its type sets the functions
================
*/
sVControl *VControlAdd(sVControlRes *pRes, u32 time)
{
    sVControl *pVControl = NULL;

    MemBlockAllocLo((memHandle *) &pVControl, sizeof(sVControl));

    VControlListInsert(pVControl);

    pVControl->pRes = pRes;
    pVControl->type = pRes->type;

    VControlAllocateFunctions(pVControl);

    pVControl->pSetupFn(pVControl, time);

    return pVControl;
}

/*
================
VControlRemove

Ends it
================
*/
void VControlRemove(sVControl *pVControl, u32 time)
{
    if (!pVControl) {
        return;
    }

    pVControl->pTerminateFn(pVControl, time);

    VControlListRemove(pVControl);
}

/*
================
VControlListInsert

Puts it at the end of the list
================
*/
void VControlListInsert(sVControl *pVControl)
{
    sVControlClass *pVControlVars = &gVControlVar;

    if (!pVControlVars->pVControlListStart) {
        pVControlVars->pVControlListStart = pVControl;
        pVControlVars->pVControlListEnd = pVControl;
        pVControl->pNext = NULL;
        pVControl->pPrev = NULL;
    } else {
        pVControlVars->pVControlListEnd->pNext = pVControl;

        pVControl->pPrev = pVControlVars->pVControlListEnd;

        pVControlVars->pVControlListEnd = pVControl;
        pVControl->pNext = NULL;
    }

    pVControlVars->count++;
}

/*
================
VControlListRemove

Takes it out of the list, and frees it
================
*/
void VControlListRemove(sVControl *pVControl)
{
    sVControlClass *pVControlVars = &gVControlVar;

    if (!pVControlVars->pVControlListStart->pNext && !pVControlVars->pVControlListStart->pPrev) {
        pVControlVars->pVControlListStart = NULL;
        pVControlVars->pVControlListEnd = NULL;
    } else {
        if (pVControl->pNext) {
            if (pVControl->pPrev) {
                pVControl->pPrev->pNext = pVControl->pNext;
                pVControl->pNext->pPrev = pVControl->pPrev;
            } else {
                pVControl->pNext->pPrev = NULL;
                pVControlVars->pVControlListStart = pVControl->pNext;
            }
        } else {
            pVControl->pPrev->pNext = NULL;
            pVControlVars->pVControlListEnd = pVControl->pPrev;
        }
    }

    MemBlockFree((memHandle *) &pVControl->pRuntime);
    MemBlockFree((memHandle *) &pVControl);

    pVControlVars->count--;
}

/*
================
VControlAllocateFunctions

Sets the functions for the type. There is only one: meteors
================
*/
void VControlAllocateFunctions(sVControl *pVControl)
{
    switch (pVControl->type) {
    case 0:
        pVControl->pSetupFn = VControlSetupMeteors;
        pVControl->pControlFn = VControlMeteors;
        pVControl->pTerminateFn = VControlTerminateMeteors;
        break;
    default:
        break;
    }
}

/*
================
VControlInstancesInit

Starts all that a level has
================
*/
void VControlInstancesInit(sVControlInstanceHeader *pInstanceDesc, u32 time)
{
    s32 ct;

    gVControlVar.time = 0;
    gVControlVar.pVControlListStart = NULL;
    gVControlVar.pVControlListEnd = NULL;

    if (pInstanceDesc) {
        sVControlRes *pRes = pInstanceDesc->ppVControlInstances[0];

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            pRes->runtimeHandle = (s32) VControlAdd(pRes, time);
            pRes = pInstanceDesc->ppVControlInstances[ct + 1];
        }
    }
}

/*
================
VControlInstancesTerm

Ends all that a level has
================
*/
void VControlInstancesTerm(sVControlInstanceHeader *pInstanceDesc)
{
    s32 ct;

    if (pInstanceDesc) {
        sVControlRes *pRes = pInstanceDesc->ppVControlInstances[0];

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            VControlRemove((sVControl *) pRes->runtimeHandle, 0);
            pRes = pInstanceDesc->ppVControlInstances[ct + 1];
        }
    }
}

/*
================
VControlUpdate

Lets each of them move
================
*/
void VControlUpdate(u32 time)
{
    sVControlClass *pVControlVars = &gVControlVar;
    sVControl *pVControl;

    pVControl = pVControlVars->pVControlListStart;

    while (pVControl) {
        pVControl->pControlFn(pVControl, time);
        pVControl = pVControl->pNext;
    }
}

/*
================
VControlSetupMeteors

Prepares the meteors. They come six seconds apart
================
*/
void VControlSetupMeteors(sVControl *pVControl, u32 time)
{
    sVControlMeteorRes *pMeteorRes = pVControl->pRes->pMiscInfo;
    sVControlMeteor *pMeteor;
    sVControlMeteorResSub *pMeteorResSub;
    s32 ct;

    pVControl->pRuntime = NULL;

    MemBlockAllocLo((memHandle *) &pVControl->pRuntime, pMeteorRes->numInstances * sizeof(sVControlMeteor));

    pMeteor = pVControl->pRuntime;
    pMeteorResSub = pMeteorRes->pInstance;

    for (ct = 0; ct < pMeteorRes->numInstances; ct++) {
        pMeteor->type = 0;

        Vec3_Copy(&pMeteor->pos, &pMeteorResSub->start);
        Vec3_Sub(&pMeteor->norm, &pMeteorResSub->end, &pMeteorResSub->start);
        Vec3_Normalise(&pMeteor->norm);

        pMeteor->pVeffect[0] = NULL;
        pMeteor->pVeffect[1] = NULL;
        pMeteor->pVeffect[2] = NULL;
        pMeteor->status = -1;
        pMeteor->spawnDelay = time + ct * 6000;
        pMeteor->spawnStatus = 0;

        pMeteorResSub++;
        pMeteor++;
    }
}

/*
================
VControlResetTimes

Lets the meteors begin anew
================
*/
void VControlResetTimes(sVControlInstanceHeader *pInstanceDesc, sVControl *pVControl, u32 time)
{
    sVControlRes *pRes;
    sVControlMeteorRes *pMeteorRes;
    sVControlMeteor *pMeteor;
    sVControlMeteorResSub *pMeteorResSub;
    s32 ct;

    if (!pInstanceDesc) {
        return;
    }
    if (!pVControl) {
        return;
    }

    pRes = pInstanceDesc->ppVControlInstances[0];
    pMeteorRes = pRes->pMiscInfo;

    pMeteor = pVControl->pRuntime;
    pMeteorResSub = pMeteorRes->pInstance;

    for (ct = 0; ct < pMeteorRes->numInstances; ct++) {
        pMeteor->type = 0;

        Vec3_Copy(&pMeteor->pos, &pMeteorResSub->start);
        Vec3_Sub(&pMeteor->norm, &pMeteorResSub->end, &pMeteorResSub->start);
        Vec3_Normalise(&pMeteor->norm);

        if (pMeteor->pVeffect[0]) {
            VeffectRemove(pMeteor->pVeffect[0]);
        }
        pMeteor->pVeffect[0] = NULL;
        pMeteor->pVeffect[1] = NULL;
        pMeteor->pVeffect[2] = NULL;
        pMeteor->status = -1;
        pMeteor->spawnDelay = time + ct * 6000;
        pMeteor->spawnStatus = 0;

        pMeteorResSub++;
        pMeteor++;
    }
}

/*
================
VControlMeteors

Moves the meteors. status is -1 while one waits, 0 while it falls and 2 when it has come down. Then it explodes, leaves an object behind
and shakes the cameras that see it
================
*/
void VControlMeteors(sVControl *pVControl, u32 time)
{
    sVControlMeteorRes *pMeteorRes = pVControl->pRes->pMiscInfo;
    sVControlMeteor *pMeteor;
    sVControlMeteorResSub *pMeteorResSub;
    s32 ct;
    s32 camCt;
    sVec3 offset = { 0 };

    pMeteor = pVControl->pRuntime;
    pMeteorResSub = pMeteorRes->pInstance;

    for (ct = 0; ct < pMeteorRes->numInstances; ct++) {
        if (pMeteor->status == -1) {
            if (VControlMeteorSpawn(pMeteor, time, pMeteorRes->numInstances)) {
                s32 mCt;

                pMeteor->status = 0;

                pMeteor->pVeffect[0] = VeffectAdd((u32) pVControl->pRes->ppVeffectRes[0], &pMeteor->pos, &offset,
                        &pMeteor->norm, VEFFECT_PARENT_POS, &pMeteor->pVeffect[0], VEFFECT_FLAG_KEEP_POINTER);

                for (mCt = 0; mCt < pMeteor->pVeffect[0]->numParticles; mCt++) {
                    pMeteor->pVeffect[0]->pPsys[mCt]->zClip = 4000;
                    pMeteor->pVeffect[0]->pPsys[mCt]->cullMin = 3000;
                }

                pMeteor->timeStarted = time;

                pMeteor++;
                pMeteorResSub++;
                continue;
            }
        } else if (pMeteor->status == 0) {
            Vec3_ScaleCopy(&offset, &pMeteor->norm, pMeteorResSub->speed);
            Vec3_Add(&pMeteor->pos, &pMeteor->pos, &offset);

            if (pMeteor->timeStarted + pMeteorResSub->lifetime < time) {
                sVeffectRes *pVeffectRes = pVControl->pRes->ppVeffectRes[1];
                sVec3 norm = { 0.0f, 0.0f, 1.0f };

                pMeteor->status = 2;
                VeffectRemove(pMeteor->pVeffect[0]);

                pMeteor->spawnDelay = time + 1000;

                VeffectAdd((u32) pVeffectRes, NULL, &pMeteor->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);

                SoundPlayExplosion(&pMeteor->pos);

                ObjectAdd(pMeteorRes->pObject, &pMeteor->pos, NULL, gGameVar.gameTimeMS);

                for (camCt = 0; camCt < 2; camCt++) {
                    if (XG4CameraActive(camCt) == true) {
                        s32 strength;
                        sVec3 delta;
                        f32 testDist = 160.0f;
                        f32 dist;

                        Vec3_Sub(&delta, &pMeteor->pos, &gXG4CameraVar.XG4Camera[camCt].pos);
                        dist = Vec3_Len(&delta);

                        if (dist < testDist) {
                            Vec3_MulMat(&delta, &delta, &gXG4CameraVar.XG4Camera[camCt].mat);

                            if (delta.z > 0.0f) {
                                strength = (testDist - dist) * 3600.0f / testDist;
                                if (strength > 3600) {
                                    strength = 3600;
                                }

                                XG4CameraShakeSet(&gXG4CameraVar.XG4Camera[camCt].shake, strength, 3, 1200, 40, 0, 0,
                                        time);
                            }
                        }
                    }
                }

                pMeteor->timeStarted = time;
            }
        } else if (pMeteor->status == 2) {
            if (time > pMeteor->spawnDelay) {
                Vec3_Copy(&pMeteor->pos, &pMeteorResSub->start);
                Vec3_Sub(&pMeteor->norm, &pMeteorResSub->end, &pMeteorResSub->start);
                Vec3_Normalise(&pMeteor->norm);

                pMeteor->pVeffect[0] = NULL;
                pMeteor->pVeffect[1] = NULL;
                pMeteor->pVeffect[2] = NULL;
                pMeteor->status = -1;
                pMeteor->spawnDelay = time + 30000;
                pMeteor->spawnStatus = 0;
            }
        }

        pMeteor++;
        pMeteorResSub++;
    }
}

/*
================
VControlTerminateMeteors

Removes the meteors
================
*/
void VControlTerminateMeteors(sVControl *pVControl, u32 time)
{
    sVControlMeteorRes *pMeteorRes = pVControl->pRes->pMiscInfo;
    sVControlMeteor *pMeteor;
    s32 ct;
    s32 ct2;

    pMeteor = pVControl->pRuntime;

    for (ct = 0; ct < pMeteorRes->numInstances; ct++) {
        for (ct2 = 0; ct2 < 3; ct2++) {
            if (pMeteor->pVeffect[ct2]) {
                VeffectRemove(pMeteor->pVeffect[ct2]);
            }
            pMeteor->pVeffect[ct2] = NULL;
        }

        pMeteor->status = -1;
        pMeteor->spawnDelay = 0;
        pMeteor->spawnStatus = 0;

        pMeteor++;
    }
}

/*
================
VControlMeteorSpawn

Whether the time for a meteor has come
================
*/
s32 VControlMeteorSpawn(sVControlMeteor *pMeteor, u32 time, s32 numInstances)
{
    return time > pMeteor->spawnDelay;
}
