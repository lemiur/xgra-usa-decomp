// XG4Col.c -- the track's collision tests: a ray, and one or more moving spheres

#include "common.h"
#include "XG4ColPrivate.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"

static bool bOldRaySphere;

/*
================
XG4ColPosInPoly

Whether a point of the polygon's plane is inside its three edges. ma is the plane to project it on, with the sense of rotation in bit 0
================
*/
static inline bool XG4ColPosInPoly(sVec3 *pos, sCompactColPoly *pPoly)                             // our name
{
    sVec3 *pV0 = XG4ColPolyV0(pPoly);
    sVec3 *pV1 = XG4ColPolyV1(pPoly);
    sVec3 *pV2 = XG4ColPolyV2(pPoly);
    unsigned int ma;

    ma = pPoly->ma;
    if (!pPoly->winding) {
        ma ^= 1;
    }

    switch (ma) {
    case 0:
        if ((pos->y - pV0->y) * (pV1->z - pV0->z) > (pos->z - pV0->z) * (pV1->y - pV0->y)) {
            return false;
        }
        if ((pos->y - pV1->y) * (pV2->z - pV1->z) > (pos->z - pV1->z) * (pV2->y - pV1->y)) {
            return false;
        }
        if ((pos->y - pV2->y) * (pV0->z - pV2->z) > (pos->z - pV2->z) * (pV0->y - pV2->y)) {
            return false;
        }
        break;
    case 1:
        if ((pos->y - pV0->y) * (pV1->z - pV0->z) < (pos->z - pV0->z) * (pV1->y - pV0->y)) {
            return false;
        }
        if ((pos->y - pV1->y) * (pV2->z - pV1->z) < (pos->z - pV1->z) * (pV2->y - pV1->y)) {
            return false;
        }
        if ((pos->y - pV2->y) * (pV0->z - pV2->z) < (pos->z - pV2->z) * (pV0->y - pV2->y)) {
            return false;
        }
        break;
    case 2:
        if ((pos->x - pV0->x) * (pV1->z - pV0->z) < (pos->z - pV0->z) * (pV1->x - pV0->x)) {
            return false;
        }
        if ((pos->x - pV1->x) * (pV2->z - pV1->z) < (pos->z - pV1->z) * (pV2->x - pV1->x)) {
            return false;
        }
        if ((pos->x - pV2->x) * (pV0->z - pV2->z) < (pos->z - pV2->z) * (pV0->x - pV2->x)) {
            return false;
        }
        break;
    case 3:
        if ((pos->x - pV0->x) * (pV1->z - pV0->z) > (pos->z - pV0->z) * (pV1->x - pV0->x)) {
            return false;
        }
        if ((pos->x - pV1->x) * (pV2->z - pV1->z) > (pos->z - pV1->z) * (pV2->x - pV1->x)) {
            return false;
        }
        if ((pos->x - pV2->x) * (pV0->z - pV2->z) > (pos->z - pV2->z) * (pV0->x - pV2->x)) {
            return false;
        }
        break;
    case 4:
        if ((pos->x - pV0->x) * (pV1->y - pV0->y) > (pos->y - pV0->y) * (pV1->x - pV0->x)) {
            return false;
        }
        if ((pos->x - pV1->x) * (pV2->y - pV1->y) > (pos->y - pV1->y) * (pV2->x - pV1->x)) {
            return false;
        }
        if ((pos->x - pV2->x) * (pV0->y - pV2->y) > (pos->y - pV2->y) * (pV0->x - pV2->x)) {
            return false;
        }
        break;
    case 5:
        if ((pos->x - pV0->x) * (pV1->y - pV0->y) < (pos->y - pV0->y) * (pV1->x - pV0->x)) {
            return false;
        }
        if ((pos->x - pV1->x) * (pV2->y - pV1->y) < (pos->y - pV1->y) * (pV2->x - pV1->x)) {
            return false;
        }
        if ((pos->x - pV2->x) * (pV0->y - pV2->y) < (pos->y - pV2->y) * (pV0->x - pV2->x)) {
            return false;
        }
        break;
    }
    return true;
}

