// weaponsub.c -- what the weapons fire: bullets, rockets, mines, smoke and beams

#include "common.h"
#include "maths/inc/vecmat.h"
#include "cycle.h"
#include "utility/inc/utility.h"
#include "maths/inc/maths.h"
#include "maths/inc/mathtrig.h"
#include "x/inc/xsimple_ps2.inl"
#include "input/inc/input.h"
#include "maths/inc/plane.h"
#include "xg4camera.h"

static inline f32 WeaponSubRandom(f32 min, f32 max);

sVec3 ghg = { 0.0f };
sVec3 gWindDir = { 1.0f, 0.0f, 0.0f };
sVec3 gPosOffset = { 0.0f };
sVec3 gNN = { 1.0f, 0.0f, 0.0f };
f32 gMVY = 2.0f;
f32 gAdjust = 32.0f;
f32 gTolerance = 0.0f;
f32 gTopSpeed = 0.1f;

/*
================
WeaponSubInit

Creates the pool for the projectiles, at most 320
================
*/
void WeaponSubInit(void)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;

    MemFragPoolCreate(&pWeaponSubVars->pSubPool, 16, 320, sizeof(sWeaponSub), 0);

    pWeaponSubVars->pAutonomousListEnd = NULL;
    pWeaponSubVars->pAutonomousListStart = NULL;
    pWeaponSubVars->autonomousCount = 0;
    pWeaponSubVars->count = 0;
    pWeaponSubVars->costTotal = 0;
}

/*
================
WeaponSubTerm

Deletes the pool
================
*/
void WeaponSubTerm(void)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;

    MemFragPoolDelete(&pWeaponSubVars->pSubPool);
}

/*
================
WeaponSubAdd

Creates a projectile of the weapon pParent, at pPosOffset on its bike. Without a parent it is autonomous. pSub isn't used
================
*/
sWeaponSub *WeaponSubAdd(sWeaponSub *pSub, sWeaponSubRes *pRes, void *pParent, sVec3 *pPosOffset, u32 time)
{
    sWeaponSub *pNewSub = MemFragCreate(gWeaponSubVar.pSubPool);
    sWeapon *pParentWep = NULL;
    sVec3 tempPos;
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    s32 whichVfx = 0;
    s32 spawnCount = 0;
    sWeaponSubRes2 *pVeffectRes;

    if (pParent) {
        pParentWep = pParent;
        pNewSub->type = pParentWep->type;
        pNewSub->autonomous = WEAPONSUB_CONTROL_PARENT;
    } else {
        pNewSub->type = -1;
        pNewSub->autonomous = WEAPONSUB_CONTROL_AUTONOMOUS;
    }

    switch (pRes->type) {
    case WEAPONSUB_BULLET:
        pNewSub->pSetupFn = WeaponSubSetupBullet;
        pNewSub->pControlFn = WeaponSubControlBullet;
        break;
    case WEAPONSUB_BOMB:
        pNewSub->pSetupFn = WeaponSubSetupBomb;
        pNewSub->pControlFn = WeaponSubControlBomb;
        break;
    case WEAPONSUB_RAPIER:
        pNewSub->pSetupFn = WeaponSubSetupRapier;
        pNewSub->pControlFn = WeaponSubControlRapier;
        break;
    case WEAPONSUB_ROCKET:
        pNewSub->pSetupFn = WeaponSubSetupRocket;
        pNewSub->pControlFn = WeaponSubControlRocket;
        break;
    case WEAPONSUB_HEATSEEK:
        pNewSub->pSetupFn = WeaponSubSetupHeatseek;
        pNewSub->pControlFn = WeaponSubControlHeatseek;
        break;
    case WEAPONSUB_MINE:
        pNewSub->pSetupFn = WeaponSubSetupMine;
        pNewSub->pControlFn = WeaponSubControlMine;
        break;
    case WEAPONSUB_ROBO:
        pNewSub->pSetupFn = WeaponSubSetupRobo;
        pNewSub->pControlFn = WeaponSubControlRobo;
        break;
    case WEAPONSUB_ROBOBULLET:
        pNewSub->pSetupFn = WeaponSubSetupRoboBullet;
        pNewSub->pControlFn = WeaponSubControlRoboBullet;
        break;
    }

    pNewSub->timeWhenStarted = time;

    if (pRes->sublifetime < 0) {
        pNewSub->timeToDie = -1;
    } else {
        pNewSub->timeToDie = time + pRes->sublifetime;
    }

    pNewSub->pSubRes = pRes;
    pNewSub->pOwner = pParent;
    pNewSub->accelMode = 0;
    pNewSub->misc = 0;
    pNewSub->speed = 0.0f;
    pNewSub->trackAdjust = 0.0f;
    pNewSub->sfxHandle = -1;
    pNewSub->whichMat = 0;

    if (pParentWep) {
        Mat33_Copy(&pNewSub->mat, &pParentWep->mat);
        Vec3_MulMat(&tempPos, pPosOffset, &pNewSub->mat);
        Vec3_Add(&pNewSub->pos, &pParentWep->pos, &tempPos);

        Vec3_Copy(&pNewSub->acc, &pNewSub->pSubRes->subacc);
        pNewSub->acc.z += pParentWep->parentSpeed;
        Vec3_MulMat(&pNewSub->acc, &pNewSub->acc, &pNewSub->mat);

        pNewSub->owner = pParentWep->owner;
        pNewSub->ownerType = pParentWep->type;

        WeaponSubListInsert(pNewSub, pParentWep);

        if (pNewSub->type != WEAPON_LEV_GUNTURRET) {
            sCycle *pCycle = CycleGetCycle(pNewSub->owner);

            if (pCycle->pPlayer->playerType == PLAYER_AI) {
                gWeaponSubVar.costTotal += WeaponSubGetCost(pNewSub->pSubRes->type);
            }
        }
    } else {
        pNewSub->owner = 0;
        pNewSub->ownerType = WEAPON_LEV_GUNTURRET;
        WeaponSubListInsert(pNewSub, NULL);
    }

    Vec3_Copy(&pNewSub->posOld, &pNewSub->pos);
    Vec3_Set(&pNewSub->vel, 0.0f, 0.0f, 0.0f);
    Vec3_MulMat(&norm, &norm, &pNewSub->mat);

    // left and right in turn
    if (pRes->misc == 1 && pParentWep) {
        if (pParentWep->pHeld->totalFired % 2) {
            whichVfx = 1;
        }
    }

    for (ct = 0; ct < 6; ct++) {
        pNewSub->pVeffect[ct] = NULL;
    }

    if (pRes->pVeffectRes) {
        for (ct = 0; ct < pRes->pVeffectRes->num; ct++) {
            pVeffectRes = &pRes->pVeffectRes->veffect[ct];

            if (pVeffectRes->whenSpawned == 0) {
                if (pVeffectRes->misc) {
                    if (ct == whichVfx) {
                        pNewSub->pVeffect[spawnCount] = VeffectAdd((u32) pVeffectRes->pVeffectRes, pNewSub, NULL, &norm,
                                VEFFECT_PARENT_WEAPONSUB, NULL, VEFFECT_FLAG_FEWER_FAR);
                        spawnCount++;
                    }
                    continue;
                }

                pNewSub->pVeffect[ct] = VeffectAdd((u32) pVeffectRes->pVeffectRes, pNewSub, NULL, &norm, VEFFECT_PARENT_WEAPONSUB, NULL,
                        VEFFECT_FLAG_FEWER_FAR);
            }
        }
    }

    pNewSub->pXMD = pRes->pXMD;
    if (pNewSub->pXMD) {
        pNewSub->xmdRender = 1;
    } else {
        pNewSub->xmdRender = 0;
    }

    pNewSub->emit.pMat = &pNewSub->mat;
    pNewSub->emit.pNormal = &pNewSub->norm;
    pNewSub->emit.pOldPos = &pNewSub->posOld;
    pNewSub->emit.pPos = &pNewSub->pos;

    pNewSub->pSetupFn(pNewSub, time);

    return pNewSub;
}

/*
================
WeaponSubGetCost

How much a projectile counts towards costTotal, which adds up those of the AI bikes
================
*/
u32 WeaponSubGetCost(u32 type)
{
    u32 cost;

    switch (type) {
    case WEAPONSUB_BULLET:
        cost = 1;
        break;
    case WEAPONSUB_BOMB:
        cost = 5;
        break;
    case WEAPONSUB_RAPIER:
        cost = 1;
        break;
    case WEAPONSUB_HEATSEEK:
        cost = 3;
        break;
    case WEAPONSUB_ROCKET:
        cost = 3;
        break;
    case WEAPONSUB_MINE:
        cost = 4;
        break;
    case WEAPONSUB_ROBO:
        cost = 3;
        break;
    case WEAPONSUB_ROBOBULLET:
        cost = 1;
        break;
    }

    return cost;
}

/*
================
WeaponSubControl

Moves the projectiles of a list, and removes those whose time is over
================
*/
void WeaponSubControl(sWeaponSub *pSub, u32 time)
{
    while (pSub) {
        if (pSub->timeToDie != -1 && time > pSub->timeToDie) {
            sWeaponSub *pRemoveMe = pSub;

            pSub = pSub->pNext;
            WeaponSubRemove(pRemoveMe);
        } else {
            sWeaponSub *pNext = pSub->pNext;

            pSub->pControlFn(pSub, time);
            pSub = pNext;
        }
    }
}

/*
================
WeaponSubRenderXMD

Draws the model of a projectile
================
*/
void WeaponSubRenderXMD(sWeaponSub *pSub)
{
    XEnable(X_CLIPPING);

    XMatrixMode(X_MODEL);
    XDisable(X_LIGHTING);
    XPushMatrix();
    XTranslate(pSub->pos.x, pSub->pos.y, pSub->pos.z);

    if (pSub->whichMat == 0) {
        XMultMatrix33(&pSub->mat);
    } else {
        XMultMatrix33(&pSub->matRender);
    }

    XRenderObject(pSub->pXMD);
    XPopMatrix();

    XDisable(X_CLIPPING);
}

/*
================
WeaponSubSetupBullet

Lets a bullet start at rest
================
*/
void WeaponSubSetupBullet(sWeaponSub *pSub, u32 time)
{
    Vec3_Set(&pSub->velLocal, 0.0f, 0.0f, 0.0f);
}

