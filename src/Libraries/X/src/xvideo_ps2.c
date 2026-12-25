// xvideo_ps2.c -- the video mode, the frame buffers and clearing them

#include "common.h"
#include "x.h"
#include "xdma_ps2.inl"
#include "xmem_ps2.inl"
#include "maths/inc/vecmat.h"

static int handlercallcount = 0;
static int lastFrameHandlerCalls;

/*
================
XVIF1Handler

Called when the DMA list of a frame has been drawn
================
*/
static int XVIF1Handler(int arg)
{
    XTimeBarEnd(0);

    *VIF1_FBRST = 8;    // go on after the stall

    handlercallcount++;

    ExitHandler();

    return 0;
}

/*
================
XVideoInit

Sets the defaults
================
*/
void XVideoInit(void)
{
    sXClass *pXClass = &gXClass;

    pXClass->screenAdjustX = 0;
    pXClass->screenAdjustY = 0;

    pXClass->ntsc = 0;
    pXClass->interlace = 0;

    pXClass->frameNumber = 0;
}

/*
================
XVideoMode

Sets the video mode, and places the buffers in the video memory: first the picture on the screen, then the one that is drawn,
the depth buffer and the textures
================
*/
void XVideoMode(eXVideoMode mode, eXFormat colour, eXFormat depth, s32 width, s32 height)
{
    sXClass *pXClass = &gXClass;
    s16 interlace;
    s16 vidmode;
    s16 colourFormat;
    u32 colourBufferSize;
    s16 depthFormat;
    u32 depthBufferSize;
    u32 frontBufferPos;
    u32 drawBufferPos;
    u32 zBufferPos;
    u32 texBufferPos;
    s32 realHeight;

    if (pXClass->frameNumber) {
        sceGsSyncPath(0, 0);
    }

    interlace = SCE_GS_INTERLACE;
    if (mode == X_PAL_NON_INTERLACED || mode == X_NTSC_NON_INTERLACED) {
        interlace = SCE_GS_NOINTERLACE;
    }
    pXClass->currInterlace = interlace;
    vidmode = SCE_GS_PAL;
    if (mode == X_NTSC_NON_INTERLACED || mode == X_NTSC_INTERLACED) {
        vidmode = SCE_GS_NTSC;

        height = 448;
    }

    sceGsResetPath();

    XGifClearVram();
    sceGsSyncV(0);

    sceGsSyncV(0);
    if (interlace == SCE_GS_INTERLACE) {
        sceGsResetGraph(0, SCE_GS_INTERLACE, vidmode, SCE_GS_FRAME);
    } else {
        sceGsResetGraph(0, SCE_GS_INTERLACE, vidmode, SCE_GS_FIELD);
    }
    *VIF1_ERR = 6;    // take no notice of tag mistakes

    if (interlace == SCE_GS_INTERLACE) {
        height >>= 1;
    }

    switch (colour) {
    case X_32BIT:
        colourFormat = SCE_GS_PSMCT32;
        colourBufferSize = 4;
        break;
    case X_16BIT:
        colourFormat = SCE_GS_PSMCT16S;
        colourBufferSize = 2;
        break;
    default:
        colourFormat = SCE_GS_PSMCT32;
        colourBufferSize = 0;
    }
    switch (depth) {
    case X_32BIT:
        depthFormat = SCE_GS_PSMZ32;
        depthBufferSize = 4;
        pXClass->minZValue = 0;
        pXClass->maxZValue = 0x3FFFFFFF;
        break;
    case X_24BIT:
        depthFormat = SCE_GS_PSMZ24;
        depthBufferSize = 4;
        pXClass->minZValue = 0;
        pXClass->maxZValue = 0xFFFFFF;
        break;
    case X_16BIT:
        if (colour == X_16BIT) {
            depthFormat = SCE_GS_PSMZ16S;
        } else {
            depthFormat = SCE_GS_PSMZ16;
        }
        depthBufferSize = 2;
        pXClass->minZValue = 0;
        pXClass->maxZValue = 0xFFFF;
        break;
    default:
        depthFormat = 0;
        depthBufferSize = 0;
    }

    realHeight = (height + 63) & ~63;

    frontBufferPos = 0;
    drawBufferPos = frontBufferPos + realHeight * width / 4096;
    zBufferPos = drawBufferPos + (colourBufferSize * (realHeight * width) >> 13);
    texBufferPos = zBufferPos + (depthBufferSize * (realHeight * width) >> 13);

    if (vidmode == SCE_GS_NTSC) {
        sceGsSetDefDispEnv(&pXClass->dispEnv, SCE_GS_PSMCT16, width, height, 0, 0);
        pXClass->dispEnv.display.DX = pXClass->screenAdjustX * 3 + 620;
        pXClass->dispEnv.display.DY = pXClass->screenAdjustY + 46;
    } else {
        sceGsSetDefDispEnv(&pXClass->dispEnv, SCE_GS_PSMCT16, width, height, 0, 0);
        pXClass->dispEnv.display.DX = pXClass->screenAdjustX * 3 + 656;
        pXClass->dispEnv.display.DY = pXClass->screenAdjustY + 56;
    }
    pXClass->dispEnv.dispfb.FBP = frontBufferPos;

    memset(&pXClass->drawEnvTag, 0, sizeof(pXClass->drawEnvTag));
    pXClass->drawEnvTag.NLOOP = 14;
    pXClass->drawEnvTag.EOP = 1;
    pXClass->drawEnvTag.NREG = 1;
    pXClass->drawEnvTag.REGS0 = 14;
    sceGsSetDefDrawEnv(&pXClass->drawEnv, colourFormat, width, height, 0, depthFormat);
    pXClass->drawEnv.frame1.FBP = drawBufferPos;
    pXClass->drawEnv.zbuf1.ZBP = zBufferPos;
    pXClass->drawEnv.zbuf1.ZMSK = 0;
    sceGsSetDefClear(&pXClass->drawClear, 1, 0, 0, width, height, 0, 0, 0, 0, 0);

    memset(&pXClass->drawScreenEnvTag, 0, sizeof(pXClass->drawScreenEnvTag));
    pXClass->drawScreenEnvTag.NLOOP = 18;
    pXClass->drawScreenEnvTag.EOP = 1;
    pXClass->drawScreenEnvTag.NREG = 1;
    pXClass->drawScreenEnvTag.REGS0 = 14;
    sceGsSetDefDrawEnv(&pXClass->drawScreenEnv, SCE_GS_PSMCT16, width, height, 0, depthFormat);
    pXClass->drawScreenEnv.zbuf1.ZMSK = 1;
    pXClass->drawScreenEnv.frame1.FBP = frontBufferPos;
    pXClass->drawScreenEnv.zbuf1.ZBP = zBufferPos;
    pXClass->drawScreenEnv.xyoffset1.OFX = 0;
    pXClass->drawScreenEnv.xyoffset1.OFY = 0;

    memset(&pXClass->drawScreenCopy, 0, sizeof(pXClass->drawScreenCopy));
    pXClass->drawScreenCopy.test.ATE = 1;
    pXClass->drawScreenCopy.test.ATST = 1;
    pXClass->drawScreenCopy.test.ZTE = 1;
    pXClass->drawScreenCopy.test.ZTST = 1;
    pXClass->drawScreenCopy.testReg = SCE_GS_TEST_1;

    pXClass->drawScreenCopy.clamp.WMS = 1;
    pXClass->drawScreenCopy.clamp.WMT = 1;
    pXClass->drawScreenCopy.clampReg = SCE_GS_CLAMP_1;

    pXClass->drawScreenCopy.tex1.LCM = 0;
    pXClass->drawScreenCopy.tex1.MXL = 0;
    pXClass->drawScreenCopy.tex1.MMAG = pXClass->blendCopy;
    pXClass->drawScreenCopy.tex1.MMIN = pXClass->blendCopy;
    pXClass->drawScreenCopy.tex1.MTBA = 0;
    pXClass->drawScreenCopy.tex1.L = 0;
    pXClass->drawScreenCopy.tex1.K = 0;
    pXClass->drawScreenCopy.tex1Reg = SCE_GS_TEX1_1;

    pXClass->drawScreenCopy.tex0.TBP0 = drawBufferPos * 32;
    pXClass->drawScreenCopy.tex0.TBW = width / 64;
    pXClass->drawScreenCopy.tex0.PSM = colourFormat;
    pXClass->drawScreenCopy.tex0.TW = 10;
    if (interlace) {
        pXClass->drawScreenCopy.tex0.TH = 8;
    } else {
        pXClass->drawScreenCopy.tex0.TH = 9;
    }
    pXClass->drawScreenCopy.tex0Reg = SCE_GS_TEX0_1;

    pXClass->drawScreenCopy.prim.PRIM = 6;
    pXClass->drawScreenCopy.prim.TME = 1;
    pXClass->drawScreenCopy.prim.FST = 1;
    pXClass->drawScreenCopy.primReg = SCE_GS_PRIM;

    pXClass->drawScreenCopy.rgbaq.R = 128;
    pXClass->drawScreenCopy.rgbaq.G = 128;
    pXClass->drawScreenCopy.rgbaq.B = 128;
    pXClass->drawScreenCopy.rgbaq.A = 0;
    pXClass->drawScreenCopy.rgbaqReg = SCE_GS_RGBAQ;

    pXClass->drawScreenCopy.uv1.U = 0;
    pXClass->drawScreenCopy.uv1.V = 0;
    pXClass->drawScreenCopy.uv1Reg = SCE_GS_UV;

    pXClass->drawScreenCopy.xyz1.X = 0;
    pXClass->drawScreenCopy.xyz1.Y = 0;
    pXClass->drawScreenCopy.xyz1Reg = SCE_GS_XYZ2;

    pXClass->drawScreenCopy.uv2.U = width * 16;
    pXClass->drawScreenCopy.uv2.V = height * 16;
    pXClass->drawScreenCopy.uv2Reg = SCE_GS_UV;

    pXClass->drawScreenCopy.xyz2.X = width * 16;
    pXClass->drawScreenCopy.xyz2.Y = height * 16;
    pXClass->drawScreenCopy.xyz2Reg = SCE_GS_XYZ2;

    pXClass->videoWidth = width;
    pXClass->videoHeight = height;
    pXClass->currVideoWidth = pXClass->videoWidth;
    pXClass->currVideoHeight = pXClass->videoHeight;
    pXClass->videoMode = mode;
    pXClass->frameBufferFormat = colour;
    pXClass->depthBufferFormat = depth;

    pXClass->field = 0;
    pXClass->clearR = 0;
    pXClass->clearG = 0;
    pXClass->clearB = 0;
    pXClass->clearA = 0;
    pXClass->clearDepth = 0;
    pXClass->scissorX = 3;
    pXClass->scissorY = 3;
    pXClass->scissorW = width - 6;
    pXClass->scissorH = height - 6;

    pXClass->textureStart = texBufferPos * 32;
    pXClass->textureStartVRAM = pXClass->textureStart;
    pXClass->textureNext = pXClass->textureStart;
    pXClass->uploadCount += 2;

    pXClass->depthPointer = zBufferPos;
    pXClass->currDepthPointer = pXClass->depthPointer;

    pXClass->ntsc = vidmode == SCE_GS_NTSC;
    pXClass->interlace = interlace == SCE_GS_INTERLACE;
    pXClass->currInterlace = pXClass->interlace;
    pXClass->ps2FrameFormat = colourFormat;
    pXClass->ps2DepthFormat = depthFormat;

    pXClass->halfFrameRate = 0;

    sceGsSyncV(0);

    FlushCache(WRITEBACK_DCACHE);
    sceGsPutDispEnv(&pXClass->dispEnv);
    sceGsPutDrawEnv(&pXClass->drawEnvTag);

    pXClass->currFrameReg = *(u64 *) &pXClass->drawEnv.frame1;
    pXClass->frameReg = pXClass->currFrameReg;

    sceGsSyncV(0);

    sceGsSyncPath(0, 0);

    AddIntcHandler(INTC_VIF1, XVIF1Handler, -1);

    EnableIntc(INTC_VIF1);

    pXClass->dirtyRenderStates = XDIRTY_ALL;

    pXClass->spriteXOffset = 0.0f;
    pXClass->spriteYOffset = 0.0f;
    pXClass->spriteXScale = 1.0f;
    if (interlace) {
        pXClass->spriteYScale = 0.5f;
    } else {
        pXClass->spriteYScale = 1.0f;
    }
    pXClass->currSpriteXOffset = 0.0f;
    pXClass->currSpriteYOffset = 0.0f;
    pXClass->currSpriteXScale = 1.0f;
    if (interlace) {
        pXClass->currSpriteYScale = 0.5f;
    } else {
        pXClass->currSpriteYScale = 1.0f;
    }
}

