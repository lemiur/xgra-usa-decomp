// xtex_ps2.c -- textures: their place in video memory, their upload, and render targets (PS2)

#include "common.h"
#include "xdma_ps2.inl"
#include "xmem_ps2.inl"
#include "maths/inc/vecmat.h"

s32 globalL = 1;
s32 globalK = -128;
static const u64 gXTexFlush[4] = { 0x1000000000008001L, 14, 0, 63 };
static const u32 gXTexMaskPath3Sync[168] = {
    0x13000000, 0x6000000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x6008000
};

/*
================
XTexInit

Prepares the video memory for textures
================
*/
s32 XTexInit(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->textureEnd = 0x4000;
    pXClass->uploadCount = 1;

    pXClass->texUsePath3 = 0;
    pXClass->maxPasses = 4;

    return 1;
}

/*
================
XTexTerm

Does nothing
================
*/
void XTexTerm(void)
{
}

/*
================
XTexSwapBuffers

Does nothing
================
*/
void XTexSwapBuffers(void)
{
}

/*
================
XTexFlush

Makes the GS read textures anew
================
*/
void XTexFlush(void)
{
    XDMAAddRefDirect(X_VIF1, (void *) gXTexFlush, 2);
}

int texUploadMask = 1;
int texAllowWraparound = 0;
int texWrapAllowance = 1024;
int texPreventWrapError = 1;

/*
================
XTexEnsureResident

Loads a texture to the video memory if it isn't there, in place of the oldest ones. Returns 1 if it did
================
*/
s32 XTexEnsureResident(sXTexture *pTex)
{
    sXClass *pXClass = &gXClass;
    u128 *pData;
    u128 *pDmaStart;
    s32 i;

    if (pTex == (sXTexture *) -1 || pTex == (sXTexture *) -2) {
        return 0;
    }

    if (pTex->upload == pXClass->uploadCount && pTex->format == 0) {
        if ((pTex->tex0_1 & 0x3FFF) + (pXClass->textureEnd - pXClass->textureStart) < pXClass->textureNext + texWrapAllowance) {
            if (texPreventWrapError) {
                pTex->upload--;
            }
        }
    }

    if (pTex->format) {
        // nothing under this test in the release
    }

    if (pTex->upload != pXClass->uploadCount && pTex->format == 0) {
        if (texAllowWraparound && pTex->upload == pXClass->uploadCount - 1) {
            if ((pTex->tex0_1 & 0x3FFF) > pXClass->textureNext + texWrapAllowance) {
                return 0;
            }
        }

        if (pXClass->textureNext + pTex->blocks > pXClass->textureEnd) {
            pXClass->uploadCount++;
            pXClass->textureNext = pXClass->textureStart;
            XDMAAddFlush(X_VIF1);
        }

        for (i = 0; i < pTex->numSwizzles; i++) {
            if (pTex->swizzles[i].blockOffset & ~0x3FFF) {
                printf("panic\n");
            }
            *pTex->swizzles[i].pSwizzleFixup = (*pTex->swizzles[i].pSwizzleFixup & ~0xFFFF)
                    | (pTex->swizzles[i].blockOffset + pXClass->textureNext);
        }

        pTex->tex0_1 = (pTex->tex0_1 & ~0x3FFF) | pXClass->textureNext;

        if (pTex->ps2Format) {
            if (pTex->mipLevels) {
                pTex->tex0_1 = (pTex->tex0_1 & 0xFFF8001FFFFFFFFFL)
                        | (((u64) pXClass->textureNext + pTex->swizzles[pTex->numSwizzles - 1].blockOffset) << 37);
            } else {
                pTex->tex0_1 = (pTex->tex0_1 & 0xFFF8001FFFFFFFFFL)
                        | (((u64) pXClass->textureNext + pTex->swizzles[0].blockOffset) << 37);
            }
        }

        gMips = pTex->mipLevels;
        if (gMips > 8) {
            gMips = 0;
        }
        if (gMips > 3) {
            gMips = 3;
        }

        pTex->upload = pXClass->uploadCount;

        if (texUploadMask) {
            int temp = pXClass->textureNext + pTex->blocks;

            temp += 31;
            temp &= ~0x1F;
            pXClass->textureNext = temp;
            if (temp > pXClass->textureEnd) {
                pXClass->textureNext = pXClass->textureStart;
            }
        } else {
            pXClass->textureNext += pTex->blocks;
        }

        for (i = 0; i < pTex->numSwizzles; i++) {
            pDmaStart = (u128 *) ((int) pTex->swizzles[i].pSwizzleFixup & 0xFFFFFFF0);
            pDmaStart--;

            pData = XMemAlloc(80);
            if (!pData) {
                return 0;
            }
            memcpy(pData, pDmaStart, 80);

            if (pXClass->texUsePath3) {
                XDMAAddRef(X_GIF, pData, 5);

                XDMAAddRef(X_GIF, pDmaStart + 5, pTex->swizzles[i].qwc - 5);

                XDMAAddRef(X_VIF1, (void *) gXTexMaskPath3Sync, 42);
            } else {
                XDMAAddRefDirect(X_VIF1, pData, 5);

                XDMAAddRefDirect(X_VIF1, pDmaStart + 5, pTex->swizzles[i].qwc - 5);
            }

            pXClass->texUploads++;
        }

        XDMAAddRefDirect(X_VIF1, (void *) gXTexFlush, 2);

        return 1;
    }

    return 0;
}

