// XG4Camera.c -- the race's camera modes, and the free camera

#include "common.h"
#include "XG4Camera.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "cycle.h"
#include "maths/inc/mathtrig.h"
#include "maths/inc/qtn.h"
#include "input/inc/input.h"
#include "utility.h"
#include "maths/inc/plane.h"
#include "xai.h"

s32 gSkipParse = 0;
f32 grotX = 0.0f;
f32 grotY = 0.0f;
f32 grotZ = 0.0f;
f32 grotXfade = 0.0f;
f32 offsetScale = 6000.0f;
f32 gRaiseLen = 0.8f;
f32 gRaiseReverse = 1.0f;
f32 gRaiseSmooth = 1.0f;
f32 gRaiseSmoothRate = 0.8f;
f32 gRaiseSmoothRate2 = 10.0f;
f32 gRaiseSmoothRateReturn = 0.95f;
f32 grotXTarget = 0.0f;
f32 gRaiseSmoothDirection = 0.0f;
f32 gLagScale = 3.0f;
f32 gRateOut = 10.0f;
f32 gMaxAngle = 8000.0f;
f32 gLagY = 0.1f;
sVec3 gREPOff = { 1.0f, 0.0f, -6.0f };
sVec3 gREPDir = { 2000.0f, -2000.0f, 0.0f };
f32 gLRModifier = 2400.0f;
sVec3 gLookPos = { 0.0f };
sXG4CameraClass gXG4CameraVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
XG4CameraInitCamera

Sets a camera to its defaults, in this mode
================
*/
void XG4CameraInitCamera(s32 camera, s32 mode)
{
    sXG4Camera *pXG4Camera;
    sXG4CameraClass *pXG4CameraVars;

    pXG4CameraVars = &gXG4CameraVar;
    pXG4Camera = &pXG4CameraVars->XG4Camera[camera];

    memset(pXG4Camera, 0, sizeof(*pXG4Camera));

    pXG4Camera->fov = pXG4CameraVars->fovDefault;
    pXG4Camera->aspectRatio = (float) XGetInteger(X_INTEGER_WIDTH) / XGetInteger(X_INTEGER_HEIGHT);

    Mat33_SetIdentity(&pXG4Camera->mat);

    XG4CameraSetMode(camera, mode, 0, NULL, NULL);

    // the modes on the bike have their own place and direction
    if (mode < XG4CAMERA_MODE_INTRO) {
        if (pXG4CameraVars->numActive == 2) {
            pXG4Camera->bikeCamOffset.x = pXG4CameraVars->offsets2Player[mode * 2].x;
            pXG4Camera->bikeCamOffset.y = pXG4CameraVars->offsets2Player[mode * 2].y;
            pXG4Camera->bikeCamOffset.z = pXG4CameraVars->offsets2Player[mode * 2].z;
            pXG4Camera->bikeCamDir.x = pXG4CameraVars->offsets2Player[mode * 2 + 1].x;
            pXG4Camera->bikeCamDir.y = pXG4CameraVars->offsets2Player[mode * 2 + 1].y;
            pXG4Camera->bikeCamDir.z = pXG4CameraVars->offsets2Player[mode * 2 + 1].z;
        } else {
            pXG4Camera->bikeCamOffset.x = pXG4CameraVars->offsets[mode * 2].x;
            pXG4Camera->bikeCamOffset.y = pXG4CameraVars->offsets[mode * 2].y;
            pXG4Camera->bikeCamOffset.z = pXG4CameraVars->offsets[mode * 2].z;
            pXG4Camera->bikeCamDir.x = pXG4CameraVars->offsets[mode * 2 + 1].x;
            pXG4Camera->bikeCamDir.y = pXG4CameraVars->offsets[mode * 2 + 1].y;
            pXG4Camera->bikeCamDir.z = pXG4CameraVars->offsets[mode * 2 + 1].z;
        }
    }

    pXG4Camera->bikeCamDistance = 5.0f;

    pXG4Camera->bikeLagCamScaleX = 0.02f;
    pXG4Camera->bikeLagCamScaleY = 0.1f;
    pXG4Camera->magnification = 1.0f;

    Mat33_SetIdentity(&pXG4Camera->oldCycleMat);
    pXG4Camera->matrixSlerpRate = 0.08f;
    pXG4Camera->matrixSlerpCurr = 0.0f;
    pXG4Camera->matrixSlerpLimit = 0.6f;
    pXG4Camera->useRenderMat = 0;

    XG4CameraShakeSet(&pXG4Camera->shake, 0, 0, 0, 0, 0, 0, 0);

    pXG4Camera->subTarget = XG4CAMERA_TARGET_NONE;
    pXG4Camera->subMode = XG4CAMERA_SUBMODE_NONE;
    pXG4Camera->pTarget = NULL;

    pXG4Camera->matrixRotX = 0.0f;
    pXG4Camera->matrixRotXTarget = 0.0f;
    pXG4Camera->matrixRotXRateOut = 0.0f;
    pXG4Camera->matrixRotXRateRet = 0.0f;
    pXG4Camera->matrixRotXDirection = 0;
    pXG4Camera->matrixBikeLagY = pXG4Camera->bikeLagCamScaleY;
    pXG4Camera->matrixBikeLagYStep = 0.0f;
    pXG4Camera->matrixInAir = 0;
    pXG4Camera->replayLagInit = 0;
    pXG4Camera->zoomCur = 1.0f;
}

/*
================
XG4CameraSetDefaults

Where the camera is in the three modes on the bike, and which way it looks: for one player, and for two
================
*/
void XG4CameraSetDefaults(void)
{
    gXG4CameraVar.offsets[0].x = 0.0f;
    gXG4CameraVar.offsets[0].y = 0.84f;
    gXG4CameraVar.offsets[0].z = -6.05f;

    gXG4CameraVar.offsets[1].x = 0.0f;
    gXG4CameraVar.offsets[1].y = 0.04f;
    gXG4CameraVar.offsets[1].z = 1.0f;

    gXG4CameraVar.offsets[2].x = 0.0f;
    gXG4CameraVar.offsets[2].y = 1.24f;
    gXG4CameraVar.offsets[2].z = -4.8f;

    gXG4CameraVar.offsets[3].x = -1000.0f;
    gXG4CameraVar.offsets[3].y = -0.08f;
    gXG4CameraVar.offsets[3].z = 1.0f;

    gXG4CameraVar.offsets[4].x = 0.0f;
    gXG4CameraVar.offsets[4].y = 0.2f;
    gXG4CameraVar.offsets[4].z = 0.5f;

    gXG4CameraVar.offsets[5].x = 0.0f;
    gXG4CameraVar.offsets[5].y = 0.0f;
    gXG4CameraVar.offsets[5].z = 1.0f;

    LOST_MACRO();    // two macros that do nothing in the release
    LOST_MACRO();

    gXG4CameraVar.offsets2Player[0].x = 0.0f;
    gXG4CameraVar.offsets2Player[0].y = 0.84f;
    gXG4CameraVar.offsets2Player[0].z = -10.5f;

    gXG4CameraVar.offsets2Player[1].x = 0.0f;
    gXG4CameraVar.offsets2Player[1].y = 0.04f;
    gXG4CameraVar.offsets2Player[1].z = 1.0f;

    gXG4CameraVar.offsets2Player[2].x = 0.0f;
    gXG4CameraVar.offsets2Player[2].y = 0.8f;
    gXG4CameraVar.offsets2Player[2].z = -5.8f;

    gXG4CameraVar.offsets2Player[3].x = 0.0f;
    gXG4CameraVar.offsets2Player[3].y = -0.08f;
    gXG4CameraVar.offsets2Player[3].z = 1.0f;

    gXG4CameraVar.offsets2Player[4].x = 0.0f;
    gXG4CameraVar.offsets2Player[4].y = 0.2f;
    gXG4CameraVar.offsets2Player[4].z = 0.5f;

    gXG4CameraVar.offsets2Player[5].x = 0.0f;
    gXG4CameraVar.offsets2Player[5].y = 0.0f;
    gXG4CameraVar.offsets2Player[5].z = 1.0f;

    LOST_MACRO();
    LOST_MACRO();
}

/*
================
XG4CameraInit

Sets up the cameras, the first one as a free camera
================
*/
void XG4CameraInit(void)
{
    int i;

    gXG4CameraVar.fovDefault = 55.0f;

    XG4CameraSetDefaults();

    for (i = 0; i < 2; i++) {
        XG4CameraInitCamera(i, XG4CAMERA_MODE_FOLLOW_BIKE);
        gXG4CameraVar.defaultMode[i] = XG4CAMERA_MODE_FOLLOW_BIKE;
    }
    gXG4CameraVar.defaultMode[2] = XG4CAMERA_MODE_FOLLOW_BIKE;

    gXG4CameraVar.numActive = 2;

    gXG4CameraVar.pSelectionSetHeader = NULL;

    XG4CameraSetFreecamScale(XG4CAMERA_FREECAM_SCALE_NORMAL);

    XG4CameraSetMode(0, XG4CAMERA_MODE_FREECAM, 1, NULL, NULL);

    Vec3_Set(&gXG4CameraVar.XG4Camera[0].pos, -2.0f, 161.0f, 736.0f);
    Mat33_Set(&gXG4CameraVar.XG4Camera[0].mat, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f);
}