/*
================
XG4ColGetNodeExit

Where a ray leaves a box: 0 and 1 through its least and greatest x, 2 and 3 through y, 4 and 5 through z, -1 if it ends inside
================
*/
int XG4ColGetNodeExit(sVec3 *pStart, sVec3 *pEnd, sVec3 *pDir, sXG4ColBox *pBox, sVec3 *pPosOut)
{
    float t;
    float mint;
    int exit;

    exit = -1;
    mint = 1e38f;

    if (pDir->x < 0.0f && pEnd->x < pBox->min.x) {
        t = (pBox->min.x - pStart->x) / pDir->x;
        mint = t;
        exit = 0;
    } else if (pEnd->x > pBox->max.x && pDir->x > 0.0f) {
        t = (pBox->max.x - pStart->x) / pDir->x;
        mint = t;
        exit = 1;
    }

    if (pDir->y < 0.0f && pEnd->y < pBox->min.y) {
        t = (pBox->min.y - pStart->y) / pDir->y;
        if (t < mint) {
            mint = t;
            exit = 2;
        }
    } else if (pEnd->y > pBox->max.y && pDir->y > 0.0f) {
        t = (pBox->max.y - pStart->y) / pDir->y;
        if (t < mint) {
            mint = t;
            exit = 3;
        }
    }

    if (pDir->z < 0.0f && pEnd->z < pBox->min.z) {
        t = (pBox->min.z - pStart->z) / pDir->z;
        if (t < mint) {
            mint = t;
            exit = 4;
        }
    } else if (pEnd->z > pBox->max.z && pDir->z > 0.0f) {
        t = (pBox->max.z - pStart->z) / pDir->z;
        if (t < mint) {
            mint = t;
            exit = 5;
        }
    }

    if (exit < 0) {
        return -1;
    }

    Vec3_ScaleCopy(pPosOut, pDir, mint);
    Vec3_AddEq(pPosOut, pStart);
    return exit;
}

/*
================
XG4ColRayCast

The first polygon that the ray meets from its front
================
*/
bool XG4ColRayCast(sVec3 *pRayStart, sVec3 *pRayEnd, sVec3 *pPoi, sVec3 *pNorm, int *pMtlId)
{
    sXG4ColBox nodeBox;
    s32 *pPolyId;
    s32 polyId;
    sCompactColPoly *pPoly;
    sCompactColPoly *pColPoly;
    sVec3 pos;
    sVec3 rayDir;
    sVec3 norm;
    sVec3 poi;
    float s;
    float t;
    float mint;

    if (!gXG4ColVar.pBCR) {
        return false;
    }

    pColPoly = NULL;
    mint = 1e10f;
    pos = *pRayStart;
    Vec3_Sub(&rayDir, pRayEnd, pRayStart);

    while (XG4ColPosInWorld(&pos)) {
        sOctreeNode *pNode = XG4ColFindLeaf(&pos, &nodeBox);

        pPolyId = &gXG4ColVar.pPolyIdList[pNode->index];
        while ((polyId = *pPolyId) != -1) {
            pPoly = &gXG4ColVar.pColPolyList[polyId];
            pPolyId++;

            XG4ColPolyNorm(pPoly, &norm);
            s = Vec3_Dot(&rayDir, &norm);
            if (s >= 0.0f) {
                continue;
            }

            Vec3_Sub(&pos, XG4ColPolyV0(pPoly), pRayStart);
            t = Vec3_Dot(&pos, &norm);
            if (t > 0.0f) {
                continue;
            }
            if (t < s) {
                continue;
            }

            t = t / s;
            if (t > mint) {
                continue;
            }

            pos.x = rayDir.x * t + pRayStart->x;
            pos.y = rayDir.y * t + pRayStart->y;
            pos.z = rayDir.z * t + pRayStart->z;

            if (XG4ColPosInPoly(&pos, pPoly) && pPoly->type < 40) {
                poi = pos;
                mint = t;
                pColPoly = pPoly;
            }
        }

        if (pColPoly) {
            break;
        } else {
            // go on in the next node, a little behind the side through which the ray leaves this one
            int exit;

            exit = XG4ColGetNodeExit(pRayStart, pRayEnd, &rayDir, &nodeBox, &pos);
            if (exit < 0) {
                break;
            }
            if (exit == 0) {
                pos.x -= 0.001f;
            } else if (exit == 1) {
                pos.x += 0.001f;
            } else if (exit == 2) {
                pos.y -= 0.001f;
            } else if (exit == 3) {
                pos.y += 0.001f;
            } else if (exit == 4) {
                pos.z -= 0.001f;
            } else if (exit == 5) {
                pos.z += 0.001f;
            } else {
                break;
            }
        }
    }

    if (pColPoly) {
        if (pPoi) {
            *pPoi = poi;
        }
        if (pNorm) {
            XG4ColPolyNorm(pColPoly, pNorm);
        }
        if (pMtlId) {
            *pMtlId = pColPoly->type;
        }
        return true;
    }

    if (pPoi) {
        Vec3_Zero(pPoi);
    }
    if (pNorm) {
        Vec3_Zero(pNorm);
    }
    if (pMtlId) {
        *pMtlId = 0;
    }
    return false;
}

