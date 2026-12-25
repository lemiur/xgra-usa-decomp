// Collision.c -- intersection tests between points, triangles, quads, boxes, spheres, cylinders, rays and the view frustum

#include "common.h"
#include "maths/inc/vecmat.h"
#include "collision.h"
#include "maths/inc/maths.h"

static u8 *gOHNodeDone = (u8 *) 0x70000C80;    // in the scratchpad; one byte for each node of the hierarchy
// a box is cut into 8, up to three times. start is the number of the first node of each level
static sOBBHierLevel gOBBHier[4] = {
    { 0, { 0 }, { 0.0f, 0.0f, 0.0f } },
    { 1, { 0 }, { 0.0f, 0.0f, 0.0f } },
    { 9, { 0 }, { 0.0f, 0.0f, 0.0f } },
    { 73, { 0 }, { 0.0f, 0.0f, 0.0f } }
};
static u32 gOHMaxDepth;
static sVec3 *gpaOHIntPts;
static u32 *gpNumOHIntPts;
static sColTri *gpTAOHTri;
static sColTri **gapTAOHIntTris;
static f32 gTAOHRadiusSq;
static sColOBB *gpOHBox;
// what the triangle covers on each axis: 0 to 8 are those of gTAOHTExOA, 9 to 11 those of the box
static f32 gTAOHTriProjMin[12];
static f32 gTAOHTriProjMax[12];
static sVec3 gTAOHTExOA[9];    // the triangle's edges x the axes of the box

/*
================
_Col_ProjectTriOnAxis

What a triangle covers on an axis
================
*/
static inline void _Col_ProjectTriOnAxis(sVec3 *n, sVec3 *pTri, f32 *fMin, f32 *fMax)
{
    f32 nx;
    f32 ny;
    f32 nz;
    f32 t1x;
    f32 t1y;
    f32 t1z;
    f32 t2x;
    f32 t2y;
    f32 t2z;
    f32 t3x;
    f32 t3y;
    f32 t3z;

    nx = n->x;
    ny = n->y;
    nz = n->z;
    t1x = pTri->x;
    t1y = pTri->y;
    t1z = pTri->z;
    pTri++;
    t2x = pTri->x;
    t2y = pTri->y;
    t2z = pTri->z;
    pTri++;
    t3x = pTri->x;
    t3y = pTri->y;
    t3z = pTri->z;

    t1x *= nx;
    t2x *= nx;
    t3x *= nx;

    t1y *= ny;
    t2y *= ny;
    t3y *= ny;

    t1z *= nz;
    t2z *= nz;
    t3z *= nz;

    t1x = t1x + t1y + t1z;
    t2x = t2x + t2y + t2z;
    t3x = t3x + t3y + t3z;
    nx = MAXF(t1x, t2x);
    ny = MINF(t1x, t2x);
    nx = MAXF(nx, t3x);
    ny = MINF(ny, t3x);

    *fMax = nx;
    *fMin = ny;
}

/*
================
_Col_ProjectTriOnPrincipalAxis

What a triangle covers on the axis x, y or z (i 0, 1 or 2)
================
*/
static inline void _Col_ProjectTriOnPrincipalAxis(u32 i, sVec3 *pTri, f32 *fMin, f32 *fMax)
{
    f32 a;

    *fMax = *fMin = ((f32 *) pTri)[i];

    a = ((f32 *) pTri)[i + 3];
    if (a < *fMin) {
        *fMin = a;
    } else if (a > *fMax) {
        *fMax = a;
    }
    a = ((f32 *) pTri)[i + 6];
    if (a < *fMin) {
        *fMin = a;
    } else if (a > *fMax) {
        *fMax = a;
    }
}

/*
================
_Col_ProjectQuadOnPrincipalPlane

The corners of a quad on one of the planes of the coordinate system. a0 and a1 are its axes
================
*/
static inline void _Col_ProjectQuadOnPrincipalPlane(sVec3 *pQuadVerts3D, u32 a0, u32 a1, sVec2 *pQuadVerts2D)
{
    f32 *pQuadVerts;

    pQuadVerts = (f32 *) pQuadVerts3D;

    pQuadVerts2D->x = pQuadVerts[a0];
    pQuadVerts2D->y = pQuadVerts[a1];

    pQuadVerts += 3;
    pQuadVerts2D++;

    pQuadVerts2D->x = pQuadVerts[a0];
    pQuadVerts2D->y = pQuadVerts[a1];

    pQuadVerts += 3;
    pQuadVerts2D++;

    pQuadVerts2D->x = pQuadVerts[a0];
    pQuadVerts2D->y = pQuadVerts[a1];

    pQuadVerts += 3;
    pQuadVerts2D++;

    pQuadVerts2D->x = pQuadVerts[a0];
    pQuadVerts2D->y = pQuadVerts[a1];
}

/*
================
_Col_ProjectQuadOnAxis

What a quad covers on an axis
================
*/
static inline void _Col_ProjectQuadOnAxis(sVec3 *n, sVec3 *pQuad, f32 *fMin, f32 *fMax)
{
    f32 dp;

    *fMax = *fMin = Vec3_Dot(n, &pQuad[0]);

    dp = Vec3_Dot(n, &pQuad[1]);
    if (dp < *fMin) {
        *fMin = dp;
    } else if (dp > *fMax) {
        *fMax = dp;
    }
    dp = Vec3_Dot(n, &pQuad[2]);
    if (dp < *fMin) {
        *fMin = dp;
    } else if (dp > *fMax) {
        *fMax = dp;
    }
    dp = Vec3_Dot(n, &pQuad[3]);
    if (dp < *fMin) {
        *fMin = dp;
    } else if (dp > *fMax) {
        *fMax = dp;
    }
}

/*
================
_Col_ProjectQuadOnPrincipalAxis

What a quad covers on the axis x, y or z (i 0, 1 or 2)
================
*/
static inline void _Col_ProjectQuadOnPrincipalAxis(u32 i, sVec3 *pQuad, f32 *fMin, f32 *fMax)
{
    f32 a;

    *fMax = *fMin = ((f32 *) pQuad)[i];

    a = ((f32 *) pQuad)[i + 3];
    if (a < *fMin) {
        *fMin = a;
    } else if (a > *fMax) {
        *fMax = a;
    }
    a = ((f32 *) pQuad)[i + 6];
    if (a < *fMin) {
        *fMin = a;
    } else if (a > *fMax) {
        *fMax = a;
    }
    a = ((f32 *) pQuad)[i + 9];
    if (a < *fMin) {
        *fMin = a;
    } else if (a > *fMax) {
        *fMax = a;
    }
}

/*
================
_Col_ProjectAABBOnAxis

What an upright box covers on an axis
================
*/
static inline void _Col_ProjectAABBOnAxis(sVec3 *n, sColAABB *pBox, f32 *fMin, f32 *fMax)
{
    f32 c;
    f32 h;

    c = Vec3_Dot(n, &pBox->pos);
    h = pBox->h.x * Math_Fabs(n->x) + pBox->h.y * Math_Fabs(n->y) + pBox->h.z * Math_Fabs(n->z);
    *fMin = c - h;
    *fMax = c + h;
}

/*
================
_Col_ProjectOBBOnAxis

What a turned box covers on an axis
================
*/
static inline void _Col_ProjectOBBOnAxis(sVec3 *n, sColOBB *pBox, f32 *fMin, f32 *fMax)
{
    f32 nx;
    f32 ny;
    f32 nz;
    f32 px;
    f32 py;
    f32 pz;
    f32 aXx;
    f32 aXy;
    f32 aXz;
    f32 aYx;
    f32 aYy;
    f32 aYz;
    f32 aZx;
    f32 aZy;
    f32 aZz;
    f32 hx;
    f32 hy;
    f32 hz;

    nx = n->x;
    ny = n->y;
    nz = n->z;
    px = pBox->pos.x;
    py = pBox->pos.y;
    pz = pBox->pos.z;
    hx = pBox->h.x;
    hy = pBox->h.y;
    hz = pBox->h.z;

    aXx = pBox->axes.Xx;
    aXy = pBox->axes.Xy;
    aXz = pBox->axes.Xz;
    aYx = pBox->axes.Yx;
    aYy = pBox->axes.Yy;
    aYz = pBox->axes.Yz;
    aZx = pBox->axes.Zx;
    aZy = pBox->axes.Zy;
    aZz = pBox->axes.Zz;

    px *= nx;
    aXx *= nx;
    aYx *= nx;
    aZx *= nx;

    py *= ny;
    aXy *= ny;
    aYy *= ny;
    aZy *= ny;

    pz *= nz;
    aXz *= nz;
    aYz *= nz;
    aZz *= nz;

    px = px + py + pz;
    aXx = aXx + aXy + aXz;
    aYx = aYx + aYy + aYz;
    aZx = aZx + aZy + aZz;

    aXx = fabsf(aXx);
    aYx = fabsf(aYx);
    aZx = fabsf(aZx);

    hx *= aXx;
    hy *= aYx;
    hz *= aZx;

    hx = hx + hy + hz;

    *fMin = px - hx;
    *fMax = px + hx;
}

/*
================
_Col_ComputeTriInterval

The part of the line between two planes that lies in a triangle, from t0 to t1. v is where the corners are along the line, d how far
they are from the other plane, and d01 and d02 are d[0] * d[1] and d[0] * d[2]
================
*/
static inline void _Col_ComputeTriInterval(f32 *v, f32 *d, f32 d01, f32 d02, f32 *t0, f32 *t1)
{
    f32 t;

    if (d01 > 0.0f) {
        *t0 = (v[0] * d[2] - v[2] * d[0]) / (d[2] - d[0]);
        t = (v[1] * d[2] - v[2] * d[1]) / (d[2] - d[1]);
    } else {
        if (d02 > 0.0f) {
            *t0 = (v[0] * d[1] - v[1] * d[0]) / (d[1] - d[0]);
            t = (v[1] * d[2] - v[2] * d[1]) / (d[2] - d[1]);
        } else {
            if (d[1] * d[2] > 0.0f || d[0] != 0.0f) {
                *t0 = (v[0] * d[1] - v[1] * d[0]) / (d[1] - d[0]);
                t = (v[0] * d[2] - v[2] * d[0]) / (d[2] - d[0]);
            } else {
                if (d[1] != 0.0f) {
                    *t0 = (v[0] * d[1] - v[1] * d[0]) / (d[1] - d[0]);
                    t = (v[1] * d[2] - v[2] * d[1]) / (d[2] - d[1]);
                } else {
                    if (d[2] != 0.0f) {
                        *t0 = (v[0] * d[2] - v[2] * d[0]) / (d[2] - d[0]);
                        t = (v[1] * d[2] - v[2] * d[1]) / (d[2] - d[1]);
                    }
                }
            }
        }
    }
    if (t > *t0) {
        *t1 = t;
    } else {
        *t1 = *t0;
        *t0 = t;
    }
}