/*
================
XG4CameraPlayersInit

Divides the screen among the players
================
*/
void XG4CameraPlayersInit(s32 numPlayers, enum eXG4CameraMode mode)
{
    sXG4CameraRect Rect;
    s32 ScreenWidth;
    s32 ScreenHeight;

    ScreenWidth = XGetInteger(X_INTEGER_WIDTH);
    ScreenHeight = XGetInteger(X_INTEGER_HEIGHT);

    // BUG: there are only two cameras. The flags of the third and fourth are bits of offsets2Player and of the variable behind gXG4CameraVar
    XG4CameraSetActive(0, false);
    XG4CameraSetActive(1, false);
    XG4CameraSetActive(2, false);
    XG4CameraSetActive(3, false);

    switch (numPlayers) {
    case 0:
        Rect.width = ScreenWidth;
        Rect.height = ScreenHeight;
        Rect.x = 0;
        Rect.y = 0;
        XG4CameraSetNum(1);

        XG4CameraInitCamera(0, XG4CAMERA_MODE_FOLLOW_BIKE);
        XG4CameraSetActive(0, true);
        XG4CameraSetDrawOffset(0, 0, 0);
        XG4CameraSetRect(0, &Rect);
        XG4CameraSetMode(0, gXG4CameraVar.defaultMode[0], 0, NULL, NULL);
        XG4CameraSetAspectRatio(0, 4.0f / 3.0f);
        XG4CameraSetFOV(0, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(0, 2);
        XG4CameraParticleClip(0, 1);
        XG4CameraSetReplayCurr(0, NULL);
        break;
    case 1:
        Rect.width = ScreenWidth;
        Rect.height = ScreenHeight;
        Rect.x = 0;
        Rect.y = 0;
        XG4CameraSetNum(1);

        if (mode == XG4CAMERA_MODE_INTRO) {
            XG4CameraInitCamera(0, XG4CAMERA_MODE_INTRO);
            XG4CameraSetActive(0, true);
            XG4CameraSetDrawOffset(0, 0, 0);
            XG4CameraSetRect(0, &Rect);
            XG4CameraSetMode(0, XG4CAMERA_MODE_INTRO, 0, NULL, NULL);
        } else {
            XG4CameraInitCamera(0, gXG4CameraVar.defaultMode[0]);
            XG4CameraSetActive(0, true);
            XG4CameraSetDrawOffset(0, 0, 0);
            XG4CameraSetRect(0, &Rect);
            XG4CameraSetMode(0, gXG4CameraVar.defaultMode[0], 0, NULL, NULL);
        }
        XG4CameraSetAspectRatio(0, 4.0f / 3.0f);
        XG4CameraSetFOV(0, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(0, 2);
        XG4CameraParticleClip(0, 1);
        XG4CameraSetReplayCurr(0, NULL);
        break;
    case 2:
        Rect.width = ScreenWidth;
        Rect.height = ScreenHeight / 2;
        Rect.x = 0;
        Rect.y = 0;
        XG4CameraSetNum(2);

        XG4CameraInitCamera(0, gXG4CameraVar.defaultMode[2]);
        XG4CameraSetActive(0, true);
        XG4CameraSetDrawOffset(0, 0, ScreenHeight / 8);
        XG4CameraSetRect(0, &Rect);
        XG4CameraSetMode(0, gXG4CameraVar.defaultMode[2], 0, NULL, NULL);
        XG4CameraSetAspectRatio(0, 4.0f / 3.0f);
        XG4CameraSetFOV(0, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(0, 2);
        XG4CameraParticleClip(0, 2);
        XG4CameraSetReplayCurr(0, NULL);

        Rect.width = ScreenWidth;
        Rect.height = ScreenHeight / 2;
        Rect.x = 0;
        Rect.y = ScreenHeight / 2;
        XG4CameraInitCamera(1, gXG4CameraVar.defaultMode[1]);
        XG4CameraSetActive(1, true);
        XG4CameraSetDrawOffset(1, 0, -(ScreenHeight / 8));
        XG4CameraSetRect(1, &Rect);
        XG4CameraSetMode(1, gXG4CameraVar.defaultMode[1], 1, NULL, NULL);
        XG4CameraSetAspectRatio(1, 4.0f / 3.0f);
        XG4CameraSetFOV(1, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(1, 2);
        XG4CameraParticleClip(1, 2);
        XG4CameraSetReplayCurr(1, NULL);
        break;
    case 3:
        Rect.width = ScreenWidth / 2;
        Rect.height = ScreenHeight / 2;
        Rect.x = 0;
        Rect.y = 0;
        XG4CameraSetNum(3);

        XG4CameraInitCamera(0, gXG4CameraVar.defaultMode[2]);
        XG4CameraSetActive(0, true);
        XG4CameraSetDrawOffset(0, -ScreenWidth / 4, -ScreenHeight / 4);
        XG4CameraSetRect(0, &Rect);
        XG4CameraSetMode(0, gXG4CameraVar.defaultMode[2], 0, NULL, NULL);
        XG4CameraSetAspectRatio(0, 4.0f / 3.0f);
        XG4CameraSetFOV(0, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(0, 2);
        XG4CameraParticleClip(0, 3);
        XG4CameraSetReplayCurr(0, NULL);

        Rect.width = ScreenWidth / 2;
        Rect.height = ScreenHeight / 2;
        Rect.x = ScreenWidth / 2;
        Rect.y = 0;
        XG4CameraInitCamera(1, gXG4CameraVar.defaultMode[1]);
        XG4CameraSetActive(1, true);
        XG4CameraSetDrawOffset(1, ScreenWidth / 4, -ScreenHeight / 4);
        XG4CameraSetRect(1, &Rect);
        XG4CameraSetMode(1, gXG4CameraVar.defaultMode[1], 1, NULL, NULL);
        XG4CameraSetAspectRatio(1, 4.0f / 3.0f);
        XG4CameraSetFOV(1, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(1, 2);
        XG4CameraParticleClip(1, 3);
        XG4CameraSetReplayCurr(1, NULL);

        Rect.width = ScreenWidth / 2;
        Rect.height = ScreenHeight / 2;
        Rect.x = 0;
        Rect.y = ScreenHeight / 2;
        XG4CameraInitCamera(2, gXG4CameraVar.defaultMode[2]);
        XG4CameraSetActive(2, true);
        XG4CameraSetDrawOffset(2, -ScreenWidth / 4, ScreenHeight / 4);
        XG4CameraSetRect(2, &Rect);
        XG4CameraSetMode(2, gXG4CameraVar.defaultMode[2], 2, NULL, NULL);
        XG4CameraSetAspectRatio(2, 4.0f / 3.0f);
        XG4CameraSetFOV(2, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(2, 2);
        XG4CameraParticleClip(2, 3);
        XG4CameraSetReplayCurr(2, NULL);
        break;
    case 4:
        Rect.width = ScreenWidth / 2;
        Rect.height = ScreenHeight / 2;
        Rect.x = 0;
        Rect.y = 0;
        XG4CameraSetNum(4);

        XG4CameraInitCamera(0, gXG4CameraVar.defaultMode[2]);
        XG4CameraSetActive(0, true);
        XG4CameraSetDrawOffset(0, -ScreenWidth / 4, -ScreenHeight / 4);
        XG4CameraSetRect(0, &Rect);
        XG4CameraSetMode(0, gXG4CameraVar.defaultMode[2], 0, NULL, NULL);
        XG4CameraSetAspectRatio(0, 4.0f / 3.0f);
        XG4CameraSetFOV(0, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(0, 2);
        XG4CameraParticleClip(0, 4);
        XG4CameraSetReplayCurr(0, NULL);

        Rect.width = ScreenWidth / 2;
        Rect.height = ScreenHeight / 2;
        Rect.x = ScreenWidth / 2;
        Rect.y = 0;
        XG4CameraInitCamera(1, gXG4CameraVar.defaultMode[1]);
        XG4CameraSetActive(1, true);
        XG4CameraSetDrawOffset(1, ScreenWidth / 4, -ScreenHeight / 4);
        XG4CameraSetRect(1, &Rect);
        XG4CameraSetMode(1, gXG4CameraVar.defaultMode[1], 1, NULL, NULL);
        XG4CameraSetAspectRatio(1, 4.0f / 3.0f);
        XG4CameraSetFOV(1, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(1, 2);
        XG4CameraParticleClip(1, 4);
        XG4CameraSetReplayCurr(1, NULL);

        Rect.width = ScreenWidth / 2;
        Rect.height = ScreenHeight / 2;
        Rect.x = 0;
        Rect.y = ScreenHeight / 2;
        XG4CameraInitCamera(2, gXG4CameraVar.defaultMode[2]);
        XG4CameraSetActive(2, true);
        XG4CameraSetDrawOffset(2, -ScreenWidth / 4, ScreenHeight / 4);
        XG4CameraSetRect(2, &Rect);
        XG4CameraSetMode(2, gXG4CameraVar.defaultMode[2], 2, NULL, NULL);
        XG4CameraSetAspectRatio(2, 4.0f / 3.0f);
        XG4CameraSetFOV(2, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(2, 2);
        XG4CameraParticleClip(2, 4);
        XG4CameraSetReplayCurr(2, NULL);

        Rect.width = ScreenWidth / 2;
        Rect.height = ScreenHeight / 2;
        Rect.x = ScreenWidth / 2;
        Rect.y = ScreenHeight / 2;
        // BUG: defaultMode has three entries
        XG4CameraInitCamera(3, gXG4CameraVar.defaultMode[3]);
        XG4CameraSetActive(3, true);
        XG4CameraSetDrawOffset(3, ScreenWidth / 4, ScreenHeight / 4);
        XG4CameraSetRect(3, &Rect);
        XG4CameraSetMode(3, gXG4CameraVar.defaultMode[3], 3, NULL, NULL);
        XG4CameraSetAspectRatio(3, 4.0f / 3.0f);
        XG4CameraSetFOV(3, gXG4CameraVar.fovDefault);
        XG4CameraSetSelSet(3, 2);
        XG4CameraParticleClip(3, 4);
        XG4CameraSetReplayCurr(3, NULL);
        break;
    }

    VeffectAdditiveInit();
}

/*
================
XG4CameraParticleClip

Tells the particles and the weather how much a camera sees
================
*/
void XG4CameraParticleClip(u32 cameraNum, u32 numPlayers)
{
    sVec3 particleClipMin;
    sVec3 particleClipMax;

    // about the tangent of half the field of view, and three quarters of that. BUG: nothing sets x and y for three or four players
    switch (numPlayers) {
    case 0:
        particleClipMin.x = -gXG4CameraVar.XG4Camera[cameraNum].fov * 0.011111111f;
        particleClipMax.x = gXG4CameraVar.XG4Camera[cameraNum].fov * 0.011111111f;

        particleClipMin.y = -gXG4CameraVar.XG4Camera[cameraNum].fov * 0.008333333f;
        particleClipMax.y = gXG4CameraVar.XG4Camera[cameraNum].fov * 0.008333333f;
        break;
    case 1:
        particleClipMin.x = -gXG4CameraVar.XG4Camera[cameraNum].fov * 0.011111111f;
        particleClipMax.x = gXG4CameraVar.XG4Camera[cameraNum].fov * 0.011111111f;

        particleClipMin.y = -gXG4CameraVar.XG4Camera[cameraNum].fov * 0.008333333f;
        particleClipMax.y = gXG4CameraVar.XG4Camera[cameraNum].fov * 0.008333333f;
        break;
    case 2:
        particleClipMin.x = -gXG4CameraVar.XG4Camera[cameraNum].fov * 0.011111111f;
        particleClipMax.x = gXG4CameraVar.XG4Camera[cameraNum].fov * 0.011111111f;

        particleClipMin.y = -gXG4CameraVar.XG4Camera[cameraNum].fov * 0.008333333f;
        particleClipMax.y = gXG4CameraVar.XG4Camera[cameraNum].fov * 0.008333333f;
        break;
    }

    particleClipMin.z = 0.0f;
    particleClipMax.z = 1500.0f;
    ParticleSystemInitClip(cameraNum, numPlayers, &particleClipMin, &particleClipMax);

    WeatherInitClip(cameraNum, numPlayers, &particleClipMin, &particleClipMax);
}

/*
================
XG4CameraSetNum

Sets how many cameras are in use
================
*/
void XG4CameraSetNum(s32 num)
{
    gXG4CameraVar.numActive = num;
}

/*
================
XG4CameraFollowBikePredict

Casts rays in front of the bike, and returns how steeply the track goes up or down there
================
*/
s16 XG4CameraFollowBikePredict(sCycle *pCycle, sXG4Camera *pCamera)
{
    sVec3 horizRayEnd = { 0.0f, 0.0f, 0.0f };
    sVec3 vertRayNearStart = { 0.0f, 0.0f, 0.0f };
    sVec3 vertRayNearEnd = { 0.0f, -20.0f, 0.0f };
    sVec3 vertRayFarStart = { 0.0f, 0.0f, 0.0f };
    sVec3 vertRayFarEnd = { 0.0f, -20.0f, 0.0f };
    sVec3 cyclePos = { 0.0f, 1.0f, 0.0f };
    sVec3 colPoi;
    sVec3 colPoiNear;
    sVec3 colPoiFar;
    sVec3 colNorm;
    int colMtl;
    u32 col1;
    u32 col2;
    f32 angleAhead = 0.0f;

    pCamera->predictDist = 20.0f;

    horizRayEnd.z = pCamera->predictDist;
    vertRayNearStart.z = pCamera->predictDist * 0.5f;
    vertRayFarStart.z = pCamera->predictDist;
    vertRayNearEnd.z = pCamera->predictDist * 0.5f;
    vertRayFarEnd.z = pCamera->predictDist;

    Vec3_MulMat(&cyclePos, &cyclePos, &pCycle->physics.baseMat);
    Vec3_Add(&cyclePos, &cyclePos, &pCycle->pos);

    Vec3_MulMat(&horizRayEnd, &horizRayEnd, &pCycle->physics.baseMat);
    Vec3_Add(&horizRayEnd, &cyclePos, &horizRayEnd);

    XG4ColRayCast(&cyclePos, &horizRayEnd, &colPoi, &colNorm, &colMtl);    // the result isn't used

    Vec3_MulMat(&vertRayNearStart, &vertRayNearStart, &pCycle->physics.baseMat);
    Vec3_Add(&vertRayNearStart, &cyclePos, &vertRayNearStart);
    Vec3_MulMat(&vertRayNearEnd, &vertRayNearEnd, &pCycle->physics.baseMat);
    Vec3_Add(&vertRayNearEnd, &cyclePos, &vertRayNearEnd);

    col1 = XG4ColRayCast(&vertRayNearStart, &vertRayNearEnd, &colPoiNear, &colNorm, &colMtl);

    Vec3_MulMat(&vertRayFarStart, &vertRayFarStart, &pCycle->physics.baseMat);
    Vec3_Add(&vertRayFarStart, &cyclePos, &vertRayFarStart);
    Vec3_MulMat(&vertRayFarEnd, &vertRayFarEnd, &pCycle->physics.baseMat);
    Vec3_Add(&vertRayFarEnd, &cyclePos, &vertRayFarEnd);

    col2 = XG4ColRayCast(&vertRayFarStart, &vertRayFarEnd, &colPoiFar, &colNorm, &colMtl);

    if (!col1 && !col2) {
        if (!pCycle->physics.bRearWheelContact && !pCycle->physics.bFrontWheelContact) {
            angleAhead = pCamera->predictOldAngle;
        } else {
            printf("in air\n");
        }
    } else if (col1 && !col2) {
        printf("downward steep\n");
        angleAhead = -offsetScale;
    } else if (!col1 && col2) {
        printf("upward steep\n");
        angleAhead = offsetScale;
    } else {
        sVec3 delta;
        f32 nearDist;
        f32 farDist;

        Vec3_Sub(&delta, &colPoiNear, &vertRayNearStart);
        nearDist = Vec3_Len(&delta);
        Vec3_Sub(&delta, &colPoiFar, &vertRayFarStart);
        farDist = Vec3_Len(&delta);

        angleAhead = (nearDist - farDist) / (pCamera->predictDist * 0.5f);
        printf("angle ahead %.4f\n", angleAhead);

        angleAhead *= offsetScale;
        if (angleAhead > offsetScale) {
            angleAhead = offsetScale;
        }
        if (angleAhead < -offsetScale) {
            angleAhead = -offsetScale;
        }
    }

    pCamera->predictOldAngle = angleAhead;
    return -angleAhead;
}

/*
================
XG4CameraFollowBike

Follows a bike with a lag. The camera leans over a hill or a wall that it would go into
================
*/
void XG4CameraFollowBike(int cameraNo)
{
    sCycle *pCycle;
    sXG4Camera *pCamera;
    sVec3 relCamOffset;
    sVec3 currCamOffset;
    sVec3 delta;
    u32 cycleNo;
    sVec3 *pCyclePos;
    sMat33 *pCycleMat;
    sVec3 newPos;
    sQtn qtnOld;
    sQtn qtnNew;
    u32 updateCurr = FALSE;
    sVec3 rayEnd;
    sVec3 colPoi;
    sVec3 colNorm;
    int colMtl;
    u32 col;
    sVec3 camDown = { 0.0f, -5.0f, 0.0f };
    sVec3 camOffset;
    u32 colLeft;
    sVec3 camLeft = { -2.0f, 0.0f, 0.0f };
    sVec3 camLeftOffset;
    sVec3 colPoiLeft;
    u32 colRight;
    sVec3 camRight = { 2.0f, 0.0f, 0.0f };
    sVec3 camRightOffset;
    sVec3 colPoiRight;
    sMat33 hillMatrix;
    sMat33 targetMat;
    sMat33 bikeCamDirMat;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNo];
    cycleNo = pCamera->cycleNo;
    pCycle = CycleGetCycle(cycleNo);

    if (pCycle) {
        pCyclePos = &pCycle->pos;

        if (pCamera->useRenderMat) {
            pCycleMat = &pCycle->physics.renderMat;
        } else {
            pCycleMat = &pCycle->physics.baseMat;
        }

        Vec3_Copy(&pCamera->lastPos, &pCamera->pos);

        // no lag in the first frame
        if (gGameVar.gameTimeUS <= FRAME_TIME_US) {
            Mat33_Copy(&pCamera->currCycleMat, pCycleMat);
            Mat33_Copy(&pCamera->oldCycleMat, pCycleMat);
            pCamera->bikeLagCamScaleY = 1.0f;
            pCamera->matrixBikeLagY = 1.0f;
        } else {
            pCamera->bikeLagCamScaleY = gLagY;
        }

        if (gGameVar.bIsReplay && pCamera->replayLagInit) {
            pCamera->bikeLagCamScaleX = 1.0f;
            pCamera->bikeLagCamScaleY = 1.0f;

            if (--pCamera->replayLagInit == 0) {
                pCamera->bikeLagCamScaleX = 0.02f;
                pCamera->bikeLagCamScaleY = gLagY;
            }
        }

        // what is below the camera, on its left and on its right
        Vec3_Copy(&camOffset, &pCamera->bikeCamOffset);
        Vec3_MulMat(&camDown, &camDown, &pCamera->colMat);
        Vec3_Add(&rayEnd, &pCamera->pos, &camDown);
        col = XG4ColRayCast(&pCamera->pos, &rayEnd, &colPoi, &colNorm, &colMtl);

        Vec3_Copy(&camLeftOffset, &pCamera->bikeCamOffset);
        Vec3_MulMat(&camLeft, &camLeft, &pCamera->colMat);
        Vec3_Add(&rayEnd, &pCamera->pos, &camLeft);
        colLeft = XG4ColRayCast(&pCamera->pos, &rayEnd, &colPoiLeft, &colNorm, &colMtl);

        Vec3_Copy(&camRightOffset, &pCamera->bikeCamOffset);
        Vec3_MulMat(&camRight, &camRight, &pCamera->colMat);
        Vec3_Add(&rayEnd, &pCamera->pos, &camRight);
        colRight = XG4ColRayCast(&pCamera->pos, &rayEnd, &colPoiRight, &colNorm, &colMtl);

        pCamera->matrixRotY = 0.0f;

        if (pCamera->matrixRotXDirection == 1) {
            if (pCamera->matrixRotX <= pCamera->matrixRotXTarget) {
                pCamera->matrixRotX += pCamera->matrixRotXRateOut;

                if (pCamera->matrixRotX >= pCamera->matrixRotXTarget) {
                    if (!pCamera->matrixInAir) {
                        pCamera->matrixRotXDirection = 2;
                        pCamera->matrixRotXRateRet = 0.95f;
                        pCamera->matrixRotXTarget = 0.0f;
                    }
                }
            }
        } else if (pCamera->matrixRotXDirection == 2) {
            if (pCamera->matrixRotX > pCamera->matrixRotY) {
                pCamera->matrixRotX *= pCamera->matrixRotXRateRet;
            }

            if (pCamera->matrixRotX < 10.0f) {
                pCamera->matrixRotX = 0.0f;
                pCamera->matrixBikeLagY = pCamera->bikeLagCamScaleY;
                pCamera->matrixRotXDirection = 0;
            }
        }

        if (col && pCamera->matrixRotX == 0.0f && !gGameVar.bIsReplay) {
            sVec3 delta;
            f32 dist;
            f32 avoidHeight;

            Vec3_Sub(&delta, &colPoi, &pCamera->pos);
            dist = Vec3_Len(&delta);

            if (pCamera->cameraMode == XG4CAMERA_MODE_COCKPIT) {
                avoidHeight = 0.2f;
            } else {
                avoidHeight = 0.8f;
            }

            if (dist < avoidHeight) {
                pCamera->matrixRotXTarget = dist * gMaxAngle;
                pCamera->matrixRotXRateOut = pCamera->matrixRotXTarget / gRateOut;
                pCamera->matrixRotXDirection = 1;
                pCamera->matrixBikeLagY = pCamera->bikeLagCamScaleY * gLagScale;
                pCamera->matrixBikeLagYStep = 0.02f;
            }
        }

        if (colLeft) {
            sVec3 delta;
            f32 dist;

            Vec3_Sub(&delta, &colPoiLeft, &pCamera->pos);
            dist = Vec3_Len(&delta);

            if (dist < 1.0f) {
                pCamera->matrixRotY = (dist - 1.0f) * gLRModifier;
            }
        } else if (colRight) {
            sVec3 delta;
            f32 dist;

            Vec3_Sub(&delta, &colPoiRight, &pCamera->pos);
            dist = Vec3_Len(&delta);

            if (dist < 1.0f) {
                pCamera->matrixRotY = (1.0f - dist) * gLRModifier;
            }
        }

        // in the air: the further the bike leans over, the higher the camera goes
        if (!col && !pCycle->physics.bFrontWheelContact && !pCycle->physics.bRearWheelContact) {
            sVec3 bikeNorm = { 0.0f, 1.0f, 0.0f };
            sVec3 worldNorm = { 0.0f, 1.0f, 0.0f };
            f32 dp;

            Vec3_MulMat(&bikeNorm, &bikeNorm, &pCycle->physics.baseMat);
            dp = Vec3_Dot(&bikeNorm, &worldNorm);

            if (ABS(dp) < 0.05f) {
                pCamera->matrixRotXTarget = 0.0f;
            } else {
                pCamera->matrixRotXTarget = (1.0f - dp) * 25000.0f + 2000.0f;
            }
            pCamera->matrixRotXRateOut = pCamera->matrixRotXTarget * 0.0125f;
            pCamera->matrixRotXDirection = 1;
            pCamera->matrixBikeLagY = pCamera->bikeLagCamScaleY;
            pCamera->matrixBikeLagYStep = 0.02f;
            pCamera->matrixInAir = TRUE;
        }

        if (pCamera->matrixInAir && pCycle->physics.bFrontWheelContact && pCycle->physics.bRearWheelContact) {
            pCamera->matrixInAir = FALSE;
            pCamera->matrixRotXDirection = 2;
            pCamera->matrixRotXRateRet = 0.96f;
            pCamera->matrixRotXTarget = 0.0f;
        }

        if (pCamera->matrixSlerpCurr == 0.0f) {
            Mat33_Copy(&pCamera->oldCycleMat, &pCamera->currCycleMat);
            Mat33_Copy(&pCamera->currCycleMat, pCycleMat);
            Mat33_Copy(&pCamera->mat, &pCamera->oldCycleMat);
        }

        if (pCamera->matrixRotX != 0.0f) {
            Mat33_SetRotXYZ(&hillMatrix, pCamera->matrixRotX, pCamera->matrixRotY, 0);
            Mat33_Mul(&targetMat, &hillMatrix, &pCamera->currCycleMat);
            Mat33_SetRotXYZ(&bikeCamDirMat, pCamera->bikeCamDir.x, pCamera->bikeCamDir.y, pCamera->bikeCamDir.z);
            Mat33_Mul(&targetMat, &bikeCamDirMat, &targetMat);
        } else {
            Mat33_SetRotXYZ(&hillMatrix, 0, pCamera->matrixRotY, 0);
            Mat33_Mul(&targetMat, &hillMatrix, &pCamera->currCycleMat);
            Mat33_SetRotXYZ(&bikeCamDirMat, pCamera->bikeCamDir.x, pCamera->bikeCamDir.y, pCamera->bikeCamDir.z);
            Mat33_Mul(&targetMat, &bikeCamDirMat, &targetMat);
        }

        // turns with the bike, a step at a time
        Qtn_FromMat(&qtnNew, &targetMat);

        pCamera->matrixSlerpCurr += pCamera->matrixSlerpRate;

        if (pCamera->matrixSlerpCurr >= pCamera->matrixSlerpLimit - 0.0001f) {
            pCamera->matrixSlerpCurr = pCamera->matrixSlerpLimit;
            updateCurr = TRUE;
        }

        Qtn_FromMat(&qtnOld, &pCamera->oldCycleMat);
        Qtn_Slerp(&qtnNew, &qtnOld, &qtnNew, pCamera->matrixSlerpCurr);
        Qtn_ToMat(&pCamera->mat, &qtnNew);

        if (updateCurr) {
            Mat33_Copy(&pCamera->currCycleMat, &pCamera->mat);
            pCamera->matrixSlerpCurr = 0.0f;
        }

        // the offset lags behind, but keeps its length
        Vec3_Copy(&relCamOffset, &camOffset);
        Vec3_Copy(&currCamOffset, &pCamera->currCamOffset);
        Vec3_MulMatTransp(&currCamOffset, &currCamOffset, &pCamera->mat);
        Vec3_Sub(&delta, &relCamOffset, &currCamOffset);
        delta.x *= pCamera->bikeLagCamScaleX;
        delta.y *= pCamera->matrixBikeLagY;
        Vec3_Add(&currCamOffset, &currCamOffset, &delta);
        Vec3_Normalise(&currCamOffset);
        Vec3_Scale(&currCamOffset, Vec3_Len(&relCamOffset));
        Vec3_MulMat(&currCamOffset, &currCamOffset, &pCamera->mat);

        Vec3_Add(&newPos, &currCamOffset, pCyclePos);
        Vec3_Sub(&delta, &newPos, &pCamera->pos);
        Vec3_Add(&pCamera->pos, &pCamera->pos, &delta);

        Vec3_Copy(&pCamera->currCamOffset, &currCamOffset);
        Mat33_Copy(&pCamera->colMat, &pCamera->mat);
        Mat33_Transpose(&pCamera->mat);
        Vec3_Sub(&pCamera->velocity, &pCamera->pos, &pCamera->lastPos);
    }
}

/*
================
XG4CameraFreecam2

The other free camera: flies with the two sticks and L1 and R1. SQUARE keeps it level
================
*/
void XG4CameraFreecam2(int cameraNo)
{
    static bool bAutoRoll = true;
    sXG4Camera *pCamera;
    sVec3 xdir;
    sVec3 ydir;
    sVec3 zdir;
    sMat33 m;
    int padNo;
    int x;
    int y;
    float yaw;
    float pitch;
    float roll;
    float strafeX;
    float strafeY;
    float strafeZ;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNo];
    Vec3_Copy(&pCamera->lastPos, &pCamera->pos);
    padNo = pCamera->freeCamPad;

    x = InputPadGetStick1X(padNo);
    y = InputPadGetStick1Y(padNo);
    ControlsApplyDeadZone(&x, &y);
    yaw = -(float) x / 4000.0f;
    pitch = -(float) y / 4000.0f;
    roll = 0.0f;
    if (bAutoRoll) {
        roll = pCamera->mat.Yx * 0.05f;
    } else {
        if (InputPadIsButtonHeld(padNo, PAD_CROSS) || InputPadIsButtonHeld(padNo, PAD_R3)) {
            roll = x / 4000.0f;
            yaw = 0.0f;
        }
    }

    if (InputPadIsButtonHeld(padNo, PAD_CROSS)) {
        bAutoRoll = false;
    }
    if (InputPadIsButtonHeld(padNo, PAD_SQUARE)) {
        bAutoRoll = true;
    }

    x = InputPadGetStick2X(padNo);
    y = InputPadGetStick2Y(padNo);
    ControlsApplyDeadZone(&x, &y);
    strafeX = x / 500.0f;
    strafeY = y / 500.0f;

    x = InputPadGetButtonAnalogue(padNo, PAD_L1) >> 1;
    y = InputPadGetButtonAnalogue(padNo, PAD_R1) >> 1;
    ControlsApplyDeadZone(&x, &y);
    strafeZ = (y - x) / 150.0f;

    strafeX *= fabsf(strafeZ) + 1.0f;
    strafeY *= fabsf(strafeZ) + 1.0f;

    pitch /= fabsf(strafeZ) + 1.0f;
    yaw /= fabsf(strafeZ) + 1.0f;

    Vec3_Set(&xdir, pCamera->mat.Xx, pCamera->mat.Yx, pCamera->mat.Zx);
    Vec3_Set(&ydir, pCamera->mat.Xy, pCamera->mat.Yy, pCamera->mat.Zy);
    Vec3_Set(&zdir, pCamera->mat.Xz, pCamera->mat.Yz, pCamera->mat.Zz);
    Vec3_Scale(&xdir, strafeX);
    Vec3_Scale(&ydir, strafeY);
    Vec3_Scale(&zdir, strafeZ);
    Vec3_AddEq(&pCamera->pos, &xdir);
    Vec3_AddEq(&pCamera->pos, &ydir);
    Vec3_AddEq(&pCamera->pos, &zdir);

    Mat33_SetRotXYZFloat(&m, pitch, yaw, roll);
    Mat33_Mul(&pCamera->mat, &pCamera->mat, &m);

    Vec3_Sub(&pCamera->velocity, &pCamera->pos, &pCamera->lastPos);
}

/*
================
XG4CameraFreeLookAt

Looks at the first bike from where it is
================
*/
void XG4CameraFreeLookAt(int cameraNo)
{
    sXG4Camera *pCamera;
    sVec3 xdir;
    sVec3 ydir;
    sVec3 zdir;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNo];

    Vec3_Copy(&pCamera->lastPos, &pCamera->pos);
    Vec3_Sub(&pCamera->velocity, &pCamera->pos, &pCamera->lastPos);

    Vec3_Sub(&zdir, &CycleGetCycle(0)->pos, &pCamera->pos);
    Vec3_Norm(&zdir);
    Vec3_Set(&ydir, 0.0f, 1.0f, 0.0f);
    Vec3_Cross(&xdir, &zdir, &ydir);
    Vec3_Norm(&xdir);
    Vec3_Cross(&ydir, &xdir, &zdir);
    Vec3_Norm(&ydir);
    Mat33_SetFromVec3(&pCamera->mat, &xdir, &ydir, &zdir);
    Mat33_Transpose(&pCamera->mat);
}

/*
================
XG4CameraSetMode

Changes the mode of a camera. value is the bike that it follows, or the pad for a free camera
================
*/
void XG4CameraSetMode(u32 camera, enum eXG4CameraMode mode, int value, sVec3 *pPos, sMat33 *pMat)
{
    gXG4CameraVar.XG4Camera[camera].cycleNo = -1;
    gXG4CameraVar.XG4Camera[camera].freeCamPad = -1;

    if (mode < XG4CAMERA_MODE_INTRO) {
        if (gXG4CameraVar.numActive == 2) {
            gXG4CameraVar.XG4Camera[camera].bikeCamOffset.x = gXG4CameraVar.offsets2Player[mode * 2].x;
            gXG4CameraVar.XG4Camera[camera].bikeCamOffset.y = gXG4CameraVar.offsets2Player[mode * 2].y;
            gXG4CameraVar.XG4Camera[camera].bikeCamOffset.z = gXG4CameraVar.offsets2Player[mode * 2].z;
            gXG4CameraVar.XG4Camera[camera].bikeCamDir.x = gXG4CameraVar.offsets2Player[mode * 2 + 1].x;
            gXG4CameraVar.XG4Camera[camera].bikeCamDir.y = gXG4CameraVar.offsets2Player[mode * 2 + 1].y;
            gXG4CameraVar.XG4Camera[camera].bikeCamDir.z = gXG4CameraVar.offsets2Player[mode * 2 + 1].z;
        } else {
            gXG4CameraVar.XG4Camera[camera].bikeCamOffset.x = gXG4CameraVar.offsets[mode * 2].x;
            gXG4CameraVar.XG4Camera[camera].bikeCamOffset.y = gXG4CameraVar.offsets[mode * 2].y;
            gXG4CameraVar.XG4Camera[camera].bikeCamOffset.z = gXG4CameraVar.offsets[mode * 2].z;
            gXG4CameraVar.XG4Camera[camera].bikeCamDir.x = gXG4CameraVar.offsets[mode * 2 + 1].x;
            gXG4CameraVar.XG4Camera[camera].bikeCamDir.y = gXG4CameraVar.offsets[mode * 2 + 1].y;
            gXG4CameraVar.XG4Camera[camera].bikeCamDir.z = gXG4CameraVar.offsets[mode * 2 + 1].z;
        }

        if (gXG4CameraVar.numActive > 1) {
            if (camera == 0) {
                gXG4CameraVar.defaultMode[2] = mode;
            } else {
                gXG4CameraVar.defaultMode[camera] = mode;
            }
        } else {
            gXG4CameraVar.defaultMode[camera] = mode;
        }
    }

    SoundbarrierCameraReset(camera, gXG4CameraVar.XG4Camera[camera].cameraMode, mode);

    gXG4CameraVar.XG4Camera[camera].cameraMode = mode;

    switch (mode) {
    case XG4CAMERA_MODE_FREECAM:
    case XG4CAMERA_MODE_FREECAM2:
        gXG4CameraVar.XG4Camera[camera].useRenderMat = 0;
        gXG4CameraVar.XG4Camera[camera].freeCamPad = value;
        break;
    case XG4CAMERA_MODE_FOLLOW_BIKE:
        gXG4CameraVar.XG4Camera[camera].useRenderMat = 0;
        gXG4CameraVar.XG4Camera[camera].cycleNo = value;
        Mat33_Copy(&gXG4CameraVar.XG4Camera[camera].currCycleMat, &gCycleVar.cycle[value].mat);
        Mat33_Copy(&gXG4CameraVar.XG4Camera[camera].oldCycleMat, &gCycleVar.cycle[value].mat);
        break;
    case XG4CAMERA_MODE_FOLLOW_BIKE2:
        gXG4CameraVar.XG4Camera[camera].useRenderMat = 0;
        gXG4CameraVar.XG4Camera[camera].cycleNo = value;
        break;
    case XG4CAMERA_MODE_COCKPIT:
        gXG4CameraVar.XG4Camera[camera].useRenderMat = 1;
        gXG4CameraVar.XG4Camera[camera].cycleNo = value;
        break;
    case XG4CAMERA_MODE_INTRO:
        XG4CameraIntroSet(camera, XG4CAMERA_SUBMODE_NONE, 0xFFFFFFFF, XG4CAMERA_TARGET_BIKE, 0);
        break;
    case XG4CAMERA_MODE_PAN:
        break;
    case XG4CAMERA_MODE_RACEOVER:
        Mat33_Copy(&gXG4CameraVar.XG4Camera[camera].mat, pMat);
        Mat33_Transpose(&gXG4CameraVar.XG4Camera[camera].mat);
        XG4CameraRaceoverSet(camera, XG4CAMERA_SUBMODE_FIXED, value, XG4CAMERA_TARGET_BIKE, pPos, 0);
        break;
    case XG4CAMERA_MODE_REPLAY:
        gXG4CameraVar.XG4Camera[camera].replayLagInit = 0;
        break;
    case XG4CAMERA_MODE_FREELOOKAT:
    case XG4CAMERA_MODE_COUNT:
        break;
    }
}

/*
================
XG4CameraGameloopUpdate

Moves all cameras. The button for the view changes between the three modes on the bike
================
*/
void XG4CameraGameloopUpdate(u32 time)
{
    int i;

    for (i = 0; i < gXG4CameraVar.numActive; i++) {
        sCycleInput *pInput = CycleGetInput(i);

        if (pInput && (pInput->changeView & 2)) {
            switch (gXG4CameraVar.XG4Camera[i].cameraMode) {
            case XG4CAMERA_MODE_FOLLOW_BIKE:
                gHudFreeCamera = 0;
                gHudVar.bike[i].firstPersonMode = 0;
                XG4CameraSetMode(i, XG4CAMERA_MODE_FOLLOW_BIKE2, i, NULL, NULL);
                break;
            case XG4CAMERA_MODE_FOLLOW_BIKE2:
                gHudFreeCamera = 0;
                gHudVar.bike[i].firstPersonMode = 0;
                XG4CameraSetMode(i, XG4CAMERA_MODE_COCKPIT, i, NULL, NULL);
                break;
            case XG4CAMERA_MODE_COCKPIT:
                gHudFreeCamera = 0;
                gHudVar.bike[i].firstPersonMode = 1;
                XG4CameraSetMode(i, XG4CAMERA_MODE_FOLLOW_BIKE, i, NULL, NULL);
                break;
            }
        }

        Mat33_Copy(&gXG4CameraVar.XG4Camera[i].oldMat, &gXG4CameraVar.XG4Camera[i].mat);

        switch (gXG4CameraVar.XG4Camera[i].cameraMode) {
        case XG4CAMERA_MODE_FOLLOW_BIKE:
        case XG4CAMERA_MODE_FOLLOW_BIKE2:
            gHudFreeCamera = 0;
            gHudVar.bike[i].firstPersonMode = 0;
            XG4CameraFollowBike(i);
            break;
        case XG4CAMERA_MODE_COCKPIT:
            gHudFreeCamera = 0;
            gHudVar.bike[i].firstPersonMode = 1;
            XG4CameraFollowBike(i);
            break;
        case XG4CAMERA_MODE_INTRO:
            XG4CameraIntro(i, time);
            break;
        case XG4CAMERA_MODE_RACEOVER:
            XG4CameraRaceover(i, time);
            break;
        case XG4CAMERA_MODE_REPLAY:
            XG4CameraReplay(i, time);
            break;
        case XG4CAMERA_MODE_PAN:
        case XG4CAMERA_MODE_COUNT:
            break;
        case XG4CAMERA_MODE_FREECAM:
        case XG4CAMERA_MODE_FREECAM2:
        case XG4CAMERA_MODE_FREELOOKAT:
        default:
            if (gGameVar.bFreeze || gGameVar.bFrameAdvance) {
                XG4CameraUpdateFreecam(i, gXG4CameraVar.XG4Camera[i].freeCamPad);
            }
            break;
        }

        if (gGameVar.bIsReplay) {
            XG4CameraReplayProcess(time);
        }

        XG4CameraShake(i, time);

        if (gLevelVar.pLevelRes->pSelPtList[0]) {
            sVec3 *pCamPos;
            sVec3 diff;
            sSelPtItem *pItem;

            pCamPos = XG4CameraGetPos(i);

            pItem = gLevelVar.pLevelRes->pSelPtList[0];

            while (pItem->mask != 0xFFFFFFFF) {
                Vec3_Sub(&diff, &pItem->pos, pCamPos);

                if (Vec3_LenSquared(&diff) < pItem->radius * pItem->radius) {
                    XG4CameraSetSelSet(i, pItem->mask);
                    break;
                }

                pItem++;
            }
        }

        XG4CameraDebugModes(i);
    }
}

/*
================
XG4CameraRaceoverSet

Sets the camera for the end of the race at a place, with the bike that it looks at
================
*/
void XG4CameraRaceoverSet(u32 cameraNum, enum eXG4CameraModeSub subMode, u32 type, enum eXG4CameraTarget subTarget, sVec3 *pPos, u32 time)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->subMode = subMode;
    pCamera->subTarget = subTarget;
    pCamera->cycleTarget = type;
    Vec3_Copy(&pCamera->pos, pPos);
}

/*
================
XG4CameraRaceover

Moves the camera for the end of the race
================
*/
void XG4CameraRaceover(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    switch (pCamera->subMode) {
    case XG4CAMERA_SUBMODE_FIXED: {
        sMat33 tempMat;
        sMat33 transpose;
        sCycle *pTarget;
        sVec3 delta;

        pTarget = CycleGetCycle(pCamera->cycleTarget);

        Vec3_Sub(&delta, &pTarget->pos, &pCamera->pos);
        Vec3_Normalise(&delta);
        Vec3_MulMatTransp(&delta, &delta, &pTarget->mat);

        XG4CameraBuildMat(&tempMat, &delta);
        Mat33_CopyTransp(&transpose, &pTarget->mat);
        Mat33_Mul(&pCamera->mat, &transpose, &tempMat);
        break;
    }
    case XG4CAMERA_SUBMODE_SPLINE:
        XG4CameraSplineFollow(cameraNum, time);
        break;
    case XG4CAMERA_SUBMODE_NONE:
        break;
    }
}

/*
================
XG4CameraReplaySet

Changes a camera of a replay to another mode
================
*/
void XG4CameraReplaySet(u32 cameraNum, enum eXG4CameraReplay replayMode, enum eXG4CameraTarget subTarget, sVec3 *pPos, void *pObject,
        u32 splineNum, u32 targetNum, u32 time)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->replayMode = replayMode;
    pCamera->subMode = XG4CAMERA_SUBMODE_NONE;

    XG4CameraZoom(cameraNum, 1.0f);

    switch (replayMode) {
    case XG4CAMERA_REPLAY_COCKPIT:
        Vec3_Copy(&pCamera->bikeCamOffset, pPos);
        Vec3_Set(&pCamera->bikeCamDir, 0.0f, 0.0f, 1.0f);
        pCamera->useRenderMat = 1;
        Mat33_Copy(&pCamera->currCycleMat, &gCycleVar.cycle[targetNum].mat);
        Mat33_Copy(&pCamera->oldCycleMat, &pCamera->currCycleMat);
        pCamera->replayLagInit = 2;
        pCamera->cycleNo = targetNum;
        pCamera->cycleTarget = targetNum;
        break;
    case XG4CAMERA_REPLAY_FOLLOW:
        Vec3_Copy(&pCamera->bikeCamOffset, pPos);
        Vec3_Copy(&pCamera->bikeCamDir, pObject);
        pCamera->useRenderMat = 0;
        Mat33_Copy(&pCamera->currCycleMat, &gCycleVar.cycle[targetNum].physics.baseMat);
        Mat33_Copy(&pCamera->oldCycleMat, &pCamera->currCycleMat);
        pCamera->replayLagInit = 2;
        pCamera->cycleNo = targetNum;
        pCamera->cycleTarget = targetNum;
        break;
    case XG4CAMERA_REPLAY_FIXED:
        pCamera->cycleNo = targetNum;
        pCamera->cycleTarget = targetNum;
        XG4CameraFixedSet(cameraNum, splineNum, subTarget, pObject, pPos);
        break;
    case XG4CAMERA_REPLAY_KERB:
        pCamera->cycleNo = targetNum;
        pCamera->cycleTarget = targetNum;
        XG4CameraKerbSet(cameraNum, subTarget, pObject, pPos);
        break;
    case XG4CAMERA_REPLAY_SPLINE:
        pCamera->subMode = XG4CAMERA_SUBMODE_SPLINE;
        pCamera->cycleNo = targetNum;
        pCamera->cycleTarget = targetNum;
        XG4CameraSplineSet(&pCamera->spline, 0.0f, splineNum, subTarget);
        break;
    case XG4CAMERA_REPLAY_OBJECT:
        break;
    case XG4CAMERA_REPLAY_MOVING:
        pCamera->cycleNo = targetNum;
        pCamera->cycleTarget = targetNum;
        XG4CameraMovingSet(cameraNum, subTarget);
        break;
    }
}

/*
================
XG4CameraReplay

Moves a camera of a replay
================
*/
void XG4CameraReplay(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    switch (pCamera->replayMode) {
    case XG4CAMERA_REPLAY_COCKPIT:
    case XG4CAMERA_REPLAY_FOLLOW:
        XG4CameraFollowBike(cameraNum);
        break;
    case XG4CAMERA_REPLAY_FIXED:
        XG4CameraFixed(cameraNum, time);
        break;
    case XG4CAMERA_REPLAY_KERB:
        XG4CameraKerb(cameraNum, time);
        break;
    case XG4CAMERA_REPLAY_SPLINE:
        XG4CameraSplineFollow(cameraNum, time);
        break;
    case XG4CAMERA_REPLAY_MOVING:
        XG4CameraMoving(cameraNum, time);
        break;
    }
}

/*
================
XG4CameraKerbSet

Sets a camera down beside the track
================
*/
void XG4CameraKerbSet(u32 cameraNum, enum eXG4CameraTarget subTarget, void *pTarget, sVec3 *pPos)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    Vec3_Copy(&pCamera->pos, pPos);

    if (subTarget == XG4CAMERA_TARGET_FIXEDPOS) {
        Mat33_Copy(&pCamera->mat, &pCamera->pReplayCurr->pDef->mat);
        pCamera->pTarget = NULL;
    } else {
        pCamera->pTarget = pTarget;
    }

    pCamera->subTarget = subTarget;
}

/*
================
XG4CameraKerb

Lets a camera beside the track look at the bike, and shake when bikes go past
================
*/
void XG4CameraKerb(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    if (pCamera->subTarget == XG4CAMERA_TARGET_BIKE) {
        sCycle *pTarget;
        sMat33 tempMat;
        sVec3 delta;
        sMat33 transpose;

        pTarget = CycleGetCycle(pCamera->cycleTarget);

        Vec3_Sub(&delta, &pTarget->pos, &pCamera->pos);
        Vec3_Normalise(&delta);
        Vec3_MulMatTransp(&delta, &delta, &pCamera->pReplayCurr->pDef->mat);

        XG4CameraBuildMat(&tempMat, &delta);
        Mat33_CopyTransp(&transpose, &pCamera->pReplayCurr->pDef->mat);
        Mat33_Mul(&pCamera->mat, &transpose, &tempMat);

        // the further away, the nearer it zooms; a negative zoom is a fixed one
        if (pCamera->pReplayCurr->zoom > 0.0f) {
            f32 dist;

            Vec3_Sub(&delta, &pTarget->pos, &pCamera->pos);
            dist = Vec3_Len(&delta);

            pCamera->zoomCur = pCamera->pReplayCurr->zoom * dist / pCamera->pReplayCurr->pBox->extents[2];

            if (pCamera->zoomCur > pCamera->pReplayCurr->zoom) {
                pCamera->zoomCur = pCamera->pReplayCurr->zoom;
            }
            if (pCamera->zoomCur < 1.0f) {
                pCamera->zoomCur = 1.0f;
            }
            XG4CameraZoom(cameraNum, pCamera->zoomCur);
        } else if (pCamera->pReplayCurr->zoom < 0.0f) {
            XG4CameraZoom(cameraNum, -pCamera->pReplayCurr->zoom);
        }
    }

    if (pCamera->subTarget == XG4CAMERA_TARGET_FIXEDPOS) {
        if (pCamera->pReplayCurr->zoom < 0.0f) {
            XG4CameraZoom(cameraNum, -pCamera->pReplayCurr->zoom);
        }
    }

    XG4CameraKerbWobble(cameraNum, time);
}

/*
================
XG4CameraKerbWobble

Shakes the camera the more, the faster and nearer the bikes go past
================
*/
void XG4CameraKerbWobble(u32 cameraNum, u32 time)
{
    u32 ct;
    sVec3 delta;
    f32 speeddist;
    f32 best = 0.0f;
    sXG4Camera *pCamera;
    sCycle *pCycle;
    f32 dist;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    for (ct = 0; ct < gCycleVar.numCycles; ct++) {
        pCycle = CycleGetCycle(ct);

        if (pCycle->status.alive == CYCLE_DEAD) {
            continue;
        }

        Vec3_Sub(&delta, &pCycle->pos, &pCamera->pos);
        dist = Vec3_Len(&delta);

        if (dist > 40.0f) {
            continue;
        }

        speeddist = pCycle->physics.speed * 0.025f;
        speeddist *= 40.0f - dist;

        if (speeddist > best) {
            best = speeddist;
        }
    }

    if (best != 0.0f) {
        if (pCamera->shake.mode == 0) {
            XG4CameraShakeSet(&pCamera->shake, best * 1000.0f, 1, 0, 50, 1, 0, time);
        } else {
            pCamera->shake.strength = best * 1000.0f;
        }
    } else if (pCamera->shake.mode != 0) {
        XG4CameraShakeSet(&pCamera->shake, 0, 0, 0, 0, 0, 0, time);
    }
}

/*
================
XG4CameraIntroSet

Changes the camera that shows the track before the race to another mode
================
*/
void XG4CameraIntroSet(u32 cameraNum, enum eXG4CameraModeSub subMode, u32 splineNum, enum eXG4CameraTarget subTarget, u32 time)
{
    sXG4Camera *pCamera;
    sVec3 pos = { 0.0f };

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->subMode = subMode;
    pCamera->subTarget = subTarget;

    switch (subMode) {
    case XG4CAMERA_SUBMODE_FIXED:
        XG4CameraFixedSet(cameraNum, splineNum, subTarget, NULL, &pos);
        break;
    case XG4CAMERA_SUBMODE_SPLINE:
        XG4CameraSplineSet(&gXG4CameraVar.XG4Camera[cameraNum].spline, 0.0f, splineNum, subTarget);
        break;
    case XG4CAMERA_SUBMODE_NONE:
        gXG4CameraVar.introScene = 0;
        break;
    }
}

/*
================
XG4CameraIntro

Moves the camera that shows the track before the race
================
*/
void XG4CameraIntro(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    switch (pCamera->subMode) {
    case XG4CAMERA_SUBMODE_FIXED:
        XG4CameraFixed(cameraNum, time);
        break;
    case XG4CAMERA_SUBMODE_SPLINE:
        XG4CameraSplineFollow(cameraNum, time);
        break;
    case XG4CAMERA_SUBMODE_NONE:
        Vec3_Copy(&pCamera->pos, &gWorldRender.introCam.pos);
        Mat33_Copy(&pCamera->mat, &gWorldRender.introCam.mat);
        XG4CameraSetFOV(cameraNum, gWorldRender.introCam.fov);

        Vec3_Sub(&pCamera->velocity, &pCamera->pos, &pCamera->lastPos);

        if (gXG4CameraVar.introScene != gWorldRender.introCam.camCurrScene) {
            WeatherTypeStart(1);
            gXG4CameraVar.introScene = gWorldRender.introCam.camCurrScene;
        }
        break;
    }
}

/*
================
XG4CameraFixedSet

Sets a camera down at a place
================
*/
void XG4CameraFixedSet(u32 cameraNum, u32 splineNum, enum eXG4CameraTarget subTarget, void *pTarget, sVec3 *pPos)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->subTarget = subTarget;
    pCamera->pTarget = pTarget;
    Vec3_Copy(&pCamera->pos, pPos);

    if (splineNum != 0xFFFFFFFF) {
        pCamera->spline.pRes = &gLevelVar.pLevelRes->pCameraSplines->pRes[splineNum];
    }

    if (pCamera->subTarget == XG4CAMERA_TARGET_FIXEDPOS) {
        if (pCamera->pReplayCurr->zoom != 0.0f) {
            XG4CameraZoom(cameraNum, fabsf(pCamera->pReplayCurr->zoom));
        }
        Mat33_Copy(&pCamera->mat, &pCamera->pReplayCurr->pDef->mat);
    }
}

/*
================
XG4CameraFixed

Lets a camera that stays in its place look at its target
================
*/
void XG4CameraFixed(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    if (pCamera->subTarget == XG4CAMERA_TARGET_SPLINETARGET) {
        SplineGetPos(pCamera->spline.pRes->pLook, &pCamera->spline.lookAt, pCamera->spline.traverse);

        pCamera->spline.traverse += pCamera->spline.speed * 0.001f;

        if (pCamera->spline.traverse >= 1.0f) {
            pCamera->spline.traverse -= 1.0f;
        }

        XG4CameraSplineMatLook(&pCamera->mat, &pCamera->spline, &pCamera->pos);
    }

    if (pCamera->subTarget == XG4CAMERA_TARGET_BIKE) {
        sCycle *pTarget;
        sMat33 tempMat;
        sMat33 transpose;
        sVec3 delta;

        pTarget = CycleGetCycle(pCamera->cycleTarget);

        Vec3_Sub(&delta, &pTarget->pos, &pCamera->pos);
        Vec3_Normalise(&delta);
        Vec3_MulMatTransp(&delta, &delta, &pCamera->pReplayCurr->pDef->mat);

        XG4CameraBuildMat(&tempMat, &delta);
        Mat33_CopyTransp(&transpose, &pCamera->pReplayCurr->pDef->mat);
        Mat33_Mul(&pCamera->mat, &transpose, &tempMat);

        // the further away, the nearer it zooms; a negative zoom is a fixed one
        if (pCamera->pReplayCurr->zoom > 0.0f) {
            f32 dist;

            Vec3_Sub(&delta, &pTarget->pos, &pCamera->pos);
            dist = Vec3_Len(&delta);

            pCamera->zoomCur = pCamera->pReplayCurr->zoom * dist / pCamera->pReplayCurr->pBox->extents[2];

            if (pCamera->zoomCur > pCamera->pReplayCurr->zoom) {
                pCamera->zoomCur = pCamera->pReplayCurr->zoom;
            }
            if (pCamera->zoomCur < 1.0f) {
                pCamera->zoomCur = 1.0f;
            }
            XG4CameraZoom(cameraNum, pCamera->zoomCur);
        } else if (pCamera->pReplayCurr->zoom < 0.0f) {
            XG4CameraZoom(cameraNum, -pCamera->pReplayCurr->zoom);
        }
    }

    if (pCamera->subTarget == XG4CAMERA_TARGET_WEAPON) {
        sWeapon *pWeapon;
        sVec3 delta;

        pWeapon = pCamera->pTarget;
        Vec3_Sub(&delta, &pCamera->pos, &pWeapon->pos);
        Vec3_Normalise(&delta);
        XG4CameraBuildMat(&pCamera->mat, &delta);
    }

    if (pCamera->subTarget == XG4CAMERA_TARGET_WEAPONSUB) {
        sWeaponSub *pWeaponSub;
        sVec3 delta;

        pWeaponSub = pCamera->pTarget;
        Vec3_Sub(&delta, &pCamera->pos, &pWeaponSub->pos);
        Vec3_Normalise(&delta);
        XG4CameraBuildMat(&pCamera->mat, &delta);
    }
}

/*
================
XG4CameraTargetPos

Gives a camera a place to look at
================
*/
void XG4CameraTargetPos(u32 cameraNum, sVec3 *pTarget)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->pTargetPos = pTarget;
}

/*
================
XG4CameraTargetBike

Gives a camera a bike to look at
================
*/
void XG4CameraTargetBike(u32 cameraNum, s32 cycleNum)
{
    sXG4Camera *pCamera;
    sCycle *pTarget;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pTarget = &gCycleVar.cycle[cycleNum];

    if (pCamera->subMode == XG4CAMERA_SUBMODE_SPLINE) {
        pCamera->pTargetPos = &pTarget->pos;
        pCamera->pTargetMat = &pTarget->mat;
        pCamera->pTarget = &pTarget->pos;
    } else {
        pCamera->pTarget = pTarget;
        pCamera->pTargetPos = &pTarget->pos;
        pCamera->pTargetMat = &pTarget->mat;
    }
    pCamera->cycleTarget = cycleNum;
    pCamera->subTarget = XG4CAMERA_TARGET_BIKE;
    pCamera->spline.mode = XG4CAMERA_TARGET_FIXEDPOS;
}

/*
================
XG4CameraTargetSpline

Gives a camera a spline to follow
================
*/
void XG4CameraTargetSpline(u32 cameraNum, s32 splineNum)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->spline.pRes = &gLevelVar.pLevelRes->pCameraSplines->pRes[splineNum];
    pCamera->spline.mode = XG4CAMERA_TARGET_FIXEDPOS;
    pCamera->spline.traverse = 0.0f;
}

/*
================
XG4CameraTargetObject

Gives a camera an object to look at
================
*/
void XG4CameraTargetObject(u32 cameraNum, void *pObject)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->pTarget = pObject;
}

