// XRenderObject (Libraries/X/src/xrender_ps2.c)
//
// OPEN: 13 of 1,881 instructions differ, all of them the order of the same instructions in three blocks (offsets e0c-e2c, 1098-10a4, 12b0-12d0): the ends of
// the three copies of XRenderSetupPass. About 40 forms were tried and none gives the original's order.
//
// Libraries/X/src/xrender_ps2.c, between XRenderGetViewScreenMat and XRenderLine. In front of it stand the inline functions that only XRenderObject uses: they belong in
// inc/xlibvu0_ps2.inl (the XVu0 functions; original lines 331-334, 418-420, 1331 and others) and inc/xrender_ps2.inl (XRenderDepthMaskData 79-121, XRenderSetupPass 141-206).
// They are here because no matching function proves them yet. Except for the three blocks every instruction of theirs is right.
// The three blocks are the end of the three copies of XRenderSetupPass, XDMAAddRefDirect(X_VIF1, pDataStart, qwc) with XDMAAddFlush(X_VIF1) behind it:
//     original: lui v0,0x5000; or v0,t6,v0; and v1,t5,v1; li a1,48; sw v1,4(a0); sw v0,12(a0); sb a1,3(a0); li a3,16; sb zero,2(a0); lui t0,0x1100
//     here:     lui v0,0x5000; and v1,t5,v1; or v0,t6,v0; li a1,48; sw v1,4(a0); sw v0,12(a0); li a3,16; sb a1,3(a0); lui t0,0x1100; sb zero,2(a0)
// Registers, instructions and records are the same. The original's second pass of the scheduler has one place taken beside `sw v0,12(a0)`: perhaps a move of a register to itself
// that is deleted later, a second variable for qwc or for the class pointer. Not proven, and no source found that gives it.
// Tried without any change: types and order of qwc, pData and pDataStart, casts at the call, a local for qwc, the operands of `qwc | 0x50000000`, an empty `if` with eight
// conditions in three places, the prototype's two asserts of XDMAAddRefDirect (lines 250 and 259) as tests without a body, `(u64) SCE_GS_TEXFLUSH << 32` as a number.
// Worse: `pDMACurrTag = pTag + 1` in the two tag functions (150 and 583), qwc as u32 (209), pXClass set again in front of the call (145).
// Second round, 28 forms, none better. No change at all (13): a local for the packet pointer in front of the call, pDataStart set behind the test or first, `pData += 2` or ++ at the flush word,
// XRenderSetupPass with a return value (1, qwc, pDataStart, pData), `if (pData) { }` around it, dead assignments behind the calls, a block of its own with a local for qwc; in XDMAAddRefDirect:
// pNext set and then masked, pData masked first, qwc |=, (u16) qwc, ~0xF0000000, vanished tests with || in front of and behind the assignments. Worse: pData = pDataStart in front of the call (75),
// the call in both arms of the texflush test (196), a local for the channel (498), 0x50000000 + qwc (15).
// The order `or`, `and` fits a copy of the packet pointer to its own register in front of the `and`: such a copy still takes a place in the second scheduling and is deleted after it.

#include "common.h"
#include "xmath_ps2.inl"
#include "xrender_ps2.inl"
#include "xlibvu0_ps2.inl"
#include "xdma_ps2.inl"
#include "xmem_ps2.inl"
#include "maths/inc/vecmat.h"

/*
================
XVu0MulMatrixNoTrans
================
*/
static inline void XVu0MulMatrixNoTrans(float (*m0)[4], float (*m1)[4], float (*m2)[4])
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "lqc2         vf5, 0x10(%1)\n"
        "lqc2         vf6, 0x20(%1)\n"
        "lqc2         vf7, 0x30(%1)\n"
        "lqc2         vf8, 0x00(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x00(%0)\n"
        "lqc2         vf8, 0x10(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x10(%0)\n"
        "lqc2         vf8, 0x20(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x20(%0)\n"
        "sqc2         vf0, 0x30(%0)\n"
        : : "r"(m0), "r"(m1), "r"(m2));
}

