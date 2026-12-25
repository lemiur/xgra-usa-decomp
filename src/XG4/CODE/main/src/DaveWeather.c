// DaveWeather.c -- rain and snow around the camera: drops, flakes and mist, drawn as strips of quads

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "daveweather.h"

sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
sDaveWeatherClass gDaveWeatherVar;
static s32 rgiState[57];

/*
================
VfxVu0_random_init

Starts the random generator of vector unit 0 and drops its first three numbers
================
*/
void VfxVu0_random_init(f32 seed)
{
    __asm__ __volatile__(
        "lqc2         vf1, %0\n"
        "vrinit       R, vf1x\n"
        "vrnext.x     vf1, R\n"
        "vrnext.x     vf1, R\n"
        "vrnext.x     vf1, R\n"
        : : "m"(seed));
}

/*
================
VfxRandom

A number from the random generator of vector unit 0, from 1 up to 2. The first number stirs the generator, the seventh behind it is the result
================
*/
float VfxRandom(void)
{
    float value;

    __asm__ __volatile__(
        "vrnext.x     vf2, R\n"
        "vrnext.x     vf1, R\n"
        "vrnext.x     vf1, R\n"
        "vrnext.x     vf1, R\n"
        "vrnext.x     vf1, R\n"
        "vrnext.x     vf1, R\n"
        "vrxor        R, vf2x\n"
        "vrnext.x     vf1, R\n"
        "qmfc2        %0, vf1\n"
        : "=r"(value));

    return value;
}

/*
================
VfxVu0RenderBill

Writes the four corners of a sprite that faces the camera
================
*/
void VfxVu0RenderBill(sVfx_CommonSprite *pSpr, sVec4 *pVecs, sMat44 *pCamMat)
{
    __asm__ __volatile__(
        "lqc2         vf9, 0x00(%0)\n"
        "lqc2         vf10, 0x00(%2)\n"
        "lqc2         vf11, 0x10(%2)\n"
        "lqc2         vf12, 0x20(%2)\n"
        "lqc2         vf14, 0x10(%0)\n"
        "lqc2         vf15, 0x20(%0)\n"
        "lqc2         vf16, 0x30(%0)\n"
        "vadd.xy      vf1, vf0, vf15\n"
        "vadd.xy      vf2, vf0, vf16\n"
        "vmr32.xyzw   vf3, vf0\n"
        "vsub.xyz     vf5, vf5, vf5\n"
        "vsub.xyz     vf6, vf6, vf6\n"
        "vsub.xyz     vf7, vf7, vf7\n"
        "vsub.xyz     vf8, vf8, vf8\n"
        "vsub.z       vf1, vf1, vf1\n"
        "vsub.z       vf2, vf2, vf2\n"
        "vsubx.x      vf5, vf0, vf14x\n"
        "vaddx.x      vf6, vf0, vf14x\n"
        "vsubx.x      vf7, vf0, vf14x\n"
        "vaddx.x      vf8, vf0, vf14x\n"
        "vaddy.y      vf5, vf0, vf14y\n"
        "vaddy.y      vf6, vf0, vf14y\n"
        "vsuby.y      vf7, vf0, vf14y\n"
        "vsuby.y      vf8, vf0, vf14y\n"
        "vmulax.xyz   ACC, vf10, vf1x\n"
        "vmadday.xyz  ACC, vf11, vf1y\n"
        "vmaddz.xyz   vf28, vf12, vf1z\n"
        "vmulax.xyz   ACC, vf10, vf2x\n"
        "vmadday.xyz  ACC, vf11, vf2y\n"
        "vmaddz.xyz   vf29, vf12, vf2z\n"
        "vmulax.xyz   ACC, vf10, vf3x\n"
        "vmadday.xyz  ACC, vf11, vf3y\n"
        "vmaddz.xyz   vf30, vf12, vf3z\n"
        "vmulax.xyz   ACC, vf28, vf5x\n"
        "vmadday.xyz  ACC, vf29, vf5y\n"
        "vmaddz.xyz   vf5, vf30, vf5z\n"
        "vmulax.xyz   ACC, vf28, vf6x\n"
        "vmadday.xyz  ACC, vf29, vf6y\n"
        "vmaddz.xyz   vf6, vf30, vf6z\n"
        "vmulax.xyz   ACC, vf28, vf7x\n"
        "vmadday.xyz  ACC, vf29, vf7y\n"
        "vmaddz.xyz   vf7, vf30, vf7z\n"
        "vmulax.xyz   ACC, vf28, vf8x\n"
        "vmadday.xyz  ACC, vf29, vf8y\n"
        "vmaddz.xyz   vf8, vf30, vf8z\n"
        "vadd.xyz     vf5, vf5, vf9\n"
        "vadd.xyz     vf6, vf6, vf9\n"
        "vadd.xyz     vf7, vf7, vf9\n"
        "vadd.xyz     vf8, vf8, vf9\n"
        "sqc2         vf5, 0x00(%1)\n"
        "sqc2         vf6, 0x10(%1)\n"
        "sqc2         vf7, 0x20(%1)\n"
        "sqc2         vf8, 0x30(%1)\n"
        : : "r"(pSpr), "r"(pVecs), "r"(pCamMat));
}