/*
================
XG4CameraSplineSet

Starts a camera on a spline
================
*/
void XG4CameraSplineSet(sXG4CameraSpline *pSpline, f32 speed, u32 currentSpline, s32 mode)
{
    if (gLevelVar.pLevelRes) {
        pSpline->pRes = &gLevelVar.pLevelRes->pCameraSplines->pRes[currentSpline];

        pSpline->currentSpline = currentSpline;
        pSpline->speed = speed;
        pSpline->mode = mode;
        pSpline->traverse = 0.0f;

        XG4CameraSplineCheckMode(pSpline);
    }
}

/*
================
XG4CameraSplineFollow

Moves a camera along its spline
================
*/
void XG4CameraSplineFollow(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;
    sSpline *pSplinePath;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pSplinePath = pCamera->spline.pRes->pPath;
    SplineGetPos(pSplinePath, &pCamera->pos, pCamera->spline.traverse);

    pCamera->spline.traverse += pCamera->spline.speed * 0.001f;

    if (pCamera->spline.traverse >= 1.0f) {
        pCamera->spline.traverse -= 1.0f;
    }

    // along the spline that it looks at
    if (pCamera->spline.mode == XG4CAMERA_TARGET_SPLINETARGET) {
        SplineGetPos(pCamera->spline.pRes->pLook, &pCamera->spline.lookAt, pCamera->spline.traverse);
        XG4CameraSplineMatLook(&pCamera->mat, &pCamera->spline, &pCamera->pos);
    }

    // ahead on its own spline
    if (pCamera->spline.mode == XG4CAMERA_TARGET_SPLINEALONG) {
        SplineGetPos(pSplinePath, &pCamera->spline.lookAt, pCamera->spline.traverse);
        XG4CameraSplineMatLook(&pCamera->mat, &pCamera->spline, &pCamera->pos);
    }

    if (pCamera->spline.mode == XG4CAMERA_TARGET_FIXEDPOS) {
        Vec3_Copy(&pCamera->spline.lookAt, pCamera->pTarget);
        XG4CameraSplineMatLook(&pCamera->mat, &pCamera->spline, &pCamera->pos);
    }

    Vec3_Copy(&pCamera->lastPos, &pCamera->pos);
}