/*
================
WeaponSubControlBullet

Moves a bullet, and looks what it hits: the point that was worked out when it was fired, scenery, a bike, an object or a turret
================
*/
void WeaponSubControlBullet(sWeaponSub *pSub, u32 time)
{
    sCycle *pOwnerCycle;
    sVec3 nullPos = { 0.0f };    // unused in the original as well
    bool pCol = false;
    sVec3 colPoi;
    sVec3 colNorm;
    sVec3 bikeVel;
    s32 colScenery = -1;
    sCycle *pTargetCycle;
    sWeaponLev_Instance *pTurret = NULL;
    sObject *pObject = NULL;
    int ct;

    if (pSub->owner != -1) {
        pOwnerCycle = CycleGetCycle(pSub->owner);
    } else {
        pOwnerCycle = NULL;
    }

    if (pSub->accelMode == 0) {
        Vec3_Add(&pSub->velLocal, &pSub->velLocal, &pSub->pSubRes->subacc);
        if (Vec3_Len(&pSub->velLocal) > pSub->pSubRes->subvel) {
            pSub->accelMode = 1;
        }
    }

    bikeVel.x = 0.0f;
    bikeVel.y = 0.0f;
    if (pOwnerCycle) {
        bikeVel.z = pOwnerCycle->physics.speed;
    } else {
        bikeVel.z = 0.0f;
    }

    Vec3_Add(&pSub->vel, &pSub->velLocal, &bikeVel);
    Vec3_MulMat(&pSub->vel, &pSub->vel, &pSub->mat);
    Vec3_Add(&pSub->pos, &pSub->pos, &pSub->vel);

    // the ray that WeaponControlEnergy cast hit something: is the bullet there yet?
    if (pSub->colMtl) {
        f32 tolerance;

        Vec3_Sub(&colPoi, &pSub->pos, &pSub->colPoi);
        tolerance = bikeVel.z + 1.0f;

        if (Vec3_Len(&colPoi) < tolerance) {
            pCol = true;
        }
    }

    Vec3_Copy(&pSub->posOld, &pSub->pos);

    if (pOwnerCycle) {
        colScenery = DestructColTemp(&pSub->pos);
    }

    pTargetCycle = WeaponCycleColTemp(&pSub->pos, pSub->owner);

    if (pOwnerCycle) {
        pTurret = WeaponInstanceColTemp(&pSub->pos);
        pObject = ObjectColTemp(&pSub->pos);
    }

    if (pCol) {
        sVec3 raise;

        Vec3_ScaleCopy(&raise, &pSub->colNorm, 0.01f);
        Vec3_Add(&raise, &pSub->colPoi, &raise);

        for (ct = 0; ct < pSub->pSubRes->pVeffectRes->num; ct++) {
            if (pSub->pSubRes->pVeffectRes->veffect[ct].whenSpawned == 2) {
                VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[ct].pVeffectRes, NULL, &raise, &pSub->colNorm, VEFFECT_PARENT_POS,
                        NULL, 0);
            }
        }

        SoundWeaponEnergyBulletHit(&raise);
        WeaponSubRemove(pSub);
        return;
    }

    if (colScenery != -1) {
        if (pOwnerCycle) {
            DestructDamageReceive(colScenery, pSub->pSubRes->damage * 3.0f, pOwnerCycle->items.quad, pSub->owner);
        } else {
            DestructDamageReceive(colScenery, pSub->pSubRes->damage * 3.0f, 0, -1);
        }
        WeaponSubRemove(pSub);
        return;
    }

    if (pTargetCycle) {
        colNorm.x = 0.0f;
        colNorm.y = 1.0f;
        colNorm.z = 0.0f;
        Vec3_MulMat(&colNorm, &colNorm, &pTargetCycle->mat);
        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &pSub->pos, &colNorm, VEFFECT_PARENT_POS, NULL, 0);

        if (pOwnerCycle) {
            CycleDamageReceive(pTargetCycle, pSub->pSubRes->damage, pOwnerCycle->items.quad, pSub->owner,
                    pSub->ownerType, NULL);
        } else {
            CycleDamageReceive(pTargetCycle, pSub->pSubRes->damage, 0, -1, -1, NULL);
        }
        WeaponSubRemove(pSub);
        return;
    }

    if (pObject) {
        if (pObject->pRes->type < OBJECT_OILPATCH || pObject->pRes->target) {
            sVec3 norm = { 0.0f, 1.0f, 0.0f };

            pSub->sfxHandle = -1;
            VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &pSub->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
            ObjectDamageReceive(pObject, (int) pSub->pSubRes->damage);
            WeaponSubRemove(pSub);
            return;
        }

        if (pObject->pRes->type == OBJECT_OILCOL) {
            ObjectDamageReceive(pObject, (int) pSub->pSubRes->damage);
        }
    }

    if (pTurret) {
        sVec3 norm = { 0.0f, 1.0f, 0.0f };

        VeffectAdd((u32) pTurret->pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &pTurret->pWeapon->pos, &norm, VEFFECT_PARENT_POS, NULL,
                0);
        WeaponRemove(&pTurret->pWeapon, time, 1);
        pTurret->pWeapon = NULL;
        WeaponSubRemove(pSub);
    }
}

/*
================
WeaponSubSetupRocket

Sets up a rocket with its flame and smoke. It begins with the speed of the bike
================
*/
void WeaponSubSetupRocket(sWeaponSub *pSub, u32 time)
{
    sWeapon *pWeapon = pSub->pOwner;
    sWeaponResRockets *pRes = (sWeaponResRockets *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    Vec3_MulMat(&norm, &norm, &pWeapon->mat);

    pSub->pVeffect[0] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[0].pVeffectRes, pSub, &gPosOffset, &norm,
            VEFFECT_PARENT_WEAPONSUB, NULL, 0);
    Mat33_Copy(&pSub->pVeffect[0]->mat, &pWeapon->mat);

    {
        sMat33 tempMat;

        norm.x = 1.0f;
        norm.y = 1.0f;
        norm.z = 0.0f;
        WeaponBuildMat(&tempMat, &norm);
        Mat33_Mul(&pSub->pVeffect[0]->mat, &tempMat, &pSub->pVeffect[0]->mat);
    }

    pSub->pVeffect[0]->stopMode = 1;
    Vec3_Copy(&pSub->pVeffect[0]->pos, &pSub->pos);

    SoundWeaponSubSetupRocket(pSub);

    pSub->pVeffect[1] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[1].pVeffectRes, pSub, NULL, &norm, VEFFECT_PARENT_WEAPONSUB, NULL,
            0);

    Vec3_MulMatTransp(&pSub->velLocal, &pSub->vel, &pWeapon->mat);

    pSub->trackAdjust = pRes->gunOffset[CycleGetModel(pOwner)][0].y;

    pSub->miscF2 = pOwner->pitch * 2.0f;

    pSub->speed = pOwner->physics.speed;

    pSub->misc = 0;

    Vec3_Copy(&pSub->miscVec1, &pOwner->physics.baseVel);
    Vec3_Set(&pSub->miscVec2, 0.0f, 0.0f, 0.0f);
}

/*
================
WeaponSubControlRocket

Moves a rocket, which keeps its height over the track, and lets it explode where it hits something
================
*/
void WeaponSubControlRocket(sWeaponSub *pSub, u32 time)
{
    sVec3 nullPos = { 0.0f };    // unused in the original as well
    sVec3 diff;
    bool pCol;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl = 0;
    s32 colScenery;
    sCycle *pTargetCycle;
    sWeaponLev_Instance *pTurret;
    sVec3 adjustVel = { 0.0f };
    s32 restoreVelLocal;
    sObject *pObject;
    sVec3 norm = { 0.0f, 1.0f, 0.0f };    // unused in the original as well

    Vec3_Copy(&pSub->posOld, &pSub->pos);

    if (pSub->accelMode == 0) {
        Vec3_Add(&pSub->velLocal, &pSub->velLocal, &pSub->pSubRes->subacc);
        if (Vec3_Len(&pSub->velLocal) > pSub->pSubRes->subvel) {
            pSub->accelMode = 1;
        }
    }

    // misc: 0 follows the track, 1 flies on without it
    if (pSub->misc == 0) {
        pSub->miscF -= pSub->miscF2 * pSub->speed;

        restoreVelLocal = WeaponSubTrackAdjust(pSub, &adjustVel);

        if (restoreVelLocal == 3) {
            pSub->misc = 1;
            Vec3_Add(&pSub->velLocal, &pSub->velLocal, &pSub->miscVec2);
        }

        Vec3_MulMat(&pSub->vel, &pSub->velLocal, &pSub->mat);
        Vec3_Add(&pSub->pos, &pSub->pos, &pSub->vel);
        Vec3_Add(&pSub->pos, &pSub->pos, &pSub->miscVec1);

        if (restoreVelLocal == 2) {
            sVec3 newNorm = { 0.0f, 1.0f, 0.0f };

            Vec3_MulMat(&newNorm, &newNorm, &pSub->mat);
            VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &pSub->pos, &newNorm, VEFFECT_PARENT_POS, NULL,
                    0);
            SoundWeaponSubTerminateRocket(pSub);
            pSub->sfxHandle = -1;
            WeaponSubRemove(pSub);
            return;
        }

        if (restoreVelLocal == 1) {
            Vec3_Sub(&pSub->velLocal, &pSub->velLocal, &adjustVel);
        }

        Vec3_Copy(&pSub->miscVec2, &adjustVel);
    } else {
        Vec3_Add(&pSub->pos, &pSub->pos, &pSub->vel);
    }

    pCol = XG4ColRayCast(&pSub->posOld, &pSub->pos, &colPoi, &colNorm, &colMtl);

    Vec3_Sub(&diff, &pSub->posOld, &pSub->pos);
    pSub->speed = Vec3_Len(&diff);

    SoundWeaponSubMoveRocket(pSub);

    colScenery = DestructColTemp(&pSub->pos);

    pTargetCycle = WeaponCycleColTemp(&pSub->pos, pSub->owner);

    pTurret = WeaponInstanceColTemp(&pSub->pos);

    pObject = ObjectColTemp(&pSub->pos);

    if (pCol) {
        sVec3 newNorm = { 0.0f, 1.0f, 0.0f };

        Vec3_MulMat(&newNorm, &newNorm, &pSub->mat);
        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &colPoi, &newNorm, VEFFECT_PARENT_POS, NULL, 0);
        SoundWeaponSubTerminateRocket(pSub);
        pSub->sfxHandle = -1;
        WeaponSubRemove(pSub);
        return;
    }

    if (colScenery != -1) {
        sVec3 newNorm = { 0.0f, 1.0f, 0.0f };
        sCycle *pOwner = CycleGetCycle(pSub->owner);

        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &pSub->pos, &newNorm, VEFFECT_PARENT_POS, NULL, 0);
        DestructDamageReceive(colScenery, pSub->pSubRes->damage, pOwner->items.quad, pSub->owner);
        WeaponSubRemove(pSub);
        return;
    }

    if (pTargetCycle) {
        sCycle *pOwner = CycleGetCycle(pSub->owner);

        colNorm.x = 0.0f;
        colNorm.y = 1.0f;
        colNorm.z = 0.0f;
        Vec3_MulMat(&colNorm, &colNorm, &pTargetCycle->mat);
        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &pSub->pos, &colNorm, VEFFECT_PARENT_POS, NULL, 0);

        SoundWeaponSubTerminateRocket(pSub);
        CycleDamageReceive(pTargetCycle, pSub->pSubRes->damage, pOwner->items.quad, pSub->owner, pSub->ownerType, NULL);
        WeaponSubRemove(pSub);
        return;
    }

    if (pObject) {
        if (pObject->pRes->type < OBJECT_OILPATCH || pObject->pRes->target) {
            sVec3 norm = { 0.0f, 1.0f, 0.0f };

            SoundWeaponSubTerminateRocket(pSub);
            pSub->sfxHandle = -1;
            VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &pSub->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
            ObjectDamageReceive(pObject, (int) pSub->pSubRes->damage);
            WeaponSubRemove(pSub);
            return;
        }

        if (pObject->pRes->type == OBJECT_OILCOL) {
            ObjectDamageReceive(pObject, (int) pSub->pSubRes->damage);
        }
    }

    if (pTurret) {
        sVec3 norm = { 0.0f, 1.0f, 0.0f };

        SoundWeaponSubTerminateRocket(pSub);
        VeffectAdd((u32) pTurret->pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &pTurret->pWeapon->pos, &norm, VEFFECT_PARENT_POS, NULL,
                0);
        WeaponRemove(&pTurret->pWeapon, time, 1);
        pTurret->pWeapon = NULL;
        WeaponSubRemove(pSub);
    }
}

