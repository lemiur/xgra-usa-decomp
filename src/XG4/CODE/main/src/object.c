// object.c -- things that come loose in a race: the parts of bikes and boards, oil, fire and meteors

#include "common.h"
#include "maths/inc/vecmat.h"
#include "utility/inc/utility.h"
#include "maths/inc/mathtrig.h"
#include "maths/inc/qtn.h"
#include "cycle.h"

sVec3 gOff = { 0.0f };
f32 gRX = 0.0f;
f32 gRY = 0.0f;
f32 gRZ = 0.0f;
sVec3 gVelTest = { 0.0f };
sObjectClass gObjectVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
ObjectInit

Starts without objects
================
*/
void ObjectInit(void)
{
    gObjectVar.numObjects = 0;
}

/*
================
ObjectLevelInit

Does nothing
================
*/
void ObjectLevelInit(void)
{
}

/*
================
ObjectLevelTerm

Removes all objects
================
*/
void ObjectLevelTerm(void)
{
    sObject *pObject = gObjectVar.pObjectListStart;
    sObject *pObjectNext;

    while (pObject) {
        pObjectNext = pObject->pNext;
        ObjectRemove(pObject);
        pObject = pObjectNext;
    }
}

/*
================
ObjectAdd

Adds an object. pParent is the bike, the destroyed object or the moving object that it belongs to, depending on its type
================
*/
sObject *ObjectAdd(sObjectRes *pRes, sVec3 *pPos, void *pParent, u32 time)
{
    sObject *pObject = NULL;
    u32 ct;

    MemBlockAllocLo((memHandle *) &pObject, sizeof(sObject));

    ObjectListInsert(pObject);

    pObject->pRes = pRes;
    if (pRes->spawnDelay) {
        pObject->timeCreated = time + RandomGetRange2(0, pRes->spawnDelay);
    } else {
        pObject->timeCreated = time;
    }
    pObject->pParent = pParent;
    if (pRes->ppXMD) {
        pObject->pXMD = pRes->ppXMD[0];
    } else {
        pObject->pXMD = NULL;
    }

    if (pObject->timeCreated > time) {
        pObject->active = 0;
    } else {
        pObject->active = 1;
    }

    Vec3_Copy(&pObject->pos, pPos);

    for (ct = 0; ct < 5; ct++) {
        pObject->pVeffect[ct] = NULL;
    }

    ObjectBBSet(pObject, pPos);

    pObject->scale = pRes->xmdscale;
    pObject->hitpoints = pRes->hitpoints1;

    switch (pObject->pRes->type) {
    case OBJECT_BIKE_MAIN:
        ObjectBikeMainSetup(pObject, time);
        break;
    case OBJECT_BIKE_SMALL:
        ObjectBikeSmallSetup(pObject, time);
        break;
    case OBJECT_ADVERT_SIDE:
        ObjectAdvertSideSetup(pObject, time);
        break;
    case OBJECT_ADVERT_TOP:
        ObjectAdvertTopSetup(pObject, time);
        break;
    case OBJECT_OILPATCH:
        ObjectOilpatchSetup(pObject, time);
        break;
    case OBJECT_OILCOL:
        ObjectOilColSetup(pObject, time);
        break;
    case OBJECT_OILFIRE:
        ObjectOilFireSetup(pObject, time);
        break;
    case OBJECT_FIRE:
        ObjectFireSetup(pObject, time);
        break;
    case OBJECT_METEOR:
        ObjectMeteorSetup(pObject, time);
        break;
    case OBJECT_COL_KNOCKED_OUT:
    case OBJECT_COL_REMOVED:
    case OBJECT_COL_SHOT_DOWN:
        ObjectColSetup(pObject, time);
        break;
    }

    ObjectSelSet(pObject, 0);

    return pObject;
}

/*
================
ObjectRemove

Removes an object and its effects
================
*/
void ObjectRemove(sObject *pObject)
{
    u32 ct;

    for (ct = 0; ct < 5; ct++) {
        if (pObject->pVeffect[ct]) {
            VeffectRemove(pObject->pVeffect[ct]);
        }
    }

    ObjectListRemove(pObject);

    MemBlockFree((memHandle *) &pObject);
}

/*
================
ObjectListInsert

Puts an object at the end of the list
================
*/
void ObjectListInsert(sObject *pObject)
{
    sObjectClass *pObjectVars = &gObjectVar;

    if (!pObjectVars->pObjectListStart) {
        pObjectVars->pObjectListStart = pObject;
        pObjectVars->pObjectListEnd = pObject;
        pObject->pNext = NULL;
        pObject->pPrev = NULL;
    } else {
        pObjectVars->pObjectListEnd->pNext = pObject;
        pObject->pPrev = pObjectVars->pObjectListEnd;
        pObjectVars->pObjectListEnd = pObject;
        pObject->pNext = NULL;
    }

    pObjectVars->numObjects++;
}

/*
================
ObjectListRemove

Takes an object out of the list
================
*/
void ObjectListRemove(sObject *pObject)
{
    sObjectClass *pObjectVars = &gObjectVar;

    if (!pObjectVars->pObjectListStart->pNext && !pObjectVars->pObjectListStart->pPrev) {
        // the only one
        pObjectVars->pObjectListStart = NULL;
        pObjectVars->pObjectListEnd = NULL;
    } else if (pObject->pNext) {
        if (pObject->pPrev) {
            pObject->pPrev->pNext = pObject->pNext;
            pObject->pNext->pPrev = pObject->pPrev;
        } else {
            // the first one
            pObject->pNext->pPrev = NULL;
            pObjectVars->pObjectListStart = pObject->pNext;
        }
    } else {
        // the last one
        pObject->pPrev->pNext = NULL;
        pObjectVars->pObjectListEnd = pObject->pPrev;
    }

    pObjectVars->numObjects--;
}

