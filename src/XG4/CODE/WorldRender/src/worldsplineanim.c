// worldsplineanim.c -- objects that move along a spline

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "utility/inc/utility.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "main/inc/xg4camera.h"
#include "main/inc/xai.h"

u32 gDoit = 0;
sXG4SplineAnimClass gXG4SplineAnimVar;

/*
================
WorldSplineAnimInit

Sets up the objects that move along a spline
================
*/
void WorldSplineAnimInit(u64 time, sSplineAnimResource *pRes)
{
    s32 i = 0;
    s32 count;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;

    pXG4SplineAnims->pRes = pRes;

    if (pRes) {
        if (pRes->NumSplineAnims) {
            MemBlockAllocLo((memHandle *) &pXG4SplineAnims->pSplineAnimsInGame, pRes->NumSplineAnims * sizeof(sXG4SplineAnim));
            memset(pXG4SplineAnims->pSplineAnimsInGame, 0, pXG4SplineAnims->pRes->NumSplineAnims * sizeof(sXG4SplineAnim));

            for (i = 0; i < (s32) (pXG4SplineAnims->pRes->NumSplineAnims - 1); i++) {
                WorldSplineAnimSetup(&pXG4SplineAnims->pSplineAnimsInGame[i]);

                count = 0;
                while (pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppAnims[count]) {
                    MemBlockAllocLo((memHandle *) &pXG4SplineAnims->pSplineAnimsInGame[i].pAnimCtrl[count], sizeof(sAnimCtrl));
                    AnimConstruct(pXG4SplineAnims->pSplineAnimsInGame[i].pAnimCtrl[count],
                            pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppAnims[count]->pAnimList->pAnim[0],
                            pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppAnims[count]->pAnimSkel);
                    AnimSetRate(pXG4SplineAnims->pSplineAnimsInGame[i].pAnimCtrl[count],
                            pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppAnims[count]->framerate);
                    count++;

                    if (count > 10) {
                        break;
                    }
                }
            }

            WorldSplineAnimReset(pRes, time);
        }
    }
}

/*
================
WorldSplineAnimVeffectInit

Starts their effects
================
*/
void WorldSplineAnimVeffectInit(void)
{
    u32 ct;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;
    sVeffectRes *pVeffectRes;

    for (ct = 0; ct < pXG4SplineAnims->pRes->NumSplineAnims - 1; ct++) {
        pVeffectRes = (sVeffectRes *) *pXG4SplineAnims->pRes->pSplineAnims[ct].pModel->ppVFX;
        if (pVeffectRes) {
            sVec3 normTemp = { 0.0f, 0.0f, 1.0f };
            sVec3 offsetTemp = { 0 };

            pXG4SplineAnims->pSplineAnimsInGame[ct].pVeffect = VeffectAdd((u32) pVeffectRes, &pXG4SplineAnims->pSplineAnimsInGame[ct],
                    &offsetTemp, &normTemp, VEFFECT_PARENT_SPLINEANIM, &pXG4SplineAnims->pSplineAnimsInGame[ct].pVeffect, 0);
        } else {
            pXG4SplineAnims->pSplineAnimsInGame[ct].pVeffect = NULL;
        }
    }
}

/*
================
WorldSplineAnimVeffectTerm

Ends their effects
================
*/
void WorldSplineAnimVeffectTerm(void)
{
    u32 ct;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;

    for (ct = 0; ct < pXG4SplineAnims->pRes->NumSplineAnims - 1; ct++) {
        if (pXG4SplineAnims->pSplineAnimsInGame[ct].pVeffect) {
            VeffectRemove(pXG4SplineAnims->pSplineAnimsInGame[ct].pVeffect);
            pXG4SplineAnims->pSplineAnimsInGame[ct].pVeffect = NULL;
        }
    }
}

