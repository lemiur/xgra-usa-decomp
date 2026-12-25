// xrender_ps2.c -- sets up the VU1 programs for a model's lighting, fog, clipping and texturing, and sorts triangles by depth (PS2)

#include "common.h"
#include "xmath_ps2.inl"
#include "xrender_ps2.inl"
#include "xlibvu0_ps2.inl"
#include "xdma_ps2.inl"
#include "xmem_ps2.inl"
#include "maths/inc/vecmat.h"

u32 gXRenderWhite[1024] = { 0 };
u8 gConvertXCompToPS2Alpha[] = { 0, 4, 8, 6, 12, 14, 10, 2 };
u32 gConvertXCompToPS2Depth[] = { 0, 0, 0, 0, 0x60000, 0, 0x40000, 0x20000 };
sceVu0FVECTOR in = { -0.32079f, -0.26194f, -0.9102f, 1.0f };
sXMatrices gXMatrices;

/*
================
XRenderBuildTextureMatrixForTexGen

The matrix that makes texture coordinates from the normals as the camera sees them
================
*/
void XRenderBuildTextureMatrixForTexGen(float result[0][4], s32 pass)
{
    sceVu0FMATRIX texture;    // unused in the original as well
    sceVu0FMATRIX localView;
    sceVu0FVECTOR out;    // unused in the original as well

    XVu0MulMatrix(localView, (float (*)[4]) XGetView(), (float (*)[4]) XGetModel());

    result[0][0] = localView[0][0];
    result[0][1] = localView[0][1];
    result[0][2] = localView[0][2];
    result[0][3] = 0.0f;

    result[1][0] = localView[1][0];
    result[1][1] = localView[1][1];
    result[1][2] = localView[1][2];
    result[1][3] = 0.0f;

    result[2][0] = localView[2][0];
    result[2][1] = localView[2][1];
    result[2][2] = localView[2][2];
    result[2][3] = 0.0f;

    result[3][0] = 0.0f;
    result[3][1] = 0.0f;
    result[3][2] = 0.0f;
    result[3][3] = 1.0f;

    XVu0MulMatrix(result, (float (*)[4]) XGetTexture(pass), result);
}