/*
================
ObjectUpdate

Moves all objects
================
*/
void ObjectUpdate(u32 time)
{
    sObject *pObject = gObjectVar.pObjectListStart;
    sObject *pStoreObject;
    static u32 lastTime = 0;

    lastTime = time;

    while (pObject) {
        pStoreObject = pObject->pNext;
        switch (pObject->pRes->type) {
        case OBJECT_BIKE_MAIN:
            ObjectBikeMainControl(pObject, time);
            break;
        case OBJECT_BIKE_SMALL:
            ObjectBikeSmallControl(pObject, time);
            break;
        case OBJECT_ADVERT_SIDE:
            ObjectAdvertSideControl(pObject, time);
            break;
        case OBJECT_ADVERT_TOP:
            ObjectAdvertTopControl(pObject, time);
            break;
        case OBJECT_OILPATCH:
            ObjectOilpatchControl(pObject, time);
            break;
        case OBJECT_OILCOL:
            ObjectOilColControl(pObject, time);
            break;
        case OBJECT_COL_KNOCKED_OUT:
        case OBJECT_COL_REMOVED:
        case OBJECT_COL_SHOT_DOWN:
            ObjectColControl(pObject, time);
            break;
        case OBJECT_METEOR:
            ObjectMeteorControl(pObject, time);
            break;
        }
        pObject = pStoreObject;
    }
}

/*
================
ObjectRender

Hands all objects that have a model to the renderer
================
*/
void ObjectRender(void)
{
    sObject *pObject = gObjectVar.pObjectListStart;

    while (pObject) {
        if (pObject->active && pObject->pXMD) {
            WorldRenderInsertSortObject(pObject, ObjectRenderIndividual, &pObject->pos);
        }
        pObject = pObject->pNext;
    }
}

/*
================
ObjectRenderIndividual

Draws an object
================
*/
void ObjectRenderIndividual(sObject *pObject)
{
    XEnable(X_BLEND);
    XEnable(X_CLIPPING);

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XTranslate(pObject->pos.x, pObject->pos.y, pObject->pos.z);
    XScale(pObject->scale, pObject->scale, pObject->scale);

    XMultMatrix33(&pObject->matRender);
    XRenderObject(pObject->pXMD);
    XPopMatrix();

    XDisable(X_BLEND);
    XDisable(X_CLIPPING);
}

/*
================
ObjectBikeMainSetup

Sets up the wreck of a bike, which burns. mode is the time when that began
================
*/
void ObjectBikeMainSetup(sObject *pObject, u32 time)
{
    sCycle *pCycle = pObject->pParent;
    sVec3 offset = { 0.55f, 0.3f, 0.0f };
    sVec3 norm = { 0.0f, 1.0f, 0.0f };
    sMat33 rotMat;

    Mat33_Copy(&pObject->mat, &pCycle->mat);
    Vec3_MulMat(&norm, &norm, &pObject->mat);

    pObject->pVeffect[0] = VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], pObject, &offset, &norm, VEFFECT_PARENT_OBJECT, &pObject->pVeffect[0], 0);

    Mat33_SetRotXYZ(&rotMat, 0, 1800, 49152);
    Mat33_Mul(&pObject->matRender, &rotMat, &pObject->mat);

    offset.y = 0.35f;
    Vec3_MulMat(&offset, &offset, &pObject->mat);
    Vec3_Add(&pObject->pos, &pObject->pos, &offset);
    pObject->mode = time;

    // the box stands beside the bike
    offset.x = 0.55f;
    offset.y = 0.0f;
    offset.z = 0.0f;
    Vec3_MulMat(&offset, &offset, &pObject->mat);
    Vec3_Add(&offset, &offset, &pObject->pos);
    ObjectBBSet(pObject, &offset);
}

/*
================
ObjectBikeMainControl

Lets the fire of a wreck go down in ten seconds, and smoke come up instead
================
*/
void ObjectBikeMainControl(sObject *pObject, u32 time)
{
    u32 timeDelta = time - pObject->mode;

    if (timeDelta < 10000) {
        pObject->pVeffect[0]->pPsys[1]->energyScale = 1.0f - timeDelta / 20000.0f;
        pObject->pVeffect[0]->pPsys[1]->tint = 1.0f - timeDelta / 10000.0f;
        pObject->pVeffect[0]->pPsys[2]->energyScale = 1.0f - timeDelta / 20000.0f;
        pObject->pVeffect[0]->pPsys[2]->tint = 1.0f - timeDelta / 10000.0f;
        pObject->pVeffect[0]->pPsys[0]->tint = 1.0f - timeDelta / 10000.0f;

        if (timeDelta > 5000) {
            if (!pObject->pVeffect[1]) {
                sVec3 offset = { 0.55f, -0.1f, 0.0f };
                sVec3 norm = { 0.0f, 1.0f, 0.0f };
                sVeffectRes *pRes = pObject->pRes->ppVeffectRes[1];

                pObject->pVeffect[1] = VeffectAdd((u32) pRes, pObject, &offset, &norm, VEFFECT_PARENT_OBJECT, &pObject->pVeffect[0], 0);
                pObject->pVeffect[1]->pPsys[0]->tint = 0.0f;
            } else {
                pObject->pVeffect[1]->pPsys[0]->tint = (timeDelta - 5000.0f) / 5000.0f;
            }
        }
    } else if (pObject->pVeffect[0]) {
        VeffectRemove(pObject->pVeffect[0]);
        pObject->pVeffect[0] = NULL;
    }
}

s32 gUseFakeSpeed = 0;
f32 gFakeSpeed = 0.0f;
f32 gBEFwdHorizRot = 0.0f;
f32 gBEFwdVertRot = 0.0f;
f32 gBEFwdSpeedScale = 0.0f;
f32 gBEFwdSpeedBias = 0.0f;

