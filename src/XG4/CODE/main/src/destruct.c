// destruct.c -- objects of the track that can be shot to pieces

#include "common.h"
#include "maths/inc/vecmat.h"
#include "cycle.h"
#include "xg4camera.h"
#include "utility/inc/utility.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "xai.h"

u32 gpooo = 0;
u32 gDShowDest = 0;
sDestructClass gDestructVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
DestructDestroy

Goes on to the next stage of an object that is being destroyed, once the time for it has come. Returns whether it is over
================
*/
s32 DestructDestroy(u32 time, sDestructEntry *pEntry, s32 which)
{
    u32 finished = 0;

    switch (pEntry->Current) {
    case 0:
        if (time < pEntry->LastTime + pEntry->delay2) {
            return 0;
        }
        break;
    case 1:
        if (time < pEntry->LastTime + pEntry->delay3) {
            return 0;
        }
        break;
    case 2:
        if (time < pEntry->LastTime + pEntry->delay4) {
            return 0;
        }
        break;
    }

    pEntry->Current++;

    if (pEntry->hitPointsFlickerRuntime) {
        pEntry->hitPointsFlickerRuntime = 0;
    }

    pEntry->LastTime = time;

    if (pEntry->Current >= pEntry->stages) {
        DestructObjectBegin(pEntry, time);
        pEntry->Current = pEntry->stages - 1;
        return 1;
    }

    if (!pEntry->pObjSolid[pEntry->Current]) {
        gDestructVar.desRenderSolid[which] = 0;
        finished = 1;
    }

    if (!pEntry->pObjAlpha[pEntry->Current]) {
        gDestructVar.desRenderAlpha[which] = 0;
        finished++;
    } else {
        gDestructVar.desRenderAlpha[which] = 1;
    }

    // nothing left to draw
    if (finished == 2) {
        DestructObjectBegin(pEntry, time);
        return 1;
    }

    SoundPlayExplosion(&pEntry->pIns->pos);

    if (pEntry->pVeffectRes[pEntry->Current]) {
        sVec3 normTemp = { 0.0f, -1.0f, 0.0f };
        sVeffectRes *pVeffectRes;

        if (pEntry->type == 0) {
            Vec3_Set(&normTemp, 0.0f, 0.0f, 1.0f);
            Vec3_MulMat(&normTemp, &normTemp, &pEntry->pIns->mat);

            pEntry->pVeffect[pEntry->Current] = VeffectAdd((u32) pEntry->pVeffectRes[pEntry->Current], pEntry, NULL, &normTemp,
                    VEFFECT_PARENT_DESTRUCT, &pEntry->pVeffect[pEntry->Current], 0);
        } else {
            pEntry->pVeffect[pEntry->Current] = VeffectAdd((u32) pEntry->pVeffectRes[pEntry->Current], pEntry, NULL, &normTemp,
                    VEFFECT_PARENT_DESTRUCT, &pEntry->pVeffect[pEntry->Current], 0);
        }

        pVeffectRes = pEntry->pVeffectRes[pEntry->Current];
        if (pVeffectRes->pParticleSystem) {
            if (strstr(pVeffectRes->pParticleSystem->pDesc->pName, "pipe_fire_mc")) {
                // the last object's place holds the number of the fire's sound
                s32 *pSource = (s32 *) &pEntry->pObject[5];

                *pSource = SndCreateSource(18, 1);
                SndSet3Dprops(*pSource, &pEntry->pVeffect[pEntry->Current]->pos, NULL);
                SndPlay(*pSource, 0);
            }
        }
    }

    return 0;
}

/*
================
DestructObjectBegin

Lets the pieces of an object come loose
================
*/
void DestructObjectBegin(sDestructEntry *pEntry, u32 time)
{
    u32 ct;

    for (ct = 0; ct < 6; ct++) {
        if (pEntry->pObjectRes[ct]) {
            sVec3 objPos;

            memset(&objPos, 0, sizeof(objPos));
            Vec3_Add(&objPos, &objPos, &pEntry->pIns->pos);
            pEntry->pObject[ct] = ObjectAdd(pEntry->pObjectRes[ct], &objPos, pEntry, time);
        }
    }
}