/*
================
XVu0Normalize
================
*/
static inline void XVu0Normalize(float *v0, float *v1)
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "vmul.xyz     vf5, vf4, vf4\n"
        "vaddy.x      vf5, vf5, vf5y\n"
        "vaddz.x      vf5, vf5, vf5z\n"
        "vrsqrt       Q, vf0w, vf5x\n"
        "vsub.xyzw    vf6, vf0, vf0\n"
        "vaddw.xyzw   vf6, vf6, vf4w\n"
        "vwaitq\n"
        "vmulq.xyz    vf6, vf4, Q\n"
        "sqc2         vf6, 0x00(%0)\n"
        : : "r"(v0), "r"(v1));
}

/*
================
XVu0TransposeMatrix
================
*/
static inline void XVu0TransposeMatrix(float (*m0)[4], float (*m1)[4])
{
    __asm__ __volatile__(
        "lq           $8, 0x00(%1)\n"
        "lq           $9, 0x10(%1)\n"
        "lq           $10, 0x20(%1)\n"
        "lq           $11, 0x30(%1)\n"
        "pextlw       $12, $9, $8\n"
        "pextuw       $13, $9, $8\n"
        "pextlw       $14, $11, $10\n"
        "pextuw       $15, $11, $10\n"
        "pcpyld       $8, $14, $12\n"
        "pcpyud       $9, $12, $14\n"
        "pcpyld       $10, $15, $13\n"
        "pcpyud       $11, $13, $15\n"
        "sq           $8, 0x00(%0)\n"
        "sq           $9, 0x10(%0)\n"
        "sq           $10, 0x20(%0)\n"
        "sq           $11, 0x30(%0)\n"
        : : "r"(m0), "r"(m1) : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15");
}

/*
================
XVu0TransposeMatrixNoTrans
================
*/
// our name: the translation is left out
static inline void XVu0TransposeMatrixNoTrans(float (*m0)[4], float (*m1)[4])
{
    __asm__ __volatile__(
        "lq           $8, 0x00(%1)\n"
        "lq           $9, 0x10(%1)\n"
        "lq           $10, 0x20(%1)\n"
        "qmfc2        $11, vf0\n"
        "pextlw       $12, $9, $8\n"
        "pextuw       $13, $9, $8\n"
        "pextlw       $14, $11, $10\n"
        "pextuw       $15, $11, $10\n"
        "pcpyld       $8, $14, $12\n"
        "pcpyud       $9, $12, $14\n"
        "pcpyld       $10, $15, $13\n"
        "pcpyud       $11, $13, $15\n"
        "sq           $8, 0x00(%0)\n"
        "sq           $9, 0x10(%0)\n"
        "sq           $10, 0x20(%0)\n"
        "sq           $11, 0x30(%0)\n"
        : : "r"(m0), "r"(m1) : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15");
}

/*
================
XVu0CopyMatrixNegY
================
*/
static inline void XVu0CopyMatrixNegY(float (*m0)[4], float (*m1)[4])
{
    __asm__ __volatile__(
        "lqc2         vf6, 0x00(%1)\n"
        "lqc2         vf7, 0x10(%1)\n"
        "lqc2         vf8, 0x20(%1)\n"
        "lqc2         vf9, 0x30(%1)\n"
        "vsub.y       vf6, vf0, vf6\n"
        "vsub.y       vf7, vf0, vf7\n"
        "vsub.y       vf8, vf0, vf8\n"
        "vsub.y       vf9, vf0, vf9\n"
        "sqc2         vf6, 0x00(%0)\n"
        "sqc2         vf7, 0x10(%0)\n"
        "sqc2         vf8, 0x20(%0)\n"
        "sqc2         vf9, 0x30(%0)\n"
        : : "r"(m0), "r"(m1));
}

/*
================
XVu0ResetTranslation
================
*/
// our name
static inline void XVu0ResetTranslation(float (*m0)[4])
{
    __asm__ __volatile__(
        "sqc2         vf0, 0x30(%0)\n"
        : : "r"(m0));
}

/*
================
XVu0NormalLightMatrix
================
*/
static inline void XVu0NormalLightMatrix(float (*m)[4], float *l0, float *l1, float *l2)
{
    sceVu0FVECTOR t;

    XVu0ScaleVector(t, l0, -1.0f);
    XVu0Normalize((float *) m, t);
    XVu0ScaleVector(t, l1, -1.0f);
    XVu0Normalize(m[1], t);
    XVu0ScaleVector(t, l2, -1.0f);
    XVu0Normalize(m[2], t);

    XVu0ResetTranslation(m);
    XVu0TransposeMatrix(m, m);
}

/*
================
XRenderDepthMaskData
================
*/
// our name: a packet to call that switches writing to the depth buffer off
static inline u32 *XRenderDepthMaskData(void)
{
    sXClass *pXClass = &gXClass;
    u32 *pDataStart;
    u32 *pData;
    u64 regdata;

    pDataStart = pData = XMemAlloc(48);
    if (!pData) {
        return NULL;
    }

    *pData++ = 0x60000002;                  // ret, two quadwords
    *pData++ = 0;
    *pData++ = 0x11000000;
    *pData++ = 0x50000002;

    *pData++ = 0x8001;
    *pData++ = 0x10000000;
    *pData++ = 14;
    *pData++ = 0;

    regdata = pXClass->ps2DepthFormat << 24;
    regdata |= pXClass->currDepthPointer;

    *pData++ = (u32) regdata;
    *pData++ = 1;                           // don't write
    *pData++ = SCE_GS_ZBUF_1;
    *pData++ = 0;

    return pDataStart;
}

/*
================
XRenderSetupPass
================
*/
static inline void XRenderSetupPass(u32 xtxFlags, u64 tex0, u64 alpha, u64 test, u64 frame, u64 fogcol, s32 texflush, s32 flag)
{
    sXClass *pXClass = &gXClass;
    s32 qwc;
    u64 *pDataStart;
    u64 *pData;
    u32 clamp;

    // the registers that differ from the last pass: 1 alpha, 2 test, 4 frame, 8 fog colour
    qwc = 4;
    if (texflush) {
        qwc++;
    }
    if (flag & 1) {
        qwc++;
    }
    if (flag & 2) {
        qwc++;
    }
    if (flag & 4) {
        qwc++;
    }
    if (flag & 8) {
        qwc++;
    }

    XDMAAddFlush(X_VIF1);

    pDataStart = pData = XMemAlloc(qwc * 16);
    if (!pData) {
        return;
    }

    *pData++ = ((qwc - 1) | 0x8000) + ((u64) 0x10000000 << 32);
    *pData++ = 14;

    clamp = 5;
    if (xtxFlags & 1) {
        clamp &= 0xC;
    }
    if (xtxFlags & 2) {
        clamp &= 3;
    }
    *pData++ = clamp;
    *pData++ = SCE_GS_CLAMP_1;

    *pData++ = (gLCM | (gMips << 2) | (gL << 19) | 0x200 | pXClass->filterDataVal) + ((u64) gK << 32);
    *pData++ = SCE_GS_TEX1_1;

    *pData++ = tex0;
    *pData++ = SCE_GS_TEX0_1;

    if (flag & 1) {
        *pData++ = alpha;
        *pData++ = SCE_GS_ALPHA_1;
    }
    if (flag & 2) {
        *pData++ = test;
        *pData++ = SCE_GS_TEST_1;
    }
    if (flag & 4) {
        *pData++ = frame;
        *pData++ = SCE_GS_FRAME_1;
    }
    if (flag & 8) {
        *pData++ = fogcol;
        *pData++ = SCE_GS_FOGCOL;
    }
    if (texflush) {
        // BUG: the register's number belongs in the upper 64 bits. This way the packet writes to register 0 (PRIM), and the texture buffer isn't flushed
        *(u128 *) pData = (u64) SCE_GS_TEXFLUSH << 32;
    }

    XDMAAddRefDirect(X_VIF1, pDataStart, qwc);
    XDMAAddFlush(X_VIF1);
}

/*
================
XRenderObject
================
*/
void XRenderObject(sXMD *pObject)
{
    sXClass *pXClass = &gXClass;
    sXMatrices *pXMatrices = &gXMatrices;
    s32 mat;
    s32 pass;
    s32 vertices;
    s32 startVertex;
    u32 sendQWC;
    u32 flag;
    s32 useTexture;
    s32 useFog;
    u32 dataOffset;
    sXMDMat *pMat;
    sXMDMatPass *pPass;
    u32 *pStateData;
    sceVu0FMATRIX revYMat;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    sceVu0FMATRIX textureMat;    // unused as well
    u32 *pData;
    u32 *pDataStart;
    u128 giftag;
    u64 alpha;
    u64 alphaOld;
    u32 atest;
    u32 atestpass;
    u32 atestpassOld;
    u64 frame;
    u64 frameOld;
    u64 prim;
    u64 fogcol;
    static u64 fogColOld = 0;
    s32 uploaded;
    s32 needNormals;
    s32 offsets;
    s32 vertsPerBlock;
    s32 white;
    s32 i;
    eXTexCoordMode texCoordMode;
    s32 useTexMat;
    f32 *pXYZ;
    f32 *pUV[4];
    f32 *pRGB;
    f32 *pNorm;
    u64 tex0;
    u32 rgbFormat;
    u32 sendRGBQWC;
    s32 enableSpecular;
    sXTexture *pTex;

    alphaOld = 0;
    atestpassOld = 0;
    frameOld = 0;

    {
        u32 temp1;
        u32 temp2;
        u32 temp3;

        if (pXClass->renderState[X_ALPHA_TEST]) {
            temp1 = gConvertXCompToPS2Alpha[pXClass->alphaCompFunc];
        } else {
            temp1 = 2;
        }
        if (pXClass->renderState[X_DEPTH_TEST]) {
            temp2 = gConvertXCompToPS2Depth[pXClass->depthCompFunc];
        } else {
            temp2 = 0x20000;
        }
        temp3 = pXClass->alphaFailFunc << 12;
        atest = temp1 | temp2 | temp3 | 0x10001 | (pXClass->alphaCompRef << 4);
    }

    {
        u32 temp;

        if (pObject->flags >> 16 >= 2) {
            temp = 0xE000000;
        } else {
            temp = 0xC000000;
        }
        rgbFormat = temp;
    }

    pXClass->dirtyRenderStates &= ~(XDIRTY_FILTER | XDIRTY_TEX0 | XDIRTY_ALPHA | XDIRTY_FOGCOL | XDIRTY_FRAME);

    pStateData = XRenderStateData();
    if (pStateData) {
        XDMAAddCall(X_VIF1, pStateData);
    }

    XVu0CopyMatrix(pXMatrices->localWorld, (float (*)[4]) XGetModel());
    XVu0CopyMatrix(pXMatrices->worldView, (float (*)[4]) XGetView());
    XVu0MulMatrixNegY(pXMatrices->localView, pXMatrices->worldView, pXMatrices->localWorld);

    XVu0MulMatrix(pXMatrices->localScreen, pXClass->projViewScreen, pXMatrices->localView);

    if (pXClass->renderState[X_CLIPPING]) {
        XVu0MulMatrixNegY(pXMatrices->localClip, pXClass->projViewClip, pXMatrices->localView);
        XVu0CopyMatrixNegY(pXMatrices->clipScreen, pXClass->projClipScreen);
    }

    if (pXClass->renderState[X_LIGHTING]) {
        sceVu0FMATRIX trm;

        XVu0NormalLightMatrix(pXMatrices->localLight, pXClass->lights[1].direction, pXClass->lights[2].direction,
                pXClass->lights[3].direction);
        XVu0TransposeMatrixNoTrans(trm, pXMatrices->localWorld);
        XVu0TransposeMatrix(pXMatrices->localLight, pXMatrices->localLight);
        XVu0MulMatrixNoTrans(pXMatrices->localLight, trm, pXMatrices->localLight);
        XVu0TransposeMatrix(pXMatrices->localLight, pXMatrices->localLight);

        XVu0LightColorMatrix(pXMatrices->lightColor, pXClass->lights[1].color, pXClass->lights[2].color,
                pXClass->lights[3].color, pXClass->lights[0].color);
    }

    for (mat = 0; mat < pObject->materials; mat++) {
        sceVu0FMATRIX *pTexMat = NULL;

        pMat = pObject->pMaterialList[mat];

        if (!(pObject->flags & 2)) {
            pXYZ = pMat->format.flexible.pXYZ;
            pUV[0] = pMat->format.flexible.pUV[0];
            pUV[1] = pMat->format.flexible.pUV[1];
            pUV[2] = pMat->format.flexible.pUV[2];
            pUV[3] = pMat->format.flexible.pUV[3];
            pRGB = pMat->format.flexible.pRGB;
            pNorm = pMat->format.flexible.pNorm;

            if (pObject->flags & 1) {
                if (rgbFormat == 0xC000000) {
                    XRenderDepthSort(pXMatrices->localView, &pXYZ, pUV, &pRGB, &pNorm, pMat->vertices);
                } else {
                    XRenderDepthSortV2(pXMatrices->localView, &pXYZ, pUV, &pRGB, &pNorm, pMat->vertices);
                }
            }
        }

        if (pMat->flags & 2) {
            pStateData = XRenderDepthMaskData();
            if (pStateData) {
                XDMAAddCall(X_VIF1, pStateData);
            }
            pXClass->dirtyRenderStates |= XDIRTY_ZBUF;
        }

        for (pass = 0; pass < pMat->numPasses && pass < pXClass->maxPasses; pass++) {
            pPass = &pMat->pass[pass];
            pTex = pPass->pTexture;

            if (pXClass->renderState[X_CLIPPING]) {
                pXClass->clippedVertsDrawn += pMat->vertices;
            } else {
                pXClass->vertsDrawn += pMat->vertices;
            }

            useTexture = 0;
            enableSpecular = 0;
            frame = pXClass->currFrameReg;
            fogcol = pXClass->fogR | (pXClass->fogG << 8) | (pXClass->fogB << 16);
            atestpass = atest;
            switch (pPass->blend) {
            case X_BLEND_NONE:
                alpha = 0;
                break;
            case X_BLEND_ADDITIVE:
                alpha = ((u64) pXClass->alphaAddAmount << 32) + 0x68;
                fogcol = 0;
                break;
            case X_BLEND_SUBTRACTIVE:
                alpha = 0x80000000A1;
                fogcol = 0;
                break;
            case X_BLEND_ALPHACHANNEL:
                alpha = 0x8300000044;
                break;
            case X_BLEND_DSTALPHACHANNEL:
                alpha = 0x8000000054;
                break;
            case X_BLEND_ALPHAMASK:
                alpha = 0;
                frame |= 0xFFFFFF00000000;
                atestpass &= 0xFFFFFFF0;
                atestpass |= 3;
                break;
            case X_BLEND_DSTALPHAADDITIVE:
                alpha = 0x1000000058;
                fogcol = 0;
                break;
            case X_BLEND_BUMP:
                break;
            case X_BLEND_SPECULAR:
                alpha = 0x8000000029;
                fogcol = 0;
                enableSpecular = 1;
                atestpass &= 0xFFFFFFF0;
                atestpass |= 3;
                break;
            default:
                break;
            }

            switch (pPass->texCoordMode) {
            case X_TEXCOORD_PASS_THRU:
                if (pXClass->renderState[X_TEXTURE_MATRIX_0 + pass]) {
                    useTexMat = 1;
                } else {
                    useTexMat = 0;
                }
                texCoordMode = X_TEXCOORD_PASS_THRU;
                break;
            case X_TEXCOORD_USE_NORMAL:
                useTexMat = 1;
                texCoordMode = X_TEXCOORD_USE_NORMAL;
                break;
            case X_TEXCOORD_USE_REFLECTION:
                useTexMat = 1;
                texCoordMode = X_TEXCOORD_USE_REFLECTION;
                break;
            case X_TEXCOORD_USE_SCROLL: {
                s32 time;

                useTexMat = 1;
                texCoordMode = X_TEXCOORD_PASS_THRU;

                pTexMat = &gXMathClass.stack[X_TEXTURE0 + pass][gXMathClass.currDepth[X_TEXTURE0 + pass]];
                if (gATXManagerClass.pCurrTime) {
                    time = *gATXManagerClass.pCurrTime;
                } else {
                    time = 0;
                }

                XVu0UnitMatrix(*pTexMat);
                (*pTexMat)[3][1] = 1.0f - (((pMat->scrollSpeed[pass] * time) >> 6) & 0xFFF) / 4096.0f;
                break;
            }
            case X_TEXCOORD_USE_POSITION:
                break;
            default:
                break;
            }

            white = 0;
            if (pXClass->renderState[X_WHITE] || (pMat->selfIllumination == 1.0f && pass == 1)) {
                white = 1;
            }

            if (pXClass->renderState[X_WHITE]) {
                alpha = 0;
            }

            if (pTex && pXClass->renderState[X_WHITE] == 0) {
                // -1 and -2 stand for the frame buffer
                if ((int) pTex == -1 || (int) pTex == -2) {
                    gMips = 0;
                } else {
                    pTex = ATXManager_CheckXTX(pTex);

                    gMips = pTex->mipLevels;
                    if (gMips > 8) {
                        gMips = 0;
                    }
                    if (gMips > 3) {
                        gMips = 3;
                    }
                }

                uploaded = XTexEnsureResident(pTex);
                useTexture = 1;

                flag = 0;
                if (alphaOld != alpha) {
                    flag = 1;
                }
                if (atestpassOld != atestpass) {
                    flag |= 2;
                }
                if (frameOld != frame) {
                    flag |= 4;
                }
                if (fogcol != fogColOld) {
                    flag |= 8;
                }

                if ((int) pTex == -1) {
                    tex0 = SCE_GS_SET_TEX0(pXClass->drawEnv.frame1.FBP * 32, MAX(1, pXClass->videoWidth / 64), 0,
                            XTexBitCount(pXClass->videoWidth), XTexBitCount(pXClass->videoHeight), 0, 0, 0, 0, 0, 0, 0);
                    XRenderSetupPass(0, tex0, alpha, atestpass, frame, fogcol, uploaded, flag);
                } else if ((int) pTex == -2) {
                    tex0 = SCE_GS_SET_TEX0(0, MAX(1, pXClass->videoWidth / 64), 2,
                            XTexBitCount(pXClass->videoWidth), XTexBitCount(pXClass->videoHeight), 0, 0, 0, 0, 0, 0, 0);
                    XRenderSetupPass(0, tex0, alpha, atestpass, frame, fogcol, uploaded, flag);
                } else {
                    XRenderSetupPass(pTex->flags, pTex->tex0_1, alpha, atestpass, frame, fogcol, uploaded, flag);
                }
            } else {
                XRenderSetupPass(0, 0, alpha, atestpass, frame, fogcol, 0, 15);
            }

            {
                s32 temp = pXClass->renderState[X_LIGHTING];

                if (pMat->selfIllumination == 1.0f && pass == 1) {
                    pXClass->renderState[X_LIGHTING] = 0;
                }
                if (enableSpecular) {
                    pXClass->renderState[X_LIGHTING] = 0;
                }

                XRenderSetupVU(&offsets, &needNormals, &useFog, useTexMat, texCoordMode, enableSpecular, pass);
                pXClass->renderState[X_LIGHTING] = temp;
            }

            if (pObject->flags & 2) {
                XDMAAddCall(X_VIF1, pMat->format.fixed.pDMA[pass]);
            } else {
                if (pXClass->renderState[X_CLIPPING]) {
                    if (offsets == 1) {
                        vertsPerBlock = 74;
                    } else {
                        vertsPerBlock = 54;
                    }
                } else {
                    if (offsets == 1) {
                        vertsPerBlock = 82;
                    } else {
                        vertsPerBlock = 62;
                    }
                }

                if (white) {
                    if (rgbFormat == 0xC000000) {
                        pRGB = XMemAlloc(pMat->vertices * 16);
                        if (!pRGB) {
                            return;
                        }
                        for (i = 0; i < pMat->vertices * 4; i += 4) {
                            ((u32 *) pRGB)[i] = 127;
                            ((u32 *) pRGB)[i + 1] = 127;
                            ((u32 *) pRGB)[i + 2] = 127;
                            ((u32 *) pRGB)[i + 3] = 127;
                        }
                    } else {
                        pRGB = (f32 *) gXRenderWhite;
                        if (gXRenderWhite[0] != 0x7F7F7F7F) {
                            for (i = 0; i < 1024; i++) {
                                gXRenderWhite[i] = 0x7F7F7F7F;
                            }
                        }
                    }
                }

                startVertex = 0;
                vertices = vertsPerBlock;
                if (vertices > pMat->vertices) {
                    vertices = pMat->vertices;
                }
                while (vertices - 2 > startVertex) {
                    sendQWC = vertices - startVertex;
                    if (rgbFormat == 0xC000000) {
                        sendRGBQWC = sendQWC;
                    } else {
                        sendRGBQWC = (sendQWC + 3) >> 2;
                    }
                    dataOffset = startVertex * 4;

                    pDataStart = pData = XMemAlloc(16);
                    if (!pDataStart) {
                        return;
                    }
                    *pData++ = sendQWC | 0x8000;

                    prim = pXClass->gsPrimType | 8;
                    if (alpha) {
                        prim |= 0x40;
                    }
                    if (useTexture) {
                        prim |= 0x10;
                    }
                    if (useFog) {
                        prim |= 0x20;
                    }
                    *pData++ = (int) ((prim << 15) | 0x30004000);
                    *pData++ = 0x412;
                    *pData++ = 0;
                    XRenderCopyMatrix(pData, &giftag);
                    pData += 4;
                    XRenderCopyMatrix(pData, (u64 *) &giftag + 1);
                    XDMAAddRefUnpack(X_VIF1, pDataStart, 1, 0x8000, 0xC000000, 1);

                    if (pXClass->renderState[X_CLIPPING] || gDMATest) {
                        if (offsets == 1) {
                            if (rgbFormat == 0xC000000) {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset], sendRGBQWC, 0x8000 | (1 + sendQWC), rgbFormat,
                                        sendQWC);
                            } else {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset >> 2], sendRGBQWC, 0x8000 | (1 + sendQWC),
                                        rgbFormat, sendRGBQWC << 2);
                            }
                            if (needNormals) {
                                XDMAAddRefUnpack(X_VIF1, &pNorm[dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 2), 0xC000000,
                                        sendQWC);
                            } else {
                                XDMAAddRefUnpack(X_VIF1, &pUV[pass][dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 2),
                                        0xC000000, sendQWC);
                            }
                            XDMAAddRefUnpack(X_VIF1, &pXYZ[dataOffset], sendQWC, 0x8001, 0xC000000, sendQWC);
                        } else {
                            if (rgbFormat == 0xC000000) {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset], sendRGBQWC, 0x8000 | (1 + sendQWC), rgbFormat,
                                        sendRGBQWC);
                            } else {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset >> 2], sendRGBQWC, 0x8000 | (1 + sendQWC),
                                        rgbFormat, sendRGBQWC << 2);
                            }
                            XDMAAddRefUnpack(X_VIF1, &pXYZ[dataOffset], sendQWC, 0x8001, 0xC000000, sendQWC);
                            XDMAAddRefUnpack(X_VIF1, &pUV[pass][dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 2), 0xC000000,
                                    sendQWC);
                            XDMAAddRefUnpack(X_VIF1, &pNorm[dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 3), 0xC000000,
                                    sendQWC);
                        }
                    } else {
                        if (offsets == 1) {
                            if (rgbFormat == 0xC000000) {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset], sendRGBQWC, 0x8000 | (1 + sendQWC), rgbFormat,
                                        sendRGBQWC);
                            } else {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset >> 2], sendRGBQWC, 0x8000 | (1 + sendQWC),
                                        rgbFormat, sendRGBQWC << 2);
                            }
                            if (needNormals) {
                                XDMAAddRefUnpack(X_VIF1, &pNorm[dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 2), 0xC000000,
                                        sendQWC);
                            } else {
                                XDMAAddRefUnpack(X_VIF1, &pUV[pass][dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 2),
                                        0xC000000, sendQWC);
                            }
                            XDMAAddRefUnpack(X_VIF1, &pXYZ[dataOffset], sendQWC, 0x8001, 0xC000000, sendQWC);
                        } else {
                            if (rgbFormat == 0xC000000) {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset], sendRGBQWC, 0x8000 | (1 + sendQWC), rgbFormat,
                                        sendRGBQWC);
                            } else {
                                XDMAAddRefUnpack(X_VIF1, &pRGB[dataOffset >> 2], sendRGBQWC, 0x8000 | (1 + sendQWC),
                                        rgbFormat, sendRGBQWC << 2);
                            }
                            XDMAAddRefUnpack(X_VIF1, &pXYZ[dataOffset], sendQWC, 0x8001, 0xC000000, sendQWC);
                            XDMAAddRefUnpack(X_VIF1, &pUV[pass][dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 2), 0xC000000,
                                    sendQWC);
                            XDMAAddRefUnpack(X_VIF1, &pNorm[dataOffset], sendQWC, 0x8000 | (1 + sendQWC * 3), 0xC000000,
                                    sendQWC);
                        }
                    }

                    startVertex = vertices - 2;
                    vertices = startVertex + vertsPerBlock;
                    if (vertices > pMat->vertices) {
                        vertices = pMat->vertices;
                    }

                    XDMAAddMSCNT(X_VIF1);
                }
            }

            alphaOld = alpha;
            atestpassOld = atestpass;
            fogColOld = fogcol;
            frameOld = frame;
        }

        if (pTexMat) {
            XVu0UnitMatrix(*pTexMat);
        }
    }

    pXClass->dirtyRenderStates |= XDIRTY_CLAMP | XDIRTY_TEST | XDIRTY_FILTER | XDIRTY_TEX0 | XDIRTY_ALPHA | XDIRTY_FOGCOL | XDIRTY_FRAME;
}