/*
================
WorldSplineAnimReset

Starts all of them over. Without a duration they go 30 metres in a second
================
*/
void WorldSplineAnimReset(sSplineAnimResource *pRes, u64 time)
{
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;
    u32 i;
    f32 speed;
    f32 splineLen;
    s32 duration;
    f32 percent;
    sObjectRes *pObjectRes;

    if (pRes) {
        speed = 30.0f;

        for (i = 0; i < pXG4SplineAnims->pRes->NumSplineAnims - 1; i++) {
            splineLen = SplineGetLength(pXG4SplineAnims->pRes->pSplineAnims[i].pSpline);

            if (pXG4SplineAnims->pRes->pSplineAnims[i].duration == 0) {
                duration = splineLen * 1000000.0f / speed;
            } else {
                duration = (s32) pXG4SplineAnims->pRes->pSplineAnims[i].duration * 1000000.0f;
                if (duration == 0) {
                    duration = splineLen * 1000000.0f / speed;
                }
            }

            pXG4SplineAnims->pSplineAnimsInGame[i].pCrashSpline = pXG4SplineAnims->pRes->pSplineAnims[i].pCrashSpline;
            pXG4SplineAnims->pSplineAnimsInGame[i].travel = pXG4SplineAnims->pRes->pSplineAnims[i].travel;
            pXG4SplineAnims->pSplineAnimsInGame[i].drawOff = 0;

            percent = 100.0f / pXG4SplineAnims->pRes->pSplineAnims[i].pSpline->numKnots * pXG4SplineAnims->pRes->pSplineAnims[i].startknot;
            WorldSplineAnimPlay(&pXG4SplineAnims->pSplineAnimsInGame[i], pXG4SplineAnims->pRes->pSplineAnims[i].pSpline,
                    percent / 100.0f, duration, time);

            pObjectRes = *pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppObject;
            if (pObjectRes) {
                sVec3 objPos;

                Vec3_Set(&objPos, 0.0f, 0.0f, 0.0f);
                pXG4SplineAnims->pSplineAnimsInGame[i].pObject = ObjectAdd(pObjectRes, &objPos,
                        &pXG4SplineAnims->pSplineAnimsInGame[i], (u32) time / 1000);
            } else {
                pXG4SplineAnims->pSplineAnimsInGame[i].pObject = NULL;
            }
            pXG4SplineAnims->pSplineAnimsInGame[i].status = 0;
        }

        WorldSplineAnimVeffectTerm();
        WorldSplineAnimVeffectInit();
    }
}

/*
================
WorldSplineAnimUpdateProcess

Moves all of them during a race
================
*/
void WorldSplineAnimUpdateProcess(sGameClass *pGameVar)
{
    u32 i;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;

    switch (pGameVar->gameState) {
    case GAME_STATE_NULL:
    case GAME_STATE_DEBUG_FRONTEND:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_PRERACE_LOADINTRO:
    case GAME_STATE_RACEINTRO_LOADLEVEL:
    case GAME_STATE_RACEINIT:
    case GAME_STATE_RACERESTART:
    case GAME_STATE_LEVEL_TERM:
    case GAME_STATE_ATTRACTMODE_INIT:
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
    default:
        return;
    case GAME_STATE_RACEFLYBY:
    case GAME_STATE_COUNTDOWN:
    case GAME_STATE_RACE:
    case GAME_STATE_ATTRACTMODE:
        break;
    }

    if (pXG4SplineAnims->pRes) {
        if (pXG4SplineAnims->pRes->NumSplineAnims) {
            for (i = 0; i < pXG4SplineAnims->pRes->NumSplineAnims - 1; i++) {
                WorldSplineAnimUpdate(&pXG4SplineAnims->pSplineAnimsInGame[i], pGameVar->gameTimeUS);
            }
        }
    }
}

