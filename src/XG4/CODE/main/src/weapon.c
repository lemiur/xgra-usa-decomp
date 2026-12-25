// weapon.c -- the weapons: setup, control and end of each kind, those of the bikes and the turrets of the levels

#include "common.h"
#include "cycle.h"
#include "utility/inc/utility.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "veffect.h"
#include "maths/inc/mathtrig.h"
#include "xg4camera.h"
#include "player.h"
#include "x/inc/xsimple_ps2.inl"
#include "input/inc/input.h"
#include "maths/inc/plane.h"
#include "xai.h"

sVec3 gNullVec = { 0.0f };
sVec3 gGravity = { 0.0f, -0.05f, 0.0f };
sVec3 gGroundPos = { 0.0f, 6.0f, 0.0f };
sVec3 gNorm = { 0.0f, 1.0f, 0.0f };
f32 gTurScale = 1.0f;
s32 gTUrn = 50;
sVec3 gAIM = { 0.0f };
sWeaponClass gWeaponVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
WeaponInit

Creates the pool for the weapons, at most 60, and loads their data
================
*/
void WeaponInit(void)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;

    MemFragPoolCreate(&pWeaponVars->pWeaponMemPool, 10, 60, sizeof(sWeapon), 0);

    WeaponSubInit();

    pWeaponVars->weaponCount = 0;
    pWeaponVars->pWeaponListStart = NULL;
    pWeaponVars->pWeaponListEnd = NULL;
    pWeaponVars->bDebugTurrets = 0;
    pWeaponVars->costTotal = 0;

    ResLoad("XG4.WEP", (void **) &pWeaponVars->pRes, -1);
}

/*
================
WeaponTerm

Frees the pool and the data
================
*/
void WeaponTerm(void)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;

    WeaponSubTerm();

    MemFragPoolDelete(&pWeaponVars->pWeaponMemPool);

    ResFree((void **) &pWeaponVars->pRes);
}

/*
================
WeaponNGCInit

Empty in this release
================
*/
void WeaponNGCInit(void)
{
}

/*
================
WeaponNGCTerm

Empty in this release
================
*/
void WeaponNGCTerm(void)
{
}

/*
================
WeaponAdd

Adds a weapon and sets it up. owner is a bike with its weapon in pHeld, or without pHeld the number of a turret
================
*/
sWeapon *WeaponAdd(s32 type, u32 time, sWeaponHeld *pHeld, s32 owner)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;
    sWeapon *pWeapon;

    pWeapon = MemFragCreate(pWeaponVars->pWeaponMemPool);

    WeaponListInsert(pWeapon);

    if (!pHeld) {
        pWeapon->pCaller = (void *) owner;
        pWeapon->pHeld = NULL;
        pWeapon->quad = 0;
        pWeapon->doubleHit = 0;
    } else {
        sCycle *pOwner = CycleGetCycle(owner);

        pHeld->pWeapon = pWeapon;
        pWeapon->pCaller = pHeld;
        pWeapon->pHeld = pHeld;

        if (type >= WEAPON_ROBOHUNTER) {
            pHeld->fired = 1;
        } else {
            pHeld->fired = 0;
        }

        pWeapon->quad = pHeld->quad;
        pWeapon->doubleHit = pHeld->doubleHit;

        if (pOwner->pPlayer->playerType == PLAYER_AI && !pOwner->pPlayer->wasHuman) {
            pWeaponVars->costTotal += pHeld->cost;
        }
    }

    pWeapon->type = type;
    pWeapon->subNumberSpawned = 0;
    pWeapon->subNumberSpawnedTotal = 0;
    pWeapon->subTimeLastSpawned = 0;
    pWeapon->fireRequest = 0;
    pWeapon->owner = owner;
    pWeapon->target = -1;
    pWeapon->misc = 0;
    pWeapon->pXMD = NULL;
    pWeapon->remove = 0;

    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    pWeapon->parentSpeed = 0.0f;

    pWeapon->sfxHandle1 = -1;
    pWeapon->sfxHandle2 = -1;

    WeaponAllocateFunctions(pWeapon);

    WeaponAllocateResources(pWeapon);

    pWeapon->pSetupFn(pWeapon, time);

    return pWeapon;
}

/*
================
WeaponRemove

Ends a weapon. pWeapon is the address of the pointer to it, which is cleared. With mode 0 it is freed at once, otherwise at the
end of WeaponUpdate
================
*/
void WeaponRemove(void *pWeapon, u32 time, s32 mode)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;
    sWeapon *pRealWeapon;
    sWeaponHeld *pHeld;

    pRealWeapon = *(sWeapon **) pWeapon;

    pHeld = pRealWeapon->pHeld;

    pRealWeapon->pTerminateFn(pRealWeapon, time);

    if (pHeld) {
        sCycle *pOwner = CycleGetCycle(pRealWeapon->owner);

        if (pOwner->pPlayer->playerType == PLAYER_AI && !pOwner->pPlayer->wasHuman) {
            pWeaponVars->costTotal -= pHeld->cost;
        }
    }

    if (mode == 0) {
        pRealWeapon->remove = 0;

        WeaponListRemove(pRealWeapon);
        MemFragDelete(pWeaponVars->pWeaponMemPool, pRealWeapon);
    } else {
        pRealWeapon->remove = 1;
    }

    if (pHeld) {
        pHeld->totalFired = 0;
        pHeld->pWeapon = NULL;
    }

    *(sWeapon **) pWeapon = NULL;
}

/*
================
WeaponRemoveActual

Frees a weapon
================
*/
void WeaponRemoveActual(sWeapon *pWeapon)
{
    WeaponListRemove(pWeapon);

    MemFragDelete(gWeaponVar.pWeaponMemPool, pWeapon);
}

/*
================
WeaponRemoveCycleWeapons

Ends the weapons of all bikes
================
*/
void WeaponRemoveCycleWeapons(void)
{
    u32 ct;

    for (ct = 0; ct < CycleGetNumCycles(); ct++) {
        CycleWeaponTerm(CycleGetCycle(ct), 0);
    }
}

/*
================
WeaponUpdate

Updates all weapons and their shots
================
*/
void WeaponUpdate(u32 time)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;
    sWeapon *pWeapon = pWeaponVars->pWeaponListStart;
    sWeapon *pTempHolder;

    while (pWeapon) {
        if (pWeapon->remove == 0) {
            pWeapon->pControlFn(pWeapon, time);
        }
        pWeapon = pWeapon->pNext;
    }

    // take out those that were removed while the list was in use
    pWeapon = pWeaponVars->pWeaponListStart;
    while (pWeapon) {
        pTempHolder = pWeapon->pNext;
        if (pWeapon->remove) {
            WeaponRemoveActual(pWeapon);
        }
        pWeapon = pTempHolder;
    }

    WeaponSubControlAutonomous(time);
}

/*
================
WeaponRender

Puts all weapons and shots that have a model into the list of what is drawn sorted by distance
================
*/
void WeaponRender(void)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;
    sWeapon *pWeapon = pWeaponVars->pWeaponListStart;
    sWeaponSub *pSub;

    while (pWeapon) {
        pSub = pWeapon->pWeaponSubStart;

        if (pWeapon->pXMD) {
            WorldRenderInsertSortObject(pWeapon, WeaponRenderXMD, &pWeapon->pos);
        }

        while (pSub) {
            if (pSub->pXMD) {
                WorldRenderInsertSortObject(pSub, WeaponSubRenderXMD, &pSub->pos);
            }
            pSub = pSub->pNext;
        }

        pWeapon = pWeapon->pNext;
    }

    WeaponSubRenderAutonomous();
}

/*
================
WeaponRenderXMD

Draws the model of a weapon
================
*/
void WeaponRenderXMD(sWeapon *pWeapon)
{
    XEnable(X_CLIPPING);
    if (gWorldRender.bFog == TRUE) {
        XEnable(X_FOG);
    }
    XDepthMask(true);

    XMatrixMode(X_MODEL);
    XPushMatrix();

    if (gGameVar.raceInfo.levelNo < 5 && pWeapon->type == WEAPON_LEV_GUNTURRET) {
        XTranslate(pWeapon->pos.x, pWeapon->pos.y + 1.05f, pWeapon->pos.z);
    } else {
        XTranslate(pWeapon->pos.x, pWeapon->pos.y, pWeapon->pos.z);
    }

    if (pWeapon->type == WEAPON_NUKE) {
        XScale(3.0f, 3.0f, 3.0f);
    }

    XMultMatrix33(&pWeapon->mat);
    XRenderObject(pWeapon->pXMD);
    XPopMatrix();

    XDisable(X_CLIPPING);
}

/*
================
WeaponAllocateFunctions

Chooses the functions for the weapon's type
================
*/
void WeaponAllocateFunctions(sWeapon *pWeapon)
{
    switch (pWeapon->type) {
    case WEAPON_CANNON1:
    case WEAPON_CANNON2:
    case WEAPON_CANNON3:
        pWeapon->pSetupFn = WeaponSetupCannon;
        pWeapon->pControlFn = WeaponControlCannon;
        pWeapon->pTerminateFn = WeaponTerminateCannon;

        pWeapon->podMode = 2;
        pWeapon->podType = 0;
        break;
    case WEAPON_ROCKET1:
    case WEAPON_ROCKET2:
        pWeapon->pSetupFn = WeaponSetupRockets;
        pWeapon->pControlFn = WeaponControlRockets;
        pWeapon->pTerminateFn = WeaponTerminateRockets;

        pWeapon->podMode = 0;
        pWeapon->podType = 2;
        break;
    case WEAPON_ROCKET3:
        pWeapon->pSetupFn = WeaponSetupHeatseeker;
        pWeapon->pControlFn = WeaponControlHeatseeker;
        pWeapon->pTerminateFn = WeaponTerminateHeatseeker;

        pWeapon->podMode = 0;
        pWeapon->podType = 2;
        break;
    case WEAPON_BOMB1:
    case WEAPON_BOMB2:
    case WEAPON_BOMB3:
        pWeapon->pSetupFn = WeaponSetupBomb;
        pWeapon->pControlFn = WeaponControlBomb;
        pWeapon->pTerminateFn = WeaponTerminateBomb;

        pWeapon->podMode = 0;
        pWeapon->podType = 2;
        break;
    case WEAPON_ELECTRICAL1:
        pWeapon->pSetupFn = WeaponSetupElectrical;
        pWeapon->pControlFn = WeaponControlElectrical1;
        pWeapon->pTerminateFn = WeaponTerminateElectrical;

        pWeapon->podMode = 2;
        pWeapon->podType = 0;
        break;
    case WEAPON_ELECTRICAL2:
    case WEAPON_ELECTRICAL3:
        pWeapon->pSetupFn = WeaponSetupElectrical;
        pWeapon->pControlFn = WeaponControlElectrical2;
        pWeapon->pTerminateFn = WeaponTerminateElectrical;

        pWeapon->podMode = 2;
        pWeapon->podType = 0;
        break;
    case WEAPON_ENERGY1:
    case WEAPON_ENERGY2:
    case WEAPON_ENERGY3:
        pWeapon->pSetupFn = WeaponSetupEnergy;
        pWeapon->pControlFn = WeaponControlEnergy;
        pWeapon->pTerminateFn = WeaponTerminateEnergy;

        pWeapon->podMode = 2;
        pWeapon->podType = 0;
        break;
    case WEAPON_DEATHSTRIKE:
        pWeapon->pSetupFn = WeaponSetupDeathstrike;
        pWeapon->pControlFn = WeaponControlDeathstrike;
        pWeapon->pTerminateFn = WeaponTerminateDeathstrike;

        pWeapon->podMode = 2;
        pWeapon->podType = 0;
        break;
    case WEAPON_ROBOHUNTER:
        pWeapon->pSetupFn = WeaponSetupRobohunter;
        pWeapon->pControlFn = WeaponControlRobohunter;
        pWeapon->pTerminateFn = WeaponTerminateRobohunter;

        pWeapon->podMode = 0;
        pWeapon->podType = 1;
        break;
    case WEAPON_LEECH:
        pWeapon->pSetupFn = WeaponSetupLeech;
        pWeapon->pControlFn = WeaponControlLeech;
        pWeapon->pTerminateFn = WeaponTerminateLeech;

        pWeapon->podMode = 0;
        pWeapon->podType = 3;
        break;
    case WEAPON_RAPIER:
        pWeapon->pSetupFn = WeaponSetupRapier;
        pWeapon->pControlFn = WeaponControlRapier;
        pWeapon->pTerminateFn = WeaponTerminateRapier;

        pWeapon->podMode = 2;
        pWeapon->podType = 0;
        break;
    case WEAPON_SMOKEBURST:
        pWeapon->pSetupFn = WeaponSetupSmokeburst;
        pWeapon->pControlFn = WeaponControlSmokeburst;
        pWeapon->pTerminateFn = WeaponTerminateSmokeburst;

        pWeapon->podMode = 0;
        pWeapon->podType = 4;
        break;
    case WEAPON_MINES:
        pWeapon->pSetupFn = WeaponSetupMines;
        pWeapon->pControlFn = WeaponControlMines;
        pWeapon->pTerminateFn = WeaponTerminateMines;

        pWeapon->podMode = 0;
        pWeapon->podType = 4;
        break;
    case WEAPON_NUKE:
        pWeapon->pSetupFn = WeaponSetupNuke;
        pWeapon->pControlFn = WeaponControlNuke;
        pWeapon->pTerminateFn = WeaponTerminateNuke;

        pWeapon->podMode = 0;
        pWeapon->podType = 2;
        break;
    case WEAPON_LEV_GUNTURRET:
        pWeapon->pSetupFn = WeaponSetupLev_Gunturret;
        pWeapon->pControlFn = WeaponControlLev_Gunturret;
        pWeapon->pTerminateFn = WeaponTerminateLev_Gunturret;

        pWeapon->podMode = 2;
        pWeapon->podType = 0;
        break;
    }
}

/*
================
WeaponAllocateResources

Finds the data for the weapon's type
================
*/
void WeaponAllocateResources(sWeapon *pWeapon)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;
    sWeaponResGeneric *pRes;
    sWeaponResGeneric **ppRes;
    s32 ct;

    pWeapon->pLockonParam = NULL;

    // the types' data come in the order of the types, behind one other address
    ct = (int) pWeaponVars->pRes + (pWeapon->type + 1) * 4;
    ppRes = (sWeaponResGeneric **) ct;

    pWeapon->pRes = *ppRes;

    switch (pWeapon->type) {
    case WEAPON_ROCKET3:
        pWeapon->pLockonParam = &pWeaponVars->pRes->pRocket3->lockon;
        break;
    case WEAPON_SMOKEBURST:
        Vec3_Set(&pWeapon->vel, 0.0f, 0.0f, 0.0f);
        break;
    }

    pRes = pWeapon->pRes;

    if (pRes->coreData.pVeffectRes) {
        for (ct = 0; ct < pRes->coreData.pVeffectRes->num; ct++) {
            sWeaponResVeffect2 *pVeffectRes = &pRes->coreData.pVeffectRes->vef + ct;

            pWeapon->pVeffectRes[ct] = pVeffectRes;
        }
    }
}

/*
================
WeaponListInsert

Puts a weapon at the end of the list
================
*/
void WeaponListInsert(sWeapon *pWeapon)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;

    if (!pWeaponVars->pWeaponListStart) {
        pWeaponVars->pWeaponListStart = pWeapon;
        pWeaponVars->pWeaponListEnd = pWeapon;
        pWeapon->pNext = NULL;
        pWeapon->pPrev = NULL;
    } else {
        pWeaponVars->pWeaponListEnd->pNext = pWeapon;

        pWeapon->pPrev = pWeaponVars->pWeaponListEnd;

        pWeaponVars->pWeaponListEnd = pWeapon;
        pWeapon->pNext = NULL;
    }

    pWeaponVars->weaponCount++;
}

/*
================
WeaponListRemove

Takes a weapon out of the list
================
*/
void WeaponListRemove(sWeapon *pWeapon)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;

    if (!pWeaponVars->pWeaponListStart->pNext && !pWeaponVars->pWeaponListStart->pPrev) {
        pWeaponVars->pWeaponListStart = NULL;
        pWeaponVars->pWeaponListEnd = NULL;
    } else {
        if (pWeapon->pNext) {
            if (pWeapon->pPrev) {
                pWeapon->pPrev->pNext = pWeapon->pNext;
                pWeapon->pNext->pPrev = pWeapon->pPrev;
            } else {
                pWeapon->pNext->pPrev = NULL;
                pWeaponVars->pWeaponListStart = pWeapon->pNext;
            }
        } else {
            pWeapon->pPrev->pNext = NULL;
            pWeaponVars->pWeaponListEnd = pWeapon->pPrev;
        }
    }

    pWeaponVars->weaponCount--;
}

/*
================
WeaponGetCost

What a weapon counts towards the limit for the bikes of the computer
================
*/
s32 WeaponGetCost(u32 type)
{
    u32 cost;

    switch (type) {
    case WEAPON_CANNON1:
    case WEAPON_CANNON2:
    case WEAPON_CANNON3:
    case WEAPON_ELECTRICAL1:
    case WEAPON_LEECH:
        cost = 2;
        break;
    case WEAPON_ELECTRICAL2:
    case WEAPON_ELECTRICAL3:
        cost = 4;
        break;
    case WEAPON_NUKE:
        cost = 10;
        break;
    case WEAPON_DEATHSTRIKE:
        cost = 8;
        break;
    default:
        cost = 0;
        break;
    }

    return cost;
}

/*
================
WeaponHeldAdd

Gives a bike a weapon of the type weaponNum
================
*/
void WeaponHeldAdd(sWeaponHeld *pHeld, s32 weaponNum, s32 owner)
{
    sWeaponResCore **ppTempRes;
    sWeaponResCore *pTempRes;
    s32 ct;

    ppTempRes = &((sWeaponResCore **) gWeaponVar.pRes)[weaponNum + 1];
    pTempRes = *ppTempRes;
    pHeld->mode = pTempRes->fireMode;
    pHeld->fireInterval = pTempRes->rate;
    pHeld->owner = owner;
    pHeld->totalFired = 0;
    pHeld->energyUsage = pTempRes->energyUse;
    pHeld->timeFirePressed = 0;
    pHeld->timeFirePressedPrev = 0;
    pHeld->timeCycle = 0;
    pHeld->doubleHit = 0;
    pHeld->doubleHitTime = 0;
    pHeld->quad = 0;
    pHeld->quadTime = 0;
    pHeld->targetAngle = 0.0f;
    pHeld->targetRange = 0.0f;
    pHeld->targetMode = 0;
    pHeld->whichSide = 0;
    pHeld->fired = 0;
    pHeld->active = 1;

    pHeld->type = weaponNum;
    pHeld->cost = WeaponGetCost(pHeld->type);

    for (ct = 0; ct < 6; ct++) {
        pHeld->targetTime[ct] = 0;
    }

    if (pHeld->type < WEAPON_DEATHSTRIKE) {
        pHeld->level = pHeld->type % 3 + 1;
    } else {
        pHeld->level = 0;
    }

    if (pHeld->mode == 1 || pHeld->mode == 2) {
        WeaponAdd(pHeld->type, 0, pHeld, owner);
    } else {
        pHeld->pWeapon = NULL;
    }

    WeaponTargetDescSet(&pHeld->targetDesc, pHeld->type);
}

/*
================
WeaponSelect

Gives a bike another weapon while the button for that is pressed
================
*/
void WeaponSelect(s32 player, sCycleInput *pInput, u32 time)
{
    sCycle *pOwner = CycleGetCycle(player);

    if (pInput->weaponSelect) {
        ItemsAdd(&pOwner->items, pOwner->cycleNo, 1, time);
    }
}

/*
================
WeaponControls

Fires the weapon that a bike holds, if the bike wants to, has enough energy and the last shot is long enough ago. Also ends
double hit and quad damage
================
*/
void WeaponControls(sWeaponHeld *pHeld, s32 player, sCycleInput *pInput, s32 primOrSec, u32 time)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;
    sCycle *pOwner;
    s32 interval;
    s32 ammoDrain;
    s32 intervalTest;

    if (!pHeld->active) {
        return;
    }

    pOwner = CycleGetCycle(pHeld->owner);

    // bikes of the computer may only have so many weapons at a time
    if (pOwner->pPlayer->playerType == PLAYER_AI && !pOwner->pPlayer->wasHuman) {
        if (pWeaponVars->costTotal + gWeaponSubVar.costTotal + pHeld->cost > 20) {
            if (pHeld->pWeapon) {
                pHeld->pWeapon->fireRequest = 0;
            }
            return;
        }
    }

    if (pHeld->doubleHit) {
        if (time > pHeld->doubleHitTime) {
            pHeld->doubleHit = 0;
            pHeld->doubleHitTime = 0;
            if (pHeld->pWeapon) {
                pHeld->pWeapon->doubleHit = 0;
                pHeld->pWeapon->doubleHitTime = 0;
            }
            pOwner->items.secondaryHeld = pOwner->items.secondaryHeldNext;
            pOwner->items.secondaryHeldNext = -1;
            pOwner->items.secondaryActive = 0;
            SoundItemDoubleForceEnd(pOwner);
        }
        intervalTest = pHeld->fireInterval / 1.5f;
    } else {
        intervalTest = pHeld->fireInterval;
    }

    if (pHeld->quad) {
        if (time > pHeld->quadTime) {
            pHeld->quad = 0;
            pHeld->quadTime = 0;
            if (pHeld->pWeapon) {
                pHeld->pWeapon->quad = 0;
                pHeld->pWeapon->quadTime = 0;
            }
            pOwner->items.secondaryHeld = pOwner->items.secondaryHeldNext;
            pOwner->items.secondaryHeldNext = -1;
            pOwner->items.secondaryActive = 0;
            SoundItemQuadForceEnd(pOwner);
        }
    }

    ammoDrain = WeaponAmmoTest(pHeld);
    if (ammoDrain == -1) {
        if (pHeld->pWeapon) {
            pHeld->pWeapon->fireRequest = 0;
        }
        return;
    }

    if (pHeld->mode == 0) {
        if (WeaponFireRequest(player, 0, pInput, primOrSec) != -1) {
            interval = time - pHeld->timeFirePressedPrev;

            if (interval > intervalTest) {
                pHeld->status = 1;
                pHeld->timeFirePressedPrev = time;

                if (!pHeld->pWeapon) {
                    WeaponAdd(pHeld->type, time, pHeld, pHeld->owner);
                } else {
                    pHeld->pWeapon->fireRequest = 1;
                }
                pOwner->status.weaponEnergy -= ammoDrain;
            }
        }
    }

    if (pHeld->mode == 3 || pHeld->mode == 4) {
        if (WeaponFireRequest(player, 1, pInput, primOrSec) != -1) {
            interval = time - pHeld->timeFirePressedPrev;

            if (interval > intervalTest) {
                pHeld->status = 1;
                pHeld->timeFirePressedPrev = time;

                if (!pHeld->pWeapon) {
                    WeaponAdd(pHeld->type, time, pHeld, pHeld->owner);
                } else {
                    pHeld->pWeapon->fireRequest = 1;
                }
            } else {
                if (pHeld->pWeapon) {
                    pHeld->pWeapon->fireRequest = 2;
                }
            }
        } else {
            if (pHeld->mode == 4) {
                if (pHeld->pWeapon) {
                    pHeld->pWeapon->fireRequest = 0;
                }
            } else {
                if (pHeld->pWeapon) {
                    WeaponRemove(pHeld, time, 1);
                }
            }
        }
    }

    if (pHeld->mode == 1) {
        if (WeaponFireRequest(player, 0, pInput, primOrSec) != -1) {
            interval = time - pHeld->timeFirePressedPrev;

            if (interval > intervalTest) {
                pHeld->status = 1;
                pHeld->timeFirePressedPrev = time;
                pHeld->pWeapon->fireRequest = 1;
            }
        } else {
            if (!pHeld->pWeapon) {
                return;
            }
        }
    }

    if (pHeld->mode == 2) {
        if (WeaponFireRequest(player, 0, pInput, primOrSec) != -1) {
            interval = time - pHeld->timeFirePressedPrev;

            if (interval > intervalTest) {
                pHeld->status = 1;
                pHeld->timeFirePressedPrev = time;
                pHeld->pWeapon->fireRequest = 1;
            }
        } else {
            pHeld->pWeapon->fireRequest = 0;
        }
    }
}

/*
================
WeaponFireRequest

Whether a bike wants to fire: 1 or -1. mode is 0 for one shot each time the button is pressed, 1 for as long as it is held
================
*/
s32 WeaponFireRequest(s32 owner, s32 mode, sCycleInput *pInput, s32 primOrSec)
{
    if (gCycleVar.cycle[owner].pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
        return -1;
    }

    if (primOrSec == 0) {
        if (gCycleVar.cycle[owner].pPlayer->playerType == PLAYER_HUMAN) {
            if (mode == 0) {
                if (pInput->firePrimary & 2) {
                    return 1;
                }
            } else {
                if (pInput->firePrimary & 1) {
                    return 1;
                }
            }
            return -1;
        } else {
            if (XAIWeaponBikeTargets(owner, 0) != -1) {
                XAI_WeaponsFireTimerSet(owner);
                return 1;
            }
            return -1;
        }
    }

    if (primOrSec == 1) {
        if (gCycleVar.cycle[owner].bBigWeaponsDisabled
                && (gCycleVar.cycle[owner].items.secondaryHeld == WEAPON_NUKE
                || gCycleVar.cycle[owner].items.secondaryHeld == WEAPON_DEATHSTRIKE)) {
            DebugPrintf(8, "Bike %d can't fire this weapon as we're in a tunnel\n", owner);
            return -1;
        }

        if (gCycleVar.cycle[owner].pPlayer->playerType == PLAYER_HUMAN) {
            if (mode == 0) {
                if (pInput->fireSecondary & 2) {
                    return 1;
                }
            } else {
                if (pInput->fireSecondary & 1) {
                    return 1;
                }
            }
            return -1;
        } else {
            if (XAIWeaponBikeTargets(owner, primOrSec) != -1) {
                XAI_WeaponsFireTimerSet(owner);
                return 1;
            }
            return -1;
        }
    }

    return -1;
}

/*
================
WeaponAmmoTest

The energy that a shot takes, or -1 if the bike hasn't got as much
================
*/
s32 WeaponAmmoTest(sWeaponHeld *pHeld)
{
    s32 energyUsage;
    sCycle *pOwner = CycleGetCycle(pHeld->owner);

    switch (pHeld->type) {
    case WEAPON_MINES:
        energyUsage = pHeld->energyUsage / gWeaponVar.pRes->pMines->coreData.numShots;
        break;
    default:
        energyUsage = pHeld->energyUsage;
        break;
    }

    if (pHeld->energyUsage == 0) {
        return 0;
    }

    if (pOwner->status.weaponEnergy >= energyUsage) {
        // nothing under this test in the release
    } else {
        energyUsage = -1;
    }

    return energyUsage;
}