/*
================
DestructProcess

Goes on with all objects that are being destroyed
================
*/
void DestructProcess(u32 time)
{
    sDestructEntry *pEntry;
    u32 i;
    static bool bFirst = true;

    if (!gLevelVar.pLevelRes->pDestruct) {
        return;
    }

    if (bFirst == true) {
        gLevelVar.pLevelRes->pDestruct->LastTime = time;
        for (i = 0; i < gLevelVar.pLevelRes->pDestruct->numObjects; i++) {
            gLevelVar.pLevelRes->pDestruct->pEntrys[i].AlterTime = 0;
            gLevelVar.pLevelRes->pDestruct->pEntrys[i].LastTime = 0;
        }
        bFirst = false;
    } else {
        for (i = 0; i < gLevelVar.pLevelRes->pDestruct->numObjects; i++) {
            pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[i];

            if (gDestructVar.desFlags[i] == true) {
                if (DestructDestroy(time, pEntry, i)) {
                    gDestructVar.desFlags[i] = 2;
                }
            }
        }
    }
}

/*
================
DestructRender

Hands the objects that a camera can see to the renderer. One that was hit flickers
================
*/
void DestructRender(sGameClass *pGameVar)
{
    u32 i;
    u32 ct;
    sDestructEntry *pEntry;

    if (!gLevelVar.pLevelRes->pDestruct) {
        return;
    }

    switch (pGameVar->gameState) {
    case GAME_STATE_NULL:
    case GAME_STATE_DEBUG_FRONTEND:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_PRERACE_LOADINTRO:
    case GAME_STATE_RACEINIT:
    case GAME_STATE_RACERESTART:
    case GAME_STATE_LEVEL_TERM:
    case GAME_STATE_ATTRACTMODE_INIT:
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        break;
    case GAME_STATE_RACEINTRO_LOADLEVEL:
    case GAME_STATE_RACEFLYBY:
    case GAME_STATE_COUNTDOWN:
    case GAME_STATE_RACE:
    case GAME_STATE_ATTRACTMODE:
        for (i = 0; i < gLevelVar.pLevelRes->pDestruct->numObjects; i++) {
            u32 rendered = 0;

            pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[i];

            for (ct = 0; ct < 2; ct++) {
                if (XG4CameraActive(ct) == true) {
                    if ((pEntry->selection & gXG4CameraVar.XG4Camera[ct].selset) || gWorldRender.bSkipSelSets || pEntry->selection == 0) {
                        if (!rendered) {
                            rendered = 1;
                            pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[i];

                            if (gDestructVar.desRenderSolid[i] == 1) {
                                WorldRenderInsertNonSortObject(pEntry, DestructRenderObjectSolid);
                            }

                            if (gDestructVar.desRenderAlpha[i] == 1) {
                                if (pEntry->pObjAlpha[pEntry->Current]) {
                                    if (pEntry->hitPointsFlickerRuntime == 0) {
                                        WorldRenderInsertSortObject(pEntry, DestructRenderObjectAlpha, &pEntry->pIns->pos);
                                    } else {
                                        u16 rand = RandomGetNDRange2(0, 1000);

                                        if (pEntry->AlterTime != 1000 && rand < pEntry->AlterTime) {
                                            if (!gGameVar.bRacePaused) {
                                                if (pEntry->hitPointsFlickerRuntime == 2) {
                                                    pEntry->hitPointsFlickerRuntime = 1;
                                                } else {
                                                    pEntry->hitPointsFlickerRuntime = 2;
                                                }
                                            }
                                        }
                                        WorldRenderInsertSortObject(pEntry, DestructRenderObjectAlpha, &pEntry->pIns->pos);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        break;
    default:
        break;
    }
}

/*
================
DestructVisibilityOOBB

Whether a turned object can be seen: always
================
*/
u32 DestructVisibilityOOBB(sDestructInstance *pIns)
{
    return 1;
}

/*
================
DestructRenderObjectSolid

Draws the solid part of an object
================
*/
void DestructRenderObjectSolid(sDestructEntry *pEntry)
{
    s32 current;
    s32 visresult;

    if (pEntry && pEntry->pIns) {
        if (pEntry->pIns->objectOrient) {
            visresult = DestructVisibilityOOBB(pEntry->pIns);
            if (!visresult) {
                return;
            }
        } else {
            visresult = WorldCullVisibilityAABB(&pEntry->pIns->AABBMin, &pEntry->pIns->AABBMax);
            if (visresult == INTERSECTION) {
                XEnable(X_CLIPPING);
            } else if (visresult == ALL_IN) {
                XDisable(X_CLIPPING);
            } else {
                return;
            }
        }

        XEnable(X_CLIPPING);

        if (gDestructVar.criteriaBoard != -1 && pEntry->criteria) {
            X_ATXSetToFrame(3, gDestructVar.criteriaBoard);
        }

        if (gWorldRender.bFog == true) {
            XEnable(X_FOG);
        }
        XDisable(X_LIGHTING);

        XMatrixMode(X_MODEL);
        XPushMatrix();
        XLoadIdentity();
        XTranslate(pEntry->pIns->pos.x, pEntry->pIns->pos.y, pEntry->pIns->pos.z);
        XMultMatrix33(&pEntry->pIns->mat);

        current = pEntry->Current;
        XRenderObject(pEntry->pObjSolid[current]);

        XPopMatrix();
    }
}

/*
================
DestructRenderObjectAlpha

Draws the transparent part of an object
================
*/
void DestructRenderObjectAlpha(sDestructEntry *pEntry)
{
    s32 current;
    s32 visresult;

    if (pEntry->pIns->objectOrient) {
        visresult = DestructVisibilityOOBB(pEntry->pIns);
        if (!visresult) {
            return;
        }
    } else {
        visresult = WorldCullVisibilityAABB(&pEntry->pIns->AABBMin, &pEntry->pIns->AABBMax);
        if (visresult == INTERSECTION) {
            XEnable(X_CLIPPING);
        } else if (visresult == ALL_IN) {
            XDisable(X_CLIPPING);
        } else {
            return;
        }
    }

    XEnable(X_CLIPPING);

    if (gDestructVar.criteriaBoard != -1 && pEntry->criteria) {
        X_ATXSetToFrame(3, gDestructVar.criteriaBoard);
    }

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();
    XTranslate(pEntry->pIns->pos.x, pEntry->pIns->pos.y, pEntry->pIns->pos.z);
    XMultMatrix33(&pEntry->pIns->mat);

    // a hit object flickers between this stage and the next one
    if (pEntry->hitPointsFlickerRuntime == 0) {
        current = pEntry->Current;
    } else if (pEntry->hitPointsFlickerRuntime == 2) {
        current = pEntry->Current;
    } else {
        current = pEntry->Current + 1;
    }

    XDisable(X_LIGHTING);
    if (gWorldRender.bFog == true) {
        XEnable(X_FOG);
    }

    XRenderObject(pEntry->pObjAlpha[current]);

    XPopMatrix();
}

/*
================
DestructInit

Makes all objects whole
================
*/
void DestructInit(void)
{
    s32 ct;
    sDestructEntry *pEntry;

    for (ct = 0; ct < 200; ct++) {
        pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

        gDestructVar.desFlags[ct] = 0;

        if (pEntry->pObjSolid[0]) {
            gDestructVar.desRenderSolid[ct] = 1;
        } else {
            gDestructVar.desRenderSolid[ct] = 0;
        }

        if (pEntry->pObjAlpha[0]) {
            gDestructVar.desRenderAlpha[ct] = 1;
        } else {
            gDestructVar.desRenderAlpha[ct] = 0;
        }
    }

    gDestructVar.showCol = 0;
}

/*
================
DestructTerm

Does nothing
================
*/
void DestructTerm(void)
{
}

/*
================
DestructLevelInit

Makes the objects of a level whole, and ends their sounds
================
*/
void DestructLevelInit(void)
{
    u32 ct;
    s32 ct2;
    sDestructEntry *pEntry;

    if (!gLevelVar.pLevelRes->pDestruct) {
        return;
    }

    for (ct = 0; ct < gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
        pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

        for (ct2 = 0; ct2 < 4; ct2++) {
            pEntry->pVeffect[ct2] = NULL;
        }

        pEntry->Current = 0;
        pEntry->LastTime = 0;
        pEntry->hitPointsRuntime = pEntry->hitPoints;
        pEntry->hitPointsFlickerRuntime = 0;
        gDestructVar.desFlags[ct] = 0;

        if (pEntry->pObjSolid[0]) {
            gDestructVar.desRenderSolid[ct] = 1;
        } else {
            gDestructVar.desRenderSolid[ct] = 0;
        }

        if (pEntry->pObjAlpha[0]) {
            gDestructVar.desRenderAlpha[ct] = 1;
        } else {
            gDestructVar.desRenderAlpha[ct] = 0;
        }

        {
            sVeffectRes *pVeffectRes = pEntry->pVeffectRes[pEntry->Current];

            if (pVeffectRes) {
                if (pVeffectRes->pParticleSystem) {
                    if (strstr(pVeffectRes->pParticleSystem->pDesc->pName, "pipe_fire_mc")) {
                        s32 *pSource = (s32 *) &pEntry->pObject[5];

                        if (*pSource != -1) {
                            SndStop(*pSource);
                            SndDestroySource(*pSource, SND_DESTROY_NOW);
                            *pSource = -1;
                        }
                    }
                }
            }
        }
    }
}

/*
================
DestructLevelTerm

Ends the effects and the sounds of the objects of a level
================
*/
void DestructLevelTerm(void)
{
    u32 ct;
    s32 ct2;
    sDestructEntry *pEntry;

    if (!gLevelVar.pLevelRes->pDestruct) {
        return;
    }

    for (ct = 0; ct < gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
        pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

        for (ct2 = 0; ct2 < 4; ct2++) {
            if (pEntry->pVeffect[ct2]) {
                VeffectStop(pEntry->pVeffect[ct2], 0);
                pEntry->pVeffect[ct2] = NULL;
            }
        }

        {
            sVeffectRes *pVeffectRes = pEntry->pVeffectRes[pEntry->Current];

            if (pVeffectRes) {
                if (pVeffectRes->pParticleSystem) {
                    if (strstr(pVeffectRes->pParticleSystem->pDesc->pName, "pipe_fire_mc")) {
                        s32 *pSource = (s32 *) &pEntry->pObject[5];

                        if (*pSource != -1) {
                            SndStop(*pSource);
                            SndDestroySource(*pSource, SND_DESTROY_NOW);
                            *pSource = -1;
                        }
                    }
                }
            }
        }
    }
}

/*
================
DestructColTemp

The number of the whole object that a point is in, or -1
================
*/
s32 DestructColTemp(sVec3 *pPos)
{
    u32 ct;
    sDestructEntry *pEntry;

    if (!gLevelVar.pLevelRes->pDestruct) {
        return -1;
    }

    for (ct = 0; ct < gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
        pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

        if (gDestructVar.desFlags[ct] == 0) {
            if (DestructBBCheck(pEntry, pPos)) {
                return ct;
            }
        }
    }

    return -1;
}

/*
================
DestructDamageReceive

Takes hit points from an object. What no bike has shot (who is -1) does no harm
================
*/
void DestructDamageReceive(s32 entry, f32 damage, s32 quad, s32 who)
{
    s32 hp;
    f32 damageDone;
    sDestructEntry *pEntry;

    if (who != -1) {
        pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[entry];
        damageDone = damage;

        if (quad) {
            damageDone *= 2.0f;
        }

        hp = pEntry->hitPointsRuntime - (s32) damageDone;

        if (hp <= 0) {
            gDestructVar.desFlags[entry] = 1;
            pEntry->hitPointsRuntime = 0;
            pEntry->hitPointsFlicker = 1;
            Criteria_UpdateDestructableObjects(who, pEntry);
        } else {
            pEntry->hitPointsRuntime = hp;

            if (pEntry->hitPointsFlicker) {
                f32 shieldDiff;

                pEntry->hitPointsFlickerRuntime = 2;
                shieldDiff = (f32) hp / pEntry->hitPoints;
                shieldDiff *= 1000.0f;
                pEntry->AlterTime = RandomGetNDRange2(0, shieldDiff);
            }
        }
    }
}

/*
================
DestructBBCheck

Whether a point is in the box round an object
================
*/
s32 DestructBBCheck(sDestructEntry *pEntry, sVec3 *pPos)
{
    if (!pEntry->pIns->objectOrient) {
        if (pPos->x < pEntry->pIns->AABBMin.x) {
            return 0;
        }
        if (pPos->x > pEntry->pIns->AABBMax.x) {
            return 0;
        }
        if (pPos->y < pEntry->pIns->AABBMin.y) {
            return 0;
        }
        if (pPos->y > pEntry->pIns->AABBMax.y) {
            return 0;
        }
        if (pPos->z < pEntry->pIns->AABBMin.z) {
            return 0;
        }
        if (pPos->z > pEntry->pIns->AABBMax.z) {
            return 0;
        }
    } else {
        sVec3 delta;

        Vec3_Sub(&delta, &pEntry->pIns->pos, pPos);
        Vec3_MulMatTransp(&delta, &delta, &pEntry->pIns->mat);

        if (delta.x < pEntry->pIns->AABBMin.x) {
            return 0;
        }
        if (delta.x > pEntry->pIns->AABBMax.x) {
            return 0;
        }
        if (delta.y < pEntry->pIns->AABBMin.y) {
            return 0;
        }
        if (delta.y > pEntry->pIns->AABBMax.y) {
            return 0;
        }
        if (delta.z < pEntry->pIns->AABBMin.z - 0.5f) {
            return 0;
        }
        if (delta.z > pEntry->pIns->AABBMax.z + 0.5f) {
            return 0;
        }
    }

    return 1;
}

/*
================
DestructDebugDraw

Draws the boxes round the objects
================
*/
void DestructDebugDraw(void)
{
    u32 ct;
    sDestructEntry *pEntry;

    if (gDestructVar.showCol) {
        for (ct = 0; ct < gLevelVar.pLevelRes->pDestruct->numObjects; ct++) {
            pEntry = &gLevelVar.pLevelRes->pDestruct->pEntrys[ct];

            if (gDestructVar.desFlags[ct] == 0) {
                if (pEntry->pIns->objectOrient) {
                    DestructDebugDrawOOBB(pEntry);
                } else {
                    DestructDebugDrawAABB(pEntry);
                }
            }
        }
    }
}

/*
================
DestructDebugDrawAABB

Does nothing in the release
================
*/
void DestructDebugDrawAABB(sDestructEntry *pEntry)
{
}

/*
================
DestructDebugDrawOOBB

Does nothing in the release
================
*/
void DestructDebugDrawOOBB(sDestructEntry *pEntry)
{
}

/*
================
DestructDebugDrawLine

Does nothing in the release
================
*/
void DestructDebugDrawLine(sVec3 *pStart, sVec3 *pEnd, sVec3 *line_thickness, u32 color)
{
}

/*
================
DestructDebugDrawStrip

Does nothing in the release
================
*/
void DestructDebugDrawStrip(sVec3 *vertsList, s32 color, u8 flag)
{
}