/*
================
_Col_SetupOBBHier

Sets how often a box is halved along each of its axes
================
*/
static inline void _Col_SetupOBBHier(u32 depthX, u32 depthY, u32 depthZ)
{
    u32 i;

    gOHMaxDepth = depthX;
    if (depthY > gOHMaxDepth) {
        gOHMaxDepth = depthY;
    }
    if (gOHMaxDepth < depthZ) {
        gOHMaxDepth = depthZ;
    }
    for (i = 0; i < depthX; i++) {
        gOBBHier[i].numDiv[0] = 1;
        gOBBHier[i].posOffset.x = 0.5f;
    }
    for (; i < 4; i++) {
        gOBBHier[i].numDiv[0] = 0;
        gOBBHier[i].posOffset.x = 0.0f;
    }

    for (i = 0; i < depthY; i++) {
        gOBBHier[i].numDiv[1] = 1;
        gOBBHier[i].posOffset.y = 0.5f;
    }
    for (; i < 4; i++) {
        gOBBHier[i].numDiv[1] = 0;
        gOBBHier[i].posOffset.y = 0.0f;
    }

    for (i = 0; i < depthZ; i++) {
        gOBBHier[i].numDiv[2] = 1;
        gOBBHier[i].posOffset.z = 0.5f;
    }
    for (; i < 4; i++) {
        gOBBHier[i].numDiv[2] = 0;
        gOBBHier[i].posOffset.z = 0.0f;
    }
}

/*
================
Col_LineSeg2DIntersect

Whether two lines cross. a and b are their directions, and c goes from the start of the one to that of the other
================
*/
bool Col_LineSeg2DIntersect(sVec2 *a, sVec2 *b, sVec2 *c)
{
    f32 n;
    f32 d;

    d = a->y * b->x - a->x * b->y;

    if (d > 0.0f) {
        n = b->y * c->x - b->x * c->y;
        if (n < 0.0f || n > d) {
            return false;
        }
        n = a->x * c->y - a->y * c->x;
        if (n < 0.0f || n > d) {
            return false;
        }
    } else {
        n = b->y * c->x - b->x * c->y;
        if (n > 0.0f || n < d) {
            return false;
        }
        n = a->x * c->y - a->y * c->x;
        if (n > 0.0f || n < d) {
            return false;
        }
    }
    return true;
}

/*
================
Col_PtInTri2D

Whether a point is in a triangle on a plane
================
*/
bool Col_PtInTri2D(sVec2 *pPt, sVec2 *pTri)
{
    f32 vx;
    f32 e10x;
    f32 e20x;
    f32 e21x;
    f32 vy;
    f32 e10y;
    f32 e20y;
    f32 e21y;
    f32 v10x20;

    vx = pPt->x - pTri[0].x;
    vy = pPt->y - pTri[0].y;

    e10x = pTri[1].x - pTri[0].x;
    e10y = pTri[1].y - pTri[0].y;

    e20x = pTri[2].x - pTri[0].x;
    e20y = pTri[2].y - pTri[0].y;

    v10x20 = e10x * e20y - e20x * e10y;

    if ((vx * e10y - e10x * vy) * v10x20 > 0.0f) {
        return false;
    }
    if ((vx * e20y - e20x * vy) * v10x20 < 0.0f) {
        return false;
    }
    vx = pPt->x - pTri[1].x;
    vy = pPt->y - pTri[1].y;

    e21x = pTri[2].x - pTri[1].x;
    e21y = pTri[2].y - pTri[1].y;

    if ((vx * e21y - e21x * vy) * (e21x * e10y - e10x * e21y) < 0.0f) {
        return false;
    }

    return true;
}

/*
================
Col_XYInTri2D

Col_PtInTri2D with the point as two numbers
================
*/
bool Col_XYInTri2D(f32 x, f32 y, sVec2 *pTri)
{
    f32 vx;
    f32 e10x;
    f32 e20x;
    f32 e21x;
    f32 vy;
    f32 e10y;
    f32 e20y;
    f32 e21y;
    f32 v10x20;

    vx = x - pTri[0].x;
    vy = y - pTri[0].y;

    e10x = pTri[1].x - pTri[0].x;
    e10y = pTri[1].y - pTri[0].y;

    e20x = pTri[2].x - pTri[0].x;
    e20y = pTri[2].y - pTri[0].y;

    v10x20 = e10x * e20y - e20x * e10y;

    if ((vx * e10y - e10x * vy) * v10x20 > 0.0f) {
        return false;
    }
    if ((vx * e20y - e20x * vy) * v10x20 < 0.0f) {
        return false;
    }
    vx = x - pTri[1].x;
    vy = y - pTri[1].y;

    e21x = pTri[2].x - pTri[1].x;
    e21y = pTri[2].y - pTri[1].y;

    if ((vx * e21y - e21x * vy) * (e21x * e10y - e10x * e21y) < 0.0f) {
        return false;
    }
    return true;
}

/*
================
Col_PtInQuad2D

Whether a point is in a quad on a plane
================
*/
bool Col_PtInQuad2D(sVec2 *pPt, sVec2 *pQuad)
{
    sVec2 v;
    sVec2 e10;
    sVec2 e30;
    sVec2 e12;
    sVec2 e32;
    f32 v10x30;
    f32 v12x32;

    v.x = pPt->x - pQuad[0].x;
    v.y = pPt->y - pQuad[0].y;

    e10.x = pQuad[1].x - pQuad[0].x;
    e10.y = pQuad[1].y - pQuad[0].y;

    e30.x = pQuad[3].x - pQuad[0].x;
    e30.y = pQuad[3].y - pQuad[0].y;

    v10x30 = e10.x * e30.y - e30.x * e10.y;

    if ((v.x * e10.y - e10.x * v.y) * v10x30 > 0.0f) {
        return false;
    }
    if ((v.x * e30.y - e30.x * v.y) * v10x30 < 0.0f) {
        return false;
    }
    v.x = pPt->x - pQuad[2].x;
    v.y = pPt->y - pQuad[2].y;

    e12.x = pQuad[1].x - pQuad[2].x;
    e12.y = pQuad[1].y - pQuad[2].y;

    e32.x = pQuad[3].x - pQuad[2].x;
    e32.y = pQuad[3].y - pQuad[2].y;

    v12x32 = e12.x * e32.y - e32.x * e12.y;

    if ((v.x * e12.y - e12.x * v.y) * v12x32 > 0.0f) {
        return false;
    }
    if ((v.x * e32.y - e32.x * v.y) * v12x32 < 0.0f) {
        return false;
    }
    return true;
}

/*
================
Col_LineSegTri2DIntersect

Whether a line touches a triangle on a plane, or lies in it
================
*/
bool Col_LineSegTri2DIntersect(sVec2 *pLineSeg, sVec2 *pTri)
{
    u32 i;
    u32 k;
    sVec2 a;
    sVec2 b;
    sVec2 c;

    Vec2_Sub(&a, &pLineSeg[1], &pLineSeg[0]);

    k = 2;
    for (i = 0; i < 3; i++) {
        Vec2_Sub(&b, &pTri[k], &pTri[i]);
        Vec2_Sub(&c, &pLineSeg[0], &pTri[k]);

        if (Col_LineSeg2DIntersect(&a, &b, &c)) {
            return true;
        }
        k = i;
    }

    if (Col_PtInTri2D(pLineSeg, pTri)) {
        return true;
    }
    return false;
}

/*
================
Col_LineSegQuad2DIntersect

Whether a line touches a quad on a plane, or lies in it
================
*/
bool Col_LineSegQuad2DIntersect(sVec2 *pLineSeg, sVec2 *pQuad)
{
    u32 i;
    u32 k;
    sVec2 a;
    sVec2 b;
    sVec2 c;

    Vec2_Sub(&a, &pLineSeg[1], &pLineSeg[0]);

    k = 3;
    for (i = 0; i < 4; i++) {
        Vec2_Sub(&b, &pQuad[k], &pQuad[i]);
        Vec2_Sub(&c, &pLineSeg[0], &pQuad[k]);

        if (Col_LineSeg2DIntersect(&a, &b, &c)) {
            return true;
        }
        k = i;
    }

    if (Col_PtInQuad2D(pLineSeg, pQuad)) {
        return true;
    }
    return false;
}

/*
================
Col_PtInTriProjection

Whether a point is in a triangle when both are projected on the plane that the triangle faces most
================
*/
bool Col_PtInTriProjection(sVec3 *pPt, sColTri *pTri)
{
    sVec2 v[3];
    u32 a0;
    u32 a1;
    u32 a2;
    f32 x;
    f32 y;

    Col_GetNormPrincipalPlane(&pTri->n, &a0, &a1, &a2);
    Col_ProjectTriOnPrincipalPlane(pTri->v, a0, a1, v);

    x = ((f32 *) pPt)[a0];
    y = ((f32 *) pPt)[a1];

    return Col_XYInTri2D(x, y, v);
}

/*
================
Col_PtInTri

Whether a point is in a triangle
================
*/
bool Col_PtInTri(sVec3 *pPt, sColTri *pTri)
{
    if (Math_Fabs(Vec3_Dot(pPt, &pTri->n) + pTri->d) > 0.001f) {
        return false;
    }
    return Col_PtInTriProjection(pPt, pTri);
}

/*
================
Col_PtInQuadProjection

Whether a point is in a quad when both are projected on the plane that the quad faces most
================
*/
bool Col_PtInQuadProjection(sVec3 *pPt, sColQuad *pQuad)
{
    sVec2 p;
    sVec2 v[4];
    u32 a0;
    u32 a1;
    u32 a2;

    Col_GetNormPrincipalPlane(&pQuad->n, &a0, &a1, &a2);
    _Col_ProjectQuadOnPrincipalPlane(pQuad->v, a0, a1, v);

    p.x = ((f32 *) pPt)[a0];
    p.y = ((f32 *) pPt)[a1];

    return Col_PtInQuad2D(&p, v);
}

/*
================
Col_PtInQuad

Whether a point is in a quad
================
*/
bool Col_PtInQuad(sVec3 *pPt, sColQuad *pQuad)
{
    if (Math_Fabs(Vec3_Dot(pPt, &pQuad->n) + pQuad->d) > 0.001f) {
        return false;
    }
    return Col_PtInQuadProjection(pPt, pQuad);
}

/*
================
Col_PtInAABB

Whether a point is in an upright box
================
*/
bool Col_PtInAABB(sVec3 *pPt, sColAABB *pBox)
{
    sVec3 v;

    Vec3_Sub(&v, pPt, &pBox->pos);

    return Math_Fabs(v.x) <= pBox->h.x && Math_Fabs(v.y) <= pBox->h.y && Math_Fabs(v.z) <= pBox->h.z;
}