/*
================
VfxVu0DistortBill

The same for a sprite that distorts the picture behind it. distPos gets its size and its place on the screen, the place moved a little at random
================
*/
void VfxVu0DistortBill(sVfx_Distort *pDist, sVec4 *pVecs, sVec4 *pCamPos, sVec4 *distPos)
{
    __asm__ __volatile__(
        "lqc2         vf9, 0x00(%0)\n"
        "lqc2         vf10, 0x10(%2)\n"
        "lqc2         vf11, 0x20(%2)\n"
        "lqc2         vf12, 0x30(%2)\n"
        "lqc2         vf1, 0x50(%2)\n"
        "lqc2         vf2, 0x60(%2)\n"
        "lqc2         vf3, 0x70(%2)\n"
        "lqc2         vf4, 0x00(%2)\n"
        "vsub.xyz     vf4, vf9, vf4\n"
        "lqc2         vf14, 0x10(%0)\n"
        "vsub.xyz     vf5, vf5, vf5\n"
        "vsub.xyz     vf6, vf6, vf6\n"
        "vsub.xyz     vf7, vf7, vf7\n"
        "vsub.xyz     vf8, vf8, vf8\n"
        "vsubx.x      vf5, vf0, vf14x\n"
        "vaddx.x      vf6, vf0, vf14x\n"
        "vsubx.x      vf7, vf0, vf14x\n"
        "vaddx.x      vf8, vf0, vf14x\n"
        "vaddy.y      vf5, vf0, vf14y\n"
        "vaddy.y      vf6, vf0, vf14y\n"
        "vsuby.y      vf7, vf0, vf14y\n"
        "vsuby.y      vf8, vf0, vf14y\n"
        "vmulax.xyz   ACC, vf10, vf5x\n"
        "vmadday.xyz  ACC, vf11, vf5y\n"
        "vmaddz.xyz   vf5, vf12, vf5z\n"
        "vmulax.xyz   ACC, vf10, vf6x\n"
        "vmadday.xyz  ACC, vf11, vf6y\n"
        "vmaddz.xyz   vf6, vf12, vf6z\n"
        "vmulax.xyz   ACC, vf10, vf7x\n"
        "vmadday.xyz  ACC, vf11, vf7y\n"
        "vmaddz.xyz   vf7, vf12, vf7z\n"
        "vmulax.xyz   ACC, vf10, vf8x\n"
        "vmadday.xyz  ACC, vf11, vf8y\n"
        "vmaddz.xyz   vf8, vf12, vf8z\n"
        "vadd.xyz     vf5, vf5, vf9\n"
        "vadd.xyz     vf6, vf6, vf9\n"
        "vadd.xyz     vf7, vf7, vf9\n"
        "vadd.xyz     vf8, vf8, vf9\n"
        "vmulax.xyz   ACC, vf1, vf4x\n"
        "vmadday.xyz  ACC, vf2, vf4y\n"
        "vmaddz.xyz   vf4, vf3, vf4z\n"
        "sqc2         vf5, 0x00(%1)\n"
        "sqc2         vf6, 0x10(%1)\n"
        "sqc2         vf7, 0x20(%1)\n"
        "sqc2         vf8, 0x30(%1)\n"
        "vrnext.z     vf30, R\n"
        "vrnext.w     vf30, R\n"
        "vdiv         Q, vf0w, vf4z\n"
        "lqc2         vf10, 0xa0(%2)\n"
        "lqc2         vf11, 0x90(%2)\n"
        "vmul.xyz     vf1, vf14, vf10\n"
        "vwaitq\n"
        "vmulq.xy     vf1, vf1, Q\n"
        "vmul.xyz     vf2, vf4, vf10\n"
        "lqc2         vf29, 0xb0(%2)\n"
        "vmulq.xy     vf2, vf2, Q\n"
        "vmul.zw      vf30, vf30, vf29\n"
        "vsub.xy      vf2, vf2, vf1\n"
        "vmr32.xyzw   vf29, vf29\n"
        "vmr32.xyzw   vf2, vf2\n"
        "vmr32.xyzw   vf29, vf29\n"
        "vmr32.xyzw   vf2, vf2\n"
        "vsub.zw      vf30, vf30, vf29\n"
        "vadd.zw      vf1, vf0, vf2\n"
        "vadd.zw      vf1, vf1, vf10\n"
        "vmul.xyzw    vf1, vf1, vf11\n"
        "vadd.zw      vf1, vf1, vf30\n"
        "vsub.w       vf1, vf0, vf1\n"
        "sqc2         vf1, 0x00(%3)\n"
        : : "r"(pDist), "r"(pVecs), "r"(pCamPos), "r"(distPos));
}

