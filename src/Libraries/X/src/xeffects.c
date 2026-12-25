// xeffects.c -- effects on the whole picture: depth of field, motion blur, smooth edges

#include "common.h"
#include "maths/inc/vecmat.h"

f32 gdofGap = 500.0f;
f32 gdofStart = 2500.0f;
u8 gdofRGBA[4] = { 255, 255, 255, 35 };
sVec2 gdofOffset[8] = {
    { 0.0f, -1.0f },
    { -1.0f, 0.0f },
    { 0.0f, 1.0f },
    { 1.0f, 0.0f },
    { 0.0f, -2.0f },
    { -2.0f, 0.0f },
    { 0.0f, 2.0f },
    { 2.0f, 0.0f }
};

/*
================
XEffectsDepthOfField

Draws the picture over itself eight times, a little moved, each time only over what is further away
================
*/
static void XEffectsDepthOfField(void)
{
    sXClass *pXClass = &gXClass;
    sXSprite spr;
    s32 i;

    XSetTexture(0, (sXTexture *) -1);
    XEnable(X_TEXTURE_PASS_1);
    XDisable(X_TEXTURE_PASS_0);

    XEnable(X_DEPTH_TEST);
    XEnable(X_BLEND);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XDepthMask(false);

    spr.r = gdofRGBA[0];
    spr.g = gdofRGBA[1];
    spr.b = gdofRGBA[2];
    spr.a = gdofRGBA[3];
    spr.texture[0].x = 0.0f;
    spr.texture[0].y = 0.0f;
    spr.texture[1].x = pXClass->videoWidth;
    spr.texture[1].y = 0.0f;
    spr.texture[2].x = pXClass->videoWidth;
    spr.texture[2].y = pXClass->videoHeight;
    spr.texture[3].x = 0.0f;
    spr.texture[3].y = pXClass->videoHeight;

    for (i = 0; i < 8; i++) {
        spr.pos[0].x = gdofOffset[i].x + 0.0f;
        spr.pos[0].y = gdofOffset[i].y + 0.0f;
        spr.pos[0].z = gdofStart + gdofGap * i;
        spr.pos[1].x = pXClass->videoWidth + gdofOffset[i].x;
        spr.pos[1].y = gdofOffset[i].y + 0.0f;
        spr.pos[1].z = gdofStart + gdofGap * i;
        spr.pos[2].x = pXClass->videoWidth + gdofOffset[i].x;
        spr.pos[2].y = pXClass->videoHeight * 2 + gdofOffset[i].y;
        spr.pos[2].z = gdofStart + gdofGap * i;
        spr.pos[3].x = gdofOffset[i].x + 0.0f;
        spr.pos[3].y = pXClass->videoHeight * 2 + gdofOffset[i].y;
        spr.pos[3].z = gdofStart + gdofGap * i;
        XSprite(&spr);
    }

    XDepthMask(true);
    XDisable(X_BLEND);
    XSetTexture(0, NULL);
}

/*
================
XEffectsMotionBlur

Draws the last picture over the new one
================
*/
static void XEffectsMotionBlur(void)
{
    sXClass *pXClass = &gXClass;
    sXSprite spr;

    XSetTexture(0, (sXTexture *) -2);
    XEnable(X_TEXTURE_PASS_1);
    XDisable(X_TEXTURE_PASS_0);

    XEnable(X_BLEND);

    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XDisable(X_DEPTH_TEST);

    spr.r = 127;
    spr.g = 127;
    spr.b = 127;
    spr.a = pXClass->motionBlur * 127.0f;
    spr.pos[0].x = 0.0f;
    spr.pos[0].y = 0.0f;
    spr.pos[0].z = 1.0f;
    spr.pos[1].x = pXClass->videoWidth;
    spr.pos[1].y = 0.0f;
    spr.pos[1].z = 1.0f;
    spr.pos[2].x = pXClass->videoWidth;
    spr.pos[2].y = pXClass->videoHeight * 2;
    spr.pos[2].z = 1.0f;
    spr.pos[3].x = 0.0f;
    spr.pos[3].y = pXClass->videoHeight * 2;
    spr.pos[3].z = 1.0f;
    spr.texture[0].x = 0.0f;
    spr.texture[0].y = 0.0f;
    spr.texture[1].x = pXClass->videoWidth;
    spr.texture[1].y = 0.0f;
    spr.texture[2].x = pXClass->videoWidth;
    spr.texture[2].y = pXClass->videoHeight;
    spr.texture[3].x = 0.0f;
    spr.texture[3].y = pXClass->videoHeight;
    XSprite(&spr);

    XEnable(X_DEPTH_TEST);
    XDisable(X_BLEND);
    XSetTexture(0, NULL);
}

