// vecmat.h -- vectors of 2, 3 and 4 floats, and matrices

#ifndef VECMAT_H
#define VECMAT_H

#include "maths.h"
#include "mathtrig.h"

/*
================
Vec3_Zero

Sets a vector to 0
================
*/
static inline void Vec3_Zero(sVec3 *pV)
{
    pV->x = 0.0f;
    pV->y = 0.0f;
    pV->z = 0.0f;
}

/*
================
Vec3_Set

Sets a vector
================
*/
static inline void Vec3_Set(sVec3 *pV, f32 x, f32 y, f32 z)
{
    pV->x = x;
    pV->y = y;
    pV->z = z;
}

/*
================
Vec3_Copy

Copies a vector
================
*/
static inline void Vec3_Copy(sVec3 *pDst, sVec3 *pSrc)
{
    *pDst = *pSrc;
}

/*
================
Vec3_Dot

The dot product
================
*/
static inline f32 Vec3_Dot(sVec3 *pV1, sVec3 *pV2)
{
    return pV1->x * pV2->x + pV1->y * pV2->y + pV1->z * pV2->z;
}

/*
================
Vec3_Cross

The cross product of pV2 and pV1, in this order
================
*/
static inline void Vec3_Cross(sVec3 *pDst, sVec3 *pV1, sVec3 *pV2)
{
    float x, y, z;

    x = pV1->z * pV2->y - pV1->y * pV2->z;
    y = pV1->x * pV2->z - pV1->z * pV2->x;
    z = pV1->y * pV2->x - pV1->x * pV2->y;
    pDst->x = x;
    pDst->y = y;
    pDst->z = z;
}

/*
================
Vec3_Add

pDst = pV1 + pV2
================
*/
static inline void Vec3_Add(sVec3 *pDst, sVec3 *pV1, sVec3 *pV2)
{
    pDst->x = pV1->x + pV2->x;
    pDst->y = pV1->y + pV2->y;
    pDst->z = pV1->z + pV2->z;
}

/*
================
Vec3_Sub

pDst = pV1 - pV2
================
*/
static inline void Vec3_Sub(sVec3 *pDst, sVec3 *pV1, sVec3 *pV2)
{
    pDst->x = pV1->x - pV2->x;
    pDst->y = pV1->y - pV2->y;
    pDst->z = pV1->z - pV2->z;
}

/*
================
Vec3_AddEq

pDst += pV1
================
*/
static inline void Vec3_AddEq(sVec3 *pDst, sVec3 *pV1)
{
    pDst->x += pV1->x;
    pDst->y += pV1->y;
    pDst->z += pV1->z;
}

/*
================
Vec3_SubEq

pDst -= pV1
================
*/
static inline void Vec3_SubEq(sVec3 *pDst, sVec3 *pV1)
{
    pDst->x -= pV1->x;
    pDst->y -= pV1->y;
    pDst->z -= pV1->z;
}

/*
================
Vec3_Scale

pDst *= s
================
*/
static inline void Vec3_Scale(sVec3 *pDst, f32 s)
{
    pDst->x *= s;
    pDst->y *= s;
    pDst->z *= s;
}

/*
================
Vec3_ScaleAdd

pDst += pSrc * s
================
*/
static inline void Vec3_ScaleAdd(sVec3 *pDst, sVec3 *pSrc, f32 s)
{
    pDst->x += pSrc->x * s;
    pDst->y += pSrc->y * s;
    pDst->z += pSrc->z * s;
}

/*
================
Vec3_ScaleAddCopy

pDst = pV1 + pV2 * s
================
*/
static inline void Vec3_ScaleAddCopy(sVec3 *pDst, sVec3 *pV1, sVec3 *pV2, f32 s) // our name
{
    pDst->x = pV1->x + pV2->x * s;
    pDst->y = pV1->y + pV2->y * s;
    pDst->z = pV1->z + pV2->z * s;
}

/*
================
Vec3_ScaleCopy

pDst = pV1 * s
================
*/
static inline void Vec3_ScaleCopy(sVec3 *pDst, sVec3 *pV1, f32 s)
{
    pDst->x = pV1->x * s;
    pDst->y = pV1->y * s;
    pDst->z = pV1->z * s;
}

/*
================
Vec3_Norm

Gives a vector the length 1, and returns the length it had
================
*/
static inline f32 Vec3_Norm(sVec3 *pVec)
{
    f32 len = Math_Sqrt(pVec->x * pVec->x + pVec->y * pVec->y + pVec->z * pVec->z);

    if (len > 0.0f) {
        Vec3_Scale(pVec, Math_Inv(len));
    }

    return len;
}

/*
================
Vec3_Distance

The distance between two points
================
*/
static inline f32 Vec3_Distance(sVec3 *pVecA, sVec3 *pVecB)
{
    register f32 tempx, tempy, tempz;

    tempx = pVecA->x - pVecB->x;
    tempy = pVecA->y - pVecB->y;
    tempz = pVecA->z - pVecB->z;

    return Math_Sqrt(tempx * tempx + tempy * tempy + tempz * tempz);
}

