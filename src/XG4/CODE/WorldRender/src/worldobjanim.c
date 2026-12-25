// worldobjanim.c -- animated objects of the world and the effects fixed to them

#include "common.h"
#include "maths/inc/vecmat.h"
#include "utility/inc/utility.h"
#include "main/inc/xg4camera.h"

sWorldAnimVar gWorldAnimVar;
static s32 frameAnimsRendered;

/*
================
WorldObjAnimVeffectStop

Ends the effects of the animated objects
================
*/
void WorldObjAnimVeffectStop(void)
{
    u32 i;
    sWorldAnimVar *pWorldAnim = &gWorldAnimVar;

    if (pWorldAnim->numAnims) {
        for (i = 0; i < pWorldAnim->numAnims; i++) {
            if (pWorldAnim->pVeffects[i]) {
                VeffectRemove(pWorldAnim->pVeffects[i]);
                pWorldAnim->pVeffects[i] = NULL;
            }
        }
    }
}

/*
================
WorldObjAnimVeffectStart

Starts the effects of the animated objects
================
*/
void WorldObjAnimVeffectStart(sWorldRenderWorld *pWorld)
{
    u32 i;
    sWorldAnimVar *pWorldAnim = &gWorldAnimVar;
    sVeffectRes *pVeffectRes;
    u32 whichBone;

    if (pWorldAnim->numAnims) {
        for (i = 0; i < pWorldAnim->numAnims; i++) {
            whichBone = 0;
            pVeffectRes = NULL;

            // the last part with an effect
            if (pWorld->pResAnims[i].pAnimsRes->pAnim->pAnimSkel) {
                u32 ct;

                for (ct = 0; ct < pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->numXMDs; ct++) {
                    if (pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->apXMD[ct].pVeffectRes) {
                        pVeffectRes = pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->apXMD[ct].pVeffectRes;
                        whichBone = ct;
                    }
                }
            } else {
                pVeffectRes = pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->apXMD[0].pVeffectRes;
            }

            pWorldAnim->pAnimCtrls[i]->bone = whichBone;

            // BUG: forgets an effect that is still running
            if (pVeffectRes && !pWorldAnim->pVeffects[i]) {
                sAnimCtrl *pParent = pWorldAnim->pAnimCtrls[i];
                sVec3 norm = { 0.0f, 0.0f, 1.0f };
                sVec3 offset = { 0 };

                Vec3_MulMat(&norm, &norm, &pParent->mat);
                pWorldAnim->pVeffects[i] = VeffectAdd((u32) pVeffectRes, pParent, &offset, &norm, VEFFECT_PARENT_ANIM, &pWorldAnim->pVeffects[i], 0);
                pWorldAnim->pVeffects[i]->renderWorld = 0;
            } else {
                pWorldAnim->pVeffects[i] = NULL;
            }
        }
    }
}

/*
================
WorldAnimLevelInit

Starts the animated objects of a level, with their effects
================
*/
void WorldAnimLevelInit(sWorldRenderWorld *pWorld)
{
    sWorldAnimVar *pWorldAnim = &gWorldAnimVar;
    s32 i;
    u32 whichBone;
    sVeffectRes *pVeffectRes;

    i = -1;
    do {
        i++;
    } while (pWorld->pResAnims[i].pAnimsRes);

    pWorldAnim->numAnims = i;

    if (pWorldAnim->numAnims) {
        for (i = 0; i < pWorldAnim->numAnims; i++) {
            whichBone = 0;
            pVeffectRes = NULL;

            // the last part with an effect
            if (pWorld->pResAnims[i].pAnimsRes->pAnim->pAnimSkel) {
                u32 ct;

                for (ct = 0; ct < pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->numXMDs; ct++) {
                    if (pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->apXMD[ct].pVeffectRes) {
                        pVeffectRes = pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->apXMD[ct].pVeffectRes;
                        whichBone = ct;
                    }
                }
            } else {
                pVeffectRes = pWorld->pResAnims[i].pAnimsRes->pAnim->pXMDs->apXMD[0].pVeffectRes;
            }

            MemBlockAllocLo((memHandle *) &pWorldAnim->pAnimCtrls[i], sizeof(sAnimCtrl));
            AnimConstruct(pWorldAnim->pAnimCtrls[i], pWorld->pResAnims[i].pAnimsRes->pAnim->pAnimList->pAnim[0],
                    pWorld->pResAnims[i].pAnimsRes->pAnim->pAnimSkel);
            AnimSetRate(pWorldAnim->pAnimCtrls[i], pWorld->pResAnims[i].pAnimsRes->pAnim->framerate);
            TriggerAttachThisAnim(pWorldAnim->pAnimCtrls[i], pWorld->pResAnims[i].pAnimsRes->pAnim);

            pWorldAnim->pAnimCtrls[i]->bone = whichBone;

            if (pVeffectRes) {
                sAnimCtrl *pParent = pWorldAnim->pAnimCtrls[i];
                sVec3 norm = { 0.0f, 0.0f, 1.0f };
                sVec3 offset = { 0 };

                Vec3_MulMat(&norm, &norm, &pParent->mat);
                pWorldAnim->pVeffects[i] = VeffectAdd((u32) pVeffectRes, pParent, &offset, &norm, VEFFECT_PARENT_ANIM, &pWorldAnim->pVeffects[i], 0);
                pWorldAnim->pVeffects[i]->renderWorld = 0;
            } else {
                pWorldAnim->pVeffects[i] = NULL;
            }
        }
    }
}