/*
================
WeaponSetupCannon

Sets up a cannon
================
*/
void WeaponSetupCannon(sWeapon *pWeapon, u32 time)
{
    sWeaponResCannons *pRes = (sWeaponResCannons *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sVec3 offset;
    s32 ct;

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = 0;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Vec3_MulMat(&offset, &pRes->gunOffset[CycleGetModel(pOwner)][2], &pOwner->weaponInfo.mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &offset);

    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

    pWeapon->misc = 0;

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    pWeapon->misc2 = 0;
    pWeapon->misc3 = 0;

    SoundWeaponCannonSetup(pWeapon);
}

/*
================
WeaponControlCannon

Updates a cannon. misc is 0 while it spins up, 1 while it fires and 2 while it runs down. A shot arrives at once: it hits the
nearest bike straight ahead, and everything else in front that can be destroyed
================
*/
void WeaponControlCannon(sWeapon *pWeapon, u32 time)
{
    sWeaponResCannons *pRes = (sWeaponResCannons *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;
    sVec3 delta;
    sCycle *pTarget;
    sVec3 targetPos;    // unused in the original as well
    f32 bestDist = pRes->rangeSquared;
    s32 bestTarget = -1;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sDestructEntry *pEntry;
    f32 leftHitDist = 250.0f;
    f32 rightHitDist = 250.0f;
    f32 camDists[2];    // unused in the original as well
    s32 renderSplash = 0;
    sVec3 leftPos;
    sVec3 rightPos;

    Vec3_MulMat(&delta, &pRes->gunOffset[CycleGetModel(pOwner)][2], &pOwner->weaponInfo.mat);
    Vec3_Add(&pWeapon->pos, &pOwner->pos, &delta);

    Vec3_MulMat(&leftPos, &pRes->gunOffset[CycleGetModel(pOwner)][0], &pOwner->weaponInfo.mat);
    Vec3_Add(&leftPos, &pWeapon->pos, &leftPos);
    Vec3_MulMat(&rightPos, &pRes->gunOffset[CycleGetModel(pOwner)][1], &pOwner->weaponInfo.mat);
    Vec3_Add(&rightPos, &pWeapon->pos, &rightPos);

    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

    // not visible in the cockpit view
    if (pWeapon->pVeffect[0] && pOwner->pPlayer->wasHuman) {
        if (gXG4CameraVar.XG4Camera[pOwner->cycleNo].cameraMode == XG4CAMERA_MODE_COCKPIT) {
            pWeapon->pVeffect[0]->pPsys[0]->tint = 0.0f;
            pWeapon->pVeffect[0]->pPsys[1]->tint = 0.0f;
            pWeapon->pVeffect[0]->pPsys[2]->tint = 0.0f;
            pWeapon->pVeffect[0]->pPsys[3]->tint = 0.0f;
        } else {
            pWeapon->pVeffect[0]->pPsys[0]->tint = 1.0f;
            pWeapon->pVeffect[0]->pPsys[1]->tint = 1.0f;
            pWeapon->pVeffect[0]->pPsys[2]->tint = 1.0f;
            pWeapon->pVeffect[0]->pPsys[3]->tint = 1.0f;
        }
    }

    if (pWeapon->misc == 0) {
        if (pWeapon->timeWhenStarted + pRes->spinupTime > time) {
            return;
        }

        if (pWeapon->fireRequest) {
            pWeapon->misc = 1;
        } else {
            pWeapon->misc = 2;
        }
    }

    if (pWeapon->misc == 2) {
        if (pWeapon->timeWhenStarted + pRes->spindownTime < time) {
            WeaponRemove(&pWeapon, time, 1);
            return;
        }
    }

    if (pWeapon->misc == 1) {
        sVec3 rayEnd;
        sVec3 poiLeft;
        sVec3 poiRight;
        sVec3 normLeft;
        sVec3 normRight;
        int mtlLeft;
        int mtlRight;
        sVec3 farPoint;

        if (!pWeapon->pVeffect[0]) {
            pWeapon->pVeffect[0] = VeffectAdd((u32) pWeapon->pVeffectRes[0]->pVeffectRes, pWeapon, NULL,
                    &pWeapon->norm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[0], 0);
        }

        if (!pWeapon->misc2 && pOwner->pPlayer->playerType == PLAYER_HUMAN) {
            pWeapon->pVeffect[1] = VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes, pWeapon, NULL,
                    &pWeapon->norm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[1], 0);
        }

        farPoint.x = 0.0f;
        farPoint.y = 0.0f;
        farPoint.z = pRes->range;
        Vec3_MulMat(&farPoint, &farPoint, &pWeapon->mat);
        Vec3_Add(&rayEnd, &pWeapon->pos, &farPoint);

        if (XG4ColRayCast(&leftPos, &rayEnd, &poiLeft, &normLeft, &mtlLeft)) {
            sVec3 ld;

            Vec3_Sub(&ld, &poiLeft, &leftPos);
            leftHitDist = Vec3_Len(&ld);
        }

        if (pWeapon->fireRequest == 1) {
            f32 random = VeffectRandom(0.0f, 0.25f);

            pWeapon->pVeffect[2] = VeffectAdd((u32) pWeapon->pVeffectRes[4]->pVeffectRes, NULL, &leftPos,
                    &pWeapon->norm, VEFFECT_PARENT_POS, NULL, 0);
            Vec3_Copy(&pWeapon->pVeffect[2]->posTarget, &rayEnd);
            pWeapon->pVeffect[2]->misc = random + 0.025f;
            pWeapon->pVeffect[2]->misc2 = 0.0f;
            pWeapon->pVeffect[2] = NULL;

            pWeapon->pVeffect[2] = VeffectAdd((u32) pWeapon->pVeffectRes[3]->pVeffectRes, NULL, &leftPos,
                    &pWeapon->norm, VEFFECT_PARENT_POS, NULL, 0);
            Vec3_Copy(&pWeapon->pVeffect[2]->posTarget, &rayEnd);
            pWeapon->pVeffect[2]->misc = random;
            pWeapon->pVeffect[2]->misc2 = Vec3_Dot(&pWeapon->norm, &pOwner->physics.baseVel)
                    * (1000000.0f / FRAME_TIME_US * 2.0f);
            pWeapon->pVeffect[2] = NULL;
        }

        if (XG4ColRayCast(&rightPos, &rayEnd, &poiRight, &normRight, &mtlRight)) {
            sVec3 ld;

            Vec3_Sub(&ld, &poiRight, &rightPos);
            rightHitDist = Vec3_Len(&ld);
        }

        if (pWeapon->fireRequest == 1) {
            f32 random = VeffectRandom(0.0f, 0.25f);

            pWeapon->pVeffect[3] = VeffectAdd((u32) pWeapon->pVeffectRes[4]->pVeffectRes, NULL, &rightPos,
                    &pWeapon->norm, VEFFECT_PARENT_POS, NULL, 0);
            Vec3_Copy(&pWeapon->pVeffect[3]->posTarget, &rayEnd);
            pWeapon->pVeffect[3]->misc = random + 0.025f;
            pWeapon->pVeffect[3]->misc2 = 0.0f;
            pWeapon->pVeffect[3] = NULL;

            pWeapon->pVeffect[3] = VeffectAdd((u32) pWeapon->pVeffectRes[3]->pVeffectRes, NULL, &rightPos,
                    &pWeapon->norm, VEFFECT_PARENT_POS, NULL, 0);
            Vec3_Copy(&pWeapon->pVeffect[3]->posTarget, &rayEnd);
            pWeapon->pVeffect[3]->misc = random;
            pWeapon->pVeffect[3]->misc2 = Vec3_Dot(&pWeapon->norm, &pOwner->physics.baseVel)
                    * (1000000.0f / FRAME_TIME_US * 2.0f);
            pWeapon->pVeffect[3] = NULL;
        }

        // a player's second effect starts anew every three frames
        pWeapon->misc2++;
        if (pWeapon->misc2 >= 3 && pOwner->pPlayer->playerType == PLAYER_HUMAN) {
            VeffectRemove(pWeapon->pVeffect[1]);
            pWeapon->pVeffect[1] = NULL;
            pWeapon->misc2 = 0;
        }

        // the nearest bike straight ahead
        for (ct = 0; ct < (s32) gCycleVar.numCycles; ct++) {
            pTarget = CycleGetCycle(ct);

            if (ct == pWeapon->owner) {
                continue;
            }

            if (pOwner->pAIBike->bike2bike[ct].sqDist > pRes->rangeSquared) {
                continue;
            }

            if (pTarget->status.alive) {
                continue;
            }

            if (pTarget->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
                continue;
            }

            Vec3_Sub(&delta, &pTarget->pos, &pOwner->pos);
            Vec3_MulMatTransp(&delta, &delta, &pWeapon->mat);

            if (delta.z < 0.0f) {
                continue;
            }

            if (delta.x < -0.5f) {
                continue;
            }
            if (delta.x > 0.5f) {
                continue;
            }
            if (delta.y < -0.5f) {
                continue;
            }
            if (delta.y > 0.5f) {
                continue;
            }

            if (pOwner->pAIBike->bike2bike[ct].sqDist < bestDist) {
                bestDist = pOwner->pAIBike->bike2bike[ct].sqDist;
                bestTarget = ct;
            }
        }

        if (bestTarget != -1) {
            sVec3 colNorm;

            pTarget = CycleGetCycle(bestTarget);

            if (pWeapon->target != bestTarget) {
                pWeapon->misc3 = 0;
            }
            pWeapon->target = bestTarget;

            colNorm.x = 0.0f;
            colNorm.y = 1.0f;
            colNorm.z = 0.0f;
            Vec3_MulMat(&colNorm, &colNorm, &pTarget->mat);

            pWeapon->misc3++;
            if (pWeapon->misc3 > 10) {
                pWeapon->misc3 = 0;
            }

            {
                sVec3 damDir;
                sCycle *pCycle = CycleGetCycle(pWeapon->owner);

                Vec3_Zero(&damDir);
                // BUG: the forward vector starts at Zx, not at Zz
                Vec3_Copy(&damDir, (sVec3 *) &pCycle->mat.Zz);
                CycleDamageReceive(pTarget, pRes->damage, pOwner->items.quad, pWeapon->owner, pWeapon->type, &damDir);
            }

            if (pOwner->items.justUpgraded) {
                pOwner->items.justUpgraded = 0;
                return;
            }
        }

        if (pWeapon->fireRequest == 1) {
            if (gLevelVar.pLevelRes->pDestruct) {
                for (ct = 0; ct < (s32) gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
                    sVec3 deltaInv;
                    sVec3 sparksNorm;
                    sVec3 desRotDim;    // unused in the original as well

                    pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

                    Vec3_Sub(&delta, &pEntry->pIns->pos, &pWeapon->pos);

                    if (!gDestructVar.desFlags[ct]) {
                        f32 dist = Vec3_Len(&delta);

                        if (pEntry->pIns->objectOrient) {
                            if (dist < pRes->range && dist < rightHitDist && dist < leftHitDist) {
                                sColRay ray;
                                sColOBB box;
                                f32 tValue;
                                bool intersect;

                                tValue = 0.0f;
                                Vec3_Copy(&ray.o, &pWeapon->pos);
                                Vec3_Copy(&ray.n, &pWeapon->norm);

                                Vec3_Copy(&box.pos, &pEntry->pIns->pos);
                                Mat33_Copy(&box.axes, &pEntry->pIns->mat);
                                Vec3_Copy(&box.h, &pEntry->pIns->AABBMax);

                                intersect = false;
                                if (Vec3_LenAcc(&ray.n) != 0.0f) {
                                    intersect = Col_RayOBBIntersect(&ray, &box, &tValue);
                                }

                                if (intersect && tValue < pRes->range) {
                                    DestructDamageReceive(ct, pRes->damage * 10.0f, pOwner->items.quad,
                                            pWeapon->owner);
                                }
                            }
                            continue;
                        }

                        if (dist < rightHitDist && dist < leftHitDist) {
                            Vec3_MulMatTransp(&deltaInv, &delta, &pWeapon->mat);

                            if (deltaInv.z > pRes->range) {
                                continue;
                            }

                            if (deltaInv.z < 0.0f) {
                                continue;
                            }

                            if (deltaInv.x < -fabsf(pEntry->pIns->dimensions.x)) {
                                continue;
                            }
                            if (deltaInv.x > fabsf(pEntry->pIns->dimensions.x)) {
                                continue;
                            }
                            if (deltaInv.y < -fabsf(pEntry->pIns->dimensions.y)) {
                                continue;
                            }
                            if (deltaInv.y > fabsf(pEntry->pIns->dimensions.y)) {
                                continue;
                            }

                            DestructDamageReceive(ct, pRes->damage * 10.0f, pOwner->items.quad, pWeapon->owner);

                            Vec3_ScaleCopy(&poiLeft, &pWeapon->norm, deltaInv.z);
                            Vec3_Add(&poiLeft, &poiLeft, &pWeapon->pos);
                            Vec3_Copy(&sparksNorm, &pWeapon->norm);
                            VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &poiLeft, &sparksNorm,
                                    VEFFECT_PARENT_POS, NULL, 0);
                        }
                    }
                }
            }
        }

        if (pWeapon->fireRequest == 1) {
            sObject *pObject;
            sVec3 delta;
            sVec3 deltaInv;

            pObject = gObjectVar.pObjectListStart;

            while (pObject) {
                Vec3_Sub(&delta, &pObject->pos, &pWeapon->pos);

                if (pObject->pRes->objectOriented) {
                    f32 dist = Vec3_Len(&delta);

                    if (dist < pRes->range) {
                        sColRay ray;
                        sColOBB box;
                        f32 tValue;
                        bool intersect;

                        tValue = 0.0f;
                        Vec3_Copy(&ray.o, &pWeapon->pos);
                        Vec3_Copy(&ray.n, &pWeapon->norm);

                        Vec3_Copy(&box.pos, &pObject->pos);
                        Mat33_Copy(&box.axes, &pObject->mat);
                        Vec3_Copy(&box.h, &pObject->pRes->aabbMax);

                        intersect = false;
                        if (Vec3_LenAcc(&ray.n) != 0.0f) {
                            intersect = Col_RayOBBIntersect(&ray, &box, &tValue);
                        }

                        if (intersect && tValue < pRes->range) {
                            ObjectDamageReceive(pObject, pRes->damage * 5.0f);
                        }
                    }
                    pObject = pObject->pNext;
                    continue;
                }

                Vec3_MulMatTransp(&deltaInv, &delta, &pWeapon->mat);

                if (deltaInv.z > pRes->range) {
                    pObject = pObject->pNext;
                    continue;
                }

                if (deltaInv.z < 0.0f) {
                    pObject = pObject->pNext;
                    continue;
                }

                if (deltaInv.x < pObject->pRes->aabbMin.x) {
                    pObject = pObject->pNext;
                    continue;
                }
                if (deltaInv.x > pObject->pRes->aabbMax.x) {
                    pObject = pObject->pNext;
                    continue;
                }
                if (deltaInv.y < pObject->pRes->aabbMin.y) {
                    pObject = pObject->pNext;
                    continue;
                }
                if (deltaInv.y > pObject->pRes->aabbMax.y) {
                    pObject = pObject->pNext;
                    continue;
                }

                ObjectDamageReceive(pObject, pRes->damage * 5.0f);
                pObject = pObject->pNext;
            }
        }

        if (pWeapon->fireRequest == 1) {
            sVec3 normexpl = { 0.0f, 1.0f, 0.0f };    // unused in the original as well
            sVec3 delta;
            sVec3 deltaInv;
            sWeaponLev_Instance *pInstance;

            if (gLevelVar.pLevelRes->pWeaponInstances) {
                pInstance = gLevelVar.pLevelRes->pWeaponInstances->pWeaponLev_Instances;

                for (ct = 0; ct < gLevelVar.pLevelRes->pWeaponInstances->numInstances; ct++) {
                    if (pInstance->pWeapon) {
                        Vec3_Sub(&delta, &pInstance->pWeapon->pos, &pWeapon->pos);
                        Vec3_MulMatTransp(&deltaInv, &delta, &pWeapon->mat);

                        if (deltaInv.z > pRes->range) {
                            pInstance++;
                            continue;
                        }

                        if (deltaInv.z < 0.0f) {
                            pInstance++;
                            continue;
                        }

                        if (deltaInv.x < -3.0f) {
                            pInstance++;
                            continue;
                        }
                        if (deltaInv.x > 3.0f) {
                            pInstance++;
                            continue;
                        }

                        if (deltaInv.y < -1.0f) {
                            pInstance++;
                            continue;
                        }
                        if (deltaInv.y > 5.0f) {
                            pInstance++;
                            continue;
                        }

                        VeffectAdd((u32) pInstance->pWeapon->pVeffectRes[2]->pVeffectRes, NULL,
                                &pInstance->pWeapon->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
                        WeaponRemove(&pInstance->pWeapon, time, 1);
                        pInstance->pWeapon = NULL;
                    }
                    pInstance++;
                }
            }
        }

        // sparks where the shots of the two barrels end, if a camera is near
        if (mtlLeft && bestTarget == -1) {
            for (ct = 0; ct < gXG4CameraVar.numActive && !renderSplash; ct++) {
                Vec3_Sub(&delta, &gXG4CameraVar.XG4Camera[ct].pos, &poiLeft);

                if (Vec3_LenSquared(&delta) < 5625.0f) {
                    renderSplash = 1;
                }
            }

            if (pWeapon->fireRequest == 1 && renderSplash) {
                sVec3 posSplash = { 0.0f, 0.01f, 0.0f };

                Vec3_ScaleCopy(&posSplash, &normLeft, 0.01f);
                Vec3_Add(&posSplash, &posSplash, &poiLeft);
                VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &posSplash, &normLeft, VEFFECT_PARENT_POS, NULL, 0);

                SoundWeaponBulletHit(&poiLeft);
            }
        }

        if (mtlRight && bestTarget == -1) {
            renderSplash = 0;

            for (ct = 0; ct < gXG4CameraVar.numActive && !renderSplash; ct++) {
                Vec3_Sub(&delta, &gXG4CameraVar.XG4Camera[ct].pos, &poiRight);

                if (Vec3_LenSquared(&delta) < 5625.0f) {
                    renderSplash = 1;
                }
            }

            if (pWeapon->fireRequest == 1 && renderSplash) {
                sVec3 posSplash = { 0.0f, 0.01f, 0.0f };

                Vec3_ScaleCopy(&posSplash, &normRight, 0.01f);
                Vec3_Add(&posSplash, &posSplash, &poiRight);
                VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &posSplash, &normRight, VEFFECT_PARENT_POS, NULL, 0);

                SoundWeaponBulletHit(&poiRight);
            }
        }

        if (pWeapon->fireRequest == 1) {
            pOwner->status.weaponEnergy -= pRes->coreData.energyUse;
            SoundWeaponCannonFire(pWeapon);
        } else {
            if (pWeapon->fireRequest == 0) {
                if (pWeapon->pVeffect[0]) {
                    pWeapon->pVeffect[0]->pPsys[0]->tint = 0.0f;
                    pWeapon->pVeffect[0]->pPsys[1]->tint = 0.0f;
                    pWeapon->pVeffect[0]->pPsys[2]->tint = 0.0f;
                    pWeapon->pVeffect[0]->pPsys[3]->tint = 0.0f;
                    VeffectRemove(pWeapon->pVeffect[0]);
                    pWeapon->pVeffect[0] = NULL;
                }
                if (pWeapon->pVeffect[1]) {
                    VeffectRemove(pWeapon->pVeffect[1]);
                    pWeapon->pVeffect[1] = NULL;
                }
                pWeapon->misc = 2;
                pWeapon->timeWhenStarted = time;
                pWeapon->fireRequest = 0;

                SoundWeaponCannonTerminate(pWeapon);
            }
        }
    }
}

/*
================
WeaponTerminateCannon

Ends the effects and sounds of a cannon
================
*/
void WeaponTerminateCannon(sWeapon *pWeapon, u32 time)
{
    s32 ct;

    for (ct = 0; ct < 12; ct++) {
        if (pWeapon->pVeffect[ct]) {
            VeffectRemove(pWeapon->pVeffect[ct]);
        }
    }

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }
}

/*
================
WeaponSetupRockets

Sets up a weapon with rockets
================
*/
void WeaponSetupRockets(sWeapon *pWeapon, u32 time)
{
    sWeaponResRockets *pRes = (sWeaponResRockets *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pOwner->mat);

    pWeapon->pVeffect[0] = NULL;
    pWeapon->pVeffect[1] = NULL;
    pWeapon->miscF = 0.0f;

    WeaponPodStatus(pWeapon, 0, time);
}

/*
================
WeaponControlRockets

Fires the rockets one after the other, or all at once if there is no time between the shots. misc counts them
================
*/
void WeaponControlRockets(sWeapon *pWeapon, u32 time)
{
    sWeaponResRockets *pRes = (sWeaponResRockets *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);

    if (pWeapon->podMode == 0) {
        pWeapon->podMode = WeaponPodCheck(pWeapon, time);

        if (pWeapon->podMode == 1) {
            sWeaponResRockets *pRes = (sWeaponResRockets *) pWeapon->pRes;
            s32 ct;

            Vec3_Copy(&pWeapon->pos, &pOwner->pos);
            Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);

            if (pRes->timeBetweenShots == 0) {
                for (ct = 0; ct < pRes->coreData.numShots; ct++) {
                    if (ct == 0) {
                        pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                                &pRes->gunOffset[CycleGetModel(pOwner)][0], time);
                        pWeapon->pWeaponSubStart->miscF = pRes->heightOverFloor;
                        WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);
                    } else {
                        sWeaponSub *pSub = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                                &pRes->gunOffset[CycleGetModel(pOwner)][1], time);

                        pSub->miscF = pRes->heightOverFloor;
                        WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);
                    }
                }
                pWeapon->misc = pRes->coreData.numShots;
            } else {
                pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][1], time);
                pWeapon->pWeaponSubStart->miscF = pRes->heightOverFloor;
                WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);

                pWeapon->pVeffect[0] = VeffectAdd((u32) pWeapon->pVeffectRes[0]->pVeffectRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][1], &pWeapon->norm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[0], 0);
                pWeapon->miscF = time + 80.0f;

                pWeapon->misc = 1;
            }

            pWeapon->miscF2 = 0.0f;

            Vec3_Copy(&pWeapon->vel, &pOwner->physics.baseVel);

            pWeapon->subTimeLastSpawned = time;

            SoundDoubleQuadSweetener(pWeapon);
        }
    } else {
        Vec3_Copy(&pWeapon->pos, &pOwner->pos);
        Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);

        WeaponSubControl(pWeapon->pWeaponSubStart, time);

        if (time > pWeapon->miscF) {
            if (pWeapon->pVeffect[0]) {
                VeffectRemove(pWeapon->pVeffect[0]);
            }
        }
        if (time > pWeapon->miscF2) {
            if (pWeapon->pVeffect[1]) {
                VeffectRemove(pWeapon->pVeffect[1]);
            }
        }

        if (time > pWeapon->subTimeLastSpawned + pRes->timeBetweenShots
                && pWeapon->misc != pRes->coreData.numShots) {
            sWeaponSub *pSub;

            pWeapon->pVeffect[pWeapon->misc % 2] = VeffectAdd((u32) pWeapon->pVeffectRes[0]->pVeffectRes, pWeapon,
                    &pRes->gunOffset[CycleGetModel(pOwner)][pWeapon->misc % 2], &pWeapon->norm, VEFFECT_PARENT_WEAPON,
                    &pWeapon->pVeffect[pWeapon->misc % 2], 0);
            if (pWeapon->misc & 1) {
                pWeapon->miscF2 = time + 80.0f;
            } else {
                pWeapon->miscF = time + 80.0f;
            }

            pWeapon->misc++;
            pSub = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                    &pRes->gunOffset[CycleGetModel(pOwner)][pWeapon->misc % 2], time);
            pSub->miscF = pRes->heightOverFloor;
            WeaponSubControlHandover(pSub, time);
            pWeapon->subTimeLastSpawned = time;

            SoundDoubleQuadSweetener(pWeapon);
        }

        if (pWeapon->misc == pRes->coreData.numShots && time > pWeapon->miscF2 && time > pWeapon->miscF) {
            WeaponRemove(pWeapon->pCaller, time, 1);
        }
    }
}

/*
================
WeaponTerminateRockets

Ends the effects
================
*/
void WeaponTerminateRockets(sWeapon *pWeapon, u32 time)
{
    s32 ct;

    for (ct = 0; ct < 2; ct++) {
        if (pWeapon->pVeffect[ct]) {
            VeffectRemove(pWeapon->pVeffect[ct]);
        }
    }

    WeaponPodStatus(pWeapon, 1, time);
}

/*
================
WeaponSetupHeatseeker

Sets up heatseeking rockets. velLocal.x gets the set of objects that the rockets may aim at in this part of the level
================
*/
void WeaponSetupHeatseeker(sWeapon *pWeapon, u32 time)
{
    sWeaponResHeatseeker *pRes = (sWeaponResHeatseeker *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    pWeapon->misc3 = 0;
    pWeapon->subTimeLastSpawned = 0;
    pWeapon->misc2 = 0;

    pOwner->weaponInfo.canFire = 0;
    pOwner->weaponInfo.reAim = 0;

    Mat33_Copy(&pWeapon->mat, &pOwner->mat);
    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);
    Vec3_Copy(&pWeapon->pos, &pOwner->pos);

    pWeapon->velLocal.x = 2.0f;

    if (gLevelVar.pLevelRes->pSelPtList[0]) {
        sVec3 diff;
        sSelPtItem *pItem;

        for (pItem = gLevelVar.pLevelRes->pSelPtList[0]; pItem->mask != 0xFFFFFFFF; pItem++) {
            Vec3_Sub(&diff, &pItem->pos, &pOwner->pos);

            if (Vec3_LenSquared(&diff) < pItem->radius * pItem->radius) {
                pWeapon->velLocal.x = pItem->mask;
                break;
            }
        }
    }
}