/*
================
XG4ColRayCastBi

The same from either side
================
*/
bool XG4ColRayCastBi(sVec3 *pRayStart, sVec3 *pRayEnd, sVec3 *pPoi, sVec3 *pNorm, int *pMtlId)
{
    sXG4ColBox nodeBox;
    s32 *pPolyId;
    s32 polyId;
    sCompactColPoly *pPoly;
    sCompactColPoly *pColPoly;
    sVec3 pos;
    sVec3 rayDir;
    sVec3 norm;
    sVec3 poi;
    float s;
    float t;
    float mint;

    if (!gXG4ColVar.pBCR) {
        return false;
    }

    pColPoly = NULL;
    mint = 1e10f;
    pos = *pRayStart;
    Vec3_Sub(&rayDir, pRayEnd, pRayStart);

    while (XG4ColPosInWorld(&pos)) {
        sOctreeNode *pNode = XG4ColFindLeaf(&pos, &nodeBox);

        pPolyId = &gXG4ColVar.pPolyIdList[pNode->index];
        while ((polyId = *pPolyId) != -1) {
            pPoly = &gXG4ColVar.pColPolyList[polyId];
            pPolyId++;

            XG4ColPolyNorm(pPoly, &norm);
            s = Vec3_Dot(&rayDir, &norm);
            if (Math_Fabs(s) < 1e-5f) {
                continue;
            }

            Vec3_Sub(&pos, XG4ColPolyV0(pPoly), pRayStart);
            t = Vec3_Dot(&pos, &norm);
            if (t < 0.0f) {
                if (t < s) {
                    continue;
                }
            } else {
                if (t > s) {
                    continue;
                }
            }

            t = t / s;
            if (t > mint) {
                continue;
            }

            pos.x = rayDir.x * t + pRayStart->x;
            pos.y = rayDir.y * t + pRayStart->y;
            pos.z = rayDir.z * t + pRayStart->z;

            if (XG4ColPosInPoly(&pos, pPoly) && pPoly->type < 40) {
                poi = pos;
                mint = t;
                pColPoly = pPoly;
            }
        }

        if (pColPoly) {
            break;
        } else {
            // go on in the next node, a little behind the side through which the ray leaves this one
            int exit;

            exit = XG4ColGetNodeExit(pRayStart, pRayEnd, &rayDir, &nodeBox, &pos);
            if (exit < 0) {
                break;
            }
            if (exit == 0) {
                pos.x -= 0.001f;
            } else if (exit == 1) {
                pos.x += 0.001f;
            } else if (exit == 2) {
                pos.y -= 0.001f;
            } else if (exit == 3) {
                pos.y += 0.001f;
            } else if (exit == 4) {
                pos.z -= 0.001f;
            } else if (exit == 5) {
                pos.z += 0.001f;
            } else {
                break;
            }
        }
    }

    if (pColPoly) {
        if (pPoi) {
            *pPoi = poi;
        }
        if (pNorm) {
            XG4ColPolyNorm(pColPoly, pNorm);
        }
        if (pMtlId) {
            *pMtlId = pColPoly->type;
        }
        return true;
    }

    if (pPoi) {
        Vec3_Zero(pPoi);
    }
    if (pNorm) {
        Vec3_Zero(pNorm);
    }
    if (pMtlId) {
        *pMtlId = 0;
    }
    return false;
}

