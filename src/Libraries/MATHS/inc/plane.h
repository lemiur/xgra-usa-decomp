// plane.h -- planes: distance to a point, transformation, and test against a box

#ifndef PLANE_H
#define PLANE_H

#include "vecmat.h"

/*
================
PlaneDistToPoint

How far a point is in front of a plane, or behind it when it is less than 0. d is the plane's distance to the origin
================
*/
static inline f32 PlaneDistToPoint(sPlane *pPlane, sVec3 *pPoint)
{
    return Vec3_Dot(&pPlane->n, pPoint) - pPlane->d;
}

/*
================
PlaneTransform

Turns a plane by a matrix and moves it by a vector.
BUG: the point is turned the other way round than the normal. It makes no difference for the planes of the game, which have d = 0
================
*/
static inline void PlaneTransform(sPlane *pPlane, sMat33 *pRot, sVec3 *pVec)
{
    sVec3 newPlaneNormal;
    sVec3 point;
    sVec3 newPoint;

    Vec3_MulMat(&newPlaneNormal, &pPlane->n, pRot);

    // move a point of the plane, to get its new distance
    Vec3_Copy(&point, &pPlane->n);
    Vec3_Scale(&point, pPlane->d);
    Vec3_MulMatTransp(&point, &point, pRot);
    Vec3_Add(&newPoint, &point, pVec);

    Vec3_Copy(&pPlane->n, &newPlaneNormal);

    pPlane->d = Vec3_Dot(&newPoint, &pPlane->n);
}

/*
================
PlaneIntersectAABB

Whether a box is in front of a plane, behind it or both. pos and neg are its farthest corners in front and behind
================
*/
static inline eIntersectEnum PlaneIntersectAABB(sPlane *pPlane, sVec3 *pMinV, sVec3 *pMaxV)
{
    sVec3 neg;
    sVec3 pos;

    if (pPlane->n.x > 0.0f) {
        if (pPlane->n.y > 0.0f) {
            if (pPlane->n.z > 0.0f) {
                Vec3_Copy(&pos, pMaxV);
                Vec3_Copy(&neg, pMinV);
            } else {
                Vec3_Set(&pos, pMaxV->x, pMaxV->y, pMinV->z);
                Vec3_Set(&neg, pMinV->x, pMinV->y, pMaxV->z);
            }
        } else {
            if (pPlane->n.z > 0.0f) {
                Vec3_Set(&pos, pMaxV->x, pMinV->y, pMaxV->z);
                Vec3_Set(&neg, pMinV->x, pMaxV->y, pMinV->z);
            } else {
                Vec3_Set(&pos, pMaxV->x, pMinV->y, pMinV->z);
                Vec3_Set(&neg, pMinV->x, pMaxV->y, pMaxV->z);
            }
        }
    } else {
        if (pPlane->n.y > 0.0f) {
            if (pPlane->n.z > 0.0f) {
                Vec3_Set(&pos, pMinV->x, pMaxV->y, pMaxV->z);
                Vec3_Set(&neg, pMaxV->x, pMinV->y, pMinV->z);
            } else {
                Vec3_Set(&pos, pMinV->x, pMaxV->y, pMinV->z);
                Vec3_Set(&neg, pMaxV->x, pMinV->y, pMaxV->z);
            }
        } else {
            if (pPlane->n.z > 0.0f) {
                Vec3_Set(&pos, pMinV->x, pMinV->y, pMaxV->z);
                Vec3_Set(&neg, pMaxV->x, pMaxV->y, pMinV->z);
            } else {
                Vec3_Copy(&pos, pMinV);
                Vec3_Copy(&neg, pMaxV);
            }
        }
    }

    if (PlaneDistToPoint(pPlane, &pos) < 0.0f) {
        return ALL_OUT;
    } else if (PlaneDistToPoint(pPlane, &neg) >= 0.0f) {
        return ALL_IN;
    }
    return INTERSECTION;
}

#endif