/*
================
WorldSplineAnimRenderProcess

Hands all of them to the renderer, and moves their effects and sounds with them
================
*/
void WorldSplineAnimRenderProcess(void)
{
    u32 i;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;
    sXG4SplineAnim *pSplineAnim;

    if (pXG4SplineAnims->pRes) {
        if (pXG4SplineAnims->pRes->NumSplineAnims) {
            if (!gWorldRender.bSkipSplineAnimUpdateAnim) {
                gWorldRender.animtime = gGameVar.gameTimeMS;
            }

            for (i = 0; i < pXG4SplineAnims->pRes->NumSplineAnims - 1; i++) {
                pSplineAnim = &pXG4SplineAnims->pSplineAnimsInGame[i];

                if (pXG4SplineAnims->pRes->pSplineAnims[i].pModel && !pSplineAnim->status) {
                    // the render functions get the number from 1 on, since the object may not be NULL
                    if (*pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppXMDAlpha) {
                        WorldRenderInsertSortObject((void *) (i + 1), XMDSplineAnimRender_Alpha, &pSplineAnim->pos);
                    }
                    if (*pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppXMDSolid) {
                        WorldRenderInsertNonSortObject((void *) (i + 1), XMDSplineAnimRender_Solid);
                    }
                    if (*pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppAnims) {
                        WorldRenderInsertSortObject((void *) (i + 1), XMDSplineAnimRender_Animation, &pXG4SplineAnims->pSplineAnimsInGame[i].pos);
                    }

                    if (pSplineAnim->pVeffect) {
                        sVec3 offset;

                        Mat33_Copy(&pSplineAnim->pVeffect->mat, &pSplineAnim->mat);
                        Vec3_Copy(&pSplineAnim->pVeffect->pos, &pSplineAnim->pos);
                        Vec3_MulMat(&offset, &pSplineAnim->pVeffect->posOffset, &pSplineAnim->mat);
                        Vec3_Add(&pSplineAnim->pVeffect->pos, &pSplineAnim->pVeffect->pos, &offset);
                    }

                    if (pSplineAnim->sfxHandle == -1) {
                        if (pXG4SplineAnims->pRes->pSplineAnims[i].type == 1) {
                            pSplineAnim->sfxHandle = SndCreateSource(29, 0);
                            SndPlay(pSplineAnim->sfxHandle, 0);
                        }
                    }

                    if (pSplineAnim->sfxHandle != -1) {
                        sVec3 vel;

                        Vec3_Sub(&vel, &pSplineAnim->pos, &pSplineAnim->posOld);
                        SndSet3Dprops(pSplineAnim->sfxHandle, &pSplineAnim->pos, &vel);
                    }
                }
            }
        }
    }
}

/*
================
XMDSplineAnimRender_Solid

Draws the solid parts of one. index2 is its number plus 1
================
*/
void XMDSplineAnimRender_Solid(s32 index2)
{
    s32 c;
    s32 i;
    s32 visresult;
    sVec3 min;
    sVec3 max;
    sVec3 forwards;
    sVec3 right;
    sVec3 upwards;
    sLightingData lightData;
    s32 index = index2 - 1;
    sXG4SplineAnim *pSplineAnim = &gXG4SplineAnimVar.pSplineAnimsInGame[index];
    sXG4SplineAnimRes *pSplineAnimRess = &gXG4SplineAnimVar.pRes->pSplineAnims[index];

    if (!pSplineAnimRess->pModel) {
        return;
    }

    if (!gWorldRender.bSkipSelSets) {
        if (pSplineAnimRess->pModel->selectionSet && !(pSplineAnimRess->pModel->selectionSet & gWorldRender.SelectionSet)
                && gWorldRender.SelectionSet) {
            return;
        }
    }

    max.x = pSplineAnim->pos.x + pSplineAnimRess->pModel->AABBMax.x;
    max.y = pSplineAnim->pos.y + pSplineAnimRess->pModel->AABBMax.y;
    max.z = pSplineAnim->pos.z + pSplineAnimRess->pModel->AABBMax.z;
    min.x = pSplineAnim->pos.x + pSplineAnimRess->pModel->AABBMin.x;
    min.y = pSplineAnim->pos.y + pSplineAnimRess->pModel->AABBMin.y;
    min.z = pSplineAnim->pos.z + pSplineAnimRess->pModel->AABBMin.z;

    visresult = WorldCullVisibilityAABB(&min, &max);
    if (visresult == INTERSECTION) {
        XEnable(X_CLIPPING);
    } else if (visresult == ALL_IN) {
        XDisable(X_CLIPPING);
    } else {
        return;
    }

    XEnable(X_DEPTH_TEST);
    XDepthMask(true);
    if (gWorldRender.bFog == true) {
        XEnable(X_FOG);
    }

    if (pSplineAnim->flags != 8) {
        Vec3_Copy(&forwards, &pSplineAnim->vel);
        Vec3_Normalise(&forwards);
        Vec3_Set(&upwards, 0.0f, 1.0f, 0.0f);
        Vec3_Cross(&right, &forwards, &upwards);
        Vec3_Normalise(&right);
        Vec3_Cross(&upwards, &right, &forwards);
        Vec3_Normalise(&upwards);

        *(sVec3 *) &pSplineAnim->mat.Xx = right;
        *(sVec3 *) &pSplineAnim->mat.Yx = upwards;
        *(sVec3 *) &pSplineAnim->mat.Zx = forwards;
    }

    DynLightingSelectLights(&pSplineAnim->pos, &lightData);
    XEnable(X_LIGHTING);
    XDisable(X_LIGHT_0);
    XDisable(X_LIGHT_1);
    XDisable(X_LIGHT_2);
    XDisable(X_LIGHT_3);
    XLightingMode(X_LIGHT_DIRECTIONAL);
    XLight(X_LIGHT0, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT1, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT2, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT3, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);

    for (i = 0; i < lightData.numLights; i++) {
        XEnable(X_LIGHT_0 + i);
        XLight(X_LIGHT0 + i, 10000.0f, lightData.lights[i].direction.x, lightData.lights[i].direction.y,
                lightData.lights[i].direction.z, lightData.lights[i].color.r * 255.0f,
                lightData.lights[i].color.g * 255.0f, lightData.lights[i].color.b * 255.0f);
    }

    WorldRenderSetAmbientLight();

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();
    XTranslate(pSplineAnim->pos.x, pSplineAnim->pos.y, pSplineAnim->pos.z);
    XMultMatrix33(&pSplineAnim->mat);

    c = 0;
    while (pSplineAnimRess->pModel->ppXMDSolid[c]) {
        if (!pSplineAnim->drawOff) {
            XRenderObject(pSplineAnimRess->pModel->ppXMDSolid[c]);
        }
        c++;
    }

    XPopMatrix();
    XDisable(X_LIGHTING);
}