/*
================
Col_PtInOBB

Whether a point is in a turned box
================
*/
bool Col_PtInOBB(sVec3 *pPt, sColOBB *pBox)
{
    sVec3 v;

    Vec3_Sub(&v, pPt, &pBox->pos);

    return Math_Fabs(Vec3_Dot(&v, (sVec3 *) &pBox->axes.Xx)) <= pBox->h.x
            && Math_Fabs(Vec3_Dot(&v, (sVec3 *) &pBox->axes.Yx)) <= pBox->h.y
            && Math_Fabs(Vec3_Dot(&v, (sVec3 *) &pBox->axes.Zx)) <= pBox->h.z;
}

/*
================
Col_PtInSphere

Whether a point is in a sphere
================
*/
bool Col_PtInSphere(sVec3 *pPt, sColSphere *pSphere)
{
    sVec3 v;

    Vec3_Sub(&v, pPt, &pSphere->pos);

    return Vec3_Dot(&v, &v) <= pSphere->r * pSphere->r;
}

/*
================
Col_PtInCylinder

Whether a point is in a cylinder, which starts at pos and goes along its z axis
================
*/
bool Col_PtInCylinder(sVec3 *pPt, sColCylinder *pCyl)
{
    sVec3 v;
    f32 c;
    f32 d;

    Vec3_Sub(&v, pPt, &pCyl->pos);
    d = Vec3_Dot(&v, (sVec3 *) &pCyl->axes.Zx);

    if (d < 0.0f || d > pCyl->h) {
        return false;
    }

    c = Vec3_Dot(&v, (sVec3 *) &pCyl->axes.Xx);
    d = Vec3_Dot(&v, (sVec3 *) &pCyl->axes.Yx);

    return c * c + d * d <= pCyl->r * pCyl->r;
}

/*
================
Col_Tri2DIntersect

Whether two triangles on a plane touch
================
*/
bool Col_Tri2DIntersect(sVec2 *pTri0, sVec2 *pTri1)
{
    u32 i;
    u32 j;
    u32 k;
    u32 l;
    sVec2 a;
    sVec2 b[3];
    sVec2 c;

    l = 2;
    for (j = 0; j < 3; j++) {
        Vec2_Sub(&b[j], &pTri1[l], &pTri1[j]);
        l = j;
    }

    k = 2;
    for (i = 0; i < 3; i++) {
        Vec2_Sub(&a, &pTri0[i], &pTri0[k]);

        l = 2;
        for (j = 0; j < 3; j++) {
            Vec2_Sub(&c, &pTri0[k], &pTri1[l]);

            if (Col_LineSeg2DIntersect(&a, &b[j], &c)) {
                return true;
            }
            l = j;
        }

        k = i;
    }

    if (Col_PtInTri2D(pTri0, pTri1)) {
        return true;
    }
    if (Col_PtInTri2D(pTri1, pTri0)) {
        return true;
    }
    return false;
}

/*
================
Col_TriIntersect

Whether two triangles touch. Each must have corners on both sides of the other's plane, and on the line where the planes meet they
must overlap
================
*/
bool Col_TriIntersect(sColTri *pTri0, sColTri *pTri1)
{
    u32 i;
    u32 index;
    f32 du[3];
    f32 dv[3];
    f32 du01;
    f32 du02;
    f32 dv01;
    f32 dv02;
    f32 v[3];
    f32 tu0;
    f32 tu1;
    f32 tv0;
    f32 tv1;
    sVec3 d;

    for (i = 0; i < 3; i++) {
        du[i] = Vec3_Dot(&pTri1->n, &pTri0->v[i]) + pTri1->d;
        if (Math_Fabs(du[i]) <= 0.001f) {
            du[i] = 0.0f;
        }
    }
    du01 = du[0] * du[1];
    du02 = du[0] * du[2];

    if (du01 > 0.0f && du02 > 0.0f) {
        return false;
    }
    for (i = 0; i < 3; i++) {
        dv[i] = Vec3_Dot(&pTri0->n, &pTri1->v[i]) + pTri0->d;
        if (Math_Fabs(dv[i]) <= 0.001f) {
            dv[i] = 0.0f;
        }
    }
    dv01 = dv[0] * dv[1];
    dv02 = dv[0] * dv[2];

    if (dv01 > 0.0f && dv02 > 0.0f) {
        return false;
    }

    if (Vec3_Dot((sVec3 *) du, (sVec3 *) du) <= 0.001f) {
        u32 a0;
        u32 a1;
        u32 a2;
        sVec2 tri0Proj[3];
        sVec2 tri1Proj[3];

        Col_GetNormPrincipalPlane(&pTri0->n, &a0, &a1, &a2);

        Col_ProjectTriOnPrincipalPlane(pTri0->v, a0, a1, tri0Proj);
        Col_ProjectTriOnPrincipalPlane(pTri1->v, a0, a1, tri1Proj);

        return Col_Tri2DIntersect(tri0Proj, tri1Proj);
    }

    Vec3_Cross(&d, &pTri0->n, &pTri1->n);

    d.x = Math_Fabs(d.x);
    d.y = Math_Fabs(d.y);
    d.z = Math_Fabs(d.z);

    if (d.x > d.y) {
        if (d.x > d.z) {
            index = 0;
        } else {
            index = 2;
        }
    } else if (d.y > d.z) {
        index = 1;
    } else {
        index = 2;
    }

    v[0] = ((f32 *) pTri0)[index];
    v[1] = ((f32 *) pTri0)[index + 3];
    v[2] = ((f32 *) pTri0)[index + 6];
    _Col_ComputeTriInterval(v, du, du01, du02, &tu0, &tu1);

    v[0] = ((f32 *) pTri1)[index];
    v[1] = ((f32 *) pTri1)[index + 3];
    v[2] = ((f32 *) pTri1)[index + 6];
    _Col_ComputeTriInterval(v, dv, dv01, dv02, &tv0, &tv1);

    return !(tu0 > tv1 || tu1 < tv0);
}

/*
================
Col_TriQuad2DIntersect

Whether a triangle and a quad on a plane touch
================
*/
bool Col_TriQuad2DIntersect(sVec2 *pTri, sVec2 *pQuad)
{
    u32 i;
    u32 j;
    u32 k;
    u32 l = 2;
    sVec2 a;
    sVec2 b[3];
    sVec2 c;

    for (j = 0; j < 3; j++) {
        Vec2_Sub(&b[j], &pTri[l], &pTri[j]);
        l = j;
    }

    k = 3;
    for (i = 0; i < 4; i++) {
        Vec2_Sub(&a, &pQuad[i], &pQuad[k]);

        l = 2;
        for (j = 0; j < 3; j++) {
            Vec2_Sub(&c, &pQuad[k], &pTri[l]);

            if (Col_LineSeg2DIntersect(&a, &b[j], &c)) {
                return true;
            }
            l = j;
        }

        k = i;
    }

    if (Col_PtInTri2D(pQuad, pTri)) {
        return true;
    }
    if (Col_PtInQuad2D(pTri, pQuad)) {
        return true;
    }
    return false;
}

/*
================
Col_TriQuadIntersect

Whether a triangle and a quad touch: the line on which the triangle crosses the quad's plane is tested against the quad
================
*/
bool Col_TriQuadIntersect(sColTri *pTri, sColQuad *pQuad)
{
    u32 i;
    u32 a0;
    u32 a1;
    u32 a2;
    f32 du[3];
    f32 dv[4];
    f32 du01;
    f32 du02;
    f32 dv01;
    f32 dv02;
    f32 dv03;
    sVec3 u[2];
    sVec3 v;
    sVec2 tri2D[3];
    sVec2 lineSeg2D[2];
    sVec2 quad2D[4];

    for (i = 0; i < 3; i++) {
        du[i] = Vec3_Dot(&pQuad->n, &pTri->v[i]) + pQuad->d;
        if (Math_Fabs(du[i]) <= 0.001f) {
            du[i] = 0.0f;
        }
    }
    du01 = du[0] * du[1];
    du02 = du[0] * du[2];

    if (du01 > 0.0f && du02 > 0.0f) {
        return false;
    }
    for (i = 0; i < 4; i++) {
        dv[i] = Vec3_Dot(&pTri->n, &pQuad->v[i]) + pTri->d;
        if (Math_Fabs(dv[i]) <= 0.001f) {
            dv[i] = 0.0f;
        }
    }
    dv01 = dv[0] * dv[1];
    dv02 = dv[0] * dv[2];
    dv03 = dv[0] * dv[3];

    if (dv01 > 0.0f && dv02 > 0.0f && dv03 > 0.0f) {
        return false;
    }

    if (Vec3_Dot((sVec3 *) du, (sVec3 *) du) <= 0.001f) {
        Col_GetNormPrincipalPlane(&pTri->n, &a0, &a1, &a2);
        Col_ProjectTriOnPrincipalPlane(pTri->v, a0, a1, tri2D);
        _Col_ProjectQuadOnPrincipalPlane(pQuad->v, a0, a1, quad2D);

        return Col_TriQuad2DIntersect(tri2D, quad2D);
    }

    if (du01 > 0.0f) {
        Vec3_Sub(&v, &pTri->v[2], &pTri->v[0]);
        Vec3_Scale(&v, du[0] / (du[0] - du[2]));
        Vec3_Add(&u[0], &pTri->v[0], &v);

        Vec3_Sub(&v, &pTri->v[2], &pTri->v[1]);
        Vec3_Scale(&v, du[1] / (du[1] - du[2]));
        Vec3_Add(&u[1], &pTri->v[1], &v);
    } else {
        if (du02 > 0.0f) {
            Vec3_Sub(&v, &pTri->v[1], &pTri->v[0]);
            Vec3_Scale(&v, du[0] / (du[0] - du[1]));
            Vec3_Add(&u[0], &pTri->v[0], &v);

            Vec3_Sub(&v, &pTri->v[1], &pTri->v[2]);
            Vec3_Scale(&v, du[2] / (du[2] - du[1]));
            Vec3_Add(&u[1], &pTri->v[2], &v);
        } else {
            if (du[1] * du[2] > 0.0f || du[0] != 0.0f) {
                Vec3_Sub(&v, &pTri->v[0], &pTri->v[1]);
                Vec3_Scale(&v, du[1] / (du[1] - du[0]));
                Vec3_Add(&u[0], &pTri->v[1], &v);

                Vec3_Sub(&v, &pTri->v[0], &pTri->v[2]);
                Vec3_Scale(&v, du[2] / (du[2] - du[0]));
                Vec3_Add(&u[1], &pTri->v[2], &v);
            } else {
                if (du[1] != 0.0f) {
                    Vec3_Sub(&v, &pTri->v[1], &pTri->v[0]);
                    Vec3_Scale(&v, du[0] / (du[0] - du[1]));
                    Vec3_Add(&u[0], &pTri->v[0], &v);

                    Vec3_Sub(&v, &pTri->v[1], &pTri->v[2]);
                    Vec3_Scale(&v, du[2] / (du[2] - du[1]));
                    Vec3_Add(&u[1], &pTri->v[2], &v);
                } else {
                    if (du[2] != 0.0f) {
                        Vec3_Sub(&v, &pTri->v[2], &pTri->v[0]);
                        Vec3_Scale(&v, du[0] / (du[0] - du[2]));
                        Vec3_Add(&u[0], &pTri->v[0], &v);

                        Vec3_Sub(&v, &pTri->v[2], &pTri->v[1]);
                        Vec3_Scale(&v, du[1] / (du[1] - du[2]));
                        Vec3_Add(&u[1], &pTri->v[1], &v);
                    }
                }
            }
        }
    }
    Col_GetNormPrincipalPlane(&pQuad->n, &a0, &a1, &a2);

    _Col_ProjectQuadOnPrincipalPlane(pQuad->v, a0, a1, quad2D);

    lineSeg2D[0].x = ((f32 *) &u[0])[a0];
    lineSeg2D[0].y = ((f32 *) &u[0])[a1];

    lineSeg2D[1].x = ((f32 *) &u[1])[a0];
    lineSeg2D[1].y = ((f32 *) &u[1])[a1];

    return Col_LineSegQuad2DIntersect(lineSeg2D, quad2D);
}

