// xarrays_ps2.c -- vertex arrays: draws them, and builds a model from them (PS2)

#include "common.h"
#include "xmem_ps2.inl"
#include "maths/inc/vecmat.h"
#include "xlibvu0_ps2.inl"
#include "xdma_ps2.inl"

s32 gShowDrawArrays = 1;

/*
================
XArrayInit

Forgets all arrays
================
*/
void XArrayInit(void)
{
    sXClass *pXClass = &gXClass;
    s32 i;

    pXClass->pColorArray = NULL;
    pXClass->colorArrayStride = 0;
    pXClass->pEdgeFlagArray = NULL;
    pXClass->edgeFlagArrayStride = 0;
    pXClass->pNormalArray = NULL;
    pXClass->normalArrayStride = 0;
    for (i = 0; i < 4; i++) {
        pXClass->pTexCoordArray[i] = NULL;
        pXClass->texCoordArrayStride[i] = 0;
    }
    pXClass->pVertexArray = NULL;
    pXClass->vertexArrayStride = 0;
}

/*
================
XVertexPointer

Sets the array of the positions, and the distance in bytes from one to the next. NULL is none
================
*/
void XVertexPointer(f32 *pPtr, s32 stride)
{
    sXClass *pXClass = &gXClass;

    if (pPtr) {
        pXClass->pVertexArray = pPtr;
        pXClass->vertexArrayStride = stride;
    } else {
        pXClass->pVertexArray = NULL;
        pXClass->vertexArrayStride = 0;
    }
}

/*
================
XColorPointer

The same for the colours
================
*/
void XColorPointer(u8 *pPtr, s32 stride)
{
    sXClass *pXClass = &gXClass;

    if (pPtr) {
        pXClass->pColorArray = pPtr;
        pXClass->colorArrayStride = stride;
    } else {
        pXClass->pColorArray = NULL;
        pXClass->colorArrayStride = 0;
    }
}

/*
================
XTexCoordPointer

The same for the texture coordinates of a pass
================
*/
void XTexCoordPointer(s32 pass, f32 *pPtr, s32 stride)
{
    sXClass *pXClass = &gXClass;

    if (pPtr) {
        pXClass->pTexCoordArray[pass] = pPtr;
        pXClass->texCoordArrayStride[pass] = stride;
    } else {
        pXClass->pTexCoordArray[pass] = NULL;
        pXClass->texCoordArrayStride[pass] = 0;
    }
}

/*
================
XNormalPointer

The same for the normals
================
*/
void XNormalPointer(f32 *pPtr, s32 stride)
{
    sXClass *pXClass = &gXClass;

    if (pPtr) {
        pXClass->pNormalArray = pPtr;
        pXClass->normalArrayStride = stride;
    } else {
        pXClass->pNormalArray = NULL;
        pXClass->normalArrayStride = 0;
    }
}

/*
================
XEdgeFlagPointer

The same for the flags that start a new strip
================
*/
void XEdgeFlagPointer(s8 *pPtr, s32 stride)
{
    sXClass *pXClass = &gXClass;

    if (pPtr) {
        pXClass->pEdgeFlagArray = pPtr;
        pXClass->edgeFlagArrayStride = stride;
    } else {
        pXClass->pEdgeFlagArray = NULL;
        pXClass->edgeFlagArrayStride = 0;
    }
}

