// xsimple_ps2.c -- draws single vertices, collected in a list of 64

#include "common.h"
#include "maths/inc/vecmat.h"
#include "xdma_ps2.inl"

sXSimpleClass gXSimpleClass = { 0 };

/*
================
XSimpleFlush

Draws the vertices that were collected, with arrays that point into the list. The arrays of the caller are put back
================
*/
void XSimpleFlush(void)
{
    sXSimpleClass *pXSimple = &gXSimpleClass;
    sXClass *pXClass = &gXClass;
    f32 *pOldVertexPtr;
    f32 *pOldNormalPtr;
    u8 *pOldColorPtr;
    s8 *pOldEdgeFlagPtr;
    f32 *pOldTexCoordPtr[4];
    u32 oldVertexStride;
    u32 oldNormalStride;
    u32 oldColorStride;
    u32 oldEdgeFlagStride;
    u32 oldTexCoordStride[4];
    s32 i;

    pOldVertexPtr = pXClass->pVertexArray;
    pOldNormalPtr = pXClass->pNormalArray;
    pOldColorPtr = pXClass->pColorArray;
    pOldEdgeFlagPtr = pXClass->pEdgeFlagArray;
    for (i = 0; i < 4; i++) {
        pOldTexCoordPtr[i] = pXClass->pTexCoordArray[i];
    }

    oldVertexStride = pXClass->vertexArrayStride;
    oldNormalStride = pXClass->normalArrayStride;
    oldColorStride = pXClass->colorArrayStride;
    oldEdgeFlagStride = pXClass->edgeFlagArrayStride;
    for (i = 0; i < 4; i++) {
        oldTexCoordStride[i] = pXClass->texCoordArrayStride[i];
    }

    pXClass->pVertexArray = &pXSimple->VertexList[0].pos.x;
    pXClass->pNormalArray = &pXSimple->VertexList[0].normal.x;
    pXClass->pColorArray = (u8 *) &pXSimple->VertexList[0].colour;
    pXClass->pEdgeFlagArray = &pXSimple->VertexList[0].edgeFlag;
    for (i = 0; i < 4; i++) {
        pXClass->pTexCoordArray[i] = &pXSimple->VertexList[0].texcoord[i].x;
    }
    pXClass->vertexArrayStride = sizeof(pXSimple->VertexList[0]);
    pXClass->normalArrayStride = sizeof(pXSimple->VertexList[0]);
    pXClass->colorArrayStride = sizeof(pXSimple->VertexList[0]);
    pXClass->edgeFlagArrayStride = sizeof(pXSimple->VertexList[0]);
    for (i = 0; i < 4; i++) {
        pXClass->texCoordArrayStride[i] = sizeof(pXSimple->VertexList[0]);
    }

    XDrawArrays(pXSimple->prim, 0, pXSimple->index);

    pXClass->pVertexArray = pOldVertexPtr;
    pXClass->pNormalArray = pOldNormalPtr;
    pXClass->pColorArray = pOldColorPtr;
    pXClass->pEdgeFlagArray = pOldEdgeFlagPtr;
    for (i = 0; i < 4; i++) {
        pXClass->pTexCoordArray[i] = pOldTexCoordPtr[i];
    }

    pXClass->vertexArrayStride = oldVertexStride;
    pXClass->normalArrayStride = oldNormalStride;
    pXClass->colorArrayStride = oldColorStride;
    pXClass->edgeFlagArrayStride = oldEdgeFlagStride;
    for (i = 0; i < 4; i++) {
        pXClass->texCoordArrayStride[i] = oldTexCoordStride[i];
    }

    pXSimple->index = 0;
}