/*
================
VfxVu0dist

The distance between two points
================
*/
float VfxVu0dist(sVec3 *dst, sVec3 *src)
{
    sVec3 vec;

    Vec3_Sub(&vec, dst, src);

    return Vec3_Len(&vec);
}

/*
================
VfxVu0Blur

Writes the four corners of a streak from the particle's position along its velocity, turned to the camera
================
*/
void VfxVu0Blur(sVfx_BlurParticle *pBlur, sVec4 *pVecs, sVec4 *pCamPos)
{
    __asm__ __volatile__(
        "lqc2         vf1, 0x00(%0)\n"
        "lqc2         vf2, 0x10(%0)\n"
        "lqc2         vf3, 0x20(%0)\n"
        "lqc2         vf4, 0x00(%2)\n"
        "vmr32.xyzw   vf30, vf2\n"
        "vaddz.x      vf31, vf0, vf2z\n"
        "vmula.x      ACC, vf2, vf2\n"
        "vmadday.x    ACC, vf30, vf2y\n"
        "vmaddz.x     vf31, vf31, vf2z\n"
        "vsqrt        Q, vf31x\n"
        "vwaitq\n"
        "vaddq.x      vf30, vf0, Q\n"
        "vdiv         Q, vf0w, vf30x\n"
        "vwaitq\n"
        "vmulq.xyz    vf2, vf2, Q\n"
        "vaddx.x      vf31, vf30, vf3x\n"
        "vmulx.xyz    vf2, vf2, vf31x\n"
        "vadd.xyz     vf2, vf2, vf1\n"
        "vsub.xyz     vf11, vf1, vf2\n"
        "vsub.xyz     vf12, vf4, vf2\n"
        "vopmula.xyz  ACC, vf11, vf12\n"
        "vopmsub.xyz  vf11, vf12, vf11\n"
        "vmr32.xyzw   vf30, vf11\n"
        "vaddz.x      vf31, vf0, vf11z\n"
        "vmula.x      ACC, vf11, vf11\n"
        "vmadday.x    ACC, vf30, vf11y\n"
        "vmaddz.x     vf31, vf31, vf11z\n"
        "vrsqrt       Q, vf0w, vf31x\n"
        "vwaitq\n"
        "vmulq.xyz    vf11, vf11, Q\n"
        "vmulx.xyz    vf12, vf11, vf3x\n"
        "vsub.xyz     vf22, vf2, vf12\n"
        "vadd.xyz     vf23, vf2, vf12\n"
        "vadd.xyz     vf21, vf1, vf12\n"
        "vsub.xyz     vf20, vf1, vf12\n"
        "sqc2         vf20, 0x00(%1)\n"
        "sqc2         vf21, 0x10(%1)\n"
        "sqc2         vf22, 0x20(%1)\n"
        "sqc2         vf23, 0x30(%1)\n"
        : : "r"(pBlur), "r"(pVecs), "r"(pCamPos));
}

/*
================
VfxStripBegin

Starts a strip at the beginning of the lists
================
*/
void VfxStripBegin(void)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;

    pG->pVertexList = pG->pSTARTVertexList;
    pG->pUVList = pG->pSTARTUVList;
    pG->pColourList = pG->pSTARTColourList;
    pG->pEdgeList = pG->pSTARTEdgeList;
}

/*
================
VfxStripNext

Goes on by n vertices
================
*/
void VfxStripNext(u32 n)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;

    pG->pVertexList += n * 4;
    pG->pColourList += n;
    pG->pUVList += n * 2;
    pG->pEdgeList += n;
}

/*
================
VfxStripEnd

Draws a strip. polys is the number of its vertices
================
*/
void VfxStripEnd(u32 polys)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;

    if (polys) {
        XVertexPointer(pG->pSTARTVertexList, sizeof(sVec4));
        XColorPointer((u8 *) pG->pSTARTColourList, sizeof(u32));
        XTexCoordPointer(0, pG->pSTARTUVList, sizeof(sVec2));
        XTexCoordPointer(1, NULL, 0);
        XTexCoordPointer(2, NULL, 0);
        XTexCoordPointer(3, NULL, 0);
        XEdgeFlagPointer((s8 *) pG->pSTARTEdgeList, sizeof(u8));
        XDrawArrays(X_TRIANGLE_STRIP, 0, polys);
    }
}

u32 poopoo1 = 0x00FFFFFF;