/*
================
XRenderSetupVU

Chooses the VU1 program for the states that are set, and sends it its matrices and lights. Each program expects them in its own
order. pOffsets gets 2 for the programs that take texture coordinates and normals, and 1 for those that take one of the two:
pNeedNormals says which. pNeedFog says whether there is fog
================
*/
void XRenderSetupVU(s32 *pOffsets, s32 *pNeedNormals, s32 *pNeedFog, s32 useTexMat, eXTexCoordMode texCoordMode,
        s32 enableSpecular, s32 pass)
{
    sXClass *pXClass = &gXClass;
    sXMatrices *pXMatrices = &gXMatrices;
    u128 *pData;
    u128 *pDataStart;
    sceVu0FMATRIX texture;

    *pOffsets = 1;
    *pNeedNormals = 0;

    if (pXClass->renderState[X_CLIPPING]) {
        if (pXClass->renderState[X_FOG]) {
            if (!XDMAIsLoaded(X_VIF1, gXVU1ClipFogPaths)) {
                XDMALoadProg(X_VIF1, gXVU1ClipFogPaths);
            }

            *pNeedFog = 1;

            if (pXClass->renderState[X_LIGHTING]) {
                if (pXClass->lightingMode == X_LIGHT_DIRECTIONAL) {
                    if (useTexMat) {
                        XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                        pDataStart = pData = XMemAlloc(496);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, texture);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                        XRenderCopyMatrix(pData, pXMatrices->localClip);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 31, 0x8000, 0xC000000, 31);

                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XDMAAddMSCAL(X_VIF1, vuClipFogDirLightTexMat);
                            *pOffsets = 2;
                        } else if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                            XDMAAddMSCAL(X_VIF1, vuClipFogDirLightTexNormal);
                        } else {
                            XDMAAddMSCAL(X_VIF1, vuClipFogDirLightTexNormal);
                        }
                        *pNeedNormals = 1;
                    } else {
                        pDataStart = pData = XMemAlloc(432);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                        XRenderCopyMatrix(pData, pXMatrices->localClip);
                        pData += 4;
                        memcpy(pData, pXMatrices->clipScreen, sizeof(sceVu0FMATRIX));
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 27, 0x8000, 0xC000000, 27);
                        XDMAAddMSCAL(X_VIF1, vuClipFogDirLight);
                        *pOffsets = 2;
                        *pNeedNormals = 1;
                    }
                } else {
                    XVu0LightColorMatrix(pXMatrices->lightColor, pXClass->lights[1].color, pXClass->lights[2].color,
                            pXClass->lights[3].color, pXClass->lights[0].color);
                    XVu0ScaleVector(pXMatrices->lightColor[0], pXMatrices->lightColor[0], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[1], pXMatrices->lightColor[1], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[2], pXMatrices->lightColor[2], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[3], pXMatrices->lightColor[3], 255.0f);

                    XVu0SubVector(pXMatrices->localLight[0], pXClass->lights[1].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[0][3] = pXClass->lights[1].radius * pXClass->lights[1].radius;
                    pXMatrices->lightColor[0][3] = 1.0f / pXMatrices->localLight[0][3];
                    XVu0SubVector(pXMatrices->localLight[1], pXClass->lights[2].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[1][3] = pXClass->lights[2].radius * pXClass->lights[2].radius;
                    pXMatrices->lightColor[1][3] = 1.0f / pXMatrices->localLight[1][3];
                    XVu0SubVector(pXMatrices->localLight[2], pXClass->lights[3].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[2][3] = pXClass->lights[3].radius * pXClass->lights[3].radius;
                    pXMatrices->lightColor[2][3] = 1.0f / pXMatrices->localLight[2][3];

                    if (useTexMat) {
                        XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                        pDataStart = pData = XMemAlloc(496);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, texture);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                        XRenderCopyMatrix(pData, pXMatrices->localClip);
                        pData += 4;
                        memcpy(pData, pXMatrices->clipScreen, sizeof(sceVu0FMATRIX));
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 31, 0x8000, 0xC000000, 31);

                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XDMAAddMSCAL(X_VIF1, vuClipFogPointLight4TexMat);
                        } else if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                            XDMAAddMSCAL(X_VIF1, vuClipFogPointLight4TexNormal);
                            *pNeedNormals = 1;
                        } else {
                            XDMAAddMSCAL(X_VIF1, vuClipFogPointLight4TexNormal);
                            *pNeedNormals = 1;
                        }
                    } else {
                        pDataStart = pData = XMemAlloc(432);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                        XRenderCopyMatrix(pData, pXMatrices->localClip);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 27, 0x8000, 0xC000000, 27);
                        XDMAAddMSCAL(X_VIF1, vuClipFogPointLight4);
                    }
                }
            } else if (enableSpecular) {
                pDataStart = pData = XMemAlloc(352);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->localView);
                pData += 4;
                *pData++ = *(u128 *) pXClass->fogStore;
                *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                XRenderCopyMatrix(pData, pXMatrices->localClip);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                pData += 4;
                *(sVec3 *) pData = pXClass->specCamPos;
                pData++;
                *(sVec3 *) pData = pXClass->specLightDir;
                pData++;
                ((f32 *) pData)[0] = pXClass->specR;
                ((f32 *) pData)[1] = pXClass->specG;
                ((f32 *) pData)[2] = pXClass->specB;
                ((f32 *) pData)[3] = 10.0f;
                XDMAAddRefUnpack(X_VIF1, pDataStart, 22, 0x8000, 0xC000000, 22);
                XDMAAddMSCAL(X_VIF1, vuClipFogSpec);
                *pNeedNormals = 1;
                *pOffsets = 2;
            } else if (useTexMat) {
                XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                pDataStart = pData = XMemAlloc(368);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                XRenderCopyMatrix(pData, texture);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->localView);
                pData += 4;
                *pData++ = *(u128 *) pXClass->fogStore;
                *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                XRenderCopyMatrix(pData, pXMatrices->localClip);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                XDMAAddRefUnpack(X_VIF1, pDataStart, 23, 0x8000, 0xC000000, 23);

                if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                    XDMAAddMSCAL(X_VIF1, vuClipFogTexMat);
                } else if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                    XDMAAddMSCAL(X_VIF1, vuClipFogTexNormal);
                    *pNeedNormals = 1;
                } else {
                    XDMAAddMSCAL(X_VIF1, vuClipFogTexNormal);
                    *pNeedNormals = 1;
                }
            } else {
                pDataStart = pData = XMemAlloc(304);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->localView);
                pData += 4;
                *pData++ = *(u128 *) pXClass->fogStore;
                *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                XRenderCopyMatrix(pData, pXMatrices->localClip);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                XDMAAddRefUnpack(X_VIF1, pDataStart, 19, 0x8000, 0xC000000, 19);
                XDMAAddMSCAL(X_VIF1, vuClipFog);
            }
        } else {
            if (!XDMAIsLoaded(X_VIF1, gXVU1ClipPaths)) {
                XDMALoadProg(X_VIF1, gXVU1ClipPaths);
            }

            *pNeedFog = 0;

            if (pXClass->renderState[X_LIGHTING]) {
                if (pXClass->lightingMode == X_LIGHT_DIRECTIONAL) {
                    if (useTexMat) {
                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            pDataStart = pData = XMemAlloc(416);
                            if (!pData) {
                                return;
                            }
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->lightColor);
                            pData += 4;
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                            // localScreen, where the other clipped branches send localClip
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 26, 0x8000, 0xC000000, 26);
                            XDMAAddMSCAL(X_VIF1, vuClipDirLightTexMat);
                            *pOffsets = 2;
                            *pNeedNormals = 1;
                        } else {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            pDataStart = pData = XMemAlloc(480);
                            if (!pData) {
                                return;
                            }
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localView);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->lightColor);
                            pData += 4;
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                            // localScreen, where the other clipped branches send localClip
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 30, 0x8000, 0xC000000, 30);
                            if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                                XDMAAddMSCAL(X_VIF1, vuClipDirLightTexNormal);
                            } else {
                                XDMAAddMSCAL(X_VIF1, vuClipDirLightTexNormal);
                            }
                            *pNeedNormals = 1;
                        }
                    } else {
                        pDataStart = pData = XMemAlloc(352);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                        XRenderCopyMatrix(pData, pXMatrices->localClip);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 22, 0x8000, 0xC000000, 22);
                        XDMAAddMSCAL(X_VIF1, vuClipDirLight);
                        *pOffsets = 2;
                        *pNeedNormals = 1;
                    }
                } else {
                    XVu0LightColorMatrix(pXMatrices->lightColor, pXClass->lights[1].color, pXClass->lights[2].color,
                            pXClass->lights[3].color, pXClass->lights[0].color);
                    XVu0ScaleVector(pXMatrices->lightColor[0], pXMatrices->lightColor[0], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[1], pXMatrices->lightColor[1], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[2], pXMatrices->lightColor[2], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[3], pXMatrices->lightColor[3], 255.0f);

                    XVu0SubVector(pXMatrices->localLight[0], pXClass->lights[1].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[0][3] = pXClass->lights[1].radius * pXClass->lights[1].radius;
                    pXMatrices->lightColor[0][3] = 1.0f / pXMatrices->localLight[0][3];
                    XVu0SubVector(pXMatrices->localLight[1], pXClass->lights[2].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[1][3] = pXClass->lights[2].radius * pXClass->lights[2].radius;
                    pXMatrices->lightColor[1][3] = 1.0f / pXMatrices->localLight[1][3];
                    XVu0SubVector(pXMatrices->localLight[2], pXClass->lights[3].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[2][3] = pXClass->lights[3].radius * pXClass->lights[3].radius;
                    pXMatrices->lightColor[2][3] = 1.0f / pXMatrices->localLight[2][3];

                    if (useTexMat) {
                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            pDataStart = pData = XMemAlloc(416);
                            if (!pData) {
                                return;
                            }
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->lightColor);
                            pData += 4;
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                            XRenderCopyMatrix(pData, pXMatrices->localClip);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 26, 0x8000, 0xC000000, 26);
                            XDMAAddMSCAL(X_VIF1, vuClipPointLight4TexMat);
                        } else {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            pDataStart = pData = XMemAlloc(480);
                            if (!pData) {
                                return;
                            }
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localView);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->lightColor);
                            pData += 4;
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                            *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                            // localScreen, where the other clipped branches send localClip
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 30, 0x8000, 0xC000000, 30);
                            if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                                XDMAAddMSCAL(X_VIF1, vuClipPointLight4TexNormal);
                            } else {
                                XDMAAddMSCAL(X_VIF1, vuClipPointLight4TexNormal);
                            }
                            *pNeedNormals = 1;
                        }
                    } else {
                        pDataStart = pData = XMemAlloc(352);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                        *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                        XRenderCopyMatrix(pData, pXMatrices->localClip);
                        pData += 4;
                        memcpy(pData, pXMatrices->clipScreen, sizeof(sceVu0FMATRIX));
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 22, 0x8000, 0xC000000, 22);
                        XDMAAddMSCAL(X_VIF1, vuClipPointLight4);
                    }
                }
            } else if (enableSpecular) {
                pDataStart = pData = XMemAlloc(272);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                // localScreen, where the other clipped branches send localClip
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                pData += 4;
                *(sVec3 *) pData = pXClass->specCamPos;
                pData++;
                *(sVec3 *) pData = pXClass->specLightDir;
                pData++;
                ((f32 *) pData)[0] = pXClass->specR;
                ((f32 *) pData)[1] = pXClass->specG;
                ((f32 *) pData)[2] = pXClass->specB;
                ((f32 *) pData)[3] = 10.0f;
                XDMAAddRefUnpack(X_VIF1, pDataStart, 17, 0x8000, 0xC000000, 17);
                XDMAAddMSCAL(X_VIF1, vuClipSpec);
                *pNeedNormals = 1;
                *pOffsets = 2;
            } else if (useTexMat) {
                if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                    XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                    pDataStart = pData = XMemAlloc(288);
                    if (!pData) {
                        return;
                    }
                    XRenderCopyMatrix(pData, pXMatrices->localScreen);
                    pData += 4;
                    XRenderCopyMatrix(pData, texture);
                    pData += 4;
                    *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                    *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                    memcpy(pData, pXMatrices->localClip, sizeof(sceVu0FMATRIX));
                    pData += 4;
                    memcpy(pData, pXMatrices->clipScreen, sizeof(sceVu0FMATRIX));
                    XDMAAddRefUnpack(X_VIF1, pDataStart, 18, 0x8000, 0xC000000, 18);
                    XDMAAddMSCAL(X_VIF1, vuClipTexMat);
                } else {
                    XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                    pDataStart = pData = XMemAlloc(352);
                    if (!pData) {
                        return;
                    }
                    XRenderCopyMatrix(pData, pXMatrices->localScreen);
                    pData += 4;
                    // worldView, where the other branches send localView
                    XRenderCopyMatrix(pData, pXMatrices->worldView);
                    pData += 4;
                    XRenderCopyMatrix(pData, texture);
                    pData += 4;
                    *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                    *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                    XRenderCopyMatrix(pData, pXMatrices->localClip);
                    pData += 4;
                    XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                    XDMAAddRefUnpack(X_VIF1, pDataStart, 22, 0x8000, 0xC000000, 22);
                    if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                        XDMAAddMSCAL(X_VIF1, vuClipTexNormal);
                    } else {
                        XDMAAddMSCAL(X_VIF1, vuClipTexNormal);
                    }
                    *pNeedNormals = 1;
                }
            } else {
                pDataStart = pData = XMemAlloc(224);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                *pData++ = *(u128 *) &pXClass->keepRenderVars[0];
                *pData++ = *(u128 *) &pXClass->keepRenderVars[4];
                XRenderCopyMatrix(pData, pXMatrices->localClip);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->clipScreen);
                XDMAAddRefUnpack(X_VIF1, pDataStart, 14, 0x8000, 0xC000000, 14);
                XDMAAddMSCAL(X_VIF1, vuClip);
            }
        }
    } else {
        if (pXClass->renderState[X_FOG]) {
            if (!XDMAIsLoaded(X_VIF1, gXVU1NonClipFogPaths)) {
                XDMALoadProg(X_VIF1, gXVU1NonClipFogPaths);
            }

            *pNeedFog = 1;

            if (pXClass->renderState[X_LIGHTING]) {
                if (pXClass->lightingMode == X_LIGHT_DIRECTIONAL) {
                    if (useTexMat) {
                        XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                        pDataStart = pData = XMemAlloc(336);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, texture);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 21, 0x8000, 0xC000000, 21);

                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XDMAAddMSCAL(X_VIF1, vuFogDirLightTexMat);
                            *pOffsets = 2;
                        } else if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                            XDMAAddMSCAL(X_VIF1, vuFogDirLightTexNormal);
                        } else {
                            XDMAAddMSCAL(X_VIF1, vuFogDirLightTexNormal);
                        }
                        *pNeedNormals = 1;
                    } else {
                        pDataStart = pData = XMemAlloc(272);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 17, 0x8000, 0xC000000, 17);
                        XDMAAddMSCAL(X_VIF1, vuFogDirLight);
                        *pOffsets = 2;
                        *pNeedNormals = 1;
                    }
                } else {
                    XVu0LightColorMatrix(pXMatrices->lightColor, pXClass->lights[1].color, pXClass->lights[2].color,
                            pXClass->lights[3].color, pXClass->lights[0].color);
                    XVu0ScaleVector(pXMatrices->lightColor[0], pXMatrices->lightColor[0], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[1], pXMatrices->lightColor[1], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[2], pXMatrices->lightColor[2], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[3], pXMatrices->lightColor[3], 255.0f);

                    XVu0SubVector(pXMatrices->localLight[0], pXClass->lights[1].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[0][3] = pXClass->lights[1].radius * pXClass->lights[1].radius;
                    pXMatrices->lightColor[0][3] = 1.0f / pXMatrices->localLight[0][3];
                    XVu0SubVector(pXMatrices->localLight[1], pXClass->lights[2].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[1][3] = pXClass->lights[2].radius * pXClass->lights[2].radius;
                    pXMatrices->lightColor[1][3] = 1.0f / pXMatrices->localLight[1][3];
                    XVu0SubVector(pXMatrices->localLight[2], pXClass->lights[3].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[2][3] = pXClass->lights[3].radius * pXClass->lights[3].radius;
                    pXMatrices->lightColor[2][3] = 1.0f / pXMatrices->localLight[2][3];

                    if (useTexMat) {
                        XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                        pDataStart = pData = XMemAlloc(336);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, texture);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 21, 0x8000, 0xC000000, 21);

                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XDMAAddMSCAL(X_VIF1, vuFogPointLight4TexMat);
                        } else if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                            XDMAAddMSCAL(X_VIF1, vuFogPointLight4TexNormal);
                            *pNeedNormals = 1;
                        } else {
                            XDMAAddMSCAL(X_VIF1, vuFogPointLight4TexNormal);
                            *pNeedNormals = 1;
                        }
                    } else {
                        pDataStart = pData = XMemAlloc(272);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localView);
                        pData += 4;
                        *pData++ = *(u128 *) pXClass->fogStore;
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 17, 0x8000, 0xC000000, 17);
                        XDMAAddMSCAL(X_VIF1, vuFogPointLight4);
                    }
                }
            } else if (enableSpecular) {
                pDataStart = pData = XMemAlloc(192);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->localView);
                pData += 4;
                *pData++ = *(u128 *) pXClass->fogStore;
                *(sVec3 *) pData = pXClass->specCamPos;
                pData++;
                *(sVec3 *) pData = pXClass->specLightDir;
                pData++;
                ((f32 *) pData)[0] = pXClass->specR;
                ((f32 *) pData)[1] = pXClass->specG;
                ((f32 *) pData)[2] = pXClass->specB;
                ((f32 *) pData)[3] = 10.0f;
                XDMAAddRefUnpack(X_VIF1, pDataStart, 12, 0x8000, 0xC000000, 12);
                XDMAAddMSCAL(X_VIF1, vuFogSpec);
                *pNeedNormals = 1;
                *pOffsets = 2;
            } else if (useTexMat) {
                XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                pDataStart = pData = XMemAlloc(208);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                XRenderCopyMatrix(pData, texture);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->localView);
                pData += 4;
                *pData++ = *(u128 *) pXClass->fogStore;
                XDMAAddRefUnpack(X_VIF1, pDataStart, 13, 0x8000, 0xC000000, 13);

                if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                    XDMAAddMSCAL(X_VIF1, vuFogTexMat);
                } else if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                    XDMAAddMSCAL(X_VIF1, vuFogTexNormal);
                    *pNeedNormals = 1;
                } else {
                    XDMAAddMSCAL(X_VIF1, vuFogTexNormal);
                    *pNeedNormals = 1;
                }
            } else {
                pDataStart = pData = XMemAlloc(144);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                XRenderCopyMatrix(pData, pXMatrices->localView);
                pData += 4;
                *pData++ = *(u128 *) pXClass->fogStore;
                XDMAAddRefUnpack(X_VIF1, pDataStart, 9, 0x8000, 0xC000000, 9);
                XDMAAddMSCAL(X_VIF1, vuFog);
            }
        } else {
            if (!XDMAIsLoaded(X_VIF1, gXVU1NonClipPaths)) {
                XDMALoadProg(X_VIF1, gXVU1NonClipPaths);
            }

            *pNeedFog = 0;

            if (pXClass->renderState[X_LIGHTING]) {
                if (pXClass->lightingMode == X_LIGHT_DIRECTIONAL) {
                    if (useTexMat) {
                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            // BUG: the pointer is tested before it is set
                            if (!pData) {
                                return;
                            }
                            pDataStart = pData = XMemAlloc(256);
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            memcpy(pData, pXMatrices->lightColor, sizeof(sceVu0FMATRIX));
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 16, 0x8000, 0xC000000, 16);
                            XDMAAddMSCAL(X_VIF1, vuDirLightTexMat);
                            *pOffsets = 2;
                            *pNeedNormals = 1;
                        } else {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            pDataStart = pData = XMemAlloc(320);
                            if (!pData) {
                                return;
                            }
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localView);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->lightColor);
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 20, 0x8000, 0xC000000, 20);
                            if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                                XDMAAddMSCAL(X_VIF1, vuDirLightTexNormal);
                            } else {
                                XDMAAddMSCAL(X_VIF1, vuDirLightTexNormal);
                            }
                            *pNeedNormals = 1;
                        }
                    } else {
                        pDataStart = pData = XMemAlloc(192);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 12, 0x8000, 0xC000000, 12);
                        XDMAAddMSCAL(X_VIF1, vuDirLight);
                        *pOffsets = 2;
                        *pNeedNormals = 1;
                    }
                } else {
                    XVu0LightColorMatrix(pXMatrices->lightColor, pXClass->lights[1].color, pXClass->lights[2].color,
                            pXClass->lights[3].color, pXClass->lights[0].color);
                    XVu0ScaleVector(pXMatrices->lightColor[0], pXMatrices->lightColor[0], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[1], pXMatrices->lightColor[1], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[2], pXMatrices->lightColor[2], 255.0f);
                    XVu0ScaleVector(pXMatrices->lightColor[3], pXMatrices->lightColor[3], 255.0f);

                    XVu0SubVector(pXMatrices->localLight[0], pXClass->lights[1].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[0][3] = pXClass->lights[1].radius * pXClass->lights[1].radius;
                    pXMatrices->lightColor[0][3] = 1.0f / pXMatrices->localLight[0][3];
                    XVu0SubVector(pXMatrices->localLight[1], pXClass->lights[2].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[1][3] = pXClass->lights[2].radius * pXClass->lights[2].radius;
                    pXMatrices->lightColor[1][3] = 1.0f / pXMatrices->localLight[1][3];
                    XVu0SubVector(pXMatrices->localLight[2], pXClass->lights[3].direction, pXMatrices->localWorld[3]);
                    pXMatrices->localLight[2][3] = pXClass->lights[3].radius * pXClass->lights[3].radius;
                    pXMatrices->lightColor[2][3] = 1.0f / pXMatrices->localLight[2][3];

                    if (useTexMat) {
                        if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            pDataStart = pData = XMemAlloc(288);
                            if (!pData) {
                                return;
                            }
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            memcpy(pData, pXMatrices->lightColor, sizeof(sceVu0FMATRIX));
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 18, 0x8000, 0xC000000, 18);
                            XDMAAddMSCAL(X_VIF1, vuPointLight4TexMat);
                        } else {
                            XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                            pDataStart = pData = XMemAlloc(320);
                            if (!pData) {
                                return;
                            }
                            XRenderCopyMatrix(pData, pXMatrices->localScreen);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localView);
                            pData += 4;
                            XRenderCopyMatrix(pData, texture);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->localLight);
                            pData += 4;
                            XRenderCopyMatrix(pData, pXMatrices->lightColor);
                            XDMAAddRefUnpack(X_VIF1, pDataStart, 20, 0x8000, 0xC000000, 20);
                            if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                                XDMAAddMSCAL(X_VIF1, vuPointLight4TexNormal);
                            } else {
                                XDMAAddMSCAL(X_VIF1, vuPointLight4TexNormal);
                            }
                            *pNeedNormals = 1;
                        }
                    } else {
                        pDataStart = pData = XMemAlloc(192);
                        if (!pData) {
                            return;
                        }
                        XRenderCopyMatrix(pData, pXMatrices->localScreen);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->localLight);
                        pData += 4;
                        XRenderCopyMatrix(pData, pXMatrices->lightColor);
                        XDMAAddRefUnpack(X_VIF1, pDataStart, 12, 0x8000, 0xC000000, 12);
                        XDMAAddMSCAL(X_VIF1, vuPointLight4);
                    }
                }
            } else if (enableSpecular) {
                pDataStart = pData = XMemAlloc(112);
                if (!pData) {
                    return;
                }
                XRenderCopyMatrix(pData, pXMatrices->localScreen);
                pData += 4;
                *(sVec3 *) pData = pXClass->specCamPos;
                pData++;
                *(sVec3 *) pData = pXClass->specLightDir;
                pData++;
                ((f32 *) pData)[0] = pXClass->specR;
                ((f32 *) pData)[1] = pXClass->specG;
                ((f32 *) pData)[2] = pXClass->specB;
                ((f32 *) pData)[3] = 10.0f;
                XDMAAddRefUnpack(X_VIF1, pDataStart, 7, 0x8000, 0xC000000, 7);
                XDMAAddMSCAL(X_VIF1, vuSpec);
                *pNeedNormals = 1;
                *pOffsets = 2;
            } else if (useTexMat) {
                if (texCoordMode == X_TEXCOORD_PASS_THRU) {
                    XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                    // BUG: twice as much is written as is allocated and sent
                    pDataStart = pData = XMemAlloc(128);
                    if (!pData) {
                        return;
                    }
                    XRenderCopyMatrix(pData, pXMatrices->localScreen);
                    pData += 4;
                    XRenderCopyMatrix(pData, texture);
                    pData += 4;
                    XRenderCopyMatrix(pData, pXMatrices->localLight);
                    pData += 4;
                    XRenderCopyMatrix(pData, pXMatrices->lightColor);
                    XDMAAddRefUnpack(X_VIF1, pDataStart, 8, 0x8000, 0xC000000, 8);
                    XDMAAddMSCAL(X_VIF1, vuTexMat);
                } else {
                    XVu0CopyMatrix(texture, (float (*)[4]) XGetTexture(pass));

                    pDataStart = pData = XMemAlloc(192);
                    if (!pData) {
                        return;
                    }
                    XRenderCopyMatrix(pData, pXMatrices->localScreen);
                    pData += 4;
                    XRenderCopyMatrix(pData, pXMatrices->localView);
                    pData += 4;
                    XRenderCopyMatrix(pData, texture);
                    XDMAAddRefUnpack(X_VIF1, pDataStart, 12, 0x8000, 0xC000000, 12);
                    if (texCoordMode == X_TEXCOORD_USE_NORMAL) {
                        XDMAAddMSCAL(X_VIF1, vuTexNormal);
                    } else {
                        XDMAAddMSCAL(X_VIF1, vuTexNormal);
                    }
                    *pNeedNormals = 1;
                }
            } else {
                pDataStart = pData = XMemAlloc(64);
                if (!pData) {
                    return;
                }
                memcpy(pData, pXMatrices->localScreen, sizeof(sceVu0FMATRIX));
                XDMAAddRefUnpack(X_VIF1, pDataStart, 4, 0x8000, 0xC000000, 4);
                XDMAAddMSCAL(X_VIF1, vuTrans);
            }
        }
    }
}