/*
================
Vec3_SquareDistance

The square of that distance
================
*/
static inline f32 Vec3_SquareDistance(sVec3 *pVecA, sVec3 *pVecB)
{
    register f32 tempx, tempy, tempz;

    tempx = pVecA->x - pVecB->x;
    tempy = pVecA->y - pVecB->y;
    tempz = pVecA->z - pVecB->z;

    return tempx * tempx + tempy * tempy + tempz * tempz;
}

/*
================
Vec3_Len

The length of a vector
================
*/
static inline f32 Vec3_Len(sVec3 *pVec)
{
    return Math_Sqrt(pVec->x * pVec->x + pVec->y * pVec->y + pVec->z * pVec->z);
}

/*
================
Vec3_LenAcc

The same without the test for 0 that Math_Sqrt has
================
*/
static inline f32 Vec3_LenAcc(sVec3 *pVec)
{
    return sqrtf(pVec->x * pVec->x + pVec->y * pVec->y + pVec->z * pVec->z);
}

/*
================
Vec3_LenSquared

The square of the length
================
*/
static inline f32 Vec3_LenSquared(sVec3 *pVec)
{
    return pVec->x * pVec->x + pVec->y * pVec->y + pVec->z * pVec->z;
}

/*
================
Vec3_Mul

Multiplies x by x, y by y and z by z
================
*/
static inline void Vec3_Mul(sVec3 *pDst, sVec3 *pV1, sVec3 *pV2)
{
    register f32 x1, y1, z1;
    register f32 x2, y2, z2;

    x1 = pV1->x;
    y1 = pV1->y;
    z1 = pV1->z;
    x2 = pV2->x;
    y2 = pV2->y;
    z2 = pV2->z;
    pDst->x = x1 * x2;
    pDst->y = y1 * y2;
    pDst->z = z1 * z2;
}

/*
================
Vec3_Neg

Turns a vector round
================
*/
static inline void Vec3_Neg(sVec3 *pV)
{
    pV->x = -pV->x;
    pV->y = -pV->y;
    pV->z = -pV->z;
}

/*
================
Vec3_Normalise

Gives a vector the length 1
================
*/
static inline void Vec3_Normalise(sVec3 *pV)
{
    f32 len;

    len = Vec3_Len(pV);

    if (len > 0.0f) {
        Vec3_Scale(pV, Math_Inv(len));
    }
}

/*
================
Vec3_NormaliseAcc

The same with Vec3_LenAcc
================
*/
static inline void Vec3_NormaliseAcc(sVec3 *pV)
{
    f32 len;

    len = Vec3_LenAcc(pV);

    if (len > 0.0f) {
        Vec3_Scale(pV, 1.0f / len);
    }
}

/*
================
Vec3_NormCopy

The same for a copy, which is 0 for a vector without a length
================
*/
static inline void Vec3_NormCopy(sVec3 *pDst, sVec3 *pV1)
{
    f32 len;

    len = Vec3_Len(pV1);

    if (len > 0.0f) {
        Vec3_ScaleCopy(pDst, pV1, Math_Inv(len));
    } else {
        pDst->x = 0.0f;
        pDst->y = 0.0f;
        pDst->z = 0.0f;
    }
}

/*
================
Vec3_MulMat

Multiplies a vector by a matrix
================
*/
static inline void Vec3_MulMat(sVec3 *pDst, sVec3 *pV1, sMat33 *pMat)
{
    float x, y, z;

    x = pV1->x * pMat->Xx + pV1->y * pMat->Yx + pV1->z * pMat->Zx;
    y = pV1->x * pMat->Xy + pV1->y * pMat->Yy + pV1->z * pMat->Zy;
    z = pV1->x * pMat->Xz + pV1->y * pMat->Yz + pV1->z * pMat->Zz;
    pDst->x = x;
    pDst->y = y;
    pDst->z = z;
}

/*
================
Vec3_MulMat43

The same with a movement
================
*/
static inline void Vec3_MulMat43(sVec3 *pDst, sVec3 *pV1, sMat43 *pMat)
{
    float x, y, z;

    x = pV1->x * pMat->Xx + pV1->y * pMat->Yx + pV1->z * pMat->Zx + pMat->Wx;
    y = pV1->x * pMat->Xy + pV1->y * pMat->Yy + pV1->z * pMat->Zy + pMat->Wy;
    z = pV1->x * pMat->Xz + pV1->y * pMat->Yz + pV1->z * pMat->Zz + pMat->Wz;
    pDst->x = x;
    pDst->y = y;
    pDst->z = z;
}

/*
================
Vec3_MulMat44

The same with a matrix of four rows. Its last column isn't used
================
*/
static inline void Vec3_MulMat44(sVec3 *pDst, sVec3 *pV1, sMat44 *pMat)
{
    float x, y, z;

    x = pV1->x * pMat->Xx + pV1->y * pMat->Yx + pV1->z * pMat->Zx + pMat->Wx;
    y = pV1->x * pMat->Xy + pV1->y * pMat->Yy + pV1->z * pMat->Zy + pMat->Wy;
    z = pV1->x * pMat->Xz + pV1->y * pMat->Yz + pV1->z * pMat->Zz + pMat->Wz;
    pDst->x = x;
    pDst->y = y;
    pDst->z = z;
}