/*
================
XBuildXMDFromArrays

Makes a model from the arrays. With persist set it stays, else it is gone after the frame. first isn't used.
A 1.0 with bit 15 set, 0x3F808000, tells the VU1 program to draw no triangle at a vertex
================
*/
static sXMD *XBuildXMDFromArrays(eXPrimitive prim, s32 first, s32 count, s32 persist)
{
    sXClass *pXClass = &gXClass;
    sXMDMat *pMat;
    sXMD *pXMD;
    s32 pass;
    s32 i;
    f32 *pSrc;
    f32 *pDst;
    u8 *pSrc8;
    u8 *pEdge;
    s32 setAdc;
    u8 *pData;
    s32 size;
    s32 numPasses;

    if (prim != X_TRIANGLES && prim != X_TRIANGLE_STRIP) {
        return NULL;
    }

    for (numPasses = 0; numPasses < 4; numPasses++) {
        if (pXClass->renderState[X_TEXTURE_PASS_0 + numPasses] == 0) {
            break;
        }
    }

    size = 144;
    size += ((count * 16 + 15) & 0xFFFFFFF0) * 3;
    size += numPasses * ((count * 16 + 15) & 0xFFFFFFF0);

    if (persist) {
        pData = NULL;
        MemBlockAllocLo((memHandle *) &pData, size);
    } else {
        pData = XMemAlloc(size);
    }
    if (!pData) {
        return NULL;
    }

    pXMD = (sXMD *) pData;
    pData += 32;

    pMat = (sXMDMat *) pData;
    pData += 112;

    pXMD->triangles = 0;
    pXMD->vertices = count;
    pXMD->pFixups = NULL;
    pXMD->flags = 0;
    pXMD->materials = 1;
    pXMD->pMaterialList[0] = pMat;

    for (pMat->numPasses = 0; pMat->numPasses < numPasses; pMat->numPasses++) {
        pMat->vertices = count;
        pMat->selfIllumination = 0.0f;
        pMat->pass[pMat->numPasses].pTexture = pXClass->pTexture[pMat->numPasses];
        pMat->pass[pMat->numPasses].blend = pXClass->blendFunc[pMat->numPasses];
        pMat->pass[pMat->numPasses].texCoordMode = pXClass->texCoordMode[pMat->numPasses];
    }

    pMat->flags = 0;

    pMat->format.flexible.pXYZ = (f32 *) pData;
    pData = &pData[count * 16];
    pMat->format.flexible.pNorm = (f32 *) pData;
    pData = &pData[count * 16];
    pMat->format.flexible.pRGB = (f32 *) pData;
    pData = &pData[count * 16];
    for (pass = 0; pass < pMat->numPasses; pass++) {
        pMat->format.flexible.pUV[pass] = (f32 *) pData;
        pData = &pData[count * 16];
    }

    pSrc = pXClass->pVertexArray;
    pDst = pMat->format.flexible.pXYZ;
    for (i = 0; i < count; i++) {
        pDst[0] = pSrc[0];
        pDst[1] = pSrc[1];
        pDst[2] = pSrc[2];
        pDst += 4;
        pSrc = (f32 *) ((int) pSrc + pXClass->vertexArrayStride);
    }

    if (pXClass->pNormalArray) {
        pSrc = pXClass->pNormalArray;
        pDst = pMat->format.flexible.pNorm;
        pEdge = (u8 *) pXClass->pEdgeFlagArray;
        setAdc = 0;
        if (pEdge) {
            for (i = 0; i < count; i++) {
                if (*pEdge || (prim == X_TRIANGLES && i % 3 == 0)) {
                    setAdc = 2;
                }
                pDst[0] = pSrc[0];
                pDst[1] = pSrc[1];
                pDst[2] = pSrc[2];
                if (setAdc) {
                    ((u32 *) pDst)[3] = 0x3F808000;
                } else {
                    ((u32 *) pDst)[3] = 0x3F800000;
                }
                pDst += 4;
                pSrc = (f32 *) ((int) pSrc + pXClass->normalArrayStride);
                pEdge = &pEdge[pXClass->edgeFlagArrayStride];

                if (setAdc) {
                    setAdc--;
                }
            }
        } else {
            for (i = 0; i < count; i++) {
                pDst[0] = pSrc[0];
                pDst[1] = pSrc[1];
                pDst[2] = pSrc[2];
                ((u32 *) pDst)[3] = 0x3F808000;
                pDst += 4;
                pSrc = (f32 *) ((int) pSrc + pXClass->normalArrayStride);
            }
        }
    }

    if (pXClass->pColorArray) {
        pSrc8 = pXClass->pColorArray;
        pDst = pMat->format.flexible.pRGB;
        for (i = 0; i < count; i++) {
            if (pXClass->textureSet) {
                ((u32 *) pDst)[0] = pSrc8[0] >> 1;
                ((u32 *) pDst)[1] = pSrc8[1] >> 1;
                ((u32 *) pDst)[2] = pSrc8[2] >> 1;
                ((u32 *) pDst)[3] = pSrc8[3] >> 1;
            } else {
                ((u32 *) pDst)[0] = pSrc8[0];
                ((u32 *) pDst)[1] = pSrc8[1];
                ((u32 *) pDst)[2] = pSrc8[2];
                ((u32 *) pDst)[3] = pSrc8[3];
            }
            pDst += 4;
            pSrc8 = &pSrc8[pXClass->colorArrayStride];
        }
    } else {
        pDst = pMat->format.flexible.pRGB;
        for (i = 0; i < count; i++) {
            ((u32 *) pDst)[0] = 128;
            ((u32 *) pDst)[1] = 128;
            ((u32 *) pDst)[2] = 128;
            ((u32 *) pDst)[3] = 128;
            pDst += 4;
        }
    }

    for (pass = 0; pass < pMat->numPasses; pass++) {
        for (i = 0; i < count; i++) {
            if (pXClass->pTexCoordArray[pass]) {
                pSrc = pXClass->pTexCoordArray[pass];
                pDst = pMat->format.flexible.pUV[pass];
                pEdge = (u8 *) pXClass->pEdgeFlagArray;
                setAdc = 0;
                if (pEdge) {
                    for (i = 0; i < count; i++) {
                        if (*pEdge || (prim == X_TRIANGLES && i % 3 == 0)) {
                            setAdc = 2;
                        }
                        pDst[0] = pSrc[0];
                        pDst[1] = pSrc[1];
                        pDst[2] = 1.0f;
                        if (setAdc) {
                            ((u32 *) pDst)[3] = 0x3F808000;
                        } else {
                            ((u32 *) pDst)[3] = 0x3F800000;
                        }
                        pDst += 4;
                        pSrc = (f32 *) ((int) pSrc + pXClass->texCoordArrayStride[pass]);
                        pEdge = &pEdge[pXClass->edgeFlagArrayStride];

                        if (setAdc) {
                            setAdc--;
                        }
                    }
                } else {
                    for (i = 0; i < count; i++) {
                        pDst[0] = pSrc[0];
                        pDst[1] = pSrc[1];
                        pDst[2] = 1.0f;
                        ((u32 *) pDst)[3] = 0x3F800000;
                        pDst += 4;
                        pSrc = (f32 *) ((int) pSrc + pXClass->texCoordArrayStride[pass]);
                    }
                }
            } else {
                pDst = pMat->format.flexible.pUV[pass];
                pEdge = (u8 *) pXClass->pEdgeFlagArray;
                setAdc = 0;
                if (pEdge) {
                    for (i = 0; i < count; i++) {
                        if (*pEdge || (prim == X_TRIANGLES && i % 3 == 0)) {
                            setAdc = 2;
                        }
                        pDst[0] = 0.0f;
                        pDst[1] = 0.0f;
                        pDst[2] = 1.0f;
                        if (setAdc) {
                            ((u32 *) pDst)[3] = 0x3F808000;
                        } else {
                            ((u32 *) pDst)[3] = 0x3F800000;
                        }
                        pDst += 4;
                        pEdge = &pEdge[pXClass->edgeFlagArrayStride];

                        if (setAdc) {
                            setAdc--;
                        }
                    }
                } else {
                    for (i = 0; i < count; i++) {
                        pDst[0] = 0.0f;
                        pDst[1] = 0.0f;
                        pDst[2] = 1.0f;
                        ((u32 *) pDst)[3] = 0x3F800000;
                        pDst += 4;
                    }
                }
            }
        }
    }

    return pXMD;
}