/*
================
XRenderSortTris

Compares two triangles for qsort, the farthest first
================
*/
int XRenderSortTris(void *pA, void *pB)
{
    sPS2TriDepth *pTri1 = pA;
    sPS2TriDepth *pTri2 = pB;

    if (pTri1->depth < pTri2->depth) {
        return 1;
    }
    if (pTri2->depth < pTri1->depth) {
        return -1;
    }
    return 0;
}

/*
================
XRenderDepthSort

Sorts the triangles of a model by their distance to the camera, for blending. The pointers get the sorted copies
================
*/
void XRenderDepthSort(float (*localView)[4], f32 **ppXYZ, f32 **ppUV, f32 **ppRGB, f32 **ppNorm, s32 vertices)
{
    sXClass *pXClass = &gXClass;
    sPS2TriDepth *pTriDepth;
    f32 *pNewXYZ;
    f32 *pNewUV[4];
    f32 *pNewRGB;
    f32 *pNewNorm;
    s32 i;
    s32 uv;
    s32 triangles;
    f32 z;
    f32 *pUV;

    triangles = vertices / 3;

    pNewXYZ = XMemAlloc(vertices * 16);
    if (!pNewXYZ) {
        return;
    }
    pNewRGB = XMemAlloc(vertices * 16);
    if (!pNewRGB) {
        return;
    }
    if (*ppNorm) {
        pNewNorm = XMemAlloc(vertices * 16);
        if (!pNewNorm) {
            return;
        }
    } else {
        pNewNorm = NULL;
    }

    for (i = 0; i < 4; i++) {
        pUV = ppUV[i];

        if (pUV) {
            pNewUV[i] = XMemAlloc(vertices * 16);
            if (!pNewUV[i]) {
                return;
            }
            continue;
        }

        pNewUV[i] = NULL;
    }

    for (i = 0; i < vertices; i++) {
        z = localView[0][2] * (*ppXYZ)[i * 4] + localView[1][2] * (*ppXYZ)[i * 4 + 1] + localView[2][2]
                * (*ppXYZ)[i * 4 + 2] + localView[3][2];
        pNewXYZ[i * 4] = z;
    }

    pTriDepth = XMemAlloc(triangles * sizeof(sPS2TriDepth));
    if (!pTriDepth) {
        return;
    }
    for (i = 0; i < triangles; i++) {
        pTriDepth[i].depth = pNewXYZ[i * 12] + pNewXYZ[i * 12 + 4] + pNewXYZ[i * 12 + 8];
        pTriDepth[i].tri = i;
    }

    qsort(pTriDepth, triangles, sizeof(sPS2TriDepth), XRenderSortTris);

    for (i = 0; i < triangles; i++) {
        *(u_long128 *) &pNewXYZ[i * 12] = *(u_long128 *) &(*ppXYZ)[pTriDepth[i].tri * 12];
        *(u_long128 *) &pNewXYZ[(i * 3 + 1) * 4] = *(u_long128 *) &(*ppXYZ)[(pTriDepth[i].tri * 3 + 1) * 4];
        *(u_long128 *) &pNewXYZ[(i * 3 + 2) * 4] = *(u_long128 *) &(*ppXYZ)[(pTriDepth[i].tri * 3 + 2) * 4];
    }

    for (i = 0; i < triangles; i++) {
        *(u_long128 *) &pNewRGB[i * 12] = *(u_long128 *) &(*ppRGB)[pTriDepth[i].tri * 12];
        *(u_long128 *) &pNewRGB[(i * 3 + 1) * 4] = *(u_long128 *) &(*ppRGB)[(pTriDepth[i].tri * 3 + 1) * 4];
        *(u_long128 *) &pNewRGB[(i * 3 + 2) * 4] = *(u_long128 *) &(*ppRGB)[(pTriDepth[i].tri * 3 + 2) * 4];
    }

    if (pNewNorm) {
        for (i = 0; i < triangles; i++) {
            *(u_long128 *) &pNewNorm[i * 12] = *(u_long128 *) &(*ppNorm)[pTriDepth[i].tri * 12];
            *(u_long128 *) &pNewNorm[(i * 3 + 1) * 4] = *(u_long128 *) &(*ppNorm)[(pTriDepth[i].tri * 3 + 1) * 4];
            *(u_long128 *) &pNewNorm[(i * 3 + 2) * 4] = *(u_long128 *) &(*ppNorm)[(pTriDepth[i].tri * 3 + 2) * 4];
        }
    }

    for (uv = 0; uv < 4; uv++) {
        if (pNewUV[uv]) {
            for (i = 0; i < triangles; i++) {
                pUV = ppUV[uv];

                *(u_long128 *) &pNewUV[uv][i * 12] = *(u_long128 *) &pUV[pTriDepth[i].tri * 12];
                *(u_long128 *) &pNewUV[uv][(i * 3 + 1) * 4] = *(u_long128 *) &pUV[(pTriDepth[i].tri * 3 + 1) * 4];
                *(u_long128 *) &pNewUV[uv][(i * 3 + 2) * 4] = *(u_long128 *) &pUV[(pTriDepth[i].tri * 3 + 2) * 4];
            }
        }
    }

    *ppXYZ = pNewXYZ;
    *ppRGB = pNewRGB;
    *ppNorm = pNewNorm;
    ppUV[0] = pNewUV[0];
    ppUV[1] = pNewUV[1];
    ppUV[2] = pNewUV[2];
    ppUV[3] = pNewUV[3];
}

