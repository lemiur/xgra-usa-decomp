// xrenderstate_ps2.c -- the render states: keeps them, and sends the GS registers of those that changed (PS2)

#include "common.h"
#include "xmem_ps2.inl"
#include "xdma_ps2.inl"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"

/*
================
XRenderStateInit

Sets all states to their defaults
================
*/
void XRenderStateInit(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->alphaCompFunc = X_COMP_ALWAYS;
    pXClass->alphaCompRef = 63;
    pXClass->depthCompFunc = X_COMP_GEQUAL;
    pXClass->depthMask = 1;
    pXClass->scissorX = 3;
    pXClass->scissorY = 3;
    pXClass->scissorW = 634;
    pXClass->scissorH = 250;
    pXClass->minFilter = X_FILTER_BILINEAR;
    pXClass->maxFilter = X_FILTER_BILINEAR;
    pXClass->clampMode = X_CLAMP_REPEAT;
    pXClass->colClamp = true;
    pXClass->offsetX = 2048;
    pXClass->offsetY = 2048;
    pXClass->offsetZ = 0.0f;
    pXClass->minZValue = 0;
    pXClass->maxZValue = 0xFFFF;
    pXClass->blendReg = 0x2000000029L;
    pXClass->primOverride = 1;
    pXClass->renderState[X_DITHER] = 1;
    pXClass->renderState[X_DEPTH_TEST] = 1;
    pXClass->renderState[X_ALPHA_TEST] = 0;
    pXClass->renderState[X_CULL_FACE] = 0;
    pXClass->renderState[X_RENDERER_OFF] = 0;
    pXClass->renderState[X_LIGHTING] = 0;
    pXClass->renderState[X_FOG] = 0;
    pXClass->renderState[X_DEPTH_OF_FIELD] = 0;
    pXClass->renderState[X_MOTION_BLUR] = 0;
    pXClass->renderState[X_IGNORE_NORMALS] = 0;

    pXClass->renderState[X_TEXTURE_MATRIX_0] = 0;
    pXClass->renderState[X_TEXTURE_MATRIX_1] = 0;
    pXClass->renderState[X_TEXTURE_MATRIX_2] = 0;
    pXClass->renderState[X_TEXTURE_MATRIX_3] = 0;

    pXClass->renderState[X_TEXTURE_PASS_0] = 1;
    pXClass->renderState[X_TEXTURE_PASS_1] = 0;
    pXClass->renderState[X_TEXTURE_PASS_2] = 0;
    pXClass->renderState[X_TEXTURE_PASS_3] = 0;

    pXClass->renderState[X_WHITE] = 0;

    pXClass->renderState[X_ANTI_ALIAS] = 1;
    pXClass->blendCopy = 1;

    XLight(X_LIGHT_AMBIENT, 0.0f, 0.0f, 1.0f, 0.0f, 128, 128, 128);
    XLight(X_LIGHT0, 0.0f, 0.0f, 1.0f, 0.0f, 128, 128, 128);
    XLight(X_LIGHT1, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    XLight(X_LIGHT2, 0.0f, 0.0f, 1.0f, 0.0f, 0, 0, 0);
    pXClass->lightingMode = X_LIGHT_DIRECTIONAL;

    pXClass->texCoordMode[0] = X_TEXCOORD_PASS_THRU;
    pXClass->texCoordMode[1] = X_TEXCOORD_PASS_THRU;
    pXClass->texCoordMode[2] = X_TEXCOORD_PASS_THRU;
    pXClass->texCoordMode[3] = X_TEXCOORD_PASS_THRU;

    pXClass->texaReg = 0xFF000000FFL;

    pXClass->motionBlur = 0.5f;

    pXClass->dirtyRenderStates = XDIRTY_ALL;

    pXClass->blendFunc[0] = X_BLEND_NONE;
    pXClass->blendFunc[1] = X_BLEND_NONE;
    pXClass->blendFunc[2] = X_BLEND_NONE;
    pXClass->blendFunc[3] = X_BLEND_NONE;

    pXClass->gsPrimType = 4;

    pXClass->alphaAddAmount = 128;

    pXClass->spriteXOffset = 0.0f;
    pXClass->spriteYOffset = 0.0f;
    pXClass->spriteXScale = 1.0f;
    pXClass->spriteYScale = 0.5f;

    pXClass->currSpriteXOffset = 0.0f;
    pXClass->currSpriteYOffset = 0.0f;
    pXClass->currSpriteXScale = 1.0f;
    pXClass->currSpriteYScale = 0.5f;
}

/*
================
XMakeDirty

Marks states that must be sent again, see XRenderStateData
================
*/
void XMakeDirty(s32 val)
{
    gXClass.dirtyRenderStates |= val;
}

u32 gMips = 0;
u32 gL = 0;
u32 gK = 0xF7E;
u32 gLCM = 0;

/*
================
XRenderStateData

A piece of a DMA list with the GS registers that have changed, or NULL
================
*/
u32 *XRenderStateData(void)
{
    sXClass *pXClass = &gXClass;
    s32 size;
    s32 regs;
    u64 *pDmaData64;
    u64 *pDmaPtr64;
    u64 regdata;

    if (pXClass->dirtyRenderStates == 0) {
        return NULL;
    }

    regs = 0;
    if (pXClass->dirtyRenderStates & XDIRTY_CLAMP) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_TEST) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_SCISSOR) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_ZBUF) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_TEX0) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_ALPHA) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_TEXA) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_DITHER) {
        regs += 2;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_FOGCOL) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_COLCLAMP) {
        regs++;
    }
    if (pXClass->dirtyRenderStates & XDIRTY_FRAME) {
        regs++;
    }
    size = regs + 2;

    pDmaPtr64 = pDmaData64 = XMemAlloc(size * 16);
    if (!pDmaData64) {
        return NULL;
    }

    *pDmaPtr64++ = ((u64) size - 1) | 0x60000000;
    *pDmaPtr64++ = 0x11000000 + ((u64) (u32) ((size - 1) | 0x50000000) << 32);

    *pDmaPtr64++ = (regs | 0x8000) + 0x1000000000000000L;
    *pDmaPtr64++ = 14;

    if (pXClass->dirtyRenderStates & XDIRTY_FRAME) {
        *pDmaPtr64++ = pXClass->currFrameReg;
        *pDmaPtr64++ = SCE_GS_FRAME_1;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_CLAMP) {
        regdata = pXClass->clampMode == X_CLAMP_CLAMP ? 5 : 0;
        *pDmaPtr64++ = regdata;
        *pDmaPtr64++ = SCE_GS_CLAMP_1;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_COLCLAMP) {
        if (pXClass->colClamp) {
            regdata = 1;
        } else {
            regdata = 0;
        }
        *pDmaPtr64++ = regdata;
        *pDmaPtr64++ = SCE_GS_COLCLAMP;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_TEST) {
        regdata = 0x10001 | (pXClass->alphaCompRef << 4) | (pXClass->alphaFailFunc << 12);
        if (pXClass->renderState[X_ALPHA_TEST]) {
            switch (pXClass->alphaCompFunc) {
            case X_COMP_LESS:
                regdata |= 4;
                break;
            case X_COMP_LEQUAL:
                regdata |= 6;
                break;
            case X_COMP_EQUAL:
                regdata |= 8;
                break;
            case X_COMP_GEQUAL:
                regdata |= 0xA;
                break;
            case X_COMP_GREATER:
                regdata |= 0xC;
                break;
            case X_COMP_NOTEQUAL:
                regdata |= 0xE;
                break;
            case X_COMP_ALWAYS:
                regdata |= 2;
                break;
            }
        } else {
            regdata |= 2;
        }

        if (pXClass->renderState[X_DEPTH_TEST]) {
            switch (pXClass->depthCompFunc) {
            case X_COMP_ALWAYS:
                regdata |= 0x20000;
                break;
            case X_COMP_GEQUAL:
                regdata |= 0x40000;
                break;
            case X_COMP_GREATER:
                regdata |= 0x60000;
                break;
            }
        } else {
            regdata |= 0x20000;
        }
        *pDmaPtr64++ = regdata;
        *pDmaPtr64++ = SCE_GS_TEST_1;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_SCISSOR) {
        *pDmaPtr64++ = (pXClass->scissorX | ((pXClass->scissorX + pXClass->scissorW) << 16))
                | ((u64) (pXClass->scissorY | ((pXClass->scissorY + pXClass->scissorH) << 16)) << 32);
        *pDmaPtr64++ = SCE_GS_SCISSOR_1;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_ALPHA) {
        *pDmaPtr64++ = pXClass->blendReg;
        *pDmaPtr64++ = SCE_GS_ALPHA_1;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_TEXA) {
        *pDmaPtr64++ = pXClass->texaReg;
        *pDmaPtr64++ = SCE_GS_TEXA;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_TEX0) {
        *pDmaPtr64++ = pXClass->tex0ToUse;
        *pDmaPtr64++ = SCE_GS_TEX0_1;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_ZBUF) {
        regdata = pXClass->ps2DepthFormat << 24;
        regdata |= pXClass->currDepthPointer;

        *pDmaPtr64++ = regdata | (pXClass->depthMask ? 0 : 0x100000000L);
        *pDmaPtr64++ = SCE_GS_ZBUF_1;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_DITHER) {
        *pDmaPtr64++ = 0x6071243571603524L;
        *pDmaPtr64++ = SCE_GS_DIMX;

        if (pXClass->ps2FrameFormat != SCE_GS_PSMCT16S) {
            *pDmaPtr64++ = 0;
        } else {
            *pDmaPtr64++ = pXClass->renderState[X_DITHER];
        }
        *pDmaPtr64++ = SCE_GS_DTHE;
    }

    if (pXClass->dirtyRenderStates & XDIRTY_FOGCOL) {
        *pDmaPtr64++ = pXClass->fogR | ((u64) pXClass->fogG << 8) | ((u64) pXClass->fogB << 16);
        *pDmaPtr64++ = SCE_GS_FOGCOL;
    }

    pXClass->dirtyRenderStates = 0;

    return (u32 *) pDmaData64;
}