/*
================
WorldAnimLevelTerm

Frees the animated objects of a level
================
*/
void WorldAnimLevelTerm(void)
{
    sWorldAnimVar *pWorldAnim = &gWorldAnimVar;
    s32 i;

    if (pWorldAnim->numAnims) {
        for (i = 0; i < pWorldAnim->numAnims; i++) {
            MemBlockFree((memHandle *) &pWorldAnim->pAnimCtrls[i]);
            pWorldAnim->pAnimCtrls[i] = NULL;
        }
    }
}

/*
================
WorldAnimLevelProcess

Does nothing
================
*/
void WorldAnimLevelProcess(void *pWorld)
{
}

/*
================
WorldAnimLevelRender

Draws the animated objects of a level, and moves their effects with them
================
*/
void WorldAnimLevelRender(sWorldRenderWorld *pWorld)
{
    sWorldAnimVar *pWorldAnim = &gWorldAnimVar;
    s32 i;
    s32 u;
    sLightingData lightData;
    s32 dl;
    sVec3 fakepos = { 0 };
    sMat33 fakemat;

    Mat33_SetIdentity(&fakemat);

    if (pWorldAnim->numAnims) {
        animsRendered = 0;

        if (gWorldRender.bFog == true) {
            XEnable(X_FOG);
        }
        XEnable(X_DEPTH_TEST);
        XDepthMask(true);
        XDisable(X_BLEND);
        XEnable(X_ALPHA_TEST);
        XEnable(X_CLIPPING);
        XCullFace(X_CULL_DONTCARE);
        XAlphaFunc(X_COMP_GEQUAL, 2);

        for (i = 0; i < pWorldAnim->numAnims; i++) {
            if (pWorld->pResAnims[i].pAnimsRes->unlit) {
                XDisable(X_LIGHTING);
            } else {
                DynLightingSelectLights(pWorld->pResAnims[i].pAnimsRes->pPos, &lightData);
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

                for (u = 0; u < lightData.numLights; u++) {
                    XEnable(X_LIGHT_0 + u);
                    XLight(X_LIGHT0 + u, 10000.0f, lightData.lights[u].direction.x, lightData.lights[u].direction.y,
                            lightData.lights[u].direction.z, lightData.lights[u].color.r * 255.0f,
                            lightData.lights[u].color.g * 255.0f, lightData.lights[u].color.b * 255.0f);
                }

                WorldRenderSetAmbientLight();
            }

            if (!gWorldRender.bSkipWorldAnimUpdateAnim) {
                if (pWorldAnim->pAnimCtrls[i]->triggerStatus != triggerNone) {
                    // both states show the first frame
                    if (pWorldAnim->pAnimCtrls[i]->triggerStatus == triggerHolding) {
                        gWorldRender.Worldanimtime = 0;
                    } else {
                        gWorldRender.Worldanimtime = 0;
                    }
                } else {
                    dl = gGameVar.gameTimeMS - pWorldAnim->pAnimCtrls[i]->frameStartTime;
                    if (dl < 0) {
                        gWorldRender.Worldanimtime = 0;
                    } else {
                        gWorldRender.Worldanimtime = dl;
                    }
                }
            }

            // here u is the object's selection set
            u = pWorld->pResAnims[i].pAnimsRes->selection;
            if (!u || (u & gWorldRender.SelectionSet) || !gWorldRender.SelectionSet || gWorldRender.bSkipSelSets) {
                AnimObjRender(pWorld->pResAnims[i].pAnimsRes->pAnim, pWorldAnim->pAnimCtrls[i], &fakepos, &fakemat,
                        gWorldRender.Worldanimtime, NULL, pWorld->pResAnims[i].pAnimsRes->pAABB);
            }

            if (pWorldAnim->pVeffects[i]) {
                sVec3 offset;

                Mat33_Copy(&pWorldAnim->pVeffects[i]->mat, &pWorldAnim->pAnimCtrls[i]->mat);
                Vec3_Copy(&pWorldAnim->pVeffects[i]->pos, &pWorldAnim->pAnimCtrls[i]->pos);
                Vec3_MulMat(&offset, &pWorldAnim->pVeffects[i]->posOffset, &pWorldAnim->pVeffects[i]->mat);
                Vec3_Add(&pWorldAnim->pVeffects[i]->pos, &pWorldAnim->pVeffects[i]->pos, &offset);
            }
        }

        frameAnimsRendered = animsRendered;
    }
}
