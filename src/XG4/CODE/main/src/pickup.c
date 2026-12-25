// pickup.c -- energy orbs and weapon portals on the track

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/mathtrig.h"
#include "cycle.h"
#include "utility/inc/utility.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "xg4camera.h"
#include "xai.h"
#include "pickup.h"

sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
sPickupClass gPickupVar;

/*
================
PickupInit

Prepares the portals of the level that belong to the kind of race. Each goes to 1 metre above the track
================
*/
void PickupInit(void)
{
    sPickupClass *pPickupVar = &gPickupVar;
    s32 i;
    sVec3 NewPos;
    sVec3 NewNormal;
    sVec3 end;
    int MtlId;

    pPickupVar->pRes = NULL;
    pPickupVar->ppCurrentPortals = NULL;
    pPickupVar->currentNumPortals = 0;

    if (!gLevelVar.pLevelRes->pPickupResources) {
        pPickupVar->currentNumPortals = 0;
        return;
    }

    Mat33_SetIdentity(&pPickupVar->RotateMatrix);
    pPickupVar->counter = 0;
    pPickupVar->angle = 0.0f;

    pPickupVar->pRes = gLevelVar.pLevelRes->pPickupResources;

    if (gGameVar.raceInfo.raceSubType == CAREER_RACE_BOOST || gGameVar.raceInfo.raceType == RACE_TYPE_BOOSTMODE) {
        pPickupVar->currentNumPortals = pPickupVar->pRes->numBoostPortals;
        pPickupVar->ppCurrentPortals = pPickupVar->pRes->ppBoostPortals;

        if (!pPickupVar->currentNumPortals || !pPickupVar->ppCurrentPortals) {
            pPickupVar->ppCurrentPortals = NULL;
            pPickupVar->currentNumPortals = 0;
        }
    } else {
        pPickupVar->currentNumPortals = pPickupVar->pRes->numStandardPortals;
        pPickupVar->ppCurrentPortals = pPickupVar->pRes->ppStandardPortals;

        if (!pPickupVar->currentNumPortals || !pPickupVar->ppCurrentPortals) {
            pPickupVar->ppCurrentPortals = NULL;
            pPickupVar->currentNumPortals = 0;
        }
    }

    if (gGameVar.raceInfo.raceSubType == CAREER_RACE_NO_WEAPON) {
        pPickupVar->ppCurrentPortals = NULL;
        pPickupVar->currentNumPortals = 0;
    }

    if (pPickupVar->currentNumPortals) {
        MemBlockAllocLo((memHandle *) &pPickupVar->pPickups, pPickupVar->currentNumPortals * sizeof(sPickupInGame));

        memset(pPickupVar->pPickups, 0, pPickupVar->currentNumPortals * sizeof(sPickupInGame));

        // each portal goes down onto the track, by at most 5 metres
        for (i = 0; i < pPickupVar->currentNumPortals; i++) {
            end.x = pPickupVar->ppCurrentPortals[i].Mat.Xy;
            end.y = pPickupVar->ppCurrentPortals[i].Mat.Yy;
            end.z = pPickupVar->ppCurrentPortals[i].Mat.Zy;
            Vec3_Scale(&end, -5.0f);
            end.x += pPickupVar->ppCurrentPortals[i].pos.x;
            end.y += pPickupVar->ppCurrentPortals[i].pos.y;
            end.z += pPickupVar->ppCurrentPortals[i].pos.z;

            if (XG4ColRayCast(&pPickupVar->ppCurrentPortals[i].pos, &end, &NewPos, &NewNormal, &MtlId)) {
                NewPos.x += pPickupVar->ppCurrentPortals[i].Mat.Xy;
                NewPos.y += pPickupVar->ppCurrentPortals[i].Mat.Yy;
                NewPos.z += pPickupVar->ppCurrentPortals[i].Mat.Zy;

                pPickupVar->ppCurrentPortals[i].pos.x = NewPos.x;
                pPickupVar->ppCurrentPortals[i].pos.y = NewPos.y;
                pPickupVar->ppCurrentPortals[i].pos.z = NewPos.z;
            }

            NewPos.x = fabsf(pPickupVar->ppCurrentPortals[i].pos.x) - 3.0f;
            if (NewPos.x < 0.0f) {
                NewPos.x = 0.0f;
            }
            NewPos.y = fabsf(pPickupVar->ppCurrentPortals[i].pos.y) - 3.0f;
            if (NewPos.y < 0.0f) {
                NewPos.y = 0.0f;
            }
            NewPos.z = fabsf(pPickupVar->ppCurrentPortals[i].pos.z) - 3.0f;
            if (NewPos.z < 0.0f) {
                NewPos.z = 0.0f;
            }
            pPickupVar->ppCurrentPortals[i].DistanceToZero = Vec3_LenSquared(&NewPos);
        }

        qsort(pPickupVar->ppCurrentPortals, pPickupVar->currentNumPortals, sizeof(sPortal), PickupSortZeroDistance);
    }
}