/*
================
DaveWeatherSetupCameraMatrix

Keeps the matrices, the position and the field of view of a camera
================
*/
void DaveWeatherSetupCameraMatrix(s32 cam)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;
    sXG4Camera *pCamera = &gXG4CameraVar.XG4Camera[cam];
    f32 fov;
    f32 width;
    f32 height;

    pG->vu0CameraInvMat.Xx = pCamera->mat.Xx;
    pG->vu0CameraInvMat.Xy = pCamera->mat.Yx;
    pG->vu0CameraInvMat.Xz = pCamera->mat.Zx;
    pG->vu0CameraInvMat.Xw = 0.0f;
    pG->vu0CameraInvMat.Yx = pCamera->mat.Xy;
    pG->vu0CameraInvMat.Yy = pCamera->mat.Yy;
    pG->vu0CameraInvMat.Yz = pCamera->mat.Zy;
    pG->vu0CameraInvMat.Yw = 0.0f;
    pG->vu0CameraInvMat.Zx = pCamera->mat.Xz;
    pG->vu0CameraInvMat.Zy = pCamera->mat.Yz;
    pG->vu0CameraInvMat.Zz = pCamera->mat.Zz;
    pG->vu0CameraInvMat.Zw = 0.0f;

    pG->vu0CameraMat.Xx = pCamera->mat.Xx;
    pG->vu0CameraMat.Xy = pCamera->mat.Xy;
    pG->vu0CameraMat.Xz = pCamera->mat.Xz;
    pG->vu0CameraMat.Xw = 0.0f;
    pG->vu0CameraMat.Yx = pCamera->mat.Yx;
    pG->vu0CameraMat.Yy = pCamera->mat.Yy;
    pG->vu0CameraMat.Yz = pCamera->mat.Yz;
    pG->vu0CameraMat.Yw = 0.0f;
    pG->vu0CameraMat.Zx = pCamera->mat.Zx;
    pG->vu0CameraMat.Zy = pCamera->mat.Zy;
    pG->vu0CameraMat.Zz = pCamera->mat.Zz;
    pG->vu0CameraMat.Zw = 0.0f;

    sceVu0InversMatrix((void *) &pG->vu0CameraMat, (void *) &pG->vu0CameraMat);

    pG->v3CameraInvMat = pCamera->mat;
    Mat33_CopyTransp(&pG->v3CameraMat, &pCamera->mat);

    pG->vu0CameraPos.x = pCamera->pos.x;
    pG->vu0CameraPos.y = pCamera->pos.y;
    pG->vu0CameraPos.z = pCamera->pos.z;
    pG->v3CameraPos = pCamera->pos;

    fov = XGetFloat(X_FLOAT_FOV);
    pG->currentFOV = fov;

    width = XGetInteger(X_INTEGER_WIDTH);
    pG->scrWidth = width;
    if (gMainVar.BasicTVMode == X_TV_MODE_PAL) {
        pG->scrHeight = height = 512.0f;
    } else {
        pG->scrHeight = height = 480.0f;
    }

    pG->vu0CameraDValX = width * 0.5f / tanf(fov * 0.5f * RADIANS_PER_DEGREE);
    pG->vu0CameraDValY = pG->vu0CameraDValX * (height / width * XGetFloat(X_FLOAT_ASPECT_RATIO));
}

/*
================
DaveWeatherSetRainLevel

Sets how strong the rain of a player is
================
*/
void DaveWeatherSetRainLevel(s32 playerNum, s32 level)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;

    pG->rain[playerNum].raining = level;
}

/*
================
ScriptFnSetRainLevel

Does nothing
================
*/
void ScriptFnSetRainLevel(sScriptParameters *pParams)
{
}

/*
================
ScriptFnSetRainToDefault

Does nothing
================
*/
void ScriptFnSetRainToDefault(sScriptParameters *pParams)
{
}

/*
================
DaveWeatherRainTerm

Stops the rain of all players
================
*/
void DaveWeatherRainTerm(void)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;
    s32 r;

    for (r = 3; r >= 0; r--) {
        pG->rain[r].raining = 0;
    }
}