/*
================
ObjectBikeExplodeFwdSetup

Sets up a part of a bike that flies on in the direction of the bike
================
*/
void ObjectBikeExplodeFwdSetup(sObject *pObject, u32 time)
{
    sCycle *pCycle = pObject->pParent;
    f32 bikeSpeed;
    sVec3 bikeVelocity;

    bikeSpeed = pCycle->physics.speed;
    bikeVelocity = *(sVec3 *) &pCycle->mat.Zx;

    // turn the bike's direction a little at random
    {
        sVec3 direction;    // unused in the original as well
        f32 horizRot, vertRot;
        sQtn horiz, vert, result;
        sVec3 axis;

        axis = *(sVec3 *) &pCycle->mat.Xx;
        Vec3_Neg(&axis);
        direction = bikeVelocity;

        horizRot = ((rand() % 100) * 0.01f - 0.5f) * gBEFwdHorizRot * 2.0f;
        vertRot = ((rand() % 100) * 0.01f - 0.5f) * gBEFwdVertRot * 2.0f;

        Qtn_SetRot(&horiz, &axis, horizRot);
        Qtn_SetRot(&vert, (sVec3 *) &pCycle->mat.Yx, vertRot);
        Qtn_Mult(&result, &horiz, &vert);
        Qtn_RotPoint(&pObject->vel, &bikeVelocity, &result);
    }

    {
        f32 speed;
        f32 fact;

        fact = ((rand() % 100) * 0.01f - 0.5f) * gBEFwdSpeedBias * 2.0f;
        speed = bikeSpeed * gBEFwdSpeedScale + fact;
        pObject->miscF = speed;
    }

    pObject->mat = pCycle->physics.baseMat;

    if (pCycle->physics.trackNormal.y > 0.0f) {
        Vec3_Set((sVec3 *) &pObject->mat.Yx, 0.0f, 1.0f, 0.0f);
    } else {
        Vec3_Set((sVec3 *) &pObject->mat.Yx, 0.0f, -1.0f, 0.0f);
    }

    pObject->matRender = pObject->mat;
    pObject->posOld = pObject->pos;
}

f32 gBEFwdGravity = -0.1f;
f32 gBEFwdVelDecay = 0.9f;

/*
================
ObjectBikeExplodeFwdControl

Moves such a part
================
*/
void ObjectBikeExplodeFwdControl(sObject *pObject, f32 timeDelta)
{
    sVec3 resultant;
    sVec3 gravity;

    // gravity isn't used
    Vec3_Set(&gravity, 0.0f, gBEFwdGravity, 0.0f);

    resultant = pObject->vel;
    Vec3_Scale(&resultant, pObject->miscF);
    Vec3_Scale(&resultant, timeDelta);

    pObject->posOld = pObject->pos;
    Vec3_Add(&pObject->pos, &pObject->pos, &resultant);

    ObjectBBSet(pObject, &pObject->pos);
}

s32 startvel = 5;
s32 endvel = 10;

/*
================
ObjectBikeSmallSetup

Sets up a small part that flies off a bike
================
*/
void ObjectBikeSmallSetup(sObject *pObject, u32 time)
{
    sCycle *pCycle = pObject->pParent;
    s32 randNum = RandomGetRange2(0, 3);
    sMat33 angleMat;
    sVec3 offset = { 0.0f, 0.0f, 0.0f };
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    f32 vel;

    pObject->pXMD = pObject->pRes->ppXMD[randNum];
    pObject->scale = 0.15f;

    Mat33_Copy(&pObject->mat, &pCycle->physics.baseMat);

    if (pCycle->physics.trackNormal.y > 0.0f) {
        Vec3_Set((sVec3 *) &pObject->mat.Yx, 0.0f, 1.0f, 0.0f);
    } else {
        Vec3_Set((sVec3 *) &pObject->mat.Yx, 0.0f, -1.0f, 0.0f);
    }

    vel = RandomGetRange2(startvel, endvel) * 0.01f;
    Vec3_Set(&pObject->velLocal, 0.0f, 0.2f, vel);

    randNum = RandomGetRange2(0, 65535);
    Mat33_SetRotXYZ(&angleMat, 0, randNum, 0);
    Mat33_Mul(&pObject->mat, &angleMat, &pObject->mat);
    Mat33_Copy(&pObject->matRender, &pObject->mat);
    Vec3_MulMat(&pObject->vel, &pObject->velLocal, &pObject->mat);
    Vec3_Copy(&pObject->posOld, &pObject->pos);

    pObject->mode = 0;
    pObject->miscF = time;

    pObject->pVeffect[0] = VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], pObject, &offset, &norm, VEFFECT_PARENT_OBJECT, &pObject->pVeffect[0], 0);
}

f32 stopbounce = 0.07f;
f32 gravdown = 0.006f;

/*
================
ObjectBikeSmallControl

Lets a small part fall and bounce until it lies still
================
*/
void ObjectBikeSmallControl(sObject *pObject, u32 time)
{
    sVec3 grav = { 0.0f, gravdown, 0.0f };
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;

    if (pObject->mode == 0) {
        Vec3_Copy(&pObject->posOld, &pObject->pos);
        Vec3_Sub(&pObject->velLocal, &pObject->velLocal, &grav);
        Vec3_MulMat(&pObject->vel, &pObject->velLocal, &pObject->mat);
        Vec3_Add(&pObject->pos, &pObject->pos, &pObject->vel);
        ObjectBBSet(pObject, &pObject->pos);

        if (pObject->velLocal.y < 0.0f) {
            if (XG4ColRayCast(&pObject->posOld, &pObject->pos, &colPoi, &colNorm, &colMtl)) {
                // bounce
                pObject->velLocal.y = -(pObject->velLocal.y * 0.8f);
                pObject->velLocal.z *= 0.7f;
                pObject->miscF = time;

                if (pObject->velLocal.y < stopbounce || pObject->velLocal.z < stopbounce) {
                    sVec3 offset = { 0.0f, 0.0f, 0.0f };
                    sVec3 norm = { 0.0f, 1.0f, 0.0f };
                    sVeffectRes *pRes = pObject->pRes->ppVeffectRes[1];

                    pObject->mode = 1;
                    if (pObject->pVeffect[0]) {
                        VeffectRemove(pObject->pVeffect[0]);
                    }
                    pObject->pVeffect[1] = VeffectAdd((u32) pRes, pObject, &offset, &norm, VEFFECT_PARENT_OBJECT, &pObject->pVeffect[1], 0);
                }
            } else if (time > pObject->miscF + 1000.0f) {
                ObjectRemove(pObject);
            }
        }
    }
}