/*
================
Col_TriAABBIntersect

Whether a triangle and an upright box touch: they don't if there is an axis on which they are apart. Those to be tried are the
triangle's normal, the axes of the box, and the cross products of these with the edges
================
*/
bool Col_TriAABBIntersect(sColTri *pTri, sColAABB *pBox)
{
    f32 fMin0;
    f32 fMax0;
    f32 fMin1;
    f32 fMax1;
    f32 p;
    f32 h;
    u32 i;
    u32 j;
    sVec3 n;
    sVec3 axis[3] = {
        { 1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f }
    };

    fMin0 = Vec3_Dot(&pTri->n, &pTri->v[0]);
    fMax0 = fMin0;

    _Col_ProjectAABBOnAxis(&pTri->n, pBox, &fMin1, &fMax1);

    if (fMax1 < fMin0 || fMax0 < fMin1) {
        return false;
    }

    for (i = 0; i < 3; i++) {
        _Col_ProjectTriOnPrincipalAxis(i, pTri->v, &fMin0, &fMax0);

        h = ((f32 *) &pBox->h)[i];
        p = ((f32 *) &pBox->pos)[i];
        fMin1 = p - h;
        fMax1 = p + h;

        if (fMax1 < fMin0 || fMax0 < fMin1) {
            return false;
        }
    }

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            Vec3_Cross(&n, &pTri->e[i], &axis[j]);
            _Col_ProjectTriOnAxis(&n, pTri->v, &fMin0, &fMax0);
            _Col_ProjectAABBOnAxis(&n, pBox, &fMin1, &fMax1);

            if (fMax1 < fMin0 || fMax0 < fMin1) {
                return false;
            }
        }
    }
    return true;
}

/*
================
Col_TriOBBIntersect

The same for a turned box
================
*/
bool Col_TriOBBIntersect(sColTri *pTri, sColOBB *pBox)
{
    f32 fMin0;
    f32 fMax0;
    f32 fMin1;
    f32 fMax1;
    f32 dp;
    f32 *h;
    sVec3 n;
    sVec3 *pAxis;
    u32 i;
    u32 j;

    fMin0 = Vec3_Dot(&pTri->n, &pTri->v[0]);
    fMax0 = fMin0;

    _Col_ProjectOBBOnAxis(&pTri->n, pBox, &fMin1, &fMax1);

    if (fMax1 < fMin0 || fMax0 < fMin1) {
        return false;
    }

    for (i = 0; i < 3; i++) {
        pAxis = &((sVec3 *) &pBox->axes)[i];
        _Col_ProjectTriOnAxis(pAxis, pTri->v, &fMin0, &fMax0);

        h = &((f32 *) &pBox->h)[i];
        dp = Vec3_Dot(pAxis, &pBox->pos);
        fMin1 = dp - *h;
        fMax1 = dp + *h;

        if (fMax1 < fMin0 || fMax0 < fMin1) {
            return false;
        }
    }

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            pAxis = &((sVec3 *) &pBox->axes)[j];
            Vec3_Cross(&n, &pTri->e[i], pAxis);
            _Col_ProjectTriOnAxis(&n, pTri->v, &fMin0, &fMax0);
            _Col_ProjectOBBOnAxis(&n, pBox, &fMin1, &fMax1);

            if (fMax1 < fMin0 || fMax0 < fMin1) {
                return false;
            }
        }
    }
    return true;
}

/*
================
Col_TriSphereIntersect

Whether a triangle and a sphere touch: tests the plane, the corners, the edges and the inside
================
*/
bool Col_TriSphereIntersect(sColTri *pTri, sColSphere *pSphere)
{
    sVec3 v[3];
    f32 a[3];
    f32 b;
    f32 rSq;
    u32 i;

    rSq = pSphere->r * pSphere->r;

    b = Vec3_Dot(&pTri->n, &pSphere->pos) + pTri->d;
    if (b * b > rSq) {
        return false;
    }

    for (i = 0; i < 3; i++) {
        Vec3_Sub(&v[i], &pSphere->pos, &pTri->v[i]);
        a[i] = Vec3_Dot(&v[i], &v[i]);
        if (a[i] <= rSq) {
            return true;
        }
    }

    b = Vec3_Dot(&v[0], &pTri->e[0]);
    if (b > 0.0f && b <= pTri->el[0] && a[0] - b * b <= rSq) {
        return true;
    }
    b = Vec3_Dot(&v[0], &pTri->e[1]);
    if (b > 0.0f && b <= pTri->el[1] && a[0] - b * b <= rSq) {
        return true;
    }
    b = Vec3_Dot(&v[1], &pTri->e[2]);
    if (b > 0.0f && b <= pTri->el[2] && a[1] - b * b <= rSq) {
        return true;
    }

    if (Col_PtInTriProjection(&pSphere->pos, pTri)) {
        return true;
    }
    return false;
}

/*
================
Col_TriSphereIntersectReturnDistance

The same, and also gives how far the middle of the sphere is from the triangle's plane
================
*/
bool Col_TriSphereIntersectReturnDistance(sColTri *pTri, sColSphere *pSphere, f32 *pDist)
{
    sVec3 v[3];
    f32 a[3];
    f32 b;
    f32 c;
    f32 rSq = pSphere->r * pSphere->r;
    u32 i;

    c = Vec3_Dot(&pTri->n, &pSphere->pos) + pTri->d;
    if (c * c > rSq) {
        return false;
    }

    for (i = 0; i < 3; i++) {
        Vec3_Sub(&v[i], &pSphere->pos, &pTri->v[i]);
        a[i] = Vec3_Dot(&v[i], &v[i]);
        if (a[i] <= rSq) {
            *pDist = Math_Fabs(c);
            return true;
        }
    }

    b = Vec3_Dot(&v[0], &pTri->e[0]);
    if (b > 0.0f && b <= pTri->el[0] && a[0] - b * b <= rSq) {
        *pDist = Math_Fabs(c);
        return true;
    }

    b = Vec3_Dot(&v[0], &pTri->e[1]);
    if (b > 0.0f && b <= pTri->el[1] && a[0] - b * b <= rSq) {
        *pDist = Math_Fabs(c);
        return true;
    }

    b = Vec3_Dot(&v[1], &pTri->e[2]);
    if (b > 0.0f && b <= pTri->el[2] && a[1] - b * b <= rSq) {
        *pDist = Math_Fabs(c);
        return true;
    }

    if (Col_PtInTriProjection(&pSphere->pos, pTri)) {
        *pDist = Math_Fabs(c);
        return true;
    }

    return false;
}

/*
================
Col_Quad2DIntersect

Whether two quads on a plane touch
================
*/
bool Col_Quad2DIntersect(sVec2 *pQuad0, sVec2 *pQuad1)
{
    u32 i;
    u32 j;
    u32 k;
    u32 l;
    sVec2 a;
    sVec2 b[4];
    sVec2 c;

    l = 3;
    for (j = 0; j < 4; j++) {
        Vec2_Sub(&b[j], &pQuad1[l], &pQuad1[j]);
        l = j;
    }

    k = 3;
    for (i = 0; i < 4; i++) {
        Vec2_Sub(&a, &pQuad0[i], &pQuad0[k]);

        l = 3;
        for (j = 0; j < 4; j++) {
            Vec2_Sub(&c, &pQuad0[k], &pQuad1[l]);

            if (Col_LineSeg2DIntersect(&a, &b[j], &c)) {
                return true;
            }
            l = j;
        }

        k = i;
    }

    if (Col_PtInQuad2D(pQuad0, pQuad1)) {
        return true;
    }
    if (Col_PtInQuad2D(pQuad1, pQuad0)) {
        return true;
    }
    return false;
}

/*
================
Col_QuadAABBIntersect

Whether a quad and an upright box touch, see Col_TriAABBIntersect
================
*/
bool Col_QuadAABBIntersect(sColQuad *pQuad, sColAABB *pBox)
{
    f32 fMin0;
    f32 fMax0;
    f32 fMin1;
    f32 fMax1;
    f32 p;
    f32 h;
    u32 i;
    u32 j;
    sVec3 n;
    sVec3 axis[3] = {
        { 1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f }
    };

    fMin0 = Vec3_Dot(&pQuad->n, &pQuad->v[0]);
    fMax0 = fMin0;

    _Col_ProjectAABBOnAxis(&pQuad->n, pBox, &fMin1, &fMax1);

    if (fMax1 < fMin0 || fMax0 < fMin1) {
        return false;
    }

    for (i = 0; i < 3; i++) {
        _Col_ProjectQuadOnPrincipalAxis(i, pQuad->v, &fMin0, &fMax0);

        h = ((f32 *) &pBox->h)[i];
        p = ((f32 *) &pBox->pos)[i];
        fMin1 = p - h;
        fMax1 = p + h;

        if (fMax1 < fMin0 || fMax0 < fMin1) {
            return false;
        }
    }

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 3; j++) {
            Vec3_Cross(&n, &pQuad->e[i], &axis[j]);
            _Col_ProjectQuadOnAxis(&n, pQuad->v, &fMin0, &fMax0);
            _Col_ProjectAABBOnAxis(&n, pBox, &fMin1, &fMax1);

            if (fMax1 < fMin0 || fMax0 < fMin1) {
                return false;
            }
        }
    }
    return true;
}

