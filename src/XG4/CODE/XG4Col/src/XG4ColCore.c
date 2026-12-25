// XG4ColCore.c -- the track's collision data: loads and checks it, and finds the polygons near a place in its octree

#include "common.h"
#include "XG4ColPrivate.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "x/inc/xsimple_ps2.inl"

static bool XG4ColValidateOctree(sOctreeNode *pNode, int *pNumNodes, int *pNumLeafs, int *pNumPolyRefs);

sXG4ColVars gXG4ColVar;

/*
================
XG4ColLevelInit

Takes over the collision data of a level: makes pointers of its offsets, and checks all of it
================
*/
bool XG4ColLevelInit(void *ptr)
{
    sBCRHeader *pBCR;
    int xmd;
    int polyId;
    int firstpoly;
    int endpoly;
    u8 *pXmdData;
    u32 checksum;
    sVec3 vec01;
    sVec3 vec12;
    sVec3 norm;
    sVec3 norm2;
    sCompactColPoly *pPoly;
    sCompactColPoly *pPolyList;
    int numNodes;
    int numLeafs;
    int numPolyRefs;
    int i;

    pBCR = (sBCRHeader *) ptr;
    if (!pBCR) {
        return false;
    }
    if (pBCR->version != 7) {
        __asm__("break 1");
    }

    gXG4ColVar.pBCR = pBCR;
    gXG4ColVar.worldMin = pBCR->worldMin;
    gXG4ColVar.worldMax = pBCR->worldMax;
    gXG4ColVar.numColPolys = pBCR->numColPolys;
    gXG4ColVar.pColPolyList = pBCR->pColPolyList;
    gXG4ColVar.pNormList = pBCR->pNormList;
    gXG4ColVar.pOctree = pBCR->pOctree;
    gXG4ColVar.pPolyIdList = pBCR->pPolyIdList;

    // a node without polygons points to the first end mark in the list
    for (i = 0; i < pBCR->numPolyIds; i++) {
        if (pBCR->pPolyIdList[i] == -1) {
            break;
        }
    }
    gXG4ColVar.emptyNode.children = 0;
    gXG4ColVar.emptyNode.index = i;

    Vec3_Sub(&gXG4ColVar.worldSize, &gXG4ColVar.worldMax, &gXG4ColVar.worldMin);
    gXG4ColVar.worldInv16Size.x = 65536.0f / gXG4ColVar.worldSize.x;
    gXG4ColVar.worldInv16Size.y = 65536.0f / gXG4ColVar.worldSize.y;
    gXG4ColVar.worldInv16Size.z = 65536.0f / gXG4ColVar.worldSize.z;

    pPolyList = pBCR->pColPolyList;
    for (polyId = 0; polyId < pBCR->numColPolys; polyId++) {
        pPoly = &pPolyList[polyId];
        if ((int) pPoly->pV < 0) {
            pPoly->pV = &pBCR->pAuxVecList[-(int) pPoly->pV / sizeof(sVec3)];
        }
    }

    for (xmd = 0; xmd < pBCR->numColXmds; xmd++) {
        pXmdData = (u8 *) pBCR->pColXmdList[xmd].pXmd;
        firstpoly = pBCR->pColXmdList[xmd].firstPoly;
        endpoly = firstpoly + pBCR->pColXmdList[xmd].numPolys;
        for (polyId = firstpoly; polyId < endpoly; polyId++) {
            pPoly = &pPolyList[polyId];
            if (pPoly->pV < pBCR->pAuxVecList || pPoly->pV >= &pBCR->pAuxVecList[pBCR->numAuxVecs]) {
                pPoly->pV = (sVec3 *) &pXmdData[(int) pPoly->pV];
            }
        }
    }

    for (polyId = 0; polyId < pBCR->numColPolys; polyId++) {
        pPoly = &pPolyList[polyId];
        if (!DebugIsValidPtr(XG4ColPolyV0(pPoly)) || !DebugIsValidPtr(XG4ColPolyV1(pPoly)) || !DebugIsValidPtr(XG4ColPolyV2(pPoly))) {
            __asm__("break 1");
        }
    }

    // nothing compares the checksums with anything in the release
    checksum = XG4ColChecksum(0, pBCR->pOctree, pBCR->numNodes * sizeof(sOctreeNode));
    checksum = XG4ColChecksum(0, pBCR->pPolyIdList, pBCR->numPolyIds * sizeof(s32));
    checksum = XG4ColChecksum(0, pBCR->pNormList, pBCR->numNorms * sizeof(sVec3));
    checksum = XG4ColChecksum(0, pBCR->pAuxVecList, pBCR->numAuxVecs * sizeof(sVec3));

    checksum = 0;
    for (polyId = 0; polyId < pBCR->numColPolys; polyId++) {
        pPoly = &pBCR->pColPolyList[polyId];
        checksum = XG4ColChecksum(checksum, &pBCR->pNormList[pPoly->ni], sizeof(sVec3));
    }
    checksum = 0;
    for (polyId = 0; polyId < pBCR->numColPolys; polyId++) {
        pPoly = &pBCR->pColPolyList[polyId];
        checksum = XG4ColChecksum(checksum, XG4ColPolyV0(pPoly), sizeof(sVec3));
    }
    checksum = 0;
    for (polyId = 0; polyId < pBCR->numColPolys; polyId++) {
        pPoly = &pBCR->pColPolyList[polyId];
        checksum = XG4ColChecksum(checksum, XG4ColPolyV1(pPoly), sizeof(sVec3));
    }
    checksum = 0;
    for (polyId = 0; polyId < pBCR->numColPolys; polyId++) {
        pPoly = &pBCR->pColPolyList[polyId];
        checksum = XG4ColChecksum(checksum, XG4ColPolyV2(pPoly), sizeof(sVec3));
    }

    // the normals in the file must be those of the polygons
    for (polyId = 0; polyId < pBCR->numColPolys; polyId++) {
        pPoly = &pBCR->pColPolyList[polyId];
        Vec3_Sub(&vec01, XG4ColPolyV1(pPoly), XG4ColPolyV0(pPoly));
        Vec3_Sub(&vec12, XG4ColPolyV2(pPoly), XG4ColPolyV1(pPoly));
        Vec3_Cross(&norm, &vec12, &vec01);
        Vec3_Normalise(&norm);
        if (pPoly->winding) {
            Vec3_Neg(&norm);
        }
        XG4ColPolyNorm(pPoly, &norm2);
        if (!Vec3_AlmostEq(&norm, &norm2, 0.0101f)) {
            __asm__("break 1");
        }
    }

    for (i = 0; i < pBCR->numPolyIds; i++) {
        polyId = pBCR->pPolyIdList[i];
        if (polyId != -1) {
            if (polyId < 0 || polyId >= pBCR->numColPolys) {
                __asm__("break 1");
            }
        }
    }

    numNodes = 0;
    numLeafs = 0;
    numPolyRefs = 0;
    XG4ColValidateOctree(gXG4ColVar.pOctree, &numNodes, &numLeafs, &numPolyRefs);
    if (numNodes != gXG4ColVar.pBCR->numNodes || numLeafs != gXG4ColVar.pBCR->numLeafs
            || numPolyRefs + numLeafs != gXG4ColVar.pBCR->numPolyIds) {
        __asm__("break 1");
    }
    return true;
}