/*
================
PickupTerm

Frees the portals
================
*/
void PickupTerm(void)
{
    sPickupClass *pPickupVar = &gPickupVar;

    if (pPickupVar->currentNumPortals) {
        MemBlockFree((memHandle *) &pPickupVar->pPickups);
        pPickupVar->pPickups = NULL;

        pPickupVar->ppCurrentPortals = NULL;
    }
}

/*
================
PickupProcessAll

Gives the players what they drive through, and brings back the portals that were gone for long enough
================
*/
void PickupProcessAll(u32 time)
{
    sPickupClass *pPickupVar = &gPickupVar;
    sPickupInGame *pPickup;
    u32 i;
    s32 PortalNumber;
    u32 timeMs;

    if (!pPickupVar->currentNumPortals) {
        return;
    }

    if (PickupIsDisabled()) {
        return;
    }

    timeMs = time / 1000;

    pPickupVar->counter++;
    if (pPickupVar->counter >= 2) {
        pPickupVar->counter = 0;
        pPickupVar->angle += 600.0f;
        Mat33_SetRotY(&pPickupVar->RotateMatrix, pPickupVar->angle);
    }

    for (i = 0; i < gPlayerVar.numPlayers; i++) {
        sCycle *pCycle;

        pCycle = CycleGetCycle(i);

        PortalNumber = PickupCheckPortalCollision(&pCycle->pos, timeMs, pCycle);

        if (PortalNumber != -1) {
            switch (pPickupVar->ppCurrentPortals[PortalNumber].pModel->type) {
            case 0:    // a weapon
                ItemsCycleUpdate(&pCycle->items, i, 1, timeMs);

                SoundPlayPickup(pCycle);
                break;
            case 1:
                if (pCycle->physics.boostAccel < 10.0f) {
                    pCycle->physics.boostAccel += 1.0f;
                }

                SoundPlayPickup(pCycle);
                break;
            case 2:
                if (pCycle->physics.boostTopSpeed < 10.0f) {
                    pCycle->physics.boostTopSpeed += 1.0f;
                }

                SoundPlayPickup(pCycle);
                break;
            case 3:
                if (pCycle->physics.boostGrip < 10.0f) {
                    pCycle->physics.boostGrip += 1.0f;
                }

                SoundPlayPickup(pCycle);
                break;
            }
        }
    }

    for (i = 0; i < pPickupVar->currentNumPortals; i++) {
        pPickup = &pPickupVar->pPickups[i];

        // visible means that it was picked up
        if (pPickup->visible == true) {
            if (timeMs >= pPickup->timelastpickedup + pPickupVar->ppCurrentPortals[i].pModel->respawntime) {
                pPickup->visible = false;
                pPickup->timelastpickedup = 0;
            }
        }
    }
}

/*
================
PickupReset

Brings back all portals
================
*/
void PickupReset(void)
{
    sPickupClass *pPickupVar = &gPickupVar;
    sPickupInGame *pPickup;
    u32 i;

    if (!pPickupVar->currentNumPortals) {
        return;
    }

    for (i = 0; i < pPickupVar->currentNumPortals; i++) {
        pPickup = &pPickupVar->pPickups[i];

        pPickup->visible = false;
        pPickup->timelastpickedup = 0;
    }
}

/*
================
PickupCheckPortalCollision

The number of the portal that a bike touches, or -1. It is gone after that
================
*/
s32 PickupCheckPortalCollision(sVec3 *pPos, u32 time, sCycle *pCycle)
{
    sPickupClass *pPickupVar = &gPickupVar;
    sPickupInGame *pPickup;
    s32 i;
    s32 n;
    sVec3 Vec;
    f32 Distance;

    Distance = Vec3_LenSquared(pPos);

    // the portals are sorted by their distance to the origin
    i = 0;
    while (i < pPickupVar->currentNumPortals && pPickupVar->ppCurrentPortals[i].DistanceToZero < Distance) {
        i++;
    }

    for (n = 0; n < 2; n++) {
        i--;
        if (i < 0) {
            i = 0;
        }
        pPickup = &pPickupVar->pPickups[i];
        if (pPickupVar->ppCurrentPortals[i].pModel->type == 0
                && pCycle->items.points == pCycle->items.secondaryListCt) {
            continue;
        }

        if (pPickupVar->ppCurrentPortals[i].pModel->type == 0 && pCycle->items.secondarySelected != -1) {
            continue;
        }

        if (!pPickup->visible) {
            Vec3_Sub(&Vec, &pPickupVar->ppCurrentPortals[i].pos, pPos);

            if (fabsf(Vec.x) < 1.6f && fabsf(Vec.y) < 1.6f && fabsf(Vec.z) < 1.6f) {
                pPickup->visible = true;
                pPickup->timelastpickedup = time;
                return i;
            }
        }
    }

    return -1;
}