/*
================
DaveWeatherRainInit

Sets up the table of sines, the rain and the snow
================
*/
void DaveWeatherRainInit(void)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;
    sVfx_Rain *pR;
    s32 i;
    s32 r;
    f32 f;

    // the lists are in the scratchpad, the fast memory of the processor
    pG->pSTARTVertexList = (f32 *) 0x70000100;
    pG->pSTARTUVList = (f32 *) 0x70002100;
    pG->pSTARTColourList = (u32 *) 0x70003100;
    pG->pSTARTEdgeList = (u8 *) 0x70003900;

    for (i = 0; i < 4096; i++) {
        f = i / 2048.0f;
        f = sinf(f * PI);
        pG->sineTable[i] = f;
    }

    for (r = 0; r < 4; r++) {
        pR = &pG->rain[r];
        for (i = 71; i >= 0; i--) {
            pR->rainPart[i].life = 0;
        }

        pR->raining = 200;
        pR->camVelocity = 0.0f;
        pR->params.zRand = 10.0f;
        pR->params.speedScaler = 2.0f;
        pR->params.mistCube = 18.0f;
        pR->params.mistCube2 = 9.0f;
        pR->params.zOffset = 4.0f;
        pR->params.rainSpeed = 0.2f;
        pR->params.rainLife = 7;
        pR->params.rainLength = 2;
        pR->params.rainAlpha = 80;
        pR->params.scale = 0.025f;
        pR->params.scaleOffset = 0.7f;

        pR->params.camBlobSize = 12.0f;
        pR->params.camBlobSizeRand = 20.0f;
        pR->params.camAlpha = 50.0f;
        pR->params.camAlphaRand = 50.0f;
        pR->params.camLife = 70.0f;
        pR->params.camLifeRand = 100.0f;
        pR->params.camShade = 70.0f;
        pR->params.camShadeRand = 65.0f;

        for (i = 0; i < 48; i++) {
            pR->mistPart[i].pos.x = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.mistCube - pR->params.mistCube2;
            pR->mistPart[i].pos.y = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.mistCube - pR->params.mistCube2;
            pR->mistPart[i].pos.z = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.mistCube - pR->params.mistCube2;
            pR->mistPart[i].angle = RandomGetND2() & 4095;
            pR->mistPart[i].turn = (RandomGetND2() & 127) - 64;
            pR->mistPart[i].scale = (RandomGetND2() & 0x7FFF) / 32768.0f * 1.5f + 1.5f;
        }
    }

    pG->vu0HalfScreenX = (XGetInteger(X_INTEGER_WIDTH) >> 1) + 1.0f;
    pG->vu0HalfScreenY = (XGetInteger(X_INTEGER_HEIGHT) >> 1) - 1.5f;

    pG->vu0DistortConstants.x = 1.0f / (XGetInteger(X_INTEGER_WIDTH) * 0.5f) * 0.625f;
    pG->vu0DistortConstants.y = -1.0f / (XGetInteger(X_INTEGER_HEIGHT) * 0.5f);
    pG->vu0DistortConstants.z = 1.0f / XGetInteger(X_INTEGER_WIDTH) * 0.625f;
    pG->vu0DistortConstants.w = 1.0f / XGetInteger(X_INTEGER_HEIGHT);

    pG->vu0RandOffsets.z = pG->vu0RandOffsets.w = 0.002f;
    pG->vu0RandOffsets.x = pG->vu0RandOffsets.y = 0.003f;

    VfxVu0_random_init(33164876.0f);

    DaveWeatherSnowInit();
}

f32 offX = 0.0f;
f32 gLevel12RainScaler = 400.0f;