/*
================
WeaponControlHeatseeker

Looks for targets, and after the shot fires the rockets at them one after the other. misc2 counts them
================
*/
void WeaponControlHeatseeker(sWeapon *pWeapon, u32 time)
{
    sWeaponResHeatseeker *pRes = (sWeaponResHeatseeker *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 *pTargetPos;
    f32 dist;
    sVec3 diff;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    if (pWeapon->misc3 == 0) {
        WeaponHeatseekerTargets(pWeapon, time);
    }

    if (pOwner->weaponInfo.canFire && pWeapon->fireRequest) {
        pWeapon->misc3 = 1;
        pOwner->status.weaponEnergy -= pRes->coreData.energyUse;
        pWeapon->fireRequest = 0;
    } else {
        pWeapon->fireRequest = 0;
    }

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Vec3_MulMat(&pWeapon->norm, &norm, &pOwner->mat);

    if (pWeapon->misc3 == 1) {
        if (time > pWeapon->subTimeLastSpawned + pRes->timeBetweenShots) {
            switch (pOwner->weaponInfo.lockOnHim[pWeapon->misc2].type) {
            case WEAPON_LOCK_SCENERY: {
                sDestructInstance *pInstance;

                pInstance = pOwner->weaponInfo.lockOnHim[pWeapon->misc2].pTarget;
                pTargetPos = &pInstance->pos;
                break;
            }
            case WEAPON_LOCK_OBJECT: {
                sObject *pObject;

                pObject = pOwner->weaponInfo.lockOnHim[pWeapon->misc2].pTarget;
                pTargetPos = &pObject->pos;
                break;
            }
            case WEAPON_LOCK_TURRET: {
                sWeaponLev_Instance *pInstance;

                pInstance = pOwner->weaponInfo.lockOnHim[pWeapon->misc2].pTarget;
                pTargetPos = &pInstance->pos;
                break;
            }
            case WEAPON_LOCK_BIKE: {
                sCycle *pInstance;

                pInstance = pOwner->weaponInfo.lockOnHim[pWeapon->misc2].pTarget;
                pTargetPos = &pInstance->pos;
                break;
            }
            }

            Vec3_Sub(&diff, pTargetPos, &pWeapon->pos);
            dist = Vec3_Len(&diff);

            Vec3_Copy(&pWeapon->acc, &diff);
            pWeapon->miscF = 1.0f / dist;

            if (dist < 50.0f) {
                pWeapon->miscF2 = dist / 50.0f;
            } else {
                pWeapon->miscF2 = 1.0f;
            }

            Mat33_Copy(&pWeapon->mat, &pOwner->mat);

            if (pWeapon->misc2 == 0) {
                pWeapon->misc = 0;
                pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][0], time);
                pWeapon->pWeaponSubStart->number = 0;
                pWeapon->pWeaponSubStart->pTargetPos = pTargetPos;

                WeaponBuildMat(&pWeapon->pWeaponSubStart->mat, &diff);

                WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);
            } else {
                sWeaponSub *pSub;

                pWeapon->misc = pWeapon->misc2 % 2;
                pSub = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][pWeapon->misc], time);
                pSub->number = pWeapon->misc2;
                pSub->pTargetPos = pTargetPos;

                WeaponBuildMat(&pSub->mat, &diff);

                WeaponSubControlHandover(pSub, time);
            }

            pWeapon->subTimeLastSpawned = time;

            pWeapon->misc2++;
            if (pWeapon->misc2 == pRes->coreData.numShots) {
                pWeapon->misc3 = 0;
                pWeapon->misc2 = 0;
                pOwner->weaponInfo.canFire = 0;
            }

            SoundDoubleQuadSweetener(pWeapon);
        }
    }
}

/*
================
WeaponTerminateHeatseeker

Clears the targets
================
*/
void WeaponTerminateHeatseeker(sWeapon *pWeapon, u32 time)
{
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sWeaponResHeatseeker *pRes = (sWeaponResHeatseeker *) pWeapon->pRes;
    s32 ct;

    pWeapon->target = -1;

    for (ct = 0; ct < pRes->coreData.numShots; ct++) {
        pOwner->weaponInfo.lockOnHim[ct].target = -1;
        pOwner->weaponInfo.lockOnHim[ct].pTarget = NULL;
        pOwner->weaponInfo.lockOnHim[ct].canFire = 0;
    }
}

/*
================
WeaponHeatseekerTargets

Finds everything in sight that the rockets can hit, and shares them out: a turret counts 3, a bike 2, anything else 1
================
*/
void WeaponHeatseekerTargets(sWeapon *pWeapon, u32 time)
{
    sWeaponResHeatseeker *pRes = (sWeaponResHeatseeker *) pWeapon->pRes;
    sWeaponLev_Instance *pInstance;
    sCycle *pCycle;
    sCycle *pOwner;
    s32 ct;
    s32 totalTargets;
    f32 pointsOffensive;
    f32 pointsDefensive;
    f32 pointsBikes;
    u8 subTotal;
    u8 extraBike;
    u8 extraOffensive;
    u8 extraDefensive;
    sVec3 delta;
    sVec3 norm2;
    f32 dist;
    f32 dp;
    f32 radius;
    sObject *pObject;
    sVec3 colpoi;
    sVec3 colnorm;
    int colmtl;

    totalTargets = 0;
    pointsDefensive = 0.0f;
    pointsOffensive = 0.0f;
    pointsBikes = 0.0f;

    extraBike = 0;
    extraOffensive = 0;
    extraDefensive = 0;

    pOwner = CycleGetCycle(pWeapon->owner);

    // keep the targets for a second
    if (time < pOwner->weaponInfo.reAim) {
        if (pOwner->weaponInfo.rocketBikes + pOwner->weaponInfo.rocketOffensive + pOwner->weaponInfo.rocketDefensive) {
            return;
        }
    }

    pOwner->weaponInfo.reAim = time + 1000;

    pOwner->weaponInfo.lockBikes = 0;
    pOwner->weaponInfo.lockOffensive = 0;
    pOwner->weaponInfo.lockDefensive = 0;
    pOwner->weaponInfo.rocketBikes = 0;
    pOwner->weaponInfo.rocketOffensive = 0;
    pOwner->weaponInfo.rocketDefensive = 0;

    // the part of the level that the bike is in
    if (gLevelVar.pLevelRes->pSelPtList[0]) {
        sVec3 diff;
        sSelPtItem *pItem;

        for (pItem = gLevelVar.pLevelRes->pSelPtList[0]; pItem->mask != 0xFFFFFFFF; pItem++) {
            Vec3_Sub(&diff, &pItem->pos, &pOwner->pos);

            if (Vec3_LenSquared(&diff) < pItem->radius * pItem->radius) {
                pWeapon->velLocal.x = pItem->mask;
                break;
            }
        }
    }

    radius = Math_Cos(pWeapon->pLockonParam->radius * (65536.0f / 360.0f));

    if (gLevelVar.pLevelRes->pDestruct) {
        for (ct = 0; ct < (int) gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
            if (gDestructVar.desFlags[ct] != 2) {
                Vec3_Sub(&delta, &pWeapon->pos, &gLevelVar.pLevelRes->pDestruct->pEntrys[ct].pIns->pos);
                dist = Vec3_Len(&delta);

                if (!(gLevelVar.pLevelRes->pDestruct->pEntrys[ct].pIns->selSet & (u32) pWeapon->velLocal.x)) {
                    continue;
                }

                if (dist > pWeapon->pLockonParam->range) {
                    continue;
                }

                Vec3_NormCopy(&norm2, &delta);
                dp = Vec3_Dot(&pWeapon->norm, &norm2);
                if (dp > 0.0f) {
                    continue;
                }

                if (-dp < radius) {
                    continue;
                }

                if (XG4ColRayCast(&pWeapon->pos, &gLevelVar.pLevelRes->pDestruct->pEntrys[ct].pIns->pos, &colpoi,
                        &colnorm, &colmtl)) {
                    continue;
                }

                pointsDefensive += 1.0f;

                pOwner->weaponInfo.targets[totalTargets].pTarget = gLevelVar.pLevelRes->pDestruct->pEntrys[ct].pIns;
                pOwner->weaponInfo.targets[totalTargets].type = WEAPON_LOCK_SCENERY;
                pOwner->weaponInfo.targets[totalTargets].dist = dist;
                pOwner->weaponInfo.lockDefensive++;

                totalTargets++;
            }
        }
    }

    pObject = gObjectVar.pObjectListStart;

    for (ct = 0; ct < gObjectVar.numObjects; ct++) {
        if (pObject->pRes->target) {
            if (pObject->selSet & (u32) pWeapon->velLocal.x) {
                Vec3_Sub(&delta, &pWeapon->pos, &pObject->pos);
                dist = Vec3_Len(&delta);

                if (dist > pWeapon->pLockonParam->range) {
                    pObject = pObject->pNext;
                    continue;
                }

                Vec3_NormCopy(&norm2, &delta);
                dp = Vec3_Dot(&pWeapon->norm, &norm2);
                if (dp > 0.0f) {
                    pObject = pObject->pNext;
                    continue;
                }

                if (-dp < radius) {
                    pObject = pObject->pNext;
                    continue;
                }

                if (XG4ColRayCast(&pWeapon->pos, &pObject->pos, &colpoi, &colnorm, &colmtl)) {
                    continue;    // BUG: stays at this object
                }

                pointsDefensive += 1.0f;

                pOwner->weaponInfo.targets[totalTargets].pTarget = pObject;
                pOwner->weaponInfo.targets[totalTargets].type = WEAPON_LOCK_OBJECT;
                pOwner->weaponInfo.targets[totalTargets].dist = dist;
                pOwner->weaponInfo.lockDefensive++;

                totalTargets++;
            }
        }

        pObject = pObject->pNext;
    }

    if (gLevelVar.pLevelRes->pWeaponInstances) {
        pInstance = gLevelVar.pLevelRes->pWeaponInstances->pWeaponLev_Instances;

        for (ct = 0; ct < gLevelVar.pLevelRes->pWeaponInstances->numInstances; ct++) {
            if (pInstance->pWeapon) {
                if (pInstance->selSet & (u32) pWeapon->velLocal.x) {
                    Vec3_Sub(&delta, &pWeapon->pos, &pInstance->pWeapon->pos);
                    dist = Vec3_Len(&delta);

                    if (dist > pWeapon->pLockonParam->range) {
                        pInstance++;
                        continue;
                    }

                    Vec3_NormCopy(&norm2, &delta);
                    dp = Vec3_Dot(&pWeapon->norm, &norm2);
                    if (dp > 0.0f) {
                        pInstance++;
                        continue;
                    }

                    if (-dp < radius) {
                        pInstance++;
                        continue;
                    }

                    if (XG4ColRayCast(&pWeapon->pos, &pInstance->pWeapon->pos, &colpoi, &colnorm, &colmtl)) {
                        continue;    // BUG: stays at this turret
                    }

                    pointsOffensive += 3.0f;

                    pOwner->weaponInfo.targets[totalTargets].pTarget = pInstance;
                    pOwner->weaponInfo.targets[totalTargets].type = WEAPON_LOCK_TURRET;
                    pOwner->weaponInfo.targets[totalTargets].dist = dist;
                    pOwner->weaponInfo.lockOffensive++;

                    totalTargets++;
                }
            }

            pInstance++;
        }
    } else {
        pointsOffensive = 0.0f;
    }

    for (ct = 0; ct < (int) CycleGetNumCycles(); ct++) {
        pCycle = CycleGetCycle(ct);

        if (ct == pWeapon->owner) {
            continue;
        }

        if (pCycle->status.alive) {
            continue;
        }

        if (pCycle->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
            continue;
        }

        Vec3_Sub(&delta, &pWeapon->pos, &pCycle->pos);

        Vec3_NormCopy(&norm2, &delta);
        dp = Vec3_Dot(&pWeapon->norm, &norm2);
        if (dp > 0.0f) {
            continue;
        }

        if (-dp < radius) {
            continue;
        }

        dist = Vec3_Len(&delta);
        if (dist > pWeapon->pLockonParam->range / 3.0f) {
            continue;
        }

        if (XG4ColRayCast(&pWeapon->pos, &pCycle->pos, &colpoi, &colnorm, &colmtl)) {
            continue;
        }

        pointsBikes += 2.0f;

        pOwner->weaponInfo.targets[totalTargets].pTarget = pCycle;
        pOwner->weaponInfo.targets[totalTargets].type = WEAPON_LOCK_BIKE;
        pOwner->weaponInfo.targets[totalTargets].dist = dist;
        pOwner->weaponInfo.lockBikes++;

        totalTargets++;
    }

    // share the rockets out among the kinds of target: dp is the sum of the points from here on
    dp = pointsBikes + pointsOffensive + pointsDefensive;

    if (totalTargets == 0) {
        pOwner->weaponInfo.lockOnHim[0].pTarget = NULL;
        pOwner->weaponInfo.lockOnHim[1].pTarget = NULL;
        pOwner->weaponInfo.lockOnHim[2].pTarget = NULL;
        pOwner->weaponInfo.lockOnHim[3].pTarget = NULL;
        pOwner->weaponInfo.lockOnHim[4].pTarget = NULL;
        pOwner->weaponInfo.lockOnHim[5].pTarget = NULL;

        pOwner->weaponInfo.lockOnHim[0].target = -1;
        pOwner->weaponInfo.lockOnHim[1].target = -1;
        pOwner->weaponInfo.lockOnHim[2].target = -1;
        pOwner->weaponInfo.lockOnHim[3].target = -1;
        pOwner->weaponInfo.lockOnHim[4].target = -1;
        pOwner->weaponInfo.lockOnHim[5].target = -1;

        pOwner->weaponInfo.canFire = 0;
        return;
    }

    pointsBikes *= pRes->coreData.numShots;
    pointsOffensive *= pRes->coreData.numShots;
    pointsDefensive *= pRes->coreData.numShots;

    pointsBikes /= dp;
    pointsOffensive /= dp;
    pointsDefensive /= dp;

    pOwner->weaponInfo.rocketBikes = (int) pointsBikes;
    pOwner->weaponInfo.rocketOffensive = (int) pointsOffensive;
    pOwner->weaponInfo.rocketDefensive = (int) pointsDefensive;

    pointsBikes -= pOwner->weaponInfo.rocketBikes;
    pointsOffensive -= pOwner->weaponInfo.rocketOffensive;
    pointsDefensive -= pOwner->weaponInfo.rocketDefensive;

    subTotal = pOwner->weaponInfo.rocketBikes + pOwner->weaponInfo.rocketOffensive
            + pOwner->weaponInfo.rocketDefensive;
    subTotal = pRes->coreData.numShots - subTotal;

    for (ct = 0; ct < subTotal; ct++) {
        if (!extraBike) {
            if (pointsBikes >= pointsOffensive && pointsBikes >= pointsDefensive) {
                pOwner->weaponInfo.rocketBikes++;
                extraBike = 1;
                pointsBikes = 0.0f;
                continue;
            }
        }

        if (!extraOffensive) {
            if (pointsOffensive >= pointsBikes && pointsOffensive >= pointsDefensive) {
                pOwner->weaponInfo.rocketOffensive++;
                extraOffensive = 1;
                pointsOffensive = 0.0f;
                continue;
            }
        }

        if (!extraDefensive) {
            if (pointsDefensive >= pointsBikes && pointsDefensive >= pointsOffensive) {
                pOwner->weaponInfo.rocketDefensive++;
                extraDefensive = 1;
                pointsDefensive = 0.0f;
            }
        }
    }

    WeaponHeatseekerFinalise(pOwner, pOwner->weaponInfo.rocketDefensive, pOwner->weaponInfo.lockDefensive, WEAPON_LOCK_SCENERY);
    WeaponHeatseekerFinalise(pOwner, pOwner->weaponInfo.rocketOffensive, pOwner->weaponInfo.lockOffensive, WEAPON_LOCK_TURRET);
    WeaponHeatseekerFinalise(pOwner, pOwner->weaponInfo.rocketBikes, pOwner->weaponInfo.lockBikes, WEAPON_LOCK_BIKE);

    pOwner->weaponInfo.canFire = 1;
}

/*
================
WeaponHeatseekerFinalise

Gives the rockets for one kind of target their targets. With more rockets than targets some get two
================
*/
void WeaponHeatseekerFinalise(sCycle *pOwner, s32 numRockets, s32 numLocks, s32 type)
{
    if (numRockets) {
        s32 ct2;
        s32 ct;
        s32 offset;
        s32 rocketOffset;

        switch (type) {
        case WEAPON_LOCK_SCENERY:
            offset = 0;
            rocketOffset = 0;
            break;
        case WEAPON_LOCK_TURRET:
            offset = pOwner->weaponInfo.lockDefensive;
            rocketOffset = pOwner->weaponInfo.rocketDefensive;
            break;
        case WEAPON_LOCK_BIKE:
            offset = pOwner->weaponInfo.lockDefensive + pOwner->weaponInfo.lockOffensive;
            rocketOffset = pOwner->weaponInfo.rocketDefensive + pOwner->weaponInfo.rocketOffensive;
            break;
        }

        // the nearest first. BUG: this sorts the distances, but leaves the targets where they are
        for (ct2 = offset; ct2 < offset + numLocks; ct2++) {
            for (ct = ct2; ct < offset + numLocks; ct++) {
                if (pOwner->weaponInfo.targets[ct].dist < pOwner->weaponInfo.targets[ct2].dist) {
                    f32 temp = pOwner->weaponInfo.targets[ct2].dist;

                    pOwner->weaponInfo.targets[ct2].dist = pOwner->weaponInfo.targets[ct].dist;
                    pOwner->weaponInfo.targets[ct].dist = temp;
                }
            }
        }

        for (ct = 0; ct < numRockets; ct++) {
            pOwner->weaponInfo.lockOnHim[rocketOffset + ct].target = -1;

            if (ct >= numLocks) {
                pOwner->weaponInfo.lockOnHim[rocketOffset + ct].pTarget =
                        pOwner->weaponInfo.targets[offset + ct % numLocks].pTarget;
                pOwner->weaponInfo.lockOnHim[rocketOffset + ct].type =
                        pOwner->weaponInfo.targets[offset + ct % numLocks].type;
            } else {
                pOwner->weaponInfo.lockOnHim[rocketOffset + ct].pTarget =
                        pOwner->weaponInfo.targets[offset + ct].pTarget;
                pOwner->weaponInfo.lockOnHim[rocketOffset + ct].type =
                        pOwner->weaponInfo.targets[offset + ct].type;
            }
        }
    }
}

/*
================
WeaponSetupBomb

Fires all bombs of the weapon
================
*/
void WeaponSetupBomb(sWeapon *pWeapon, u32 time)
{
    sWeaponResBomb *pRes = (sWeaponResBomb *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    SoundWeaponSetupUsTheBomb(pWeapon);

    for (ct = 0; ct < pRes->coreData.numShots; ct++) {
        pWeapon->misc = ct;

        if (ct == 0) {
            pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                    &pRes->gunOffset[CycleGetModel(pOwner)][ct], time);
        } else {
            WeaponSubAdd(pWeapon->pWeaponSubStart, pRes->coreData.pSubRes, pWeapon,
                    &pRes->gunOffset[CycleGetModel(pOwner)][ct], time);
        }
    }

    WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);

    pWeapon->subTimeLastSpawned = time;
    pWeapon->misc2 = 0;

    pOwner->status.weaponEnergy -= pRes->coreData.energyUse;
}

/*
================
WeaponControlBomb

Tells the bombs in misc2 whether the button has been let go
================
*/
void WeaponControlBomb(sWeapon *pWeapon, u32 time)
{
    if (CycleGetCycle(pWeapon->owner)->input.firePrimary) {
        pWeapon->misc2 = 0;
    } else {
        pWeapon->misc2 = 1;
    }

    WeaponSubControl(pWeapon->pWeaponSubStart, time);
}

/*
================
WeaponTerminateBomb

Has nothing to do
================
*/
void WeaponTerminateBomb(sWeapon *pWeapon, u32 time)
{
}

/*
================
WeaponSetupNuke

Launches the nuke
================
*/
void WeaponSetupNuke(sWeapon *pWeapon, u32 time)
{
    sWeaponResNuke *pRes = (sWeaponResNuke *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;
    sVec3 offset;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
    Vec3_MulMat(&offset, &pRes->gunOffset[CycleGetModel(pOwner)], &pWeapon->mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &offset);

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    pWeapon->misc = 0;

    Vec3_Copy(&pWeapon->vel, &pRes->launchVel);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

    WeaponSpawnVeffect(pWeapon, time);

    pWeapon->pXMD = pRes->pXMD;
}

/*
================
WeaponControlNuke

Updates the nuke. misc is 0 while it flies and 1 while it explodes: then it harms all other bikes near it, the more the nearer they are
================
*/
void WeaponControlNuke(sWeapon *pWeapon, u32 time)
{
    sWeaponResNuke *pRes = (sWeaponResNuke *) pWeapon->pRes;
    sCycle *pOwnerCycle = CycleGetCycle(pWeapon->owner);

    if (pWeapon->misc == 0) {
        sVec3 rayEnd = { 0.0f, -4.0f, 0.0f };
        sVec3 colpoi;
        sVec3 colnorm;
        int colmtl;
        sVec3 worldVel = { 0.0f };

        worldVel.y = -pRes->localGravity;

        Vec3_Add(&pWeapon->vel, &pWeapon->vel, &worldVel);

        if (pWeapon->vel.y < -1.0f) {
            pWeapon->vel.y = -1.0f;
        }

        worldVel.z = pOwnerCycle->physics.speed;
        Vec3_Add(&worldVel, &worldVel, &pWeapon->vel);
        Vec3_MulMat(&worldVel, &worldVel, &pWeapon->mat);
        Vec3_Add(&pWeapon->pos, &pWeapon->pos, &worldVel);

        Vec3_Copy(&pWeapon->posOld, &pWeapon->pos);

        if (pWeapon->vel.y < 0.0f) {
            Vec3_MulMat(&rayEnd, &rayEnd, &pWeapon->mat);
            Vec3_Add(&rayEnd, &rayEnd, &pWeapon->pos);

            if (XG4ColRayCast(&pWeapon->pos, &rayEnd, &colpoi, &colnorm, &colmtl)) {
                if (colmtl) {
                    f32 dist;

                    Vec3_Sub(&rayEnd, &pWeapon->pos, &colpoi);
                    dist = Vec3_Len(&rayEnd);

                    if (dist < 1.0f) {
                        u32 ct;

                        pWeapon->misc = 1;
                        pWeapon->timeWhenEnds = time + pRes->detonateLifetime;

                        for (ct = 0; ct < 2; ct++) {
                            if (XG4CameraActive(ct) == TRUE) {
                                s32 strength;
                                sVec3 delta;
                                s32 testDist = (s32) pRes->radius * 3;

                                Vec3_Sub(&delta, &gXG4CameraVar.XG4Camera[ct].pos, &pWeapon->pos);
                                dist = Vec3_Len(&delta);

                                if (dist < testDist) {
                                    strength = (testDist - dist) * 1800.0f / testDist;
                                    XG4CameraShakeSet(&gXG4CameraVar.XG4Camera[ct].shake, strength, 3, 1200, 40, 0, 0,
                                            time);
                                }
                            }
                        }

                        VeffectRemove(pWeapon->pVeffect[0]);
                        pWeapon->pVeffect[0] = NULL;

                        SoundWeaponDetonateNuke(pWeapon);

                        pWeapon->pVeffect[1] = VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes, pWeapon,
                                &pWeapon->pVeffectRes[1]->offset, &colnorm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[1], 0);
                        pWeapon->pVeffect[2] = VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, pWeapon,
                                &pWeapon->pVeffectRes[1]->offset, &colnorm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[2], 0);

                        pWeapon->pXMD = NULL;
                        return;
                    }
                }
            }
        }
    }

    if (pWeapon->misc == 1) {
        sVec3 delta;
        u32 ct;

        for (ct = 0; ct < CycleGetNumCycles(); ct++) {
            sCycle *pCycle;
            f32 dist;

            if (ct == pWeapon->owner) {
                continue;
            }

            pCycle = CycleGetCycle(ct);
            if (pCycle->status.alive) {
                continue;
            }

            Vec3_Sub(&delta, &pCycle->pos, &pWeapon->pos);
            dist = Vec3_Len(&delta);

            if (dist < pRes->radius) {
                f32 damage;

                damage = (pRes->radius - dist) * pRes->damage / pRes->radius;
                CycleDamageReceive(pCycle, damage, 0, pWeapon->owner, pWeapon->type, NULL);
            }
        }

        SoundNukeShockWaveUpdate(pWeapon, pRes->radius,
                (f32) (time + pRes->detonateLifetime - pWeapon->timeWhenEnds) / pRes->detonateLifetime);
    }

    if (time > pWeapon->timeWhenEnds) {
        SoundNukeShockWaveTerm(pWeapon);
        WeaponRemove(&pWeapon, time, 1);
    }
}

/*
================
WeaponTerminateNuke

Ends the effects
================
*/
void WeaponTerminateNuke(sWeapon *pWeapon, u32 time)
{
    u32 ct;

    for (ct = 0; ct < 12; ct++) {
        if (pWeapon->pVeffect[ct]) {
            VeffectRemove(pWeapon->pVeffect[ct]);
        }
    }
}

/*
================
WeaponSetupElectrical

Sets up an electrical weapon. miscF is the length of its beam, which grows
================
*/
void WeaponSetupElectrical(sWeapon *pWeapon, u32 time)
{
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    sVec3 tempVec;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->miscF = 1.0f;

    pWeapon->subTimeLastSpawned = 0;
    pWeapon->timeWhenStarted = time;

    pWeapon->misc = 0;
    pWeapon->misc2 = 0;
    pWeapon->misc3 = 0;
    pWeapon->miscF2 = 0.0f;

    Mat33_Copy(&pWeapon->mat, &pCycle->weaponInfo.mat);
    Vec3_Copy(&pWeapon->pos, &pCycle->pos);
    Vec3_MulMat(&tempVec, &pRes->gunOffset[CycleGetModel(pCycle)], &pWeapon->mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &tempVec);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

    WeaponVeffectElectricalMain(pWeapon, time, 0);

    pWeapon->pVeffect[0] = VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes, pWeapon, NULL, &pWeapon->norm, VEFFECT_PARENT_WEAPON,
            &pWeapon->pVeffect[0], 0);
    norm.z = pWeapon->miscF;
    Vec3_MulMat(&norm, &norm, &pWeapon->mat);
    Vec3_Add(&pWeapon->pVeffect[0]->posTarget, &pWeapon->pos, &norm);
    Mat33_Copy(&pWeapon->pVeffect[0]->matTarget, &pWeapon->mat);

    SoundWeaponSetupElectrical(pWeapon);
}