/*
================
XVideoSwapBuffers

Waits for the drawing and the screen, and copies the picture to the screen
================
*/
void XVideoSwapBuffers(void)
{
    sXClass *pXClass = &gXClass;
    s32 field;

    XTimeBarEnd(1);
    sceGsSyncPath(0, 0);

    if (pXClass->halfFrameRate) {
        do {
            field = sceGsSyncV(0);
        } while (field);
    } else {
        field = sceGsSyncV(0);
    }

    lastFrameHandlerCalls = handlercallcount;
    handlercallcount = 0;

    XTimeBarStart(0);
    XTimeBarStart(1);

    pXClass->field = field;

    if (pXClass->interlace) {
        sceGsSetHalfOffset(&pXClass->drawEnv, 2048, 2048, field);
    }

    sceGsPutDispEnv(&pXClass->dispEnv);
    sceGsPutDrawEnv(&pXClass->drawScreenEnvTag);

    sceGsSyncPath(0, 0);
    sceGsPutDrawEnv(&pXClass->drawEnvTag);
    sceGsSyncPath(0, 0);

    pXClass->currFrameReg = pXClass->frameReg;

    pXClass->frameNumber++;

    pXClass->vertsDrawn = 0;
    pXClass->shapesDrawn = 0;
    pXClass->polysDrawn = 0;
    pXClass->clippedVertsDrawn = 0;
    pXClass->clippedShapesDrawn = 0;
    pXClass->clippedPolysDrawn = 0;
    pXClass->texUploads = 0;

    pXClass->dirtyRenderStates |= XDIRTY_SCISSOR | XDIRTY_FILTER;
}