/*
================
XCullFace

Does nothing on the PS2
================
*/
void XCullFace(eXCullFace cullFace)
{
}

/*
================
XFrontFace

Does nothing on the PS2
================
*/
void XFrontFace(eXFrontFace frontFace)
{
}

/*
================
XEnable

Turns a state on
================
*/
void XEnable(eRenderStates rs)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->renderState[rs]) {
        return;
    }
    pXClass->renderState[rs] = 1;

    switch (rs) {
    case X_ALPHA_TEST:
    case X_DEPTH_TEST:
        pXClass->dirtyRenderStates |= XDIRTY_TEST;
        break;
    case X_DITHER:
        pXClass->dirtyRenderStates |= XDIRTY_DITHER;
        break;
    case X_HALF_FRAME_RATE:
        pXClass->halfFrameRate = 1;
        break;
    case X_ANTI_ALIAS:
        pXClass->drawScreenCopy.tex1.MMAG = 1;
        pXClass->drawScreenCopy.tex1.MMIN = 1;
        pXClass->blendCopy = 1;
        break;
    }
}

/*
================
XDisable

Turns a state off
================
*/
void XDisable(eRenderStates rs)
{
    sXClass *pXClass = &gXClass;

    if (!pXClass->renderState[rs]) {
        return;
    }
    pXClass->renderState[rs] = 0;

    switch (rs) {
    case X_ALPHA_TEST:
    case X_DEPTH_TEST:
        pXClass->dirtyRenderStates |= XDIRTY_TEST;
        break;
    case X_DITHER:
        pXClass->dirtyRenderStates |= XDIRTY_DITHER;
        break;
    case X_HALF_FRAME_RATE:
        pXClass->halfFrameRate = 0;
        break;
    case X_ANTI_ALIAS:
        pXClass->drawScreenCopy.tex1.MMAG = 0;
        pXClass->drawScreenCopy.tex1.MMIN = 0;
        pXClass->blendCopy = 0;
        break;
    }
}