/*
================
XBuildLineXMDFromArrays

The same for lines and points
================
*/
static sXMD *XBuildLineXMDFromArrays(eXPrimitive prim, s32 first, s32 count, s32 persist)
{
    sXClass *pXClass = &gXClass;
    sXMDMat *pMat;
    sXMD *pXMD;
    s32 pass;
    s32 i;
    s32 k;
    f32 *pSrc;
    f32 *pDst;
    u8 *pSrc8;
    s32 setAdc;
    s32 adcReset;
    u8 *pData;
    s32 size;
    s32 numPasses;

    if (prim == X_LINES) {
        // a triangle for each line, with its first vertex twice
        count = count * 3 / 2;
        adcReset = 2;
    } else if (prim == X_LINE_STRIP) {
        adcReset = 0;
    } else if (prim == X_POINTS) {
        adcReset = 0;
    } else {
        return NULL;
    }

    for (numPasses = 0; numPasses < 4; numPasses++) {
        if (pXClass->renderState[X_TEXTURE_PASS_0 + numPasses] == 0) {
            break;
        }
    }

    size = 144;
    size += ((count * 16 + 15) & 0xFFFFFFF0) * 3;
    size += numPasses * ((count * 16 + 15) & 0xFFFFFFF0);

    if (persist) {
        pData = NULL;
        MemBlockAllocLo((memHandle *) &pData, size);
    } else {
        pData = XMemAlloc(size);
        if (!pData) {
            return NULL;
        }
    }

    pXMD = (sXMD *) pData;
    pData += 32;

    pMat = (sXMDMat *) pData;
    pData += 112;

    pXMD->triangles = 0;
    pXMD->vertices = count;
    pXMD->pFixups = NULL;
    pXMD->flags = 0;
    pXMD->materials = 1;
    pXMD->pMaterialList[0] = pMat;

    for (pMat->numPasses = 0; pMat->numPasses < numPasses; pMat->numPasses++) {
        pMat->vertices = count;
        pMat->selfIllumination = 0.0f;
        pMat->pass[pMat->numPasses].pTexture = pXClass->pTexture[pMat->numPasses];
        pMat->pass[pMat->numPasses].blend = pXClass->blendFunc[pMat->numPasses];
        pMat->pass[pMat->numPasses].texCoordMode = pXClass->texCoordMode[pMat->numPasses];
    }

    pMat->format.flexible.pXYZ = (f32 *) pData;
    pData = &pData[count * 16];
    pMat->format.flexible.pNorm = (f32 *) pData;
    pData = &pData[count * 16];
    pMat->format.flexible.pRGB = (f32 *) pData;
    pData = &pData[count * 16];
    for (pass = 0; pass < pMat->numPasses; pass++) {
        pMat->format.flexible.pUV[pass] = (f32 *) pData;
        pData = &pData[count * 16];
    }

    // for lines, k says which vertex of the triangle comes next; the first doesn't go on in the source
    pSrc = pXClass->pVertexArray;
    pDst = pMat->format.flexible.pXYZ;
    if (prim == X_LINES) {
        k = 0;
        for (i = 0; i < count; i++) {
            pDst[0] = pSrc[0];
            pDst[1] = pSrc[1];
            pDst[2] = pSrc[2];
            pDst += 4;
            if (k) {
                pSrc = (f32 *) ((int) pSrc + pXClass->vertexArrayStride);
            }
            if (++k > 2) {
                k = 0;
            }
        }
    } else if (prim == X_LINE_STRIP) {
        for (i = 0; i < count; i++) {
            pDst[0] = pSrc[0];
            pDst[1] = pSrc[1];
            pDst[2] = pSrc[2];
            pDst += 4;
            pSrc = (f32 *) ((int) pSrc + pXClass->vertexArrayStride);
        }
    } else if (prim == X_POINTS) {
        for (i = 0; i < count; i++) {
            pDst[0] = pSrc[0];
            pDst[1] = pSrc[1];
            pDst[2] = pSrc[2];
            pDst += 4;
            pSrc = (f32 *) ((int) pSrc + pXClass->vertexArrayStride);
        }
    }

    if (pXClass->pNormalArray) {
        pSrc = pXClass->pNormalArray;
        pDst = pMat->format.flexible.pNorm;
        setAdc = adcReset;
        k = 0;
        for (i = 0; i < count; i++) {
            pDst[0] = pSrc[0];
            pDst[1] = pSrc[1];
            pDst[2] = pSrc[2];
            if (setAdc) {
                ((u32 *) pDst)[3] = 0x3F808000;
            } else {
                ((u32 *) pDst)[3] = 0x3F800000;
            }
            pDst += 4;
            if (k > 0) {
                pSrc = (f32 *) ((int) pSrc + pXClass->normalArrayStride);
            }
            if (++k > 2) {
                k = 0;
            }

            if (setAdc) {
                setAdc--;
            } else {
                setAdc = adcReset;
            }
        }
    }

    if (pXClass->pColorArray) {
        pSrc8 = pXClass->pColorArray;
        pDst = pMat->format.flexible.pRGB;
        k = 0;
        for (i = 0; i < count; i++) {
            if (pXClass->textureSet) {
                ((u32 *) pDst)[0] = pSrc8[0] >> 1;
                ((u32 *) pDst)[1] = pSrc8[1] >> 1;
                ((u32 *) pDst)[2] = pSrc8[2] >> 1;
                ((u32 *) pDst)[3] = pSrc8[3] >> 1;
            } else {
                ((u32 *) pDst)[0] = pSrc8[0];
                ((u32 *) pDst)[1] = pSrc8[1];
                ((u32 *) pDst)[2] = pSrc8[2];
                ((u32 *) pDst)[3] = pSrc8[3];
            }
            pDst += 4;
            if (k > 0) {
                pSrc8 = &pSrc8[pXClass->colorArrayStride];
            }
            if (++k > 2) {
                k = 0;
            }
        }
    } else {
        pDst = pMat->format.flexible.pRGB;
        for (i = 0; i < count; i++) {
            ((u32 *) pDst)[0] = 128;
            ((u32 *) pDst)[1] = 128;
            ((u32 *) pDst)[2] = 128;
            ((u32 *) pDst)[3] = 128;
            pDst += 4;
        }
    }

    for (pass = 0; pass < pMat->numPasses; pass++) {
        for (i = 0; i < count; i++) {
            if (pXClass->pTexCoordArray[pass]) {
                pSrc = pXClass->pTexCoordArray[pass];
                pDst = pMat->format.flexible.pUV[pass];
                setAdc = adcReset;
                k = 0;
                for (i = 0; i < count; i++) {
                    pDst[0] = pSrc[0];
                    pDst[1] = pSrc[1];
                    pDst[2] = 1.0f;
                    if (setAdc) {
                        ((u32 *) pDst)[3] = 0x3F808000;
                    } else {
                        ((u32 *) pDst)[3] = 0x3F800000;
                    }
                    pDst += 4;
                    if (k > 0) {
                        pSrc = (f32 *) ((int) pSrc + pXClass->texCoordArrayStride[pass]);
                    }
                    if (++k > 2) {
                        k = 0;
                    }

                    if (setAdc) {
                        setAdc--;
                    } else {
                        setAdc = adcReset;
                    }
                }
            } else {
                pDst = pMat->format.flexible.pUV[pass];
                setAdc = adcReset;
                for (i = 0; i < count; i++) {
                    pDst[0] = 0.0f;
                    pDst[1] = 0.0f;
                    pDst[2] = 1.0f;
                    if (setAdc) {
                        ((u32 *) pDst)[3] = 0x3F808000;
                    } else {
                        ((u32 *) pDst)[3] = 0x3F800000;
                    }
                    pDst += 4;

                    if (setAdc) {
                        setAdc--;
                    } else {
                        setAdc = adcReset;
                    }
                }
            }
        }
    }

    return pXMD;
}