/*
================
ObjectAdvertSideSetup

Sets up a piece that flies off a board, to the front or the back
================
*/
void ObjectAdvertSideSetup(sObject *pObject, u32 time)
{
    sDestructEntry *pEntry;
    s32 randNum = RandomGetRange2(0, 4);
    sMat33 angleMat;
    sVec3 offset = { 0.0f, 0.0f, 0.0f };    // unused in the original as well
    sVec3 norm = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
    f32 velz;
    f32 vely;

    pEntry = pObject->pParent;
    pObject->pXMD = pObject->pRes->ppXMD[randNum];
    pObject->scale = 0.8f;

    Mat33_Copy(&pObject->mat, &pEntry->pIns->mat);

    velz = RandomGetRange2(13, 30) * 0.01f;
    vely = RandomGetRange2(0, 10) * 0.01f;
    pObject->velLocal.x = 0.0f;
    pObject->velLocal.y = vely;
    pObject->velLocal.z = velz;

    randNum = RandomGetRange2(8192, 20000);
    Mat33_SetRotXYZ(&angleMat, 0, randNum, 0);
    Mat33_Mul(&pObject->mat, &pObject->mat, &angleMat);

    // how fast it turns
    pObject->miscVec.x = RandomGetRange2(0, 200) - 100.0f;
    pObject->miscVec.y = RandomGetRange2(0, 200) - 100.0f;
    pObject->miscVec.z = RandomGetRange2(0, 200) - 100.0f;
    Mat33_Copy(&pObject->matRender, &pObject->mat);
    Mat33_SetRotXYZ(&angleMat, pObject->miscVec.x, pObject->miscVec.y, pObject->miscVec.z);
    Mat33_Mul(&pObject->matRender, &pObject->matRender, &angleMat);

    Vec3_MulMat(&pObject->vel, &pObject->velLocal, &pObject->mat);
    Vec3_Copy(&pObject->posOld, &pObject->pos);

    pObject->mode = 0;
    pObject->miscF = time;
    pObject->miscF2 = 0.0008f;
}

/*
================
ObjectAdvertSideControl

Lets such a piece fall. It breaks on the ground
================
*/
void ObjectAdvertSideControl(sObject *pObject, u32 time)
{
    sVec3 grav = { 0.0f, 0.0f, 0.0f };
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;

    grav.y = pObject->miscF2;
    if (grav.y > 0.3f) {
        grav.y = 0.3f;
    } else {
        pObject->miscF2 += 0.0008f;
    }

    if (pObject->mode == 0) {
        sMat33 rotMat;

        Vec3_Copy(&pObject->posOld, &pObject->pos);
        Vec3_Sub(&pObject->velLocal, &pObject->velLocal, &grav);
        Vec3_MulMat(&pObject->vel, &pObject->velLocal, &pObject->mat);
        Vec3_Add(&pObject->pos, &pObject->pos, &pObject->vel);

        Mat33_SetRotXYZ(&rotMat, pObject->miscVec.x, pObject->miscVec.y, pObject->miscVec.z);
        Mat33_Mul(&pObject->matRender, &pObject->matRender, &rotMat);

        if (pObject->velLocal.y < 0.0f) {
            if (XG4ColRayCast(&pObject->posOld, &pObject->pos, &colPoi, &colNorm, &colMtl)) {
                sVec3 norm = { 0.0f, 1.0f, 0.0f };

                pObject->velLocal.y = 0.0f;
                pObject->velLocal.z = 0.0f;
                Vec3_Copy(&pObject->pos, &colPoi);
                pObject->mode = 1;
                pObject->miscF = time;
                VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], NULL, &pObject->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
            } else if (time > (u32) pObject->miscF + 1000) {
                ObjectRemove(pObject);
                return;
            }
        }
        ObjectBBSet(pObject, &pObject->pos);
    }
}