/*
================
Vec3_MulMatTransp

Multiplies a vector by the transposed matrix, which turns it back
================
*/
static inline void Vec3_MulMatTransp(sVec3 *pDst, sVec3 *pV1, sMat33 *pMat)
{
    float x, y, z;

    x = pV1->x * pMat->Xx + pV1->y * pMat->Xy + pV1->z * pMat->Xz;
    y = pV1->x * pMat->Yx + pV1->y * pMat->Yy + pV1->z * pMat->Yz;
    z = pV1->x * pMat->Zx + pV1->y * pMat->Zy + pV1->z * pMat->Zz;
    pDst->x = x;
    pDst->y = y;
    pDst->z = z;
}

/*
================
Vec3_Eq

Whether two vectors are the same
================
*/
static inline bool Vec3_Eq(sVec3 *pVec1, sVec3 *pVec2)
{
    return pVec1->x == pVec2->x && pVec1->y == pVec2->y && pVec1->z == pVec2->z;
}

/*
================
Vec3_AlmostEq

Whether two vectors differ by less than tolerance in x, y and z
================
*/
static inline bool Vec3_AlmostEq(sVec3 *pVec1, sVec3 *pVec2, f32 tolerance)
{
    return ABS(pVec1->x - pVec2->x) < tolerance && ABS(pVec1->y - pVec2->y) < tolerance && ABS(pVec1->z - pVec2->z) < tolerance;
}

/*
================
Vec2_Copy

Copies a vector
================
*/
static inline void Vec2_Copy(sVec2 *pDst, sVec2 *pSrc)
{
    *pDst = *pSrc;
}

/*
================
Vec2_Dot

The dot product
================
*/
static inline f32 Vec2_Dot(sVec2 *pV1, sVec2 *pV2)
{
    return pV1->x * pV2->x + pV1->y * pV2->y;
}

/*
================
Vec2_Cross

The cross product of pV2 and pV1, in this order
================
*/
static inline f32 Vec2_Cross(sVec2 *pV1, sVec2 *pV2)
{
    return pV1->y * pV2->x - pV1->x * pV2->y;
}

/*
================
Vec2_Sub

pDst = pV1 - pV2
================
*/
static inline void Vec2_Sub(sVec2 *pDst, sVec2 *pV1, sVec2 *pV2)
{
    pDst->x = pV1->x - pV2->x;
    pDst->y = pV1->y - pV2->y;
}

/*
================
Vec2_AddEq

pDst += pV1
================
*/
static inline void Vec2_AddEq(sVec2 *pDst, sVec2 *pV1)
{
    pDst->x += pV1->x;
    pDst->y += pV1->y;
}

/*
================
Vec2_Scale

pDst *= s
================
*/
static inline void Vec2_Scale(sVec2 *pDst, f32 s)
{
    pDst->x *= s;
    pDst->y *= s;
}

/*
================
Vec2_Len

The length of a vector
================
*/
static inline f32 Vec2_Len(sVec2 *pVec)
{
    return Math_Sqrt(pVec->x * pVec->x + pVec->y * pVec->y);
}

/*
================
Vec2_LenSquared

The square of the length
================
*/
static inline f32 Vec2_LenSquared(sVec2 *pVec)
{
    return pVec->x * pVec->x + pVec->y * pVec->y;
}

/*
================
Vec2_Normalise

Gives a vector the length 1
================
*/
static inline void Vec2_Normalise(sVec2 *pV)
{
    f32 len;

    len = Vec2_Len(pV);

    if (len > 0.0f) {
        Vec2_Scale(pV, Math_Inv(len));
    }
}

/*
================
Vec4_Copy

Copies a vector
================
*/
static inline void Vec4_Copy(sVec4 *pDst, sVec4 *pSrc)
{
    *pDst = *pSrc;
}

/*
================
Vec4_MulMat

Multiplies a vector by a matrix
================
*/
static inline void Vec4_MulMat(sVec4 *pDst, sVec4 *pV1, sMat44 *pMat)
{
    float x, y, z, w;

    x = pV1->x * pMat->Xx + pV1->y * pMat->Yx + pV1->z * pMat->Zx + pV1->w * pMat->Wx;
    y = pV1->x * pMat->Xy + pV1->y * pMat->Yy + pV1->z * pMat->Zy + pV1->w * pMat->Wy;
    z = pV1->x * pMat->Xz + pV1->y * pMat->Yz + pV1->z * pMat->Zz + pV1->w * pMat->Wz;
    w = pV1->x * pMat->Xw + pV1->y * pMat->Yw + pV1->z * pMat->Zw + pV1->w * pMat->Ww;
    pDst->x = x;
    pDst->y = y;
    pDst->z = z;
    pDst->w = w;
}