/*
================
XG4CameraSplineCheckMode

Does nothing in the release
================
*/
void XG4CameraSplineCheckMode(sXG4CameraSpline *pSpline)
{
}

/*
================
XG4CameraSplineMatLook

A matrix that looks from pPos at the point of the spline
================
*/
void XG4CameraSplineMatLook(sMat33 *pMat, sXG4CameraSpline *pSpline, sVec3 *pPos)
{
    sVec3 forwards;
    sVec3 right;
    sVec3 up;

    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;

    Vec3_Sub(&forwards, &pSpline->lookAt, pPos);
    Vec3_Normalise(&forwards);
    Vec3_Cross(&right, &forwards, &up);
    Vec3_Normalise(&right);
    Vec3_Cross(&up, &right, &forwards);
    Mat33_SetFromVec3(pMat, &right, &up, &forwards);
    Mat33_Transpose(pMat);
}

/*
================
QuatSlerp

BUG: the slerp's factors are always overwritten with those for two rotations that are close together
================
*/
void QuatSlerp(sQtn *pRes, sQtn *pFrom, sQtn *pTo, float t)
{
    float to1[4];
    float omega;
    float cosom;
    float sinom;
    float scale0;
    float scale1;

    // the cosine of the angle between them
    cosom = pFrom->x * pTo->x + pFrom->y * pTo->y + pFrom->z * pTo->z + pFrom->w * pTo->w;

    // the shorter way round
    if (cosom < 0.0) {
        cosom = -cosom;
        to1[0] = -pTo->x;
        to1[1] = -pTo->y;
        to1[2] = -pTo->z;
        to1[3] = -pTo->w;
    } else {
        to1[0] = pTo->x;
        to1[1] = pTo->y;
        to1[2] = pTo->z;
        to1[3] = pTo->w;
    }

    if ((1.0 - cosom) > 0.1) {
        omega = acosf(cosom);
        sinom = sinf(omega);
        scale0 = sinf((1.0 - t) * omega) / sinom;
        scale1 = sinf(t * omega) / sinom;
    }

    scale0 = 1.0f - t;
    scale1 = t;

    pRes->x = scale0 * pFrom->x + scale1 * to1[0];
    pRes->y = scale0 * pFrom->y + scale1 * to1[1];
    pRes->z = scale0 * pFrom->z + scale1 * to1[2];
    pRes->w = scale0 * pFrom->w + scale1 * to1[3];
}