/*
================
WeaponControlElectrical1

Updates the weapon that hits one target. misc is 0 while it has none, and then says what it is: 1 a bike, 2 a turret, 3 scenery.
target has the address of it
================
*/
void WeaponControlElectrical1(sWeapon *pWeapon, u32 time)
{
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    sVec3 tempVec;
    sVec3 normAhead = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
    sVec3 beamAhead = { 0.0f };

    if (time > pWeapon->timeWhenEnds) {
        WeaponRemove(&pWeapon, time, 1);
        return;
    }

    Mat33_Copy(&pWeapon->mat, &pCycle->weaponInfo.mat);

    tempVec.x = 0.0f;
    tempVec.y = 0.0f;
    tempVec.z = 1.0f;
    Vec3_MulMat(&pWeapon->norm, &tempVec, &pWeapon->mat);

    Vec3_Copy(&pWeapon->pos, &pCycle->pos);
    Vec3_MulMat(&tempVec, &pRes->gunOffset[CycleGetModel(pCycle)], &pWeapon->mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &tempVec);

    pWeapon->miscF += pRes->growthRate;
    if (pWeapon->miscF > pRes->radius) {
        pWeapon->miscF = pRes->radius;
    }

    WeaponVeffectElectricalMain(pWeapon, time, 1);

    if (pWeapon->misc != 0) {
        if (pWeapon->misc == 1) {
            WeaponElectricalUpdateBike(pWeapon, pWeapon->miscF + 5.0f, 0);
        }
        if (pWeapon->misc == 2) {
            WeaponElectricalUpdateTurret(pWeapon, pWeapon->miscF * 2.0f, time, 0);
        }
        if (pWeapon->misc == 3) {
            WeaponElectricalUpdateScenery(pWeapon, pWeapon->miscF * 2.0f, 0);
        }
    }

    if (pWeapon->remove) {
        return;
    }

    if (pWeapon->misc == 0) {
        sCycle *pTargetBike;
        sWeaponLev_Instance *pTargetTurret;
        sDestructEntry *pTargetScenery;
        f32 distBike;
        f32 distTurret;
        sMat33 invMat;

        Mat33_CopyInverse(&invMat, &pWeapon->mat);

        beamAhead.z = pWeapon->miscF;
        Vec3_MulMat(&beamAhead, &beamAhead, &pWeapon->mat);
        Vec3_Add(&pWeapon->pVeffect[0]->posTarget, &pWeapon->pos, &beamAhead);
        Mat33_Copy(&pWeapon->pVeffect[0]->matTarget, &pWeapon->mat);

        pTargetBike = WeaponBeamColBike(&distBike, pWeapon, pWeapon->miscF, &invMat);
        if (pTargetBike) {
            WeaponElectricalStrikeBike(pWeapon, pTargetBike, distBike, time, 0);
        } else {
            pTargetTurret = WeaponBeamColTurret(&distTurret, pWeapon, pWeapon->miscF * 2.0f, &invMat);
            if (pTargetTurret) {
                WeaponElectricalStrikeTurret(pWeapon, pTargetTurret, distTurret, time, 0);
            } else {
                pTargetScenery = WeaponBeamColScenery(&distTurret, pWeapon, pWeapon->miscF * 2.0f, &invMat);
                if (pTargetScenery) {
                    WeaponElectricalStrikeScenery(pWeapon, pTargetScenery, distTurret, time, 0);
                }
            }
        }
    }

    if (pWeapon->misc != 0) {
        SoundWeaponElectricalZap(pWeapon);
    } else {
        SoundWeaponElectricalZapEnd(pWeapon);
    }
}

/*
================
WeaponElectricalStrikeBike

The beam has reached a bike. With type 1 it jumps on from there to other bikes
================
*/
void WeaponElectricalStrikeBike(sWeapon *pWeapon, sCycle *pTarget, f32 dist, u32 time, u32 type)
{
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);

    if (pTarget) {
        VeffectRemove(pWeapon->pVeffect[0]);

        pOwner->weaponInfo.electricNode[0].hitBy = pWeapon->owner;
        pOwner->weaponInfo.electricNode[0].pNext = NULL;
        pOwner->weaponInfo.electricNode[0].pPrev = NULL;
        pOwner->weaponInfo.electricNode[0].active = 1;
        pOwner->weaponInfo.electricNode[0].pTarget = pTarget;
        pOwner->weaponInfo.electricNode[0].type = WEAPON_STRUCK_BIKE;
        pOwner->weaponInfo.electricNode[0].powerScale = 1.0f;
        pOwner->weaponInfo.electricNode[0].pVeffect = VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes, pWeapon,
                &pWeapon->pVeffectRes[1]->offset, &pWeapon->norm, VEFFECT_PARENT_WEAPON, &pOwner->weaponInfo.electricNode[0].pVeffect, 0);
        pOwner->weaponInfo.electricNode[0].pVeffect->misc2 = dist / pRes->radius;

        Vec3_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->posTarget, &pTarget->pos);
        Mat33_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->matTarget, &pTarget->mat);
        pOwner->weaponInfo.electricNode[0].pVeffect->misc2 = 0.0f;

        pWeapon->misc = 1;
        pWeapon->target = (s32) pTarget;
        pWeapon->miscF = pRes->radius;
        pWeapon->miscF2 = 1.0f;

        pTarget->weaponInfo.empHitMe[pWeapon->owner] = 1;
        pTarget->weaponInfo.empHitMeTotal++;

        // from this bike to the others near it
        if (type == 1) {
            u32 ct;
            sVec3 delta;
            sCycle *pCycle;
            sVec3 norm = { 0.0f, 0.0f, 1.0f };

            for (ct = 0; ct < CycleGetNumCycles(); ct++) {
                if (ct == pWeapon->owner) {
                    continue;
                }

                pCycle = CycleGetCycle(ct);

                if (pCycle->status.alive) {
                    continue;
                }

                if (pCycle->weaponInfo.empHitMe[pWeapon->owner]) {
                    continue;
                }

                Vec3_Sub(&delta, &pCycle->pos, &pTarget->pos);

                if (Vec3_Len(&delta) < pRes->radius) {
                    sCycle *pPrev = pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2 - 1].pTarget;

                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].hitBy = pWeapon->owner;
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pNext = NULL;
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pPrev = NULL;
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].active = 1;
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pTarget = pCycle;
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].type = WEAPON_STRUCK_BIKE;
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].powerScale = 1.0f - pWeapon->miscF2 * 0.25f;
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect = VeffectAdd(
                            (u32) pWeapon->pVeffectRes[1]->pVeffectRes, pPrev, NULL, &norm, VEFFECT_PARENT_CYCLE,
                            &pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect, 0);
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->misc2 = dist / pRes->radius;

                    Vec3_Copy(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->posTarget,
                            &pCycle->pos);
                    Mat33_Copy(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->matTarget,
                            &pCycle->mat);
                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->misc2 = 0.0f;

                    pWeapon->miscF2 += 1.0f;

                    pCycle->weaponInfo.empHitMe[pWeapon->owner] = 1;
                    pCycle->weaponInfo.empHitMeTotal++;

                    if (pWeapon->type == WEAPON_ELECTRICAL2) {
                        if ((s32) pWeapon->miscF2 == 2) {
                            break;
                        }
                    }

                    if (pWeapon->type == WEAPON_ELECTRICAL3) {
                        if ((s32) pWeapon->miscF2 == 4) {
                            break;
                        }
                    }
                }
            }
        }
    }
}

/*
================
WeaponElectricalStrikeTurret

The beam has reached a turret. With type 1 it jumps on from there to other turrets
================
*/
void WeaponElectricalStrikeTurret(sWeapon *pWeapon, sWeaponLev_Instance *pTarget, f32 dist, u32 time, u32 type)
{
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);

    if (pTarget) {
        if (pTarget->pWeapon) {
            sVec3 offset = { 0.0f, 1.0f, 0.0f };

            VeffectRemove(pWeapon->pVeffect[0]);

            pOwner->weaponInfo.electricNode[0].hitBy = pWeapon->owner;
            pOwner->weaponInfo.electricNode[0].pNext = NULL;
            pOwner->weaponInfo.electricNode[0].pPrev = NULL;
            pOwner->weaponInfo.electricNode[0].active = 1;
            pOwner->weaponInfo.electricNode[0].pTarget = pTarget;
            pOwner->weaponInfo.electricNode[0].type = WEAPON_STRUCK_TURRET;
            pOwner->weaponInfo.electricNode[0].powerScale = 1.0f;
            pOwner->weaponInfo.electricNode[0].pVeffect = VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes,
                    pWeapon, &pWeapon->pVeffectRes[1]->offset, &pWeapon->norm, VEFFECT_PARENT_WEAPON,
                    &pOwner->weaponInfo.electricNode[0].pVeffect, 0);
            pOwner->weaponInfo.electricNode[0].pVeffect->misc2 = dist / pRes->radius;

            Vec3_MulMat(&offset, &offset, &pTarget->pWeapon->mat);
            Vec3_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->posTarget, &pTarget->pos);
            Vec3_Add(&pOwner->weaponInfo.electricNode[0].pVeffect->posTarget,
                    &pOwner->weaponInfo.electricNode[0].pVeffect->posTarget, &offset);
            Mat33_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->matTarget, &pTarget->pWeapon->mat);
            pOwner->weaponInfo.electricNode[0].pVeffect->misc2 = 0.0f;

            pWeapon->misc = 2;
            pWeapon->target = (s32) pTarget;
            pWeapon->miscF = pRes->radius;
            pWeapon->miscF2 = 1.0f;

            // from this turret to the others near it
            if (type == 1) {
                s32 ct;
                sVec3 delta;
                sWeaponLev_Instance *pInstance;

                if (gLevelVar.pLevelRes->pWeaponInstances) {
                    pInstance = gLevelVar.pLevelRes->pWeaponInstances->pWeaponLev_Instances;

                    for (ct = 0; ct < gLevelVar.pLevelRes->pWeaponInstances->numInstances; ct++) {
                        if (pInstance == pTarget) {
                            pInstance++;
                            continue;
                        }

                        if (!pInstance->pWeapon) {
                            pInstance++;
                            continue;
                        }

                        Vec3_Sub(&delta, &pInstance->pos, &pTarget->pos);

                        // BUG: a turret that is too far away isn't passed over, so the loop stays at it to the end
                        if (Vec3_Len(&delta) < pRes->radius * 2.0f) {
                            sWeaponLev_Instance *pPrev =
                                    pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2 - 1].pTarget;

                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].hitBy = pWeapon->owner;
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pNext = NULL;
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pPrev = NULL;
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].active = 1;
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pTarget = pInstance;
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].type = WEAPON_STRUCK_TURRET;
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].powerScale
                                    = 1.0f - pWeapon->miscF2 * 0.25f;
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect = VeffectAdd(
                                    (u32) pWeapon->pVeffectRes[1]->pVeffectRes, pPrev->pWeapon,
                                    &pWeapon->pVeffectRes[1]->offset, &pPrev->pWeapon->norm, VEFFECT_PARENT_WEAPON,
                                    &pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect, 0);
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->misc2
                                    = dist / pRes->radius;

                            Vec3_MulMat(&offset, &offset, &pInstance->pWeapon->mat);
                            Vec3_Copy(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->posTarget,
                                    &pInstance->pWeapon->pos);
                            Vec3_Add(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->posTarget,
                                    &pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->posTarget,
                                    &offset);
                            Mat33_Copy(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->matTarget,
                                    &pInstance->pWeapon->mat);
                            pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->misc2 = 0.0f;

                            pWeapon->miscF2 += 1.0f;

                            if (pWeapon->type == WEAPON_ELECTRICAL2) {
                                if ((s32) pWeapon->miscF2 == 2) {
                                    break;
                                }
                            }

                            if (pWeapon->type == WEAPON_ELECTRICAL3) {
                                if ((s32) pWeapon->miscF2 == 4) {
                                    break;
                                }
                            }

                            pInstance++;
                        }
                    }
                }
            }
        }
    }
}

/*
================
WeaponElectricalStrikeScenery

The beam has reached an object of the scenery. With type 1 it jumps on from there to others
================
*/
void WeaponElectricalStrikeScenery(sWeapon *pWeapon, sDestructEntry *pScenery, f32 dist, u32 time, u32 type)
{
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);

    if (pScenery) {
        if (!gDestructVar.desFlags[pScenery->entryNum]) {
            sVec3 offset = { 0.0f, 1.0f, 0.0f };
            sVeffect *pVeffect;

            VeffectRemove(pWeapon->pVeffect[0]);

            pOwner->weaponInfo.electricNode[0].hitBy = pWeapon->owner;
            pOwner->weaponInfo.electricNode[0].pNext = NULL;
            pOwner->weaponInfo.electricNode[0].pPrev = NULL;
            pOwner->weaponInfo.electricNode[0].active = 1;
            pOwner->weaponInfo.electricNode[0].pTarget = pScenery;
            pOwner->weaponInfo.electricNode[0].type = WEAPON_STRUCK_SCENERY;
            pOwner->weaponInfo.electricNode[0].powerScale = 1.0f;
            pVeffect = VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes, pWeapon,
                    &pWeapon->pVeffectRes[1]->offset, &pWeapon->norm, VEFFECT_PARENT_WEAPON,
                    &pOwner->weaponInfo.electricNode[0].pVeffect, 0);
            pOwner->weaponInfo.electricNode[0].pVeffect = pVeffect;

            pVeffect->misc2 = dist / pRes->radius;

            Vec3_MulMat(&offset, &offset, &pScenery->pIns->mat);
            Vec3_Copy(&pVeffect->posTarget, &pScenery->pIns->pos);
            Vec3_Add(&pVeffect->posTarget, &pVeffect->posTarget, &offset);
            Mat33_Copy(&pVeffect->matTarget, &pScenery->pIns->mat);

            pVeffect->misc2 = 0.0f;

            pWeapon->misc = 3;
            pWeapon->miscF = pRes->radius;
            pWeapon->target = (s32) pScenery;
            pWeapon->miscF2 = 1.0f;

            // from this object to the others near it
            if (type == 1) {
                u32 ct;
                sVec3 delta;
                sDestructEntry *pInstance;

                for (ct = 0; ct < gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
                    pInstance = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

                    if (gDestructVar.desFlags[ct]) {
                        continue;
                    }

                    if (pInstance == pScenery) {
                        continue;
                    }

                    Vec3_Sub(&delta, &pInstance->pIns->pos, &pScenery->pIns->pos);

                    if (Vec3_Len(&delta) < pRes->radius * 2.0f) {
                        sVec3 norm = { 0.0f, 0.0f, 1.0f };
                        sVec3 offset = { 0.0f, 1.0f, 0.0f };
                        sDestructEntry *pPrev = pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2 - 1].pTarget;

                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].hitBy = pWeapon->owner;
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pNext = NULL;
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pPrev = NULL;
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].active = 1;
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pTarget = pInstance;
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].type = WEAPON_STRUCK_SCENERY;
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].powerScale
                                = 1.0f - pWeapon->miscF2 * 0.25f;
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect = VeffectAdd(
                                (u32) pWeapon->pVeffectRes[1]->pVeffectRes, &pPrev->pIns->pos,
                                &pWeapon->pVeffectRes[1]->offset, &norm, VEFFECT_PARENT_POS,
                                &pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect, 0);
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->misc2 = dist / pRes->radius;

                        Vec3_MulMat(&offset, &offset, &pInstance->pIns->mat);
                        Vec3_Copy(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->posTarget,
                                &pInstance->pIns->pos);
                        Vec3_Add(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->posTarget,
                                &pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->posTarget, &offset);
                        Mat33_Copy(&pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->matTarget,
                                &pInstance->pIns->mat);
                        pOwner->weaponInfo.electricNode[(s32) pWeapon->miscF2].pVeffect->misc2 = 0.0f;

                        pWeapon->miscF2 += 1.0f;

                        if (pWeapon->type == WEAPON_ELECTRICAL2) {
                            if ((s32) pWeapon->miscF2 == 2) {
                                break;
                            }
                        }

                        if (pWeapon->type == WEAPON_ELECTRICAL3) {
                            if ((s32) pWeapon->miscF2 == 4) {
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
}

/*
================
WeaponElectricalUpdateBike

Harms the bikes in the chain and moves the beams along with them. A beam breaks when it gets longer than dist
================
*/
void WeaponElectricalUpdateBike(sWeapon *pWeapon, f32 dist, u32 type)
{
    sCycle *pCycle = (sCycle *) pWeapon->target;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    u32 chainBreak = 0;

    if (type == 0) {
        sVec3 delta;

        Vec3_Sub(&delta, &pWeapon->pos, &pCycle->pos);

        if (Vec3_Len(&delta) > dist) {
            VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
            pOwner->weaponInfo.electricNode[0].hitBy = -1;
            pOwner->weaponInfo.electricNode[0].pTarget = NULL;

            pCycle->weaponInfo.empHitMe[pWeapon->owner] = 0;
            pCycle->weaponInfo.empHitMeTotal--;

            pWeapon->timeWhenEnds = 0;
            return;
        }

        Vec3_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->posTarget, &pCycle->pos);
        Mat33_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->matTarget, &pCycle->mat);
        pOwner->weaponInfo.electricNode[0].pVeffect->misc2 = 0.0f;

        CycleDamageReceive(pCycle, pRes->damage, pWeapon->quad, pWeapon->owner, pWeapon->type, NULL);

        if (pCycle->status.alive) {
            if (pOwner->weaponInfo.electricNode[0].pVeffect) {
                VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
                pOwner->weaponInfo.electricNode[0].hitBy = -1;
                pOwner->weaponInfo.electricNode[0].pTarget = NULL;

                pCycle->weaponInfo.empHitMe[pWeapon->owner] = 0;
                pCycle->weaponInfo.empHitMeTotal--;
            }

            pWeapon->timeWhenEnds = 0;
        }

        if (pOwner->items.justUpgraded) {
            pOwner->items.justUpgraded = 0;
            return;
        }
    } else {
        s32 ct;
        s32 limit;

        limit = pWeapon->miscF2;

        for (ct = 0; ct < limit; ct++) {
            sVec3 delta;

            pCycle = pOwner->weaponInfo.electricNode[ct].pTarget;

            if (ct == 0) {
                Vec3_Sub(&delta, &pWeapon->pos, &pCycle->pos);
            } else {
                sCycle *pPrev = pOwner->weaponInfo.electricNode[ct - 1].pTarget;

                Vec3_Sub(&delta, &pPrev->pos, &pCycle->pos);
            }

            if (Vec3_Len(&delta) > dist) {
                VeffectRemove(pOwner->weaponInfo.electricNode[ct].pVeffect);
                pOwner->weaponInfo.electricNode[ct].hitBy = -1;

                pCycle->weaponInfo.empHitMe[pWeapon->owner] = 0;
                pCycle->weaponInfo.empHitMeTotal--;

                pOwner->weaponInfo.electricNode[ct].active = 2;
                chainBreak = 1;
            }

            if (chainBreak) {
                continue;
            }

            Vec3_Copy(&pOwner->weaponInfo.electricNode[ct].pVeffect->posTarget, &pCycle->pos);
            Mat33_Copy(&pOwner->weaponInfo.electricNode[ct].pVeffect->matTarget, &pCycle->mat);
            pOwner->weaponInfo.electricNode[ct].pVeffect->misc2 = 0.0f;

            CycleDamageReceive(pCycle, pRes->damage * pOwner->weaponInfo.electricNode[ct].powerScale, pWeapon->quad,
                    pWeapon->owner, pWeapon->type, NULL);

            if (pCycle->status.alive) {
                if (pOwner->weaponInfo.electricNode[ct].pVeffect) {
                    VeffectRemove(pOwner->weaponInfo.electricNode[ct].pVeffect);
                    pOwner->weaponInfo.electricNode[ct].hitBy = -1;

                    pCycle->weaponInfo.empHitMe[pWeapon->owner] = 0;
                    pCycle->weaponInfo.empHitMeTotal--;
                }

                pOwner->weaponInfo.electricNode[ct].active = 2;
                chainBreak = 1;
            }

            if (pOwner->items.justUpgraded) {
                pOwner->items.justUpgraded = 0;
                return;
            }
        }

        // take the nodes out that are marked
        if (chainBreak) {
            s32 num = pWeapon->miscF2;

            for (ct = 0; ct < num; ct++) {
                if (pOwner->weaponInfo.electricNode[ct].active == 2) {
                    s32 ct2;

                    for (ct2 = ct; ct2 < (s32) pWeapon->miscF2 - 1; ct2++) {
                        memcpy(&pOwner->weaponInfo.electricNode[ct2], &pOwner->weaponInfo.electricNode[ct2 + 1],
                                sizeof(sWeaponElectricNode));
                        if (pOwner->weaponInfo.electricNode[ct2].pVeffect) {
                            pOwner->weaponInfo.electricNode[ct2].pVeffect->pOriginator =
                                    &pOwner->weaponInfo.electricNode[ct2].pVeffect;
                        }
                    }

                    if (ct == 0 && pOwner->weaponInfo.electricNode[0].pVeffect) {
                        pOwner->weaponInfo.electricNode[0].pVeffect->pParent = pWeapon;
                        pOwner->weaponInfo.electricNode[0].pVeffect->parentType = VEFFECT_PARENT_WEAPON;
                        Vec3_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->posOffset,
                                &pWeapon->pVeffectRes[1]->offset);
                        Vec3_Copy(&pOwner->weaponInfo.electricNode[0].pVeffect->norm, &pWeapon->norm);
                        pWeapon->target = (s32) pOwner->weaponInfo.electricNode[0].pTarget;
                    } else {
                        if (ct < (s32) pWeapon->miscF2 - 1 && pOwner->weaponInfo.electricNode[ct].pVeffect) {
                            sCycle *pTarg = pOwner->weaponInfo.electricNode[ct - 1].pTarget;

                            pOwner->weaponInfo.electricNode[ct].pVeffect->pParent = pTarg;
                        }
                    }

                    pWeapon->miscF2 -= 1.0f;
                }
            }

            if (pWeapon->miscF2 == 0.0f) {
                pWeapon->timeWhenEnds = 0;
            }
        }
    }
}

