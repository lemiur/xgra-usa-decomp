// worldshadow.c -- the cycles' shadows: draws one into a texture and projects it on the track's polygons

#include "common.h"
#include "xg4col/inc/xg4colprivate.h"
#include "maths/inc/vecmat.h"
#include "main/inc/xg4camera.h"
#include "utility/inc/utility.h"
#include "main/inc/cycle.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "main/inc/xai.h"

sWorldShadow gWorldShadow;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

f32 offsetX = 0.5f;
f32 offsetY = 0.5f;

/*
================
WorldShadowLevelInit

Gets the memory for the vertices of a shadow
================
*/
void WorldShadowLevelInit(void)
{
    sWorldShadow *pShad = &gWorldShadow;

    MemBlockAllocLo((memHandle *) &pShad->Shadow.pVertexList, SHADOW_MAX_VERTS * sizeof(sVec3));
    MemBlockAllocLo((memHandle *) &pShad->Shadow.pEdgeFlagList, SHADOW_MAX_VERTS * sizeof(u8));
    MemBlockAllocLo((memHandle *) &pShad->Shadow.pColourList, SHADOW_MAX_VERTS * sizeof(u32));
    // BUG: more than the list needs, whose entries are sVec2
    MemBlockAllocLo((memHandle *) &pShad->Shadow.pUVList, SHADOW_MAX_VERTS * sizeof(sVec3));

    pShad->Shadow.numVerts = 0;
    pShad->fov = 0.0f;
    pShad->numShadows = 0;
    pShad->DepthOffset = -1000.0f;
    pShad->shadUVScaler = 0.27f;
    pShad->maxangle = RAD2DEG(atanf(2.0f / 3.0f));
}

/*
================
WorldShadowLevelTerm

Frees that memory
================
*/
void WorldShadowLevelTerm(void)
{
    sWorldShadow *pShad = &gWorldShadow;

    if (pShad->Shadow.pVertexList) {
        MemBlockFree((memHandle *) &pShad->Shadow.pVertexList);
        pShad->Shadow.pVertexList = NULL;
    }
    if (pShad->Shadow.pColourList) {
        MemBlockFree((memHandle *) &pShad->Shadow.pColourList);
        pShad->Shadow.pColourList = NULL;
    }
    if (pShad->Shadow.pUVList) {
        MemBlockFree((memHandle *) &pShad->Shadow.pUVList);
        pShad->Shadow.pUVList = NULL;
    }
    if (pShad->Shadow.pEdgeFlagList) {
        MemBlockFree((memHandle *) &pShad->Shadow.pEdgeFlagList);
        pShad->Shadow.pEdgeFlagList = NULL;
    }
}

/*
================
ShadowResetAABB

Empties the box round a shadow
================
*/
void ShadowResetAABB(void)
{
    sWorldShadow *pShad = &gWorldShadow;

    pShad->AABBMax.x = -100000.0f;
    pShad->AABBMin.x = 100000.0f;
    pShad->AABBMax.y = -100000.0f;
    pShad->AABBMin.y = 100000.0f;
    pShad->AABBMax.z = -100000.0f;
    pShad->AABBMin.z = 100000.0f;
}