/*
================
MatrixToQuat

Makes a quaternion from a rotation matrix
================
*/
void MatrixToQuat(sMat33 *pMat, sQtn *pQuat)
{
    float tr;
    float s;
    float q[4];
    int i;
    int j;
    int k;
    f32 holder[3][3];
    int nxt[3] = { 1, 2, 0 };

    holder[0][0] = pMat->Xx;
    holder[0][1] = pMat->Xy;
    holder[0][2] = pMat->Xz;
    holder[1][0] = pMat->Yx;
    holder[1][1] = pMat->Yy;
    holder[1][2] = pMat->Yz;
    holder[2][0] = pMat->Zx;
    holder[2][1] = pMat->Zy;
    holder[2][2] = pMat->Zz;

    tr = holder[0][0] + holder[1][1] + holder[2][2];

    if (tr > 0.0) {
        s = sqrtf(tr + 1.0f);
        pQuat->w = s * 0.5f;
        s = 0.5f / s;
        pQuat->x = (pMat->Yz - pMat->Zy) * s;
        pQuat->y = (pMat->Zx - pMat->Xz) * s;
        pQuat->z = (pMat->Xy - pMat->Yz) * s;    // BUG: Yx is meant
    } else {
        // the greatest of the diagonal decides
        i = 0;
        if (holder[1][1] > holder[0][0]) {
            i = 1;
        }
        if (holder[2][2] > holder[i][i]) {
            i = 2;
        }
        j = nxt[i];
        k = nxt[j];

        s = sqrtf((holder[i][i] - (holder[j][j] + holder[k][k])) + 1.0f);

        q[i] = s * 0.5f;

        if (s != 0.0f) {
            s = 0.5f / s;
        }

        q[3] = (holder[j][k] - holder[k][j]) * s;
        q[j] = (holder[i][j] + holder[j][i]) * s;
        q[k] = (holder[i][k] + holder[k][i]) * s;

        pQuat->x = q[0];
        pQuat->y = q[1];
        pQuat->z = q[2];
        pQuat->w = q[3];
    }
}