/*
================
DaveWeatherRainRender

Moves and draws the rain of a player: the drops as streaks, and mist around the camera
================
*/
void DaveWeatherRainRender(sWeather *pWeather)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;
    s32 player = pWeather->screen;
    sVfx_Rain *pR = &pG->rain[player];
    s32 i;
    s32 n;
    s32 c;
    f32 f;
    sVec3 v;
    sVec3 v2;
    sVec3 v3;
    sVec3 v4;
    sVec4 distPos;    // unused in the original as well
    sVfx_BlurParticle *pBlur = (sVfx_BlurParticle *) 0x70000000;
    sVfx_CommonSprite *pSpr = (sVfx_CommonSprite *) 0x70000000;

    if (gGameVar.bRacePaused || gGameVar.bFreeze) {
        pR->active = 0;
    } else {
        pR->active = 1;
    }

    Vec3_Sub(&v3, &pG->v3CameraPos, &pR->oldCamPos[player]);
    v.x = v.y = v.z = 0.0f;
    pR->camVelocity = VfxVu0dist(&v3, &v);
    v4.x = v3.x * pR->params.speedScaler;
    v4.y = v3.y * pR->params.speedScaler;
    v4.z = v3.z * pR->params.speedScaler;

    if (pR->raining) {
        n = pR->raining >> 2;
        for (i = 0; i < 72; i++) {
            if (pR->rainPart[i].life == 0) {
                n--;
                if (n == 0) {
                    break;
                }

                pR->rainPart[i].shade = (RandomGetND2() & 63) + 40;

                v.z = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.zRand + pR->params.zOffset;
                v.x = (-320.0f + (RandomGetND2() & 0x7FFF) / 32768.0f * 640.0f) * v.z / pG->vu0CameraDValX;
                v.y = v.z * 200.0f / pG->vu0CameraDValY;
                f = v.y / pR->params.rainSpeed * 2.4f;
                pR->rainPart[i].life = f;
                pR->rainPart[i].scale = pR->params.scaleOffset * (pG->currentFOV / 80.0f);
                pR->rainPart[i].pos = v;
            }
        }

        XEnable(X_TEXTURE_PASS_0);
        XDisable(X_TEXTURE_PASS_1);
        XEnable(X_CLIPPING);
        XDepthMask(false);
        XEnable(X_BLEND);
        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XDisable(X_LIGHTING);

        if (pR->active) {
            pR->oldCamPos[player] = pG->v3CameraPos;
        }

        XSetTexture(0, pWeather->pTexture[1]);

        n = 0;
        VfxStripBegin();

        for (i = 0; i < 72; i++) {
            if (pR->rainPart[i].life) {
                if (pR->active) {
                    v2.x = (RandomGetND2() & 0x7FFF) / 32768.0f * -0.2f;
                    v2.y = -pR->params.rainSpeed;
                    v2.z = (RandomGetND2() & 0x7FFF) / 32768.0f * -0.2f;
                    pR->rainPart[i].life--;
                    pR->rainPart[i].pos.x += v2.x;
                    pR->rainPart[i].pos.y += v2.y;
                    pR->rainPart[i].pos.z += v2.z;
                } else {
                    v2.x = ((f32) (s32) pR->rainPart[i].pos.x - pR->rainPart[i].pos.x - 0.5f) * 0.2f;
                    v2.y = -pR->params.rainSpeed;
                    v2.z = ((f32) (s32) pR->rainPart[i].pos.z - pR->rainPart[i].pos.z - 0.5f) * 0.2f;
                }

                Vec3_MulMat(&v, &pR->rainPart[i].pos, &pG->v3CameraMat);
                Vec3_Add(&pBlur->pos, &v, (sVec3 *) &pG->vu0CameraPos);
                v.x = v4.x - v2.x * 8.0f;
                v.y = v4.y - v2.y * 8.0f;
                v.z = v4.z - v2.z * 8.0f;
                pBlur->vel = v;
                pBlur->scale = pR->rainPart[i].scale;
                VfxVu0Blur(pBlur, (sVec4 *) pG->pVertexList, &pG->vu0CameraPos);

                c = pR->rainPart[i].shade + (pR->rainPart[i].shade << 8) + (pR->rainPart[i].shade << 16) + 0xFF000000;

                pG->pColourList[0] = pG->pColourList[1] = pG->pColourList[2] = pG->pColourList[3] = c;
                pG->pUVList[0] = 0.0f; pG->pUVList[1] = 0.0f;
                pG->pUVList[2] = 1.0f; pG->pUVList[3] = 0.0f;
                pG->pUVList[4] = 0.0f; pG->pUVList[5] = 1.0f;
                pG->pUVList[6] = 1.0f; pG->pUVList[7] = 1.0f;

                *(u32 *) pG->pEdgeList = 1;

                pG->pVertexList += 16;
                pG->pColourList += 4;
                pG->pUVList += 8;
                pG->pEdgeList += 4;
                n += 4;
            }
        }
        VfxStripEnd(n);

        XSetTexture(0, pWeather->pTexture[0]);
        XBlendFunc(0, X_BLEND_ADDITIVE);

        v3.x *= 0.2f;
        v3.y *= 0.2f;
        v3.z *= 0.2f;

        n = 0;
        VfxStripBegin();

        for (i = 0; i < 48; i++) {
            if (pR->active) {
                pR->mistPart[i].pos.x += (RandomGetND2() & 0x7FFF) / 32768.0f * 0.3f - 0.15f;
                pR->mistPart[i].pos.y -= 0.3f;
                pR->mistPart[i].pos.z += (RandomGetND2() & 0x7FFF) / 32768.0f * 0.3f - 0.15f;
                pR->mistPart[i].angle = (pR->mistPart[i].angle + pR->mistPart[i].turn) & 4095;
                Vec3_Sub(&pR->mistPart[i].pos, &pR->mistPart[i].pos, &v3);
            }

            if (pR->mistPart[i].pos.x < -pR->params.mistCube2) { pR->mistPart[i].pos.x += pR->params.mistCube; }
            if (pR->mistPart[i].pos.x > pR->params.mistCube2) { pR->mistPart[i].pos.x -= pR->params.mistCube; }
            if (pR->mistPart[i].pos.y < -pR->params.mistCube2) { pR->mistPart[i].pos.y += pR->params.mistCube; }
            if (pR->mistPart[i].pos.y > pR->params.mistCube2) { pR->mistPart[i].pos.y -= pR->params.mistCube; }
            if (pR->mistPart[i].pos.z < -pR->params.mistCube2) { pR->mistPart[i].pos.z += pR->params.mistCube; }
            if (pR->mistPart[i].pos.z > pR->params.mistCube2) { pR->mistPart[i].pos.z -= pR->params.mistCube; }

            if (Vec3_Dot(&pR->mistPart[i].pos, (sVec3 *) &pG->vu0CameraMat.Zx) > 0.5f) {
                Vec3_Add(&pSpr->pos, &pR->mistPart[i].pos, &pG->v3CameraPos);
                pSpr->scaleX = pSpr->scaleY = pR->mistPart[i].scale;
                pSpr->sinAngle = DaveWeatherSin(pR->mistPart[i].angle);
                pSpr->cosAngle2 = pSpr->cosAngle = DaveWeatherCos(pR->mistPart[i].angle);
                pSpr->sinAngle2neg = -pSpr->sinAngle;
                VfxVu0RenderBill(pSpr, (sVec4 *) pG->pVertexList, &pG->vu0CameraMat);
                c = pR->raining >> 3;
                if (c > 26) { c = 26; }
                c = c + (c << 8) + (c << 16) + (c << 24);

                pG->pColourList[0] = pG->pColourList[1] = pG->pColourList[2] = pG->pColourList[3] = c;
                pG->pUVList[0] = 0.0f; pG->pUVList[1] = 0.0f;
                pG->pUVList[2] = 1.0f; pG->pUVList[3] = 0.0f;
                pG->pUVList[4] = 0.0f; pG->pUVList[5] = 1.0f;
                pG->pUVList[6] = 1.0f; pG->pUVList[7] = 1.0f;

                *(u32 *) pG->pEdgeList = 1;

                VfxStripNext(4);
                n += 4;
            }
        }

        VfxStripEnd(n);
    }
}