/*
================
WeaponSubSetupHeatseek

Sets up a heatseeking rocket: a curve to its target, with random bends. miscF2 is how far along the curve it is
================
*/
void WeaponSubSetupHeatseek(sWeaponSub *pSub, u32 time)
{
    sWeapon *pWeapon = pSub->pOwner;
    sWeaponResHeatseeker *pRes = (sWeaponResHeatseeker *) pWeapon->pRes;
    sMat33 tempMat;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    Vec3_MulMat(&norm, &norm, &pWeapon->mat);

    pSub->acc = pWeapon->acc;

    pSub->miscF2 = 0.0f;

    pSub->miscF = pWeapon->miscF;
    pSub->velLocal.x = 2.4f / 10.0f;

    pSub->miscVec1.x = WeaponSubRandom(pRes->bezierOffsets[0].x, pRes->bezierOffsets[1].x);
    pSub->miscVec1.y = WeaponSubRandom(pRes->bezierOffsets[0].y, pRes->bezierOffsets[1].y);

    pSub->miscVec2.x = WeaponSubRandom(pRes->bezierOffsets[0].x, pRes->bezierOffsets[1].x);
    pSub->miscVec2.y = WeaponSubRandom(pRes->bezierOffsets[0].y, pRes->bezierOffsets[1].y);

    pSub->miscVec1.z = WeaponSubRandom(pRes->bezierOffsets[0].z, 0.2f);

    pSub->miscVec2.z = WeaponSubRandom(pRes->bezierOffsets[1].z, 0.8f);

    pSub->miscVec1.x *= pWeapon->miscF2;
    pSub->miscVec2.x *= pWeapon->miscF2;
    pSub->miscVec2.y *= pWeapon->miscF2;
    pSub->miscVec1.y *= pWeapon->miscF2;

    pSub->pVeffect[0] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[0].pVeffectRes, pSub, &gPosOffset, &norm,
            VEFFECT_PARENT_WEAPONSUB, NULL, 0);
    Mat33_Copy(&pSub->pVeffect[0]->mat, &pSub->mat);
    norm.x = 1.0f;
    norm.y = 1.0f;
    norm.z = 0.0f;
    WeaponBuildMat(&tempMat, &norm);
    Mat33_Mul(&pSub->pVeffect[0]->mat, &tempMat, &pSub->pVeffect[0]->mat);
    pSub->pVeffect[0]->stopMode = 1;
    Vec3_Copy(&pSub->pVeffect[0]->pos, &pSub->pos);

    pSub->pVeffect[2] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, pSub, &gPosOffset, &norm,
            VEFFECT_PARENT_WEAPONSUB, NULL, 0);
    Mat33_Copy(&pSub->pVeffect[2]->mat, &pSub->mat);
    norm.x = 1.0f;
    norm.y = 1.0f;
    norm.z = 0.0f;
    WeaponBuildMat(&tempMat, &norm);
    Mat33_Mul(&pSub->pVeffect[2]->mat, &tempMat, &pSub->pVeffect[2]->mat);
    pSub->pVeffect[2]->stopMode = 1;
    Vec3_Copy(&pSub->pVeffect[2]->pos, &pSub->pos);

    pSub->pVeffect[3] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[3].pVeffectRes, pSub, &gPosOffset, &norm,
            VEFFECT_PARENT_WEAPONSUB, NULL, 0);
    Mat33_Copy(&pSub->pVeffect[3]->mat, &pSub->mat);
    norm.x = 1.0f;
    norm.y = 1.0f;
    norm.z = 0.0f;
    WeaponBuildMat(&tempMat, &norm);
    Mat33_Mul(&pSub->pVeffect[2]->mat, &tempMat, &pSub->pVeffect[3]->mat);    // BUG: into effect 2, not 3
    pSub->pVeffect[3]->stopMode = 1;
    Vec3_Copy(&pSub->pVeffect[3]->pos, &pSub->pos);

    pSub->pVeffect[1] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[1].pVeffectRes, pSub, NULL, &norm, VEFFECT_PARENT_WEAPONSUB, NULL,
            0);

    SoundWeaponSubSetupRocket(pSub);

    Mat33_Copy(&pSub->matRender, &pWeapon->mat);
}

/*
================
WeaponSubControlHeatseek

Moves a heatseeking rocket along its curve. It explodes at the end, or where it hits something on the way
================
*/
void WeaponSubControlHeatseek(sWeaponSub *pSub, u32 time)
{
    sVec3 pos;
    sVec3 cp1;
    sVec3 cp2;
    sVec3 delta;
    sWeapon *pWeapon = pSub->pOwner;
    sVec3 norm = { 0.0f, 1.0f, 0.0f };    // unused in the original as well
    s32 colScenery;
    sWeaponLev_Instance *pTurret;
    sCycle *pTargetCycle;
    sObject *pObject;

    if (pSub->velLocal.x < 2.4f) {
        pSub->velLocal.x += 2.4f / 10.0f;
        pSub->velLocal.y = pWeapon->miscF * pSub->velLocal.x;
    }

    // the curve moves with the target: it starts at vel, as far from the target as the bike was when it fired
    Vec3_Sub(&pSub->vel, pSub->pTargetPos, &pSub->acc);
    Vec3_MulMatTransp(&pos, &pSub->acc, &pWeapon->mat);

    cp1.z = pos.z * pSub->miscVec1.z;
    cp1.x = pos.x * pSub->miscVec1.z + pSub->miscVec1.x;
    cp1.y = pos.y * pSub->miscVec1.z + pSub->miscVec1.y;
    Vec3_MulMat(&cp1, &cp1, &pWeapon->mat);
    Vec3_Add(&cp1, &cp1, &pSub->vel);

    cp2.z = pos.z * pSub->miscVec2.z;
    cp2.x = pos.x * pSub->miscVec2.z + pSub->miscVec2.x;
    cp2.y = pos.y * pSub->miscVec2.z + pSub->miscVec2.y;
    Vec3_MulMat(&cp2, &cp2, &pWeapon->mat);
    Vec3_Add(&cp2, &cp2, &pSub->vel);

    WeaponSubBezierCubic(&pSub->pos, &pSub->vel, pSub->pTargetPos, &cp1, &cp2, pSub->miscF2);
    pSub->miscF2 += pSub->velLocal.y;

    Vec3_Sub(&delta, &pSub->posOld, &pSub->pos);
    pSub->speed = Vec3_Len(&delta);

    SoundWeaponSubMoveRocket(pSub);

    Vec3_Copy(&pSub->posOld, &pSub->pos);

    colScenery = DestructColTemp(&pSub->pos);

    pTurret = WeaponInstanceColTemp(&pSub->pos);

    pTargetCycle = WeaponCycleColTemp(&pSub->pos, pSub->owner);

    pObject = ObjectColTemp(&pSub->pos);

    if (colScenery != -1) {
        sCycle *pOwner = CycleGetCycle(pSub->owner);
        sVec3 norm = { 0.0f, 1.0f, 0.0f };

        SoundWeaponSubTerminateRocket(pSub);
        pSub->sfxHandle = -1;

        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[4].pVeffectRes, NULL, &pSub->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);

        DestructDamageReceive(colScenery, pSub->pSubRes->damage, pOwner->items.quad, pSub->owner);

        WeaponSubRemove(pSub);
        return;
    }

    if (pTurret) {
        sVec3 norm = { 0.0f, 1.0f, 0.0f };

        SoundWeaponSubTerminateRocket(pSub);
        pSub->sfxHandle = -1;

        VeffectAdd((u32) pTurret->pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &pTurret->pWeapon->pos, &norm, VEFFECT_PARENT_POS, NULL,
                0);
        WeaponRemove(&pTurret->pWeapon, time, 1);
        pTurret->pWeapon = NULL;

        // BUG: the rocket isn't removed
        return;
    }

    if (pTargetCycle) {
        sCycle *pOwner = CycleGetCycle(pSub->owner);
        sVec3 norm = { 0.0f, 1.0f, 0.0f };

        SoundWeaponSubTerminateRocket(pSub);
        pSub->sfxHandle = -1;

        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[5].pVeffectRes, NULL, &pSub->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);

        CycleDamageReceive(pTargetCycle, pSub->pSubRes->damage, pOwner->items.quad, pSub->owner, pSub->ownerType, NULL);

        WeaponSubRemove(pSub);
        return;
    }

    if (pObject) {
        if (pObject->pRes->type < OBJECT_OILPATCH || pObject->pRes->target) {
            sVec3 norm = { 0.0f, 1.0f, 0.0f };

            SoundWeaponSubTerminateRocket(pSub);
            pSub->sfxHandle = -1;

            // BUG: effect 2 is a part of the rocket, the explosions are 4 and 5
            VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &pSub->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);

            ObjectDamageReceive(pObject, (int) pSub->pSubRes->damage);

            WeaponSubRemove(pSub);
            return;
        }

        if (pObject->pRes->type == OBJECT_OILCOL) {
            ObjectDamageReceive(pObject, (int) pSub->pSubRes->damage);
        }
    }

    // the end of the curve
    if (pSub->miscF2 >= 1.0f) {
        sVec3 norm = { 0.0f, 1.0f, 0.0f };

        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[5].pVeffectRes, NULL, &pSub->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
        SoundWeaponSubTerminateRocket(pSub);
        WeaponSubRemove(pSub);
    }
}