/*
================
Mat33_Set

Sets a matrix from its nine numbers
================
*/
static inline void Mat33_Set(sMat33 *pMat, f32 Xx, f32 Xy, f32 Xz, f32 Yx, f32 Yy, f32 Yz, f32 Zx, f32 Zy, f32 Zz) // our name
{
    pMat->Xx = Xx;
    pMat->Xy = Xy;
    pMat->Xz = Xz;
    pMat->Yx = Yx;
    pMat->Yy = Yy;
    pMat->Yz = Yz;
    pMat->Zx = Zx;
    pMat->Zy = Zy;
    pMat->Zz = Zz;
}

/*
================
Mat33_SetFromVec3

Sets a matrix from its three rows
================
*/
static inline void Mat33_SetFromVec3(sMat33 *pMat, sVec3 *pVecX, sVec3 *pVecY, sVec3 *pVecZ)
{
    *(sVec3 *) &pMat->Xx = *pVecX;
    *(sVec3 *) &pMat->Yx = *pVecY;
    *(sVec3 *) &pMat->Zx = *pVecZ;
}

/*
================
Mat33_SetIdentity

Sets a matrix to the identity
================
*/
static inline void Mat33_SetIdentity(sMat33 *pMat)
{
    pMat->Xx = 1.0f;
    pMat->Xy = 0.0f;
    pMat->Xz = 0.0f;
    pMat->Yx = 0.0f;
    pMat->Yy = 1.0f;
    pMat->Yz = 0.0f;
    pMat->Zx = 0.0f;
    pMat->Zy = 0.0f;
    pMat->Zz = 1.0f;
}

/*
================
Mat33_Square

The square of each number of a matrix
================
*/
static inline void Mat33_Square(sMat33 *pDst, sMat33 *pSrc) // our name
{
    pDst->Xx = pSrc->Xx * pSrc->Xx;
    pDst->Xy = pSrc->Xy * pSrc->Xy;
    pDst->Xz = pSrc->Xz * pSrc->Xz;

    pDst->Yx = pSrc->Yx * pSrc->Yx;
    pDst->Yy = pSrc->Yy * pSrc->Yy;
    pDst->Yz = pSrc->Yz * pSrc->Yz;

    pDst->Zx = pSrc->Zx * pSrc->Zx;
    pDst->Zy = pSrc->Zy * pSrc->Zy;
    pDst->Zz = pSrc->Zz * pSrc->Zz;
}

/*
================
Mat33_IsUnit

Whether all rows and columns have about the length 1
================
*/
static inline bool Mat33_IsUnit(sMat33 *pMat) // our name
{
    sMat33 sqMat;

    Mat33_Square(&sqMat, pMat);

    if (fabsf(1.0f - (sqMat.Xx + sqMat.Xy + sqMat.Xz)) > 0.1f) {
        return false;
    }
    if (fabsf(1.0f - (sqMat.Yx + sqMat.Yy + sqMat.Yz)) > 0.1f) {
        return false;
    }
    if (fabsf(1.0f - (sqMat.Zx + sqMat.Zy + sqMat.Zz)) > 0.1f) {
        return false;
    }

    if (fabsf(1.0f - (sqMat.Xx + sqMat.Yx + sqMat.Zx)) > 0.1f) {
        return false;
    }
    if (fabsf(1.0f - (sqMat.Xy + sqMat.Yy + sqMat.Zy)) > 0.1f) {
        return false;
    }
    if (fabsf(1.0f - (sqMat.Xz + sqMat.Yz + sqMat.Zz)) > 0.1f) {
        return false;
    }

    return true;
}

/*
================
Mat33_Copy

Copies a matrix
================
*/
static inline void Mat33_Copy(sMat33 *pDst, sMat33 *pSrc)
{
    pDst->Xx = pSrc->Xx;
    pDst->Xy = pSrc->Xy;
    pDst->Xz = pSrc->Xz;
    pDst->Yx = pSrc->Yx;
    pDst->Yy = pSrc->Yy;
    pDst->Yz = pSrc->Yz;
    pDst->Zx = pSrc->Zx;
    pDst->Zy = pSrc->Zy;
    pDst->Zz = pSrc->Zz;
}

/*
================
Mat33_CopyTransp

Copies a matrix, transposed
================
*/
static inline void Mat33_CopyTransp(sMat33 *pDst, sMat33 *pSrc)
{
    pDst->Xx = pSrc->Xx;
    pDst->Xy = pSrc->Yx;
    pDst->Xz = pSrc->Zx;
    pDst->Yx = pSrc->Xy;
    pDst->Yy = pSrc->Yy;
    pDst->Yz = pSrc->Zy;
    pDst->Zx = pSrc->Xz;
    pDst->Zy = pSrc->Yz;
    pDst->Zz = pSrc->Zz;
}

/*
================
Mat33_Det

The determinant
================
*/
static inline f32 Mat33_Det(sMat33 *pMat)
{
    return pMat->Xx * (pMat->Yy * pMat->Zz - pMat->Yz * pMat->Zy) - pMat->Xy
            * (pMat->Yx * pMat->Zz - pMat->Yz * pMat->Zx) + pMat->Xz * (pMat->Yx * pMat->Zy - pMat->Yy * pMat->Zx);
}