/*
================
Col_QuadOBBIntersect

Whether a quad and a turned box touch, see Col_TriAABBIntersect
================
*/
bool Col_QuadOBBIntersect(sColQuad *pQuad, sColOBB *pBox)
{
    f32 fMin0;
    f32 fMax0;
    f32 fMin1;
    f32 fMax1;
    f32 dp;
    f32 *h;
    sVec3 n;
    sVec3 *pAxis;
    u32 i;
    u32 j;

    fMin0 = Vec3_Dot(&pQuad->n, &pQuad->v[0]);
    fMax0 = fMin0;

    _Col_ProjectOBBOnAxis(&pQuad->n, pBox, &fMin1, &fMax1);

    if (fMax1 < fMin0 || fMax0 < fMin1) {
        return false;
    }

    for (i = 0; i < 3; i++) {
        pAxis = &((sVec3 *) &pBox->axes)[i];
        _Col_ProjectQuadOnAxis(pAxis, pQuad->v, &fMin0, &fMax0);

        h = &((f32 *) &pBox->h)[i];
        dp = Vec3_Dot(pAxis, &pBox->pos);
        fMin1 = dp - *h;
        fMax1 = dp + *h;

        if (fMax1 < fMin0 || fMax0 < fMin1) {
            return false;
        }
    }

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 3; j++) {
            pAxis = &((sVec3 *) &pBox->axes)[j];
            Vec3_Cross(&n, &pQuad->e[i], pAxis);
            _Col_ProjectQuadOnAxis(&n, pQuad->v, &fMin0, &fMax0);
            _Col_ProjectOBBOnAxis(&n, pBox, &fMin1, &fMax1);

            if (fMax1 < fMin0 || fMax0 < fMin1) {
                return false;
            }
        }
    }
    return true;
}

/*
================
Col_QuadSphereIntersect

Whether a quad and a sphere touch, see Col_TriSphereIntersect
================
*/
bool Col_QuadSphereIntersect(sColQuad *pQuad, sColSphere *pSphere)
{
    sVec3 v[4];
    f32 a[4];
    f32 b;
    f32 rSq;
    u32 i;

    rSq = pSphere->r * pSphere->r;

    b = Vec3_Dot(&pQuad->n, &pSphere->pos) + pQuad->d;
    if (b * b > rSq) {
        return false;
    }

    for (i = 0; i < 4; i++) {
        Vec3_Sub(&v[i], &pSphere->pos, &pQuad->v[i]);
        a[i] = Vec3_Dot(&v[i], &v[i]);
        if (a[i] <= rSq) {
            return true;
        }
    }

    b = Vec3_Dot(&v[0], &pQuad->e[0]);
    if (b > 0.0f && b <= pQuad->el[0] && a[0] - b * b <= rSq) {
        return true;
    }
    b = Vec3_Dot(&v[0], &pQuad->e[3]);
    if (b > 0.0f && b <= pQuad->el[3] && a[0] - b * b <= rSq) {
        return true;
    }
    b = Vec3_Dot(&v[1], &pQuad->e[1]);
    if (b > 0.0f && b <= pQuad->el[1] && a[1] - b * b <= rSq) {
        return true;
    }
    b = Vec3_Dot(&v[2], &pQuad->e[2]);
    if (b > 0.0f && b <= pQuad->el[2] && a[2] - b * b <= rSq) {
        return true;
    }

    if (Col_PtInQuadProjection(&pSphere->pos, pQuad)) {
        return true;
    }
    return false;
}

/*
================
Col_AABBIntersect

Whether two upright boxes touch
================
*/
bool Col_AABBIntersect(sColAABB *pBox0, sColAABB *pBox1)
{
    if (Math_Fabs(pBox0->pos.x - pBox1->pos.x) >= pBox0->h.x + pBox1->h.x) {
        return false;
    }
    if (Math_Fabs(pBox0->pos.y - pBox1->pos.y) >= pBox0->h.y + pBox1->h.y) {
        return false;
    }
    if (Math_Fabs(pBox0->pos.z - pBox1->pos.z) >= pBox0->h.z + pBox1->h.z) {
        return false;
    }
    return true;
}

/*
================
Col_AABBOBBIntersect

Whether an upright and a turned box touch: tries the three axes of each, and the nine cross products of these
================
*/
bool Col_AABBOBBIntersect(sColAABB *pAabb, sColOBB *pObb)
{
    sVec3 t;
    sMat33 abs;

    Vec3_Sub(&t, &pObb->pos, &pAabb->pos);

    abs.Xx = Math_Fabs(pObb->axes.Xx);
    abs.Xy = Math_Fabs(pObb->axes.Xy);
    abs.Xz = Math_Fabs(pObb->axes.Xz);

    abs.Yx = Math_Fabs(pObb->axes.Yx);
    abs.Yy = Math_Fabs(pObb->axes.Yy);
    abs.Yz = Math_Fabs(pObb->axes.Yz);

    abs.Zx = Math_Fabs(pObb->axes.Zx);
    abs.Zy = Math_Fabs(pObb->axes.Zy);
    abs.Zz = Math_Fabs(pObb->axes.Zz);

    if (Math_Fabs(t.x) > pAabb->h.x + pObb->h.x * abs.Xx + pObb->h.y * abs.Yx + pObb->h.z * abs.Zx) {
        return false;
    }

    if (Math_Fabs(t.y) > pAabb->h.y + pObb->h.x * abs.Xy + pObb->h.y * abs.Yy + pObb->h.z * abs.Zy) {
        return false;
    }

    if (Math_Fabs(t.z) > pAabb->h.z + pObb->h.x * abs.Xz + pObb->h.y * abs.Yz + pObb->h.z * abs.Zz) {
        return false;
    }

    if (Math_Fabs(t.x * pObb->axes.Xx + t.y * pObb->axes.Xy + t.z * pObb->axes.Xz)
            > pObb->h.x + pAabb->h.x * abs.Xx + pAabb->h.y * abs.Xy + pAabb->h.z * abs.Xz) {
        return false;
    }

    if (Math_Fabs(t.x * pObb->axes.Yx + t.y * pObb->axes.Yy + t.z * pObb->axes.Yz)
            > pObb->h.y + pAabb->h.x * abs.Yx + pAabb->h.y * abs.Yy + pAabb->h.z * abs.Yz) {
        return false;
    }

    if (Math_Fabs(t.x * pObb->axes.Zx + t.y * pObb->axes.Zy + t.z * pObb->axes.Zz)
            > pObb->h.z + pAabb->h.x * abs.Zx + pAabb->h.y * abs.Zy + pAabb->h.z * abs.Zz) {
        return false;
    }

    if (Math_Fabs(t.z * pObb->axes.Xy - t.y * pObb->axes.Xz)
            > pAabb->h.y * abs.Xz + pAabb->h.z * abs.Xy + pObb->h.y * abs.Zx + pObb->h.z * abs.Yx) {
        return false;
    }

    if (Math_Fabs(t.z * pObb->axes.Yy - t.y * pObb->axes.Yz)
            > pAabb->h.y * abs.Yz + pAabb->h.z * abs.Yy + pObb->h.x * abs.Zx + pObb->h.z * abs.Xx) {
        return false;
    }

    if (Math_Fabs(t.z * pObb->axes.Zy - t.y * pObb->axes.Zz)
            > pAabb->h.y * abs.Zz + pAabb->h.z * abs.Zy + pObb->h.x * abs.Yx + pObb->h.y * abs.Xx) {
        return false;
    }

    if (Math_Fabs(t.x * pObb->axes.Xz - t.z * pObb->axes.Xx)
            > pAabb->h.x * abs.Xz + pAabb->h.z * abs.Xx + pObb->h.y * abs.Zy + pObb->h.z * abs.Yy) {
        return false;
    }

    if (Math_Fabs(t.x * pObb->axes.Yz - t.z * pObb->axes.Yx)
            > pAabb->h.x * abs.Yz + pAabb->h.z * abs.Yx + pObb->h.x * abs.Zy + pObb->h.z * abs.Xy) {
        return false;
    }

    if (Math_Fabs(t.x * pObb->axes.Zz - t.z * pObb->axes.Zx)
            > pAabb->h.x * abs.Zz + pAabb->h.z * abs.Zx + pObb->h.x * abs.Yy + pObb->h.y * abs.Xy) {
        return false;
    }

    if (Math_Fabs(t.y * pObb->axes.Xx - t.x * pObb->axes.Xy)
            > pAabb->h.x * abs.Xy + pAabb->h.y * abs.Xx + pObb->h.y * abs.Zz + pObb->h.z * abs.Yz) {
        return false;
    }

    if (Math_Fabs(t.y * pObb->axes.Yx - t.x * pObb->axes.Yy)
            > pAabb->h.x * abs.Yy + pAabb->h.y * abs.Yx + pObb->h.x * abs.Zz + pObb->h.z * abs.Xz) {
        return false;
    }

    if (Math_Fabs(t.y * pObb->axes.Zx - t.x * pObb->axes.Zy)
            > pAabb->h.x * abs.Zy + pAabb->h.y * abs.Zx + pObb->h.x * abs.Yz + pObb->h.y * abs.Xz) {
        return false;
    }

    return true;
}

/*
================
Col_AABBSphereIntersect

Whether an upright box and a sphere touch
================
*/
bool Col_AABBSphereIntersect(sColAABB *pBox, sColSphere *pSphere)
{
    u32 i;
    f32 d = 0.0f;
    f32 c;
    f32 b0;
    f32 b1;
    f32 e;
    sVec3 sphereLocPos;

    sphereLocPos.x = pSphere->pos.x - pBox->pos.x;
    sphereLocPos.y = pSphere->pos.y - pBox->pos.y;
    sphereLocPos.z = pSphere->pos.z - pBox->pos.z;

    for (i = 0; i < 3; i++) {
        b1 = ((f32 *) &pBox->h)[i];
        b0 = -b1;

        c = ((f32 *) &sphereLocPos)[i];

        if (c < b0) {
            e = c - b0;
            d += e * e;
        } else {
            if (c > b1) {
                e = c - b1;
                d += e * e;
            }
        }
    }
    return pSphere->r * pSphere->r >= d;
}