/*
================
WorldShadowFindCollisionPolys

Collects the polygons of the track that a shadow falls on, with their texture coordinates and a box round them
================
*/
void WorldShadowFindCollisionPolys(sShadow *pShadow, sVec3 *pPos)
{
    sWorldShadow *pG = &gWorldShadow;
    s32 i;
    s32 index;
    sVec3 min;
    sVec3 max;
    sCompactColPoly *pPoly;
    sVec3 *pVert0;
    sVec3 *pVert1;
    sVec3 *pVert2;
    sVec3 temp;
    sVec3 temp1;
    sVec3 temp2;

    min.x = pPos->x - 1.0f;
    min.y = pPos->y - 1.0f;
    min.z = pPos->z - 1.0f;
    max.x = pPos->x + 1.0f;
    max.y = pPos->y + 1.0f;
    max.z = pPos->z + 1.0f;

    XG4ColFindPolysApproxInBox(&min, &max);

    if (gXG4ColVar.numPolysFound >= SHADOW_MAX_VERTS) {
        return;
    }

    for (i = 0; i < gXG4ColVar.numPolysFound; i++) {
        pPoly = gXG4ColVar.pPolysFound[i];
        if (pPoly->noShadow) {
            continue;
        }

        pVert0 = XG4ColPolyV0(pPoly);
        pVert1 = XG4ColPolyV1(pPoly);
        pVert2 = XG4ColPolyV2(pPoly);

        if (pPoly->type < 40) {
            Vec3_Sub(&temp, pVert0, (sVec3 *) &pG->TexMat.Wx);
            Vec3_MulMat(&temp, &temp, (sMat33 *) &pG->TexMat);
            Vec3_Scale(&temp, pG->shadUVScaler);
            Vec3_Sub(&temp1, pVert1, (sVec3 *) &pG->TexMat.Wx);
            Vec3_MulMat(&temp1, &temp1, (sMat33 *) &pG->TexMat);
            Vec3_Scale(&temp1, pG->shadUVScaler);
            Vec3_Sub(&temp2, pVert2, (sVec3 *) &pG->TexMat.Wx);
            Vec3_MulMat(&temp2, &temp2, (sMat33 *) &pG->TexMat);
            Vec3_Scale(&temp2, pG->shadUVScaler);

            // the texture reaches from -0.5 to 0.5: skip a polygon that lies on one side of it
            if (temp.x < -0.5f && temp1.x < -0.5f && temp2.x < -0.5f) {
                continue;
            }
            if (temp.z < -0.5f && temp1.z < -0.5f && temp2.z < -0.5f) {
                continue;
            }
            if (temp.x > 0.5f && temp1.x > 0.5f && temp2.x > 0.5f) {
                continue;
            }
            if (temp.z > 0.5f && temp1.z > 0.5f && temp2.z > 0.5f) {
                continue;
            }

            index = pShadow->numVerts;
            if (index >= SHADOW_MAX_VERTS) {
                return;
            }
            pShadow->pEdgeFlagList[index] = 1;
            pShadow->pVertexList[index] = *pVert0;
            if (pVert0->x < pG->AABBMin.x) {
                pG->AABBMin.x = pVert0->x;
            }
            if (pVert0->x > pG->AABBMax.x) {
                pG->AABBMax.x = pVert0->x;
            }
            if (pVert0->y < pG->AABBMin.y) {
                pG->AABBMin.y = pVert0->y;
            }
            if (pVert0->y > pG->AABBMax.y) {
                pG->AABBMax.y = pVert0->y;
            }
            if (pVert0->z < pG->AABBMin.z) {
                pG->AABBMin.z = pVert0->z;
            }
            if (pVert0->z > pG->AABBMax.z) {
                pG->AABBMax.z = pVert0->z;
            }
            pShadow->pUVList[index].x = 1.0f - (temp.x + 0.5f);
            pShadow->pUVList[index].y = temp.z + 0.5f;
            pShadow->numVerts++;

            index = pShadow->numVerts;
            if (index >= SHADOW_MAX_VERTS) {
                return;
            }
            pShadow->pEdgeFlagList[index] = 0;
            pShadow->pVertexList[index] = *pVert1;
            if (pVert1->x < pG->AABBMin.x) {
                pG->AABBMin.x = pVert1->x;
            }
            if (pVert1->x > pG->AABBMax.x) {
                pG->AABBMax.x = pVert1->x;
            }
            if (pVert1->y < pG->AABBMin.y) {
                pG->AABBMin.y = pVert1->y;
            }
            if (pVert1->y > pG->AABBMax.y) {
                pG->AABBMax.y = pVert1->y;
            }
            if (pVert1->z < pG->AABBMin.z) {
                pG->AABBMin.z = pVert1->z;
            }
            if (pVert1->z > pG->AABBMax.z) {
                pG->AABBMax.z = pVert1->z;
            }
            pShadow->pUVList[index].x = 1.0f - (temp1.x + 0.5f);
            pShadow->pUVList[index].y = temp1.z + 0.5f;
            pShadow->numVerts++;

            index = pShadow->numVerts;
            if (index >= SHADOW_MAX_VERTS) {
                return;
            }
            pShadow->pEdgeFlagList[index] = 0;
            pShadow->pVertexList[index] = *pVert2;
            if (pVert2->x < pG->AABBMin.x) {
                pG->AABBMin.x = pVert2->x;
            }
            if (pVert2->x > pG->AABBMax.x) {
                pG->AABBMax.x = pVert2->x;
            }
            if (pVert2->y < pG->AABBMin.y) {
                pG->AABBMin.y = pVert2->y;
            }
            if (pVert2->y > pG->AABBMax.y) {
                pG->AABBMax.y = pVert2->y;
            }
            if (pVert2->z < pG->AABBMin.z) {
                pG->AABBMin.z = pVert2->z;
            }
            if (pVert2->z > pG->AABBMax.z) {
                pG->AABBMax.z = pVert2->z;
            }
            pShadow->pUVList[index].x = 1.0f - (temp2.x + 0.5f);
            pShadow->pUVList[index].y = temp2.z + 0.5f;
            pShadow->numVerts++;
        }
    }

    memset(pShadow->pColourList, pG->combinedColour, pShadow->numVerts * sizeof(u32));
}

