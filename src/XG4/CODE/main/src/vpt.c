// vpt.c -- the lights and signs along the track that always face the camera

#include "common.h"
#include "maths/inc/vecmat.h"
#include "xg4camera.h"

sVptClass gVptVar;

/*
================
VptInstancesTerm

Frees the lights of a level
================
*/
void VptInstancesTerm(sVptInstanceHeader *pRes)
{
    sVptClass *pVptVar = &gVptVar;
    s32 ct;
    s32 selSetCt;

    for (selSetCt = 0; selSetCt < 32; selSetCt++) {
        if (pVptVar->sets[selSetCt].selSetEntries) {
            for (ct = 0; ct < pVptVar->sets[selSetCt].numLists; ct++) {
                MemBlockFree((memHandle *) &pVptVar->sets[selSetCt].vptList[ct]);
                pVptVar->sets[selSetCt].vptList[ct].pUVs = NULL;
                pVptVar->sets[selSetCt].vptList[ct].pRGBAs = NULL;
                pVptVar->sets[selSetCt].vptList[ct].pXYZs = NULL;
                pVptVar->sets[selSetCt].vptList[ct].ppInstances = NULL;
                pVptVar->sets[selSetCt].vptList[ct].pTime = NULL;
                pVptVar->sets[selSetCt].vptList[ct].pState = NULL;
                pVptVar->sets[selSetCt].vptList[ct].pColour = NULL;
                pVptVar->sets[selSetCt].numTextures[ct] = 0;
            }
            pVptVar->sets[selSetCt].numLists = 0;
        }
    }
}