/*
================
XIsEnabled

Whether a state is on
================
*/
s32 XIsEnabled(eRenderStates rs)
{
    sXClass *pXClass = &gXClass;

    return pXClass->renderState[rs] != 0;
}

/*
================
XGetInteger

A value of the library that is a whole number
================
*/
s32 XGetInteger(eXGetInteger gi)
{
    sXClass *pXClass = &gXClass;

    switch (gi) {
    case X_INTEGER_NUMSHAPES:
        return pXClass->shapesDrawn;
    case X_INTEGER_NUMPOLYS:
        return pXClass->polysDrawn;
    case X_INTEGER_NUMVERTS:
        return pXClass->vertsDrawn;
    case X_INTEGER_NUMCLIPPEDVERTS:
        return pXClass->clippedVertsDrawn;
    case X_INTEGER_FIELD:
        return pXClass->field;
    case X_INTEGER_FRAME_NUMBER:
        return pXClass->frameNumber;
    case X_INTEGER_WIDTH:
        return pXClass->videoWidth;
    case X_INTEGER_HEIGHT:
        if (pXClass->currInterlace) {
            return pXClass->videoHeight * 2;
        }
        return pXClass->videoHeight;
    case X_INTEGER_HIGHRES:
        return pXClass->interlace == 0;
    case X_INTEGER_NUMTEXUPLOADS:
        return pXClass->texUploads;
    case X_INTEGER_FBPOS:
        return pXClass->drawEnv.frame1.FBP;
    case X_INTEGER_ZBPOS:
        return pXClass->drawEnv.zbuf1.ZBP;
    case X_HALF_FRAME_RATE:             // a render state, asked for here as well
        return pXClass->halfFrameRate;
    }
    return -1;
}