f32 gShadowOffset = 0.1f;

/*
================
WorldShadowRenderShadow

Draws a shadow
================
*/
void WorldShadowRenderShadow(sShadow *pShadow)
{
    sWorldShadow *pShad = &gWorldShadow;
    s32 visresult;

    visresult = WorldCullVisibilityAABB(&pShad->AABBMin, &pShad->AABBMax);
    if (visresult == INTERSECTION) {
        XEnable(X_CLIPPING);
    } else if (visresult == ALL_IN) {
        XDisable(X_CLIPPING);
    } else {
        return;
    }

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();

    {
        // move the shadow towards the camera by the depth that gShadowOffset has there
        f32 zoffset;
        sVec3 refPoint;

        Vec3_Sub(&refPoint, &pShadow->Pos, XG4CameraGetPos(gWorldRender.cameraNum));
        Vec3_MulMat(&refPoint, &refPoint, XG4CameraGetMatrix(gWorldRender.cameraNum));
        if (refPoint.z < 0.01f) {
            refPoint.z = 0.01f;
        }
        zoffset = 2.0f * gWorldRender.zfar * gWorldRender.znear / (gWorldRender.zfar + gWorldRender.znear);
        zoffset *= gShadowOffset / (refPoint.z * (refPoint.z + gShadowOffset));
        XDepthOffset(zoffset);
    }

    XTexClamp(X_CLAMP_CLAMP);
    XSetTexture(1, NULL);
    XSetTexture(2, NULL);
    XSetTexture(3, NULL);
    XSetTexture(0, gCycleVar.pBikeResource->pBikes[0]->pFixedShadowTexture);
    XDisable(X_LIGHTING);
    XBlendFunc(0, X_BLEND_SUBTRACTIVE);
    XEnable(X_BLEND);
    XBlendFunc(1, X_BLEND_NONE);
    XBlendFunc(2, X_BLEND_NONE);
    XBlendFunc(3, X_BLEND_NONE);
    XEnable(X_TEXTURE_PASS_0);
    XDisable(X_TEXTURE_PASS_1);
    XDisable(X_TEXTURE_PASS_2);
    XDisable(X_TEXTURE_PASS_3);
    XDisable(X_ALPHA_TEST);
    XAlphaFunc(X_COMP_ALWAYS, 0);
    XDisable(X_CULL_FACE);
    XDepthMask(false);
    XEnable(X_DEPTH_TEST);

    XVertexPointer((f32 *) pShadow->pVertexList, sizeof(sVec3));
    XColorPointer((u8 *) pShadow->pColourList, sizeof(u32));
    XTexCoordPointer(0, (f32 *) pShadow->pUVList, sizeof(sVec2));
    XEdgeFlagPointer((s8 *) pShadow->pEdgeFlagList, sizeof(s8));
    XTexCoordPointer(1, NULL, 0);
    XTexCoordPointer(2, NULL, 0);
    XTexCoordPointer(3, NULL, 0);
    XDrawArrays(X_TRIANGLE_STRIP, 0, pShadow->numVerts);

    XMatrixMode(X_MODEL);
    XPopMatrix();
    XDepthOffset(0.0f);
}