/*
================
ObjectColBike

An object has hit a bike: it breaks, and hurts the bike
================
*/
void ObjectColBike(sObject *pObject, s32 cycleNum, f32 damage, u32 veffect, u32 time)
{
    sCycle *pCycle = CycleGetCycle(cycleNum);
    sVec3 norm = { 0.0f, 1.0f, 0.0f };
    sVeffectRes *pRes = pObject->pRes->ppVeffectRes[veffect];

    VeffectAdd((u32) pRes, NULL, &pObject->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
    CycleDamageReceive(pCycle, damage, 0, -1, -1, NULL);

    if (pCycle->pPlayer->playerType == PLAYER_HUMAN && !gGameVar.bIsReplay) {
        XG4CameraShakeSet(&gXG4CameraVar.XG4Camera[pCycle->cycleNo].shake, (s32) damage * 3.0f, 3, 1200, 40, 0, 0, time);
    }

    ObjectRemove(pObject);
}

/*
================
ObjectAffectBike

What an object does to a bike that rides through it: oil makes it slip, fire sets it on fire
================
*/
void ObjectAffectBike(sObject *pObject, s32 cycleNum, u32 time)
{
    sCycle *pCycle = CycleGetCycle(cycleNum);
    sVec3 norm = { 0.0f, 1.0f, 0.0f };    // unused in the original as well

    switch (pObject->pRes->type) {
    case OBJECT_OILPATCH:
        pCycle->env.oil = time + RandomGetRange2(3000, 5000);
        break;
    case OBJECT_OILFIRE:
    case OBJECT_FIRE:
        pCycle->env.fire = time + 1000;
        break;
    case OBJECT_METEOR:
        pCycle->env.fire = time + 500;
        break;
    }
}

/*
================
ObjectAdvertTopSetup

Sets up a piece that falls down from somewhere on a board, perhaps after a while
================
*/
void ObjectAdvertTopSetup(sObject *pObject, u32 time)
{
    sDestructEntry *pEntry;
    s32 randNum = RandomGetRange2(0, 4);
    sMat33 angleMat;
    sVec3 offset = { 0.0f, 0.0f, 0.0f };
    sVec3 norm = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
    sVec3 vels;
    f32 xoff;
    f32 yoff;

    pEntry = pObject->pParent;
    pObject->pXMD = pObject->pRes->ppXMD[0];

    Mat33_Copy(&pObject->mat, &pEntry->pIns->mat);

    vels.x = (-5.0f + RandomGetRange2(0, 10)) * 0.01f;
    vels.y = RandomGetRange2(0, 10) * 0.01f;
    vels.z = (-5.0f + RandomGetRange2(0, 10)) * 0.01f;
    pObject->velLocal.x = vels.x;
    pObject->velLocal.y = vels.y;
    pObject->velLocal.z = vels.z;

    randNum = RandomGetRange2(8192, 20000);
    Mat33_SetRotXYZ(&angleMat, 0, randNum, 0);
    Mat33_Mul(&pObject->mat, &pObject->mat, &angleMat);

    // how fast it turns
    pObject->miscVec.x = RandomGetRange2(0, 200) - 100.0f;
    pObject->miscVec.y = RandomGetRange2(0, 200) - 100.0f;
    pObject->miscVec.z = RandomGetRange2(0, 200) - 100.0f;
    Mat33_Copy(&pObject->matRender, &pObject->mat);
    Mat33_SetRotXYZ(&angleMat, pObject->miscVec.x, pObject->miscVec.y, pObject->miscVec.z);
    Mat33_Mul(&pObject->matRender, &pObject->matRender, &angleMat);

    Vec3_MulMat(&pObject->vel, &pObject->velLocal, &pObject->mat);

    // somewhere on the board
    offset.x = pEntry->pIns->dimensions.x * 7.0f;
    xoff = RandomGetRange2(0, offset.x * 2.0f) - offset.x;
    xoff *= 0.1f;
    offset.y = pEntry->pIns->dimensions.y * 5.0f;
    yoff = RandomGetRange2(0, offset.y * 2.0f) - offset.y;
    yoff *= 0.1f;
    offset.x = xoff;
    offset.y = yoff;
    offset.z = 0.0f;
    Vec3_MulMat(&offset, &offset, &pEntry->pIns->mat);
    Vec3_Add(&pObject->pos, &pObject->pos, &offset);
    Vec3_Copy(&pObject->posOld, &pObject->pos);

    pObject->mode = 0;
    pObject->miscF = time;
    pObject->miscF2 = 0.0002f;
}

/*
================
ObjectAdvertTopControl

Lets such a piece fall. It breaks on the ground
================
*/
void ObjectAdvertTopControl(sObject *pObject, u32 time)
{
    sVec3 grav = { 0.0f, 0.0f, 0.0f };
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;

    if (!pObject->active) {
        if (time < pObject->timeCreated) {
            return;
        }
        pObject->active = 1;
    }

    grav.y = pObject->miscF2;
    if (grav.y > 0.1f) {
        grav.y = 0.1f;
    } else {
        pObject->miscF2 += 0.0002f;
    }

    if (pObject->mode == 0) {
        sMat33 rotMat;

        Vec3_Copy(&pObject->posOld, &pObject->pos);
        Vec3_Sub(&pObject->velLocal, &pObject->velLocal, &grav);
        Vec3_MulMat(&pObject->vel, &pObject->velLocal, &pObject->mat);
        Vec3_Add(&pObject->pos, &pObject->pos, &pObject->vel);

        Mat33_SetRotXYZ(&rotMat, pObject->miscVec.x, pObject->miscVec.y, pObject->miscVec.z);
        Mat33_Mul(&pObject->matRender, &pObject->matRender, &rotMat);

        if (pObject->velLocal.y < 0.0f) {
            if (XG4ColRayCast(&pObject->posOld, &pObject->pos, &colPoi, &colNorm, &colMtl)) {
                sVec3 offset;

                pObject->velLocal.y = 0.0f;
                pObject->velLocal.z = 0.0f;
                Vec3_Copy(&pObject->pos, &colPoi);
                Vec3_ScaleCopy(&offset, &colNorm, 0.3f);
                Vec3_Add(&pObject->pos, &pObject->pos, &offset);
                pObject->mode = 1;
                pObject->miscF = time;
                VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], NULL, &pObject->pos, &colNorm, VEFFECT_PARENT_POS, NULL, 0);
            } else if (time > (u32) pObject->miscF + 1000) {
                ObjectRemove(pObject);
                return;
            }
        }
        ObjectBBSet(pObject, &pObject->pos);
    }
}

/*
================
ObjectOilpatchSetup

Sets up the oil under a broken pipe, as five drops
================
*/
void ObjectOilpatchSetup(sObject *pObject, u32 time)
{
    sDestructEntry *pEntry = pObject->pParent;
    sVec3 offset = { 0.0f, -16.0f, 5.5f };
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sVec3 actualOffset;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;
    sVec3 start;
    sVec3 end;
    u32 ct;
    sVec3 scale = { 0.5f, 1.0f, 0.5f };

    pObject->pXMD = NULL;

    Mat33_Copy(&pObject->mat, &pEntry->pIns->mat);
    Vec3_Set(&pObject->velLocal, 0.0f, 0.0f, 0.0f);
    Vec3_MulMat(&actualOffset, &offset, &pObject->mat);
    Vec3_Add(&pObject->pos, &actualOffset, &pEntry->pIns->pos);

    ObjectBBSetScale(pObject, &pObject->pos, &scale);

    pObject->mode = 0;
    pObject->timeExpires = time + 5000;

    // drops in the middle and around it
    for (ct = 0; ct < 5; ct++) {
        Vec3_Set(&offset, 0.0f, 0.0f, 5.5f);

        switch (ct) {
        case 1:
            offset.z = 7.5f;
            break;
        case 2:
            offset.x = 2.0f;
            break;
        case 3:
            offset.z = 3.5f;
            break;
        case 4:
            offset.x = -2.0f;
            break;
        }

        Vec3_MulMat(&start, &offset, &pObject->mat);
        offset.y = -20.0f;
        Vec3_MulMat(&end, &offset, &pObject->mat);
        Vec3_Add(&start, &start, &pEntry->pIns->pos);
        Vec3_Add(&end, &end, &pEntry->pIns->pos);

        if (XG4ColRayCast(&start, &end, &colPoi, &colNorm, &colMtl)) {
            Vec3_Copy(&offset, &colNorm);
            Vec3_Scale(&offset, 0.3f);
            Vec3_Add(&colPoi, &colPoi, &offset);

            pObject->pVeffect[ct] = VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], NULL, &colPoi, &colNorm, VEFFECT_PARENT_POS,
                    &pObject->pVeffect[ct], 0);
            pObject->pVeffect[ct]->scale = 0.5f;
        }
    }

    pObject->miscF = 0.5f;
}