/*
================
XMDSplineAnimRender_Alpha

Draws the parts of one that have alpha. index2 is its number plus 1
================
*/
void XMDSplineAnimRender_Alpha(s32 index2)
{
    s32 c;
    s32 i;
    s32 visresult;
    sVec3 min;
    sVec3 max;
    sVec3 forwards;
    sVec3 right;
    sVec3 upwards;
    sLightingData lightData;
    s32 index = index2 - 1;
    sXG4SplineAnim *pSplineAnim = &gXG4SplineAnimVar.pSplineAnimsInGame[index];
    sXG4SplineAnimRes *pSplineAnimRess = &gXG4SplineAnimVar.pRes->pSplineAnims[index];

    if (!pSplineAnimRess->pModel) {
        return;
    }

    max.x = pSplineAnim->pos.x + pSplineAnimRess->pModel->AABBMax.x;
    max.y = pSplineAnim->pos.y + pSplineAnimRess->pModel->AABBMax.y;
    max.z = pSplineAnim->pos.z + pSplineAnimRess->pModel->AABBMax.z;
    min.x = pSplineAnim->pos.x + pSplineAnimRess->pModel->AABBMin.x;
    min.y = pSplineAnim->pos.y + pSplineAnimRess->pModel->AABBMin.y;
    min.z = pSplineAnim->pos.z + pSplineAnimRess->pModel->AABBMin.z;

    visresult = WorldCullVisibilityAABB(&min, &max);
    if (visresult == INTERSECTION) {
        XEnable(X_CLIPPING);
    } else if (visresult == ALL_IN) {
        XDisable(X_CLIPPING);
    } else {
        return;
    }

    XEnable(X_DEPTH_TEST);
    XDepthMask(true);
    if (gWorldRender.bFog == true) {
        XEnable(X_FOG);
    }

    if (pSplineAnim->flags != 8) {
        Vec3_Copy(&forwards, &pSplineAnim->vel);
        Vec3_Normalise(&forwards);
        Vec3_Set(&upwards, 0.0f, 1.0f, 0.0f);
        Vec3_Cross(&right, &forwards, &upwards);
        Vec3_Normalise(&right);
        Vec3_Cross(&upwards, &right, &forwards);
        Vec3_Normalise(&upwards);

        *(sVec3 *) &pSplineAnim->mat.Xx = right;
        *(sVec3 *) &pSplineAnim->mat.Yx = upwards;
        *(sVec3 *) &pSplineAnim->mat.Zx = forwards;
    }

    DynLightingSelectLights(&pSplineAnim->pos, &lightData);
    XEnable(X_LIGHTING);
    XDisable(X_LIGHT_0);
    XDisable(X_LIGHT_1);
    XDisable(X_LIGHT_2);
    XDisable(X_LIGHT_3);
    XLightingMode(X_LIGHT_DIRECTIONAL);
    XLight(X_LIGHT0, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT1, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT2, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT3, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);

    for (i = 0; i < lightData.numLights; i++) {
        XEnable(X_LIGHT_0 + i);
        XLight(X_LIGHT0 + i, 10000.0f, lightData.lights[i].direction.x, lightData.lights[i].direction.y,
                lightData.lights[i].direction.z, lightData.lights[i].color.r * 255.0f,
                lightData.lights[i].color.g * 255.0f, lightData.lights[i].color.b * 255.0f);
    }

    WorldRenderSetAmbientLight();

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();
    XTranslate(pSplineAnim->pos.x, pSplineAnim->pos.y, pSplineAnim->pos.z);
    XMultMatrix33(&pSplineAnim->mat);

    c = 0;
    while (pSplineAnimRess->pModel->ppXMDAlpha[c]) {
        if (!pSplineAnim->drawOff) {
            XRenderObject(pSplineAnimRess->pModel->ppXMDAlpha[c]);
        }
        c++;
    }

    XPopMatrix();
    XDisable(X_LIGHTING);
}