/*
================
XG4ColLevelTerm

Forgets the data
================
*/
bool XG4ColLevelTerm(void)
{
    memset(&gXG4ColVar.pBCR, 0, sizeof(gXG4ColVar) - 20);
    return true;
}

/*
================
XG4ColValidateOctree

Counts the nodes, the leaves and the entries of the leaves' lists
================
*/
static bool XG4ColValidateOctree(sOctreeNode *pNode, int *pNumNodes, int *pNumLeafs, int *pNumPolyRefs)
{
    sOctreeNode *pChild;
    s32 *pPolyId;
    u8 childBits;
    int child;

    (*pNumNodes)++;

    childBits = pNode->children;
    if (!childBits) {
        (*pNumLeafs)++;

        pPolyId = &gXG4ColVar.pPolyIdList[pNode->index];
        do {
            (*pNumPolyRefs)++;
            pPolyId++;
        } while (*pPolyId != -1);
    } else {
        pChild = &gXG4ColVar.pOctree[pNode->index];
        for (child = 0; child < 8; child++) {
            if (childBits & 1) {
                XG4ColValidateOctree(pChild, pNumNodes, pNumLeafs, pNumPolyRefs);
                pChild++;
            }
            childBits >>= 1;
        }
    }
    return true;
}

/*
================
XG4ColChildBox

Makes the box of one of the eight children of the box pIn, unless the box we look for doesn't touch it
================
*/
static inline bool XG4ColChildBox(sXG4ColBox *pOut, sXG4ColBox *pIn, float midx, float midy, float midz, int child)      // our name
{
    switch (child) {
    case 0:
        if (gXG4ColVar.colBox.min.x > midx) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > midy) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > midz) {
            return false;
        }
        if (gXG4ColVar.colBox.max.x < pIn->min.x) {
            return false;
        }
        if (gXG4ColVar.colBox.max.y < pIn->min.y) {
            return false;
        }
        if (gXG4ColVar.colBox.max.z < pIn->min.z) {
            return false;
        }
        pOut->min.x = pIn->min.x;
        pOut->min.y = pIn->min.y;
        pOut->min.z = pIn->min.z;
        pOut->max.x = midx;
        pOut->max.y = midy;
        pOut->max.z = midz;
        return true;
    case 1:
        if (gXG4ColVar.colBox.max.x < midx) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > midy) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > midz) {
            return false;
        }
        if (gXG4ColVar.colBox.max.y < pIn->min.y) {
            return false;
        }
        if (gXG4ColVar.colBox.max.z < pIn->min.z) {
            return false;
        }
        if (gXG4ColVar.colBox.min.x > pIn->max.x) {
            return false;
        }
        pOut->min.x = midx;
        pOut->min.y = pIn->min.y;
        pOut->min.z = pIn->min.z;
        pOut->max.x = pIn->max.x;
        pOut->max.y = midy;
        pOut->max.z = midz;
        return true;
    case 2:
        if (gXG4ColVar.colBox.max.y < midy) {
            return false;
        }
        if (gXG4ColVar.colBox.min.x > midx) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > midz) {
            return false;
        }
        if (gXG4ColVar.colBox.max.x < pIn->min.x) {
            return false;
        }
        if (gXG4ColVar.colBox.max.z < pIn->min.z) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > pIn->max.y) {
            return false;
        }
        pOut->min.x = pIn->min.x;
        pOut->min.y = midy;
        pOut->min.z = pIn->min.z;
        pOut->max.x = midx;
        pOut->max.y = pIn->max.y;
        pOut->max.z = midz;
        return true;
    case 3:
        if (gXG4ColVar.colBox.max.x < midx) {
            return false;
        }
        if (gXG4ColVar.colBox.max.y < midy) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > midz) {
            return false;
        }
        if (gXG4ColVar.colBox.max.z < pIn->min.z) {
            return false;
        }
        if (gXG4ColVar.colBox.min.x > pIn->max.x) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > pIn->max.y) {
            return false;
        }
        pOut->min.x = midx;
        pOut->min.y = midy;
        pOut->min.z = pIn->min.z;
        pOut->max.x = pIn->max.x;
        pOut->max.y = pIn->max.y;
        pOut->max.z = midz;
        return true;
    case 4:
        if (gXG4ColVar.colBox.max.z < midz) {
            return false;
        }
        if (gXG4ColVar.colBox.min.x > midx) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > midy) {
            return false;
        }
        if (gXG4ColVar.colBox.max.x < pIn->min.x) {
            return false;
        }
        if (gXG4ColVar.colBox.max.y < pIn->min.y) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > pIn->max.z) {
            return false;
        }
        pOut->min.x = pIn->min.x;
        pOut->min.y = pIn->min.y;
        pOut->min.z = midz;
        pOut->max.x = midx;
        pOut->max.y = midy;
        pOut->max.z = pIn->max.z;
        return true;
    case 5:
        if (gXG4ColVar.colBox.max.x < midx) {
            return false;
        }
        if (gXG4ColVar.colBox.max.z < midz) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > midy) {
            return false;
        }
        if (gXG4ColVar.colBox.max.y < pIn->min.y) {
            return false;
        }
        if (gXG4ColVar.colBox.min.x > pIn->max.x) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > pIn->max.z) {
            return false;
        }
        pOut->min.x = midx;
        pOut->min.y = pIn->min.y;
        pOut->min.z = midz;
        pOut->max.x = pIn->max.x;
        pOut->max.y = midy;
        pOut->max.z = pIn->max.z;
        return true;
    case 6:
        if (gXG4ColVar.colBox.max.y < midy) {
            return false;
        }
        if (gXG4ColVar.colBox.max.z < midz) {
            return false;
        }
        if (gXG4ColVar.colBox.min.x > midx) {
            return false;
        }
        if (gXG4ColVar.colBox.max.x < pIn->min.x) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > pIn->max.y) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > pIn->max.z) {
            return false;
        }
        pOut->min.x = pIn->min.x;
        pOut->min.y = midy;
        pOut->min.z = midz;
        pOut->max.x = midx;
        pOut->max.y = pIn->max.y;
        pOut->max.z = pIn->max.z;
        return true;
    case 7:
        if (gXG4ColVar.colBox.max.x < midx) {
            return false;
        }
        if (gXG4ColVar.colBox.max.y < midy) {
            return false;
        }
        if (gXG4ColVar.colBox.max.z < midz) {
            return false;
        }
        if (gXG4ColVar.colBox.min.x > pIn->max.x) {
            return false;
        }
        if (gXG4ColVar.colBox.min.y > pIn->max.y) {
            return false;
        }
        if (gXG4ColVar.colBox.min.z > pIn->max.z) {
            return false;
        }
        pOut->min.x = midx;
        pOut->min.y = midy;
        pOut->min.z = midz;
        pOut->max.x = pIn->max.x;
        pOut->max.y = pIn->max.y;
        pOut->max.z = pIn->max.z;
        return true;
    }
    return false;
}