/*
================
XEffectsAntiAlias

Draws the picture over itself, moved by half a pixel. Nothing calls it
================
*/
static void XEffectsAntiAlias(void)
{
    sXClass *pXClass = &gXClass;
    sXSprite spr;
    f32 yHalfOffset;

    if (XGetInteger(X_INTEGER_FIELD)) {
        yHalfOffset = 1.0f;
    } else {
        yHalfOffset = 0.0f;
    }

    XSetTexture(0, (sXTexture *) -1);
    XTexClamp(X_CLAMP_CLAMP);

    if (1) {    // a setting of the time of compiling; its name is lost
        XTexFilter(X_FILTER_BILINEAR, X_FILTER_BILINEAR);
    } else {
        XTexFilter(X_FILTER_NEAREST, X_FILTER_NEAREST);
    }

    XEnable(X_TEXTURE_PASS_0);
    XDisable(X_TEXTURE_PASS_1);

    XDisable(X_DEPTH_TEST);
    XEnable(X_BLEND);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XDepthMask(false);

    spr.r = 255;
    spr.g = 255;
    spr.b = 255;
    spr.a = 128;
    spr.texture[0].x = 0.0f;
    spr.texture[0].y = 0.0f;
    spr.texture[1].x = pXClass->videoWidth;
    spr.texture[1].y = 0.0f;
    spr.texture[2].x = pXClass->videoWidth;
    spr.texture[2].y = pXClass->videoHeight;
    spr.texture[3].x = 0.0f;
    spr.texture[3].y = pXClass->videoHeight;

    spr.pos[0].x = -1.0f;
    spr.pos[0].y = -0.5f + yHalfOffset;
    spr.pos[0].z = 1.0f;
    spr.pos[1].x = -1.0f + pXClass->videoWidth;
    spr.pos[1].y = -0.5f + yHalfOffset;
    spr.pos[1].z = 1.0f;
    spr.pos[2].x = -1.0f + pXClass->videoWidth;
    spr.pos[2].y = pXClass->videoHeight * 2 + -0.5f + yHalfOffset;
    spr.pos[2].z = 1.0f;
    spr.pos[3].x = -1.0f;
    spr.pos[3].y = pXClass->videoHeight * 2 + -0.5f + yHalfOffset;
    spr.pos[3].z = 1.0f;
    XSprite(&spr);

    XDepthMask(true);
    XDisable(X_BLEND);
    XSetTexture(0, NULL);
    XTexFilter(X_FILTER_BILINEAR, X_FILTER_BILINEAR);
    XTexClamp(X_CLAMP_REPEAT);
}

/*
================
XEffectsSwapBuffers

Draws the effects that are on, before the picture is shown
================
*/
void XEffectsSwapBuffers(void)
{
    sXClass *pXClass = &gXClass;

    if (pXClass->renderState[X_DEPTH_OF_FIELD]) {
        XEffectsDepthOfField();
    }

    if (pXClass->renderState[X_MOTION_BLUR]) {
        XEffectsMotionBlur();
    }
}