/*
================
XG4ColClosestPointOnLine

The point of the line from pS to pE that is closest to pP
================
*/
static inline void XG4ColClosestPointOnLine(sVec3 *pP, sVec3 *pS, sVec3 *pE, sVec3 *pClosest)      // our name
{
    sVec3 c;
    sVec3 d;
    f32 t;
    f32 l;

    Vec3_Sub(&c, pP, pS);
    Vec3_Sub(&d, pE, pS);
    l = Vec3_Len(&d);
    Vec3_Scale(&d, 1.0f / l);
    t = Vec3_Dot(&d, &c);

    if (t < 0.0f) {
        *pClosest = *pS;
    } else {
        if (t > l) {
            *pClosest = *pE;
        } else {
            Vec3_Scale(&d, t);
            Vec3_Add(pClosest, pS, &d);
        }
    }
}

/*
================
XG4ColClosestPointOnPoly

The point on the edges of a polygon that is closest to pSource
================
*/
static void XG4ColClosestPointOnPoly(sCompactColPoly *pPoly, sVec3 *pClosest, sVec3 *pSource)
{
    sVec3 p0;
    sVec3 p1;
    sVec3 p2;
    sVec3 v;
    sVec3 *pV0 = XG4ColPolyV0(pPoly);
    sVec3 *pV1 = XG4ColPolyV1(pPoly);
    sVec3 *pV2 = XG4ColPolyV2(pPoly);
    float d0;
    float d1;
    float d2;

    XG4ColClosestPointOnLine(pSource, pV1, pV0, &p0);
    XG4ColClosestPointOnLine(pSource, pV2, pV1, &p1);
    XG4ColClosestPointOnLine(pSource, pV0, pV2, &p2);

    Vec3_Sub(&v, pSource, &p0);
    d0 = Vec3_LenSquared(&v);
    Vec3_Sub(&v, pSource, &p1);
    d1 = Vec3_LenSquared(&v);
    Vec3_Sub(&v, pSource, &p2);
    d2 = Vec3_LenSquared(&v);

    if (d0 < d1) {
        if (d0 < d2) {
            *pClosest = p0;
        } else {
            *pClosest = p2;
        }
    } else {
        if (d1 < d2) {
            *pClosest = p1;
        } else {
            *pClosest = p2;
        }
    }
}

/*
================
XG4ColRaySphereCollideOLD

XG4ColRaySphereCollide as it was before. Nothing sets bOldRaySphere, so it isn't used
================
*/
static bool XG4ColRaySphereCollideOLD(sVec3 *pRayStart, sVec3 *pRayEnd, sXG4ColSphere *pSphere, float *pT)
{
    sVec3 v;
    sVec3 dir;
    float len;
    float b;
    float t;
    float tt;

    Vec3_Sub(&dir, pRayEnd, pRayStart);
    len = Vec3_Len(&dir);
    Vec3_Sub(&v, &pSphere->pos, pRayStart);
    b = Vec3_Dot(&v, &dir);    // BUG: dir isn't normalised

    t = pSphere->radius * pSphere->radius - (Vec3_Dot(&v, &v) - b * b);
    if (t < 0.0f) {
        return false;
    }
    tt = b - Math_Sqrt(t);
    if (tt < 0.0f || tt > len) {
        return false;
    }
    *pT = tt / len;
    return true;
}