/*
================
ObjectOilpatchControl

Spreads the oil for five seconds
================
*/
void ObjectOilpatchControl(sObject *pObject, u32 time)
{
    sDestructEntry *pEntry = pObject->pParent;
    sVec3 offset;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;
    sVec3 start;
    sVec3 end;
    u32 ct;

    if (pObject->mode == 0) {
        f32 size;
        s32 timedel;
        f32 spriteScale;
        sVec3 scale;

        timedel = pObject->timeExpires - time;

        if (timedel <= 0) {
            pObject->mode = 1;
            size = 7.0f;
            spriteScale = 1.0f;
        } else {
            f32 percent;

            percent = (5000 - timedel) / 5000.0f;
            size = percent * 5.0f + 2.0f;
            spriteScale = percent * 0.5f + 0.5f;
        }

        Vec3_Set(&scale, spriteScale, 1.0f, spriteScale);
        pObject->miscF = spriteScale;

        ObjectBBSetScale(pObject, &pObject->pos, &scale);

        for (ct = 0; ct < 5; ct++) {
            Vec3_Set(&offset, 0.0f, 0.0f, 5.5f);

            switch (ct) {
            case 1:
                offset.z += size;
                break;
            case 2:
                offset.x += size;
                break;
            case 3:
                offset.z -= size;
                break;
            case 4:
                offset.x -= size;
                break;
            }

            Vec3_MulMat(&start, &offset, &pObject->mat);
            offset.y = -20.0f;
            Vec3_MulMat(&end, &offset, &pObject->mat);
            Vec3_Add(&start, &start, &pEntry->pIns->pos);
            Vec3_Add(&end, &end, &pEntry->pIns->pos);

            if (XG4ColRayCast(&start, &end, &colPoi, &colNorm, &colMtl)) {
                Vec3_Set(&offset, 0.0f, 0.0f, 0.1f);
                Vec3_Copy(&offset, &colNorm);
                Vec3_Scale(&offset, 0.3f);
                Vec3_Add(&colPoi, &colPoi, &offset);

                Vec3_Copy(&pObject->pVeffect[ct]->pos, &colPoi);
                Vec3_Copy(&pObject->pVeffect[ct]->norm, &colNorm);
                pObject->pVeffect[ct]->scale = spriteScale;
            }
        }
    }
}

/*
================
ObjectOilColSetup

Sets up the target that sets the oil on fire when it is shot
================
*/
void ObjectOilColSetup(sObject *pObject, u32 time)
{
    sDestructEntry *pEntry = pObject->pParent;
    sVec3 offset = { 0.0f, -8.0f, 4.0f };

    pObject->pXMD = NULL;

    Mat33_Copy(&pObject->mat, &pEntry->pIns->mat);
    Vec3_MulMat(&offset, &offset, &pObject->mat);
    Vec3_Add(&pObject->pos, &offset, &pEntry->pIns->pos);
    Vec3_Set(&pObject->velLocal, 0.0f, 0.0f, 0.0f);

    ObjectBBSet(pObject, &pObject->pos);

    pObject->mode = 0;
    pObject->timeExpires = time + 1500;
}

/*
================
ObjectOilColControl

Changes the oil into a fire when that has happened
================
*/
void ObjectOilColControl(sObject *pObject, u32 time)
{
    if (pObject->mode == 1) {
        if (time > pObject->timeExpires) {
            sDestructEntry *pEntry = pObject->pParent;
            sObjectRes *pRes = pObject->pRes->ppObjects[0];
            sVec3 scale;
            f32 size;

            // the patch of oil burns, as large as it has become
            size = pEntry->pObject[0]->miscF;
            ObjectRemove(pEntry->pObject[0]);
            pEntry->pObject[0] = NULL;
            VeffectRemove(pEntry->pVeffect[3]);

            gObjectVar.tempValF = size;
            pEntry->pObject[0] = ObjectAdd(pRes, &pObject->pos, pObject->pParent, time);
            scale.x = size;
            scale.y = 0.5f;
            scale.z = size;
            ObjectBBSetScale(pEntry->pObject[0], &pEntry->pObject[0]->pos, &scale);

            ObjectRemove(pObject);
            pEntry->pObject[1] = NULL;
        }
    }
}

/*
================
ObjectOilFireSetup

Sets up the burning oil
================
*/
void ObjectOilFireSetup(sObject *pObject, u32 time)
{
    sDestructEntry *pEntry = pObject->pParent;
    sVec3 offset = { 0.0f, -16.0f, 5.5f };
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sVec3 actualOffset;
    sVec3 colPoi;    // unused in the original as well
    sVec3 colNorm;    // unused in the original as well
    sVec3 start;    // unused in the original as well
    sVec3 end;    // unused in the original as well
    sVeffectRes *pResFloor;

    pResFloor = pObject->pRes->ppVeffectRes[1];
    pObject->pXMD = NULL;

    Mat33_Copy(&pObject->mat, &pEntry->pIns->mat);
    Vec3_Set(&pObject->velLocal, 0.0f, 0.0f, 0.0f);
    Vec3_MulMat(&actualOffset, &offset, &pObject->mat);
    Vec3_Add(&pObject->pos, &actualOffset, &pEntry->pIns->pos);

    Vec3_Set(&offset, 0.0f, -16.0f, -4.0f);
    pObject->pVeffect[0] = VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], pObject, &offset, &norm, VEFFECT_PARENT_OBJECT, &pObject->pVeffect[0], 0);

    norm.z = -1.0f;
    offset.y = 0.0f;
    pObject->pVeffect[1] = VeffectAdd((u32) pResFloor, pObject, &offset, &norm, VEFFECT_PARENT_OBJECT, &pObject->pVeffect[1], 0);
    pObject->pVeffect[1]->pPsys[0]->emitterScale = gObjectVar.tempValF;
}