/*
================
WeaponElectricalUpdateTurret

The same for turrets. acc.x is what is left of a turret's energy
================
*/
void WeaponElectricalUpdateTurret(sWeapon *pWeapon, f32 dist, u32 time, u32 type)
{
    sWeaponLev_Instance *pTurret = (sWeaponLev_Instance *) pWeapon->target;
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    u32 chainBreak = 0;

    if (type == 0) {
        if (pTurret->pWeapon) {
            if (pOwner->weaponInfo.electricNode[0].hitBy == pWeapon->owner) {
                if (pOwner->weaponInfo.electricNode[0].pVeffect) {
                    sVec3 offset = { 0.0f, 1.0f, 0.0f };    // unused in the original as well
                    sVec3 norm = { 0.0f, 0.0f, 1.0f };
                    sVec3 delta;

                    Vec3_Sub(&delta, &pWeapon->pos, &pTurret->pWeapon->pos);

                    if (Vec3_Len(&delta) > dist) {
                        VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
                        pOwner->weaponInfo.electricNode[0].hitBy = -1;

                        pWeapon->timeWhenEnds = 0;
                        return;
                    }

                    pTurret->pWeapon->acc.x -= pRes->damage;
                    if (pTurret->pWeapon->acc.x <= 0.0f) {
                        VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
                        pOwner->weaponInfo.electricNode[0].hitBy = -1;

                        pWeapon->timeWhenEnds = 0;

                        VeffectAdd((u32) pTurret->pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &pTurret->pWeapon->pos,
                                &norm, VEFFECT_PARENT_POS, NULL, 0);
                        WeaponRemove(&pTurret->pWeapon, time, 1);
                        pTurret->pWeapon = NULL;
                    }
                }

                if (pOwner->items.justUpgraded) {
                    pOwner->items.justUpgraded = 0;
                    return;
                }
            }
        }
    } else {
        s32 ct;

        for (ct = 0; ct < (s32) pWeapon->miscF2; ct++) {
            sWeaponLev_Instance *pTarget = pOwner->weaponInfo.electricNode[ct].pTarget;
            sWeaponElectricNode *pNode = &pOwner->weaponInfo.electricNode[ct];

            if (pTarget->pWeapon) {
                if (pNode->hitBy == pWeapon->owner) {
                    if (pNode->pVeffect) {
                        sVec3 offset = { 0.0f, 1.0f, 0.0f };    // unused in the original as well
                        sVec3 norm = { 0.0f, 0.0f, 1.0f };
                        sVec3 delta;

                        if (ct == 0) {
                            Vec3_Sub(&delta, &pWeapon->pos, &pTarget->pWeapon->pos);

                            if (Vec3_Len(&delta) > dist) {
                                VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
                                pOwner->weaponInfo.electricNode[0].hitBy = -1;

                                pWeapon->timeWhenEnds = 0;
                                return;
                            }
                        }

                        pTarget->pWeapon->acc.x -= pRes->damage * pOwner->weaponInfo.electricNode[ct].powerScale;
                        if (pTarget->pWeapon->acc.x <= 0.0f) {
                            VeffectRemove(pOwner->weaponInfo.electricNode[ct].pVeffect);
                            pOwner->weaponInfo.electricNode[ct].hitBy = -1;

                            VeffectAdd((u32) pTarget->pWeapon->pVeffectRes[2]->pVeffectRes, NULL,
                                    &pTarget->pWeapon->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
                            WeaponRemove(&pTarget->pWeapon, time, 1);
                            pTarget->pWeapon = NULL;

                            pOwner->weaponInfo.electricNode[ct].active = 2;

                            chainBreak = 1;
                        }
                    }

                    if (pOwner->items.justUpgraded) {
                        pOwner->items.justUpgraded = 0;
                        return;
                    }
                }
            }
        }

        // take the nodes out that are marked
        if (chainBreak) {
            for (ct = 0; ct < (s32) pWeapon->miscF2; ct++) {
                if (pOwner->weaponInfo.electricNode[ct].active == 2) {
                    s32 ct2;

                    for (ct2 = ct; ct2 < (s32) pWeapon->miscF2 - 1; ct2++) {
                        memcpy(&pOwner->weaponInfo.electricNode[ct2], &pOwner->weaponInfo.electricNode[ct2 + 1],
                                sizeof(sWeaponElectricNode));
                        if (pOwner->weaponInfo.electricNode[ct2].pVeffect) {
                            pOwner->weaponInfo.electricNode[ct2].pVeffect->pOriginator =
                                    &pOwner->weaponInfo.electricNode[ct2].pVeffect;
                        }
                    }

                    if (ct == 0 && pOwner->weaponInfo.electricNode[0].pVeffect) {
                        pOwner->weaponInfo.electricNode[0].pVeffect->pParent = pWeapon;
                    } else {
                        if (ct < (s32) pWeapon->miscF2 - 1 && pOwner->weaponInfo.electricNode[ct].pVeffect) {
                            sWeaponLev_Instance *pWeapTarg = pOwner->weaponInfo.electricNode[ct - 1].pTarget;

                            pOwner->weaponInfo.electricNode[ct].pVeffect->pParent = pWeapTarg->pWeapon;
                        }
                    }

                    pWeapon->miscF2 -= 1.0f;
                }
            }

            if (pWeapon->miscF2 == 0.0f) {
                pWeapon->timeWhenEnds = 0;
            }
        }
    }
}

/*
================
WeaponElectricalUpdateScenery

The same for scenery
================
*/
void WeaponElectricalUpdateScenery(sWeapon *pWeapon, f32 dist, u32 type)
{
    sDestructEntry *pScenery = (sDestructEntry *) pWeapon->target;
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    u32 chainBreak = 0;

    if (type == 0) {
        if (!gDestructVar.desFlags[pScenery->entryNum]) {
            if (pOwner->weaponInfo.electricNode[0].hitBy == pWeapon->owner) {
                if (pOwner->weaponInfo.electricNode[0].pVeffect) {
                    sVec3 offset = { 0.0f, 1.0f, 0.0f };    // unused in the original as well
                    sVec3 norm = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
                    sVec3 delta;

                    Vec3_Sub(&delta, &pWeapon->pos, &pScenery->pIns->pos);
                    pWeapon->miscF = Vec3_Len(&delta);

                    if (pWeapon->miscF > dist) {
                        VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
                        pOwner->weaponInfo.electricNode[0].hitBy = -1;

                        pWeapon->timeWhenEnds = 0;
                        return;
                    }

                    DestructDamageReceive(pScenery->entryNum, pRes->damage * 3.0f, pOwner->items.quad, pWeapon->owner);
                }

                if (pOwner->items.justUpgraded) {
                    pOwner->items.justUpgraded = 0;
                    return;
                }
            }
        } else {
            // it is gone: back to the open beam
            sVec3 norm = { 0.0f, 0.0f, 1.0f };

            VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
            pOwner->weaponInfo.electricNode[0].hitBy = -1;
            pWeapon->misc = 0;

            pWeapon->pVeffect[0] = VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes, pWeapon, NULL,
                    &pWeapon->norm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[0], 0);
            norm.z = pWeapon->miscF;
            Vec3_MulMat(&norm, &norm, &pWeapon->mat);
            Vec3_Add(&pWeapon->pVeffect[0]->posTarget, &pWeapon->pos, &norm);
            Mat33_Copy(&pWeapon->pVeffect[0]->matTarget, &pWeapon->mat);
        }
    } else {
        s32 ct;

        for (ct = 0; ct < (s32) pWeapon->miscF2; ct++) {
            sDestructEntry *pScenery = pOwner->weaponInfo.electricNode[ct].pTarget;
            sWeaponElectricNode *pNode = &pOwner->weaponInfo.electricNode[ct];

            if (!gDestructVar.desFlags[pScenery->entryNum]) {
                if (pNode->hitBy == pWeapon->owner) {
                    if (pNode->pVeffect) {
                        sVec3 offset = { 0.0f, 1.0f, 0.0f };    // unused in the original as well
                        sVec3 norm = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
                        sVec3 delta;

                        if (ct == 0) {
                            Vec3_Sub(&delta, &pWeapon->pos, &pScenery->pIns->pos);

                            if (Vec3_Len(&delta) > dist) {
                                VeffectRemove(pOwner->weaponInfo.electricNode[0].pVeffect);
                                pOwner->weaponInfo.electricNode[0].hitBy = -1;

                                pWeapon->timeWhenEnds = 0;
                                return;
                            }
                        }

                        DestructDamageReceive(pScenery->entryNum,
                                pRes->damage * pOwner->weaponInfo.electricNode[ct].powerScale * 3.0f,
                                pOwner->items.quad, pWeapon->owner);

                        if (gDestructVar.desFlags[pScenery->entryNum]) {
                            VeffectRemove(pOwner->weaponInfo.electricNode[ct].pVeffect);
                            pOwner->weaponInfo.electricNode[ct].hitBy = -1;
                            pOwner->weaponInfo.electricNode[ct].active = 2;
                            chainBreak = 1;
                        }
                    }

                    if (pOwner->items.justUpgraded) {
                        pOwner->items.justUpgraded = 0;
                        return;
                    }
                }
            }
        }

        // take the nodes out that are marked
        if (chainBreak) {
            for (ct = 0; ct < (s32) pWeapon->miscF2; ct++) {
                if (pOwner->weaponInfo.electricNode[ct].active == 2) {
                    s32 ct2;

                    for (ct2 = ct; ct2 < (s32) pWeapon->miscF2 - 1; ct2++) {
                        memcpy(&pOwner->weaponInfo.electricNode[ct2], &pOwner->weaponInfo.electricNode[ct2 + 1],
                                sizeof(sWeaponElectricNode));
                        if (pOwner->weaponInfo.electricNode[ct2].pVeffect) {
                            pOwner->weaponInfo.electricNode[ct2].pVeffect->pOriginator =
                                    &pOwner->weaponInfo.electricNode[ct2].pVeffect;
                        }
                    }

                    if (ct == 0 && pOwner->weaponInfo.electricNode[0].pVeffect) {
                        pOwner->weaponInfo.electricNode[0].pVeffect->pParent = pWeapon;
                    } else {
                        if (ct < (s32) pWeapon->miscF2 - 1 && pOwner->weaponInfo.electricNode[ct].pVeffect) {
                            sDestructEntry *pScenery = pOwner->weaponInfo.electricNode[ct - 1].pTarget;

                            pOwner->weaponInfo.electricNode[ct].pVeffect->pParent = pScenery;
                        }
                    }

                    pWeapon->miscF2 -= 1.0f;
                }
            }

            if (pWeapon->miscF2 == 0.0f) {
                pWeapon->timeWhenEnds = 0;
            }
        }
    }
}

/*
================
WeaponElectricalChainOriginator

The bike that the last beam of the chain comes from. The numbers of the bikes are in acc and velLocal
================
*/
sCycle *WeaponElectricalChainOriginator(sWeapon *pWeapon)
{
    sCycle *pCycle = NULL;

    switch (pWeapon->misc3) {
    case 0:
        break;
    case 1:
        pCycle = CycleGetCycle(pWeapon->acc.x);
        break;
    case 2:
        pCycle = CycleGetCycle(pWeapon->acc.y);
        break;
    case 3:
        pCycle = CycleGetCycle(pWeapon->acc.z);
        break;
    case 4:
        pCycle = CycleGetCycle(pWeapon->velLocal.x);
        break;
    case 5:
        pCycle = CycleGetCycle(pWeapon->velLocal.y);
        break;
    case 6:
        pCycle = CycleGetCycle(pWeapon->velLocal.z);
        break;
    }

    return pCycle;
}

/*
================
WeaponControlElectrical2

Updates the weapons that hit several targets in a chain. Otherwise like WeaponControlElectrical1
================
*/
void WeaponControlElectrical2(sWeapon *pWeapon, u32 time)
{
    sWeaponResElectrical *pRes = (sWeaponResElectrical *) pWeapon->pRes;
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    sVec3 tempVec;
    sVec3 normAhead = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
    sVec3 beamAhead = { 0.0f };

    if (time > pWeapon->timeWhenEnds) {
        WeaponRemove(&pWeapon, time, 1);
        return;
    }

    Mat33_Copy(&pWeapon->mat, &pCycle->weaponInfo.mat);

    tempVec.x = 0.0f;
    tempVec.y = 0.0f;
    tempVec.z = 1.0f;
    Vec3_MulMat(&pWeapon->norm, &tempVec, &pWeapon->mat);

    Vec3_Copy(&pWeapon->pos, &pCycle->pos);
    Vec3_MulMat(&tempVec, &pRes->gunOffset[CycleGetModel(pCycle)], &pWeapon->mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &tempVec);

    pWeapon->miscF += pRes->growthRate;
    if (pWeapon->miscF > pRes->radius) {
        pWeapon->miscF = pRes->radius;
    }

    WeaponVeffectElectricalMain(pWeapon, time, 1);

    if (pWeapon->misc != 0) {
        if (pWeapon->misc == 1) {
            WeaponElectricalUpdateBike(pWeapon, pWeapon->miscF + 5.0f, 1);
        }
        if (pWeapon->misc == 2) {
            WeaponElectricalUpdateTurret(pWeapon, pWeapon->miscF * 2.0f, time, 1);
        }
        if (pWeapon->misc == 3) {
            WeaponElectricalUpdateScenery(pWeapon, pWeapon->miscF * 2.0f, 1);
        }
    }

    if (pWeapon->remove) {
        return;
    }

    if (pWeapon->misc == 0) {
        sCycle *pTargetBike;
        sWeaponLev_Instance *pTargetTurret;
        sDestructEntry *pTargetScenery;
        f32 distBike;
        f32 distTurret;
        sMat33 invMat;

        Mat33_CopyInverse(&invMat, &pWeapon->mat);

        beamAhead.z = pWeapon->miscF;
        Vec3_MulMat(&beamAhead, &beamAhead, &pWeapon->mat);
        Vec3_Add(&pWeapon->pVeffect[0]->posTarget, &pWeapon->pos, &beamAhead);
        Mat33_Copy(&pWeapon->pVeffect[0]->matTarget, &pWeapon->mat);

        pTargetBike = WeaponBeamColBike(&distBike, pWeapon, pWeapon->miscF, &invMat);
        if (pTargetBike) {
            WeaponElectricalStrikeBike(pWeapon, pTargetBike, distBike, time, 1);
        } else {
            pTargetTurret = WeaponBeamColTurret(&distTurret, pWeapon, pWeapon->miscF * 2.0f, &invMat);
            if (pTargetTurret) {
                WeaponElectricalStrikeTurret(pWeapon, pTargetTurret, distTurret, time, 1);
            } else {
                pTargetScenery = WeaponBeamColScenery(&distTurret, pWeapon, pWeapon->miscF * 2.0f, &invMat);
                if (pTargetScenery) {
                    WeaponElectricalStrikeScenery(pWeapon, pTargetScenery, distTurret, time, 1);
                }
            }
        }
    }

    if (pWeapon->misc != 0) {
        SoundWeaponElectricalZap(pWeapon);
    } else {
        SoundWeaponElectricalZapEnd(pWeapon);
    }
}

/*
================
WeaponElectricalChainUpdate

Does nothing in this release
================
*/
s32 WeaponElectricalChainUpdate(sWeapon *pWeapon, s32 breakNum)
{
    return 0;
}

/*
================
WeaponTerminateElectrical

Lets go of all targets and ends the effects and sounds
================
*/
void WeaponTerminateElectrical(sWeapon *pWeapon, u32 time)
{
    s32 ct;
    s32 limit;
    sCycle *pCycle = CycleGetCycle(pWeapon->owner);
    sCycle *pTarget;

    limit = pWeapon->miscF2;

    for (ct = 0; ct < limit; ct++) {
        if (pCycle->weaponInfo.electricNode[ct].type == WEAPON_STRUCK_BIKE) {
            pTarget = pCycle->weaponInfo.electricNode[ct].pTarget;

            if (pTarget) {
                pTarget->weaponInfo.empHitMe[pWeapon->owner] = 0;
                pTarget->weaponInfo.empHitMeTotal--;
            }
        }

        if (pCycle->weaponInfo.electricNode[ct].pVeffect) {
            VeffectRemove(pCycle->weaponInfo.electricNode[ct].pVeffect);
        }
        pCycle->weaponInfo.electricNode[ct].pTarget = NULL;
        pCycle->weaponInfo.electricNode[ct].hitBy = -1;
    }

    SoundWeaponTerminateElectrical(pWeapon);

    WeaponVeffectElectricalMain(pWeapon, time, 2);

    if (pWeapon->pVeffect[0]) {
        VeffectRemove(pWeapon->pVeffect[0]);
    }
}

/*
================
WeaponVeffectElectricalMain

The four sparks around the bike. mode is 0 to add them, 1 to move them about and 2 to remove them
================
*/
void WeaponVeffectElectricalMain(sWeapon *pWeapon, u32 time, s32 mode)
{
    s32 ct;

    if (mode == 0) {
        sVec3 offset = { -0.25f, -0.4f, 0.4f };
        sVec3 norm = { 0.0f, 0.0f, 1.0f };

        Vec3_MulMat(&norm, &norm, &pWeapon->mat);

        pWeapon->pVeffect[3] = VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, pWeapon, &offset, &norm, VEFFECT_PARENT_WEAPON,
                &pWeapon->pVeffect[3], 0);

        offset.x = 0.25f;
        pWeapon->pVeffect[4] = VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, pWeapon, &offset, &norm, VEFFECT_PARENT_WEAPON,
                &pWeapon->pVeffect[4], 0);

        offset.z = -1.58f;
        pWeapon->pVeffect[5] = VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, pWeapon, &offset, &norm, VEFFECT_PARENT_WEAPON,
                &pWeapon->pVeffect[5], 0);

        offset.x = -0.25f;
        pWeapon->pVeffect[6] = VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, pWeapon, &offset, &norm, VEFFECT_PARENT_WEAPON,
                &pWeapon->pVeffect[6], 0);

        mode = 1;
    }

    if (mode == 1) {
        sVec3 posTarget;
        u32 time2 = time - pWeapon->timeWhenStarted;
        f32 length;

        length = time2 / 1000 * 0.3f;
        if (length > 0.3f) {
            length = 0.3f;
        }
        if (length < 0.15f) {
            length = 0.15f;
        }

        if (time2 > 100) {
            for (ct = 3; ct < 7; ct++) {
                posTarget.x = VeffectRandom(-length, length);
                posTarget.y = VeffectRandom(-length, length);
                posTarget.z = VeffectRandom(-length, length);

                Vec3_Add(&pWeapon->pVeffect[ct]->posTarget, &pWeapon->pVeffect[ct]->pos, &posTarget);

                pWeapon->pVeffect[ct]->colourOverride = 0;
            }
        } else {
            // hidden for the first moment
            for (ct = 3; ct < 7; ct++) {
                pWeapon->pVeffect[ct]->colourOverride = 0x01010101;
            }
        }
    }

    if (mode == 2) {
        for (ct = 3; ct < 7; ct++) {
            VeffectRemove(pWeapon->pVeffect[ct]);
        }
    }
}

/*
================
WeaponSetupEnergy

Sets up an energy weapon
================
*/
void WeaponSetupEnergy(sWeapon *pWeapon, u32 time)
{
    sWeaponResEnergy *pRes = (sWeaponResEnergy *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sVec3 offset;

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = 0;

    Vec3_MulMat(&offset, &pRes->gunOffset[CycleGetModel(pOwner)][2], &pOwner->weaponInfo.mat);
    Vec3_Add(&pWeapon->pos, &pOwner->pos, &offset);
    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

    pWeapon->misc = 0;
    pWeapon->miscF2 = 0.0f;
    pWeapon->miscF = 0.0f;

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }
    WeaponSpawnVeffect(pWeapon, time);

    SoundWeaponEnergySetup(pWeapon);
}

/*
================
WeaponControlEnergy

Updates an energy weapon, which fires left and right in turn. misc is 0 while it spins up, 1 while it fires and 2 while it runs down
================
*/
void WeaponControlEnergy(sWeapon *pWeapon, u32 time)
{
    sWeaponResEnergy *pRes = (sWeaponResEnergy *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 rayStart = { 0.0f };
    sVec3 rayEnd = { 0.0f };
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    s32 whichSide;
    f32 flashTime = 25.0f;

    Vec3_MulMat(&rayStart, &pRes->gunOffset[CycleGetModel(pOwner)][2], &pOwner->weaponInfo.mat);
    Vec3_Add(&pWeapon->pos, &pOwner->pos, &rayStart);
    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

    if (pOwner->items.pPrimary->doubleHit) {
        flashTime = 12.5f;
    }

    if (pWeapon->misc == 0) {
        if (pWeapon->timeWhenStarted + pRes->spinupTime > time) {
            return;
        } else {
            pWeapon->misc = 1;
        }
    }

    if (pWeapon->misc == 2) {
        // BUG: compares a duration with a time
        if (pWeapon->timeWhenStarted > pRes->spindownTime) {
            WeaponRemove(&pWeapon, time, 1);
            return;
        }
    }

    if (pWeapon->misc == 1) {
        if (time > pWeapon->miscF) {
            if (pWeapon->pVeffect[0]) {
                VeffectRemove(pWeapon->pVeffect[0]);
                pWeapon->pVeffect[0] = NULL;
            }
        }
        if (time > pWeapon->miscF2) {
            if (pWeapon->pVeffect[1]) {
                VeffectRemove(pWeapon->pVeffect[1]);
                pWeapon->pVeffect[1] = NULL;
            }
        }

        if (pWeapon->fireRequest == 1) {
            sWeaponSub *pNewSub;

            pWeapon->parentSpeed = Vec3_Len(&pOwner->physics.baseVel);

            whichSide = pWeapon->pHeld->whichSide & 1;

            if (!pWeapon->pWeaponSubStart) {
                pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][whichSide], time);
                pWeapon->pWeaponSubStart->misc = 0;

                if (pWeapon->pVeffect[whichSide]) {
                    VeffectRemove(pWeapon->pVeffect[whichSide]);
                }

                pWeapon->pVeffect[whichSide] = VeffectAdd((u32) pWeapon->pVeffectRes[whichSide]->pVeffectRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][whichSide], &pWeapon->norm, VEFFECT_PARENT_WEAPON,
                        &pWeapon->pVeffect[whichSide], 0);
                pWeapon->miscF = time + flashTime;

                pNewSub = pWeapon->pWeaponSubStart;
            } else {
                sWeaponSub *pSub;

                pSub = WeaponSubAdd(pWeapon->pWeaponSubEnd, pRes->coreData.pSubRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][whichSide], time);
                pSub->misc = 0;

                if (pWeapon->pVeffect[whichSide]) {
                    VeffectRemove(pWeapon->pVeffect[whichSide]);
                }

                pWeapon->pVeffect[whichSide] = VeffectAdd((u32) pWeapon->pVeffectRes[whichSide]->pVeffectRes, pWeapon,
                        &pRes->gunOffset[CycleGetModel(pOwner)][whichSide], &pWeapon->norm, VEFFECT_PARENT_WEAPON,
                        &pWeapon->pVeffect[whichSide], 0);
                if (whichSide) {
                    pWeapon->miscF2 = time + flashTime;
                } else {
                    pWeapon->miscF = time + flashTime;
                }

                pNewSub = pSub;
            }

            SoundWeaponEnergyFire(pWeapon);

            if (PlayerGetPlayer(pWeapon->owner)->playerType == PLAYER_HUMAN) {
                InputPadPlayEffect(pWeapon->owner, PAD_EFFECT_FIRING1, 128, 0);
            }

            pWeapon->pHeld->totalFired++;
            pWeapon->pHeld->whichSide++;
            pWeapon->subTimeLastSpawned = time;

            pOwner->status.weaponEnergy -= pRes->coreData.energyUse;

            Vec3_Set(&rayStart, 0.0f, 0.0f, 350.0f);
            Vec3_MulMat(&rayEnd, &rayStart, &pWeapon->mat);
            Vec3_Add(&rayEnd, &rayEnd, &pNewSub->pos);
            XG4ColRayCast(&pNewSub->pos, &rayEnd, &pNewSub->colPoi, &pNewSub->colNorm, &pNewSub->colMtl);
        } else {
            if (pWeapon->fireRequest == 0) {
                pWeapon->misc = 2;
                pWeapon->timeWhenStarted = time;
                pWeapon->fireRequest = 0;
                SoundWeaponEnergyTerminate(pWeapon);
            }
        }
    }

    WeaponSubControl(pWeapon->pWeaponSubStart, time);
}

/*
================
WeaponTerminateEnergy

Ends the effects and sounds. The shots fly on
================
*/
void WeaponTerminateEnergy(sWeapon *pWeapon, u32 time)
{
    s32 ct;

    for (ct = 0; ct < 12; ct++) {
        if (pWeapon->pVeffect[ct]) {
            VeffectRemove(pWeapon->pVeffect[ct]);
        }
    }

    if (pWeapon->sfxHandle1 != -1) {
        SndStop(pWeapon->sfxHandle1);
        SndDestroySource(pWeapon->sfxHandle1, SND_DESTROY_NOW);
        pWeapon->sfxHandle1 = -1;
    }
    if (pWeapon->sfxHandle2 != -1) {
        SndStop(pWeapon->sfxHandle2);
        SndDestroySource(pWeapon->sfxHandle2, SND_DESTROY_NOW);
        pWeapon->sfxHandle2 = -1;
    }

    WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);
}

/*
================
WeaponSetupDeathstrike

Sets up the deathstrike
================
*/
void WeaponSetupDeathstrike(sWeapon *pWeapon, u32 time)
{
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);

    pWeapon->misc = 0;
    pWeapon->misc2 = 0;
    pWeapon->miscF = time;
    pWeapon->misc3 = -1;
    pWeapon->miscF2 = 0.0f;

    // pWeaponSubEnd points at the list of targets: how many there are, and then the number of each bike
    pWeapon->pWeaponSubStart = NULL;
    MemBlockAllocLo((memHandle *) &pWeapon->pWeaponSubEnd, gCycleVar.numCycles * sizeof(s32));
    MemBlockSet32(pWeapon->pWeaponSubEnd, 0, gCycleVar.numCycles * sizeof(s32));

    pWeapon->pVeffect[0] = NULL;
    pWeapon->parentSpeed = 0.0f;
}