/*
================
XG4ColFindPolysApproxInBoxEx

XG4ColFindPolysApproxInBox for a node and all below it
================
*/
static bool XG4ColFindPolysApproxInBoxEx(sOctreeNode *pNode, sXG4ColBox *pNodeBox)
{
    sOctreeNode *pChild;
    sCompactColPoly *pPoly;
    sXG4ColBox childBox;
    unsigned int childBits;
    float midx;
    float midy;
    float midz;
    s32 *pPolyId;
    s32 polyId;
    int child;

    childBits = pNode->children;
    if (!childBits) {
        pPolyId = &gXG4ColVar.pPolyIdList[pNode->index];
        do {
            polyId = *pPolyId++;
            pPoly = &gXG4ColVar.pColPolyList[polyId];
            if (!pPoly->found) {
                gXG4ColVar.pPolysFound[gXG4ColVar.numPolysFound++] = pPoly;
                pPoly->found = 1;
            }
        } while (*pPolyId != -1);
        gXG4ColVar.numNodesFound++;
    } else {
        midx = (pNodeBox->min.x + pNodeBox->max.x) * 0.5f;
        midy = (pNodeBox->min.y + pNodeBox->max.y) * 0.5f;
        midz = (pNodeBox->min.z + pNodeBox->max.z) * 0.5f;
        pChild = &gXG4ColVar.pOctree[pNode->index];

        for (child = 0; child < 8; child++) {
            if (childBits & 1) {
                if (XG4ColChildBox(&childBox, pNodeBox, midx, midy, midz, child)) {
                    XG4ColFindPolysApproxInBoxEx(pChild, &childBox);
                }
                pChild++;
            }
            childBits >>= 1;
        }
    }
    return false;
}