/*
================
WeaponSubSetupRail

Sets up a beam in front of the bike
================
*/
void WeaponSubSetupRail(sWeaponSub *pSub, u32 time)
{
    Vec3_Set(&pSub->acc, 0.0f, 0.0f, 0.02f);
}

/*
================
WeaponSubControlRail

Keeps the beam in front of the bike, and makes it longer
================
*/
void WeaponSubControlRail(sWeaponSub *pSub, u32 time)
{
    sWeapon *pWeapon = pSub->pOwner;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 moveAlong = { 0.0f, 0.0f, 0.02f };
    sVec3 tempPos = { 0.0f, 0.0f, 1.0f };

    Vec3_Copy(&pSub->pos, &pOwner->pos);
    Vec3_MulMat(&tempPos, &tempPos, &pOwner->mat);
    Vec3_Add(&pSub->pos, &pSub->pos, &tempPos);

    Vec3_Copy(&pSub->posOld, &pSub->pos);

    Mat33_Copy(&pSub->mat, &pOwner->mat);
    Vec3_Add(&pSub->acc, &pSub->acc, &moveAlong);
    Vec3_MulMat(&pSub->norm, &pSub->acc, &pSub->mat);
    Vec3_Add(&pSub->norm, &pSub->norm, &pSub->pos);
    VeffectOffsetModify(pSub->pVeffect[0], &pSub->norm, 0);
}

/*
================
WeaponSubSetupBomb

Throws one of the two, three or four bombs of a weapon
================
*/
void WeaponSubSetupBomb(sWeaponSub *pSub, u32 time)
{
    sVec3 norm = { 0.0f, 1.0f, 0.0f };
    sMat33 matt;
    sWeapon *pWeapon = pSub->pOwner;
    sWeaponResBomb *pRes = (sWeaponResBomb *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 angle;
    sVec3 localVel;

    pSub->misc = 0;
    pSub->miscF = pRes->localGravity;
    pSub->number = pWeapon->misc;
    pSub->miscF2 = 0.0f;
    pSub->trackAdjust = 0.0f;
    pSub->miscVec1.x = 0.0f;

    Vec3_Copy(&pSub->vel, &pSub->pSubRes->subacc);

    // fan the two, three or four bombs out
    switch (pWeapon->type) {
    case WEAPON_BOMB1:
        angle = pSub->number * 0x300 - 0x180;
        break;
    case WEAPON_BOMB2:
        angle = pSub->number * 0x300 - 0x300;
        break;
    case WEAPON_BOMB3:
        angle = pSub->number * 0x300 - 0x480;
        break;
    }

    Mat33_SetRotXYZ(&matt, 0, angle, 0);
    Vec3_MulMat(&pSub->velLocal, &pSub->vel, &matt);

    Vec3_Copy(&localVel, &pSub->velLocal);
    localVel.z += pOwner->physics.speed;
    Vec3_MulMat(&pSub->vel, &localVel, &pWeapon->mat);

    Mat33_Copy(&pSub->mat, &pWeapon->mat);

    // it tumbles
    pSub->whichMat = 1;
    Mat33_SetRotXYZ(&pSub->matRender, RandomGetNDRange2(0, 0x4000), RandomGetNDRange2(0, 0x4000),
            RandomGetNDRange2(0, 0x4000));
    pSub->acc.x = RandomGetNDRange2(0, 1600) - 800;
    pSub->acc.y = RandomGetNDRange2(0, 1600) - 800;
    pSub->acc.z = RandomGetNDRange2(0, 1600) - 800;

    pSub->pVeffect[0] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[0].pVeffectRes, pSub, NULL, &norm, VEFFECT_PARENT_WEAPONSUB, NULL,
            0);
}

/*
================
WeaponSubControlBomb

Moves a bomb until it hits something. On the ground it explodes, and for a second hurts all who are near. misc is 0 in the air
and 1 after that
================
*/
void WeaponSubControlBomb(sWeaponSub *pSub, u32 time)
{
    sCycle *pOwner = CycleGetCycle(pSub->owner);
    bool pCol;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;
    s32 colScenery;
    sWeaponLev_Instance *pTurret;
    sObject *pObject;

    if (pSub->misc == 0) {
        sVec3 localVel;
        sMat33 rotMat;
        sWeaponSubRes2 *pVeffectRes = &pSub->pSubRes->pVeffectRes->veffect[1];
        sVec3 newNorm = { 0.0f, 1.0f, 0.0f };

        Mat33_SetRotXYZ(&rotMat, pSub->acc.x, pSub->acc.y, pSub->acc.z);
        Mat33_Mul(&pSub->matRender, &pSub->matRender, &rotMat);

        Vec3_Copy(&pSub->posOld, &pSub->pos);

        pSub->velLocal.y -= pSub->miscF;

        Vec3_Copy(&localVel, &pSub->velLocal);
        localVel.z += pOwner->physics.speed;

        // it flies further while the bomb button is held
        if (pOwner) {
            if (pOwner->items.pPrimary) {
                if (pOwner->items.pPrimary->pWeapon) {
                    if (pOwner->items.pPrimary->pWeapon->type >= WEAPON_BOMB1 && pOwner->items.pPrimary->pWeapon->type <= WEAPON_BOMB3) {
                        if (pOwner->items.pPrimary->pWeapon->misc2 == 0) {
                            localVel.z += pSub->velLocal.z;
                        }
                    }
                }
            }
        }

        Vec3_MulMat(&pSub->vel, &localVel, &pSub->mat);
        Vec3_Add(&pSub->pos, &pSub->pos, &pSub->vel);

        pCol = XG4ColRayCast(&pSub->posOld, &pSub->pos, &colPoi, &colNorm, &colMtl);

        colScenery = DestructColTemp(&pSub->pos);

        pTurret = WeaponInstanceColTemp(&pSub->pos);

        pObject = ObjectColTemp(&pSub->pos);

        if (colScenery != -1) {
            Vec3_MulMat(&newNorm, &newNorm, &pSub->mat);
            VeffectAdd((u32) pVeffectRes->pVeffectRes, NULL, &pSub->pos, &newNorm, VEFFECT_PARENT_POS, NULL, 0);
            SoundPlayExplosionMortar(&pSub->pos);
            DestructDamageReceive(colScenery, pSub->pSubRes->damage * 4.0f, pOwner->items.quad, pSub->owner);
            WeaponSubRemove(pSub);
            return;
        }

        if (pObject) {
            if (pObject->pRes->type < OBJECT_OILPATCH || pObject->pRes->target) {
                Vec3_MulMat(&newNorm, &newNorm, &pSub->mat);
                VeffectAdd((u32) pVeffectRes->pVeffectRes, NULL, &pSub->pos, &newNorm, VEFFECT_PARENT_POS, NULL, 0);
                SoundPlayExplosionMortar(&pSub->pos);
                ObjectDamageReceive(pObject, (int) pSub->pSubRes->damage);
                WeaponSubRemove(pSub);
                return;
            }
        }

        if (pTurret) {
            sVec3 norm = { 0.0f, 1.0f, 0.0f };

            Vec3_MulMat(&newNorm, &newNorm, &pSub->mat);
            VeffectAdd((u32) pVeffectRes->pVeffectRes, NULL, &pSub->pos, &newNorm, VEFFECT_PARENT_POS, NULL, 0);
            SoundPlayExplosionMortar(&pSub->pos);
            VeffectAdd((u32) pTurret->pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &pTurret->pWeapon->pos, &norm, VEFFECT_PARENT_POS,
                    NULL, 0);
            WeaponRemove(&pTurret->pWeapon, time, 1);
            pTurret->pWeapon = NULL;
            WeaponSubRemove(pSub);
            return;
        }

        if (pCol) {
            sWeaponSubRes2 *pVeffectRes = &pSub->pSubRes->pVeffectRes->veffect[1];
            sVec3 nullPos = { 0.0f };    // unused in the original as well

            pSub->misc = 1;

            // only the blast is left
            pSub->xmdRender = 0;

            VeffectRemove(pSub->pVeffect[0]);
            pSub->pVeffect[0] = NULL;

            Vec3_MulMat(&newNorm, &newNorm, &pSub->mat);
            VeffectAdd((u32) pVeffectRes->pVeffectRes, NULL, &colPoi, &newNorm, VEFFECT_PARENT_POS, NULL, 0);
            if (pSub->pSubRes->pVeffectRes->num > 2) {
                VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, NULL, &colPoi, &colNorm, VEFFECT_PARENT_POS, NULL,
                        0);
            }

            SoundPlayExplosionMortar(&colPoi);

            pSub->timeToDie = time + 1000;
        }
    }

    if (pSub->misc == 1) {
        u32 ct;
        sObject *pObject;
        sVec3 delta;
        f32 dist;

        pObject = gObjectVar.pObjectListStart;

        while (pObject) {
            Vec3_Sub(&delta, &pObject->pos, &pSub->pos);
            dist = Vec3_Len(&delta);

            if (dist < pSub->pSubRes->miscF) {
                dist = pSub->pSubRes->damage - pSub->pSubRes->damage * dist / pSub->pSubRes->miscF;
                ObjectDamageReceive(pObject, (int) dist);
            }
            pObject = pObject->pNext;
        }

        for (ct = 0; ct < CycleGetNumCycles(); ct++) {
            sCycle *pCycle = CycleGetCycle(ct);
            sVec3 delta;
            f32 dist;

            if (ct == pSub->owner) {
                continue;
            }

            if (pCycle->status.alive) {
                continue;
            }

            Vec3_Sub(&delta, &pCycle->pos, &pSub->pos);
            dist = Vec3_Len(&delta);

            if (dist < pSub->pSubRes->miscF) {
                if (pSub->ownerType != WEAPON_BOMB1) {
                    sVec3 forceVec;

                    Vec3_NormCopy(&forceVec, &delta);
                    Vec3_Scale(&forceVec, (pSub->pSubRes->miscF - dist) * 0.02f);
                    PhysicsApplyDirectForce(&pCycle->physics, &forceVec);
                }

                dist = pSub->pSubRes->damage - pSub->pSubRes->damage * dist / pSub->pSubRes->miscF;
                CycleDamageReceive(pCycle, dist, pOwner->items.quad, pSub->owner, pSub->ownerType, NULL);
            }
        }
    }
}

