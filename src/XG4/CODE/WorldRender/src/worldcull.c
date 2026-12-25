// worldcull.c -- which boxes of the world the camera sees

#include "common.h"
#include "maths/inc/plane.h"
#include "maths/inc/vecmat.h"
#include "input/inc/input.h"
#include "main/inc/xg4camera.h"
#include "utility/inc/utility.h"

/*
================
WorldCullAABBInFrustum

Whether a box is inside of four planes: wholly, partly or not at all
================
*/
eIntersectEnum WorldCullAABBInFrustum(sVec3 *pMin, sVec3 *pMax, sPlane *pPlanes)
{
    eIntersectEnum result;
    eIntersectEnum finalResult = ALL_IN;

    result = PlaneIntersectAABB(&pPlanes[0], pMin, pMax);
    if (result == ALL_OUT) {
        return ALL_OUT;
    } else {
        if (result == INTERSECTION) {
            finalResult = INTERSECTION;
        }
    }

    result = PlaneIntersectAABB(&pPlanes[1], pMin, pMax);
    if (result == ALL_OUT) {
        return ALL_OUT;
    } else {
        if (result == INTERSECTION) {
            finalResult = INTERSECTION;
        }
    }

    result = PlaneIntersectAABB(&pPlanes[2], pMin, pMax);
    if (result == ALL_OUT) {
        return ALL_OUT;
    } else {
        if (result == INTERSECTION) {
            finalResult = INTERSECTION;
        }
    }

    result = PlaneIntersectAABB(&pPlanes[3], pMin, pMax);
    if (result == ALL_OUT) {
        return ALL_OUT;
    } else {
        if (result == INTERSECTION) {
            finalResult = INTERSECTION;
        }
    }
    return finalResult;
}

/*
================
WorldCullVisibilitySetupAABBClippingPlanes

Sets up the planes at the edges of the picture, and those further out at which polygons have to be clipped
================
*/
void WorldCullVisibilitySetupAABBClippingPlanes(sMat33 *pCameraMat, sVec3 *pCameraPos)
{
    sWorldRenderPlanes *pPlanes = &gWorldPlanes;

    PlaneSet(&pPlanes->clipPlanes[0], XGetClipPlane(X_CLIP_PLANE_CLIPPING_LEFT), 0.0f);
    pPlanes->clipPlanes[0].n.z = -pPlanes->clipPlanes[0].n.z;
    PlaneSet(&pPlanes->clipPlanes[1], XGetClipPlane(X_CLIP_PLANE_CLIPPING_LEFT), 0.0f);
    pPlanes->clipPlanes[1].n.z = -pPlanes->clipPlanes[1].n.z;
    pPlanes->clipPlanes[1].n.x = -pPlanes->clipPlanes[1].n.x;
    PlaneSet(&pPlanes->clipPlanes[2], XGetClipPlane(X_CLIP_PLANE_CLIPPING_BOTTOM), 0.0f);
    pPlanes->clipPlanes[2].n.z = -pPlanes->clipPlanes[2].n.z;
    PlaneSet(&pPlanes->clipPlanes[3], XGetClipPlane(X_CLIP_PLANE_CLIPPING_BOTTOM), 0.0f);
    pPlanes->clipPlanes[3].n.z = -pPlanes->clipPlanes[3].n.z;
    pPlanes->clipPlanes[3].n.y = -pPlanes->clipPlanes[3].n.y;
    PlaneTransform(&pPlanes->clipPlanes[0], pCameraMat, pCameraPos);
    PlaneTransform(&pPlanes->clipPlanes[1], pCameraMat, pCameraPos);
    PlaneTransform(&pPlanes->clipPlanes[2], pCameraMat, pCameraPos);
    PlaneTransform(&pPlanes->clipPlanes[3], pCameraMat, pCameraPos);

    PlaneSet(&pPlanes->screenPlanes[0], XGetClipPlane(X_CLIP_PLANE_SCREEN_LEFT), 0.0f);
    pPlanes->screenPlanes[0].n.z = -pPlanes->screenPlanes[0].n.z;
    PlaneSet(&pPlanes->screenPlanes[1], XGetClipPlane(X_CLIP_PLANE_SCREEN_LEFT), 0.0f);
    pPlanes->screenPlanes[1].n.x = -pPlanes->screenPlanes[1].n.x;
    pPlanes->screenPlanes[1].n.z = -pPlanes->screenPlanes[1].n.z;
    PlaneSet(&pPlanes->screenPlanes[2], XGetClipPlane(X_CLIP_PLANE_SCREEN_BOTTOM), 0.0f);
    pPlanes->screenPlanes[2].n.z = -pPlanes->screenPlanes[2].n.z;
    PlaneSet(&pPlanes->screenPlanes[3], XGetClipPlane(X_CLIP_PLANE_SCREEN_BOTTOM), 0.0f);
    pPlanes->screenPlanes[3].n.y = -pPlanes->screenPlanes[3].n.y;
    pPlanes->screenPlanes[3].n.z = -pPlanes->screenPlanes[3].n.z;
    PlaneTransform(&pPlanes->screenPlanes[0], pCameraMat, pCameraPos);
    PlaneTransform(&pPlanes->screenPlanes[1], pCameraMat, pCameraPos);
    PlaneTransform(&pPlanes->screenPlanes[2], pCameraMat, pCameraPos);
    PlaneTransform(&pPlanes->screenPlanes[3], pCameraMat, pCameraPos);
}

/*
================
WorldCullVisibilityAABB

Whether the camera sees a box: 0 no, 1 yes, 2 yes, and its polygons have to be clipped
================
*/
s32 WorldCullVisibilityAABB(sVec3 *pMin, sVec3 *pMax)
{
    eIntersectEnum result;
    sWorldRenderPlanes *pPlanes;

    pPlanes = &gWorldPlanes;

    result = WorldCullAABBInFrustum(pMin, pMax, pPlanes->screenPlanes);
    if (result == ALL_OUT) {
        return 0;
    } else {
        if (result == ALL_IN) {
            return 1;
        }
    }

    result = WorldCullAABBInFrustum(pMin, pMax, pPlanes->clipPlanes);
    if (result == ALL_IN) {
        return 1;
    } else {
        return 2;
    }
}

/*
================
WorldCullVisibilitySphere

Does nothing
================
*/
s32 WorldCullVisibilitySphere(sVec3 *pSphere, f32 radius)
{
    return 0;
}