/*
================
Mat33_CopyInverse

The inverse of a matrix that only turns, or mirrors: the transposed one divided by the determinant
================
*/
static inline void Mat33_CopyInverse(sMat33 *pDst, sMat33 *pSrc)
{
    f32 invDet = 1.0f / Mat33_Det(pSrc);

    pDst->Xx = pSrc->Xx * invDet;
    pDst->Xy = pSrc->Yx * invDet;
    pDst->Xz = pSrc->Zx * invDet;
    pDst->Yx = pSrc->Xy * invDet;
    pDst->Yy = pSrc->Yy * invDet;
    pDst->Yz = pSrc->Zy * invDet;
    pDst->Zx = pSrc->Xz * invDet;
    pDst->Zy = pSrc->Yz * invDet;
    pDst->Zz = pSrc->Zz * invDet;
}

/*
================
Mat33_Transpose

Transposes a matrix
================
*/
static inline void Mat33_Transpose(sMat33 *pDst)
{
    f32 temp;

    temp = pDst->Xy;
    pDst->Xy = pDst->Yx;
    pDst->Yx = temp;

    temp = pDst->Xz;
    pDst->Xz = pDst->Zx;
    pDst->Zx = temp;

    temp = pDst->Yz;
    pDst->Yz = pDst->Zy;
    pDst->Zy = temp;
}

/*
================
Mat33_SetRotX

A matrix that turns around the X axis. A whole turn is 65536
================
*/
static inline void Mat33_SetRotX(sMat33 *pMat, tAngle ang)
{
    f32 sinAngle = Math_Sin(ang);
    f32 cosAngle = Math_Cos(ang);

    pMat->Xx = 1.0f;
    pMat->Xy = 0.0f;
    pMat->Xz = 0.0f;

    pMat->Yx = 0.0f;
    pMat->Yy = cosAngle;
    pMat->Yz = sinAngle;

    pMat->Zx = 0.0f;
    pMat->Zy = -sinAngle;
    pMat->Zz = cosAngle;
}

/*
================
Mat33_SetRotXFloat

The same with an angle in radians
================
*/
static inline void Mat33_SetRotXFloat(sMat33 *pMat, f32 ang)
{
    f32 sinAngle = sinf(ang);
    f32 cosAngle = cosf(ang);

    pMat->Xx = 1.0f;
    pMat->Xy = 0.0f;
    pMat->Xz = 0.0f;

    pMat->Yx = 0.0f;
    pMat->Yy = cosAngle;
    pMat->Yz = sinAngle;

    pMat->Zx = 0.0f;
    pMat->Zy = -sinAngle;
    pMat->Zz = cosAngle;
}

/*
================
Mat33_SetRotY

A matrix that turns around the Y axis
================
*/
static inline void Mat33_SetRotY(sMat33 *pMat, tAngle ang)
{
    f32 sinAngle = Math_Sin(ang);
    f32 cosAngle;

    cosAngle = Math_Cos(ang);

    pMat->Xx = cosAngle;
    pMat->Xy = 0.0f;
    pMat->Xz = -sinAngle;

    pMat->Yx = 0.0f;
    pMat->Yy = 1.0f;
    pMat->Yz = 0.0f;

    pMat->Zx = sinAngle;
    pMat->Zy = 0.0f;
    pMat->Zz = cosAngle;
}

/*
================
Mat33_SetRotYFloat

The same with an angle in radians
================
*/
static inline void Mat33_SetRotYFloat(sMat33 *pMat, f32 ang)
{
    f32 sinAngle = sinf(ang);
    f32 cosAngle = cosf(ang);

    pMat->Xx = cosAngle;
    pMat->Xy = 0.0f;
    pMat->Xz = -sinAngle;

    pMat->Yx = 0.0f;
    pMat->Yy = 1.0f;
    pMat->Yz = 0.0f;

    pMat->Zx = sinAngle;
    pMat->Zy = 0.0f;
    pMat->Zz = cosAngle;
}

/*
================
Mat33_SetRotZFloat

A matrix that turns around the Z axis, by an angle in radians
================
*/
static inline void Mat33_SetRotZFloat(sMat33 *pMat, f32 ang)
{
    f32 sinAngle = sinf(ang);
    f32 cosAngle;

    cosAngle = cosf(ang);

    pMat->Xx = cosAngle;
    pMat->Xy = sinAngle;
    pMat->Xz = 0.0f;

    pMat->Yx = -sinAngle;
    pMat->Yy = cosAngle;

    pMat->Yz = 0.0f;

    pMat->Zx = 0.0f;
    pMat->Zy = 0.0f;
    pMat->Zz = 1.0f;
}