/*
================
Col_OBBIntersect

Whether two turned boxes touch. Turns the second into the space of the first, and goes on as Col_AABBOBBIntersect
================
*/
bool Col_OBBIntersect(sColOBB *pBox0, sColOBB *pBox1)
{
    sColOBB locBox1;
    sVec3 t;
    sMat33 abs;

    memcpy(&locBox1.h, &pBox1->h, sizeof(locBox1.h));

    Mat33_MulTranspRight(&locBox1.axes, &pBox1->axes, &pBox0->axes);

    Vec3_Sub(&t, &pBox1->pos, &pBox0->pos);

    locBox1.pos.x = Vec3_Dot(&t, (sVec3 *) &pBox0->axes.Xx);
    locBox1.pos.y = Vec3_Dot(&t, (sVec3 *) &pBox0->axes.Yx);
    locBox1.pos.z = Vec3_Dot(&t, (sVec3 *) &pBox0->axes.Zx);

    abs.Xx = Math_Fabs(locBox1.axes.Xx);
    abs.Xy = Math_Fabs(locBox1.axes.Xy);
    abs.Xz = Math_Fabs(locBox1.axes.Xz);

    abs.Yx = Math_Fabs(locBox1.axes.Yx);
    abs.Yy = Math_Fabs(locBox1.axes.Yy);
    abs.Yz = Math_Fabs(locBox1.axes.Yz);

    abs.Zx = Math_Fabs(locBox1.axes.Zx);
    abs.Zy = Math_Fabs(locBox1.axes.Zy);
    abs.Zz = Math_Fabs(locBox1.axes.Zz);

    if (Math_Fabs(locBox1.pos.x) > pBox0->h.x + locBox1.h.x * abs.Xx + locBox1.h.y * abs.Yx + locBox1.h.z * abs.Zx) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.y) > pBox0->h.y + locBox1.h.x * abs.Xy + locBox1.h.y * abs.Yy + locBox1.h.z * abs.Zy) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.z) > pBox0->h.z + locBox1.h.x * abs.Xz + locBox1.h.y * abs.Yz + locBox1.h.z * abs.Zz) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.x * locBox1.axes.Xx + locBox1.pos.y * locBox1.axes.Xy
            + locBox1.pos.z * locBox1.axes.Xz)
            > locBox1.h.x + pBox0->h.x * abs.Xx + pBox0->h.y * abs.Xy + pBox0->h.z * abs.Xz) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.x * locBox1.axes.Yx + locBox1.pos.y * locBox1.axes.Yy
            + locBox1.pos.z * locBox1.axes.Yz)
            > locBox1.h.y + pBox0->h.x * abs.Yx + pBox0->h.y * abs.Yy + pBox0->h.z * abs.Yz) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.x * locBox1.axes.Zx + locBox1.pos.y * locBox1.axes.Zy
            + locBox1.pos.z * locBox1.axes.Zz)
            > locBox1.h.z + pBox0->h.x * abs.Zx + pBox0->h.y * abs.Zy + pBox0->h.z * abs.Zz) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.z * locBox1.axes.Xy - locBox1.pos.y * locBox1.axes.Xz)
            > pBox0->h.y * abs.Xz + pBox0->h.z * abs.Xy + locBox1.h.y * abs.Zx + locBox1.h.z * abs.Yx) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.z * locBox1.axes.Yy - locBox1.pos.y * locBox1.axes.Yz)
            > pBox0->h.y * abs.Yz + pBox0->h.z * abs.Yy + locBox1.h.x * abs.Zx + locBox1.h.z * abs.Xx) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.z * locBox1.axes.Zy - locBox1.pos.y * locBox1.axes.Zz)
            > pBox0->h.y * abs.Zz + pBox0->h.z * abs.Zy + locBox1.h.x * abs.Yx + locBox1.h.y * abs.Xx) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.x * locBox1.axes.Xz - locBox1.pos.z * locBox1.axes.Xx)
            > pBox0->h.x * abs.Xz + pBox0->h.z * abs.Xx + locBox1.h.y * abs.Zy + locBox1.h.z * abs.Yy) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.x * locBox1.axes.Yz - locBox1.pos.z * locBox1.axes.Yx)
            > pBox0->h.x * abs.Yz + pBox0->h.z * abs.Yx + locBox1.h.x * abs.Zy + locBox1.h.z * abs.Xy) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.x * locBox1.axes.Zz - locBox1.pos.z * locBox1.axes.Zx)
            > pBox0->h.x * abs.Zz + pBox0->h.z * abs.Zx + locBox1.h.x * abs.Yy + locBox1.h.y * abs.Xy) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.y * locBox1.axes.Xx - locBox1.pos.x * locBox1.axes.Xy)
            > pBox0->h.x * abs.Xy + pBox0->h.y * abs.Xx + locBox1.h.y * abs.Zz + locBox1.h.z * abs.Yz) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.y * locBox1.axes.Yx - locBox1.pos.x * locBox1.axes.Yy)
            > pBox0->h.x * abs.Yy + pBox0->h.y * abs.Yx + locBox1.h.x * abs.Zz + locBox1.h.z * abs.Xz) {
        return false;
    }

    if (Math_Fabs(locBox1.pos.y * locBox1.axes.Zx - locBox1.pos.x * locBox1.axes.Zy)
            > pBox0->h.x * abs.Zy + pBox0->h.y * abs.Zx + locBox1.h.x * abs.Yz + locBox1.h.y * abs.Xz) {
        return false;
    }

    return true;
}

/*
================
Col_OBBSphereIntersect

Whether a turned box and a sphere touch
================
*/
bool Col_OBBSphereIntersect(sColOBB *pBox, sColSphere *pSphere)
{
    u32 i;
    f32 d = 0.0f;
    f32 c;
    f32 b0;
    f32 b1;
    f32 e;
    sVec3 v;
    sVec3 sphereLocPos;

    v.x = pSphere->pos.x - pBox->pos.x;
    v.y = pSphere->pos.y - pBox->pos.y;
    v.z = pSphere->pos.z - pBox->pos.z;

    Vec3_MulMatTransp(&sphereLocPos, &v, &pBox->axes);

    for (i = 0; i < 3; i++) {
        b1 = ((f32 *) &pBox->h)[i];
        b0 = -b1;

        c = ((f32 *) &sphereLocPos)[i];

        if (c < b0) {
            e = c - b0;
            d += e * e;
        } else {
            if (c > b1) {
                e = c - b1;
                d += e * e;
            }
        }
    }
    return pSphere->r * pSphere->r >= d;
}

/*
================
Col_RayIntersect

Where two rays come closest to each other. False if they are parallel
================
*/
bool Col_RayIntersect(sColRay *pRay0, sColRay *pRay1, f32 *t0, f32 *t1)
{
    sVec3 u;
    sVec3 v;
    sVec3 w;
    f32 d;

    Vec3_Cross(&v, &pRay0->n, &pRay1->n);
    d = Vec3_Dot(&v, &v);

    if (d <= 0.001f) {
        return false;
    }
    d = 1.0f / d;

    Vec3_Sub(&w, &pRay1->o, &pRay0->o);

    Vec3_Cross(&u, &w, &pRay1->n);
    *t0 = Vec3_Dot(&u, &v) * d;

    Vec3_Cross(&u, &w, &pRay0->n);
    *t1 = Vec3_Dot(&u, &v) * d;

    return true;
}

/*
================
Col_RayABBIntersect

Whether a ray hits an upright box, and how far from its start
================
*/
bool Col_RayABBIntersect(sColRay *pRay, sColAABB *pBox, f32 *t)
{
    f32 tMin = FLT_MIN;    // BUG: that is the smallest number above 0, so tMin is always above 0 below
    f32 tMax = FLT_MAX;
    f32 e;
    f32 f;
    f32 *h;
    sVec3 p;
    u32 i;

    Vec3_Sub(&p, &pBox->pos, &pRay->o);

    for (i = 0; i < 3; i++) {
        h = &((f32 *) &pBox->h)[i];

        e = ((f32 *) &p)[i];
        f = ((f32 *) &pRay->n)[i];

        if (Math_Fabs(f) > FLT_EPSILON) {
            f32 t1;
            f32 t2;

            f = 1.0f / f;
            t1 = (e + *h) * f;
            t2 = (e - *h) * f;

            if (t1 > t2) {
                if (t2 > tMin) {
                    tMin = t2;
                }
                if (t1 < tMax) {
                    tMax = t1;
                }
            } else {
                if (t1 > tMin) {
                    tMin = t1;
                }
                if (t2 < tMax) {
                    tMax = t2;
                }
            }
            if (tMin > tMax || tMax < 0.0f) {
                return false;
            }
            continue;
        }
        if (-e - *h > 0.0f || -e + *h < 0.0f) {
            return false;
        }
    }

    if (tMin > 0.0f) {
        *t = tMin;
    } else {
        *t = tMax;
    }
    return true;
}

/*
================
Col_RayOBBIntersect

Whether a ray hits a turned box, and how far from its start
================
*/
bool Col_RayOBBIntersect(sColRay *pRay, sColOBB *pBox, f32 *t)
{
    f32 tMin = FLT_MIN;    // BUG: that is the smallest number above 0, so tMin is always above 0 below
    f32 tMax = FLT_MAX;
    f32 e;
    f32 f;
    f32 *h;
    sVec3 p;
    sVec3 *axis;
    u32 i;

    Vec3_Sub(&p, &pBox->pos, &pRay->o);

    for (i = 0; i < 3; i++) {
        axis = &((sVec3 *) &pBox->axes)[i];
        h = &((f32 *) &pBox->h)[i];

        e = Vec3_Dot(axis, &p);
        f = Vec3_Dot(axis, &pRay->n);

        if (Math_Fabs(f) > FLT_EPSILON) {
            f32 t1;
            f32 t2;

            f = 1.0f / f;
            t1 = (e + *h) * f;
            t2 = (e - *h) * f;

            if (t1 > t2) {
                if (t2 > tMin) {
                    tMin = t2;
                }
                if (t1 < tMax) {
                    tMax = t1;
                }
            } else {
                if (t1 > tMin) {
                    tMin = t1;
                }
                if (t2 < tMax) {
                    tMax = t2;
                }
            }
            if (tMin > tMax || tMax < 0.0f) {
                return false;
            }
            continue;
        }
        if (-e - *h > 0.0f || -e + *h < 0.0f) {
            return false;
        }
    }

    if (tMin > 0.0f) {
        *t = tMin;
    } else {
        *t = tMax;
    }
    return true;
}

/*
================
Col_RayTriIntersect

Whether a ray hits a triangle, and how far from its start. That can be below 0
================
*/
bool Col_RayTriIntersect(sColRay *pRay, sColTri *pTri, f32 *t)
{
    f32 tt;
    sVec3 v;

    tt = -(pTri->d + Vec3_Dot(&pTri->n, &pRay->o)) / Vec3_Dot(&pTri->n, &pRay->n);

    v.x = pRay->o.x + tt * pRay->n.x;
    v.y = pRay->o.y + tt * pRay->n.y;
    v.z = pRay->o.z + tt * pRay->n.z;

    if (Col_PtInTriProjection(&v, pTri)) {
        *t = tt;
        return true;
    }

    return false;
}

/*
================
Col_RayQuadIntersect

Whether a ray hits a quad, and how far from its start. That can be below 0
================
*/
bool Col_RayQuadIntersect(sColRay *pRay, sColQuad *pQuad, f32 *t)
{
    f32 tt;
    sVec3 v;

    tt = -(pQuad->d + Vec3_Dot(&pQuad->n, &pRay->o)) / Vec3_Dot(&pQuad->n, &pRay->n);

    v.x = pRay->o.x + tt * pRay->n.x;
    v.y = pRay->o.y + tt * pRay->n.y;
    v.z = pRay->o.z + tt * pRay->n.z;

    if (Col_PtInQuad(&v, pQuad)) {
        *t = tt;
        return true;
    }

    return false;
}