/*
================
WeaponSubSetupRapier

Sets up one of the two blades
================
*/
void WeaponSubSetupRapier(sWeaponSub *pSub, u32 time)
{
    sWeapon *pWeapon = pSub->pOwner;
    sWeaponResRapier *pRes = (sWeaponResRapier *) pWeapon->pRes;

    pSub->number = pWeapon->misc;
    pSub->miscF = time + 5000;

    Vec3_MulMat(&pSub->norm, &pRes->norms[pSub->number], &pWeapon->mat);

    pSub->pVeffect[0] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[0].pVeffectRes, pSub, NULL, &pSub->norm, VEFFECT_PARENT_WEAPONSUB,
            NULL, VEFFECT_FLAG_FEWER_FAR);

    ParticleSystemBuildMat(&pSub->pVeffect[0]->mat, &pSub->norm);

    pSub->pVeffect[0]->parentMatrix = 0;
}

/*
================
Intersect_Lines

Where two lines cross
================
*/
void Intersect_Lines(sVec2 *pColPoi, sVec2 *pLine1Start, sVec2 *pLine1End, sVec2 *pLine2Start, sVec2 *pLine2End)
{
    f32 c1;
    f32 c2;
    f32 det_inv;
    f32 m1;
    f32 m2;

    // the slopes; a vertical line gets a very steep one
    if (pLine1End->x - pLine1Start->x != 0.0f) {
        m1 = (pLine1End->y - pLine1Start->y) / (pLine1End->x - pLine1Start->x);
    } else {
        m1 = 1e10f;
    }

    if (pLine2End->x - pLine2Start->x != 0.0f) {
        m2 = (pLine2End->y - pLine2Start->y) / (pLine2End->x - pLine2Start->x);
    } else {
        m2 = 1e10f;
    }

    c1 = pLine1Start->y - m1 * pLine1Start->x;
    c2 = pLine2Start->y - m2 * pLine2Start->x;

    det_inv = 1.0f / (m2 - m1);

    pColPoi->x = (c1 - c2) * det_inv;
    pColPoi->y = (m2 * c1 - m1 * c2) * det_inv;
}

/*
================
WeaponSubControlRapier

Keeps a blade at the side of the bike, and cuts what it touches: a bike or a wall
================
*/
void WeaponSubControlRapier(sWeaponSub *pSub, u32 time)
{
    sWeapon *pWeapon = pSub->pOwner;
    sWeaponResRapier *pRes = (sWeaponResRapier *) pWeapon->pRes;
    sVec3 offset;
    sVec3 offset2;
    bool pCol;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;
    sCycle *pTargetCycle = NULL;
    f32 beamLen;
    u32 ct;
    sCycle *pOwner = CycleGetCycle(pSub->owner);

    Vec3_Copy(&pSub->posOld, &pSub->pos);

    Vec3_MulMat(&offset, &pRes->gunOffset[CycleGetModel(pOwner)][pSub->number], &pWeapon->mat);
    Vec3_Add(&pSub->pos, &pWeapon->pos, &offset);

    Vec3_MulMat(&pSub->norm, &pRes->norms[pSub->number], &pWeapon->mat);

    WeaponBuildMat(&pSub->mat, &pSub->norm);

    Vec3_Copy(&pSub->pVeffect[0]->pos, &pSub->pos);
    Vec3_Copy(&pSub->pVeffect[0]->norm, &pSub->norm);
    Mat33_Copy(&pSub->pVeffect[0]->mat, &pSub->mat);

    // the blade: to one side or the other
    offset.y = 0.0f;
    offset.z = 0.0f;
    if (pSub->number == 0) {
        offset.x = -pRes->beamLength;
    } else {
        offset.x = pRes->beamLength;
    }

    Vec3_MulMat(&offset2, &offset, &pWeapon->mat);
    Vec3_Add(&offset, &offset2, &pSub->pos);

    pCol = XG4ColRayCast(&pSub->pos, &offset, &colPoi, &colNorm, &colMtl);

    pSub->pVeffect[0]->misc = 2.0f;

    for (ct = 0; ct < CycleGetNumCycles(); ct++) {
        sCycle *pTestCycle = CycleGetCycle(ct);
        sVec3 frontPos = { 0.0f, 0.0f, 0.65f };
        sVec3 rearPos = { 0.0f, 0.0f, -0.65f };
        sVec2 targetStart;
        sVec2 targetEnd;
        sVec2 bladeStart;
        sVec2 bladeEnd;
        sVec2 colPoi;

        if (pTestCycle->status.alive) {
            continue;
        }

        if (ct == pWeapon->owner) {
            continue;
        }

        Vec3_Sub(&offset, &pOwner->pos, &pTestCycle->pos);
        if (Vec3_Len(&offset) > 2.0f) {
            continue;
        }

        // the other bike as a line, as this bike sees it
        Vec3_MulMatTransp(&offset, &offset, &pOwner->mat);

        Vec3_MulMat(&frontPos, &frontPos, &pTestCycle->mat);
        Vec3_MulMat(&rearPos, &rearPos, &pTestCycle->mat);

        Vec3_Add(&frontPos, &frontPos, &pTestCycle->pos);
        Vec3_Add(&rearPos, &rearPos, &pTestCycle->pos);

        Vec3_Sub(&frontPos, &pOwner->pos, &frontPos);
        Vec3_Sub(&rearPos, &pOwner->pos, &rearPos);

        Vec3_MulMatTransp(&frontPos, &frontPos, &pOwner->mat);
        Vec3_MulMatTransp(&rearPos, &rearPos, &pOwner->mat);

        targetStart.x = frontPos.x;
        targetStart.y = frontPos.z;
        targetEnd.x = rearPos.x;
        targetEnd.y = rearPos.z;
        bladeStart.x = 0.0f;
        bladeStart.y = 0.0f;
        bladeEnd.y = 0.0f;

        if (pSub->number == 0) {
            bladeEnd.x = 2.0f;
            Intersect_Lines(&colPoi, &targetStart, &targetEnd, &bladeStart, &bladeEnd);
            if (colPoi.x < bladeEnd.x && offset.x > 0.0f) {
                pTargetCycle = pTestCycle;
            }
        } else {
            bladeEnd.x = -2.0f;
            Intersect_Lines(&colPoi, &targetStart, &targetEnd, &bladeStart, &bladeEnd);
            if (colPoi.x > bladeEnd.x && offset.x < 0.0f) {
                pTargetCycle = pTestCycle;
            }
        }
    }

    if (pTargetCycle) {
        sVec3 sparksPos = { 0.0f, 0.0f, 1.0f };

        // the blade ends at the bike
        beamLen = fabsf(offset.x);
        pSub->pVeffect[0]->misc = beamLen - 0.7f;

        Vec3_Scale(&sparksPos, pSub->pVeffect[0]->misc);

        if (!pSub->pVeffect[2]) {
            pSub->pVeffect[2] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[3].pVeffectRes, pSub, &sparksPos,
                    &pSub->norm, VEFFECT_PARENT_WEAPONSUB, NULL, VEFFECT_FLAG_FEWER_FAR | VEFFECT_FLAG_KEEP_POINTER);
        } else {
            Vec3_Copy(&pSub->pVeffect[2]->posOffset, &sparksPos);
        }

        CycleDamageReceive(pTargetCycle, pSub->pSubRes->damage, 0, pSub->owner, pSub->ownerType, NULL);
        return;
    }

    if (pCol) {
        Vec3_Copy(&pSub->miscVec2, &colPoi);

        // the blade ends at the wall
        Vec3_Sub(&offset, &pSub->pos, &colPoi);
        beamLen = Vec3_Len(&offset);
        pSub->pVeffect[0]->misc = beamLen;

        if (!pSub->pVeffect[2]) {
            pSub->pVeffect[2] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[2].pVeffectRes, &pSub->miscVec2,
                    &gPosOffset, &colNorm, VEFFECT_PARENT_POS, NULL, VEFFECT_FLAG_FEWER_FAR | VEFFECT_FLAG_KEEP_POINTER);
            SoundWeaponRapierCut(pWeapon);
        }
        WeaponSubRapierSlice(pSub, time, &colPoi, &colNorm, 1);
    } else {
        if (pSub->pVeffect[2]) {
            VeffectRemove(pSub->pVeffect[2]);
            pSub->pVeffect[2] = NULL;
            SoundWeaponRapierCutEnd(pWeapon);
        }
        WeaponSubRapierSlice(pSub, time, &colPoi, &colNorm, 0);
    }
}

/*
================
WeaponSubRapierSlice

Moves the cut that a blade leaves in a wall, or ends it with mode 0
================
*/
void WeaponSubRapierSlice(sWeaponSub *pSub, u32 time, sVec3 *pNewPos, sVec3 *pColNorm, s32 mode)
{
    if (mode == 0) {
        if (pSub->pVeffect[1]) {
            pSub->pVeffect[1] = NULL;
        }
        return;
    }

    if (!pSub->pVeffect[1]) {
        pSub->pVeffect[1] = VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[1].pVeffectRes, NULL, &gPosOffset,
                pColNorm, 3, NULL, VEFFECT_FLAG_FEWER_FAR);
        Vec3_Copy(&pSub->pVeffect[1]->pos, pNewPos);
        Vec3_Copy(&pSub->pVeffect[1]->norm, pColNorm);
    } else {
        Vec3_Copy(&pSub->pVeffect[1]->pos, pNewPos);
        Vec3_Copy(&pSub->pVeffect[1]->norm, pColNorm);
    }
}