/*
================
Mat33_SetRotXYZ

A matrix that turns around X, then Y and then Z
================
*/
static inline void Mat33_SetRotXYZ(sMat33 *pMat, tAngle x, tAngle y, tAngle z)
{
    f32 cx = Math_Cos(x);
    f32 sx = Math_Sin(x);
    f32 cy;
    f32 sy;
    f32 cz;
    f32 sz;

    cy = Math_Cos(y);
    sy = Math_Sin(y);

    cz = Math_Cos(z);
    sz = Math_Sin(z);

    pMat->Xx = cy * cz;
    pMat->Xy = cy * sz;
    pMat->Xz = -sy;

    pMat->Yx = -sz * cx + sx * sy * cz;
    pMat->Yy = cx * cz + sx * sy * sz;
    pMat->Yz = sx * cy;

    pMat->Zx = sx * sz + cx * sy * cz;
    pMat->Zy = -sx * cz + cx * sy * sz;
    pMat->Zz = cx * cy;
}

/*
================
Mat33_SetRotYXZFloat

A matrix that turns around Y, then X and then Z, by angles in radians
================
*/
static inline void Mat33_SetRotYXZFloat(sMat33 *pMat, f32 x, f32 y, f32 z)
{
    f32 cx = cosf(x);
    f32 sx = sinf(x);
    f32 cy;
    f32 sy;
    f32 cz;
    f32 sz;

    cy = cosf(y);
    sy = sinf(y);

    cz = cosf(z);
    sz = sinf(z);

    pMat->Xx = cz * cy - sz * sx * sy;
    pMat->Xy = cy * sz + sy * sx * cz;
    pMat->Xz = -(sy * cx);

    pMat->Yx = -(cx * sz);
    pMat->Yy = cz * cx;
    pMat->Yz = sx;

    pMat->Zx = sy * cz + sx * cy * sz;
    pMat->Zy = sy * sz - cy * sx * cz;
    pMat->Zz = cy * cx;
}

/*
================
Mat33_SetRotXYZFloat

A matrix that turns around X, then Y and then Z, by angles in radians
================
*/
static inline void Mat33_SetRotXYZFloat(sMat33 *pMat, f32 x, f32 y, f32 z)
{
    f32 cx = cosf(x);
    f32 sx = sinf(x);
    f32 cy;
    f32 sy;
    f32 cz;
    f32 sz;

    cy = cosf(y);
    sy = sinf(y);

    cz = cosf(z);
    sz = sinf(z);

    pMat->Xx = cy * cz;
    pMat->Xy = cy * sz;
    pMat->Xz = -sy;

    pMat->Yx = -sz * cx + sx * sy * cz;
    pMat->Yy = cx * cz + sx * sy * sz;
    pMat->Yz = sx * cy;

    pMat->Zx = sx * sz + cx * sy * cz;
    pMat->Zy = -sx * cz + cx * sy * sz;
    pMat->Zz = cx * cy;
}

/*
================
Mat33_Rot

A matrix that turns around v, which has the length 1
================
*/
static inline void Mat33_Rot(sMat33 *pMat, sVec3 *v, tAngle ang)
{
    f32 s;
    f32 c;
    f32 t;
    f32 txy;
    f32 tyz;
    f32 txz;
    f32 xs;
    f32 ys;
    f32 zs;

    s = Math_Sin(ang);
    c = Math_Cos(ang);
    t = 1.0f - c;

    txy = t * (v->x * v->y);
    tyz = t * (v->y * v->z);
    txz = t * (v->x * v->z);

    xs = v->x * s;
    ys = v->y * s;
    zs = v->z * s;

    pMat->Xx = t * (v->x * v->x) + c;
    pMat->Yy = t * (v->y * v->y) + c;
    pMat->Zz = t * (v->z * v->z) + c;

    pMat->Xy = txy + zs;
    pMat->Xz = txz - ys;
    pMat->Yx = txy - zs;
    pMat->Yz = tyz + xs;
    pMat->Zx = txz + ys;
    pMat->Zy = tyz - xs;
}

/*
================
Mat33_ToEulerAcc

The three angles of a matrix from Mat33_SetRotYXZFloat, x and y with the opposite sign
================
*/
static inline void Mat33_ToEulerAcc(f32 *x, f32 *y, f32 *z, sMat33 *mat)
{
    f32 cel = sqrtf(mat->Yx * mat->Yx + mat->Yy * mat->Yy);

    *x = -asinf(mat->Yz);
    *z = atan2f(-(mat->Yx / cel), mat->Yy / cel);
    *y = atan2f(mat->Xz / cel, mat->Zz / cel);
}