/*
================
Col_RaySphereIntersect

Whether a ray hits a sphere, and how far from its start. That can be below 0
================
*/
bool Col_RaySphereIntersect(sColRay *pRay, sColSphere *pSphere, f32 *t)
{
    sVec3 v;
    f32 a;
    f32 b;
    f32 rSq = pSphere->r * pSphere->r;
    f32 tt;

    Vec3_Sub(&v, &pSphere->pos, &pRay->o);
    a = Vec3_Dot(&v, &v);
    b = Vec3_Dot(&v, &pRay->n);

    tt = rSq - (a - b * b);
    if (tt < 0.0f) {
        return false;
    }
    *t = b - Math_Sqrt(tt);
    return true;
}

/*
================
Col_RayCylinderIntersect

Whether a ray hits a cylinder, and how far from its start
================
*/
bool Col_RayCylinderIntersect(sColRay *pRay, sColCylinder *pCyl, f32 *t)
{
    sVec3 rayStart;
    sVec3 rayN;
    sVec3 v;
    f32 a;
    f32 b;
    f32 c;
    f32 rSq;
    f32 s3;
    f32 s4;
    f32 tt;

    Vec3_Sub(&v, &pRay->o, &pCyl->pos);
    Vec3_MulMatTransp(&rayStart, &v, &pCyl->axes);
    Vec3_MulMatTransp(&rayN, &pRay->n, &pCyl->axes);

    rSq = pCyl->r * pCyl->r;

    if (Math_Fabs(rayN.z) <= 0.001f) {
        if (rayStart.z < 0.0f || rayStart.z > pCyl->h) {
            return false;
        }

        a = rayStart.x * rayStart.x + rayStart.y * rayStart.y;
        b = -rayStart.x * rayN.x - rayStart.y * rayN.y;

        if (a <= rSq) {
            tt = rSq - (a - b * b);
        } else {
            if (b < 0.0f) {
                return false;
            }

            tt = rSq - (a - b * b);
            if (tt < 0.0f) {
                return false;
            }
        }
        *t = b - Math_Sqrt(tt);
        return true;
    }

    if (rayN.z > 0.0f) {
        s3 = -rayStart.z / rayN.z;
        s4 = (pCyl->h - rayStart.z) / rayN.z;
    } else {
        s4 = -rayStart.z / rayN.z;
        s3 = (pCyl->h - rayStart.z) / rayN.z;
    }

    if (s4 < 0.0f) {
        return false;
    }
    b = rayN.x * rayN.x + rayN.y * rayN.y;

    if (b <= 0.001f) {
        // BUG: rayStart is meant, the start as the cylinder sees it
        if (pRay->o.x * pRay->o.x + pRay->o.y * pRay->o.y <= rSq) {
            *t = s3;
            return true;
        }

        return false;
    }

    a = -rayStart.x * rayN.x - rayStart.y * rayN.y;
    tt = a / b;
    c = (tt > s3 ? tt : s3) < s4 ? tt > s3 ? tt : s3 : s4;

    v.x = rayStart.x + c * rayN.x;
    v.y = rayStart.y + c * rayN.y;
    if (v.x * v.x + v.y * v.y > rSq) {
        return false;
    }

    a = rayStart.y * rayN.x - rayStart.x * rayN.y;

    b = Math_Sqrt(rSq - a * a / b) / Math_Sqrt(b);

    *t = tt - b > s3 ? tt - b : s3;

    return true;
}

/*
================
Col_FrustumAABBIntersectFuzzy

Whether the camera sees an upright box: goes by the six planes, so it takes some boxes near the corners for visible that aren't
================
*/
eFrustumColResult Col_FrustumAABBIntersectFuzzy(sColFrustum *pFrustum, sColAABB *pBox)
{
    u32 i;
    sVec3 v;
    sVec3 h;
    bool bIntersecting;

    bIntersecting = false;

    for (i = 0; i < 6; i++) {
        sVec3 *n = &pFrustum->plane[i].n;

        if (n->x >= 0.0f) {
            h.x = -pBox->h.x;
        } else {
            h.x = pBox->h.x;
        }
        if (n->y >= 0.0f) {
            h.y = -pBox->h.y;
        } else {
            h.y = pBox->h.y;
        }
        if (n->z >= 0.0f) {
            h.z = -pBox->h.z;
        } else {
            h.z = pBox->h.z;
        }

        Vec3_Add(&v, &pBox->pos, &h);
        if (Vec3_Dot(&v, n) + pFrustum->plane[i].d > 0.0f) {
            return FRUS_COL_OUTSIDE;
        }

        Vec3_Sub(&v, &pBox->pos, &h);
        if (Vec3_Dot(&v, n) + pFrustum->plane[i].d > 0.0f) {
            bIntersecting = true;
        }
    }
    return bIntersecting ? FRUS_COL_INTERSECTING : FRUS_COL_INSIDE;
}

/*
================
Col_FrustumOBBIntersectFuzzy

The same for a turned box
================
*/
eFrustumColResult Col_FrustumOBBIntersectFuzzy(sColFrustum *pFrustum, sColOBB *pBox)
{
    u32 i;
    sVec3 v;
    f32 dp;
    f32 h;
    bool bIntersecting;

    bIntersecting = false;

    for (i = 0; i < 6; i++) {
        sVec3 *n = &pFrustum->plane[i].n;

        dp = Vec3_Dot(n, (sVec3 *) &pBox->axes.Xx);
        if (dp >= 0.0f) {
            h = pBox->h.x * dp;
        } else {
            h = -pBox->h.x * dp;
        }
        dp = Vec3_Dot(n, (sVec3 *) &pBox->axes.Yx);
        if (dp >= 0.0f) {
            h += pBox->h.y * dp;
        } else {
            h -= pBox->h.y * dp;
        }
        dp = Vec3_Dot(n, (sVec3 *) &pBox->axes.Zx);
        if (dp >= 0.0f) {
            h += pBox->h.z * dp;
        } else {
            h -= pBox->h.z * dp;
        }

        v.x = pBox->pos.x - h * n->x;
        v.y = pBox->pos.y - h * n->y;
        v.z = pBox->pos.z - h * n->z;
        if (Vec3_Dot(&v, n) + pFrustum->plane[i].d > 0.0f) {
            return FRUS_COL_OUTSIDE;
        }

        v.x = pBox->pos.x + h * n->x;
        v.y = pBox->pos.y + h * n->y;
        v.z = pBox->pos.z + h * n->z;
        if (Vec3_Dot(&v, n) + pFrustum->plane[i].d > 0.0f) {
            bIntersecting = true;
        }
    }
    return bIntersecting ? FRUS_COL_INTERSECTING : FRUS_COL_INSIDE;
}

/*
================
Col_FrustumOBBPartsIntersectFuzzy

The same for a turned box that is given by its parts
================
*/
eFrustumColResult Col_FrustumOBBPartsIntersectFuzzy(sColFrustum *pFrustum, sVec3 *pOBB_pos, sMat33 *pOBB_axes, sVec3 *pOBB_h)
{
    u32 i;
    sVec3 v;
    f32 dp;
    f32 h;
    bool bIntersecting;

    bIntersecting = false;

    for (i = 0; i < 6; i++) {
        sVec3 *n = &pFrustum->plane[i].n;

        dp = Vec3_Dot(n, (sVec3 *) &pOBB_axes->Xx);
        if (dp >= 0.0f) {
            h = pOBB_h->x * dp;
        } else {
            h = -pOBB_h->x * dp;
        }
        dp = Vec3_Dot(n, (sVec3 *) &pOBB_axes->Yx);
        if (dp >= 0.0f) {
            h += pOBB_h->y * dp;
        } else {
            h -= pOBB_h->y * dp;
        }
        dp = Vec3_Dot(n, (sVec3 *) &pOBB_axes->Zx);
        if (dp >= 0.0f) {
            h += pOBB_h->z * dp;
        } else {
            h -= pOBB_h->z * dp;
        }

        v.x = pOBB_pos->x - h * n->x;
        v.y = pOBB_pos->y - h * n->y;
        v.z = pOBB_pos->z - h * n->z;
        if (Vec3_Dot(&v, n) + pFrustum->plane[i].d > 0.0f) {
            return FRUS_COL_OUTSIDE;
        }

        v.x = pOBB_pos->x + h * n->x;
        v.y = pOBB_pos->y + h * n->y;
        v.z = pOBB_pos->z + h * n->z;
        if (Vec3_Dot(&v, n) + pFrustum->plane[i].d > 0.0f) {
            bIntersecting = true;
        }
    }
    return bIntersecting ? FRUS_COL_INTERSECTING : FRUS_COL_INSIDE;
}

/*
================
Col_FrustumSphereIntersectFuzzy

The same for a sphere
================
*/
eFrustumColResult Col_FrustumSphereIntersectFuzzy(sColFrustum *pFrustum, sColSphere *pSphere)
{
    u32 i;
    f32 d;
    f32 rSq;
    bool bIntersecting;

    bIntersecting = false;

    rSq = pSphere->r * pSphere->r;

    for (i = 0; i < 6; i++) {
        d = Vec3_Dot(&pFrustum->plane[i].n, &pSphere->pos) + pFrustum->plane[i].d;
        if (d > pSphere->r) {
            return FRUS_COL_OUTSIDE;
        } else if (d * d <= rSq) {
            bIntersecting = true;
        }
    }
    return bIntersecting ? FRUS_COL_INTERSECTING : FRUS_COL_INSIDE;
}

/*
================
Col_SphereIntersect

Whether two spheres touch
================
*/
bool Col_SphereIntersect(sColSphere *pSphere0, sColSphere *pSphere1)
{
    sVec3 v;
    f32 rSq;

    rSq = pSphere0->r + pSphere1->r;
    rSq *= rSq;

    Vec3_Sub(&v, &pSphere0->pos, &pSphere1->pos);

    return rSq >= Vec3_Dot(&v, &v);
}

/*
================
Col_SphereCapsuleIntersect

Whether a sphere and a cylinder touch. Near the ends of the cylinder it says yes a bit too early
================
*/
bool Col_SphereCapsuleIntersect(sColSphere *pSphere, sColCylinder *pCyl)
{
    sVec3 v;
    f32 r;
    f32 c;
    f32 d;

    Vec3_Sub(&v, &pSphere->pos, &pCyl->pos);
    d = Vec3_Dot(&v, (sVec3 *) &pCyl->axes.Zx);

    if (-pSphere->r > d || pSphere->r + pCyl->h < d) {
        return false;
    }
    r = pSphere->r + pCyl->r;

    c = Vec3_Dot(&v, (sVec3 *) &pCyl->axes.Xx);
    d = Vec3_Dot(&v, (sVec3 *) &pCyl->axes.Yx);

    return c * c + d * d <= r * r;
}