/*
================
WorldShadowCreateShadow

Works out the shadow of a cycle. The light and its intensity aren't used
================
*/
void WorldShadowCreateShadow(sCycle *pCycle, sVec3 *pLightPos, sShadow *pShadow, f32 intensity)
{
    sWorldShadow *pShad = &gWorldShadow;
    sVec3 pos;
    sVec3 basisX;    // unused in the original as well
    sVec3 basisY;    // unused in the original as well
    sVec3 basisZ;
    sMat33 mat;
    u8 col;
    sVec3 light;    // unused in the original as well

    // the light always stands above the cycle
    basisZ.x = 0.0f;
    basisZ.y = 1.0f;
    basisZ.z = 0.0f;
    Vec3_MulMat(&basisZ, &basisZ, &pCycle->mat);
    Vec3_ScaleCopy(&pos, &basisZ, 4000.0f);
    Vec3_Add(&pos, &pos, &pCycle->pos);
    mat = pCycle->mat;
    Mat33_Transpose(&mat);
    *(sMat33 *) &pShad->TexMat = mat;
    *(sVec3 *) &pShad->TexMat.Wx = pos;
    WorldShadowFindCollisionPolys(&pShad->Shadow, &pCycle->pos);

    col = 55;
    pShad->a = col;
    pShad->r = col;
    pShad->g = col;
    pShad->b = col;
    pShad->combinedColour = (pShad->a << 24) | (pShad->b << 16) | (pShad->g << 8) | pShad->r;
}

/*
================
ShadowDoShadows

Draws the shadows of all cycles, for each camera
================
*/
void ShadowDoShadows(void)
{
    sWorldShadow *pShad = &gWorldShadow;
    s32 i;
    s32 b;
    sCycle *pCycle;
    sVec3 *pCyclePos;
    sMat33 transpMat;
    sLightingData LightData;

    if (gGameVar.gameState == GAME_STATE_RACEFLYBY) {
        return;
    }

    for (b = 0; b < CycleGetNumCycles(); b++) {
        pCycle = CycleGetCycle(b);
        pCyclePos = &pCycle->pos;
        LightData = pCycle->lightData;

        if (LightData.numLights > 0) {
            ShadowResetAABB();
            pShad->Shadow.numVerts = 0;
            pShad->Shadow.Pos.x = pCyclePos->x;
            pShad->Shadow.Pos.y = pCyclePos->y;
            pShad->Shadow.Pos.z = pCyclePos->z;
            WorldShadowCreateShadow(pCycle, &LightData.lights[0].position, &pShad->Shadow, LightData.lights[0].intensity);

            for (i = 0; i < 2; i++) {
                if (XG4CameraActive(i) == true) {
                    sVec3 *pCameraPos;
                    sMat33 *pCameraMat;

                    gWorldRender.cameraNum = i;

                    // no shadow below the player's own cycle in the view from the cockpit
                    if (b == i && gXG4CameraVar.XG4Camera[i].cameraMode == XG4CAMERA_MODE_COCKPIT) {
                        continue;
                    }

                    XScissor(gXG4CameraVar.XG4Camera[i].XScissorRect.x, gXG4CameraVar.XG4Camera[i].XScissorRect.y,
                            gXG4CameraVar.XG4Camera[i].XScissorRect.width, gXG4CameraVar.XG4Camera[i].XScissorRect.height);
                    XDrawOffset(gXG4CameraVar.XG4Camera[i].XDrawOffsetX, gXG4CameraVar.XG4Camera[i].XDrawOffsetY);

                    pCameraPos = XG4CameraGetPos(i);
                    pCameraMat = XG4CameraGetMatrix(i);
                    XProjection(XG4CameraGetFOV(i), XG4CameraGetAspectRatio(i), gWorldRender.znear, gWorldRender.zfar);

                    gWorldRender.pCameraPos = pCameraPos;
                    Mat33_CopyTransp(&transpMat, pCameraMat);
                    XMatrixMode(X_VIEW);
                    XLoadMatrix33(pCameraMat);
                    XTranslate(-pCameraPos->x, -pCameraPos->y, -pCameraPos->z);

                    WorldCullVisibilitySetupAABBClippingPlanes(&transpMat, pCameraPos);
                    WorldShadowRenderShadow(&pShad->Shadow);
                }
            }
        }
    }
}