/*
================
XTexReserveVRAM

Takes a part of the video memory away from the textures, and returns its address in words
================
*/
u32 XTexReserveVRAM(u32 size)
{
    sXClass *pXClass = &gXClass;
    u32 vramReserved;

    vramReserved = pXClass->textureStart << 8;
    pXClass->textureStart += size >> 8;

    pXClass->uploadCount += 2;
    pXClass->textureNext = pXClass->textureStart;

    return vramReserved;
}

/*
================
XTexResetVRAM

Gives all such parts back
================
*/
void XTexResetVRAM(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->textureStart = pXClass->textureStartVRAM;
    pXClass->textureNext = pXClass->textureStart;

    pXClass->uploadCount += 2;
}

/*
================
XTexResetTextures

Forgets all textures in the video memory
================
*/
void XTexResetTextures(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->textureNext = pXClass->textureStart;

    pXClass->uploadCount += 2;
}

/*
================
XTextureGetWidth

The width of a texture
================
*/
u32 XTextureGetWidth(sXTexture *pTexture)
{
    return pTexture->width;
}

/*
================
XTextureGetHeight

The height of a texture
================
*/
u32 XTextureGetHeight(sXTexture *pTexture)
{
    return pTexture->height;
}

/*
================
XSetRenderTarget

Sets the texture that is drawn to, or NULL for the screen. The face isn't used
================
*/
void XSetRenderTarget(sXTexture *pColourBuffer, sXTexture *pDepthBuffer, eXCubeMapFace face)
{
    sXClass *pXClass = &gXClass;
    sceGifTag *pGifTag;
    sceGsDrawEnv1 *pDrawEnv;
    u8 *pData;
    u32 *pStateData;

    pData = XMemAlloc(144);
    if (!pData) {
        return;
    }
    pGifTag = (sceGifTag *) pData;
    pDrawEnv = (sceGsDrawEnv1 *) (pData + 16);

    memset(pGifTag, 0, sizeof(*pGifTag));
    pGifTag->NLOOP = 8;
    pGifTag->EOP = 1;
    pGifTag->NREG = 1;
    pGifTag->REGS0 = 14;

    if (!pColourBuffer) {
        pXClass->currFrameReg = pXClass->frameReg;
        pXClass->currDepthPointer = pXClass->depthPointer;
        *pDrawEnv = pXClass->drawEnv;
        pXClass->currVideoWidth = pXClass->videoWidth;
        pXClass->currVideoHeight = pXClass->videoHeight;
        pXClass->currInterlace = pXClass->interlace;

        pXClass->currSpriteXOffset = pXClass->spriteXOffset;
        pXClass->currSpriteXScale = pXClass->spriteXScale;
        pXClass->currSpriteYOffset = pXClass->spriteYOffset;
        pXClass->currSpriteYScale = pXClass->spriteYScale;
    } else {
        if (pDepthBuffer) {
            sceGsSetDefDrawEnv(pDrawEnv, pColourBuffer->ps2Format, pColourBuffer->width,
                    pColourBuffer->height, 0, pDepthBuffer->ps2Format);
            pDrawEnv->zbuf1.ZBP = pDepthBuffer->upload;
            pXClass->currDepthPointer = pDepthBuffer->upload;
        } else {
            sceGsSetDefDrawEnv(pDrawEnv, pColourBuffer->ps2Format, pColourBuffer->width,
                    pColourBuffer->height, 0, pXClass->ps2DepthFormat);
            pDrawEnv->zbuf1.ZBP = pXClass->depthPointer;
            pXClass->currDepthPointer = pXClass->depthPointer;
        }
        pDrawEnv->frame1.FBP = pColourBuffer->upload;
        pDrawEnv->zbuf1.ZMSK = 0;
        pXClass->currFrameReg = *(u64 *) &pDrawEnv->frame1;
        pXClass->currVideoWidth = pColourBuffer->width;
        pXClass->currVideoHeight = pColourBuffer->height;
        pXClass->currInterlace = 1;

        pXClass->currSpriteXOffset = 0.0f;
        pXClass->currSpriteXScale = 1.0f;
        pXClass->currSpriteYOffset = 0.0f;
        pXClass->currSpriteYScale = 1.0f;
    }

    XReCalcProjMatrices();

    pXClass->dirtyRenderStates |= XDIRTY_SCISSOR | XDIRTY_ZBUF | XDIRTY_FRAME;
    pStateData = XRenderStateData();
    if (pStateData) {
        XDMAAddCall(X_VIF1, pStateData);
    }

    XDMAAddRefDirect(X_VIF1, pData, 9);
}