/*
================
XRenderDepthSortV2

The same for colours of one word each
================
*/
void XRenderDepthSortV2(float (*localView)[4], f32 **ppXYZ, f32 **ppUV, f32 **ppRGB, f32 **ppNorm, s32 vertices)
{
    sXClass *pXClass = &gXClass;
    sPS2TriDepth *pTriDepth;
    f32 *pNewXYZ;
    f32 *pNewUV[4];
    f32 *pNewRGB;
    f32 *pNewNorm;
    s32 i;
    s32 uv;
    s32 triangles;
    f32 z;
    f32 *pUV;

    triangles = vertices / 3;

    pNewXYZ = XMemAlloc(vertices * 16);
    if (!pNewXYZ) {
        return;
    }
    pNewRGB = XMemAlloc(vertices * 4);
    if (!pNewRGB) {
        return;
    }
    if (*ppNorm) {
        pNewNorm = XMemAlloc(vertices * 16);
        if (!pNewNorm) {
            return;
        }
    } else {
        pNewNorm = NULL;
    }

    for (i = 0; i < 4; i++) {
        pUV = ppUV[i];

        if (pUV) {
            pNewUV[i] = XMemAlloc(vertices * 16);
            if (!pNewUV[i]) {
                return;
            }
            continue;
        }

        pNewUV[i] = NULL;
    }

    for (i = 0; i < vertices; i++) {
        z = localView[0][2] * (*ppXYZ)[i * 4] + localView[1][2] * (*ppXYZ)[i * 4 + 1] + localView[2][2]
                * (*ppXYZ)[i * 4 + 2] + localView[3][2];
        pNewXYZ[i * 4] = z;
    }

    pTriDepth = XMemAlloc(triangles * sizeof(sPS2TriDepth));
    if (!pTriDepth) {
        return;
    }
    for (i = 0; i < triangles; i++) {
        pTriDepth[i].depth = pNewXYZ[i * 12] + pNewXYZ[i * 12 + 4] + pNewXYZ[i * 12 + 8];
        pTriDepth[i].tri = i;
    }

    qsort(pTriDepth, triangles, sizeof(sPS2TriDepth), XRenderSortTris);

    for (i = 0; i < triangles; i++) {
        *(u_long128 *) &pNewXYZ[i * 12] = *(u_long128 *) &(*ppXYZ)[pTriDepth[i].tri * 12];
        *(u_long128 *) &pNewXYZ[(i * 3 + 1) * 4] = *(u_long128 *) &(*ppXYZ)[(pTriDepth[i].tri * 3 + 1) * 4];
        *(u_long128 *) &pNewXYZ[(i * 3 + 2) * 4] = *(u_long128 *) &(*ppXYZ)[(pTriDepth[i].tri * 3 + 2) * 4];
    }

    for (i = 0; i < triangles; i++) {
        ((u32 *) pNewRGB)[i * 3] = ((u32 *) *ppRGB)[pTriDepth[i].tri * 3];
        ((u32 *) pNewRGB)[i * 3 + 1] = ((u32 *) *ppRGB)[pTriDepth[i].tri * 3 + 1];
        ((u32 *) pNewRGB)[i * 3 + 2] = ((u32 *) *ppRGB)[pTriDepth[i].tri * 3 + 2];
    }

    if (pNewNorm) {
        for (i = 0; i < triangles; i++) {
            *(u_long128 *) &pNewNorm[i * 12] = *(u_long128 *) &(*ppNorm)[pTriDepth[i].tri * 12];
            *(u_long128 *) &pNewNorm[(i * 3 + 1) * 4] = *(u_long128 *) &(*ppNorm)[(pTriDepth[i].tri * 3 + 1) * 4];
            *(u_long128 *) &pNewNorm[(i * 3 + 2) * 4] = *(u_long128 *) &(*ppNorm)[(pTriDepth[i].tri * 3 + 2) * 4];
        }
    }

    for (uv = 0; uv < 4; uv++) {
        if (pNewUV[uv]) {
            for (i = 0; i < triangles; i++) {
                pUV = ppUV[uv];

                *(u_long128 *) &pNewUV[uv][i * 12] = *(u_long128 *) &pUV[pTriDepth[i].tri * 12];
                *(u_long128 *) &pNewUV[uv][(i * 3 + 1) * 4] = *(u_long128 *) &pUV[(pTriDepth[i].tri * 3 + 1) * 4];
                *(u_long128 *) &pNewUV[uv][(i * 3 + 2) * 4] = *(u_long128 *) &pUV[(pTriDepth[i].tri * 3 + 2) * 4];
            }
        }
    }

    *ppXYZ = pNewXYZ;
    *ppRGB = pNewRGB;
    *ppNorm = pNewNorm;
    ppUV[0] = pNewUV[0];
    ppUV[1] = pNewUV[1];
    ppUV[2] = pNewUV[2];
    ppUV[3] = pNewUV[3];
}