/*
================
ObjectColSetup

Sets up the target round an object that moves along a spline
================
*/
void ObjectColSetup(sObject *pObject, u32 time)
{
    sXG4SplineAnim *pSplineAnim = pObject->pParent;

    pObject->pXMD = NULL;

    Vec3_Copy(&pObject->pos, &pSplineAnim->pSpline->pKnot->pos);
    Vec3_Set(&pObject->velLocal, 0.0f, 0.0f, 0.0f);

    ObjectBBSet(pObject, &pObject->pos);

    pObject->mode = 0;
}

/*
================
ObjectColControl

Moves such a target with its object
================
*/
void ObjectColControl(sObject *pObject, u32 time)
{
    sXG4SplineAnim *pSplineAnim = pObject->pParent;

    Vec3_Copy(&pObject->posOld, &pObject->pos);
    Vec3_Copy(&pObject->pos, &pSplineAnim->pos);
    ObjectBBSet(pObject, &pObject->pos);

    ObjectSelSet(pObject, 1);

    if (pObject->pRes->objectOriented) {
        Mat33_Copy(&pObject->mat, &pSplineAnim->mat);
    }
}

/*
================
ObjectFireSetup

Sets up a fire
================
*/
void ObjectFireSetup(sObject *pObject, u32 time)
{
    sDestructEntry *pEntry = pObject->pParent;
    sVec3 offset = { 0.0f, 0.0f, 0.0f };

    pObject->pXMD = NULL;

    Mat33_Copy(&pObject->mat, &pEntry->pIns->mat);
    Vec3_MulMat(&offset, &offset, &pObject->mat);
    Vec3_Add(&pObject->pos, &offset, &pEntry->pIns->pos);
    Vec3_Set(&pObject->velLocal, 0.0f, 0.0f, 0.0f);

    ObjectBBSet(pObject, &pObject->pos);
}

/*
================
ObjectMeteorSetup

Sets up what a meteor leaves where it has come down
================
*/
void ObjectMeteorSetup(sObject *pObject, u32 time)
{
    pObject->pXMD = NULL;

    Mat33_Set(&pObject->mat, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    Vec3_Set(&pObject->velLocal, 0.0f, 0.0f, 0.0f);

    ObjectBBSet(pObject, &pObject->pos);

    pObject->timeExpires = time + pObject->pRes->lifetime;
}

/*
================
ObjectMeteorControl

Removes that when its time is over
================
*/
void ObjectMeteorControl(sObject *pObject, u32 time)
{
    if (time > pObject->timeExpires) {
        ObjectRemove(pObject);
    }
}

/*
================
ObjectColTemp

The object that a point is in, or NULL
================
*/
sObject *ObjectColTemp(sVec3 *pPos)
{
    sObject *pObject = gObjectVar.pObjectListStart;
    s32 ct;

    for (ct = 0; ct < gObjectVar.numObjects; ct++) {
        if (ObjectBBCheck(pObject, pPos)) {
            return pObject;
        }
        pObject = pObject->pNext;
    }

    return NULL;
}

/*
================
ObjectColBBTemp

The object that touches a box, or NULL. Objects that are turned don't count
================
*/
sObject *ObjectColBBTemp(sVec3 *pBBMin, sVec3 *pBBMax)
{
    sObject *pObject = gObjectVar.pObjectListStart;
    s32 ct;

    for (ct = 0; ct < gObjectVar.numObjects; ct++) {
        if (!pObject->pRes->objectOriented) {
            if (ObjectBB2BBCheck(pObject, pBBMin, pBBMax)) {
                return pObject;
            }
        }
        pObject = pObject->pNext;
    }

    return NULL;
}

/*
================
ObjectBBCheck

Whether a point is in the box round an object
================
*/
s32 ObjectBBCheck(sObject *pObject, sVec3 *pPos)
{
    if (!pObject->pRes->objectOriented) {
        if (pPos->x < pObject->aabbMin.x) {
            return 0;
        }
        if (pPos->x > pObject->aabbMax.x) {
            return 0;
        }
        if (pPos->y < pObject->aabbMin.y) {
            return 0;
        }
        if (pPos->y > pObject->aabbMax.y) {
            return 0;
        }
        if (pPos->z < pObject->aabbMin.z) {
            return 0;
        }
        if (pPos->z > pObject->aabbMax.z) {
            return 0;
        }
    } else {
        sVec3 delta;

        // in the object's own space
        Vec3_Sub(&delta, &pObject->pos, pPos);
        Vec3_MulMatTransp(&delta, &delta, &pObject->mat);

        if (delta.x < pObject->aabbMin.x) {
            return 0;
        }
        if (delta.x > pObject->aabbMax.x) {
            return 0;
        }
        if (delta.y < pObject->aabbMin.y) {
            return 0;
        }
        if (delta.y > pObject->aabbMax.y) {
            return 0;
        }
        if (delta.z < pObject->aabbMin.z) {
            return 0;
        }
        if (delta.z > pObject->aabbMax.z) {
            return 0;
        }
    }

    return 1;
}

/*
================
ObjectBB2BBCheck

Whether the box round an object touches another
================
*/
s32 ObjectBB2BBCheck(sObject *pObject, sVec3 *pBBMin, sVec3 *pBBMax)
{
    if (pObject->pRes->objectOriented) {
        return 0;
    }

    if (pObject->aabbMax.x < pBBMin->x) {
        return 0;
    }
    if (pObject->aabbMin.x > pBBMax->x) {
        return 0;
    }
    if (pObject->aabbMax.y < pBBMin->y) {
        return 0;
    }
    if (pObject->aabbMin.y > pBBMax->y) {
        return 0;
    }
    if (pObject->aabbMax.z < pBBMin->z) {
        return 0;
    }
    if (pObject->aabbMin.z > pBBMax->z) {
        return 0;
    }

    return 1;
}

/*
================
ObjectBBSet

Moves the box round an object to a place
================
*/
void ObjectBBSet(sObject *pObject, sVec3 *pPos)
{
    sVec3 aabbMin;    // unused in the original as well
    sVec3 aabbMax;    // unused in the original as well

    if (!pObject->pRes->objectOriented) {
        Vec3_Add(&pObject->aabbMin, &pObject->pRes->aabbMin, pPos);
        Vec3_Add(&pObject->aabbMax, &pObject->pRes->aabbMax, pPos);
    } else {
        Vec3_Copy(&pObject->aabbMin, &pObject->pRes->aabbMin);
        Vec3_Copy(&pObject->aabbMax, &pObject->pRes->aabbMax);
    }
}

/*
================
ObjectBBSetScale

Moves the box round an object to a place, and scales it
================
*/
void ObjectBBSetScale(sObject *pObject, sVec3 *pPos, sVec3 *pScale)
{
    if (!pObject->pRes->objectOriented) {
        sVec3 min;
        sVec3 max;

        Vec3_Mul(&min, &pObject->pRes->aabbMin, pScale);
        Vec3_Mul(&max, &pObject->pRes->aabbMax, pScale);
        Vec3_Add(&pObject->aabbMin, &min, pPos);
        Vec3_Add(&pObject->aabbMax, &max, pPos);
    } else {
        Vec3_Mul(&pObject->aabbMin, &pObject->pRes->aabbMin, pScale);
        Vec3_Mul(&pObject->aabbMax, &pObject->pRes->aabbMax, pScale);
    }
}

/*
================
ObjectDamageReceive

Takes hit points from an object. What happens when none are left depends on its type
================
*/
void ObjectDamageReceive(sObject *pObject, s32 damage)
{
    if (pObject->pRes->hitpoints1 == 0) {
        return;
    }
    if (pObject->hitpoints <= 0) {
        return;
    }

    pObject->hitpoints -= damage;
    if (pObject->hitpoints > 0) {
        return;
    }

    if (pObject->pRes->type == OBJECT_OILCOL) {
        pObject->mode = 1;
    } else if (pObject->pRes->type == OBJECT_COL_KNOCKED_OUT) {
        sVec3 norm = { 0.0f, 0.0f, 1.0f };
        sXG4SplineAnim *pSplineAnim = pObject->pParent;

        pSplineAnim->status = 1;
        pSplineAnim->flags = 0;
        VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], NULL, &pObject->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
        ObjectRemove(pObject);
        pSplineAnim->pObject = NULL;
    } else if (pObject->pRes->type == OBJECT_COL_SHOT_DOWN) {
        sVec3 norm = { 0.0f, 1.0f, 0.0f };
        sVec3 offset = { 0.0f, 0.0f, 0.0f };
        sXG4SplineAnim *pSplineAnim = pObject->pParent;

        pSplineAnim->flags = 4;
        if (pObject->pRes->numVeffects > 1) {
            sVeffectRes *pRes = pObject->pRes->ppVeffectRes[1];

            if (pRes) {
                pObject->pVeffect[0] = VeffectAdd((u32) pRes, pObject, &offset, &norm, VEFFECT_PARENT_OBJECT, &pObject->pVeffect[0], 0);
            }
        }
    } else if (pObject->pRes->type == OBJECT_COL_REMOVED) {
        sVec3 norm = { 0.0f, 0.0f, 1.0f };
        sXG4SplineAnim *pSplineAnim = pObject->pParent;

        pSplineAnim->flags = 0;
        VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], NULL, &pObject->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
        ObjectRemove(pObject);
        pSplineAnim->pObject = NULL;
    } else {
        ObjectRemove(pObject);
    }
}