/*
================
VptRenderAll

Draws the lights that a camera sees
================
*/
void VptRenderAll(u32 camera)
{
    sVptClass *pVptVar = &gVptVar;
    sVptInstance *pVptInstance;
    sVptInstance **ppVptInstance;
    sVec3 *pXYZs;
    s32 *pRGBAs;
    s32 *pState;
    s32 *pColour;
    s32 colour;
    sVec3 vector;
    sVec2 originOffset = { 2.0f, 2.0f };
    s32 ct;
    s32 ct2;
    sMat43 viewMat;
    f32 size;
    u32 selSetCt;

    if (pVptVar->numSets == 0) {
        return;
    }

    XMatrixMode(X_VIEW);
    XGetMatrix43(&viewMat);
    XPushMatrix();
    XLoadIdentity();

    XDisable(X_LIGHTING);
    XDepthMask(false);

    if ((gGameVar.raceInfo.levelNo == 15 || gGameVar.raceInfo.levelNo == 16) && gXG4CameraVar.XG4Camera[camera].selset < 5) {
        XDepthOffset(pVptVar->depthOffset * 10.0f);
    } else {
        XDepthOffset(gVptVar.depthOffset);
    }

    XDisable(X_CULL_FACE);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XEnable(X_BLEND);
    XEnable(X_CLIPPING);

    for (selSetCt = 0; selSetCt < 32; selSetCt++) {
        if ((pVptVar->sets[selSetCt].selSet & gXG4CameraVar.XG4Camera[camera].selset) || gWorldRender.bSkipSelSets) {
            for (ct = 0; ct < pVptVar->sets[selSetCt].numLists; ct++) {
                ppVptInstance = pVptVar->sets[selSetCt].vptList[ct].ppInstances;
                pVptInstance = *ppVptInstance;
                pState = pVptVar->sets[selSetCt].vptList[ct].pState;
                pColour = (s32 *) pVptVar->sets[selSetCt].vptList[ct].pColour;

                XSetTexture(0, pVptInstance->pXTX);

                pXYZs = pVptVar->sets[selSetCt].vptList[ct].pXYZs;
                pRGBAs = (s32 *) pVptVar->sets[selSetCt].vptList[ct].pRGBAs;

                for (ct2 = 0; ct2 < pVptVar->sets[selSetCt].numTextures[ct]; ct2++) {
                    originOffset.x = 2.0f;
                    originOffset.y = 2.0f;
                    size = pVptInstance->size * 0.1f;
                    Vec2_Scale(&originOffset, size);

                    // off, or already drawn for this camera with another selection set
                    if (*pState == 0 || pVptInstance->runtimeRender[camera]) {
                        ppVptInstance++;
                        pVptInstance = *ppVptInstance;
                        pState++;
                        pColour++;

                        pXYZs += 4;

                        *pRGBAs++ = 0;
                        *pRGBAs++ = 0;
                        *pRGBAs++ = 0;
                        *pRGBAs++ = 0;
                    } else {
                        pVptInstance->runtimeRender[camera] = 1;

                        Vec3_MulMat43(&vector, &pVptInstance->pos, &viewMat);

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

                        colour = *pColour;
                        *pRGBAs++ = colour;
                        *pRGBAs++ = colour;
                        *pRGBAs++ = colour;
                        *pRGBAs++ = colour;

                        ppVptInstance++;
                        pVptInstance = *ppVptInstance;
                        pState++;
                        pColour++;
                    }
                }

                XVertexPointer((f32 *) pVptVar->sets[selSetCt].vptList[ct].pXYZs, sizeof(sVec3));
                XColorPointer((u8 *) pVptVar->sets[selSetCt].vptList[ct].pRGBAs, sizeof(u32));
                XTexCoordPointer(0, (f32 *) pVptVar->sets[selSetCt].vptList[ct].pUVs, sizeof(sVec2));
                XEdgeFlagPointer(pVptVar->sets[selSetCt].vptList[ct].pEdges, sizeof(s8));

                XTexClamp(X_CLAMP_CLAMP);
                XDrawArrays(X_TRIANGLE_STRIP, 0, pVptVar->sets[selSetCt].numTextures[ct] * 4);

                XVertexPointer(NULL, 0);
                XColorPointer(NULL, 0);
                XTexCoordPointer(0, NULL, 0);
                XEdgeFlagPointer(NULL, 0);
            }
        }
    }

    XDepthOffset(0.0f);

    XEnable(X_CULL_FACE);
    XDepthMask(true);

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
VptControlAll

Turns the lights on and off, by their type: 0 is always on, 1 blinks, 2 shines when its turn in a sequence comes, 3 swells up and down
================
*/
void VptControlAll(u32 time)
{
    sVptClass *pVptVar = &gVptVar;
    sVptInstance *pVptInstance;
    sVptInstance **ppVptInstance;
    f32 *pTime;
    s32 *pState;
    s32 *pColour;
    s32 selSetCt;
    s32 ct;
    s32 ct2;

    if (time > pVptVar->sequenceTime) {
        pVptVar->sequenceTime = time + 200.0f;

        for (ct = 0; ct < pVptVar->numSequences; ct++) {
            pVptVar->sequenceCurrent[ct]++;

            if (pVptVar->sequenceCurrent[ct] >= pVptVar->sequenceNumber[ct]) {
                pVptVar->sequenceCurrent[ct] = 0;
            }
        }
    }

    for (selSetCt = 0; selSetCt < 32; selSetCt++) {
        if ((pVptVar->sets[selSetCt].selSet & gXG4CameraVar.XG4Camera[gWorldRender.cameraNum].selset)
                || (pVptVar->sets[selSetCt].selSet == 0 && selSetCt == 0) || gWorldRender.bSkipSelSets) {
            for (ct = 0; ct < pVptVar->sets[selSetCt].numLists; ct++) {
                ppVptInstance = pVptVar->sets[selSetCt].vptList[ct].ppInstances;
                pVptInstance = *ppVptInstance;
                pTime = pVptVar->sets[selSetCt].vptList[ct].pTime;
                pState = pVptVar->sets[selSetCt].vptList[ct].pState;
                pColour = (s32 *) pVptVar->sets[selSetCt].vptList[ct].pColour;

                for (ct2 = 0; ct2 < pVptVar->sets[selSetCt].numTextures[ct]; ct2++) {
                    // not drawn yet for any of the four cameras
                    *(u32 *) pVptInstance->runtimeRender = 0;

                    if (pVptInstance->type == 1) {
                        if (time > *pTime) {
                            if (*pState == 1) {
                                *pState = 0;
                            } else {
                                *pState = 1;
                            }
                            *pTime = time + 500.0f;
                        }
                    }

                    if (pVptInstance->type == 3) {
                        if (*pState == 2) {
                            if (time > *pTime) {
                                *pState = 3;
                                *pTime += 250.0f;
                            } else {
                                f32 timeDiff;
                                f32 colDiff;
                                u8 r;
                                u8 g;
                                u8 b;

                                timeDiff = 750.0f - (*pTime - time);
                                colDiff = timeDiff / 750.0f;
                                r = pVptInstance->r * colDiff;
                                g = pVptInstance->g * colDiff;
                                b = pVptInstance->b * colDiff;

                                *pColour = r + (g << 8) + (b << 16) + 0xFF000000;
                            }
                        } else {
                            if (*pState == 3) {
                                if (time > *pTime) {
                                    *pState = 2;
                                    *pTime += 750.0f;
                                } else {
                                    f32 timeDiff;
                                    f32 colDiff;
                                    u8 r;
                                    u8 g;
                                    u8 b;

                                    timeDiff = *pTime - time;
                                    colDiff = timeDiff / 250.0f;
                                    r = pVptInstance->r * colDiff;
                                    g = pVptInstance->g * colDiff;
                                    b = pVptInstance->b * colDiff;

                                    *pColour = r + (g << 8) + (b << 16) + 0xFF000000;
                                }
                            }
                        }
                    }

                    if (pVptInstance->type == 2) {
                        if (pVptVar->sequenceCurrent[pVptInstance->sequenceNumber] == pVptInstance->sequenceElement) {
                            *pState = 1;
                        } else {
                            *pState = 0;
                        }
                    }

                    ppVptInstance++;
                    pVptInstance = *ppVptInstance;

                    pTime++;
                    pState++;
                    pColour++;
                }
            }
        }
    }
}

/*
================
VptDepthOffset

Sets how far the lights are drawn in front of what they stand on, by the level
================
*/
void VptDepthOffset(s32 level)
{
    switch (level) {
    case 13:
    case 14:
    case 15:
    case 16:
        gVptVar.depthOffset = 1.8e-07f;
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
        gVptVar.depthOffset = 0.0f;
        break;
    }
}

/*
================
VptReset

Sets the lights to how they are at the start
================
*/
void VptReset(void)
{
    u32 ct;
    u32 ct2;
    u32 selSetCt;
    f32 *pTime;
    s32 *pState;
    s32 *pColour;
    sVptInstance **ppVptInstance;
    sVptInstance *pVptInstance;
    sVptClass *pVptVar = &gVptVar;

    pVptVar->sequenceTime = 0.0f;

    for (selSetCt = 0; selSetCt < 32; selSetCt++) {
        for (ct = 0; ct < pVptVar->sets[selSetCt].numLists; ct++) {
            ppVptInstance = pVptVar->sets[selSetCt].vptList[ct].ppInstances;
            pVptInstance = *ppVptInstance;
            pTime = pVptVar->sets[selSetCt].vptList[ct].pTime;
            pState = pVptVar->sets[selSetCt].vptList[ct].pState;
            pColour = (s32 *) pVptVar->sets[selSetCt].vptList[ct].pColour;

            for (ct2 = 0; ct2 < pVptVar->sets[selSetCt].numTextures[ct]; ct2++) {
                *pColour = pVptInstance->r + (pVptInstance->g << 8) + (pVptInstance->b << 16) + 0xFF000000;
                *pState = 0;
                *pTime = 0.0f;

                if (pVptInstance->type == 0) {
                    *pState = 1;
                }
                if (pVptInstance->type == 3) {
                    *pState = 2;
                    *pTime = 750.0f;
                }

                ppVptInstance++;
                pVptInstance = *ppVptInstance;
                pTime++;
                pState++;
                pColour++;
            }
        }
    }
}