/*
================
XCreateTexture

Makes a texture without a picture, which keeps its place in the video memory
================
*/
void XCreateTexture(sXTexture **ppTexture, u32 width, u32 height, eXTextureUsage usage)
{
    sXClass *pXClass = &gXClass;
    sXTexture *pTex;
    u32 vramNeeded;
    u32 vramLocation;
    u32 ps2Format;
    s32 bpp;

    MemBlockAllocLo((memHandle *) ppTexture, sizeof(sXTexture));
    pTex = *ppTexture;

    if (usage == X_TEXTURE_HARDWARE_TARGET) {
        ps2Format = SCE_GS_PSMCT32;
        bpp = 4;
    } else {
        ps2Format = SCE_GS_PSMCT24;
        bpp = 4;
    }

    vramLocation = pXClass->textureStart;

    vramNeeded = width * height;

    vramNeeded *= bpp;

    vramNeeded /= 256;

    pXClass->textureStart += vramNeeded;
    pXClass->uploadCount += 2;
    pXClass->textureNext = pXClass->textureStart;

    pTex->width = width;
    pTex->height = height;
    pTex->format = usage;
    pTex->blocks = vramNeeded;
    pTex->ps2Format = ps2Format;
    pTex->upload = vramLocation / 32;
    pTex->numSwizzles = 0;
    pTex->flags = 0;

    if (bpp == 2) {
        pTex->tex0_1 = SCE_GS_SET_TEX0(vramLocation, MAX(1, width >> 6), ps2Format, XTexBitCount(width), XTexBitCount(height),
                0, 0, 0, 0, 0, 0, 0);
    } else {
        pTex->tex0_1 = SCE_GS_SET_TEX0(vramLocation, MAX(1, width >> 6), ps2Format, XTexBitCount(width), XTexBitCount(height),
                1, 0, 0, 0, 0, 0, 0);
    }
}

