// xmain.c -- starts and stops the graphics library's parts, and swaps the buffers

#include "common.h"
#include "xdma_ps2.inl"
#include "xmem_ps2.inl"
#include "maths/inc/vecmat.h"

sTimeBar gTimeBars[32];
sXClass gXClass;
sATXManagerClass gATXManagerClass;

/*
================
XInit

Starts the library
================
*/
s32 XInit(void)
{
    XVideoInit();

    XMemInit();

    XDMAInit();

    XRenderStateInit();

    XArrayInit();

    XMathInit();

    XCameraInit();

    XTexInit();

    X_ATXInit();

    gXClass.gTimeBarDisplay = FALSE;

    return 1;
}

/*
================
XTerm

Ends the library
================
*/
void XTerm(void)
{
    XTexTerm();

    XMemTerm();

    XDMATerm();
}

/*
================
XSwapBuffers

Shows the picture that was drawn, and starts the next one
================
*/
void XSwapBuffers(void)
{
    XEffectsSwapBuffers();

    if (gXClass.gTimeBarDisplay) {
        XReportTimeBars();
    }

    gXClass.dirtyRenderStates |= XDIRTY_TEX0 | XDIRTY_ALPHA;

    XVideoSwapBuffers();
    XTexSwapBuffers();
    XDMASwapBuffers();
    XMemSwapBuffers();
}

/*
================
XResetTimebars

Clears the time bars that aren't used any more
================
*/
void XResetTimebars(void)
{
    u32 i;

    for (i = 0; i < 32; i++) {
        if (gTimeBars[i].used == 0) {
            gTimeBars[i].start = 0;
            gTimeBars[i].end = 0;
        }
    }
}

f32 gTimeBarYOffset = 425.0f;

/*
================
XReportTimeBars

Draws the time bars: how long each part of a frame took
================
*/
void XReportTimeBars(void)
{
    u32 i;
    sXSprite spr;
    u32 count;

    XSetTexture(0, NULL);
    XEnable(X_BLEND);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XDisable(X_DEPTH_TEST);

    for (i = 0; i < 32; i++) {
        if (gTimeBars[i].used) {
            // how long a frame is
            spr.r = 128;
            spr.g = 128;
            spr.b = 128;
            spr.a = 100;

            spr.pos[0].x = 0.0f;
            spr.pos[0].y = gTimeBarYOffset + i * 8;
            spr.pos[0].z = 1.0f;
            spr.pos[1].x = 313.0f;
            spr.pos[1].y = gTimeBarYOffset + i * 8;
            spr.pos[1].z = 1.0f;
            spr.pos[2].x = 313.0f;
            spr.pos[2].y = gTimeBarYOffset + i * 8 + 4.0f;
            spr.pos[2].z = 1.0f;
            spr.pos[3].x = 0.0f;
            spr.pos[3].y = gTimeBarYOffset + i * 8 + 4.0f;
            spr.pos[3].z = 1.0f;

            XSprite(&spr);

            count = gTimeBars[i].count / 0x4923;

            // green within a frame, yellow within two, then red
            if (count < 313) {
                spr.r = 0;
                spr.g = 128;
                spr.b = 0;
                spr.a = 130;
            } else if (count < 626) {
                spr.r = 128;
                spr.g = 100;
                spr.b = 0;
                spr.a = 130;
            } else {
                spr.r = 128;
                spr.g = 0;
                spr.b = 0;
                spr.a = 130;
            }

            spr.pos[0].x = 0.0f;
            spr.pos[1].x = count;
            spr.pos[2].x = count;
            spr.pos[3].x = 0.0f;

            XSprite(&spr);

            gTimeBars[i].used--;
        }
    }

    XEnable(X_DEPTH_TEST);
    XDisable(X_BLEND);

    // start the timer again
    *T0_MODE = 0xC3;
    *T0_COMP = 0x7FFF;
}

/*
================
XLoadShader

Loads a VU1 program if it isn't there
================
*/
void XLoadShader(u32 shaderId)
{
    if (!XDMAIsLoaded(X_VIF1, (u32 *) shaderId)) {
        XDMALoadProg(X_VIF1, (u32 *) shaderId);
    }
}

/*
================
XCallShader

Sends data to a VU1 program, and starts it
================
*/
void XCallShader(void *shader, void *pData, s32 size)
{
    u32 *pStateData;

    pStateData = XRenderStateData();
    if (pStateData) {
        XDMAAddCall(X_VIF1, pStateData);
    }

    XDMAAddRefUnpack(X_VIF1, pData, size >> 4, 0x8000, 0xC000000, size >> 4);
    XDMAAddMSCAL(X_VIF1, shader);
}

/*
================
XAllocFrameMem

Memory that is good until the frame is drawn
================
*/
void *XAllocFrameMem(s32 size)
{
    return XMemAlloc(size);
}

/*
================
XBlendCopy

Sets whether the picture is smoothed when it is copied to the screen
================
*/
void XBlendCopy(s32 enabled)
{
    gXClass.blendCopy = enabled;
}

/*
================
XBluriness

Sets by how much of a pixel the copy is moved, which makes it blurred
================
*/
void XBluriness(eXBlurEffect xBlur, eXBlurEffect yBlur)
{
    gXClass.xbluriness = xBlur;
    gXClass.drawScreenCopy.uv1.U = (gXClass.drawScreenCopy.uv1.U & ~0xF) + xBlur;
    gXClass.drawScreenCopy.uv2.U = (gXClass.drawScreenCopy.uv2.U & ~0xF) + xBlur;

    gXClass.ybluriness = yBlur;
    gXClass.drawScreenCopy.uv1.V = (gXClass.drawScreenCopy.uv1.V & ~0xF) + yBlur;
    gXClass.drawScreenCopy.uv2.V = (gXClass.drawScreenCopy.uv2.V & ~0xF) + yBlur;
}