s32 gDMATest = 0;

/*
================
XRenderGetModelViewMat

The matrix from the model to the camera
================
*/
void XRenderGetModelViewMat(sMat44 *pMat)
{
    sceVu0FMATRIX worldView;
    sceVu0FMATRIX localView;
    sceVu0FMATRIX localWorld;

    XVu0CopyMatrix(localWorld, (float (*)[4]) XGetModel());
    XVu0CopyMatrix(worldView, (float (*)[4]) XGetView());
    XVu0MulMatrixNegY(localView, worldView, localWorld);

    *pMat = *(sMat44 *) localView;
}

/*
================
XRenderGetViewScreenMat

The matrix from the camera to the screen
================
*/
void XRenderGetViewScreenMat(sMat44 *pMat)
{
    sXClass *pXClass = &gXClass;

    *pMat = *(sMat44 *) pXClass->projViewScreen;
}

/*
================
XRenderLine

Does nothing
================
*/
void XRenderLine(sXLineData *pLine)
{
}

/*
================
XGetObjectPolys

How many triangles a model has
================
*/
s32 XGetObjectPolys(sXMD *pObj)
{
    return pObj->triangles;
}

/*
================
XGetClipPlane

One of the planes that XReCalcProjMatrices makes
================
*/
sVec3 *XGetClipPlane(eXClipPlane plane)
{
    sXClass *pXClass = &gXClass;

    return (sVec3 *) &pXClass->clippingPlanes[plane];
}