/*
================
WeaponControlDeathstrike

Updates the deathstrike. misc is 0 while there is no target, 1 while it goes from one to the next until the shot, and 2 while
the beam comes down on the target
================
*/
void WeaponControlDeathstrike(sWeapon *pWeapon, u32 time)
{
    sWeaponResDeathstrike *pRes = (sWeaponResDeathstrike *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sCycle *pTarget = NULL;
    s32 *pTargetList = (s32 *) pWeapon->pWeaponSubEnd;
    s32 *pTargetListStart = &pTargetList[1];

    if (pWeapon->parentSpeed == 0.0f) {
        pWeapon->parentSpeed = 1.0f;
        pWeapon->fireRequest = 0;
    }

    if (pWeapon->misc == 0) {
        if (WeaponDeathstrikeTargets(pWeapon, time)) {
            pWeapon->misc = 1;

            pWeapon->miscF = time + pRes->targetSwitchDelay;
        } else {
            pWeapon->fireRequest = 0;
        }
    }

    if (pWeapon->misc == 1) {
        s32 *pTargetListCount = pTargetList;

        if (time > pWeapon->miscF) {
            pWeapon->misc2++;

            if (pWeapon->misc2 >= *pTargetListCount) {
                pWeapon->misc2 = 0;
                pWeapon->misc = 0;
            } else {
                pTargetList = &pTargetListStart[pWeapon->misc2];
                pTarget = CycleGetCycle(*pTargetList);

                // BUG: pTarget doesn't move on with misc2
                while (pTarget->status.alive) {
                    pWeapon->misc2++;

                    if (pWeapon->misc2 >= *pTargetListCount) {
                        pWeapon->misc2 = 0;
                        pWeapon->misc = 0;
                        break;
                    }
                }

                pWeapon->miscF = time + pRes->targetSwitchDelay;
            }

            pTargetList = &pTargetListStart[pWeapon->misc2];
            pTarget = CycleGetCycle(*pTargetList);
            pWeapon->target = pTarget->cycleNo;

            pWeapon->pHeld->pTargetPos = &pTarget->pos;
        } else {
            pTargetList = &pTargetListStart[pWeapon->misc2];
            pTarget = CycleGetCycle(*pTargetList);
            pWeapon->target = pTarget->cycleNo;

            pWeapon->pHeld->pTargetPos = &pTarget->pos;
        }
    }

    if (pWeapon->fireRequest && pTarget) {
        if (pTarget->status.alive || pTarget->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
            pWeapon->fireRequest = 0;
            pWeapon->misc2 = 0;
            pWeapon->misc = 0;
        } else {
            pWeapon->misc = 2;
            pWeapon->fireRequest = 0;
            pWeapon->miscF = time + 1200;

            pOwner->items.secondarySelected = -1;

            if (pOwner->pPlayer->playerType == PLAYER_HUMAN) {
                SoundHudDeathstrikeActivateBeep();
            }
            SoundWeaponDeathStrikeFiring(pWeapon);
        }
    }

    if (pWeapon->misc == 2) {
        sVec3 vNormRel = { 0.0f, 1.0f, 0.0f };
        sVec3 vNorm = { 0.0f, 1.0f, 0.0f };
        sVec3 offset = { 0.0f, 300.0f, 0.0f };
        sVec3 norm = { 0.0f, 0.0f, 1.0f };

        pTarget = CycleGetCycle(pWeapon->target);
        Vec3_MulMat(&vNorm, &vNormRel, &pTarget->physics.baseMat);

        if (!pWeapon->pVeffect[0]) {
            pWeapon->pVeffect[0] = VeffectAdd((u32) pWeapon->pVeffectRes[0]->pVeffectRes, pWeapon,
                    &pWeapon->pVeffectRes[0]->offset, &norm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[0], 0);

            pWeapon->timeWhenEnds = time + 1500;
        } else {
            Vec3_Add(&pWeapon->pos, &pTarget->pos, &offset);

            Vec3_Copy(&pWeapon->pVeffect[0]->posTarget, &pTarget->pos);

            if (pWeapon->pVeffect[0]->currentTime >= 1.2f) {
                pTarget->status.shieldEnergy = 0.0f;
                CycleDamageReceive(pTarget, pRes->damage, 0, pWeapon->owner, pWeapon->type, NULL);
                SoundWeaponDeathStrikeStrikes(pWeapon);
                VeffectAdd((u32) pWeapon->pVeffectRes[1]->pVeffectRes, NULL, &pTarget->pos, &vNorm, VEFFECT_PARENT_POS, NULL, 0);
                VeffectAdd((u32) pWeapon->pVeffectRes[2]->pVeffectRes, NULL, &pTarget->pos, &vNorm, VEFFECT_PARENT_POS, NULL, 0);
                VeffectAdd((u32) pWeapon->pVeffectRes[3]->pVeffectRes, NULL, &pTarget->pos, &vNorm, VEFFECT_PARENT_POS, NULL, 0);
            }
        }

        if (pWeapon->pVeffect[0]->currentTime >= 1.2f || time > pWeapon->timeWhenEnds) {
            WeaponRemove(&pWeapon, time, 1);
            return;
        }
    }

    // all bikes of the computer are out of the race
    if (pWeapon->miscF2 == 1.0f) {
        WeaponRemove(&pWeapon, time, 1);
    }
}

/*
================
WeaponTerminateDeathstrike

Frees the list of targets and ends the effect
================
*/
void WeaponTerminateDeathstrike(sWeapon *pWeapon, u32 time)
{
    MemBlockFree((memHandle *) &pWeapon->pWeaponSubEnd);
    pWeapon->pWeaponSubEnd = NULL;

    if (pWeapon->pVeffect[0]) {
        VeffectRemove(pWeapon->pVeffect[0]);
    }

    pWeapon->pHeld->fired = 1;
}

/*
================
WeaponDeathstrikeTargets

Lists the bikes of the computer in sight, in pWeaponSubEnd. Returns how many there are
================
*/
s32 WeaponDeathstrikeTargets(sWeapon *pWeapon, u32 time)
{
    sWeaponResDeathstrike *pRes = (sWeaponResDeathstrike *) pWeapon->pRes;
    u32 ct;
    sVec3 delta;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    sVec3 norm2;
    f32 dist;
    f32 dp;
    u32 deadCount = 0;
    sCycle *pTarget;
    sCycle *pOwner;
    s32 *pTargetList;
    s32 *pTargetListCount;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;

    pOwner = CycleGetCycle(pWeapon->owner);
    pTargetList = (s32 *) pWeapon->pWeaponSubEnd;
    pTargetListCount = pTargetList;

    *pTargetListCount = 0;

    pTargetList++;

    Vec3_MulMat(&norm, &norm, &pOwner->mat);

    for (ct = 0; ct < CycleGetNumCycles(); ct++) {
        pTarget = CycleGetCycle(ct);

        if (ct == pWeapon->owner) {
            continue;
        }

        if (pTarget->status.alive) {
            deadCount++;
            continue;
        }

        if (pTarget->pPlayer->playerType == PLAYER_HUMAN) {
            continue;
        }

        if (pTarget->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
            continue;
        }

        Vec3_Sub(&delta, &pOwner->pos, &pTarget->pos);

        Vec3_NormCopy(&norm2, &delta);
        dp = Vec3_Dot(&norm, &norm2);
        if (dp > 0.0f) {
            continue;
        }

        dist = Vec3_Len(&delta);
        if (dist < pRes->minRange || dist > pRes->maxRange) {
            continue;
        }

        if (!pTarget->visible) {
            continue;
        }

        if (XG4ColRayCast(&pOwner->pos, &pTarget->pos, &colPoi, &colNorm, &colMtl)) {
            continue;
        }

        *pTargetListCount += 1;
        *pTargetList = ct;
        pTargetList++;
    }

    if (deadCount == CycleGetNumCycles() - gGameVar.raceInfo.numHumanPlayers) {
        pWeapon->miscF2 = 1.0f;
    }

    return *pTargetListCount;
}

/*
================
WeaponSetupRobohunter

Sets up the robohunters
================
*/
void WeaponSetupRobohunter(sWeapon *pWeapon, u32 time)
{
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    norm.z = 0.0f;

    pWeapon->misc = 0;

    WeaponPodStatus(pWeapon, 0, time);

    pWeapon->podTime = 0;
    pWeapon->misc2 = 0;
}

/*
================
WeaponControlRobohunter

Lets out up to three robohunters, one for each level of the bike's items, and lets them go when the time is over. misc counts them
================
*/
void WeaponControlRobohunter(sWeapon *pWeapon, u32 time)
{
    sWeaponResRobohunter *pRes = (sWeaponResRobohunter *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 posOffset;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    if (pWeapon->misc2 == 1) {
        if (time > pWeapon->timeWhenEnds) {
            if (pWeapon->misc == 0) {
                WeaponPodStatus(pWeapon, 1, time);
                WeaponRemove(&pWeapon, time, 1);
            }
        }
        return;
    }

    if (pWeapon->podMode == 0 && pWeapon->podTime == 0) {
        pWeapon->podMode = WeaponPodCheck(pWeapon, time);

        if (pWeapon->podMode == 1) {
            pWeapon->timeWhenStarted = time;
            pWeapon->pWeaponSubStart = NULL;
            pWeapon->pWeaponSubEnd = NULL;

            Vec3_Copy(&pWeapon->pos, &pOwner->pos);
            Mat33_Copy(&pWeapon->mat, &pOwner->mat);
            Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);

            pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon, &norm, time);
            pWeapon->subTimeLastSpawned = time;
            pWeapon->misc++;

            pWeapon->timeWhenEnds = time + pRes->duration;
            pWeapon->podTime = time + 1000;

            if (pOwner->items.levelSecondary == 1) {
                WeaponPodStatus(pWeapon, 1, time);
            }
        }
        return;
    }

    if (time > pWeapon->timeWhenEnds) {
        s32 ct;
        sWeaponSub *pSub;

        pSub = pWeapon->pWeaponSubStart;
        for (ct = 0; ct < pWeapon->misc; ct++) {
            pSub->misc = pWeapon->owner;
            pSub->pTargetPos = (sVec3 *) pRes;
            pSub = pSub->pNext;
        }

        WeaponPodStatus(pWeapon, 0, time);

        WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);

        pWeapon->misc2 = 1;
    } else {
        if (pWeapon->misc < pOwner->items.levelSecondary && time > pWeapon->subTimeLastSpawned + 500) {
            WeaponSubAdd(pWeapon->pWeaponSubStart, pRes->coreData.pSubRes, pWeapon, &norm, time);
            pWeapon->subTimeLastSpawned = time;
            pWeapon->misc++;

            if (pWeapon->misc == pOwner->items.levelSecondary) {
                WeaponPodStatus(pWeapon, 1, time);
            }
        }

        WeaponSubControl(pWeapon->pWeaponSubStart, time);

        Vec3_MulMat(&posOffset, &pRes->gunOffset[0], &pOwner->physics.baseMat);
        Vec3_Add(&pWeapon->pos, &pOwner->pos, &posOffset);
        Mat33_Copy(&pWeapon->mat, &pOwner->physics.baseMat);
    }
}

/*
================
WeaponTerminateRobohunter

Closes the pod
================
*/
void WeaponTerminateRobohunter(sWeapon *pWeapon, u32 time)
{
    WeaponPodStatus(pWeapon, 1, time);
}

/*
================
WeaponSetupLeech

Sets up the leech
================
*/
void WeaponSetupLeech(sWeapon *pWeapon, u32 time)
{
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);

    WeaponPodStatus(pWeapon, 0, time);
    SoundWeaponSetupLeech(pWeapon);
}

/*
================
WeaponControlLeech

Updates the leech. misc is 0 while the beam grows, 1 while it has its full length and 2 while it is pulled in. The first bike that it
touches is leeched, and with it the bikes near that one
================
*/
void WeaponControlLeech(sWeapon *pWeapon, u32 time)
{
    sWeaponResLeech *pRes = (sWeaponResLeech *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sCycle *pTarget;
    sCycle *pTarget2;
    sVec3 tempPos;
    sVec3 deltaTarget;
    f32 extendLength;
    f32 distToTarget;
    u32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };
    s32 breakOff = 0;
    f32 timeScale;

    if (pWeapon->podMode == 0) {
        pWeapon->podMode = WeaponPodCheck(pWeapon, time);

        if (pWeapon->podMode == 1) {
            pWeapon->timeWhenStarted = time;
            pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
            pWeapon->pWeaponSubStart = NULL;
            pWeapon->pWeaponSubEnd = NULL;

            Vec3_Copy(&pWeapon->pos, &pOwner->pos);
            Mat33_Copy(&pWeapon->mat, &pOwner->mat);
            Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);
            Vec3_MulMat(&tempPos, &pRes->gunOffset[CycleGetModel(pOwner)], &pWeapon->mat);
            Vec3_Add(&pWeapon->pos, &pWeapon->pos, &tempPos);

            pWeapon->pVeffect[0] = VeffectAdd((u32) pWeapon->pVeffectRes[0]->pVeffectRes, pWeapon,
                    &pWeapon->pVeffectRes[0]->offset, &pWeapon->norm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[0], 0);
            pWeapon->pVeffect[0]->misc2 = 1.0f;

            pWeapon->misc = 0;
            pWeapon->miscF = 0.0f;
            pWeapon->target = -1;
            pWeapon->misc2 = 0;

            Vec3_MulMat(&pWeapon->velLocal, &norm, &pWeapon->mat);
            Vec3_Scale(&pWeapon->velLocal, pWeapon->miscF);
            Vec3_Add(&pWeapon->velLocal, &pWeapon->velLocal, &pWeapon->pos);
            Vec3_Copy(&pWeapon->pVeffect[0]->posTarget, &pWeapon->velLocal);
            pWeapon->pVeffect[0]->misc = 0.0f;
        }
        return;
    }

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);

    if (pWeapon->misc2) {
        sMat33 rotMat;

        Mat33_SetRotXYZ(&rotMat, 0, pWeapon->misc2, 0);
        Mat33_Mul(&pWeapon->mat, &pWeapon->mat, &rotMat);
    }

    if (pWeapon->target != -1) {
        pTarget = CycleGetCycle(pWeapon->target);

        if (pTarget->status.alive) {
            breakOff = 1;
        }

        Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);
        Vec3_MulMat(&tempPos, &pRes->gunOffset[CycleGetModel(pOwner)], &pWeapon->mat);
        Vec3_Add(&pWeapon->pos, &pWeapon->pos, &tempPos);
        Mat33_Copy(&pWeapon->mat, &pOwner->weaponInfo.mat);

        Vec3_Copy(&pWeapon->pVeffect[0]->posTarget, &pTarget->pos);
        Mat33_Copy(&pWeapon->pVeffect[0]->mat, &pWeapon->mat);
        Mat33_Copy(&pWeapon->pVeffect[0]->mat, &pTarget->mat);
        pWeapon->pVeffect[0]->misc = 1.0f;

        // the bikes near the target that this leech holds as well
        for (ct = 0; ct < gCycleVar.numCycles; ct++) {
            pTarget2 = CycleGetCycle(ct);

            if (ct == pWeapon->owner) {
                continue;
            }

            if (ct == pTarget->cycleNo) {
                continue;
            }

            if (pTarget2->weaponInfo.leeched == -1 || !pTarget2->weaponInfo.pLeechVeffect) {
                continue;
            }

            if (pTarget2->status.alive) {
                pTarget2->weaponInfo.leeched = -1;
                VeffectRemove(pTarget2->weaponInfo.pLeechVeffect);
                continue;
            }

            Vec3_Copy(&pTarget2->weaponInfo.pLeechVeffect->posTarget, &pTarget->pos);
            Vec3_Copy(&pTarget2->weaponInfo.pLeechVeffect->pos, &pWeapon->pVeffect[0]->posTarget);
            Mat33_Copy(&pTarget2->weaponInfo.pLeechVeffect->mat, &pTarget2->mat);
            pTarget2->weaponInfo.pLeechVeffect->misc = 1.0f;
        }
    } else {
        Vec3_MulMat(&tempPos, &pRes->gunOffset[CycleGetModel(pOwner)], &pOwner->weaponInfo.mat);
        Vec3_Add(&pWeapon->pos, &pWeapon->pos, &tempPos);

        Vec3_MulMat(&pWeapon->velLocal, &norm, &pWeapon->mat);
        Vec3_Scale(&pWeapon->velLocal, pWeapon->miscF);
        Vec3_Add(&pWeapon->velLocal, &pWeapon->velLocal, &pWeapon->pos);
        Vec3_Copy(&pWeapon->pVeffect[0]->posTarget, &pWeapon->velLocal);
        pWeapon->pVeffect[0]->misc = 0.0f;
    }

    Vec3_MulMat(&pWeapon->norm, &gNorm, &pWeapon->mat);

    // look for a target straight ahead, as far as the beam has got
    if (pWeapon->target == -1 && pWeapon->misc != 2) {
        f32 closest = -1.0f;
        s32 bestCandidate = -1;

        for (ct = 0; ct < gCycleVar.numCycles; ct++) {
            pTarget = CycleGetCycle(ct);

            if (ct == pWeapon->owner) {
                continue;
            }

            if (pTarget->status.alive) {
                continue;
            }

            if (pTarget->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
                continue;
            }

            Vec3_Sub(&deltaTarget, &pTarget->pos, &pOwner->pos);
            Vec3_MulMatTransp(&deltaTarget, &deltaTarget, &pWeapon->mat);

            if (deltaTarget.z > pWeapon->miscF) {
                continue;
            }

            if (deltaTarget.z < 0.0f) {
                continue;
            }

            if (deltaTarget.x > 0.5f || deltaTarget.x < -0.5f) {
                continue;
            }

            if (deltaTarget.y > 0.5f || deltaTarget.y < -0.5f) {
                continue;
            }

            if (deltaTarget.z < closest || closest == -1.0f) {
                closest = deltaTarget.z;
                bestCandidate = ct;
            }
        }

        if (bestCandidate != -1) {
            pWeapon->target = bestCandidate;
            pTarget = CycleGetCycle(bestCandidate);

            pWeapon->misc = 1;
            pWeapon->pVeffect[0]->colourOverride = 0xFF00FFB0;

            // take it from the leech that has it
            if (pTarget->weaponInfo.leeched != -1) {
                sCycle *pOtherOwner = CycleGetCycle(pTarget->weaponInfo.leeched);
                sWeapon *pOtherWeapon;
                u32 targetCt;

                pOtherWeapon = pOtherOwner->items.pSecondary->pWeapon;

                if (pOtherWeapon->target == bestCandidate) {
                    pOtherWeapon->pVeffect[0]->colourOverride = 0;
                    WeaponLeechTidyup(pOtherWeapon, time);

                    Vec3_Sub(&deltaTarget, &pTarget->pos, &pWeapon->pos);
                    Vec3_MulMatTransp(&deltaTarget, &deltaTarget, &pWeapon->mat);
                    distToTarget = Vec3_Len(&deltaTarget);
                    pOtherWeapon->miscF2 = distToTarget;

                    timeScale = pRes->extendTime * (distToTarget / pRes->length);
                    if (timeScale > pRes->extendTime) {
                        timeScale = pRes->extendTime;
                    }
                    pOtherWeapon->timeWhenEnds = time + timeScale;

                    for (targetCt = 0; targetCt < gCycleVar.numCycles; targetCt++) {
                        if (targetCt == bestCandidate) {
                            continue;
                        }

                        pOtherOwner = CycleGetCycle(targetCt);

                        // the bikes that the target has leeched itself
                        if (pOtherOwner->weaponInfo.leeched == bestCandidate) {
                            pOtherOwner->weaponInfo.leeched = -1;
                            VeffectRemove(pOtherOwner->weaponInfo.pLeechVeffect);
                            pOtherOwner->weaponInfo.pLeechVeffect = NULL;
                        }
                    }
                } else {
                    pTarget->weaponInfo.leeched = -1;
                    VeffectRemove(pTarget->weaponInfo.pLeechVeffect);
                    pTarget->weaponInfo.pLeechVeffect = NULL;
                }
            }

            pTarget->weaponInfo.leeched = pWeapon->owner;

            // and the bikes near it
            for (ct = 0; ct < gCycleVar.numCycles; ct++) {
                pTarget2 = CycleGetCycle(ct);

                if (ct == pWeapon->owner) {
                    continue;
                }

                if (pTarget2->status.alive) {
                    continue;
                }

                if (pTarget2 == pTarget) {
                    continue;
                }

                if (pTarget2->weaponInfo.leeched != -1 && !pTarget2->weaponInfo.pLeechVeffect) {
                    continue;
                }

                Vec3_Sub(&norm, &pTarget->pos, &pTarget2->pos);
                distToTarget = Vec3_Len(&norm);

                if (distToTarget < pRes->radius) {
                    if (pTarget2->weaponInfo.leeched != -1) {
                        pTarget2->weaponInfo.leeched = -1;
                        VeffectRemove(pTarget2->weaponInfo.pLeechVeffect);
                        pTarget2->weaponInfo.pLeechVeffect = NULL;
                    }

                    pTarget2->weaponInfo.leeched = pWeapon->owner;
                    pTarget2->weaponInfo.pLeechVeffect = VeffectAdd((u32) pWeapon->pVeffectRes[0]->pVeffectRes, NULL,
                            &pWeapon->pVeffectRes[0]->offset, &pWeapon->norm, VEFFECT_PARENT_POS,
                            &pTarget2->weaponInfo.pLeechVeffect, 0);
                    pTarget2->weaponInfo.pLeechVeffect->colourOverride = 0xFF00FFB0;
                    pTarget2->weaponInfo.pLeechVeffect->misc2 = 0.0f;

                    Vec3_Copy(&pTarget2->weaponInfo.pLeechVeffect->posTarget, &pTarget->pos);
                    pTarget2->weaponInfo.pLeechVeffect->misc = 0.0f;
                    Vec3_Copy(&pTarget2->weaponInfo.pLeechVeffect->pos, &pWeapon->pVeffect[0]->posTarget);
                }
            }
        }
    }

    if (pWeapon->target != -1) {
        sCycle *pTarget = CycleGetCycle(pWeapon->target);
        s16 angle;

        Vec3_Sub(&deltaTarget, &pTarget->pos, &pWeapon->pos);
        Vec3_MulMatTransp(&deltaTarget, &deltaTarget, &pWeapon->mat);
        distToTarget = Vec3_Len(&deltaTarget);

        // it lets go of a target that is too far away or too far to the side
        if (distToTarget > pRes->length) {
            breakOff = 1;
        }

        if (breakOff == 0) {
            angle = Math_ArcTan(deltaTarget.x / deltaTarget.z);

            if (ABS(angle) > pRes->breakOffAngleLR) {
                breakOff = 1;
            }
        }

        if (breakOff == 0) {
            angle = Math_ArcTan(deltaTarget.y / deltaTarget.z);

            if (ABS(angle) > pRes->breakOffAngleUD) {
                breakOff = 1;
            }
        }

        if (breakOff) {
            pWeapon->miscF2 = distToTarget;
            pWeapon->pVeffect[0]->colourOverride = 0;
            WeaponLeechTidyup(pWeapon, time);
            SoundWeaponLeechSuckEnd(pWeapon);

            // the time that it takes to pull the beam in
            timeScale = pRes->extendTime * (distToTarget / pRes->length);
            if (timeScale > pRes->extendTime) {
                timeScale = pRes->extendTime;
            }
            pWeapon->timeWhenEnds = time + (s32) timeScale;
        }
    }

    switch (pWeapon->misc) {
    case 0:
        if (pWeapon->timeWhenStarted + pRes->extendTime < time) {
            pWeapon->misc = 1;
            extendLength = 1.0f;
        } else {
            extendLength = (f32) (time - pWeapon->timeWhenStarted) / pRes->extendTime;
        }

        pWeapon->miscF = extendLength * pRes->length;
        break;
    case 1:
        if (pWeapon->timeWhenEnds - pRes->extendTime < time) {
            if (pWeapon->target != -1) {
                timeScale = pRes->extendTime * (distToTarget / pRes->length);
                if (timeScale > pRes->extendTime) {
                    timeScale = pRes->extendTime;
                }
                pWeapon->timeWhenEnds -= pRes->extendTime - (s32) timeScale;
            }

            pWeapon->pVeffect[0]->colourOverride = 0;
            WeaponLeechTidyup(pWeapon, time);
        }

        if (pWeapon->target != -1) {
            SoundWeaponLeechSuck(pWeapon);

            if (distToTarget < pRes->length) {
                extendLength = distToTarget / pRes->length;
            } else {
                extendLength = pRes->length;
            }
        }
        break;
    case 2:
        extendLength = (f32) (pWeapon->timeWhenEnds - time) / pRes->extendTime;
        pWeapon->miscF = extendLength * pRes->length;
        break;
    }

    if (time > pWeapon->timeWhenEnds) {
        WeaponRemove(&pWeapon, time, 1);
    }
}

/*
================
WeaponTerminateLeech

Ends the effect and the sound
================
*/
void WeaponTerminateLeech(sWeapon *pWeapon, u32 time)
{
    if (pWeapon->pVeffect[0]) {
        VeffectRemove(pWeapon->pVeffect[0]);
    }

    WeaponPodStatus(pWeapon, 1, time);
    SoundWeaponTerminateLeech(pWeapon);
}

/*
================
WeaponLeechTidyup

Lets go of all bikes and starts to pull the beam in
================
*/
void WeaponLeechTidyup(sWeapon *pWeapon, u32 time)
{
    u32 ct;
    sCycle *pTarget;

    for (ct = 0; ct < CycleGetNumCycles(); ct++) {
        pTarget = CycleGetCycle(ct);

        if (ct == pWeapon->owner) {
            continue;
        }

        if (ct == pWeapon->target) {
            pTarget->weaponInfo.leeched = -1;
        } else {
            if (pTarget->weaponInfo.leeched == pWeapon->owner) {
                pTarget->weaponInfo.leeched = -1;
                VeffectRemove(pTarget->weaponInfo.pLeechVeffect);
            }
        }
    }

    if (pWeapon->target != -1) {
        sVec3 delta;
        sCycle *pOwner;

        pOwner = CycleGetCycle(pWeapon->owner);
        pTarget = CycleGetCycle(pWeapon->target);

        Vec3_Sub(&delta, &pTarget->pos, &pOwner->pos);
        Vec3_MulMatTransp(&delta, &delta, &pOwner->mat);
        pWeapon->misc2 = Math_ArcTan(delta.x / delta.z);
    } else {
        pWeapon->misc2 = 0;
    }

    pWeapon->target = -1;
    pWeapon->misc = 2;
}

/*
================
WeaponSetupRapier

Switches the two rapiers on
================
*/
void WeaponSetupRapier(sWeapon *pWeapon, u32 time)
{
    sWeaponResRapier *pRes = (sWeaponResRapier *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->mat);
    Vec3_MulMat(&pWeapon->norm, &gNorm, &pWeapon->mat);

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    for (ct = 0; ct < 2; ct++) {
        if (!pWeapon->pWeaponSubStart) {
            pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
                    &pRes->gunOffset[CycleGetModel(pOwner)][ct], time);
        } else {
            WeaponSubAdd(pWeapon->pWeaponSubEnd, pRes->coreData.pSubRes, pWeapon,
                    &pRes->gunOffset[CycleGetModel(pOwner)][ct], time);
        }
        pWeapon->misc++;
        pWeapon->pHeld->totalFired++;
    }

    SoundWeaponSetupRapier(pWeapon);
}

/*
================
WeaponControlRapier

Moves the rapiers along with the bike until their time is over
================
*/
void WeaponControlRapier(sWeapon *pWeapon, u32 time)
{
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->mat);
    Vec3_MulMat(&pWeapon->norm, &gNorm, &pWeapon->mat);

    WeaponSubControl(pWeapon->pWeaponSubStart, time);

    if (time > pWeapon->timeWhenEnds) {
        WeaponRemove(&pWeapon, time, 1);
    }
}

/*
================
WeaponTerminateRapier

Removes both rapiers
================
*/
void WeaponTerminateRapier(sWeapon *pWeapon, u32 time)
{
    s32 ct;
    sWeaponSub *pSub;
    sWeaponSub *pTempSub;

    pSub = pWeapon->pWeaponSubStart;
    for (ct = 0; ct < 2; ct++) {
        pTempSub = pSub->pNext;
        WeaponSubRemove(pSub);
        pSub = pTempSub;
    }

    SoundWeaponTerminateRapier(pWeapon);
}

/*
================
WeaponSetupSmokeburst

Drops the smoke
================
*/
void WeaponSetupSmokeburst(sWeapon *pWeapon, u32 time)
{
    sWeaponResSmokeburst *pRes = (sWeaponResSmokeburst *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);
    Vec3_MulMat(&norm, &pRes->gunOffset[CycleGetModel(pOwner)], &pWeapon->mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &norm);
    Vec3_Copy(&pWeapon->posOld, &pWeapon->pos);

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
            &pRes->gunOffset[CycleGetModel(pOwner)], time);

    WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);

    pWeapon->subTimeLastSpawned = time;
}

/*
================
WeaponControlSmokeburst

Waits until its time is over
================
*/
void WeaponControlSmokeburst(sWeapon *pWeapon, u32 time)
{
    if (time > pWeapon->timeWhenEnds) {
        WeaponRemove(&pWeapon, time, 1);
    }
}

/*
================
WeaponTerminateSmokeburst

Has nothing to do
================
*/
void WeaponTerminateSmokeburst(sWeapon *pWeapon, u32 time)
{
}

/*
================
WeaponSetupMines

Drops the first mine
================
*/
void WeaponSetupMines(sWeapon *pWeapon, u32 time)
{
    sWeaponResMines *pRes = (sWeaponResMines *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = time + pRes->coreData.lifetime;
    pWeapon->pWeaponSubStart = NULL;
    pWeapon->pWeaponSubEnd = NULL;

    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Mat33_Copy(&pWeapon->mat, &pOwner->mat);
    Vec3_MulMat(&pWeapon->norm, &norm, &pWeapon->mat);
    Vec3_MulMat(&norm, &pRes->gunOffset[CycleGetModel(pOwner)], &pWeapon->mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &norm);

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    pWeapon->misc = 0;

    pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon,
            &pRes->gunOffset[CycleGetModel(pOwner)], time);
    SoundWeaponLaunchMine(pWeapon);

    pWeapon->subTimeLastSpawned = time;

    pWeapon->misc = 1;
    pWeapon->misc2 = pRes->coreData.numShots;
}

/*
================
WeaponControlMines

Drops the other mines one after the other. misc counts them, misc2 is how many there are
================
*/
void WeaponControlMines(sWeapon *pWeapon, u32 time)
{
    sWeaponResMines *pRes = (sWeaponResMines *) pWeapon->pRes;
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    WeaponSubControl(pWeapon->pWeaponSubStart, time);

    Mat33_Copy(&pWeapon->mat, &pOwner->mat);
    Vec3_Copy(&pWeapon->pos, &pOwner->pos);
    Vec3_MulMat(&norm, &pRes->gunOffset[CycleGetModel(pOwner)], &pWeapon->mat);
    Vec3_Add(&pWeapon->pos, &pWeapon->pos, &norm);

    if (time > pWeapon->subTimeLastSpawned + pRes->timeBetweenMines) {
        if (pWeapon->misc == pWeapon->misc2) {
            WeaponRemove(&pWeapon, time, 1);
        } else {
            WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon, &pRes->gunOffset[CycleGetModel(pOwner)], time);
            SoundWeaponLaunchMine(pWeapon);
            pWeapon->subTimeLastSpawned = time;
            pWeapon->misc++;
        }
    }
}

/*
================
WeaponTerminateMines

Ends the effects. The mines stay
================
*/
void WeaponTerminateMines(sWeapon *pWeapon, u32 time)
{
    s32 ct;

    for (ct = 0; ct < 12; ct++) {
        if (pWeapon->pVeffect[ct]) {
            VeffectRemove(pWeapon->pVeffect[ct]);
        }
    }

    WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);
}