/*
================
Mat33_Mul

pDst = pMat1 * pMat2. pDst may be one of them
================
*/
static inline void Mat33_Mul(sMat33 *pDst, sMat33 *pMat1, sMat33 *pMat2)
{
    register f32 pMat2Xx, pMat2Xy, pMat2Xz;
    register f32 pMat2Yx, pMat2Yy, pMat2Yz;
    register f32 pMat2Zx, pMat2Zy, pMat2Zz;
    register f32 pMat1rowx, pMat1rowy, pMat1rowz;

    pMat2Xx = pMat2->Xx;
    pMat1rowx = pMat1->Xx;
    pMat2Yx = pMat2->Yx;
    pMat1rowy = pMat1->Xy;
    pMat2Zx = pMat2->Zx;
    pMat1rowz = pMat1->Xz;

    pMat2Xy = pMat2->Xy;
    pMat2Xz = pMat2->Xz;

    pMat2Yy = pMat2->Yy;
    pMat2Yz = pMat2->Yz;

    pMat2Zy = pMat2->Zy;
    pMat2Zz = pMat2->Zz;

    pDst->Xx = pMat1rowx * pMat2Xx + pMat1rowy * pMat2Yx + pMat1rowz * pMat2Zx;
    pDst->Xy = pMat1rowx * pMat2Xy + pMat1rowy * pMat2Yy + pMat1rowz * pMat2Zy;
    pDst->Xz = pMat1rowx * pMat2Xz + pMat1rowy * pMat2Yz + pMat1rowz * pMat2Zz;

    pMat1rowx = pMat1->Yx;
    pMat1rowy = pMat1->Yy;
    pMat1rowz = pMat1->Yz;

    pDst->Yx = pMat1rowx * pMat2Xx + pMat1rowy * pMat2Yx + pMat1rowz * pMat2Zx;
    pDst->Yy = pMat1rowx * pMat2Xy + pMat1rowy * pMat2Yy + pMat1rowz * pMat2Zy;
    pDst->Yz = pMat1rowx * pMat2Xz + pMat1rowy * pMat2Yz + pMat1rowz * pMat2Zz;

    pMat1rowx = pMat1->Zx;
    pMat1rowy = pMat1->Zy;
    pMat1rowz = pMat1->Zz;

    pDst->Zx = pMat1rowx * pMat2Xx + pMat1rowy * pMat2Yx + pMat1rowz * pMat2Zx;
    pDst->Zy = pMat1rowx * pMat2Xy + pMat1rowy * pMat2Yy + pMat1rowz * pMat2Zy;
    pDst->Zz = pMat1rowx * pMat2Xz + pMat1rowy * pMat2Yz + pMat1rowz * pMat2Zz;
}

/*
================
Mat33_MulTranspRight

pDst = pMat1 * the transposed pMat2. pDst must be neither of them
================
*/
static inline void Mat33_MulTranspRight(sMat33 *pDst, sMat33 *pMat1, sMat33 *pMat2)
{
    pDst->Xx = pMat1->Xx * pMat2->Xx + pMat1->Xy * pMat2->Xy + pMat1->Xz * pMat2->Xz;
    pDst->Xy = pMat1->Xx * pMat2->Yx + pMat1->Xy * pMat2->Yy + pMat1->Xz * pMat2->Yz;
    pDst->Xz = pMat1->Xx * pMat2->Zx + pMat1->Xy * pMat2->Zy + pMat1->Xz * pMat2->Zz;

    pDst->Yx = pMat1->Yx * pMat2->Xx + pMat1->Yy * pMat2->Xy + pMat1->Yz * pMat2->Xz;
    pDst->Yy = pMat1->Yx * pMat2->Yx + pMat1->Yy * pMat2->Yy + pMat1->Yz * pMat2->Yz;
    pDst->Yz = pMat1->Yx * pMat2->Zx + pMat1->Yy * pMat2->Zy + pMat1->Yz * pMat2->Zz;

    pDst->Zx = pMat1->Zx * pMat2->Xx + pMat1->Zy * pMat2->Xy + pMat1->Zz * pMat2->Xz;
    pDst->Zy = pMat1->Zx * pMat2->Yx + pMat1->Zy * pMat2->Yy + pMat1->Zz * pMat2->Yz;
    pDst->Zz = pMat1->Zx * pMat2->Zx + pMat1->Zy * pMat2->Zy + pMat1->Zz * pMat2->Zz;
}

/*
================
Mat33_SetWithBasisVectors

Sets a matrix from its three rows
================
*/
static inline void Mat33_SetWithBasisVectors(sMat33 *pMat, sVec3 *pBasisX, sVec3 *pBasisY, sVec3 *pBasisZ)
{
    pMat->Xx = pBasisX->x;
    pMat->Xy = pBasisX->y;
    pMat->Xz = pBasisX->z;

    pMat->Yx = pBasisY->x;
    pMat->Yy = pBasisY->y;
    pMat->Yz = pBasisY->z;

    pMat->Zx = pBasisZ->x;
    pMat->Zy = pBasisZ->y;
    pMat->Zz = pBasisZ->z;
}

/*
================
Mat43_SetIdentity

Sets a matrix to the identity
================
*/
static inline void Mat43_SetIdentity(sMat43 *pMat)
{
    pMat->Xx = 1.0f;
    pMat->Xy = 0.0f;
    pMat->Xz = 0.0f;

    pMat->Yx = 0.0f;
    pMat->Yy = 1.0f;
    pMat->Yz = 0.0f;

    pMat->Zx = 0.0f;
    pMat->Zy = 0.0f;
    pMat->Zz = 1.0f;

    pMat->Wx = 0.0f;
    pMat->Wy = 0.0f;
    pMat->Wz = 0.0f;
}