/*
================
XG4CameraMovingSet

Starts a camera that moves between two places
================
*/
void XG4CameraMovingSet(u32 cameraNum, enum eXG4CameraTarget subTarget)
{
    sXG4Camera *pCamera;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    pCamera->subTarget = subTarget;
    pCamera->pTarget = NULL;

    Vec3_Sub(&pCamera->movingDelta, &pCamera->pReplayCurr->pDef2->pos, &pCamera->pReplayCurr->pDef->pos);
    pCamera->movingLength = Vec3_Len(&pCamera->movingDelta);
    Vec3_Normalise(&pCamera->movingDelta);

    if (pCamera->subTarget != XG4CAMERA_TARGET_BIKE) {
        pCamera->movingSpeed = 0.5f;
    } else {
        sCycle *pCycle;

        pCycle = CycleGetCycle(pCamera->cycleNo);
        pCamera->movingSpeed = pCycle->physics.speed;
    }

    Vec3_Copy(&pCamera->pos, &pCamera->pReplayCurr->pDef->pos);
}

/*
================
XG4CameraMoving

Goes in a straight line from the first position of the replay camera to the second
================
*/
void XG4CameraMoving(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;
    sVec3 delta;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    Vec3_ScaleCopy(&delta, &pCamera->movingDelta, pCamera->movingSpeed);
    Vec3_Copy(&pCamera->lastPos, &pCamera->pos);
    Vec3_Add(&pCamera->pos, &pCamera->pos, &delta);
    Vec3_Sub(&pCamera->velocity, &pCamera->pos, &pCamera->lastPos);

    if (pCamera->subTarget == XG4CAMERA_TARGET_BIKE) {
        sCycle *pTarget;
        sVec3 delta;

        pTarget = CycleGetCycle(pCamera->cycleNo);

        Vec3_Sub(&delta, &pTarget->pos, &pCamera->pos);
        Vec3_Normalise(&delta);
        XG4CameraBuildMat(&pCamera->mat, &delta);

        // as fast as the bike, and slower near the end
        if (pCamera->movingSpeed != 0.0f) {
            Vec3_Sub(&delta, &pCamera->pos, &pCamera->pReplayCurr->pDef2->pos);

            if (Vec3_Len(&delta) < 5.0f) {
                pCamera->movingSpeed *= 0.8f;
            } else {
                pCamera->movingSpeed = pTarget->physics.speed;

                if (pCamera->movingSpeed < 0.2f) {
                    pCamera->movingSpeed = 0.2f;
                }
            }
        }

        // the further away, the nearer it zooms; a negative zoom is a fixed one
        if (pCamera->pReplayCurr->zoom > 0.0f) {
            f32 dist;

            Vec3_Sub(&delta, &pTarget->pos, &pCamera->pos);
            dist = Vec3_Len(&delta);

            pCamera->zoomCur = pCamera->pReplayCurr->zoom * dist / pCamera->pReplayCurr->pBox->extents[2];

            if (pCamera->zoomCur > pCamera->pReplayCurr->zoom) {
                pCamera->zoomCur = pCamera->pReplayCurr->zoom;
            }
            if (pCamera->zoomCur < 1.0f) {
                pCamera->zoomCur = 1.0f;
            }
            XG4CameraZoom(cameraNum, pCamera->zoomCur);
        } else if (pCamera->pReplayCurr->zoom < 0.0f) {
            XG4CameraZoom(cameraNum, -pCamera->pReplayCurr->zoom);
        }
    }

    if (pCamera->subTarget == XG4CAMERA_TARGET_FIXEDPOS) {
        sVec3 delta;
        sVec3 delta2 = { 0.0f, 0.0f, 1.0f };
        sQtn qtnStart;
        sQtn qtnEnd;
        sQtn qtnNew;
        f32 percent;

        if (pCamera->movingSpeed != 0.0f) {
            Vec3_Sub(&delta, &pCamera->pos, &pCamera->pReplayCurr->pDef->pos);
            percent = Vec3_Len(&delta) / pCamera->movingLength;

            if (percent >= 1.0f) {
                pCamera->movingSpeed = 0.0f;
            } else {
                Qtn_FromMat(&qtnStart, &pCamera->pReplayCurr->pDef->mat);
                Qtn_FromMat(&qtnEnd, &pCamera->pReplayCurr->pDef2->mat);
                Qtn_Slerp(&qtnNew, &qtnStart, &qtnEnd, percent);
                Qtn_ToMat(&pCamera->mat, &qtnNew);
            }
        }

        if (pCamera->pReplayCurr->zoom < 0.0f) {
            XG4CameraZoom(cameraNum, -pCamera->pReplayCurr->zoom);
        }
    }
}