/*
================
_Col_TriOBBHierIntersect

Cuts the box in pieces for as long as gpTAOHTri touches them, and notes the smallest pieces that it touches. depth is the level, and
index the number of the piece. Returns 1 when a piece is done with, so that no other triangle needs to be tested against it
================
*/
static u32 _Col_TriOBBHierIntersect(sColOBB *pBox, sVec3 *pOffset, u32 depth, u32 pos, u32 index)
{
    u32 i;
    u32 j;
    u32 k;
    sVec3 dh;
    sColOBB pChildBox;
    u32 numChildrenDone;
    f32 fmin;
    f32 fmax;
    f32 dp;
    f32 *h;
    sVec3 *pAxis;

    numChildrenDone = 0;

    if (depth == 0) {
        _Col_ProjectOBBOnAxis(&gpTAOHTri->n, pBox, &fmin, &fmax);

        if (-gpTAOHTri->d > fmax || -gpTAOHTri->d < fmin) {
            return 0;
        }

        for (i = 0; i < 3; i++) {
            j = i + 9;

            pAxis = &((sVec3 *) &pBox->axes)[i];

            _Col_ProjectTriOnAxis(pAxis, gpTAOHTri->v, &gTAOHTriProjMin[j], &gTAOHTriProjMax[j]);

            h = &((f32 *) &pBox->h)[i];
            dp = Vec3_Dot(pAxis, &pBox->pos);
            fmin = dp - *h;
            fmax = dp + *h;

            if (fmax < gTAOHTriProjMin[j] || gTAOHTriProjMax[j] < fmin) {
                return 0;
            }
        }

        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                u32 k = i * 3 + j;

                pAxis = &((sVec3 *) &pBox->axes)[j];
                Vec3_Cross(&gTAOHTExOA[k], &gpTAOHTri->e[i], pAxis);

                _Col_ProjectTriOnAxis(&gTAOHTExOA[k], gpTAOHTri->v, &gTAOHTriProjMin[k], &gTAOHTriProjMax[k]);

                _Col_ProjectOBBOnAxis(&gTAOHTExOA[k], pBox, &fmin, &fmax);

                if (fmax < gTAOHTriProjMin[k] || gTAOHTriProjMax[k] < fmin) {
                    return 0;
                }
            }
        }
    } else {
        _Col_ProjectOBBOnAxis(&gpTAOHTri->n, pBox, &fmin, &fmax);

        if (-gpTAOHTri->d > fmax || -gpTAOHTri->d < fmin) {
            return 0;
        }

        for (i = 0; i < 3; i++) {
            j = i + 9;

            pAxis = &((sVec3 *) &pBox->axes)[i];

            h = &((f32 *) &pBox->h)[i];
            dp = Vec3_Dot(pAxis, &pBox->pos);
            fmin = dp - *h;
            fmax = dp + *h;

            if (fmax < gTAOHTriProjMin[j] || gTAOHTriProjMax[j] < fmin) {
                return 0;
            }
        }

        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                u32 k = i * 3 + j;

                _Col_ProjectOBBOnAxis(&gTAOHTExOA[k], pBox, &fmin, &fmax);

                if (fmax < gTAOHTriProjMin[k] || gTAOHTriProjMax[k] < fmin) {
                    return 0;
                }
            }
        }
    }
    if (depth >= gOHMaxDepth) {
        memcpy(&gpaOHIntPts[*gpNumOHIntPts], pOffset, sizeof(gpaOHIntPts[*gpNumOHIntPts]));
        gapTAOHIntTris[*gpNumOHIntPts] = gpTAOHTri;
        (*gpNumOHIntPts)++;
        gOHNodeDone[index] = 1;
        return 1;
    }

    memcpy(&pChildBox.axes, &pBox->axes, sizeof(pChildBox.axes));

    Vec3_Mul(&dh, &pBox->h, &gOBBHier[depth].posOffset);
    Vec3_Sub(&pChildBox.h, &pBox->h, &dh);

    for (i = 0; i <= gOBBHier[depth].numDiv[2]; i++) {
        sVec3 dz;

        Vec3_ScaleCopy(&dz, (sVec3 *) &pBox->axes.Zx, dh.z);

        for (j = 0; j <= gOBBHier[depth].numDiv[1]; j++) {
            sVec3 dy;

            Vec3_ScaleCopy(&dy, (sVec3 *) &pBox->axes.Yx, dh.y);

            for (k = 0; k <= gOBBHier[depth].numDiv[0]; k++) {
                u32 childPos;
                u32 childIndex;
                sVec3 dx;
                sVec3 childOffset;

                childPos = i * 4 + j * 2 + k + pos * 8;
                childIndex = gOBBHier[depth].start + childPos;

                if (gOHNodeDone[childIndex]) {
                    numChildrenDone++;
                } else {
                    Vec3_ScaleCopy(&dx, (sVec3 *) &pBox->axes.Xx, dh.x);

                    Vec3_Add(&childOffset, pOffset, &dh);

                    if (depth + 1 >= gOHMaxDepth
                            && childOffset.y * childOffset.y + childOffset.z * childOffset.z >= gTAOHRadiusSq) {
                        gOHNodeDone[childIndex] = 1;
                        numChildrenDone++;
                    } else {
                        pChildBox.pos.x = pBox->pos.x + dx.x + dy.x + dz.x;
                        pChildBox.pos.y = pBox->pos.y + dx.y + dy.y + dz.y;
                        pChildBox.pos.z = pBox->pos.z + dx.z + dy.z + dz.z;

                        numChildrenDone += _Col_TriOBBHierIntersect(&pChildBox, &childOffset, depth + 1, childPos,
                                childIndex);
                    }
                }

                dh.x = -dh.x;
            }

            dh.y = -dh.y;
        }

        dh.z = -dh.z;
    }

    if (numChildrenDone == i * j * k) {
        gOHNodeDone[index] = 1;
        return 1;
    }

    return 0;
}

/*
================
Col_TriArrayOBBHierIntersect

Finds the small pieces of a box that triangles touch, with the triangle for each. bDisc leaves out the pieces outside of a disc
round the x axis of the box, for a wheel
================
*/
void Col_TriArrayOBBHierIntersect(sColTri **ppaTris, u32 numTris, sColOBB *pBox, u32 depthX, u32 depthY, u32 depthZ,
        sVec3 *paIntPts, sColTri **apIntTris, u32 *pNumIntPts, bool bDisc)
{
    u32 i;
    sVec3 offset = { 0 };

    *pNumIntPts = 0;

    // numTris in hexadecimal, for the text on the screen
    // BUG: 8 puts 10 to 15 on 'B' to 'G'; it needs 7
    i = numTris;
    tunercolstring[14] = (i & 0xF) + '0' + ((i & 0xF) >= 10 ? 8 : 0);
    i >>= 4;
    tunercolstring[13] = (i & 0xF) + '0' + ((i & 0xF) >= 10 ? 8 : 0);
    i >>= 4;
    tunercolstring[12] = (i & 0xF) + '0' + ((i & 0xF) >= 10 ? 8 : 0);

    memset(gOHNodeDone, 0, 512);

    gpaOHIntPts = paIntPts;
    gapTAOHIntTris = apIntTris;
    gpNumOHIntPts = pNumIntPts;

    _Col_SetupOBBHier(depthX, depthY, depthZ);

    if (bDisc) {
        gTAOHRadiusSq = pBox->h.y * pBox->h.y;
    } else {
        gTAOHRadiusSq = FLT_MAX;
    }

    for (i = 0; i < numTris; i++) {
        gpTAOHTri = ppaTris[i];
        if (_Col_TriOBBHierIntersect(pBox, &offset, 0, 0, 0)) {
            return;
        }
    }
}

/*
================
_Col_OBBHierIntersect

Cuts a box in pieces for as long as they touch gpOHBox, and notes the smallest pieces that do
================
*/
static void _Col_OBBHierIntersect(sColOBB *pBox, sVec3 *pOffset, u32 depth)
{
    u32 i;
    u32 j;
    u32 k;
    sVec3 dh;
    sColOBB pChildBox;

    if (!Col_OBBIntersect(pBox, gpOHBox)) {
        return;
    }
    if (depth >= gOHMaxDepth) {
        memcpy(&gpaOHIntPts[*gpNumOHIntPts], pOffset, sizeof(gpaOHIntPts[*gpNumOHIntPts]));
        (*gpNumOHIntPts)++;
    } else {
        memcpy(&pChildBox.axes, &pBox->axes, sizeof(pChildBox.axes));

        Vec3_Mul(&dh, &pBox->h, &gOBBHier[depth].posOffset);
        Vec3_Sub(&pChildBox.h, &pBox->h, &dh);

        for (i = 0; i <= gOBBHier[depth].numDiv[2]; i++) {
            sVec3 dz;

            Vec3_ScaleCopy(&dz, (sVec3 *) &pBox->axes.Zx, dh.z);

            for (j = 0; j <= gOBBHier[depth].numDiv[1]; j++) {
                sVec3 dy;

                Vec3_ScaleCopy(&dy, (sVec3 *) &pBox->axes.Yx, dh.y);

                for (k = 0; k <= gOBBHier[depth].numDiv[0]; k++) {
                    sVec3 dx;
                    sVec3 childOffset;

                    Vec3_ScaleCopy(&dx, (sVec3 *) &pBox->axes.Xx, dh.x);

                    Vec3_Add(&childOffset, pOffset, &dh);

                    pChildBox.pos.x = pBox->pos.x + dx.x + dy.x + dz.x;
                    pChildBox.pos.y = pBox->pos.y + dx.y + dy.y + dz.y;
                    pChildBox.pos.z = pBox->pos.z + dx.z + dy.z + dz.z;

                    _Col_OBBHierIntersect(&pChildBox, &childOffset, depth + 1);

                    dh.x = -dh.x;
                }

                dh.y = -dh.y;
            }

            dh.z = -dh.z;
        }
    }
}

/*
================
Col_OBBHierIntersect

Finds the small pieces of two boxes that touch the other box
================
*/
void Col_OBBHierIntersect(sColOBB *pBox0, u32 depthX0, u32 depthY0, u32 depthZ0, sColOBB *pBox1, u32 depthX1,
        u32 depthY1, u32 depthZ1, sVec3 *paIntPts0, u32 *pNumIntPts0, sVec3 *paIntPts1, u32 *pNumIntPts1)
{
    sVec3 offset = { 0 };

    *pNumIntPts0 = 0;
    *pNumIntPts1 = 0;

    _Col_SetupOBBHier(depthX0, depthY0, depthZ0);

    gpaOHIntPts = paIntPts0;
    gpNumOHIntPts = pNumIntPts0;
    gpOHBox = pBox1;
    _Col_OBBHierIntersect(pBox0, &offset, 0);

    _Col_SetupOBBHier(depthX1, depthY1, depthZ1);

    if (*pNumIntPts0) {
        gpaOHIntPts = paIntPts1;
        gpNumOHIntPts = pNumIntPts1;
        gpOHBox = pBox0;
        _Col_OBBHierIntersect(pBox1, &offset, 0);
    }
}