/*
================
XG4ColRaySphereCollide

Whether a line hits a sphere. pT gets how far along the line, from 0 to 1
================
*/
static bool XG4ColRaySphereCollide(sVec3 *pRayStart, sVec3 *pRayEnd, sXG4ColSphere *pSphere, float *pT)
{
    float d;
    float k2;
    float e2;
    float r2;
    float t;
    float len;
    sVec3 dir;
    sVec3 vec;

    if (bOldRaySphere) {
        return XG4ColRaySphereCollideOLD(pRayStart, pRayEnd, pSphere, pT);
    }

    Vec3_Sub(&dir, pRayEnd, pRayStart);
    r2 = pSphere->radius * pSphere->radius;
    len = Vec3_Norm(&dir);

    Vec3_Sub(&vec, &pSphere->pos, pRayStart);
    e2 = Vec3_LenSquared(&vec);
    if (e2 < r2) {
        *pT = 0.0f;
        return true;
    }

    d = Vec3_Dot(&dir, &vec);
    k2 = r2 - (e2 - d * d);
    if (k2 < 0.0f) {
        return false;
    }
    k2 = sqrtf(k2);
    t = (d - k2) / len;
    if (t <= 1.0f) {
        *pT = t;
        return true;
    }
    return false;
}

/*
================
XG4ColRayPolyPOP

Where a ray meets the plane of a polygon. 0: nowhere, 1: inside the polygon, 2: outside
================
*/
static int XG4ColRayPolyPOP(sVec3 *pRayStart, sVec3 *pRayDir, sCompactColPoly *pPoly, sVec3 *pPoi, f32 *pT)
{
    sVec3 norm;
    sVec3 v;
    float s;
    float t;

    XG4ColPolyNorm(pPoly, &norm);
    s = Vec3_Dot(pRayDir, &norm);
    if (s >= 0.0f) {
        return 0;
    }

    Vec3_Sub(&v, XG4ColPolyV0(pPoly), pRayStart);
    t = Vec3_Dot(&v, &norm);
    if (t > 0.0f || t < s) {
        return 0;
    }
    t = t / s;

    pPoi->x = pRayDir->x * t + pRayStart->x;
    pPoi->y = pRayDir->y * t + pRayStart->y;
    pPoi->z = pRayDir->z * t + pRayStart->z;

    if (XG4ColPosInPoly(pPoi, pPoly)) {
        *pT = t;
        return 1;
    }
    return 2;
}

/*
================
XG4ColSpherePolyCollide

Whether a sphere hits a polygon on its way by vel. pT gets how far along the way, from 0 to 1
================
*/
bool XG4ColSpherePolyCollide(sXG4ColSphere *pSphere, sCompactColPoly *pPoly, float *pT)
{
    sVec3 poi;
    sVec3 norm;
    sVec3 v;
    sVec3 rayStart;
    sVec3 rayEnd;
    s32 c;
    float dist;

    Vec3_Sub(&v, &pSphere->pos, XG4ColPolyV0(pPoly));
    XG4ColPolyNorm(pPoly, &norm);
    dist = Vec3_Dot(&v, &norm);

    if (dist < pSphere->radius && dist > -pSphere->radius) {
        if (XG4ColPosInPoly(&pSphere->pos, pPoly)) {
            *pT = 0.0f;
            return true;
        }

        XG4ColClosestPointOnPoly(pPoly, &rayStart, &pSphere->pos);
        Vec3_Sub(&rayEnd, &rayStart, &pSphere->vel);
        if (XG4ColRaySphereCollide(&rayStart, &rayEnd, pSphere, pT)) {
            *pT = 0.0f;
            return true;
        }
        return false;
    }

    // the point of the sphere that is nearest to the plane
    rayStart.x = pSphere->pos.x - norm.x * pSphere->radius;
    rayStart.y = pSphere->pos.y - norm.y * pSphere->radius;
    rayStart.z = pSphere->pos.z - norm.z * pSphere->radius;

    c = XG4ColRayPolyPOP(&rayStart, &pSphere->vel, pPoly, &poi, pT);
    switch (c) {
    case 0:
        return false;
    case 1:
        return true;
    case 2:
        XG4ColClosestPointOnPoly(pPoly, &rayStart, &poi);
        Vec3_Sub(&rayEnd, &rayStart, &pSphere->vel);
        if (XG4ColRaySphereCollide(&rayStart, &rayEnd, pSphere, pT)) {
            return true;
        }
        return false;
    }
    return false;
}