/*
================
WeaponSubSetupMine

Throws one of the mines of a weapon, up from the bike
================
*/
void WeaponSubSetupMine(sWeaponSub *pSub, u32 time)
{
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sMat33 matt;
    sWeapon *pWeapon = pSub->pOwner;
    sWeaponResMines *pRes = (sWeaponResMines *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pSub->owner);
    s32 angle;

    Vec3_Copy(&pSub->velLocal, &pSub->pSubRes->subacc);
    Vec3_Set(&pSub->vel, 0.0f, 0.0f, 0.0f);
    Mat33_Copy(&pSub->mat, &pOwner->physics.baseMat);

    // fan the mines out
    angle = pRes->angleOfSpread / (pRes->coreData.numShots - 1) * 2;
    angle = angle * pWeapon->misc - pRes->angleOfSpread;
    Mat33_Rot(&matt, &norm, angle);
    Mat33_Mul(&pSub->mat, &matt, &pSub->mat);
    Vec3_MulMat(&pSub->velLocal, &pSub->velLocal, &matt);

    Vec3_Set(&pSub->miscVec2, 0.0f, pRes->gravity, 0.0f);
    Vec3_MulMat(&pSub->miscVec1, &pSub->miscVec2, &pOwner->physics.baseMat);

    pSub->miscF = pOwner->physics.speed;
    pSub->number = 0;
    pSub->misc = 2;

    {
        sSpotLightVfxRT *pSLRT = pSub->pVeffect[1]->pRunTime;

        Vec3_Copy(&pSLRT->vDirection, &pSub->miscVec1);
        Vec3_Normalise(&pSLRT->vDirection);
    }
}

/*
================
WeaponSubControlMine

Moves a mine, which explodes at a bike or when its time is over. misc is 2 while it still flies up with the bike, 0 while it
bounces along the track and 1 when it lies still
================
*/
void WeaponSubControlMine(sWeaponSub *pSub, u32 time)
{
    s32 col;
    sWeapon *pWeapon = pSub->pOwner;
    sCycle *pTargetCycle;
    u32 ct;

    // still over the bike
    if (pSub->misc == 2) {
        sCycle *pCycle = CycleGetCycle(pSub->owner);

        if (pSub->velLocal.y < 0.0f) {
            Vec3_MulMat(&pSub->vel, &pSub->velLocal, &pCycle->physics.baseMat);
            Vec3_MulMat(&pSub->miscVec1, &pSub->miscVec2, &pCycle->physics.baseMat);
            pSub->misc = 0;
        } else {
            Vec3_Add(&pSub->velLocal, &pSub->velLocal, &pSub->miscVec2);
            Vec3_MulMat(&pSub->miscVec1, &pSub->velLocal, &pCycle->physics.baseMat);
            Vec3_Add(&pSub->vel, &pSub->vel, &pSub->miscVec1);
            Vec3_Add(&pSub->pos, &pCycle->pos, &pSub->vel);
        }
    }

    if (pSub->misc == 0) {
        sVec3 colPoi;
        sVec3 colNorm;
        int colMtl = 0;

        Vec3_Add(&pSub->vel, &pSub->vel, &pSub->miscVec1);
        Vec3_Add(&pSub->pos, &pSub->pos, &pSub->vel);

        if (XG4ColRayCast(&pSub->posOld, &pSub->pos, &colPoi, &colNorm, &colMtl)) {
            col = 1;

            WeaponReflectRayPoly(&pSub->vel, &colNorm);

            Vec3_Scale(&pSub->vel, pSub->pSubRes->subvel);
            Vec3_Copy(&pSub->pos, &colPoi);
            Vec3_ScaleAdd(&pSub->pos, &colNorm, 0.25f);
        } else {
            col = 0;
        }

        Vec3_Copy(&pSub->posOld, &pSub->pos);

        Mat33_SetRotX(&pSub->mat, (time - pSub->timeWhenStarted) * -128.0f);

        // it lies still after eight bounces
        if (pSub->number == 8) {
            pSub->misc = 1;

            Mat33_SetRotX(&pSub->mat, 0);
        }

        pSub->number += col;
    }

    pTargetCycle = WeaponCycleColTemp(&pSub->pos, pSub->owner);

    if (pTargetCycle || time - pSub->timeWhenStarted > 4750) {
        sVec3 vY = { 0.0f, 1.0f, 0.0f };

        Vec3_Copy(&vY, &pSub->miscVec1);
        Vec3_Normalise(&vY);

        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[3].pVeffectRes, NULL, &pSub->pos, &vY, VEFFECT_PARENT_POS, NULL, 0);
        VeffectAdd((u32) pSub->pSubRes->pVeffectRes->veffect[4].pVeffectRes, NULL, &pSub->pos, &vY, VEFFECT_PARENT_POS, NULL, 0);

        SoundPlayExplosionMines(&pSub->pos);

        if (pTargetCycle) {
            CycleDamageReceive(pTargetCycle, pSub->pSubRes->damage, 0, pSub->owner, pSub->ownerType, NULL);
        } else {
            sVec3 delta;

            for (ct = 0; ct < CycleGetNumCycles(); ct++) {
                if (ct == pWeapon->owner) {
                    continue;
                }

                pTargetCycle = CycleGetCycle(ct);

                if (pTargetCycle->status.alive) {
                    continue;
                }

                Vec3_Sub(&delta, &pTargetCycle->pos, &pSub->pos);

                if (Vec3_Len(&delta) < pSub->pSubRes->miscF) {
                    CycleDamageReceive(pTargetCycle, pSub->pSubRes->damage, 0, pSub->owner, pSub->ownerType, NULL);
                }
            }
        }

        WeaponSubRemove(pSub);
    }
}

/*
================
WeaponSubSetupRobo

Sets up one of the robohunter's robots
================
*/
void WeaponSubSetupRobo(sWeaponSub *pSub, u32 time)
{
    sWeapon *pWeapon = pSub->pOwner;

    Vec3_Set(&pSub->vel, 0.0f, 0.0f, 0.0f);

    pSub->miscF = 256.0f;

    pSub->trackAdjust = 0.0f;

    // when it may shoot again, when the next bullet of that comes, and how many bullets have come
    pSub->miscVec1.x = 0.0f;
    pSub->miscVec1.y = 0.0f;
    pSub->miscVec1.z = 0.0f;

    pSub->misc = -1;

    WeaponBuildMat(&pSub->mat, &pSub->norm);

    pSub->miscF2 = 0.0f;

    pSub->miscVec2.x = 0.0f;

    pSub->accelMode = 0;
    pSub->pTargetPos = NULL;

    pSub->number = pWeapon->misc;
}

/*
================
WeaponSubControlRobo

Moves a robot round the bike, and lets it shoot at the nearest other bike. trackAdjust says what it does: 0 it comes out of the
bike, 1 it looks for a target, 2 it shoots, 3 it goes back
================
*/
void WeaponSubControlRobo(sWeaponSub *pSub, u32 time)
{
    sWeapon *pWeapon = pSub->pOwner;
    sWeaponResRobohunter *pWeaponRes = NULL;
    sVec3 diff;
    u32 ct;
    sCycle *pCycle;
    f32 dist;
    f32 bestDist = -1.0f;
    s32 bestCycle = -1;
    sMat33 localMat;

    if (pWeapon) {
        pWeaponRes = (sWeaponResRobohunter *) pWeapon->pRes;
    }

    // it looks where it moves, on its path round the bike
    Vec3_Sub(&diff, &pSub->velLocal, &pSub->posOld);
    Vec3_Normalise(&diff);
    WeaponBuildMat(&localMat, &diff);
    Mat33_Mul(&pSub->mat, &localMat, &pWeapon->mat);

    Vec3_Copy(&pSub->posOld, &pSub->velLocal);

    // the weapon is over: back into the bike, one after the other
    if (pSub->autonomous == WEAPONSUB_CONTROL_AUTONOMOUS) {
        sVec3 cp1;
        sVec3 cp2;

        if (pSub->accelMode == 0) {
            pSub->accelMode = 3;
            Vec3_Copy(&pSub->miscVec1, &pSub->velLocal);
            pSub->miscF2 = 0.0f;
            pSub->trackAdjust = 3.0f;

            pSub->timeWhenStarted = time + pSub->number * 500;
        }

        if (time > pSub->timeWhenStarted) {
            sVec3 weaponPos;
            sCycle *pParent = CycleGetCycle(pSub->misc);
            sWeapon *pWeapon = pSub->pOwner;

            pWeaponRes = (sWeaponResRobohunter *) pSub->pTargetPos;

            cp1.z = pSub->vel.z * pWeaponRes->gunOffset[4].z;
            cp1.x = pSub->vel.x + pWeaponRes->gunOffset[4].x;
            cp1.y = pSub->vel.y + pWeaponRes->gunOffset[4].y;

            cp2.z = pSub->vel.z * pWeaponRes->gunOffset[3].z;
            cp2.x = pSub->vel.x + pWeaponRes->gunOffset[3].x;
            cp2.y = pSub->vel.y + pWeaponRes->gunOffset[3].y;

            WeaponSubBezierCubic(&pSub->velLocal, &pSub->miscVec1, &pWeaponRes->gunOffset[1], &cp1, &cp2, pSub->miscF2);
            pSub->miscF2 += 0.01f;

            if (pSub->miscF2 >= 1.0f) {
                pWeapon->misc--;

                WeaponSubRemove(pSub);
                return;
            }

            Vec3_MulMat(&weaponPos, &pWeaponRes->gunOffset[0], &pParent->mat);
            Vec3_Add(&weaponPos, &pParent->pos, &weaponPos);

            Vec3_MulMat(&pSub->vel, &pSub->velLocal, &pParent->mat);
            Vec3_Add(&pSub->pos, &weaponPos, &pSub->vel);
            return;
        } else {
            Vec3_Copy(&pSub->miscVec1, &pSub->velLocal);
        }
    }

    // out of the bike
    if (pSub->trackAdjust == 0.0f) {
        sVec3 cp1;
        sVec3 cp2;

        cp1.z = pSub->vel.z * pWeaponRes->gunOffset[3].z;
        cp1.x = pSub->vel.x + pWeaponRes->gunOffset[3].x;
        cp1.y = pSub->vel.y + pWeaponRes->gunOffset[3].y;

        cp2.z = pSub->vel.z * pWeaponRes->gunOffset[4].z;
        cp2.x = pSub->vel.x + pWeaponRes->gunOffset[4].x;
        cp2.y = pSub->vel.y + pWeaponRes->gunOffset[4].y;

        WeaponSubBezierCubic(&pSub->velLocal, &pWeaponRes->gunOffset[1], &pWeaponRes->gunOffset[2], &cp1, &cp2,
                pSub->miscF2);
        pSub->miscF2 += 0.01f;

        if (pSub->miscF2 >= 1.0f) {
            pSub->trackAdjust = 1.0f;

            pSub->miscVec1.x = time + pWeaponRes->rate;
            pSub->miscVec1.y = time + pWeaponRes->rateShots;
        }

        Vec3_MulMat(&pSub->vel, &pSub->velLocal, &pWeapon->mat);
        Vec3_Add(&pSub->pos, &pWeapon->pos, &pSub->vel);
    }

    // round the bike
    if (pSub->trackAdjust == 1.0f || pSub->trackAdjust == 2.0f || pSub->trackAdjust == 3.0f) {
        pSub->miscF += pSub->miscVec2.x;

        if (pSub->miscVec2.x < pSub->pSubRes->misc) {
            pSub->miscVec2.x += pWeaponRes->accel;
        }

        if (pSub->miscF > 1023.0f) {
            pSub->miscF -= 1023.0f;
        }

        pSub->velLocal.x = -gPSysClass.rotateTable[(int) pSub->miscF].y;
        pSub->velLocal.z = gPSysClass.rotateTable[(int) pSub->miscF].x;
        pSub->velLocal.y = 0.0f;
        Vec3_Scale(&pSub->velLocal, pSub->pSubRes->miscF);

        if (pSub->pOwner) {
            Vec3_MulMat(&pSub->vel, &pSub->velLocal, &pWeapon->mat);
            Vec3_Add(&pSub->pos, &pWeapon->pos, &pSub->vel);
        } else {
            sVec3 weaponPos;
            sCycle *pParent = CycleGetCycle(pSub->misc);

            pWeaponRes = (sWeaponResRobohunter *) pSub->pTargetPos;

            Vec3_MulMat(&weaponPos, &pWeaponRes->gunOffset[0], &pParent->mat);
            Vec3_Add(&weaponPos, &pParent->pos, &weaponPos);

            Vec3_MulMat(&pSub->vel, &pSub->velLocal, &pParent->mat);
            Vec3_Add(&pSub->pos, &weaponPos, &pSub->vel);
        }
    }

    // look for the nearest bike
    if (pSub->trackAdjust == 1.0f) {
        for (ct = 0; ct < CycleGetNumCycles(); ct++) {
            if (ct == pWeapon->owner) {
                continue;
            }

            pCycle = CycleGetCycle(ct);

            if (pCycle->status.alive) {
                continue;
            }

            Vec3_Sub(&diff, &pSub->pos, &pCycle->pos);
            dist = Vec3_Len(&diff);

            if (bestDist > 0.0f) {
                if (dist < bestDist) {
                    bestDist = dist;
                    bestCycle = ct;
                }
                continue;
            }

            bestDist = dist;
            bestCycle = ct;
        }

        if (bestDist >= 0.0f && bestDist < pWeaponRes->gunRange) {
            pSub->trackAdjust = 2.0f;
            pSub->misc = bestCycle;
        }
        return;
    }

    // shoot at it
    if (pSub->trackAdjust == 2.0f) {
        if (time > pSub->miscVec1.x) {
            if (pSub->miscVec1.z < pWeaponRes->shots && time > pSub->miscVec1.y) {
                sWeaponSub *pSubBullet;
                sWeaponSubRes *pSubBulletRes = pWeaponRes->pSubBulletRes;
                sVec3 posOffset = { 0.0f };

                // BUG: without a parent the owner of the bullet is 0, so bike 0 gets the credit for what it hits
                pSubBullet = WeaponSubAdd(NULL, pSubBulletRes, NULL, &posOffset, time);
                pSub->miscVec1.z++;

                pSubBullet->misc = pSub->misc;
                Vec3_Copy(&pSubBullet->pos, &pSub->pos);
                Vec3_Copy(&pSubBullet->posOld, &pSub->pos);

                if (pSubBullet->pVeffect[0]) {
                    Vec3_Copy(&pSubBullet->pVeffect[0]->parentPosOld, &pSubBullet->pos);
                }

                if (pSub->miscVec1.z == pWeaponRes->shots) {
                    pSub->miscVec1.x = time + pWeaponRes->rate;
                    pSub->miscVec1.z = 0.0f;
                    pSub->trackAdjust = 1.0f;
                } else {
                    pSub->miscVec1.y = time + pWeaponRes->rateShots;
                }
            }
        }
    }
}