/*
================
DaveWeatherSnowInit

Sets up the snow
================
*/
void DaveWeatherSnowInit(void)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;
    sVfx_Snow *pR;
    s32 i;
    s32 r;

    for (r = 0; r < 4; r++) {
        pR = &pG->snow[r];
        for (i = 99; i >= 0; i--) {
            pR->snowPart[i].life = 0;
        }
        pR->oldCamPos[0] = pR->oldCamPos[1] = pG->v3CameraPos;

        pR->snowing = 56;
        pR->snowCount = 0;
        pR->camVelocity = 0.0f;
        pR->params.zRand = 10.0f;
        pR->params.speedScaler = 0.1f;
        pR->params.mistCube = 18.0f;
        pR->params.mistCube2 = 9.0f;
        pR->params.zOffset = 3.0f;
        pR->params.snowSpeed = 0.05f;
        pR->params.snowLife = 8;
        pR->params.snowAlpha = 120;
        pR->params.scaleOffset = 1.0f;
        pR->params.fid1 = 10.0f;
        pR->params.fid2 = 1.0f;
        pR->params.fid3 = pG->scrHeight + 64.0f;

        for (i = 0; i < 100; i++) {
            pR->mistPart[i].pos.x = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.mistCube - pR->params.mistCube2;
            pR->mistPart[i].pos.y = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.mistCube - pR->params.mistCube2;
            pR->mistPart[i].pos.z = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.mistCube - pR->params.mistCube2;
            pR->mistPart[i].angle = RandomGetND2() & 4095;
            pR->mistPart[i].turn = (RandomGetND2() & 63) - 32;
            pR->mistPart[i].scale = (RandomGetND2() & 0x7FFF) / 32768.0f + 0.7f;
        }
    }
}