/*
================
XMDSplineAnimRender_Animation

Draws the animated parts of one. index2 is its number plus 1
================
*/
void XMDSplineAnimRender_Animation(s32 index2)
{
    s32 i;
    s32 visresult;
    sVec3 min;
    sVec3 max;
    sVec3 forwards;
    sVec3 right;
    sVec3 upwards;
    sLightingData lightData;
    s32 index = index2 - 1;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;
    sXG4SplineAnim *pSplineAnim = &pXG4SplineAnims->pSplineAnimsInGame[index];
    sXG4SplineAnimRes *pSplineAnimRess = &pXG4SplineAnims->pRes->pSplineAnims[index];

    if (!pSplineAnimRess->pModel) {
        return;
    }

    max.x = pSplineAnim->pos.x + pSplineAnimRess->pModel->AABBMax.x;
    max.y = pSplineAnim->pos.y + pSplineAnimRess->pModel->AABBMax.y;
    max.z = pSplineAnim->pos.z + pSplineAnimRess->pModel->AABBMax.z;
    min.x = pSplineAnim->pos.x + pSplineAnimRess->pModel->AABBMin.x;
    min.y = pSplineAnim->pos.y + pSplineAnimRess->pModel->AABBMin.y;
    min.z = pSplineAnim->pos.z + pSplineAnimRess->pModel->AABBMin.z;

    visresult = WorldCullVisibilityAABB(&min, &max);
    if (visresult == INTERSECTION) {
        XEnable(X_CLIPPING);
    } else if (visresult == ALL_IN) {
        XDisable(X_CLIPPING);
    } else {
        return;
    }

    XEnable(X_DEPTH_TEST);
    XDepthMask(true);
    if (gWorldRender.bFog == true) {
        XEnable(X_FOG);
    }

    if (pSplineAnim->flags != 8) {
        Vec3_Copy(&forwards, &pSplineAnim->vel);
        Vec3_Normalise(&forwards);
        Vec3_Set(&upwards, 0.0f, 1.0f, 0.0f);
        Vec3_Cross(&right, &forwards, &upwards);
        Vec3_Normalise(&right);
        Vec3_Cross(&upwards, &right, &forwards);
        Vec3_Normalise(&upwards);

        *(sVec3 *) &pSplineAnim->mat.Xx = right;
        *(sVec3 *) &pSplineAnim->mat.Yx = upwards;
        *(sVec3 *) &pSplineAnim->mat.Zx = forwards;
    }

    DynLightingSelectLights(&pSplineAnim->pos, &lightData);
    XEnable(X_LIGHTING);
    XDisable(X_LIGHT_0);
    XDisable(X_LIGHT_1);
    XDisable(X_LIGHT_2);
    XDisable(X_LIGHT_3);
    XLightingMode(X_LIGHT_DIRECTIONAL);
    XLight(X_LIGHT0, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT1, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT2, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT3, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);

    for (i = 0; i < lightData.numLights; i++) {
        XEnable(X_LIGHT_0 + i);
        XLight(X_LIGHT0 + i, 10000.0f, lightData.lights[i].direction.x, lightData.lights[i].direction.y,
                lightData.lights[i].direction.z, lightData.lights[i].color.r * 255.0f,
                lightData.lights[i].color.g * 255.0f, lightData.lights[i].color.b * 255.0f);
    }

    WorldRenderSetAmbientLight();

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();
    XTranslate(pSplineAnim->pos.x, pSplineAnim->pos.y, pSplineAnim->pos.z);
    XMultMatrix33(&pSplineAnim->mat);

    i = 0;
    while (pSplineAnimRess->pModel->ppAnims[i]) {
        if (pSplineAnimRess->pModel->unlit) {
            XDisable(X_LIGHTING);
        } else {
            XEnable(X_LIGHTING);
        }

        if (!pSplineAnim->drawOff) {
            AnimObjRender(pSplineAnimRess->pModel->ppAnims[i], pXG4SplineAnims->pSplineAnimsInGame[index].pAnimCtrl[i],
                    &pSplineAnim->pos, &pSplineAnim->mat, gWorldRender.animtime, NULL, NULL);
        }
        i++;
    }

    XPopMatrix();
    XDisable(X_LIGHTING);
}