/*
================
WeaponSubSetupRoboBullet

Lets a robot's bullet start at rest
================
*/
void WeaponSubSetupRoboBullet(sWeaponSub *pSub, u32 time)
{
    sCycle *pCycle = CycleGetCycle(pSub->owner);

    Vec3_Set(&pSub->velLocal, 0.0f, 0.0f, 0.0f);

    pSub->miscF = pCycle->physics.speed;

    Vec3_Copy(&pSub->posOld, &pSub->pos);
}

/*
================
WeaponSubControlRoboBullet

Moves a robot's bullet, which follows its target
================
*/
void WeaponSubControlRoboBullet(sWeaponSub *pSub, u32 time)
{
    sVec3 diff;
    bool pCol = false;
    sVec3 colPoi = { 0.0f, 0.5f, 0.0f };
    sVec3 colNorm;
    int colMtl;
    sCycle *pTarget;
    sVec3 velLocal;

    pTarget = CycleGetCycle(pSub->misc);

    if (pSub->accelMode == 0) {
        Vec3_Add(&pSub->velLocal, &pSub->velLocal, &pSub->pSubRes->subacc);
        if (Vec3_Len(&pSub->velLocal) > pSub->pSubRes->subvel) {
            pSub->accelMode = 1;
        }
    }

    Vec3_Copy(&velLocal, &pSub->velLocal);
    velLocal.z += pSub->miscF;

    // half a metre above the middle of the bike
    Vec3_MulMat(&colPoi, &colPoi, &pTarget->mat);
    Vec3_Add(&colPoi, &colPoi, &pTarget->pos);
    Vec3_Sub(&diff, &colPoi, &pSub->pos);

    if (Vec3_Len(&diff) < 1.0f) {
        CycleDamageReceive(pTarget, pSub->pSubRes->damage, 0, pSub->owner, pSub->ownerType, NULL);
        WeaponSubRemove(pSub);
        return;
    }

    Vec3_Normalise(&diff);
    WeaponBuildMat(&pSub->mat, &diff);

    Vec3_MulMat(&pSub->vel, &velLocal, &pSub->mat);
    Vec3_Add(&pSub->pos, &pSub->pos, &pSub->vel);

    pCol = XG4ColRayCast(&pSub->posOld, &pSub->pos, &colPoi, &colNorm, &colMtl);

    Vec3_Copy(&pSub->posOld, &pSub->pos);

    if (pCol) {
        sVec3 raise;

        // raise isn't used
        Vec3_ScaleCopy(&raise, &colNorm, 0.01f);
        Vec3_Add(&raise, &colPoi, &raise);

        WeaponSubRemove(pSub);
    }
}

/*
================
WeaponSubControlHandover

Makes a list of projectiles autonomous: they no longer end with their weapon
================
*/
void WeaponSubControlHandover(sWeaponSub *pSub, u32 time)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;

    if (!pSub) {
        return;
    }

    if (pWeaponSubVars->pAutonomousListEnd) {
        pWeaponSubVars->pAutonomousListEnd->pNext = pSub;
        pSub->pPrev = pWeaponSubVars->pAutonomousListEnd;
    } else {
        pWeaponSubVars->pAutonomousListEnd = pSub;
        pWeaponSubVars->pAutonomousListStart = pSub;
    }

    while (pSub) {
        sWeapon *pParent;

        pParent = pSub->pOwner;
        pParent->subNumberSpawned--;
        pParent->subNumberSpawnedTotal--;
        if (pParent->subNumberSpawned == 0) {
            pParent->pWeaponSubStart = NULL;
            pParent->pWeaponSubEnd = NULL;
        }

        pSub->autonomous = WEAPONSUB_CONTROL_AUTONOMOUS;
        pWeaponSubVars->autonomousCount++;

        if (!pSub->pNext) {
            pWeaponSubVars->pAutonomousListEnd = pSub;
        }
        pSub = pSub->pNext;
    }
}

/*
================
WeaponSubControlAutonomous

Moves the autonomous projectiles
================
*/
void WeaponSubControlAutonomous(u32 time)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;
    sWeaponSub *pSub = pWeaponSubVars->pAutonomousListStart;

    if (pSub) {
        WeaponSubControl(pSub, time);
    }
}

/*
================
WeaponSubRenderAutonomous

Draws the models of the autonomous projectiles
================
*/
void WeaponSubRenderAutonomous(void)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;
    sWeaponSub *pSub = pWeaponSubVars->pAutonomousListStart;

    while (pSub) {
        if (pSub->pXMD && pSub->xmdRender) {
            WorldRenderInsertSortObject(pSub, WeaponSubRenderXMD, &pSub->pos);
        }
        pSub = pSub->pNext;
    }
}

/*
================
WeaponSubRemove

Removes a projectile with its effects and its sound. An effect with stopMode 1 ends by itself
================
*/
void WeaponSubRemove(sWeaponSub *pSub)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;
    s32 ct;

    if (pSub->pSubRes->pVeffectRes) {
        for (ct = 0; ct < 6; ct++) {
            if (pSub->pVeffect[ct]) {
                if (pSub->pVeffect[ct]->stopMode == 1) {
                    pSub->pVeffect[ct]->stopMode = 2;
                    pSub->pVeffect[ct]->pParent = NULL;
                } else {
                    VeffectRemove(pSub->pVeffect[ct]);
                    pSub->pVeffect[ct] = NULL;
                }
            }
        }

        if (pSub->sfxHandle != -1) {
            SndStop(pSub->sfxHandle);
            SndDestroySource(pSub->sfxHandle, SND_DESTROY_NOW);
            pSub->sfxHandle = -1;
        }
    }

    if (pSub->owner != -1) {
        if (pSub->type != WEAPON_LEV_GUNTURRET) {
            sCycle *pCycle = CycleGetCycle(pSub->owner);

            if (pCycle) {
                if (pCycle->pPlayer->playerType == PLAYER_AI) {
                    gWeaponSubVar.costTotal -= WeaponSubGetCost(pSub->pSubRes->type);
                }
            }
        }
    }

    WeaponSubListRemove(pSub, pSub->pOwner);
    MemFragDelete(pWeaponSubVars->pSubPool, pSub);
}