/*
================
ObjectSelSet

Finds out in which part of the level an object is, by the nearest gap between two points with mode 0, otherwise by the points' radius. Nothing
reads selSet
================
*/
void ObjectSelSet(sObject *pObject, u32 mode)
{
    f32 currentBest = 10000000.0f;
    u32 currentBestMask = 0;

    if (gLevelVar.pLevelRes->pSelPtList[0]) {
        sVec3 diff;
        sSelPtItem *pItem;
        sSelPtItem *pItemNext;
        f32 vecLenSq;

        pItem = gLevelVar.pLevelRes->pSelPtList[0];
        while (pItem->mask != 0xFFFFFFFF) {
            if (mode == 0) {
                // the nearest middle between two points
                sVec3 delta;
                sVec3 deltaToObj;

                pItemNext = pItem + 1;
                if (pItemNext->mask == 0xFFFFFFFF) {
                    pItemNext = gLevelVar.pLevelRes->pSelPtList[0];
                }
                Vec3_Sub(&delta, &pItemNext->pos, &pItem->pos);
                Vec3_Scale(&delta, 0.5f);
                Vec3_Add(&delta, &delta, &pItem->pos);
                Vec3_Sub(&deltaToObj, &delta, &pObject->pos);
                vecLenSq = Vec3_LenSquared(&deltaToObj);
                if (vecLenSq < currentBest) {
                    currentBest = vecLenSq;
                    currentBestMask = pItem->mask;
                }
            } else {
                // the first point whose radius the object is in
                Vec3_Sub(&diff, &pItem->pos, &pObject->pos);
                vecLenSq = Vec3_LenSquared(&diff);
                if (vecLenSq < pItem->radius * pItem->radius) {
                    pObject->selSet = pItem->mask;
                    break;
                }
            }
            pItem++;
        }
    }

    if (mode == 0) {
        pObject->selSet = currentBestMask;
    }
}

/*
================
ObjectDebugDraw

Draws the boxes round the objects
================
*/
void ObjectDebugDraw(void)
{
    sObject *pObject = gObjectVar.pObjectListStart;

    if (gObjectVar.debugDrawBB) {
        while (pObject) {
            if (pObject->pRes->objectOriented) {
                ObjectDebugDrawOOBB(pObject);
            } else {
                ObjectDebugDrawAABB(pObject);
            }
            pObject = pObject->pNext;
        }
    }
}

/*
================
ObjectDebugDrawAABB

Does nothing in the release
================
*/
void ObjectDebugDrawAABB(sObject *pObject)
{
}

/*
================
ObjectDebugDrawOOBB

Does nothing in the release
================
*/
void ObjectDebugDrawOOBB(sObject *pObject)
{
}

/*
================
ObjectDebugDrawLine

Does nothing in the release
================
*/
void ObjectDebugDrawLine(sVec3 *pStart, sVec3 *pEnd, sVec3 *line_thickness, u32 color)
{
}

/*
================
ObjectDebugDrawStrip

Does nothing in the release
================
*/
void ObjectDebugDrawStrip(sVec3 *vertsList, s32 color, u8 flag)
{
}
