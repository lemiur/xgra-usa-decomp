// collision.h -- projects triangles on the plane that shows most of them

#ifndef COLLISION_H
#define COLLISION_H

#include "maths/inc/maths.h"

/*
================
Col_GetNormPrincipalPlane

The plane that shows most of a triangle: a0 and a1 get its two axes, and a2 the axis that is left out, where the normal is
longest
================
*/
static inline void Col_GetNormPrincipalPlane(sVec3 *pNorm, u32 *a0, u32 *a1, u32 *a2)
{
    register f32 x, y, z;

    x = pNorm->x;
    y = pNorm->y;
    z = pNorm->z;

    x = Math_Fabs(x);
    y = Math_Fabs(y);
    z = Math_Fabs(z);

    if (x > y) {
        if (x > z) {
            *a0 = 2;
            *a1 = 1;
            *a2 = 0;
        } else {
            *a0 = 0;
            *a1 = 1;
            *a2 = 2;
        }
    } else if (y > z) {
        *a0 = 0;
        *a1 = 2;
        *a2 = 1;
    } else {
        *a0 = 0;
        *a1 = 1;
        *a2 = 2;
    }
}

/*
================
Col_ProjectTriOnPrincipalPlane

Puts the three corners of a triangle on that plane
================
*/
static inline void Col_ProjectTriOnPrincipalPlane(sVec3 *pTriVerts3D, u32 a0, u32 a1, sVec2 *pTriVerts2D)
{
    register f32 *pTriVertsa0, *pTriVertsa1;

    pTriVertsa0 = (f32 *) pTriVerts3D + a0;
    pTriVertsa1 = (f32 *) pTriVerts3D + a1;

    pTriVerts2D->x = *pTriVertsa0;
    pTriVerts2D->y = *pTriVertsa1;

    pTriVertsa0 += 3;
    pTriVertsa1 += 3;
    pTriVerts2D++;

    pTriVerts2D->x = *pTriVertsa0;
    pTriVerts2D->y = *pTriVertsa1;

    pTriVertsa0 += 3;
    pTriVertsa1 += 3;
    pTriVerts2D++;

    pTriVerts2D->x = *pTriVertsa0;
    pTriVerts2D->y = *pTriVertsa1;
}

#endif