/*
================
WorldSplineAnimTerm

Frees all of them
================
*/
void WorldSplineAnimTerm(void)
{
    u32 i;
    sXG4SplineAnimClass *pXG4SplineAnims = &gXG4SplineAnimVar;

    if (pXG4SplineAnims->pRes) {
        if (pXG4SplineAnims->pRes->NumSplineAnims) {
            for (i = 0; i < pXG4SplineAnims->pRes->NumSplineAnims - 1; i++) {
                s32 count = 0;

                if (pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle != -1) {
                    SndStop(pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle);
                    SndDestroySource(pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle, SND_DESTROY_NOW);
                    pXG4SplineAnims->pSplineAnimsInGame[i].sfxHandle = -1;
                }

                while (pXG4SplineAnims->pRes->pSplineAnims[i].pModel->ppAnims[count]) {
                    MemBlockFree((memHandle *) &pXG4SplineAnims->pSplineAnimsInGame[i].pAnimCtrl[count]);
                    pXG4SplineAnims->pSplineAnimsInGame[i].pAnimCtrl[count] = NULL;
                    count++;
                }
            }

            WorldSplineAnimVeffectTerm();

            MemBlockFree((memHandle *) &pXG4SplineAnims->pSplineAnimsInGame);
            pXG4SplineAnims->pSplineAnimsInGame = NULL;
        }
    }
}