/*
================
XGetFloat

A value of the library that is a float
================
*/
f32 XGetFloat(eXGetFloat gf)
{
    sXClass *pXClass = &gXClass;

    switch (gf) {
    case X_FLOAT_FOV:
        return pXClass->fov;
    case X_FLOAT_ASPECT_RATIO:
        return pXClass->aspect;
    case X_FLOAT_FOV_Z_SCALE:
        return pXClass->fovZScale;
    case X_FLOAT_SPRITE_SCALE_X:
        return pXClass->spriteXScale;
    case X_FLOAT_SPRITE_SCALE_Y:
        return pXClass->spriteYScale;
    case X_FLOAT_SPRITE_OFFSET_X:
        return pXClass->spriteXOffset;
    case X_FLOAT_SPRITE_OFFSET_Y:
        return pXClass->spriteYOffset;
    }
    return 0.0f;
}

/*
================
XAlphaFunc

Sets the alpha test: how the alpha of a pixel must compare with ref
================
*/
void XAlphaFunc(eXCompFunc func, u32 ref)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->alphaCompFunc != func || pXClass->alphaCompRef != ref >> 1) {
        pXClass->alphaCompFunc = func;
        pXClass->alphaCompRef = (ref >> 1) & 0xFF;
        pXClass->dirtyRenderStates |= XDIRTY_TEST;
    }
}

/*
================
XAlphaFailFunc

Sets what is drawn of a pixel that fails the alpha test
================
*/
void XAlphaFailFunc(eXFailFunc func)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->alphaFailFunc != func) {
        pXClass->alphaFailFunc = func;
        pXClass->dirtyRenderStates |= XDIRTY_TEST;
    }
}