/*
================
XClearColor

Sets the colour for XClear
================
*/
void XClearColor(u8 r, u8 g, u8 b, u8 a)
{
    sXClass *pXClass = &gXClass;

    pXClass->clearR = r >> 1;
    pXClass->clearG = g >> 1;
    pXClass->clearB = b >> 1;
    pXClass->clearA = a >> 1;
}

/*
================
XClearDepth

Sets the depth for XClear
================
*/
void XClearDepth(f32 depth)
{
    sXClass *pXClass = &gXClass;

    pXClass->clearDepth = depth;
}

/*
================
XClear

Clears the picture. The depth buffer is cleared as well if bit 1 of the mask is set
================
*/
void XClear(u32 mask)
{
    sXClass *pXClass = &gXClass;
    u32 *pDma;

    pDma = XRenderStateData();
    if (pDma) {
        XDMAAddCall(X_VIF1, pDma);
    }

    pDma = XMemAlloc(112);
    if (pDma) {
        pDma[0] = 0x60000006;
        pDma[1] = 0;

        pDma[2] = 0x11000000;
        pDma[3] = 0x50000006;

        pDma[4] = 0x8001;
        pDma[5] = 0x50034000;
        pDma[6] = 0x55EEE;
        pDma[7] = 0;

        pDma[8] = 0x30003;
        pDma[9] = 0;
        pDma[10] = SCE_GS_TEST_1;
        pDma[11] = 0;

        pDma[12] = pXClass->currDepthPointer | (pXClass->ps2DepthFormat << 24);
        pDma[13] = (mask & 2) == 0;
        pDma[14] = SCE_GS_ZBUF_1;
        pDma[15] = 0;

        pDma[16] = pXClass->clearR | (pXClass->clearG << 8) | (pXClass->clearB << 16) | (pXClass->clearA << 24);
        pDma[17] = 0x3F800000;
        pDma[18] = 1;
        pDma[19] = 0;

        pDma[20] = (1984 - (pXClass->videoWidth >> 1)) << 4;
        pDma[21] = (1984 - (pXClass->videoHeight >> 1)) << 4;
        pDma[22] = pXClass->clearDepth;
        pDma[23] = 0;

        pDma[24] = ((pXClass->videoWidth >> 1) + 2112) << 4;
        pDma[25] = ((pXClass->videoHeight >> 1) + 2112) << 4;
        pDma[26] = pXClass->clearDepth;
        pDma[27] = 0;

        XDMAAddCall(X_VIF1, pDma);

        pXClass->dirtyRenderStates |= XDIRTY_TEST | XDIRTY_ZBUF;
    }
}