/*
================
WeaponSetupLev_Gunturret

Sets up a turret of the level
================
*/
void WeaponSetupLev_Gunturret(sWeapon *pWeapon, u32 time)
{
    sWeaponResLev_Gunturret *pRes = (sWeaponResLev_Gunturret *) pWeapon->pRes;
    sWeaponLev_Instance *pInstanceRes = &gWeaponVar.pInstances->pWeaponLev_Instances[pWeapon->owner];
    sVec3 tempVec = { 0.0f, 1.0f, 0.0f };    // unused in the original as well
    sVec3 delta = { 0.0f, 0.0f, 1.0f };
    sVec3 norm = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
    s32 ct;
    sVec3 bb;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;
    sVec3 rayEnd;
    sVec3 rayStart;
    sVec3 rayOffset = { -10.0f, 0.0f, 0.0f };
    u32 colLeft;
    u32 colRight;
    u32 colLeft2;
    u32 colRight2;

    pWeapon->timeWhenStarted = time;
    pWeapon->timeWhenEnds = 0;
    pWeapon->subTimeLastSpawned = 0;

    pWeapon->miscF = pRes->coreData.rate;
    pWeapon->miscF2 = 0.0f;
    pWeapon->misc = 2;
    pWeapon->target = -1;

    // look for ground 10 and 20 metres to its left and right: it turns to the sides that have some
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayStart, &rayOffset, &pInstanceRes->pos);
    rayOffset.x = -10.0f;
    rayOffset.y = -10.0f;
    rayOffset.z = 0.0f;
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayEnd, &rayOffset, &pInstanceRes->pos);
    colLeft = XG4ColRayCast(&rayStart, &rayEnd, &colPoi, &colNorm, &colMtl);

    rayOffset.x = -20.0f;
    rayOffset.y = 0.0f;
    rayOffset.z = 0.0f;
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayStart, &rayOffset, &pInstanceRes->pos);
    rayOffset.x = -20.0f;
    rayOffset.y = -10.0f;
    rayOffset.z = 0.0f;
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayEnd, &rayOffset, &pInstanceRes->pos);
    colLeft2 = XG4ColRayCast(&rayStart, &rayEnd, &colPoi, &colNorm, &colMtl);

    rayOffset.x = 10.0f;
    rayOffset.y = 0.0f;
    rayOffset.z = 0.0f;
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayStart, &rayOffset, &pInstanceRes->pos);
    rayOffset.x = 10.0f;
    rayOffset.y = -10.0f;
    rayOffset.z = 0.0f;
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayEnd, &rayOffset, &pInstanceRes->pos);
    colRight = XG4ColRayCast(&rayStart, &rayEnd, &colPoi, &colNorm, &colMtl);

    rayOffset.x = 20.0f;
    rayOffset.y = 0.0f;
    rayOffset.z = 0.0f;
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayStart, &rayOffset, &pInstanceRes->pos);
    rayOffset.x = 20.0f;
    rayOffset.y = -10.0f;
    rayOffset.z = 0.0f;
    Vec3_MulMat(&rayOffset, &rayOffset, &pInstanceRes->mat);
    Vec3_Add(&rayEnd, &rayOffset, &pInstanceRes->pos);
    colRight2 = XG4ColRayCast(&rayStart, &rayEnd, &colPoi, &colNorm, &colMtl);

    if ((colLeft || colLeft2) && (colRight || colRight2)) {
        pWeapon->misc2 = 2;
    } else if (colLeft || colLeft2) {
        pWeapon->misc2 = 1;
    } else if (colRight || colRight2) {
        pWeapon->misc2 = 0;
    }

    pWeapon->doubleHit = 0;    // a turret keeps the angle that it has turned by here
    pWeapon->acc.x = pRes->shield;

    pWeapon->pXMD = gLevelVar.pLevelRes->pTurretModel;

    Vec3_Copy(&pWeapon->pos, &pInstanceRes->pos);
    Mat33_Copy(&pWeapon->mat, &pInstanceRes->mat);
    Vec3_MulMat(&pWeapon->norm, &delta, &pWeapon->mat);

    for (ct = 0; ct < 12; ct++) {
        pWeapon->pVeffect[ct] = NULL;
    }

    // the corners of its box
    Vec3_Set(&bb, -3.0f, -1.0f, -3.0f);
    Vec3_Add(&pWeapon->vel, &pWeapon->pos, &bb);
    Vec3_Set(&bb, 3.0f, 5.0f, 3.0f);
    Vec3_Add(&pWeapon->velLocal, &pWeapon->pos, &bb);
}

/*
================
WeaponControlLev_Gunturret

Updates a turret. misc is 0 while it turns back, 1 while it has a target and 2 while it rests
================
*/
void WeaponControlLev_Gunturret(sWeapon *pWeapon, u32 time)
{
    sWeaponResLev_Gunturret *pRes = (sWeaponResLev_Gunturret *) pWeapon->pRes;
    sWeaponLev_Instance *pInstanceRes = &gWeaponVar.pInstances->pWeaponLev_Instances[pWeapon->owner];
    sVec3 delta = { 0.0f, 0.0f, 1.0f };
    sMat33 rotMat;
    s16 aimUD = 0;
    s16 aimLR = 0;

    if (gWeaponVar.idleTurrets) {
        return;
    }

    Mat33_Copy(&pWeapon->mat, &pInstanceRes->mat);
    Vec3_MulMat(&pWeapon->norm, &delta, &pWeapon->mat);

    pWeapon->target = WeaponLev_GunturretAim(pWeapon, pRes, &aimUD, &aimLR);

    // no target: turn back to the front
    if (pWeapon->misc == 0 && pWeapon->doubleHit) {
        if (pWeapon->misc2 == 1 || (pWeapon->misc2 == 2 && pWeapon->doubleHit < 0)) {
            if (pWeapon->doubleHit) {
                pWeapon->doubleHit += 400;

                if (pWeapon->doubleHit >= 0) {
                    pWeapon->misc = 2;
                    pWeapon->doubleHit = 0;
                }
            }
        }
        if (pWeapon->misc2 == 0 || (pWeapon->misc2 == 2 && pWeapon->doubleHit > 0)) {
            if (pWeapon->doubleHit) {
                pWeapon->doubleHit -= 400;

                if (pWeapon->doubleHit <= 0) {
                    pWeapon->misc = 2;
                    pWeapon->doubleHit = 0;
                }
            }
        }

        Mat33_SetRotXYZ(&rotMat, 0, pWeapon->doubleHit, 0);
        Mat33_Mul(&pWeapon->mat, &rotMat, &pWeapon->mat);
        Vec3_MulMat(&pWeapon->norm, &delta, &pWeapon->mat);
    }

    if (pWeapon->misc == 1) {
        Mat33_SetRotXYZ(&rotMat, -aimUD, aimLR, 0);
        Mat33_Mul(&pWeapon->mat, &rotMat, &pWeapon->mat);
        Vec3_MulMat(&pWeapon->norm, &delta, &pWeapon->mat);

        if (time > pWeapon->miscF + pWeapon->subTimeLastSpawned) {
            pWeapon->fireRequest = 1;
        } else {
            pWeapon->fireRequest = 0;
        }

        if (pWeapon->fireRequest == 1) {
            sWeaponSub *pSub;
            sVec3 rayStart;
            sVec3 rayEnd;
            sVec3 rayEnd2;

            Vec3_Set(&rayStart, 0.0f, 0.0f, 350.0f);
            Vec3_MulMat(&rayEnd, &rayStart, &pWeapon->mat);

            if (!pWeapon->pWeaponSubStart) {
                sVec3 off;

                if (gGameVar.raceInfo.levelNo < 5) {
                    off.x = -0.58f;
                    off.y = 0.55f;
                    off.z = 19.0f;
                } else {
                    Vec3_Copy(&off, &pRes->gunOffset[0]);
                }

                pWeapon->pWeaponSubStart = WeaponSubAdd(NULL, pRes->coreData.pSubRes, pWeapon, &off, time);
                pWeapon->pWeaponSubStart->misc = 0;
                pWeapon->pWeaponSubStart->owner = -1;
                pSub = pWeapon->pWeaponSubStart;
                Vec3_Add(&rayEnd2, &rayEnd, &pSub->pos);
                XG4ColRayCast(&pSub->pos, &rayEnd2, &pSub->colPoi, &pSub->colNorm, &pSub->colMtl);

                if (gGameVar.raceInfo.levelNo < 5) {
                    off.x = 0.58f;
                    off.y = 0.55f;
                    off.z = 19.0f;
                } else {
                    Vec3_Copy(&off, &pRes->gunOffset[1]);
                }

                pSub = WeaponSubAdd(pWeapon->pWeaponSubEnd, pRes->coreData.pSubRes, pWeapon, &off, time);
                pSub->misc = 0;
                pSub->owner = -1;
                Vec3_Add(&rayEnd2, &rayEnd, &pSub->pos);
                XG4ColRayCast(&pSub->pos, &rayEnd2, &pSub->colPoi, &pSub->colNorm, &pSub->colMtl);
            } else {
                sVec3 off;

                if (gGameVar.raceInfo.levelNo < 5) {
                    off.x = -0.58f;
                    off.y = 0.55f;
                    off.z = 19.0f;
                } else {
                    Vec3_Copy(&off, &pRes->gunOffset[0]);
                }

                pSub = WeaponSubAdd(pWeapon->pWeaponSubEnd, pRes->coreData.pSubRes, pWeapon, &off, time);
                pSub->misc = 0;
                pSub->owner = -1;
                Vec3_Add(&rayEnd2, &rayEnd, &pSub->pos);
                XG4ColRayCast(&pSub->pos, &rayEnd2, &pSub->colPoi, &pSub->colNorm, &pSub->colMtl);

                if (gGameVar.raceInfo.levelNo < 5) {
                    off.x = 0.58f;
                    off.y = 0.55f;
                    off.z = 19.0f;
                } else {
                    Vec3_Copy(&off, &pRes->gunOffset[1]);
                }

                pSub = WeaponSubAdd(pWeapon->pWeaponSubEnd, pRes->coreData.pSubRes, pWeapon, &off, time);
                pSub->misc = 0;
                pSub->owner = -1;
                Vec3_Add(&rayEnd2, &rayEnd, &pSub->pos);
                XG4ColRayCast(&pSub->pos, &rayEnd2, &pSub->colPoi, &pSub->colNorm, &pSub->colMtl);
            }

            SoundWeaponTurretFire(&pWeapon->pos);

            pWeapon->subTimeLastSpawned = time;

            pWeapon->miscF = (f32) pRes->coreData.rate + (f32) RandomGetRange2(0, pRes->coreData.rate);
        }
    }

    WeaponSubControl(pWeapon->pWeaponSubStart, time);
}

/*
================
WeaponTerminateLev_Gunturret

Ends the effects. The shots fly on
================
*/
void WeaponTerminateLev_Gunturret(sWeapon *pWeapon, u32 time)
{
    s32 ct;

    for (ct = 0; ct < 12; ct++) {
        if (pWeapon->pVeffect[ct]) {
            VeffectRemove(pWeapon->pVeffect[ct]);
        }
    }

    WeaponSubControlHandover(pWeapon->pWeaponSubStart, time);
}

/*
================
WeaponLev_GunturretAim

Finds a target for a turret, or follows the one that it has. Returns the number of the bike or -1, and the angles to it
================
*/
s32 WeaponLev_GunturretAim(sWeapon *pWeapon, sWeaponResLev_Gunturret *pRes, s16 *pAimUD, s16 *pAimLR)
{
    u32 ct;
    sVec3 bikeDelta;
    f32 dist;
    sVec3 midPos;
    sVec3 offset;
    sVec3 targetOffset = { 0.0f, 1.0f, 0.0f };
    sWeaponLev_Instance *pInstanceRes = &gWeaponVar.pInstances->pWeaponLev_Instances[pWeapon->owner];
    f32 tempval = 0.0f;

    if (pWeapon->target != -1) {
        sCycle *pTarget = CycleGetCycle(pWeapon->target);
        sVec3 colpoi;
        sVec3 colnorm;
        int colmtl;
        sVec3 targetMidPos;
        sVec3 bikeOffset = { 0.0f, 0.5f, 0.0f };

        if (pTarget->status.alive) {
            pWeapon->target = -1;
            pWeapon->misc = 0;
            return -1;
        }

        Vec3_Copy(&midPos, &pWeapon->pos);
        Vec3_Copy(&offset, &pRes->gunOffset[0]);
        offset.x = 0.0f;
        offset.z = 0.0f;
        Vec3_MulMatTransp(&offset, &offset, &pWeapon->mat);
        Vec3_Add(&midPos, &midPos, &offset);

        Vec3_MulMat(&bikeOffset, &bikeOffset, &gCycleVar.cycle[pWeapon->target].mat);
        Vec3_Add(&bikeOffset, &bikeOffset, &gCycleVar.cycle[pWeapon->target].pos);
        Vec3_Sub(&bikeDelta, &bikeOffset, &midPos);
        dist = Vec3_Len(&bikeDelta);

        if (dist > pRes->aimDist) {
            pWeapon->target = -1;
            pWeapon->misc = 0;
            return -1;
        }

        // from level 5 on it needs a free line of sight
        if (gGameVar.raceInfo.levelNo >= 5) {
            Vec3_MulMat(&targetOffset, &targetOffset, &pTarget->mat);
            Vec3_Add(&targetMidPos, &pTarget->pos, &targetOffset);

            if (XG4ColRayCastBi(&midPos, &targetMidPos, &colpoi, &colnorm, &colmtl)) {
                pWeapon->target = -1;
                pWeapon->misc = 0;
                return -1;
            }
        }

        Vec3_MulMatTransp(&bikeDelta, &bikeDelta, &pWeapon->mat);

        *pAimLR = Math_ArcTan(bikeDelta.x / bikeDelta.z);

        if (bikeDelta.z < 0.0f) {
            if (pWeapon->miscF2 < 0.0f) {
                s16 tempLR = -0x8000 - *pAimLR;

                *pAimLR = -tempLR;
            } else {
                s16 tempLR = *pAimLR - 0x8000;

                *pAimLR = tempLR;
            }
        }

        // the sides that it may turn to
        switch (pWeapon->misc2) {
        case 1:
            if (*pAimLR < -26000) {
                pWeapon->target = -1;
                pWeapon->misc = 0;
                return -1;
            }
            break;
        case 0:
            if (*pAimLR > 26000) {
                pWeapon->target = -1;
                pWeapon->misc = 0;
                return -1;
            }
            break;
        case 2:
            if (*pAimLR > 26000 || *pAimLR < -26000) {
                pWeapon->target = -1;
                pWeapon->misc = 0;
                return -1;
            }
            break;
        }

        tempval = bikeDelta.x * bikeDelta.x + bikeDelta.z * bikeDelta.z;
        dist = Math_Sqrt(tempval);

        if (gGameVar.raceInfo.levelNo < 5) {
            *pAimUD = 0;
        } else {
            *pAimUD = Math_ArcTan(bikeDelta.y / dist);
        }

        pWeapon->doubleHit = *pAimLR;

        return pWeapon->target;
    }

    // still turning back
    if (pWeapon->misc == 0 && pWeapon->doubleHit) {
        return -1;
    }

    for (ct = 0; ct < gPlayerVar.numPlayers; ct++) {
        sCycle *pTarget = CycleGetCycle(ct);

        if (pTarget->status.alive) {
            continue;
        }

        if (pTarget->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
            continue;
        }

        Vec3_Copy(&midPos, &pWeapon->pos);
        Vec3_Copy(&offset, &pRes->gunOffset[0]);
        offset.x = 0.0f;
        offset.z = 0.0f;
        Vec3_MulMatTransp(&offset, &offset, &pWeapon->mat);
        Vec3_Add(&midPos, &midPos, &offset);

        Vec3_Sub(&bikeDelta, &pTarget->pos, &midPos);
        dist = Vec3_Len(&bikeDelta);

        if (dist < pRes->aimDist) {
            s16 angle;
            sVec3 colpoi;
            sVec3 colnorm;
            int colmtl;
            sVec3 targetMidPos;

            Vec3_MulMatTransp(&bikeDelta, &bikeDelta, &pInstanceRes->mat);

            angle = Math_ArcTan(bikeDelta.x / bikeDelta.z);

            if (bikeDelta.z < 0.0f && angle < 0x8000 - pRes->aimAngle) {
                continue;
            }

            if (gGameVar.raceInfo.levelNo >= 5) {
                Vec3_MulMat(&targetOffset, &targetOffset, &pTarget->mat);
                Vec3_Add(&targetMidPos, &pTarget->pos, &targetOffset);

                if (XG4ColRayCastBi(&midPos, &targetMidPos, &colpoi, &colnorm, &colmtl)) {
                    continue;
                }
            }

            if (ABS(angle) < pRes->aimAngle) {
                pWeapon->target = ct;
                pWeapon->misc = 1;

                tempval = bikeDelta.x * bikeDelta.x + bikeDelta.z * bikeDelta.z;
                dist = Math_Sqrt(tempval);

                *pAimUD = Math_ArcTan(bikeDelta.y / dist);
                *pAimLR = angle;

                return ct;
            }
        }
    }

    return -1;
}

/*
================
WeaponLev_InstanceInit

Adds the turrets of a level
================
*/
void WeaponLev_InstanceInit(sWeaponLev_InstanceHeader *pInstanceDesc)
{
    s32 ct;

    if (pInstanceDesc) {
        sWeaponLev_Instance *pInstance = pInstanceDesc->pWeaponLev_Instances;

        if (WeaponLevelSkipTurrets()) {
            gWeaponVar.idleTurrets = 1;
        } else {
            gWeaponVar.idleTurrets = 0;
        }

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            pInstance->pWeapon = WeaponAdd(pInstance->weaponType, 0, NULL, ct);
            pInstance++;
        }
    }
}

/*
================
WeaponLev_InstanceTerm

Removes the turrets of a level
================
*/
void WeaponLev_InstanceTerm(sWeaponLev_InstanceHeader *pInstanceDesc)
{
    s32 ct;

    if (pInstanceDesc) {
        sWeaponLev_Instance *pInstance = pInstanceDesc->pWeaponLev_Instances;

        for (ct = 0; ct < pInstanceDesc->numInstances; ct++) {
            if (pInstance->pWeapon) {
                WeaponRemove(&pInstance->pWeapon, 0, 0);
            }
            pInstance++;
        }
    }
}

/*
================
WeaponLev_Init

Starts the weapons for a level
================
*/
void WeaponLev_Init(sWeaponLev_InstanceHeader *pInstances)
{
    sWeaponClass *pWeaponVars = &gWeaponVar;

    pWeaponVars->costTotal = 0;

    pWeaponVars->pInstances = pInstances;

    WeaponLev_InstanceInit(pInstances);
}

/*
================
WeaponLev_Term

Ends the weapons of a level
================
*/
void WeaponLev_Term(sWeaponLev_InstanceHeader *pInstances)
{
    WeaponLev_InstanceTerm(pInstances);
}

/*
================
WeaponSpawnVeffect

Starts the effects that a weapon has from the beginning
================
*/
void WeaponSpawnVeffect(sWeapon *pWeapon, u32 time)
{
    sWeaponResGeneric *pRes = pWeapon->pRes;
    s32 ct;
    s32 whichSlot;

    whichSlot = 0;

    if (pRes->coreData.pVeffectRes) {
        for (ct = 0; ct < pRes->coreData.pVeffectRes->num; ct++) {
            if (pWeapon->pVeffectRes[ct]->whenSpawned == 0) {
                pWeapon->pVeffect[whichSlot] = VeffectAdd((u32) pWeapon->pVeffectRes[ct]->pVeffectRes, pWeapon,
                        &pWeapon->pVeffectRes[ct]->offset, &pWeapon->norm, VEFFECT_PARENT_WEAPON, &pWeapon->pVeffect[whichSlot], 0);
                whichSlot++;
            }
        }
    }
}

/*
================
WeaponTargetGetState

The positions of a weapon's targets and the times since when it has them. Returns how many there are, or a negative number
================
*/
int WeaponTargetGetState(sVec3 **ppTargetPositions, u32 **ppLockTimes, sWeaponHeld *pWeaponHeld, u32 time)
{
    s32 targetNum;
    s32 ct;

    if (!pWeaponHeld) {
        return -1;
    }

    targetNum = WeaponTargetUpdate(ppTargetPositions, pWeaponHeld, pWeaponHeld->targetDesc.method, time);
    if (targetNum != -1) {
        for (ct = 0; ct < targetNum; ct++) {
            // BUG: each target gets the times of the first
            *ppLockTimes++ = pWeaponHeld->targetTime;
        }
    }

    return targetNum;
}

/*
================
WeaponTargetUpdate

The positions of a weapon's targets. method says how the weapon chooses them
================
*/
s32 WeaponTargetUpdate(sVec3 **ppTargetPos, sWeaponHeld *pHeld, s32 method, u32 time)
{
    u32 ct;
    f32 closestRange;
    f32 closestAngle;
    s32 targetNum = -1;
    sCycle *pOwner;

    if (!pHeld) {
        return -1;
    }

    if (pHeld->targetMode) {
        return -2;
    }

    pOwner = CycleGetCycle(pHeld->owner);

    closestRange = pHeld->targetRange * pHeld->targetRange;
    closestAngle = pHeld->targetAngle;

    switch (method) {
    case 0:
        // the nearest bike in front
        for (ct = 0; ct < CycleGetNumCycles(); ct++) {
            sCycle *pCycle = CycleGetCycle(ct);

            if (ct == pHeld->owner) {
                continue;
            }
            if (pCycle->status.alive) {
                continue;
            }
            if (pOwner->pAIBike->bike2bike[ct].angle > 0.0f) {
                continue;
            }

            if (pOwner->pAIBike->bike2bike[ct].sqDist < closestRange) {
                closestRange = pOwner->pAIBike->bike2bike[ct].sqDist;
                *ppTargetPos = &pCycle->pos;
                targetNum = ct;
                pHeld->targetMode = 1;
            }
        }
        break;
    case 1:
        // the bike that is most nearly straight ahead
        for (ct = 0; ct < CycleGetNumCycles(); ct++) {
            sCycle *pCycle = CycleGetCycle(ct);

            if (ct == pHeld->owner) {
                continue;
            }
            if (pOwner->status.alive) {     // BUG: asks the shooter, not pCycle
                continue;
            }
            if (pOwner->pAIBike->bike2bike[ct].angle > 0.0f) {
                continue;
            }

            if (Math_Fabs(pOwner->pAIBike->bike2bike[ct].angle) < closestAngle) {
                closestAngle = pOwner->pAIBike->bike2bike[ct].angle;
                *ppTargetPos = &pCycle->pos;
                targetNum = ct;
                pHeld->targetMode = 1;
            }
        }
        break;
    case 3:
        if (pHeld->pWeapon) {
            for (ct = 0; ct < pOwner->weaponInfo.rocketOffensive; ct++) {
                switch (pOwner->weaponInfo.lockOnHim[ct].type) {
                case WEAPON_LOCK_SCENERY: {
                    sDestructInstance *pInstance = pOwner->weaponInfo.lockOnHim[ct].pTarget;

                    *ppTargetPos = &pInstance->pos;
                    break;
                }
                case WEAPON_LOCK_OBJECT: {
                    sObject *pObject = pOwner->weaponInfo.lockOnHim[ct].pTarget;

                    *ppTargetPos = &pObject->pos;
                    break;
                }
                case WEAPON_LOCK_TURRET: {
                    sWeaponLev_Instance *pInstance = pOwner->weaponInfo.lockOnHim[ct].pTarget;

                    *ppTargetPos = &pInstance->pos;
                    break;
                }
                case WEAPON_LOCK_BIKE: {
                    sCycle *pInstance = pOwner->weaponInfo.lockOnHim[ct].pTarget;

                    *ppTargetPos = &pInstance->pos;
                    break;
                }
                }
                ppTargetPos++;
            }
        }
        break;
    case 4:
        *ppTargetPos = pHeld->pTargetPos;
        break;
    case 2:
    case 5:
        break;
    }

    return targetNum;
}

/*
================
WeaponTargetDescGet

Empty in this release
================
*/
void WeaponTargetDescGet(sWeaponTargetDescription *pTargetDesc, sWeaponHeld *pHeld)
{
}

/*
================
WeaponTargetDescSet

How a type of weapon aims, and at how many targets
================
*/
void WeaponTargetDescSet(sWeaponTargetDescription *pTargetDesc, s32 weaponType)
{
    switch (weaponType) {
    case WEAPON_CANNON1:
    case WEAPON_CANNON2:
    case WEAPON_CANNON3:
    case WEAPON_ELECTRICAL1:
    case WEAPON_ELECTRICAL2:
    case WEAPON_ELECTRICAL3:
        pTargetDesc->type = WEAPON_TARGET_TYPE_UNGUIDED_ACTIVE;
        pTargetDesc->num = 1;
        pTargetDesc->method = 0;
        break;
    case WEAPON_ROCKET1:
    case WEAPON_ROCKET2:
        pTargetDesc->type = WEAPON_TARGET_TYPE_UNGUIDED_PASSIVE;
        pTargetDesc->num = 1;
        pTargetDesc->method = 0;
        break;
    case WEAPON_ROCKET3:
        pTargetDesc->type = WEAPON_TARGET_TYPE_GUIDED;
        pTargetDesc->num = 6;
        pTargetDesc->method = 3;
        break;
    case WEAPON_BOMB1:
        pTargetDesc->type = WEAPON_TARGET_TYPE_UNGUIDED_PASSIVE;
        pTargetDesc->num = 2;
        pTargetDesc->method = 2;
        break;
    case WEAPON_BOMB2:
        pTargetDesc->type = WEAPON_TARGET_TYPE_UNGUIDED_PASSIVE;
        pTargetDesc->num = 3;
        pTargetDesc->method = 2;
        break;
    case WEAPON_BOMB3:
        pTargetDesc->type = WEAPON_TARGET_TYPE_UNGUIDED_PASSIVE;
        pTargetDesc->num = 4;
        pTargetDesc->method = 2;
        break;
    case WEAPON_ENERGY1:
    case WEAPON_ENERGY2:
    case WEAPON_ENERGY3:
    case WEAPON_ROBOHUNTER:
    case WEAPON_RAPIER:
    case WEAPON_SMOKEBURST:
    case WEAPON_MINES:
    case WEAPON_NUKE:
        pTargetDesc->type = WEAPON_TARGET_TYPE_NONE;
        pTargetDesc->num = 0;
        pTargetDesc->method = 5;
        break;
    case WEAPON_LEECH:
        pTargetDesc->type = WEAPON_TARGET_TYPE_UNGUIDED_PASSIVE;
        pTargetDesc->num = 1;
        pTargetDesc->method = 5;
        break;
    case WEAPON_DEATHSTRIKE:
        pTargetDesc->type = WEAPON_TARGET_TYPE_GUIDED;
        pTargetDesc->num = 1;
        pTargetDesc->method = 4;
        break;
    }
}