/*
================
XBlendFunc

Sets how a pass is blended with what is there. The GS has only one mode, which the last call sets for all passes
================
*/
void XBlendFunc(s32 pass, eXBlendFunc func)
{
    sXClass *pXClass = &gXClass;
    u64 needed;

    pXClass->blendFunc[pass] = func;

    switch (func) {
    case X_BLEND_NONE:
        needed = 0;
        break;
    case X_BLEND_ADDITIVE:
        needed = 0x8000000029L;
        break;
    case X_BLEND_SUBTRACTIVE:
        needed = 0x80000000A1L;
        break;
    case X_BLEND_ALPHACHANNEL:
        needed = 0x8000000044L;
        break;
    case X_BLEND_DSTALPHACHANNEL:
        needed = 0x8000000054L;
        break;
    }

    if (pXClass->blendReg != needed) {
        pXClass->blendReg = needed;
        pXClass->dirtyRenderStates |= XDIRTY_ALPHA;
    }
}

/*
================
XDepthFunc

Sets how the depth of a pixel must compare with the one that is there
================
*/
void XDepthFunc(eXCompFunc func)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->depthCompFunc != func) {
        pXClass->depthCompFunc = func;
        pXClass->dirtyRenderStates |= XDIRTY_TEST;
    }
}

/*
================
XDepthMask

Sets whether the depth is written
================
*/
void XDepthMask(s32 flag)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->depthMask != flag) {
        pXClass->depthMask = flag;
        pXClass->dirtyRenderStates |= XDIRTY_ZBUF;
    }
}

static sXTexture *pPreviousTexture = NULL;

/*
================
XSetTexture

Sets the texture of a pass, and loads it to the video memory. NULL is none, -1 the picture that is being drawn, and -2 the one on
the screen
================
*/
void XSetTexture(s32 pass, sXTexture *pTexture)
{
    sXClass *pXClass = &gXClass;
    u64 tex0;

    pXClass->pTexture[pass] = pTexture;

    if (!pTexture) {
        pXClass->textureSet = 0;
        pXClass->tex0ToUse = 0;
    } else if (pTexture == (sXTexture *) -1) {
        // the picture that is being drawn
        tex0 = SCE_GS_SET_TEX0(pXClass->drawEnv.frame1.FBP * 32, MAX(1, pXClass->videoWidth / 64), 0,
                XTexBitCount(pXClass->videoWidth), XTexBitCount(pXClass->videoHeight), 0, 0, 0, 0, 0, 0, 0);

        pXClass->textureSet = 1;
        pXClass->tex0ToUse = tex0;
        pXClass->dirtyRenderStates |= XDIRTY_TEX0;
    } else if (pTexture == (sXTexture *) -2) {
        // the picture on the screen
        tex0 = SCE_GS_SET_TEX0(0, MAX(1, pXClass->videoWidth / 64), 2, XTexBitCount(pXClass->videoWidth),
                XTexBitCount(pXClass->videoHeight), 0, 0, 0, 0, 0, 0, 0);

        pXClass->textureSet = 1;
        pXClass->tex0ToUse = tex0;
        pXClass->dirtyRenderStates |= XDIRTY_TEX0;
    } else {
        pTexture = ATXManager_CheckXTX(pTexture);

        if (pXClass->tex0ToUse != pTexture->tex0_1 || pXClass->uploadCount != pTexture->upload
                || pPreviousTexture != pTexture) {
            XTexEnsureResident(pTexture);
            pXClass->textureSet = 1;
            pXClass->tex0ToUse = pTexture->tex0_1;
            pXClass->dirtyRenderStates |= XDIRTY_TEX0;
        }
        pPreviousTexture = pTexture;
    }
}

s32 lastScissorX = -1;
s32 lastScissorY = -1;
s32 lastScissorW = -1;
s32 lastScissorH = -1;