/*
================
Mat44_Mul

pDst = pM1 * pM2. pDst may be one of them
================
*/
static inline void Mat44_Mul(sMat44 *pDst, sMat44 *pM1, sMat44 *pM2)
{
    sMat44 mat;

    mat.Xx = pM1->Xx * pM2->Xx + pM1->Xy * pM2->Yx + pM1->Xz * pM2->Zx + pM1->Xw * pM2->Wx;
    mat.Xy = pM1->Xx * pM2->Xy + pM1->Xy * pM2->Yy + pM1->Xz * pM2->Zy + pM1->Xw * pM2->Wy;
    mat.Xz = pM1->Xx * pM2->Xz + pM1->Xy * pM2->Yz + pM1->Xz * pM2->Zz + pM1->Xw * pM2->Wz;
    mat.Xw = pM1->Xx * pM2->Xw + pM1->Xy * pM2->Yw + pM1->Xz * pM2->Zw + pM1->Xw * pM2->Ww;

    mat.Yx = pM1->Yx * pM2->Xx + pM1->Yy * pM2->Yx + pM1->Yz * pM2->Zx + pM1->Yw * pM2->Wx;
    mat.Yy = pM1->Yx * pM2->Xy + pM1->Yy * pM2->Yy + pM1->Yz * pM2->Zy + pM1->Yw * pM2->Wy;
    mat.Yz = pM1->Yx * pM2->Xz + pM1->Yy * pM2->Yz + pM1->Yz * pM2->Zz + pM1->Yw * pM2->Wz;
    mat.Yw = pM1->Yx * pM2->Xw + pM1->Yy * pM2->Yw + pM1->Yz * pM2->Zw + pM1->Yw * pM2->Ww;

    mat.Zx = pM1->Zx * pM2->Xx + pM1->Zy * pM2->Yx + pM1->Zz * pM2->Zx + pM1->Zw * pM2->Wx;
    mat.Zy = pM1->Zx * pM2->Xy + pM1->Zy * pM2->Yy + pM1->Zz * pM2->Zy + pM1->Zw * pM2->Wy;
    mat.Zz = pM1->Zx * pM2->Xz + pM1->Zy * pM2->Yz + pM1->Zz * pM2->Zz + pM1->Zw * pM2->Wz;
    mat.Zw = pM1->Zx * pM2->Xw + pM1->Zy * pM2->Yw + pM1->Zz * pM2->Zw + pM1->Zw * pM2->Ww;

    mat.Wx = pM1->Wx * pM2->Xx + pM1->Wy * pM2->Yx + pM1->Wz * pM2->Zx + pM1->Ww * pM2->Wx;
    mat.Wy = pM1->Wx * pM2->Xy + pM1->Wy * pM2->Yy + pM1->Wz * pM2->Zy + pM1->Ww * pM2->Wy;
    mat.Wz = pM1->Wx * pM2->Xz + pM1->Wy * pM2->Yz + pM1->Wz * pM2->Zz + pM1->Ww * pM2->Wz;
    mat.Ww = pM1->Wx * pM2->Xw + pM1->Wy * pM2->Yw + pM1->Wz * pM2->Zw + pM1->Ww * pM2->Ww;

    *pDst = mat;
}

/*
================
Mat44_SetIdentity

Sets a matrix to the identity
================
*/
static inline void Mat44_SetIdentity(sMat44 *pMat)
{
    pMat->Xx = 1.0f;
    pMat->Xy = 0.0f;
    pMat->Xz = 0.0f;
    pMat->Xw = 0.0f;

    pMat->Yx = 0.0f;
    pMat->Yy = 1.0f;
    pMat->Yz = 0.0f;
    pMat->Yw = 0.0f;

    pMat->Zx = 0.0f;
    pMat->Zy = 0.0f;
    pMat->Zz = 1.0f;
    pMat->Zw = 0.0f;

    pMat->Wx = 0.0f;
    pMat->Wy = 0.0f;
    pMat->Wz = 0.0f;
    pMat->Ww = 1.0f;
}

/*
================
Mat44_SetFromMat33

Copies a matrix. The last row and the last column stay as they are
================
*/
static inline void Mat44_SetFromMat33(sMat44 *pDst, sMat33 *pMat)
{
    pDst->Xx = pMat->Xx;
    pDst->Xy = pMat->Xy;
    pDst->Xz = pMat->Xz;

    pDst->Yx = pMat->Yx;
    pDst->Yy = pMat->Yy;
    pDst->Yz = pMat->Yz;

    pDst->Zx = pMat->Zx;
    pDst->Zy = pMat->Zy;
    pDst->Zz = pMat->Zz;
}

/*
================
AABB_Move

Moves a box
================
*/
static inline void AABB_Move(sAABB *pAABB, sVec3 *pOffset) // our name
{
    Vec3_AddEq(&pAABB->max, pOffset);
    Vec3_AddEq(&pAABB->min, pOffset);
}

#endif