/*
================
XG4ColGetLeaf

The leaf below pNode at the place colRecurX, Y, Z
================
*/
sOctreeNode *XG4ColGetLeaf(sOctreeNode *pNode)
{
    sOctreeNode *pChild;
    unsigned int child;
    unsigned int wantChild;
    unsigned int childBits;
    unsigned int rx;
    unsigned int ry;
    unsigned int rz;

    childBits = pNode->children;
    if (!childBits) {
        return pNode;
    }

    rx = gXG4ColVar.colRecurX;
    ry = gXG4ColVar.colRecurY;
    rz = gXG4ColVar.colRecurZ;

    // the top bit of each says in which half of the node the place is
    wantChild = ((rx >> 15) & 1) + ((ry >> 14) & 2) + ((rz >> 13) & 4);

    gXG4ColVar.colRecurX = rx << 1;
    gXG4ColVar.colRecurY = ry << 1;
    gXG4ColVar.colRecurZ = rz << 1;
    gXG4ColVar.colRecurs++;

    // only the children that have a bit in childBits are in the tree
    pChild = &gXG4ColVar.pOctree[pNode->index];
    for (child = 0; ; ) {
        if (childBits & 1) {
            if (child == wantChild) {
                return XG4ColGetLeaf(pChild);
            }
            pChild++;
            childBits >>= 1;
            child++;
        } else {
            if (child == wantChild) {
                return &gXG4ColVar.emptyNode;
            }
            childBits >>= 1;
            child++;
        }
    }
}