/*
================
XG4ColSphereCastWithPolysFound

The same for all polygons that XG4ColFindPolysApproxInBox has found, but for the walls 30 to 33
================
*/
static bool XG4ColSphereCastWithPolysFound(sXG4ColSphere *pSphere, float *pT, sCompactColPoly **ppPoly)
{
    sCompactColPoly *pPoly;
    s32 i;
    float t;
    bool bCollided = false;
    float origT;
    sVec3 origV;

    origT = 1.0f;
    origV = pSphere->vel;

    for (i = 0; i < gXG4ColVar.numPolysFound; i++) {
        pPoly = gXG4ColVar.pPolysFound[i];
        if (XG4ColSpherePolyCollide(pSphere, pPoly, &t)) {
            if (pPoly->type >= 30 && pPoly->type <= 33) {
                continue;
            }

            bCollided = true;
            *ppPoly = pPoly;
            origT *= t;
            Vec3_Scale(&pSphere->vel, t);
        }
    }

    pSphere->vel = origV;
    *pT = origT;
    return bCollided;
}

/*
================
XG4ColSphereCast

Whether a sphere hits the track on its way by vel, with the normal and the type of the polygon
================
*/
bool XG4ColSphereCast(sXG4ColSphere *pSphere, sVec3 *pNorm, int *pMtlId, float *pT)
{
    sCompactColPoly *pPoly;
    sVec3 min;
    sVec3 max;
    sXG4ColSphere sphere;
    float t;

    if (!gXG4ColVar.pBCR) {
        return false;
    }

    min.x = MIN(pSphere->pos.x + pSphere->vel.x, pSphere->pos.x) - pSphere->radius;
    min.y = MIN(pSphere->pos.y + pSphere->vel.y, pSphere->pos.y) - pSphere->radius;
    min.z = MIN(pSphere->pos.z + pSphere->vel.z, pSphere->pos.z) - pSphere->radius;
    max.x = MAX(pSphere->pos.x + pSphere->vel.x, pSphere->pos.x) + pSphere->radius;
    max.y = MAX(pSphere->pos.y + pSphere->vel.y, pSphere->pos.y) + pSphere->radius;
    max.z = MAX(pSphere->pos.z + pSphere->vel.z, pSphere->pos.z) + pSphere->radius;

    XG4ColFindPolysApproxInBox(&min, &max);

    sphere = *pSphere;
    if (XG4ColSphereCastWithPolysFound(&sphere, &t, &pPoly)) {
        if (pMtlId) {
            *pMtlId = pPoly->type;
        }
        if (pNorm) {
            XG4ColPolyNorm(pPoly, pNorm);
        }
        if (pT) {
            *pT = t;
        }
        XG4ColResetFoundPolyList();
        return true;
    }

    XG4ColResetFoundPolyList();
    if (pMtlId) {
        *pMtlId = 0;
    }
    if (pNorm) {
        Vec3_Zero(pNorm);
    }
    if (pT) {
        *pT = 0.0f;
    }
    return false;
}