/*
================
XMemFreeXMD

Frees a model that stays
================
*/
void XMemFreeXMD(sXMD *pXMD)
{
    MemBlockFree((memHandle *) &pXMD);
}

/*
================
XProjectAndClipLine

Does nothing
================
*/
void XProjectAndClipLine(sVec3 *pPos1, sVec3 *pPos2)
{
}

/*
================
XDrawArrays

Draws the arrays
================
*/
void XDrawArrays(eXPrimitive prim, s32 first, s32 count)
{
    sXMD *pXMD;

    if (prim == X_TRIANGLES || prim == X_TRIANGLE_STRIP) {
        pXMD = XBuildXMDFromArrays(prim, first, count, 0);
        if (prim == X_TRIANGLES) {
            gXClass.gsPrimType = 3;
        } else {
            gXClass.gsPrimType = 4;
        }
        if (pXMD) {
            XRenderObject(pXMD);
        }
    } else if (prim == X_LINE_STRIP) {
        pXMD = XBuildLineXMDFromArrays(X_LINE_STRIP, first, count, 0);
        if (pXMD) {
            gXClass.gsPrimType = 2;
            XRenderObject(pXMD);
            gXClass.gsPrimType = 4;
        }
    } else if (prim == X_LINES) {
        pXMD = XBuildLineXMDFromArrays(X_LINES, first, count, 0);
        if (pXMD) {
            gXClass.gsPrimType = 2;
            XRenderObject(pXMD);
            gXClass.gsPrimType = 4;
        }
    } else if (prim == X_POINTS) {
        pXMD = XBuildLineXMDFromArrays(X_POINTS, first, count, 0);
        if (pXMD) {
            gXClass.gsPrimType = 0;
            XRenderObject(pXMD);
            gXClass.gsPrimType = 4;
        }
    }
}

/*
================
XDrawArraysToXmd

Makes a model from the arrays that stays
================
*/
sXMD *XDrawArraysToXmd(eXPrimitive prim, s32 first, s32 count)
{
    return XBuildXMDFromArrays(prim, first, count, 1);
}