// The size of a node, as a part of the world's, by its depth in the tree
// BUG: the last two should be 1/32768 and 1/65536
const f32 gColRecurs[17] = {
    1.0f,
    1.0f / 2.0f,
    1.0f / 4.0f,
    1.0f / 8.0f,
    1.0f / 16.0f,
    1.0f / 32.0f,
    1.0f / 64.0f,
    1.0f / 128.0f,
    1.0f / 256.0f,
    1.0f / 512.0f,
    1.0f / 1024.0f,
    1.0f / 2048.0f,
    1.0f / 4096.0f,
    1.0f / 8192.0f,
    1.0f / 16384.0f,
    1.0f / 1920.0f,
    1.0f / 2048.0f
};

/*
================
XG4ColFindLeaf

The leaf at pPos, and its box
================
*/
sOctreeNode *XG4ColFindLeaf(sVec3 *pPos, sXG4ColBox *pNodeBox)
{
    sOctreeNode *pNode;
    sVec3 v;
    sVec3 w;
    unsigned int rx;
    unsigned int ry;
    unsigned int rz;

    Vec3_Sub(&v, pPos, &gXG4ColVar.worldMin);

    if (XG4ColPosInWorld(pPos)) {
        rx = (int) (v.x * gXG4ColVar.worldInv16Size.x);
        ry = (int) (v.y * gXG4ColVar.worldInv16Size.y);
        rz = (int) (v.z * gXG4ColVar.worldInv16Size.z);

        gXG4ColVar.colRecurX = rx;
        gXG4ColVar.colRecurY = ry;
        gXG4ColVar.colRecurZ = rz;
        gXG4ColVar.colRecurs = 0;
        gXG4ColVar.colPos = *pPos;

        pNode = XG4ColGetLeaf(gXG4ColVar.pOctree);

        rx >>= 16 - gXG4ColVar.colRecurs;
        ry >>= 16 - gXG4ColVar.colRecurs;
        rz >>= 16 - gXG4ColVar.colRecurs;

        Vec3_ScaleCopy(&w, &gXG4ColVar.worldSize, gColRecurs[gXG4ColVar.colRecurs]);

        pNodeBox->min.x = gXG4ColVar.worldMin.x + rx * w.x - 0.01f;
        pNodeBox->min.y = gXG4ColVar.worldMin.y + ry * w.y - 0.01f;
        pNodeBox->min.z = gXG4ColVar.worldMin.z + rz * w.z - 0.01f;
        pNodeBox->max.x = pNodeBox->min.x + w.x + 0.02f;
        pNodeBox->max.y = pNodeBox->min.y + w.y + 0.02f;
        pNodeBox->max.z = pNodeBox->min.z + w.z + 0.02f;

        return pNode;
    } else {
        Vec3_Set(&pNodeBox->min, 0.0f, 0.0f, 0.0f);
        Vec3_Set(&pNodeBox->max, 0.0f, 0.0f, 0.0f);
        return NULL;
    }
}

/*
================
XG4ColResetFoundPolyList

Empties the list of the polygons that were found
================
*/
void XG4ColResetFoundPolyList(void)
{
    sCompactColPoly *pPoly;
    int i;

    for (i = 0; i < gXG4ColVar.numPolysFound; i++) {
        pPoly = gXG4ColVar.pPolysFound[i];
        pPoly->found = 0;
    }
    gXG4ColVar.numPolysFound = 0;
    gXG4ColVar.numNodesFound = 0;
}

/*
================
XG4ColFindPolysApproxInBox

Puts the polygons of all leaves that the box touches into pPolysFound
================
*/
int XG4ColFindPolysApproxInBox(sVec3 *pMin, sVec3 *pMax)
{
    sXG4ColBox nodeBox;

    XG4ColResetFoundPolyList();
    nodeBox.min = gXG4ColVar.worldMin;
    nodeBox.max = gXG4ColVar.worldMax;
    gXG4ColVar.colBox.min = *pMin;
    gXG4ColVar.colBox.max = *pMax;

    if (!gXG4ColVar.pOctree) {
        return 0;
    }
    XG4ColFindPolysApproxInBoxEx(gXG4ColVar.pOctree, &nodeBox);
    return gXG4ColVar.numPolysFound;
}

/*
================
XG4ColTypeColour

The colour in which XG4ColRenderPoly draws a type of polygon
================
*/
static inline void XG4ColTypeColour(int type, u8 *r, u8 *g, u8 *b)                                 // our name
{
    if (type >= 1 && type <= 3) {
        *r = 0;
        *g = 64;
        *b = 0;
    } else if (type == 4) {
        *r = 64;
        *g = 0;
        *b = 0;
    } else if (type >= 5 && type <= 6) {
        *r = 62;
        *g = 52;
        *b = 0;
    } else if (type >= 10 && type <= 25) {
        *r = 62;
        *g = 40;
        *b = 0;
    } else if (type >= 30 && type <= 35) {
        *r = 0;
        *g = 0;
        *b = 64;
    } else if (type == TRACK_TRIGGER_DEATH) {
        *r = 62;
        *g = 0;
        *b = 52;
    } else if (type >= 40 && type <= 59) {
        *r = 0;
        *g = 62;
        *b = 62;
    } else {
        *r = 62;
        *g = 40;
        *b = 0;
    }
}

