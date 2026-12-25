// xg4colprivate.h -- the collision's own helpers

#ifndef XG4COLPRIVATE_H
#define XG4COLPRIVATE_H

/*
================
XG4ColChecksum

A number that changes with the data. input is that of the data in front
================
*/
static u32 XG4ColChecksum(u32 input, void *data, int size)
{
    u32 *ptr = (u32 *) data;

    size /= 4;
    while (size--) {
        input = (input << 3) + (input >> 29);
        input ^= *ptr++;
    }
    return input;
}

/*
================
XG4ColPolyV0

The first corner of a polygon
================
*/
static inline sVec3 *XG4ColPolyV0(sCompactColPoly *pPoly)                                          // our name
{
    return &pPoly->pV[0];
}

/*
================
XG4ColPolyV1

The second corner
================
*/
static inline sVec3 *XG4ColPolyV1(sCompactColPoly *pPoly)                                          // our name
{
    return &pPoly->pV[1];
}

/*
================
XG4ColPolyV2

The third corner
================
*/
static inline sVec3 *XG4ColPolyV2(sCompactColPoly *pPoly)                                          // our name
{
    return &pPoly->pV[2];
}

/*
================
XG4ColPolyNorm

The list has each normal once, and the polygon says which of its parts change their sign
================
*/
static inline void XG4ColPolyNorm(sCompactColPoly *pPoly, sVec3 *pNorm)                            // our name
{
    sVec3 *pVec = &gXG4ColVar.pNormList[pPoly->ni];

    pNorm->x = pPoly->nfx ? -pVec->x : pVec->x;
    pNorm->y = pPoly->nfy ? -pVec->y : pVec->y;
    pNorm->z = pPoly->nfz ? -pVec->z : pVec->z;
}

/*
================
XG4ColPosInWorld

Whether a place is inside the box of the level
================
*/
static inline bool XG4ColPosInWorld(sVec3 *pPos)                                                   // our name
{
    if (pPos->x < gXG4ColVar.worldMin.x) {
        return false;
    }
    if (pPos->y < gXG4ColVar.worldMin.y) {
        return false;
    }
    if (pPos->z < gXG4ColVar.worldMin.z) {
        return false;
    }
    if (pPos->x > gXG4ColVar.worldMax.x) {
        return false;
    }
    if (pPos->y > gXG4ColVar.worldMax.y) {
        return false;
    }
    if (pPos->z > gXG4ColVar.worldMax.z) {
        return false;
    }
    return true;
}

#endif