/*
================
WeaponAim

Does nothing in this release
================
*/
s32 WeaponAim(sWeapon *pWeapon, u32 time)
{
    sVec3 norm1;
    sVec3 norm2 = { 0.0f, 0.0f, 1.0f };

    Vec3_MulMat(&norm1, &norm2, &pWeapon->mat);

    return 0;
}

/*
================
WeaponPodStatus

Empty in this release
================
*/
void WeaponPodStatus(sWeapon *pWeapon, s32 status, u32 time)
{
}

/*
================
WeaponPodCheck

The pod is always ready in this release
================
*/
s32 WeaponPodCheck(sWeapon *pWeapon, u32 time)
{
    return 1;
}

/*
================
WeaponLifetimeTest

Ends a weapon whose time is over, and returns whether it was
================
*/
s32 WeaponLifetimeTest(sWeapon *pWeapon, u32 time)
{
    if (time > pWeapon->timeWhenEnds) {
        WeaponRemove(pWeapon->pHeld, time, 1);
        return 1;
    }
    return 0;
}

/*
================
WeaponBuildMat

Makes a matrix whose z axis is pNorm. pNorm gets the length 1
================
*/
void WeaponBuildMat(sMat33 *pMat, sVec3 *pNorm)
{
    sVec3 world;
    sVec3 basisX;
    sVec3 basisY;

    Vec3_Normalise(pNorm);

    Vec3_Set(&world, 1.0f, 0.0f, 0.0f);

    if (fabsf(Vec3_Dot(&world, pNorm)) > 0.999f) {
        Vec3_Set(&world, 0.0f, 1.0f, 0.0f);
        Vec3_Cross(&basisX, pNorm, &world);
        Vec3_Cross(&basisY, pNorm, &basisX);
    } else {
        Vec3_Cross(&basisY, pNorm, &world);
        Vec3_Cross(&basisX, pNorm, &basisY);
    }

    Vec3_Normalise(&basisX);
    Vec3_Normalise(&basisY);

    Mat33_SetWithBasisVectors(pMat, &basisX, &basisY, pNorm);
}

/*
================
WeaponOcol

Whether the weapon has hit something since its last position. The place isn't returned
================
*/
s32 WeaponOcol(sWeapon *pWeapon, sVec3 *pColPoi, sVec3 *pColNorm, s32 *pColMtl)
{
    bool pCol = false;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;

    pCol = XG4ColRayCast(&pWeapon->posOld, &pWeapon->pos, &colPoi, &colNorm, &colMtl);

    if (pCol) {
        return 1;
    } else {
        return 0;
    }
}

/*
================
WeaponReflectRayPoly

Reflects the direction pV at a surface with the normal pN
================
*/
void WeaponReflectRayPoly(sVec3 *pV, sVec3 *pN)
{
    f32 d1 = Vec3_Dot(pV, pN);
    f32 d2 = Vec3_Dot(pN, pN);
    f32 ratio = d1 / d2;
    sVec3 result = *pN;

    Vec3_Scale(&result, ratio);
    Vec3_Scale(&result, 2.0f);
    Vec3_SubEq(pV, &result);
}

/*
================
WeaponBeamColBike

The nearest bike that a beam touches, and how far it is
================
*/
sCycle *WeaponBeamColBike(f32 *pDist, sWeapon *pWeapon, f32 length, sMat33 *pInvMat)
{
    sCycle *pOwner = CycleGetCycle(pWeapon->owner);
    sCycle *pBestCycle = NULL;
    u32 ct;
    sVec3 delta;

    *pDist = 1000000.0f;

    if (pWeapon->misc) {
        length += 5.0f;
    }

    for (ct = 0; ct < CycleGetNumCycles(); ct++) {
        sCycle *pCycle;

        if (ct == pWeapon->owner) {
            continue;
        }

        pCycle = CycleGetCycle(ct);
        if (pCycle->status.alive) {
            continue;
        }
        if (pCycle->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
            continue;
        }

        Vec3_Sub(&delta, &pCycle->pos, &pOwner->pos);
        Vec3_MulMat(&delta, &delta, pInvMat);

        if (delta.z < 0.0f) {
            continue;
        }
        if (delta.z > length) {
            continue;
        }
        if (delta.x < -1.0f) {
            continue;
        }
        if (delta.x > 1.0f) {
            continue;
        }
        if (delta.y < -1.0f) {
            continue;
        }
        if (delta.y > 1.0f) {
            continue;
        }

        if (delta.z < *pDist) {
            *pDist = delta.z;
            pBestCycle = pCycle;
        }
    }

    return pBestCycle;
}

/*
================
WeaponBeamColTurret

The nearest turret that a beam touches, and how far it is
================
*/
sWeaponLev_Instance *WeaponBeamColTurret(f32 *pDist, sWeapon *pWeapon, f32 length, sMat33 *pInvMat)
{
    s32 ct;
    sVec3 delta;
    sVec3 deltaInv;
    sWeaponLev_Instance *pInstance;
    sWeaponLev_Instance *pBestInstance = NULL;

    *pDist = 1000000.0f;

    if (pWeapon->misc) {
        length += 5.0f;
    }

    if (gLevelVar.pLevelRes->pWeaponInstances) {
        pInstance = gLevelVar.pLevelRes->pWeaponInstances->pWeaponLev_Instances;

        for (ct = 0; ct < gLevelVar.pLevelRes->pWeaponInstances->numInstances; ct++, pInstance++) {
            if (!pInstance->pWeapon) {
                continue;
            }

            Vec3_Sub(&delta, &pInstance->pWeapon->pos, &pWeapon->pos);
            Vec3_MulMat(&deltaInv, &delta, pInvMat);

            if (deltaInv.z > length) {
                continue;
            }
            if (deltaInv.z < 0.0f) {
                continue;
            }
            if (deltaInv.x < -3.0f) {
                continue;
            }
            if (deltaInv.x > 3.0f) {
                continue;
            }
            if (deltaInv.y < -3.0f) {
                continue;
            }
            if (deltaInv.y > 3.0f) {
                continue;
            }

            if (deltaInv.z < *pDist) {
                *pDist = deltaInv.z;
                pBestInstance = pInstance;
            }
        }
    }

    return pBestInstance;
}

/*
================
WeaponBeamColScenery

The nearest object of the scenery that a beam touches, and how far it is
================
*/
sDestructEntry *WeaponBeamColScenery(f32 *pDist, sWeapon *pWeapon, f32 length, sMat33 *pInvMat)
{
    u32 ct;
    sDestructEntry *pEntry;
    sDestructEntry *pBestEntry = NULL;

    *pDist = 1000000.0f;

    if (pWeapon->misc) {
        length += 5.0f;
    }

    if (gLevelVar.pLevelRes->pDestruct) {
        for (ct = 0; ct < gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
            sVec3 deltaInv;
            sVec3 desRotDim;
            sVec3 delta;

            pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

            if (gDestructVar.desFlags[ct]) {
                continue;
            }

            Vec3_Sub(&delta, &pEntry->pIns->pos, &pWeapon->pos);

            if (pEntry->pIns->objectOrient) {
                f32 dist = Vec3_Len(&delta);

                if (dist < length) {
                    sColRay ray;
                    sColOBB box;
                    f32 tValue;
                    bool intersect;

                    tValue = 0.0f;
                    Vec3_Copy(&ray.o, &pWeapon->pos);
                    Vec3_Copy(&ray.n, &pWeapon->norm);

                    Vec3_Copy(&box.pos, &pEntry->pIns->pos);
                    Mat33_Copy(&box.axes, &pEntry->pIns->mat);
                    Vec3_Copy(&box.h, &pEntry->pIns->AABBMax);

                    intersect = false;
                    if (Vec3_LenAcc(&ray.n) != 0.0f) {
                        intersect = Col_RayOBBIntersect(&ray, &box, &tValue);
                    }

                    if (intersect) {
                        if (dist < *pDist) {
                            *pDist = deltaInv.z;    // BUG: never set on this path
                            pBestEntry = pEntry;
                        }
                    }
                }
                continue;
            }

            Vec3_MulMat(&deltaInv, &delta, pInvMat);

            if (deltaInv.z > length) {
                continue;
            }
            if (deltaInv.z < 0.0f) {
                continue;
            }

            Vec3_MulMat(&desRotDim, &pEntry->pIns->dimensions, pInvMat);

            if (deltaInv.x < -fabsf(desRotDim.x)) {
                continue;
            }
            if (deltaInv.x > fabsf(desRotDim.x)) {
                continue;
            }
            if (deltaInv.y < -fabsf(desRotDim.y)) {
                continue;
            }
            if (deltaInv.y > fabsf(desRotDim.y)) {
                continue;
            }

            if (deltaInv.z < *pDist) {
                *pDist = deltaInv.z;
                pBestEntry = pEntry;
            }
        }
    }

    return pBestEntry;
}

/*
================
WeaponDebug

Writes on the screen what a weapon and the bikes are doing
================
*/
void WeaponDebug(sWeaponHeld *pHeld, u32 time)
{
    s32 cx;
    s32 cy;

    if (pHeld) {
        if (pHeld->type == WEAPON_LEECH) {
            sVec3 thick = { 0.05f, 0.05f, 0.05f };

            if (pHeld->pWeapon) {
                WeaponDebugDrawLine(&pHeld->pWeapon->pos, &pHeld->pWeapon->velLocal, &thick, 0xFFFFFFFF);
            }
        }
    }

    ConSetFont(gFontVar.pResidentFonts->ppFontList[2]);
    FontSetWidthScale(0.65f);
    FontSetColour(0xFFD0D0FF);
    FontSetHorizSpacing(0);
    cx = 0;
    cy = 5;
    ConPrintf(cx, cy++, false, "NUM WEAPONS %d, AMMO LEFT %d", gWeaponVar.weaponCount,
            (int) gCycleVar.cycle[0].status.weaponEnergy);

    {
        u32 ct;

        for (ct = 0; ct < CycleGetNumCycles(); ct++) {
            if (ct == 4) {
                break;
            }

            ConPrintf(ct * 22 + cx, cy, false, "%d shld=%.0f body=%.0f", ct, gCycleVar.cycle[ct].status.shieldEnergy,
                    gCycleVar.cycle[ct].status.bodyEnergy);
        }
    }

    cx = 2;
    cy++;

    {
        sCycle *pCycle;
        sItems *pItems;

        pCycle = CycleGetCycle(0);
        pItems = &pCycle->items;
        if (pItems->invincible != 0.0f || pItems->speedIncrease || pItems->fullShield) {
            cy++;
            if (pItems->invincible != 0.0f) {
                ConPrintf(cx, cy, false, "INVINCIBLE %d", time - pItems->invincibleTime);
            }
            if (pItems->speedIncrease) {
                ConPrintf(cx + 20, cy, false, "SPEEDUP %d", time - pItems->speedIncreaseTime);
            }
            if (pItems->fullShield) {
                ConPrintf(cx + 40, cy, false, "FULLSHIELD");
            }
        }
    }

    if (!pHeld) {
        return;
    }

    cy++;

    switch (pHeld->type) {
    case WEAPON_CANNON1:
        ConPrintf(cx, cy, false, "CANNON1");
        break;
    case WEAPON_CANNON2:
        ConPrintf(cx, cy, false, "CANNON2");
        break;
    case WEAPON_CANNON3:
        ConPrintf(cx, cy, false, "CANNON3");
        break;
    case WEAPON_ROCKET1:
        ConPrintf(cx, cy, false, "ROCKET1");
        break;
    case WEAPON_ROCKET2:
        ConPrintf(cx, cy, false, "ROCKET2");
        break;
    case WEAPON_ROCKET3:
        ConPrintf(cx, cy, false, "ROCKET3");
        break;
    case WEAPON_BOMB1:
        ConPrintf(cx, cy, false, "BOMB1");
        break;
    case WEAPON_BOMB2:
        ConPrintf(cx, cy, false, "BOMB2");
        break;
    case WEAPON_BOMB3:
        ConPrintf(cx, cy, false, "BOMB3");
        break;
    case WEAPON_ELECTRICAL1:
        ConPrintf(cx, cy, false, "ELECTRICAL1");
        break;
    case WEAPON_ELECTRICAL2:
        ConPrintf(cx, cy, false, "ELECTRICAL2");
        break;
    case WEAPON_ELECTRICAL3:
        ConPrintf(cx, cy, false, "ELECTRICAL3");
        break;
    case WEAPON_ENERGY1:
        ConPrintf(cx, cy, false, "ENERGY1");
        break;
    case WEAPON_ENERGY2:
        ConPrintf(cx, cy, false, "ENERGY2");
        break;
    case WEAPON_ENERGY3:
        ConPrintf(cx, cy, false, "ENERGY3");
        break;
    case WEAPON_DEATHSTRIKE:
        ConPrintf(cx, cy, false, "DEATHSTRIKE");
        break;
    case WEAPON_ROBOHUNTER:
        ConPrintf(cx, cy, false, "ROBOHUNTER");
        break;
    case WEAPON_LEECH:
        ConPrintf(cx, cy, false, "LEECH");
        break;
    case WEAPON_RAPIER:
        ConPrintf(cx, cy, false, "RAPIER");
        break;
    case WEAPON_SMOKEBURST:
        ConPrintf(cx, cy, false, "SMOKEBURST");
        break;
    case WEAPON_MINES:
        ConPrintf(cx, cy, false, "MINES");
        break;
    case WEAPON_NUKE:
        ConPrintf(cx, cy, false, "NUKE");
        break;
    }

    if (pHeld->doubleHit) {
        ConPrintf(cx + 20, cy, false, "DOUBLEHIT");
    }
    if (pHeld->quad) {
        ConPrintf(cx + 40, cy, false, "QUAD");
    }

    cy++;

    if (gCycleVar.cycle[0].items.pSecondary->active) {
        if (gCycleVar.cycle[0].items.pSecondary->pWeapon) {
            if (gCycleVar.cycle[0].items.pSecondary->pWeapon->type == WEAPON_DEATHSTRIKE) {
                s32 *pTargetList = (s32 *) gCycleVar.cycle[0].items.pSecondary->pWeapon->pWeaponSubEnd;
                s32 *pTargetListCount = pTargetList;
                s32 *pTargetListTemp;
                s32 ct;

                cy++;

                if (pTargetList) {
                    pTargetListTemp = &pTargetList[gCycleVar.cycle[0].items.pSecondary->pWeapon->misc2] + 1;
                    if (*pTargetListCount) {
                        ConPrintf(2, cy, false, "CUR DEATH %d   LIST ", *pTargetListTemp);
                    } else {
                        ConPrintf(2, cy, false, "CUR DEATH NONE LIST NONE");
                    }

                    pTargetListTemp = &pTargetList[1];
                    for (ct = 0; ct < *pTargetListCount; ct++) {
                        ConPrintf(ct * 2 + 22, cy, false, "%d ", *pTargetListTemp);
                        pTargetListTemp++;
                    }
                }
            }
        }
    }

    if (pHeld->pWeapon) {
        if (pHeld->mode == 1) {
            sCycle *pOwner = CycleGetCycle(pHeld->pWeapon->owner);
            s32 ct;

            if (pOwner->weaponInfo.canFire) {
                for (ct = 0; ct < 6; ct++) {
                    switch (pOwner->weaponInfo.lockOnHim[ct].type) {
                    case WEAPON_LOCK_SCENERY:
                        ConPrintf(ct * 5, cy, false, "%d DEF  ", ct);
                        break;
                    case WEAPON_LOCK_OBJECT:
                        ConPrintf(ct * 5, cy, false, "%d DFO  ", ct);
                        break;
                    case WEAPON_LOCK_TURRET:
                        ConPrintf(ct * 5, cy, false, "%d OFF  ", ct);
                        break;
                    case WEAPON_LOCK_BIKE:
                        ConPrintf(ct * 5, cy, false, "%d BIK  ", ct);
                        break;
                    }
                }
            }
        } else {
            if (pHeld->mode == 2) {
                if (pHeld->pWeapon->misc == 0) {
                    s32 timeDiff = pHeld->pWeapon->timeWhenEnds - time;

                    ConPrintf(cx, cy, false, "CHARGING UP %d", timeDiff);
                }
                if (pHeld->pWeapon->misc == 1) {
                    ConPrintf(cx, cy, false, "CHARGING UP - READY");
                }
            } else {
                ConPrintf(cx, cy, false, "ACTIVE - FIRED");
            }
        }

        cy++;
    }

    if (gCycleVar.cycle[0].items.target != -1) {
        sVec3 pos = { 0.0f, 0.0f, 1.0f };
        sVec3 thick = { 0.2f, 0.2f, 0.2f };

        Vec3_ScaleCopy(&pos, &pos, gCycleVar.cycle[0].items.targetDist);
        Vec3_MulMat(&pos, &pos, &gCycleVar.cycle[0].weaponInfo.mat);
        Vec3_Add(&pos, &pos, &gCycleVar.cycle[0].pos);

        WeaponDebugDrawLine(&gCycleVar.cycle[0].pos, &pos, &thick, 0xFFFFFFFF);
    }
}

/*
================
WeaponDebugDisplay

Draws the axes of a weapon
================
*/
void WeaponDebugDisplay(sWeapon *pWeapon)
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

    Vec3_MulMat(&dir[0], &dir[0], &pWeapon->mat);
    Vec3_MulMat(&dir[1], &dir[1], &pWeapon->mat);
    Vec3_MulMat(&dir[2], &dir[2], &pWeapon->mat);

    Vec3_Add(&dir[0], &dir[0], &pWeapon->pos);
    Vec3_Add(&dir[1], &dir[1], &pWeapon->pos);
    Vec3_Add(&dir[2], &dir[2], &pWeapon->pos);

    XBegin(X_LINES);
    XColor(64, 64, 255, 255);
    XVertex(pWeapon->pos.x, pWeapon->pos.y, pWeapon->pos.z);
    XVertex(dir[0].x, dir[0].y, dir[0].z);

    XColor(255, 64, 255, 255);
    XVertex(pWeapon->pos.x, pWeapon->pos.y, pWeapon->pos.z);
    XVertex(dir[1].x, dir[1].y, dir[1].z);

    XColor(64, 255, 64, 255);
    XVertex(pWeapon->pos.x, pWeapon->pos.y, pWeapon->pos.z);
    XVertex(dir[2].x, dir[2].y, dir[2].z);
    XEnd();
}

/*
================
WeaponTurretDebugDisplay

Draws the axes and the line of fire of all turrets
================
*/
void WeaponTurretDebugDisplay(void)
{
    s32 ct;
    sVec3 pos;    // unused in the original as well

    if (gWeaponVar.bDebugTurrets) {
        if (gLevelVar.pLevelRes->pWeaponInstances) {
            sWeaponLev_Instance *pInstance = gLevelVar.pLevelRes->pWeaponInstances->pWeaponLev_Instances;

            for (ct = 0; ct < gLevelVar.pLevelRes->pWeaponInstances->numInstances; ct++) {
                sVec3 norm = { 0.0f };
                sVec3 thick = { 0.1f, 0.1f, 0.1f };
                sVec3 up = { 0.0f, 9.0f, 0.0f };
                sVec3 right = { 6.0f, 0.0f, 0.0f };
                sVec3 normEnd = { 0.0f, 0.0f, 12.0f };
                sVec3 normLeft = { -3.0f, 0.0f, 9.0f };
                sVec3 normRight = { 3.0f, 0.0f, 9.0f };

                if (pInstance->pWeapon) {
                    sWeaponResLev_Gunturret *pRes = (sWeaponResLev_Gunturret *) pInstance->pWeapon->pRes;
                    sVec3 midPos;
                    sVec3 offset;

                    // the line of fire
                    Vec3_Copy(&norm, &pInstance->pWeapon->norm);
                    Vec3_Scale(&norm, 100.0f);
                    Vec3_Copy(&midPos, &pInstance->pWeapon->pos);
                    Vec3_Copy(&offset, &pRes->gunOffset[0]);
                    offset.x = 0.0f;
                    offset.z = 0.0f;
                    Vec3_MulMat(&offset, &offset, &pInstance->pWeapon->mat);
                    Vec3_Add(&midPos, &midPos, &offset);
                    Vec3_Add(&norm, &norm, &midPos);
                    WeaponDebugDrawLine(&midPos, &norm, &thick, 0xFFFFFFFF);

                    // its axes, with an arrow in front
                    Vec3_MulMat(&normEnd, &normEnd, &pInstance->pWeapon->mat);
                    Vec3_MulMat(&normLeft, &normLeft, &pInstance->pWeapon->mat);
                    Vec3_MulMat(&normRight, &normRight, &pInstance->pWeapon->mat);
                    Vec3_Add(&normEnd, &normEnd, &pInstance->pWeapon->pos);
                    Vec3_Add(&normLeft, &normLeft, &pInstance->pWeapon->pos);
                    Vec3_Add(&normRight, &normRight, &pInstance->pWeapon->pos);
                    Vec3_MulMat(&up, &up, &pInstance->pWeapon->mat);
                    Vec3_MulMat(&right, &right, &pInstance->pWeapon->mat);
                    Vec3_Add(&up, &up, &pInstance->pWeapon->pos);
                    Vec3_Add(&right, &right, &pInstance->pWeapon->pos);

                    thick.x = 0.02f;
                    thick.y = 0.02f;
                    thick.z = 0.02f;
                    WeaponDebugDrawLine(&pInstance->pWeapon->pos, &normEnd, &thick, 0xFFFF4040);
                    WeaponDebugDrawLine(&normEnd, &normLeft, &thick, 0xFFFF4040);
                    WeaponDebugDrawLine(&normEnd, &normRight, &thick, 0xFFFF4040);

                    WeaponDebugDrawLine(&pInstance->pWeapon->pos, &up, &thick, 0xFF40FF40);

                    WeaponDebugDrawLine(&pInstance->pWeapon->pos, &right, &thick, 0xFF4040FF);
                }

                pInstance++;
            }
        }
    }
}

/*
================
WeaponDebugDrawLine

Draws a line with a thickness
================
*/
void WeaponDebugDrawLine(sVec3 *pStart, sVec3 *pEnd, sVec3 *line_thickness, u32 color)
{
    sVec3 vlist[4];

    vlist[0].x = pStart->x - line_thickness->x;
    vlist[0].y = pStart->y - line_thickness->y;
    vlist[0].z = pStart->z - line_thickness->z;

    vlist[1].x = pStart->x + line_thickness->x;
    vlist[1].y = pStart->y + line_thickness->y;
    vlist[1].z = pStart->z + line_thickness->z;

    vlist[2].x = pEnd->x - line_thickness->x;
    vlist[2].y = pEnd->y - line_thickness->y;
    vlist[2].z = pEnd->z - line_thickness->z;

    vlist[3].x = pEnd->x + line_thickness->x;
    vlist[3].y = pEnd->y + line_thickness->y;
    vlist[3].z = pEnd->z + line_thickness->z;

    WeaponDebugDrawStrip(vlist, color, 0);
}

/*
================
WeaponDebugDrawStrip

Draws four points as a strip in one colour
================
*/
void WeaponDebugDrawStrip(sVec3 *vertsList, s32 color, u8 flag)
{
    s32 RGBA[4];

    RGBA[0] = color;
    RGBA[1] = color;
    RGBA[2] = color;
    RGBA[3] = color;

    XDisable(X_BLEND);
    XDisable(X_LIGHTING);
    XEnable(X_DEPTH_TEST);
    XBegin(X_TRIANGLE_STRIP);
    XEnable(X_CLIPPING);
    XDisable(X_FOG);

    XSetTexture(0, NULL);
    XSetTexture(1, NULL);
    XSetTexture(2, NULL);
    XSetTexture(3, NULL);

    XVertexPointer((f32 *) vertsList, sizeof(vertsList[0]));
    XColorPointer((u8 *) RGBA, sizeof(RGBA[0]));

    XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);

    if (flag) {
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);
    }

    XDisable(X_CLIPPING);
    XEnable(X_FOG);
    XEnd();
}

/*
================
WeaponCycleColTemp

The bike that is within a metre of a point, except the owner
================
*/
sCycle *WeaponCycleColTemp(sVec3 *pPos, s32 owner)
{
    u32 ct;
    sVec3 delta;

    for (ct = 0; ct < CycleGetNumCycles(); ct++) {
        sCycle *pCycle;

        if (owner == ct) {
            continue;
        }

        pCycle = CycleGetCycle(ct);
        if (pCycle->status.alive) {
            continue;
        }
        if (pCycle->pAIBike->lapNo > gGameVar.raceInfo.numLaps) {
            continue;
        }

        Vec3_Sub(&delta, &pCycle->pos, pPos);
        if (Vec3_Len(&delta) < 1.0f) {
            return pCycle;
        }
    }

    return NULL;
}

/*
================
WeaponInstanceColTemp

The turret that a point is in
================
*/
sWeaponLev_Instance *WeaponInstanceColTemp(sVec3 *pPos)
{
    s32 ct;
    sWeaponLev_Instance *pInstance;

    if (gLevelVar.pLevelRes->pWeaponInstances) {
        pInstance = gLevelVar.pLevelRes->pWeaponInstances->pWeaponLev_Instances;

        for (ct = 0; ct < gLevelVar.pLevelRes->pWeaponInstances->numInstances; ct++) {
            if (pInstance->pWeapon) {
                if (WeaponLev_InstanceBBCheck(pInstance->pWeapon, pPos)) {
                    return pInstance;
                }
            }
            pInstance++;
        }
    }

    return NULL;
}

/*
================
WeaponLev_InstanceBBCheck

Whether a point is in the box of a turret
================
*/
s32 WeaponLev_InstanceBBCheck(sWeapon *pWeapon, sVec3 *pPos)
{
    // a turret keeps the corners of its box in vel and velLocal
    if (pPos->x < pWeapon->vel.x) {
        return 0;
    }
    if (pPos->x > pWeapon->velLocal.x) {
        return 0;
    }
    if (pPos->y < pWeapon->vel.y) {
        return 0;
    }
    if (pPos->y > pWeapon->velLocal.y) {
        return 0;
    }
    if (pPos->z < pWeapon->vel.z) {
        return 0;
    }
    if (pPos->z > pWeapon->velLocal.z) {
        return 0;
    }

    return 1;
}

/*
================
WeaponLevelSkipTurrets

The turrets only shoot in one kind of race
================
*/
s32 WeaponLevelSkipTurrets(void)
{
    return gGameVar.raceInfo.raceSubType != CAREER_RACE_WARMONGER;
}