/*
================
XG4ColRenderPoly

Draws a polygon, for a test
================
*/
void XG4ColRenderPoly(int polyId, bool solid, bool wireframe)
{
    sCompactColPoly *pPoly;
    sVec3 *pV0;
    sVec3 *pV1;
    sVec3 *pV2;
    u8 r;
    u8 g;
    u8 b;

    pPoly = &gXG4ColVar.pColPolyList[polyId];
    pV0 = XG4ColPolyV0(pPoly);
    pV1 = XG4ColPolyV1(pPoly);
    pV2 = XG4ColPolyV2(pPoly);
    XG4ColTypeColour(pPoly->type, &r, &g, &b);

    if (solid) {
        XColor(r, g, b, 255);
        XEdgeFlag(true);
        XVertexv(pV0);
        XColor(r, g, b, 255);
        XEdgeFlag(false);
        XVertexv(pV1);
        XColor(r, g, b, 255);
        XVertexv(pV2);
    }

    if (wireframe) {
        if (gXG4ColVar.bDebugRenderSolid) {
            r = 0;
            g = 0;
            b = 0;
        }
    }
}

/*
================
XG4ColDEBUGDrawColPolys

Draws the polygons near a place, for a test
================
*/
void XG4ColDEBUGDrawColPolys(sVec3 *pPos)
{
    int xmdNo;
    int polyId;
    int endId;

    if (!gXG4ColVar.pBCR) {
        return;
    }
    if (!gXG4ColVar.bDebugRenderSolid && !gXG4ColVar.bDebugRenderWireFrame && !gXG4ColVar.bDebugInfo) {
        return;
    }

    XMatrixMode(X_MODEL);
    XLoadIdentity();
    XEnable(X_TEXTURE_PASS_0);
    XSetTexture(0, NULL);
    XEnable(X_CLIPPING);
    if (gXG4ColVar.bDebugRenderZTest) {
        XEnable(X_DEPTH_TEST);
    } else {
        XDisable(X_DEPTH_TEST);
    }
    XDepthOffset(0.0f);
    XEnable(X_BLEND);
    XBlendFunc(0, X_BLEND_ADDITIVE);
    XBegin(X_TRIANGLE_STRIP);

    {
        sVec3 min;    // unused in the original as well
        sVec3 max;    // unused in the original as well

        LOST_MACRO();

        if (gXG4ColVar.pDebugPoly) {
            polyId = gXG4ColVar.pDebugPoly - gXG4ColVar.pColPolyList;
            if (polyId >= 0 && polyId < gXG4ColVar.numColPolys) {
                XG4ColRenderPoly(polyId, true, true);
            }
        }

        if (gXG4ColVar.bDebugRenderSolid || gXG4ColVar.bDebugRenderWireFrame) {
            for (xmdNo = 0; xmdNo < gXG4ColVar.pBCR->numColXmds; xmdNo++) {
                polyId = gXG4ColVar.pBCR->pColXmdList[xmdNo].firstPoly;
                if (Vec3_SquareDistance(XG4ColPolyV0(&gXG4ColVar.pColPolyList[polyId]), pPos) > 1000.0f * 1000.0f) {
                    continue;
                }

                endId = polyId + gXG4ColVar.pBCR->pColXmdList[xmdNo].numPolys;
                for (; polyId < endId; polyId++) {
                    if (Vec3_SquareDistance(XG4ColPolyV0(&gXG4ColVar.pColPolyList[polyId]), pPos) < 200.0f * 200.0f
                            || Vec3_SquareDistance(XG4ColPolyV1(&gXG4ColVar.pColPolyList[polyId]), pPos) < 200.0f * 200.0f
                            || Vec3_SquareDistance(XG4ColPolyV2(&gXG4ColVar.pColPolyList[polyId]), pPos) < 200.0f * 200.0f) {
                        XG4ColRenderPoly(polyId, gXG4ColVar.bDebugRenderSolid, gXG4ColVar.bDebugRenderWireFrame);
                    }
                }
            }
        }
    }
    XEnd();
}