/*
================
WeaponSubListInsert

Puts a projectile at the end of its weapon's list, or of the autonomous ones
================
*/
void WeaponSubListInsert(sWeaponSub *pWeaponSub, sWeapon *pParent)
{
    if (pParent) {
        if (!pParent->pWeaponSubStart) {
            pParent->pWeaponSubStart = pWeaponSub;
            pParent->pWeaponSubEnd = pWeaponSub;
            pWeaponSub->pNext = NULL;
            pWeaponSub->pPrev = NULL;
        } else {
            pParent->pWeaponSubEnd->pNext = pWeaponSub;

            pWeaponSub->pPrev = pParent->pWeaponSubEnd;

            pParent->pWeaponSubEnd = pWeaponSub;
            pWeaponSub->pNext = NULL;
        }

        pParent->subNumberSpawned++;
        pParent->subNumberSpawnedTotal++;
    } else {
        sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;

        if (!pWeaponSubVars->pAutonomousListStart) {
            pWeaponSubVars->pAutonomousListStart = pWeaponSub;
            pWeaponSubVars->pAutonomousListEnd = pWeaponSub;
            pWeaponSub->pNext = NULL;
            pWeaponSub->pPrev = NULL;
        } else {
            pWeaponSubVars->pAutonomousListEnd->pNext = pWeaponSub;
            pWeaponSub->pPrev = pWeaponSubVars->pAutonomousListEnd;
            pWeaponSubVars->pAutonomousListEnd = pWeaponSub;
            pWeaponSub->pNext = NULL;
        }

        pWeaponSubVars->autonomousCount++;
    }
}

/*
================
WeaponSubListRemove

Takes a projectile out of its list
================
*/
void WeaponSubListRemove(sWeaponSub *pWeaponSub, sWeapon *pParent)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;

    if (pWeaponSub->autonomous == WEAPONSUB_CONTROL_AUTONOMOUS) {
        if (!pWeaponSubVars->pAutonomousListStart->pNext && !pWeaponSubVars->pAutonomousListStart->pPrev) {
            pWeaponSubVars->pAutonomousListStart = NULL;
            pWeaponSubVars->pAutonomousListEnd = NULL;
        } else {
            if (pWeaponSub->pNext) {
                if (pWeaponSub->pPrev) {
                    pWeaponSub->pPrev->pNext = pWeaponSub->pNext;
                    pWeaponSub->pNext->pPrev = pWeaponSub->pPrev;
                } else {
                    pWeaponSub->pNext->pPrev = NULL;
                    pWeaponSubVars->pAutonomousListStart = pWeaponSub->pNext;
                }
            } else {
                pWeaponSub->pPrev->pNext = NULL;
                pWeaponSubVars->pAutonomousListEnd = pWeaponSub->pPrev;
            }
        }
        pWeaponSubVars->autonomousCount--;

        return;
    }

    if (!pParent->pWeaponSubStart->pNext && !pParent->pWeaponSubStart->pPrev) {
        pParent->pWeaponSubStart = NULL;
        pParent->pWeaponSubEnd = NULL;
    } else {
        if (pWeaponSub->pNext) {
            if (pWeaponSub->pPrev) {
                pWeaponSub->pPrev->pNext = pWeaponSub->pNext;
                pWeaponSub->pNext->pPrev = pWeaponSub->pPrev;
            } else {
                pWeaponSub->pNext->pPrev = NULL;
                pParent->pWeaponSubStart = pWeaponSub->pNext;
            }
        } else {
            pWeaponSub->pPrev->pNext = NULL;
            pParent->pWeaponSubEnd = pWeaponSub->pPrev;
        }
    }

    pParent->subNumberSpawned--;
}

/*
================
WeaponSubLevelTerm

Removes all autonomous projectiles
================
*/
void WeaponSubLevelTerm(void)
{
    sWeaponSubClass *pWeaponSubVars = &gWeaponSubVar;

    while (pWeaponSubVars->pAutonomousListEnd) {
        WeaponSubRemove(pWeaponSubVars->pAutonomousListEnd);
    }
}

/*
================
WeaponSubTrackAdjust

Keeps a rocket at the height miscF over the track. Returns 1 if it did, 2 if the rocket has come down on material 35, and 3 if it
is to fly on without the track
================
*/
s32 WeaponSubTrackAdjust(sWeaponSub *pSub, sVec3 *pAdjust)
{
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;
    sVec3 rayEnd = { 0.0f };

    rayEnd.y = -10.0f;
    Vec3_MulMat(&rayEnd, &rayEnd, &pSub->mat);
    Vec3_Add(&rayEnd, &rayEnd, &pSub->pos);

    if (XG4ColRayCast(&pSub->pos, &rayEnd, &colPoi, &colNorm, &colMtl)) {
        f32 dist;
        sVec3 diff;

        Vec3_Sub(&diff, &pSub->pos, &colPoi);
        dist = Vec3_Len(&diff);

        if (dist > pSub->miscF) {
            pAdjust->y = -(dist - pSub->miscF);
        }

        if (dist < pSub->miscF) {
            pAdjust->y = pSub->miscF - dist;
        }

        if (colMtl == 35 && dist < 1.2f) {
            return 2;
        }

        if (colMtl == 35) {
            return 3;
        }

        if (dist > 3.0f) {
            return 3;
        }

        Vec3_Add(&pSub->velLocal, &pSub->velLocal, pAdjust);
        return 1;
    }

    return 3;
}

/*
================
WeaponSubLerp

The point between two points
================
*/
void WeaponSubLerp(sVec3 *pDest, sVec3 *pStart, sVec3 *pEnd, f32 point)
{
    pDest->x = pStart->x + (pEnd->x - pStart->x) * point;
    pDest->y = pStart->y + (pEnd->y - pStart->y) * point;
    pDest->z = pStart->z + (pEnd->z - pStart->z) * point;
}

/*
================
WeaponSubBezierCubic

The point of a cubic Bezier curve
================
*/
void WeaponSubBezierCubic(sVec3 *pDest, sVec3 *pStart, sVec3 *pEnd, sVec3 *pCP1, sVec3 *pCP2, f32 point)
{
    sVec3 ab;
    sVec3 bc;
    sVec3 cd;
    sVec3 abbc;
    sVec3 bccd;

    WeaponSubLerp(&ab, pStart, pCP1, point);
    WeaponSubLerp(&bc, pCP1, pCP2, point);
    WeaponSubLerp(&cd, pCP2, pEnd, point);
    WeaponSubLerp(&abbc, &ab, &bc, point);
    WeaponSubLerp(&bccd, &bc, &cd, point);
    WeaponSubLerp(pDest, &abbc, &bccd, point);
}

/*
================
WeaponSubDebug

Prints how many projectiles belong to a weapon, and how many are autonomous
================
*/
void WeaponSubDebug(void)
{
    s32 ct;
    s32 totalAlive = 0;
    sWeapon *pWeapon = gWeaponVar.pWeaponListStart;

    for (ct = 0; ct < gWeaponVar.weaponCount; ct++) {
        totalAlive += pWeapon->subNumberSpawned;
        pWeapon = pWeapon->pNext;
    }

    ConPrintf(2, 7, false, "NORM %d   AUTO %d", totalAlive, gWeaponSubVar.autonomousCount);
}

/*
================
WeaponSubOcolTemp

Whether a projectile is below the ground. With mode it bounces off it
================
*/
s32 WeaponSubOcolTemp(sWeaponSub *pWeapon, sVec3 *pGroundPos, s32 mode, f32 damp)
{
    if (pWeapon->pos.y < pGroundPos->y) {
        if (mode) {
            pWeapon->vel.y = -pWeapon->vel.y;

            if (pWeapon->vel.y < 0.0f) {
                pWeapon->vel.y = -pWeapon->vel.y;
            }

            pWeapon->vel.y *= damp;

            pWeapon->pos.y = pGroundPos->y;
        }

        return 1;
    }
    return 0;
}

/*
================
WeaponSubRandom

A random number from min to max
================
*/
static f32 WeaponSubRandom(f32 min, f32 max)
{
    u32 number;

    gPSysClass.seed = gPSysClass.seed * 1664525 + 1013904223;
    number = gPSysClass.seed ^ (gPSysClass.seed >> 10);
    number &= 0xFFFF;

    return min + (max - min) * (number / 65535.0f);
}

/*
================
WeaponSubDebugDisplay

Draws the three axes of a projectile
================
*/
void WeaponSubDebugDisplay(sWeaponSub *pSub)
{
    sVec3 dir[3];

    dir[0].x = 0.5f;
    dir[0].y = 0.0f;
    dir[0].z = 0.0f;

    dir[1].x = 0.0f;
    dir[1].y = 0.5f;
    dir[1].z = 0.0f;

    dir[2].x = 0.0f;
    dir[2].y = 0.0f;
    dir[2].z = 0.6f;

    Vec3_MulMat(&dir[0], &dir[0], &pSub->mat);
    Vec3_MulMat(&dir[1], &dir[1], &pSub->mat);
    Vec3_MulMat(&dir[2], &dir[2], &pSub->mat);

    Vec3_Add(&dir[0], &dir[0], &pSub->pos);
    Vec3_Add(&dir[1], &dir[1], &pSub->pos);
    Vec3_Add(&dir[2], &dir[2], &pSub->pos);

    XBegin(X_LINES);
    XColor(64, 64, 255, 255);
    XVertex(pSub->pos.x, pSub->pos.y, pSub->pos.z);
    XVertex(dir[0].x, dir[0].y, dir[0].z);

    XColor(255, 64, 255, 255);
    XVertex(pSub->pos.x, pSub->pos.y, pSub->pos.z);
    XVertex(dir[1].x, dir[1].y, dir[1].z);

    XColor(64, 255, 64, 255);
    XVertex(pSub->pos.x, pSub->pos.y, pSub->pos.z);
    XVertex(dir[2].x, dir[2].y, dir[2].z);
    XEnd();
}

/*
================
WeaponSubDebugCamera

Lets the first camera look at a projectile from the side
================
*/
void WeaponSubDebugCamera(sWeaponSub *pSub)
{
    sVec3 camOffset = { 10.0f, 0.0f, 0.0f };
    sMat33 tempMat;

    Vec3_Copy(&gXG4CameraVar.XG4Camera[0].pos, &pSub->pos);

    Vec3_MulMat(&camOffset, &camOffset, &pSub->mat);
    Vec3_Add(&gXG4CameraVar.XG4Camera[0].pos, &gXG4CameraVar.XG4Camera[0].pos, &camOffset);

    Mat33_SetRotXYZ(&tempMat, 0, 0x4000, 0);
    Mat33_Mul(&gXG4CameraVar.XG4Camera[0].mat, &tempMat, &gXG4CameraVar.XG4Camera[0].mat);
}
