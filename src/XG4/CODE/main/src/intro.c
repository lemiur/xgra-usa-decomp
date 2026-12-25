// intro.c -- splash screens and the intro movie

#include "common.h"
#include "maths/inc/vecmat.h"
#include "input/inc/input.h"

/*
================
ShowSplashScreen

Does nothing in the release. The rest shows a picture until a button is pressed, for at least minDelaySec and at most delaySec
================
*/
void ShowSplashScreen(char *pXTXResFilename, s32 delaySec, s32 minDelaySec)
{
    sXTexture *pXTX = NULL;
    sXTexture **ppRes = NULL;
    s32 frames = 0;
    sXSprite spr;
    f32 u;
    f32 v;
    s32 Hz;

    return;    // splash screens are turned off; the rest is never reached

    Hz = 60;

    u = XGetInteger(X_INTEGER_WIDTH);
    v = XGetInteger(X_INTEGER_HEIGHT);

    spr.b = 255;
    spr.g = 255;
    spr.r = 255;
    spr.a = 0;
    spr.pos[0].z = spr.pos[1].z = spr.pos[2].z = spr.pos[3].z = 1.0f;
    spr.pos[0].x = 0.0f;
    spr.pos[0].y = 0.0f;
    spr.pos[1].x = XGetInteger(X_INTEGER_WIDTH);
    spr.pos[1].y = 0.0f;
    spr.pos[2].x = XGetInteger(X_INTEGER_WIDTH);
    spr.pos[2].y = XGetInteger(X_INTEGER_HEIGHT);
    spr.pos[3].x = 0.0f;
    spr.pos[3].y = XGetInteger(X_INTEGER_HEIGHT);
    spr.texture[0].x = 0.0f;
    spr.texture[0].y = v;
    spr.texture[1].x = u;
    spr.texture[1].y = v;
    spr.texture[2].x = u;
    spr.texture[2].y = 0.0f;
    spr.texture[3].x = 0.0f;
    spr.texture[3].y = 0.0f;

    ResLoad(pXTXResFilename, (void **) &ppRes, 0xFFFFFFFF);

    pXTX = *ppRes;

    XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XEnable(X_BLEND);
    while (frames++ < Hz * delaySec) {
        XClear(3);
        XSetTexture(0, pXTX);
        XSprite(&spr);
        XSwapBuffers();

        if (spr.a < 254) {
            spr.a += 2;
        }
        InputPadUpdateState();

        if (Hz * minDelaySec <= frames && InputPadIsAnyButtonHit(0)) {
            break;
        }
    }
    while (spr.a >= 3) {
        XClear(3);
        XSetTexture(0, pXTX);
        XSprite(&spr);
        XSwapBuffers();
        spr.a -= 2;
    }

    XClear(3);
    XSwapBuffers();
    XClear(3);
    XSwapBuffers();

    XSetTexture(0, NULL);
    XSetTexture(1, NULL);
    XSetTexture(2, NULL);
    XSetTexture(3, NULL);

    ResFree((void **) &ppRes);
}

/*
================
IntroMoviePlay

Plays the film of the intro
================
*/
void IntroMoviePlay(void)
{
    int sceTvMode;

    ShowSplashScreen("legal.txl", 10, 10);

    if (gMainVar.BasicTVMode == X_TV_MODE_PAL) {
        sceTvMode = 3;
    } else {
        sceTvMode = 2;
    }

    if (sceTvMode == 3) {
        mpegStrPlay("cdrom0:\\XGRA\\MOVIES\\PS2\\INTRPAL.PSS;1", 1, sceTvMode, 0, 0, 0);
    } else {
        mpegStrPlay("cdrom0:\\XGRA\\MOVIES\\PS2\\INTRNTSC.PSS;1", 1, sceTvMode, 0, 0, 0);
    }
}