/*
================
XScissor

Sets the part of the picture that is drawn to
================
*/
void XScissor(s32 x, s32 y, s32 width, s32 height)
{
    sXClass *pXClass = &gXClass;
    s32 videoWidthMinus1 = pXClass->currVideoWidth - 1;
    s32 videoHeightMinus1;

    if (lastScissorX != x || lastScissorY != y || lastScissorW != width || lastScissorH != height) {
        lastScissorX = x;
        lastScissorY = y;
        lastScissorW = width;
        lastScissorH = height;

        if (pXClass->currInterlace) {
            videoHeightMinus1 = pXClass->currVideoHeight * 2 - 1;
        } else {
            videoHeightMinus1 = pXClass->currVideoHeight - 1;
        }

        if (x < 0) {
            x = 0;
        }
        if (y < 0) {
            y = 0;
        }
        if (x >= videoWidthMinus1) {
            x = videoWidthMinus1;
        }
        if (y >= videoHeightMinus1) {
            y = videoHeightMinus1;
        }
        if (x + width > videoWidthMinus1) {
            width = videoWidthMinus1 - x;
        }
        if (y + height > videoHeightMinus1) {
            height = videoHeightMinus1 - y;
        }
        pXClass->scissorX = x;
        pXClass->scissorW = width;

        if (pXClass->currInterlace) {
            pXClass->scissorY = y >> 1;
            pXClass->scissorH = height >> 1;
        } else {
            pXClass->scissorY = y;
            pXClass->scissorH = height;
        }
        pXClass->dirtyRenderStates |= XDIRTY_SCISSOR;
    }
}

/*
================
XDrawOffset

Moves all that is drawn
================
*/
void XDrawOffset(s32 x, s32 y)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->currInterlace) {
        if (pXClass->offsetX != x + 2048 || pXClass->offsetY != y + 2048) {
            pXClass->offsetX = x + 2048;
            pXClass->offsetY = y + 2048;
            XReCalcProjMatrices();
        }
    } else if (pXClass->offsetX != x + 2048 || pXClass->offsetY != y * 2.0f + 2048.0f) {
        pXClass->offsetX = x + 2048;
        pXClass->offsetY = y * 2.0f + 2048.0f;
        XReCalcProjMatrices();
    }
}

/*
================
XDrawOffsetFast

The same without new matrices, which are made when they are needed
================
*/
void XDrawOffsetFast(s32 x, s32 y)
{
    sXClass *pXClass = &gXClass;

    pXClass->offsetX = x + 2048;
    if (pXClass->currInterlace) {
        pXClass->offsetY = y + 2048;
    } else {
        pXClass->offsetY = y * 2.0f + 2048.0f;
    }
    pXClass->projInvalid = true;
}

/*
================
XDepthOffset

Moves the depth of all that is drawn, for things that lie on others
================
*/
void XDepthOffset(f32 offset)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->offsetZ != offset) {
        pXClass->offsetZ = offset;
        XReCalcProjMatrices();
    }
}

/*
================
XDepthOffsetFast

The same without new matrices, which are made when they are needed
================
*/
void XDepthOffsetFast(f32 offset)
{
    sXClass *pXClass = &gXClass;

    pXClass->offsetZ = offset;

    pXClass->projInvalid = true;
}

/*
================
XDepthRange

Sets which part of the depth buffer is used, from 0 to 1
================
*/
void XDepthRange(f32 znear, f32 zfar)
{
    sXClass *pXClass = &gXClass;
    f32 zmax;

    switch (pXClass->depthBufferFormat) {
    case X_32BIT:
        zmax = 4294967295.0f;
        break;
    case X_24BIT:
        zmax = 16777215.0f;
        break;
    case X_16BIT:
        zmax = 65535.0f;
        break;
    default:
        zmax = 0.0f;
        break;
    }
    pXClass->minZValue = (znear * zmax);
    pXClass->maxZValue = (zfar * zmax);

    XReCalcProjMatrices();
}