/*
================
PickupDisplaySolid

Draws the solid parts of a portal. k is its number plus 1
================
*/
void PickupDisplaySolid(void *k)
{
    sPickupClass *pPickupVar = &gPickupVar;
    s32 count;
    s32 visresult;
    s32 i = (s32) k - 1;
    sVec3 Min;
    sVec3 Max;
    sVec3 *pMin1;
    sVec3 *pMax1;

    pMax1 = &pPickupVar->ppCurrentPortals[i].pModel->AABBMax;
    pMin1 = &pPickupVar->ppCurrentPortals[i].pModel->AABBMin;

    Vec3_Add(&Max, pMax1, &pPickupVar->ppCurrentPortals[i].pos);
    Vec3_Add(&Min, pMin1, &pPickupVar->ppCurrentPortals[i].pos);

    visresult = WorldCullVisibilityAABB(&Min, &Max);

    if (visresult == INTERSECTION) {
        XEnable(X_CLIPPING);
    } else if (visresult == ALL_IN) {
        XDisable(X_CLIPPING);
    } else {
        return;
    }

    XDisable(X_LIGHTING);
    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();
    XTranslate(pPickupVar->ppCurrentPortals[i].pos.x, pPickupVar->ppCurrentPortals[i].pos.y,
            pPickupVar->ppCurrentPortals[i].pos.z);
    XMultMatrix33(&pPickupVar->ppCurrentPortals[i].Mat);
    XMultMatrix33(&pPickupVar->RotateMatrix);

    count = 0;
    while (pPickupVar->ppCurrentPortals[i].pModel->ppXMDSolid[count]) {
        XRenderObject(pPickupVar->ppCurrentPortals[i].pModel->ppXMDSolid[count]);
        count++;
    }
    XPopMatrix();
}

/*
================
PickupDisplayAlpha

Draws the parts of a portal that have alpha. k is its number plus 1
================
*/
void PickupDisplayAlpha(void *k)
{
    sPickupClass *pPickupVar = &gPickupVar;
    s32 count;
    s32 visresult;
    sVec3 Min;
    sVec3 Max;
    sVec3 *pMin1;
    sVec3 *pMax1;
    s32 i = (s32) k - 1;

    pMax1 = &pPickupVar->ppCurrentPortals[i].pModel->AABBMax;
    pMin1 = &pPickupVar->ppCurrentPortals[i].pModel->AABBMin;

    Vec3_Add(&Max, pMax1, &pPickupVar->ppCurrentPortals[i].pos);
    Vec3_Add(&Min, pMin1, &pPickupVar->ppCurrentPortals[i].pos);

    visresult = WorldCullVisibilityAABB(&Min, &Max);

    if (visresult == INTERSECTION) {
        XEnable(X_CLIPPING);
    } else if (visresult == ALL_IN) {
        XDisable(X_CLIPPING);
    } else {
        return;
    }

    XDisable(X_LIGHTING);
    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();
    XTranslate(pPickupVar->ppCurrentPortals[i].pos.x, pPickupVar->ppCurrentPortals[i].pos.y,
            pPickupVar->ppCurrentPortals[i].pos.z);
    XMultMatrix33(&pPickupVar->ppCurrentPortals[i].Mat);
    XMultMatrix33(&pPickupVar->RotateMatrix);

    count = 0;
    while (pPickupVar->ppCurrentPortals[i].pModel->ppXMDAlpha[count]) {
        XRenderObject(pPickupVar->ppCurrentPortals[i].pModel->ppXMDAlpha[count]);
        count++;
    }
    XPopMatrix();
}

/*
================
PickupDisplayAll

Hands all portals to the renderer
================
*/
void PickupDisplayAll(void)
{
    sPickupClass *pPickupVar = &gPickupVar;
    sPickupInGame *pPickup;
    u32 i;

    if (!pPickupVar->currentNumPortals) {
        return;
    }

    if (PickupIsDisabled()) {
        return;
    }

    for (i = 0; i < pPickupVar->currentNumPortals; i++) {
        pPickup = &pPickupVar->pPickups[i];

        if (!pPickup->visible) {
            // the number is passed one higher, and the two functions take one off again
            WorldRenderInsertNonSortObject((void *) (i + 1), PickupDisplaySolid);
            WorldRenderInsertSortObject((void *) (i + 1), PickupDisplayAlpha, &pPickupVar->ppCurrentPortals[i].pos);
        }
    }
}

/*
================
PickupSortZeroDistance

Compares two portals for qsort, by their distance to the origin
================
*/
int PickupSortZeroDistance(void *pA, void *pB)
{
    if (((sPortal *) pA)->DistanceToZero > ((sPortal *) pB)->DistanceToZero) {
        return 1;
    }
    if (((sPortal *) pA)->DistanceToZero < ((sPortal *) pB)->DistanceToZero) {
        return -1;
    }
    return 0;
}