/*
================
XG4CameraReplayDebug

Does nothing in the release
================
*/
void XG4CameraReplayDebug(void)
{
}

/*
================
XG4CameraReplayDebugCam

Does nothing in the release
================
*/
void XG4CameraReplayDebugCam(sXG4CameraReplaySubRes *pSubRes, u32 mode)
{
}

/*
================
XG4CameraSplineDebug

Does nothing in the release
================
*/
void XG4CameraSplineDebug(void)
{
}

/*
================
XG4CameraSplineDebugDraw

Does nothing in the release
================
*/
void XG4CameraSplineDebugDraw(sSpline *pSpline, s32 mode, u32 colour)
{
}

/*
================
XG4CameraDebugDrawLine

Does nothing in the release
================
*/
void XG4CameraDebugDrawLine(sVec3 *pStart, sVec3 *pEnd, sVec3 *line_thickness, u32 color)
{
}

/*
================
XG4CameraDebugDrawStrip

Does nothing in the release
================
*/
void XG4CameraDebugDrawStrip(sVec3 *vertsList, s32 color, u8 flag)
{
}

/*
================
XG4CameraShake

Mode 1 shakes evenly, 2 more and more, 3 less and less
================
*/
void XG4CameraShake(u32 cameraNum, u32 time)
{
    sXG4Camera *pCamera;
    f32 peturb;
    s32 strength;

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    if (pCamera->shake.mode == 0) {
        return;
    }

    if (pCamera->shake.duration && pCamera->shake.time < time) {
        XG4CameraShakeSet(&pCamera->shake, 0, 0, 0, 0, 0, 0, 0);
        return;
    }

    if (pCamera->shake.mode == 2) {
        peturb = (f32) (pCamera->shake.duration - (pCamera->shake.time - time)) / pCamera->shake.duration;
        strength = pCamera->shake.strength * peturb;
    }

    if (pCamera->shake.mode == 3) {
        peturb = (f32) (pCamera->shake.time - time) / pCamera->shake.duration;
        strength = pCamera->shake.strength * peturb;
    }

    if (pCamera->shake.mode == 1) {
        strength = pCamera->shake.strength;
    }

    if (strength) {
        if (pCamera->shake.time2 < time) {
            sVec3 oldOffset;

            pCamera->shake.time2 = time + pCamera->shake.rate;

            if (pCamera->shake.timeRand) {
                if (RandomGetNDRange2(0, 1)) {
                    pCamera->shake.time2 -= RandomGetNDRange2(0, pCamera->shake.timeRand);
                } else {
                    pCamera->shake.time2 += RandomGetNDRange2(0, pCamera->shake.timeRand);
                }
            }

            if (pCamera->shake.wobble) {
                Vec3_Copy(&oldOffset, &pCamera->shake.wobbleTarget);
            }

            if (RandomGetNDRange2(0, 1)) {
                pCamera->shake.offset.x = RandomGetNDRange2(strength / 2, strength) * 0.1f;
            } else {
                pCamera->shake.offset.x = -(f32) RandomGetNDRange2(strength / 2, strength) * 0.1f;
            }
            if (RandomGetNDRange2(0, 1)) {
                pCamera->shake.offset.y = RandomGetNDRange2(strength / 2, strength) * 0.1f;
            } else {
                pCamera->shake.offset.y = -(f32) RandomGetNDRange2(strength / 2, strength) * 0.1f;
            }
            if (RandomGetNDRange2(0, 1)) {
                pCamera->shake.offset.z = RandomGetNDRange2(strength / 2, strength) * 0.1f;
            } else {
                pCamera->shake.offset.z = -(f32) RandomGetNDRange2(strength / 2, strength) * 0.1f;
            }

            if (pCamera->shake.wobble) {
                Vec3_Copy(&pCamera->shake.wobbleTarget, &pCamera->shake.offset);
                Vec3_Copy(&pCamera->shake.wobbleStart, &oldOffset);
                Vec3_Sub(&pCamera->shake.wobbleDelta, &pCamera->shake.wobbleTarget, &pCamera->shake.wobbleStart);
                pCamera->shake.wobbleTime = time;
            }
        }

        // a wobble goes smoothly from one offset to the next
        if (pCamera->shake.wobble) {
            f32 amount;
            sVec3 delta;

            amount = (f32) (time - pCamera->shake.wobbleTime) / pCamera->shake.rate;
            Vec3_ScaleCopy(&delta, &pCamera->shake.wobbleDelta, amount);
            Vec3_Add(&pCamera->shake.offset, &pCamera->shake.wobbleStart, &delta);
        }

        {
            sMat33 modify;

            Mat33_SetRotXYZ(&modify, pCamera->shake.offset.x, pCamera->shake.offset.y, pCamera->shake.offset.z);
            Mat33_Mul(&pCamera->mat, &modify, &pCamera->mat);
        }
    }
}

/*
================
XG4CameraShakeSet

Starts to shake a camera. rate is the time from one offset to the next, and timeRand how much that changes by chance
================
*/
void XG4CameraShakeSet(sXG4CameraShake *pShake, s16 strength, s16 mode, u16 duration, u16 rate, u16 wobble, u16 timeRand, u32 time)
{
    pShake->mode = mode;
    pShake->strength = strength;
    pShake->duration = duration;
    pShake->rate = rate;
    pShake->time = time + duration;
    pShake->time2 = time + rate;
    Vec3_Set(&pShake->offset, 0.0f, 0.0f, 0.0f);

    pShake->wobble = wobble;
    pShake->wobbleTime = time;
    Vec3_Set(&pShake->wobbleTarget, 0.0f, 0.0f, 0.0f);
    Vec3_Set(&pShake->wobbleStart, 0.0f, 0.0f, 0.0f);
    pShake->timeRand = timeRand;
}

/*
================
XG4CameraBuildMat

A matrix that looks along pNorm
================
*/
void XG4CameraBuildMat(sMat33 *pMat, sVec3 *pNorm)
{
    sVec3 right;
    sVec3 up;

    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;

    Vec3_Cross(&right, pNorm, &up);
    Vec3_Normalise(&right);
    Vec3_Cross(&up, &right, pNorm);
    Mat33_SetFromVec3(pMat, &right, &up, pNorm);
    Mat33_Transpose(pMat);
}