/*
================
WorldSplineAnimUpdate

Moves one. flags is 1 while it moves along its spline, 2 while it is paused, 4 when it has been hit and 8 while it goes down. travel 3
and 4 go one way only, and with 3 it disappears at the end
================
*/
bool WorldSplineAnimUpdate(sXG4SplineAnim *pSplineAnim, u64 gameTime)
{
    sSpline *pSpline;
    u64 elapsedTime;
    float t;
    f32 speed;

    pSpline = pSplineAnim->pSpline;

    if (pSpline) {
        if (pSplineAnim->flags == 4) {
            // it was hit: on to the nearest knot of the crash spline
            u32 knot;

            knot = SplineGetKnotNoFromPos(pSpline, &pSplineAnim->pos);
            if (pSplineAnim->pCrashSpline) {
                sVec3 delta;

                Vec3_Copy(&pSplineAnim->aimPos, SplineGetPosFromKnotNo(pSplineAnim->pCrashSpline, knot));
                pSplineAnim->flags = 8;

                Vec3_Sub(&delta, &pSplineAnim->pObject->pos, &pSplineAnim->pObject->posOld);
                speed = Vec3_Len(&delta) * 0.5f;
                Vec3_Sub(&delta, &pSplineAnim->aimPos, &pSplineAnim->pos);
                Vec3_Normalise(&delta);
                Vec3_ScaleCopy(&pSplineAnim->vel, &delta, speed);
            }
        }

        if (pSplineAnim->flags == 8) {
            sVec3 delta;
            sObject *pObject = pSplineAnim->pObject;

            Vec3_Add(&pSplineAnim->pos, &pSplineAnim->pos, &pSplineAnim->vel);
            Vec3_Sub(&delta, &pSplineAnim->pos, &pSplineAnim->aimPos);
            if (Vec3_Len(&delta) < 2.0f) {
                sVec3 norm = { 0.0f, 1.0f, 0.0f };

                pSplineAnim->status = 1;
                pSplineAnim->flags = 0;

                if (pObject->pVeffect[0]) {
                    VeffectRemove(pObject->pVeffect[0]);
                    pObject->pVeffect[0] = NULL;
                }
                if (pSplineAnim->sfxHandle != -1) {
                    SndStop(pSplineAnim->sfxHandle);
                    SndDestroySource(pSplineAnim->sfxHandle, SND_DESTROY_NOW);
                    pSplineAnim->sfxHandle = -1;
                }

                SoundPlayExplosion(&pSplineAnim->pos);
                VeffectAdd((u32) pObject->pRes->ppVeffectRes[0], NULL, &pObject->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);
                ObjectRemove(pObject);
                pSplineAnim->pObject = NULL;
            }
        }

        if (pSplineAnim->flags & 1) {
            elapsedTime = gameTime - pSplineAnim->startTime;
            t = pSplineAnim->percent + (float) (s32) elapsedTime / (s32) pSplineAnim->duration;

            if (pSplineAnim->travel == 3 || pSplineAnim->travel == 4) {
                // one way: stay at the end
                if (t > 1.0f) {
                    t = 1.0f;
                    if (pSplineAnim->travel == 3) {
                        pSplineAnim->drawOff = 1;
                    }
                }
            } else {
                t -= floorf(t);
            }

            pSplineAnim->posOld = pSplineAnim->pos;
            SplineGetPosVel(pSpline, &pSplineAnim->pos, &pSplineAnim->vel, t);
            return true;
        } else if (pSplineAnim->status == 1) {
            if (pSplineAnim->pVeffect) {
                VeffectRemove(pSplineAnim->pVeffect);
                pSplineAnim->pVeffect = NULL;
            }
        }
    }
    return false;
}

/*
================
WorldSplineAnimSetup

Clears one
================
*/
void WorldSplineAnimSetup(sXG4SplineAnim *pSplineAnim)
{
    memset(pSplineAnim, 0, sizeof(*pSplineAnim));
    Mat33_SetIdentity(&pSplineAnim->mat);
    pSplineAnim->sfxHandle = -1;
    pSplineAnim->pVeffect = NULL;
}

/*
================
WorldSplineAnimPause

Stops one where it is
================
*/
void WorldSplineAnimPause(sXG4SplineAnim *pSplineAnim, u64 time)
{
    WorldSplineAnimUpdate(pSplineAnim, time);

    pSplineAnim->flags |= SPLINE_ANIM_FLAGS_PAUSED;
    pSplineAnim->flags &= ~1;
    pSplineAnim->pauseTime = time;
}

/*
================
WorldSplineAnimResume

Lets it go on
================
*/
void WorldSplineAnimResume(sXG4SplineAnim *pSplineAnim, u64 time)
{
    pSplineAnim->startTime += time - pSplineAnim->pauseTime;

    pSplineAnim->flags |= 1;
    pSplineAnim->flags &= ~SPLINE_ANIM_FLAGS_PAUSED;
}

/*
================
WorldSplineAnimPlay

Starts one on a spline. percent says where, from 0 to 1
================
*/
void WorldSplineAnimPlay(sXG4SplineAnim *pSplineAnim, sSpline *pSpline, f32 percent, u64 duration, u64 time)
{
    pSplineAnim->flags = 1;
    pSplineAnim->pSpline = pSpline;
    pSplineAnim->percent = percent;

    pSplineAnim->startTime = time;
    pSplineAnim->pauseTime = 0;
    pSplineAnim->duration = duration;
}

/*
================
WorldSplineAnimStop

Ends the movement of one
================
*/
void WorldSplineAnimStop(sXG4SplineAnim *pSplineAnim, u64 time)
{
    WorldSplineAnimUpdate(pSplineAnim, time);

    pSplineAnim->flags = 0;
    pSplineAnim->pSpline = NULL;
    pSplineAnim->percent = 0.0f;

    pSplineAnim->startTime = 0;
    pSplineAnim->pauseTime = 0;
}