/*
================
XG4ColMultiSphereCast

The same for several spheres. Returns the number of the one that hits first, or -1
================
*/
int XG4ColMultiSphereCast(sXG4ColSphere *pSphere, int nSpheres, sVec3 *pNorm, int *pMtlId)
{
    sCompactColPoly *pPoly;
    sCompactColPoly *pNearestPoly;
    sXG4ColSphere sphere;
    sVec3 min;
    sVec3 max;
    float t;
    float minT;
    int i;
    int collidingSphere;

    if (!gXG4ColVar.pBCR) {
        return -1;
    }

    Vec3_Set(&min, FLT_MAX, FLT_MAX, FLT_MAX);
    Vec3_Set(&max, -FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (i = 0; i < nSpheres; i++) {
        if (pSphere[i].pos.x - pSphere[i].radius < min.x) {
            min.x = pSphere[i].pos.x - pSphere[i].radius;
        }
        if (pSphere[i].pos.y - pSphere[i].radius < min.y) {
            min.y = pSphere[i].pos.y - pSphere[i].radius;
        }
        if (pSphere[i].pos.z - pSphere[i].radius < min.z) {
            min.z = pSphere[i].pos.z - pSphere[i].radius;
        }
        if (pSphere[i].pos.x + pSphere[i].radius > max.x) {
            max.x = pSphere[i].pos.x + pSphere[i].radius;
        }
        if (pSphere[i].pos.y + pSphere[i].radius > max.y) {
            max.y = pSphere[i].pos.y + pSphere[i].radius;
        }
        if (pSphere[i].pos.z + pSphere[i].radius > max.z) {
            max.z = pSphere[i].pos.z + pSphere[i].radius;
        }
    }

    // they all move like the first one
    min.x = MIN(min.x + pSphere->vel.x, min.x);
    min.y = MIN(min.y + pSphere->vel.y, min.y);
    min.z = MIN(min.z + pSphere->vel.z, min.z);
    max.x = MAX(max.x + pSphere->vel.x, max.x);
    max.y = MAX(max.y + pSphere->vel.y, max.y);
    max.z = MAX(max.z + pSphere->vel.z, max.z);

    XG4ColFindPolysApproxInBox(&min, &max);

    minT = FLT_MAX;
    pNearestPoly = NULL;
    collidingSphere = -1;
    for (i = 0; i < nSpheres; i++) {
        sphere = pSphere[i];
        if (XG4ColSphereCastWithPolysFound(&sphere, &t, &pPoly)) {
            if (t < minT) {
                minT = t;
                pNearestPoly = pPoly;
                collidingSphere = i;
            }
        }
    }

    XG4ColResetFoundPolyList();

    if (!pNearestPoly) {
        if (pMtlId) {
            *pMtlId = 0;
        }
        return -1;
    }

    if (pNorm) {
        XG4ColPolyNorm(pNearestPoly, pNorm);
    }
    if (pMtlId) {
        *pMtlId = pNearestPoly->type;
    }
    return collidingSphere;
}

/*
================
XG4ColSphereSpherePredict

Whether two spheres hit each other on their ways. pT gets when, from 0 to 1. d.x is the discriminant of the quadratic equation in
the second half, and rA the smaller solution
================
*/
bool XG4ColSphereSpherePredict(sXG4ColSphere *pSphereA, sXG4ColSphere *pSphereB, float *pT)
{
    sVec3 d;
    f32 rS;
    sVec3 velA;
    f32 rDiff;
    f32 rA;
    f32 rB;
    f32 t2;

    Vec3_Sub(&d, &pSphereA->pos, &pSphereB->pos);
    rS = pSphereA->radius + pSphereB->radius;
    rS *= rS;
    rDiff = Vec3_Dot(&d, &d) - rS;

    if (rDiff < 0.0f) {
        *pT = 0.0f;
        return true;
    }

    Vec3_Sub(&velA, &pSphereA->vel, &pSphereB->vel);

    if (velA.x == 0.0f && velA.y == 0.0f && velA.z == 0.0f) {
        return false;
    }

    rA = Vec3_Dot(&velA, &velA);
    rB = Vec3_Dot(&velA, &d) * -2.0f;

    d.x = rB * rB - rA * 4.0f * rDiff;
    if (d.x < 0.0f) {
        return false;
    }
    d.x = sqrtf(d.x);

    rA = 0.5f / rA;
    t2 = (rB + d.x) * rA;
    rA *= rB - d.x;

    if (t2 > 0.0f && t2 <= 1.0f) {
        if (rA > 0.0f && rA <= t2) {
            *pT = rA;
            return true;
        } else {
            *pT = t2;
            return true;
        }
    } else {
        if (rA > 0.0f && rA <= 1.0f) {
            *pT = rA;
            return true;
        }
    }
    return false;
}