/*
================
XG4CameraSetFreecamScale

Sets how fast the free camera moves and turns
================
*/
void XG4CameraSetFreecamScale(enum eXG4CameraFreecamScale scale)
{
    switch (scale) {
    case XG4CAMERA_FREECAM_SCALE_NORMAL:
        gXG4CameraVar.freeCamDeadZone = 70;
        gXG4CameraVar.freeCamMoveSpeed = 30;
        gXG4CameraVar.freeCamRotationScale = 2000.0f;
        gXG4CameraVar.freeCamMoveScale = 0.1f;
        break;
    case XG4CAMERA_FREECAM_SCALE_SMALL:
        gXG4CameraVar.freeCamDeadZone = 70;
        gXG4CameraVar.freeCamMoveSpeed = 30;
        gXG4CameraVar.freeCamRotationScale = 70000.0f;
        gXG4CameraVar.freeCamMoveScale = 0.005f;
        break;
    }
}

/*
================
XG4CameraZoom

Makes the picture of a camera larger
================
*/
void XG4CameraZoom(u32 camera, f32 magnification)
{
    f32 magnif;

    magnif = gXG4CameraVar.fovDefault / magnification;
    XG4CameraSetFOV(camera, magnif);
    XG4CameraParticleClip(camera, gXG4CameraVar.numActive);
}

/*
================
XG4CameraSetOffsetPos

Does nothing
================
*/
void XG4CameraSetOffsetPos(u32 cameraNo)
{
}

/*
================
XG4CameraSetTargetOffsetPos

Does nothing
================
*/
void XG4CameraSetTargetOffsetPos(u32 cameraNo)
{
}

/*
================
XG4CameraSetOffsetChangeSpeed

Does nothing
================
*/
void XG4CameraSetOffsetChangeSpeed(u32 cameraNo)
{
}

/*
================
XG4CameraReplayProcess

Looks for the replay camera in whose box each player's bike is
================
*/
void XG4CameraReplayProcess(u32 time)
{
    u32 ct;
    u32 cameraCt;
    sXG4CameraReplayRes *pRes;
    sXG4CameraReplaySubRes *pSubRes;
    sXG4CameraReplaySubRes *pOldSubRes;
    sXG4CameraClass *pXG4CameraVars;

    pXG4CameraVars = &gXG4CameraVar;
    pRes = gLevelVar.pLevelRes->pReplayCam;

    if (pRes) {
        for (cameraCt = 0; cameraCt < pXG4CameraVars->numActive; cameraCt++) {
            pOldSubRes = pXG4CameraVars->XG4Camera[cameraCt].pReplayCurr;

            if (!pOldSubRes) {
                pSubRes = pRes->pRes;
                for (ct = 0; ct < gLevelVar.pLevelRes->pReplayCam->numCams; ct++) {
                    if (XG4CameraReplayProcessPlayerBikesCollision(pSubRes, cameraCt)) {
                        pXG4CameraVars->XG4Camera[cameraCt].pReplayCurr = pSubRes;
                        break;
                    }
                    pSubRes++;
                }
            } else {
                sXG4CameraReplaySubRes *pSubResNext;

                if (pOldSubRes->num == pRes->numCams - 1) {
                    pSubResNext = pRes->pRes;
                } else {
                    pSubResNext = pOldSubRes + 1;
                }

                if (!XG4CameraReplayProcessPlayerBikesCollision(pSubResNext, cameraCt)) {
                    if (!XG4CameraReplayProcessPlayerBikesCollision(pXG4CameraVars->XG4Camera[cameraCt].pReplayCurr, cameraCt)) {
                        pSubRes = pRes->pRes;
                        for (ct = 0; ct < gLevelVar.pLevelRes->pReplayCam->numCams; ct++) {
                            if (XG4CameraReplayProcessPlayerBikesCollision(pSubRes, cameraCt)) {
                                pXG4CameraVars->XG4Camera[cameraCt].pReplayCurr = pSubRes;
                                break;
                            }
                            pSubRes++;
                        }
                    }
                } else {
                    pXG4CameraVars->XG4Camera[cameraCt].pReplayCurr = pSubResNext;
                }
            }

            if (pOldSubRes != pXG4CameraVars->XG4Camera[cameraCt].pReplayCurr && !gSkipParse) {
                XG4CameraReplayParse(pXG4CameraVars->XG4Camera[cameraCt].pReplayCurr, cameraCt, time);
            }
        }
    }
}

/*
================
XG4CameraReplayParse

Sets a camera up as the level's replay camera pRes says
================
*/
void XG4CameraReplayParse(sXG4CameraReplaySubRes *pRes, u32 cameraNum, u32 time)
{
    enum eXG4CameraTarget subTarget;
    sVec3 camOffset;
    sVec3 camDir;
    sVec3 lookAtPos = { 0.0f, 0.0f, 1.0f };
    sXG4Camera *pCamera;
    u32 targetNum;

    // BUG: nothing sets targetNum for a camera that looks at a fixed place
    switch (pRes->lookat) {
    case 2:
        subTarget = XG4CAMERA_TARGET_FIXEDPOS;
        break;
    case 0:
    case 1:
        subTarget = XG4CAMERA_TARGET_BIKE;
        targetNum = cameraNum;
        break;
    }

    pCamera = &gXG4CameraVar.XG4Camera[cameraNum];

    switch (pRes->type) {
    case 1:
        camOffset.x = 0.0f;
        camOffset.y = 1.0f;
        camOffset.z = 0.5f;
        XG4CameraSetMode(cameraNum, XG4CAMERA_MODE_REPLAY, 0, &camOffset, NULL);
        XG4CameraReplaySet(cameraNum, XG4CAMERA_REPLAY_COCKPIT, subTarget, &camOffset, NULL, 0, targetNum, time);
        XG4CameraShakeSet(&pCamera->shake, 0, 0, 0, 0, 0, 0, 0);
        WeatherReplayHandle(0, cameraNum, 0);
        break;
    case 2:
        camOffset.x = 1.0f;
        camOffset.y = 0.0f;
        camOffset.z = -6.0f;
        camDir.x = 2000.0f;
        camDir.y = -2000.0f;
        camDir.z = 0.0f;
        Vec3_Copy(&camOffset, &gREPOff);
        Vec3_Copy(&camDir, &gREPDir);
        XG4CameraSetMode(cameraNum, XG4CAMERA_MODE_REPLAY, 0, &camOffset, NULL);
        XG4CameraReplaySet(cameraNum, XG4CAMERA_REPLAY_FOLLOW, subTarget, &camOffset, &camDir, 0, targetNum, time);
        XG4CameraShakeSet(&pCamera->shake, 0, 0, 0, 0, 0, 0, 0);
        WeatherReplayHandle(0, cameraNum, 0);
        break;
    case 3:
        Vec3_MulMat(&lookAtPos, &lookAtPos, &pRes->pDef->mat);
        Vec3_Add(&lookAtPos, &lookAtPos, &pRes->pDef->pos);
        XG4CameraSetMode(cameraNum, XG4CAMERA_MODE_REPLAY, 0, &pRes->pDef->pos, NULL);
        XG4CameraReplaySet(cameraNum, XG4CAMERA_REPLAY_KERB, subTarget, &pRes->pDef->pos, &lookAtPos, 0, targetNum, time);
        WeatherReplayHandle(1, cameraNum, pRes->weather);
        break;
    case 4:
        Vec3_MulMat(&lookAtPos, &lookAtPos, &pRes->pDef->mat);
        Vec3_Add(&lookAtPos, &lookAtPos, &pRes->pDef->pos);
        XG4CameraSetMode(cameraNum, XG4CAMERA_MODE_REPLAY, 0, &pRes->pDef->pos, NULL);
        XG4CameraReplaySet(cameraNum, XG4CAMERA_REPLAY_FIXED, subTarget, &pRes->pDef->pos, &lookAtPos, 0xFFFFFFFF, targetNum, time);
        XG4CameraShakeSet(&pCamera->shake, 0, 0, 0, 0, 0, 0, 0);
        WeatherReplayHandle(1, cameraNum, pRes->weather);
        break;
    case 5:
        XG4CameraSetMode(cameraNum, XG4CAMERA_MODE_REPLAY, 0, &pRes->pDef->pos, NULL);
        XG4CameraReplaySet(cameraNum, XG4CAMERA_REPLAY_MOVING, subTarget, NULL, NULL, 0, targetNum, time);
        XG4CameraShakeSet(&pCamera->shake, 0, 0, 0, 0, 0, 0, 0);
        WeatherReplayHandle(1, cameraNum, pRes->weather);
        break;
    }
}

/*
================
XG4CameraReplayProcessPlayerBikesCollision

Returns whether the player's bike went into the camera's box
================
*/
s32 XG4CameraReplayProcessPlayerBikesCollision(sXG4CameraReplaySubRes *pRes, u32 cameraNum)
{
    sCycle *pCycle;

    pCycle = CycleGetCycle(cameraNum);

    if (pCycle) {
        if (pCycle->status.alive != CYCLE_DEAD) {
            if (XG4CameraReplayCheckCollision(pRes, &pCycle->lastpos, &pCycle->pos)) {
                return 1;
            }
        }
    }
    return 0;
}

/*
================
XG4CameraReplayCheckCollision

Whether the way from pStart to pEnd goes into the camera's box
================
*/
u32 XG4CameraReplayCheckCollision(sXG4CameraReplaySubRes *pRes, sVec3 *pStart, sVec3 *pEnd)
{
    sColRay ray;
    sColOBB *pBox;
    f32 tValue = 0.0f;
    bool intersect = false;

    Vec3_Copy(&ray.o, pStart);
    Vec3_Sub(&ray.n, pEnd, pStart);
    pBox = (sColOBB *) pRes->pBox;

    if (Vec3_LenAcc(&ray.n) != 0.0f) {
        intersect = Col_RayOBBIntersect(&ray, pBox, &tValue);
    }
    if (intersect == true) {
        if (tValue < 0.0f || tValue > 1.0f) {
            intersect = false;
        }
    }
    return intersect;
}

/*
================
XG4CameraUpdateFreecam

Moves the free camera with the two sticks. CROSS and SQUARE change its speed, START takes it back to the origin
================
*/
void XG4CameraUpdateFreecam(u32 cameraNum, s32 pad)
{
    sXG4Camera *pXG4Camera;
    sVec3 movement;
    sMat33 *pCameraMat;
    f32 scale = 1.0f;

    pXG4Camera = &gXG4CameraVar.XG4Camera[cameraNum];

    pXG4Camera->rotY += -(f32) InputDeadzoneS8(InputPadGetStick1X(pad)) * 0.0005f;
    pXG4Camera->rotX += -(f32) InputDeadzoneS8(InputPadGetStick1Y(pad)) * 0.0005f;

    movement.x = InputDeadzoneS8(InputPadGetStick2X(pad));
    movement.z = InputDeadzoneS8(InputPadGetStick2Y(pad));
    movement.y = 0.0f;

    if (InputPadIsButtonHeld(pad, PAD_CROSS)) {
        if (InputPadIsButtonHeld(pad, PAD_SQUARE)) {
            scale = 0.1f;
        } else {
            scale = 10.0f;
        }
    } else {
        if (InputPadIsButtonHeld(pad, PAD_SQUARE)) {
            scale = 50.0f;
        }
    }
    scale *= gXG4CameraVar.freeCamMoveScale;

    Vec3_Copy(&pXG4Camera->lastPos, &pXG4Camera->pos);
    pCameraMat = &pXG4Camera->mat;

    if (InputPadIsButtonHeld(pad, PAD_START)) {
        pXG4Camera->rotX = 0.0f;
        pXG4Camera->rotY = 0.0f;
        movement.x = 0.0f;
        movement.y = 0.0f;
        movement.z = 0.0f;
        pXG4Camera->pos.x = 0.0f;
        pXG4Camera->pos.y = 0.0f;
        pXG4Camera->pos.z = 0.0f;
    }

    Mat33_SetRotYXZFloat(pCameraMat, pXG4Camera->rotX, pXG4Camera->rotY, 0.0f);
    Vec3_Scale(&movement, scale);
    Vec3_MulMatTransp(&movement, &movement, pCameraMat);
    Vec3_AddEq(&pXG4Camera->pos, &movement);
    Vec3_Sub(&pXG4Camera->velocity, &pXG4Camera->pos, &pXG4Camera->lastPos);
}

/*
================
XG4CameraDebugModes

Does nothing in the release
================
*/
void XG4CameraDebugModes(u32 cameraNum)
{
}