/*
================
XVideoAdjust

Moves the picture on the screen
================
*/
void XVideoAdjust(s32 dx, s32 dy)
{
    sXClass *pXClass = &gXClass;

    pXClass->screenAdjustX = dx;
    pXClass->screenAdjustY = dy;

    if (pXClass->ntsc) {
        pXClass->dispEnv.display.DX = dx * 3 + 620;
        pXClass->dispEnv.display.DY = dy + 46;
    } else {
        pXClass->dispEnv.display.DX = dx * 3 + 656;
        pXClass->dispEnv.display.DY = dy + 56;
    }
}

/*
================
XGifClearVram

Fills the video memory with black
================
*/
void XGifClearVram(void)
{
    sceGifPacket gif_pkt;
    sceDmaChan *dmaGIF;
    u32 r;
    u32 g;
    u32 b;
    u32 a;

    dmaGIF = NULL;

    r = g = b = a = 0;

    dmaGIF = sceDmaGetChan(SCE_DMA_GIF);

    sceGifPkInit(&gif_pkt, (u_long128 *) 0x70000000);
    sceGifPkReset(&gif_pkt);

    sceGifPkAddGsData(&gif_pkt, 0x100000000000800AL);
    sceGifPkAddGsData(&gif_pkt, 14);

    sceGifPkAddGsData(&gif_pkt, 1);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_PRMODECONT);

    sceGifPkAddGsData(&gif_pkt, 0);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_DTHE);

    sceGifPkAddGsData(&gif_pkt, 0x100000);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_FRAME_1);

    sceGifPkAddGsData(&gif_pkt, 0);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_XYOFFSET_1);

    sceGifPkAddGsData(&gif_pkt, 0x03FF000003FF0000L);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_SCISSOR_1);

    sceGifPkAddGsData(&gif_pkt, 0x30000);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_TEST_1);

    sceGifPkAddGsData(&gif_pkt, 6);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_PRIM);

    sceGifPkAddGsData(&gif_pkt, r | ((long) g << 8) | ((long) b << 16) | ((long) a << 24) | 0x3F80000000000000L);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_RGBAQ);

    sceGifPkAddGsData(&gif_pkt, 0);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_XYZF2);

    sceGifPkAddGsData(&gif_pkt, 0x3FF03FF0);
    sceGifPkAddGsData(&gif_pkt, SCE_GS_XYZF2);

    sceGifPkTerminate(&gif_pkt);

    sceGsSyncPath(0, 0);

    sceDmaSendN(dmaGIF, (void *) ((int) gif_pkt.pBase | 0x80000000), sceGifPkSize(&gif_pkt));
    sceGsSyncPath(0, 0);
}