/*
================
XCreateImmediateTexture

The same, but its place is only good until other textures need it
================
*/
void XCreateImmediateTexture(sXTexture **ppTexture, u32 width, u32 height, eXTextureUsage usage)
{
    sXClass *pXClass = &gXClass;
    sXTexture *pTex;
    u32 vramNeeded;
    u32 vramLocation;
    u32 ps2Format;
    s32 bpp;

    MemBlockAllocLo((memHandle *) ppTexture, sizeof(sXTexture));
    pTex = *ppTexture;

    if (usage == X_TEXTURE_HARDWARE_TARGET) {
        ps2Format = SCE_GS_PSMCT32;
        bpp = 4;
    } else if (usage == X_TEXTURE_HARDWARE_SMALL) {
        ps2Format = SCE_GS_PSMCT16;
        bpp = 2;
    } else {
        ps2Format = SCE_GS_PSMCT24;
        bpp = 4;
    }

    vramNeeded = width * height;

    vramNeeded *= bpp;

    vramNeeded /= 256;

    if (pXClass->textureNext + vramNeeded > pXClass->textureEnd) {
        pXClass->uploadCount++;
        pXClass->textureNext = pXClass->textureStart;
        XDMAAddFlush(X_VIF1);
    }

    vramLocation = pXClass->textureNext;

    pXClass->textureNext += vramNeeded;

    pTex->width = width;
    pTex->height = height;
    pTex->format = usage;
    pTex->blocks = vramNeeded;
    pTex->ps2Format = ps2Format;
    pTex->upload = vramLocation / 32;
    pTex->numSwizzles = 0;
    pTex->flags = 0;

    if (bpp == 2) {
        pTex->tex0_1 = SCE_GS_SET_TEX0(vramLocation, MAX(1, width >> 6), ps2Format, XTexBitCount(width), XTexBitCount(height),
                0, 0, 0, 0, 0, 0, 0);
    } else {
        pTex->tex0_1 = SCE_GS_SET_TEX0(vramLocation, MAX(1, width >> 6), ps2Format, XTexBitCount(width), XTexBitCount(height),
                1, 0, 0, 0, 0, 0, 0);
    }
}

/*
================
XDeleteImmediateTexture

Frees such a texture
================
*/
void XDeleteImmediateTexture(sXTexture **ppTexture)
{
    MemBlockFree((memHandle *) ppTexture);
    *ppTexture = NULL;
}

/*
================
XDeleteTexture

Frees a texture from XCreateTexture, and the places of all others of its kind
================
*/
void XDeleteTexture(sXTexture **ppTexture)
{
    MemBlockFree((memHandle *) ppTexture);
    *ppTexture = NULL;

    XTexResetVRAM();
}

/*
================
XTexClamp

Sets whether a texture repeats or ends at its edge
================
*/
void XTexClamp(eXClamp clamp)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->clampMode != clamp) {
        pXClass->clampMode = clamp;
        pXClass->dirtyRenderStates |= XDIRTY_CLAMP;
    }
}

/*
================
XTexFilter

Sets how the pixels of a texture are smoothed
================
*/
void XTexFilter(eXFilter magFilter, eXFilter minFilter)
{
    sXClass *pXClass = &gXClass;

    pXClass->maxFilter = magFilter;
    pXClass->minFilter = minFilter;
    pXClass->dirtyRenderStates |= XDIRTY_FILTER;

    pXClass->filterDataVal = 0;
    if (pXClass->maxFilter == X_FILTER_BILINEAR || pXClass->maxFilter == X_FILTER_TRILINEAR) {
        pXClass->filterDataVal |= 0x20;
    }
    if (pXClass->minFilter == X_FILTER_BILINEAR) {
        pXClass->filterDataVal |= 0x100;
    }
    if (pXClass->minFilter == X_FILTER_TRILINEAR) {
        pXClass->filterDataVal |= 0x140;
    }
}

/*
================
XTexGetParam

A value of a texture
================
*/
u32 XTexGetParam(sXTexture *pTex, eXTexParam param)
{
    switch (param) {
    case X_TEX_PARAM_WIDTH:
        return pTex->width;
    case X_TEX_PARAM_HEIGHT:
        return pTex->height;
    case X_TEX_PARAM_VRAMADDR:
        return pTex->tex0_1 & 0x3FFF;
    }
    return 0;
}