/*
================
DaveWeatherSnowRender

Moves and draws the snow of a player. A flake that has left the picture comes back somewhere else
================
*/
void DaveWeatherSnowRender(sWeather *pWeather)
{
    sDaveWeatherClass *pG = &gDaveWeatherVar;
    s32 player = pWeather->screen;
    sVfx_Snow *pR = &pG->snow[player];
    s32 i;
    s32 n;
    s32 c;
    sVec3 v;
    sVec3 v2;
    sVec3 v3;
    sVfx_CommonSprite *pSpr = (sVfx_CommonSprite *) 0x70000000;

    Vec3_Sub(&v3, &pG->v3CameraPos, &pR->oldCamPos[player]);
    v.x = v.y = v.z = 0.0f;
    pR->camVelocity = VfxVu0dist(&v3, &v) * 0.01f;
    v3.x *= pR->params.speedScaler;
    v3.y *= pR->params.speedScaler;
    v3.z *= pR->params.speedScaler;

    if (pR->snowing >= 2) {
        XEnable(X_TEXTURE_PASS_0);
        XDisable(X_TEXTURE_PASS_1);
        XDisable(X_TEXTURE_PASS_2);
        XDisable(X_TEXTURE_PASS_3);
        XDisable(X_LIGHTING);
        XEnable(X_CLIPPING);
        XDepthMask(false);
        XEnable(X_DEPTH_TEST);
        XEnable(X_BLEND);
        XBlendFunc(0, X_BLEND_ADDITIVE);
        XSetTexture(0, pWeather->pTexture[0]);
        XDisable(X_CULL_FACE);
        XDisable(X_FOG);

        if (pR->snowing < 200) {
            pR->snowing++;
        }

        pR->snowCount += pR->snowing;
        if (pR->snowCount >= 64) {
            pR->snowCount = 0;
            n = 6;
        } else {
            n = 0;
        }

        if (!gGameVar.bRacePaused && !gGameVar.bFreeze) {
            for (i = 0; i < 100; i++) {
                if (pR->snowPart[i].pos.z < 1.0f || pR->snowPart[i].pos.z > 25.0f
                        || fabsf(pR->snowPart[i].pos.x * pG->vu0CameraDValX / pR->snowPart[i].pos.z) > pG->scrWidth * 0.5f
                        || fabsf(pR->snowPart[i].pos.y * pG->vu0CameraDValY / pR->snowPart[i].pos.z) > pG->scrHeight * 0.5f
                        || pR->snowPart[i].life == 0) {
                    if (n == 0) {
                        break;
                    }
                    n--;

                    pR->snowPart[i].shade = pR->params.snowAlpha;

                    v.z = (RandomGetND2() & 0x7FFF) / 32768.0f * pR->params.zRand + pR->params.zOffset;
                    v.x = (-(pG->scrWidth * 0.5f) + pG->scrWidth * ((RandomGetND2() & 0x7FFF) / 32768.0f)) * v.z / pG->vu0CameraDValX;
                    v.y = (-(pG->scrHeight * 0.5f) + pG->scrHeight * ((RandomGetND2() & 0x7FFF) / 32768.0f)) * v.z / pG->vu0CameraDValY;

                    if (gXG4CameraVar.numActive >= 3) {
                        v.z += pR->camVelocity * pR->params.fid1 * 0.5f;
                    } else {
                        v.z += pR->camVelocity * pR->params.fid1;
                    }

                    pR->snowPart[i].speed.x = (RandomGetND2() & 0x7FFF) / 32768.0f * 0.08f - 0.04f;
                    pR->snowPart[i].speed.y = -((RandomGetND2() & 0x7FFF) / 32768.0f * 0.03f + pR->params.snowSpeed);
                    pR->snowPart[i].speed.z = (RandomGetND2() & 0x7FFF) / 32768.0f * 0.08f - 0.04f;

                    pR->snowPart[i].life = 6;
                    pR->snowPart[i].scale = pR->params.scaleOffset;
                    pR->snowPart[i].angle = RandomGetND2() & 4095;
                    pR->snowPart[i].turn = (RandomGetND2() & 16) - 8;

                    pR->snowPart[i].pos = v;
                }
            }
        }

        pR->oldCamPos[player] = pG->v3CameraPos;

        VfxStripBegin();
        n = 0;
        for (i = 0; i < 100; i++) {
            if (pR->snowPart[i].life) {
                v2.x = pR->snowPart[i].speed.x + (RandomGetND2() & 0x7FFF) / 32768.0f * 0.04f - 0.02f;
                v2.y = pR->snowPart[i].speed.y + (RandomGetND2() & 0x7FFF) / 32768.0f * 0.04f - 0.02f;
                v2.z = pR->snowPart[i].speed.z + (RandomGetND2() & 0x7FFF) / 32768.0f * 0.04f - 0.02f;
                Vec3_Sub(&v2, &v2, &v3);
                Vec3_MulMat(&v2, &v2, &pG->v3CameraInvMat);

                if (!gGameVar.bRacePaused && !gGameVar.bFreeze) {
                    pR->snowPart[i].life--;
                    Vec3_Add(&pR->snowPart[i].pos, &pR->snowPart[i].pos, &v2);
                    pR->snowPart[i].angle = ((s32) (pR->camVelocity * (pR->snowPart[i].turn <= 0 ? -120.0f : 120.0f))
                            + (pR->snowPart[i].angle + pR->snowPart[i].turn)) & 4095;
                }

                Vec3_MulMat(&v, &pR->snowPart[i].pos, &pG->v3CameraMat);
                Vec3_Add(&pSpr->pos, &v, &pG->v3CameraPos);
                pSpr->scaleX = pSpr->scaleY = pR->snowPart[i].scale;
                pSpr->r = pSpr->g = pSpr->b = pR->snowPart[i].shade;
                pSpr->a = 0;
                pSpr->sinAngle = DaveWeatherSin(pR->snowPart[i].angle);
                pSpr->cosAngle2 = pSpr->cosAngle = DaveWeatherCos(pR->snowPart[i].angle);
                pSpr->sinAngle2neg = -pSpr->sinAngle;

                VfxVu0RenderBill(pSpr, (sVec4 *) pG->pVertexList, &pG->vu0CameraMat);
                c = pR->snowPart[i].shade;
                c = c + (c << 8) + (c << 16);

                pG->pColourList[0] = pG->pColourList[1] = pG->pColourList[2] = pG->pColourList[3] = c | 0xFF000000;
                pG->pUVList[0] = 0.0f; pG->pUVList[1] = 0.0f;
                pG->pUVList[2] = 1.0f; pG->pUVList[3] = 0.0f;
                pG->pUVList[4] = 0.0f; pG->pUVList[5] = 1.0f;
                pG->pUVList[6] = 1.0f; pG->pUVList[7] = 1.0f;

                *(u32 *) pG->pEdgeList = 1;

                VfxStripNext(4);
                n += 4;
            }
        }

        VfxStripEnd(n);
    }

    if (pR->snowing == 1) {
        pR->snowing = 0;
        for (i = 99; i >= 0; i--) {
            pR->snowPart[i].life = 0;
        }
    }
}