/*
================
XLight

Sets a light: its direction or its place, and its colour
================
*/
void XLight(eXLight light, f32 rad, f32 nx, f32 ny, f32 nz, u8 r, u8 g, u8 b)
{
    sXClass *pXClass = &gXClass;

    if (light >= X_LIGHT3) {
        return;
    }
    pXClass->lights[light].direction[0] = nx;
    pXClass->lights[light].direction[1] = ny;
    pXClass->lights[light].direction[2] = nz;
    pXClass->lights[light].direction[3] = 0.0f;

    pXClass->lights[light].color[0] = r / 255.0f;
    pXClass->lights[light].color[1] = g / 255.0f;
    pXClass->lights[light].color[2] = b / 255.0f;
    if (light == X_LIGHT_AMBIENT) {
        pXClass->lights[light].color[3] = 0.0f;
    } else {
        pXClass->lights[light].color[3] = 1.0f;
    }
    pXClass->lights[light].radius = rad;
}

/*
================
XLightingMode

Sets whether the lights have a direction or a place
================
*/
void XLightingMode(eXLightingMode mode)
{
    sXClass *pXClass = &gXClass;

    pXClass->lightingMode = mode;
}

f32 oldDensity = -1.0f;

/*
================
XFog

Sets the fog
================
*/
void XFog(eXFogType fogtype, f32 fogdensity, f32 fogstart, f32 fogend, u8 r, u8 g, u8 b)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->fogStart != fogstart || pXClass->fogEnd != fogend || pXClass->fogR != r >> 1 || pXClass->fogG != g >> 1
            || pXClass->fogB != b >> 1 || oldDensity != fogdensity) {
        oldDensity = fogdensity;
        pXClass->fogStart = fogstart;
        pXClass->fogEnd = fogend;
        pXClass->fogDensity = (1.0f - fogdensity) * 255.0f;
        pXClass->fogR = r >> 1;
        pXClass->fogG = g >> 1;
        pXClass->fogB = b >> 1;
        pXClass->dirtyRenderStates |= XDIRTY_FOGCOL;

        pXClass->fogStore[0] = pXClass->fogDensity;
        pXClass->fogStore[1] = pXClass->fogEnd;
        pXClass->fogStore[2] = 0.0f;
        pXClass->fogStore[3] = 255.0f / (pXClass->fogStart - pXClass->fogEnd);
    }
}

/*
================
XTexCoordMode

Sets where a pass gets its texture coordinates from
================
*/
void XTexCoordMode(s32 pass, eXTexCoordMode mode)
{
    sXClass *pXClass = &gXClass;

    pXClass->texCoordMode[pass] = mode;
}

/*
================
XSetTexPasses

Sets how many passes are drawn at most
================
*/
void XSetTexPasses(s32 p)
{
    sXClass *pXClass = &gXClass;

    pXClass->maxPasses = p;
}

/*
================
XSpecular

Sets the light for surfaces that shine
================
*/
void XSpecular(f32 ptX, f32 ptY, f32 ptZ, f32 dirX, f32 dirY, f32 dirZ, u8 r, u8 g, u8 b)
{
    sXClass *pXClass = &gXClass;

    pXClass->specCamPos.x = ptX;
    pXClass->specCamPos.y = ptY;
    pXClass->specCamPos.z = ptZ;

    pXClass->specLightDir.x = dirX;
    pXClass->specLightDir.y = dirY;
    pXClass->specLightDir.z = dirZ;

    Vec3_Normalise(&pXClass->specLightDir);

    pXClass->specR = r >> 1;
    pXClass->specG = g >> 1;
    pXClass->specB = b >> 1;
}

/*
================
XAdditiveAmount

Sets how strong additive blending is
================
*/
void XAdditiveAmount(u32 amount)
{
    sXClass *pXClass = &gXClass;

    pXClass->alphaAddAmount = amount >> 1;
}

/*
================
XMipMapBias

Sets when the smaller versions of a texture are taken
================
*/
void XMipMapBias(s32 bias)
{
    gK = bias;
}