/*
================
FindItem

Finds a line in a file by its beginning, and returns what is behind the =, or NULL
================
*/
char *FindItem(char *pItem, char *where, s32 limit)
{
    s32 len = strlen(pItem);
    s32 offset = 0;
    char c;

    while (offset < limit) {
        if (strncmp(pItem, where + offset, len)) {
            // to the end of the line
            while (1) {
                c = where[offset];
                if (c == '\r') {
                    break;
                }
                offset++;
            }

            // and to the start of the next
            while (1) {
                c = where[offset];
                if (c != '\n' && c != '\r') {
                    break;
                }
                offset++;
            }
        } else {
            offset += len;
            while (1) {
                c = where[offset];
                if (c != ' ' && c != '=') {
                    break;
                }
                offset++;
            }
            return where + offset;
        }
    }
    return NULL;
}

/*
================
XSetTVMode

Sets the mode that XGetConsoleVideoMode returns
================
*/
void XSetTVMode(eXTVMode mode)
{
    gXClass.tvmode = mode;
}

/*
================
XGetConsoleVideoMode

Whether the program is for PAL or NTSC: by XSetTVMode, or by the VMODE line of SYSTEM.CNF
================
*/
eXTVMode XGetConsoleVideoMode(void)
{
    char *pBuff;
    sFMFile *pFile = NULL;
    s32 length;
    char *pMode;

    if (gXClass.tvmode != X_TV_MODE_UNDETECTED) {
        return gXClass.tvmode;
    }

    // room for the file, on a cache line of its own
    pBuff = alloca(2048);
    pBuff = (char *) (((u32) pBuff + 63) & ~63);

    if (FMExists("SYSTEM.CNF")) {
        FMOpen(&pFile, "SYSTEM.CNF", FM_PERMISSION_READ_ONLY);
        length = FMLength(pFile);
        FMRead(pFile, pBuff, length);
        FMClose(&pFile);

        pMode = FindItem("VMODE", pBuff, length);
        if (pMode) {
            if (strncmp("PAL", pMode, 3) != 0) {
                return X_TV_MODE_NTSC;
            }
        }
    }

    return X_TV_MODE_PAL;
}

/*
================
XGetZBufferVal

Always 1 on the PS2
================
*/
f32 XGetZBufferVal(s32 ScreenX, s32 ScreenY)
{
    return 1.0f;
}
