// soundbarrier.c -- what the camera does when a bike breaks the sound barrier, drives over a boost strip or uses its boost

#include "common.h"
#include "xg4camera.h"

sSoundbarrierClass gSoundbarrierVar;
sVec2 UVTopLeft;
sVec2 UVTopRight;
sVec2 UVBottomLeft;
sVec2 UVBottomRight;
sVec3 POSTopLeft;
sVec3 POSTopRight;
sVec3 POSBottomLeft;
sVec3 POSBottomRight;

/*
================
SoundbarrierControlFOV

Adds up what the three effects do to the camera's field of view and distance
================
*/
void SoundbarrierControlFOV(u32 screen)
{
    sXG4Camera *pCamera;
    sSoundbarrierFull *pFull;
    sSoundbarrierStrip *pStrip;
    sSoundbarrierBoost *pBoost;
    f32 fovModFull;
    f32 fovModStrip;
    f32 fovModBoost;
    f32 fov;
    f32 offsetModStrip;
    f32 offsetModBoost;
    f32 offset;

    pCamera = &gXG4CameraVar.XG4Camera[screen];
    pFull = &gSoundbarrierVar.full[screen];
    pStrip = &gSoundbarrierVar.strip[screen];
    pBoost = &gSoundbarrierVar.boost[screen];

    if (gSoundbarrierVar.enable[screen]) {
        fovModFull = pFull->fovCurr - gXG4CameraVar.fovDefault;
        fovModStrip = pStrip->fovCurr - gXG4CameraVar.fovDefault;
        fovModBoost = pBoost->fovCurr;
        fov = gXG4CameraVar.fovDefault + fovModFull + fovModStrip + fovModBoost;

        if (fov != gXG4CameraVar.fovDefault) {
            XG4CameraSetFOV(screen, fov);
        }

        if (pCamera->cameraMode < XG4CAMERA_MODE_COCKPIT) {
            if (gXG4CameraVar.numActive == 2) {
                offsetModStrip = gXG4CameraVar.offsets2Player[pCamera->cameraMode * 2].z + pStrip->offsetCurr;
                offsetModBoost = pBoost->offsetCurr;
                offset = -gXG4CameraVar.offsets2Player[pCamera->cameraMode * 2].z + offsetModStrip + offsetModBoost;
            } else {
                offsetModStrip = gXG4CameraVar.offsets[pCamera->cameraMode * 2].z + pStrip->offsetCurr;
                offsetModBoost = pBoost->offsetCurr;
                offset = -gXG4CameraVar.offsets[pCamera->cameraMode * 2].z + offsetModStrip + offsetModBoost;
            }
            pCamera->bikeCamOffset.z = -offset;
        }
    }
}

/*
================
SoundbarrierCameraReset

Between two cameras that follow the bike the effects go on, with the offsets of the new one
================
*/
void SoundbarrierCameraReset(u32 screen, enum eXG4CameraMode oldMode, enum eXG4CameraMode mode)
{
    if (mode > XG4CAMERA_MODE_COCKPIT) {
        gSoundbarrierVar.enable[screen] = FALSE;
    }

    if (oldMode > XG4CAMERA_MODE_COCKPIT && mode <= XG4CAMERA_MODE_COCKPIT) {
        sXG4Camera *pCamera;

        pCamera = &gXG4CameraVar.XG4Camera[screen];
        gSoundbarrierVar.enable[screen] = TRUE;

        gSoundbarrierVar.full[screen].active = FALSE;
        gSoundbarrierVar.boost[screen].active = FALSE;
        gSoundbarrierVar.boost[screen].fovCurr = 0.0f;
        gSoundbarrierVar.boost[screen].offsetCurr = 0.0f;
        gSoundbarrierVar.strip[screen].fovCurr = gXG4CameraVar.fovDefault;
        gSoundbarrierVar.strip[screen].mode = 0;
        gSoundbarrierVar.control[screen].mode = 0;

        if (gXG4CameraVar.numActive == 2) {
            pCamera->bikeCamOffset.z = gXG4CameraVar.offsets2Player[mode * 2].z;
            gSoundbarrierVar.strip[screen].offsetCurr = -gXG4CameraVar.offsets2Player[mode * 2].z;
        } else {
            pCamera->bikeCamOffset.z = gXG4CameraVar.offsets[mode * 2].z;
            gSoundbarrierVar.strip[screen].offsetCurr = -gXG4CameraVar.offsets[mode * 2].z;
        }
    }

    if (oldMode <= XG4CAMERA_MODE_COCKPIT && mode <= XG4CAMERA_MODE_COCKPIT) {
        f32 offsetDiff;

        if (gXG4CameraVar.numActive == 2) {
            offsetDiff = -gXG4CameraVar.offsets2Player[oldMode * 2].z - gSoundbarrierVar.strip[screen].offsetCurr;
            gSoundbarrierVar.strip[screen].offsetCurr = -gXG4CameraVar.offsets2Player[mode * 2].z - offsetDiff;
            gSoundbarrierVar.strip[screen].offsetMax = -gXG4CameraVar.offsets2Player[mode * 2].z;
            gSoundbarrierVar.strip[screen].offsetMin = gSoundbarrierVar.strip[screen].offsetMax - 1.6f;
            gSoundbarrierVar.strip[screen].offsetSlow = gSoundbarrierVar.strip[screen].offsetMin + 0.6f;

            offsetDiff = -gXG4CameraVar.offsets2Player[oldMode * 2].z - gSoundbarrierVar.boost[screen].offsetCurr;
            gSoundbarrierVar.boost[screen].offsetCurr = -gXG4CameraVar.offsets2Player[mode * 2].z - offsetDiff;
            gSoundbarrierVar.boost[screen].offsetMax = -gXG4CameraVar.offsets2Player[mode * 2].z;
            gSoundbarrierVar.boost[screen].offsetDiff = 2.4f;
        } else {
            offsetDiff = -gXG4CameraVar.offsets[oldMode * 2].z - gSoundbarrierVar.strip[screen].offsetCurr;
            gSoundbarrierVar.strip[screen].offsetCurr = -gXG4CameraVar.offsets[mode * 2].z - offsetDiff;
            gSoundbarrierVar.strip[screen].offsetMax = -gXG4CameraVar.offsets[mode * 2].z;
            gSoundbarrierVar.strip[screen].offsetMin = gSoundbarrierVar.strip[screen].offsetMax - 1.6f;
            gSoundbarrierVar.strip[screen].offsetSlow = gSoundbarrierVar.strip[screen].offsetMin + 0.6f;

            offsetDiff = -gXG4CameraVar.offsets[oldMode * 2].z - gSoundbarrierVar.boost[screen].offsetCurr;
            gSoundbarrierVar.boost[screen].offsetCurr = -gXG4CameraVar.offsets[mode * 2].z - offsetDiff;
            gSoundbarrierVar.boost[screen].offsetMax = -gXG4CameraVar.offsets[mode * 2].z;
            gSoundbarrierVar.boost[screen].offsetDiff = 2.4f;
        }
    }

    if (mode <= XG4CAMERA_MODE_COCKPIT) {
        gSoundbarrierVar.enable[screen] = TRUE;
    }
}

/*
================
SoundbarrierInit

Prepares the effects for each part of the screen
================
*/
void SoundbarrierInit(u32 numScreens)
{
    sSoundbarrierClass *pSoundbarrierVars;
    sXG4Camera *pCamera;
    u32 screen;
    u32 layer;

    pSoundbarrierVars = &gSoundbarrierVar;

    for (screen = 0; screen < numScreens; screen++) {
        pCamera = &gXG4CameraVar.XG4Camera[screen];

        for (layer = 0; layer < 4; layer++) {
            pSoundbarrierVars->full[screen].alphaSource[layer] = 120.0f;
            pSoundbarrierVars->full[screen].alphaTarget[layer] = 100.0f;
            pSoundbarrierVars->full[screen].alphaStep[layer] = 0.0f;

            switch (screen) {
            case 0:
                pSoundbarrierVars->full[screen].pos[layer].x = pCamera->XScissorRect.width * 0.5f;
                pSoundbarrierVars->full[screen].pos[layer].y = pCamera->XScissorRect.height * 0.5f;
                break;
            case 1:
                if (numScreens > 2) {
                    pSoundbarrierVars->full[screen].pos[layer].x = pCamera->XScissorRect.width / 2 + pCamera->XScissorRect.width;
                    pSoundbarrierVars->full[screen].pos[layer].y = pCamera->XScissorRect.height / 2;
                } else {
                    pSoundbarrierVars->full[screen].pos[layer].x = pCamera->XScissorRect.width * 0.5f;
                    pSoundbarrierVars->full[screen].pos[layer].y = pCamera->XScissorRect.height + pCamera->XScissorRect.height / 2;
                }
                break;
            case 2:
                pSoundbarrierVars->full[screen].pos[layer].x = pCamera->XScissorRect.width * 0.5f;
                pSoundbarrierVars->full[screen].pos[layer].y = pCamera->XScissorRect.height / 2 + pCamera->XScissorRect.height;
                break;
            case 3:
                pSoundbarrierVars->full[screen].pos[layer].x = pCamera->XScissorRect.width / 2 + pCamera->XScissorRect.width;
                pSoundbarrierVars->full[screen].pos[layer].y = pCamera->XScissorRect.height / 2 + pCamera->XScissorRect.height;
                break;
            }
            pSoundbarrierVars->full[screen].pos[layer].z = 0.0f;

            pSoundbarrierVars->full[screen].size[layer].x = pCamera->XScissorRect.width * 0.5f;
            pSoundbarrierVars->full[screen].size[layer].y = pCamera->XScissorRect.height * 0.5f;

            pSoundbarrierVars->full[screen].RGBA[layer].x = 255.0f;
            pSoundbarrierVars->full[screen].RGBA[layer].y = 255.0f;
            pSoundbarrierVars->full[screen].RGBA[layer].z = 255.0f;
            pSoundbarrierVars->full[screen].RGBA[layer].w = pSoundbarrierVars->full[screen].alphaSource[layer];

            pSoundbarrierVars->full[screen].uvCurr[layer] = 1.0f;
            pSoundbarrierVars->full[screen].uvMax[layer] = 1.0f;
            pSoundbarrierVars->full[screen].uvMin[layer] = 1.0f;
            pSoundbarrierVars->full[screen].uvStepUp[layer] = 0.0f;
            pSoundbarrierVars->full[screen].uvStepDown[layer] = 0.0f;
        }

        pSoundbarrierVars->full[screen].active = FALSE;
        pSoundbarrierVars->full[screen].numLayers = 0;
        pSoundbarrierVars->full[screen].uvStepDir = 1;
        pSoundbarrierVars->full[screen].alphaFade = 0;

        pSoundbarrierVars->full[screen].fovCurr = XG4CameraGetFOV(screen);
        pSoundbarrierVars->full[screen].fovMax = XG4CameraGetFOV(screen);
        pSoundbarrierVars->full[screen].fovMin = XG4CameraGetFOV(screen);
        pSoundbarrierVars->full[screen].fovStepUp = 0.0f;
        pSoundbarrierVars->full[screen].fovStepDown = 0.0f;
        pSoundbarrierVars->full[screen].fovStepDir = 2;

        pSoundbarrierVars->control[screen].active = FALSE;
        pSoundbarrierVars->control[screen].mode = 0;
        pSoundbarrierVars->control[screen].time = 0;
        pSoundbarrierVars->control[screen].timePhase = 0;
        pSoundbarrierVars->control[screen].firstTime = TRUE;
        pSoundbarrierVars->control[screen].stopRequest = FALSE;

        pSoundbarrierVars->enable[screen] = TRUE;

        pSoundbarrierVars->full[screen].active = TRUE;
        pSoundbarrierVars->full[screen].numLayers = 1;
        pSoundbarrierVars->full[screen].RGBA[0].w = 128.0f;
        pSoundbarrierVars->control[screen].active = TRUE;
        pSoundbarrierVars->control[screen].fsaa = 1;
    }

    SoundbarrierStripInit(numScreens);
    SoundbarrierBoostInit(numScreens);
}

/*
================
SoundbarrierStart

Starts the effect of the sound barrier: the picture is drawn over itself in four layers, and the view gets narrower. mode is 1 for its
start, 2 while it goes on, 3 for its end and 0 when it is over
================
*/
s32 SoundbarrierStart(u32 playerNum, u32 time)
{
    sSoundbarrierControl *pControl;
    sSoundbarrierFull *pFull;
    u32 ct;

    pControl = &gSoundbarrierVar.control[playerNum];
    pFull = &gSoundbarrierVar.full[playerNum];

    if (!gSoundbarrierVar.enable[playerNum]) {
        return 0;
    }

    pControl->time = time;
    pControl->active = TRUE;
    pControl->mode = 1;
    pControl->firstTime = FALSE;
    pControl->stopRequest = FALSE;

    pFull->numLayers = 4;

    pFull->uvMax[0] = 0.97f;
    pFull->uvMin[0] = 0.76f;
    pFull->uvMax[1] = 0.97f;
    pFull->uvMin[1] = 0.8f;
    pFull->uvMax[2] = 0.97f;
    pFull->uvMin[2] = 0.84f;
    pFull->uvMax[3] = 0.97f;
    pFull->uvMin[3] = 0.88f;

    for (ct = 0; ct < 4; ct++) {
        pFull->uvStepUp[ct] = (pFull->uvMax[ct] - pFull->uvMin[ct]) / 500.0f;
        pFull->uvStepDown[ct] = (pFull->uvMax[ct] - pFull->uvMin[ct]) / 350.0f;
    }

    pFull->alphaSource[0] = 120.0f;
    pFull->alphaTarget[0] = 100.0f;
    pFull->alphaSource[1] = 120.0f;
    pFull->alphaTarget[1] = 100.0f;
    pFull->alphaSource[2] = 120.0f;
    pFull->alphaTarget[2] = 100.0f;
    pFull->alphaSource[3] = 120.0f;
    pFull->alphaTarget[3] = 100.0f;

    pControl->timeAlpha = time + 350;
    pControl->timePhase = time + 850;

    pFull->fovCurr = gXG4CameraVar.fovDefault;
    pFull->fovMax = gXG4CameraVar.fovDefault;
    pFull->fovMin = gXG4CameraVar.fovDefault - 2.0f;
    pFull->fovStepDown = 0.64f;
    pFull->fovStepUp = 0.07f;

    pFull->uvStepDir = 1;
    pFull->fovStepDir = 2;
    pFull->alphaFade = 0;

    for (ct = 0; ct < 4; ct++) {
        pFull->alphaStep[ct] = pFull->alphaSource[ct] - pFull->alphaTarget[ct];
        pFull->RGBA[ct].w = pFull->alphaSource[ct];
        pFull->uvCurr[ct] = 1.0f;
    }

    SoundSonicBoom(playerNum);

    return 1;
}

/*
================
SoundbarrierStop

Returns 0 when there is nothing to stop
================
*/
s32 SoundbarrierStop(u32 playerNum, u32 time)
{
    sSoundbarrierControl *pControl;
    sSoundbarrierFull *pFull;

    pControl = &gSoundbarrierVar.control[playerNum];
    pFull = &gSoundbarrierVar.full[playerNum];

    if (!gSoundbarrierVar.enable[playerNum]) {
        return 0;
    }

    if (!pControl->active) {
        return 0;
    }

    pControl->stopRequest = TRUE;

    if (pControl->mode == 2) {
        pControl->mode = 3;
        pFull->alphaSource[0] = pFull->RGBA[0].w;
        pFull->alphaSource[1] = pFull->RGBA[0].w;
        pFull->alphaSource[2] = pFull->RGBA[0].w;
        pFull->alphaSource[3] = pFull->RGBA[0].w;
        pFull->fovStepDir = 0;
        pFull->uvStepDir = 2;

        pControl->timeAlpha = time + 500;
        pControl->timePhase = 500;
        pControl->fsaa = 2;
    } else if (pControl->fsaa == 1 && pControl->mode == 0) {
        return 0;
    }

    return 1;
}

/*
================
SoundbarrierControl

Goes on with it
================
*/
void SoundbarrierControl(u32 playerNum, u32 time)
{
    sSoundbarrierControl *pControl;
    sSoundbarrierFull *pFull;
    u32 ct;

    pControl = &gSoundbarrierVar.control[playerNum];
    pFull = &gSoundbarrierVar.full[playerNum];

    if (gSoundbarrierVar.enable[playerNum]) {
        if (pControl->mode == 1) {
            if (time > pControl->timePhase) {
                pControl->mode = 2;

                pFull->numLayers = 2;

                pFull->uvStepUp[0] = 0.0004f;
                pFull->uvStepDown[0] = 0.0009f;
                pFull->uvMax[0] = 0.98f;
                pFull->uvMin[0] = 0.96f;
                pFull->uvStepUp[1] = 0.0004f;
                pFull->uvStepDown[1] = 0.0009f;
                pFull->uvMax[1] = 0.97f;
                pFull->uvMin[1] = 0.95f;
                pFull->uvStepDir = 0;
            }

            if (time > pControl->timeAlpha) {
                u32 ct;
                f32 percent;

                for (ct = 0; ct < pFull->numLayers; ct++) {
                    percent = time - pControl->timeAlpha;
                    percent /= 500.0f;
                    percent *= pFull->alphaStep[ct];

                    // the layers 0 and 1 stay, and the other two go out
                    if (ct < 2) {
                        pFull->RGBA[ct].w = pFull->alphaSource[ct] - percent;

                        if (pFull->RGBA[ct].w < pFull->alphaTarget[ct]) {
                            pFull->RGBA[ct].w = pFull->alphaTarget[ct];
                        }
                    } else {
                        percent = time - pControl->timeAlpha;
                        percent /= pControl->timePhase - pControl->timeAlpha;
                        percent *= pFull->alphaSource[ct];

                        pFull->RGBA[ct].w = pFull->alphaSource[ct] - percent;

                        if (pFull->RGBA[ct].w < 0.0f) {
                            pFull->RGBA[ct].w = 0.0f;
                            pFull->numLayers = 2;
                        }
                    }
                }
            }
        }

        if (pControl->mode == 3) {
            if (time < pControl->timeAlpha) {
                u32 ct;
                f32 percent;

                for (ct = 0; ct < pFull->numLayers; ct++) {
                    percent = pControl->timeAlpha - time;
                    percent /= pControl->timePhase;
                    percent *= pFull->alphaSource[ct];

                    pFull->RGBA[ct].w = percent;

                    if (pFull->RGBA[ct].w < 0.0f) {
                        pFull->RGBA[ct].w = 0.0f;
                    }
                }

                pControl->fsaa = 2;
                pFull->active = TRUE;
                pFull->RGBA[0].w = 128.0f;
                pFull->uvCurr[0] = 1.0f;
            } else {
                pFull->active = TRUE;
                pFull->RGBA[0].w = 128.0f;
                pFull->uvCurr[0] = 1.0f;
                pFull->numLayers = 1;
                pControl->fsaa = 1;
                pControl->mode = 0;
            }
        }

        if (pFull->uvStepDir == 1) {
            for (ct = 0; ct < pFull->numLayers; ct++) {
                if (pFull->uvCurr[ct] > pFull->uvMin[ct]) {
                    if (time < pControl->timePhase) {
                        pFull->uvCurr[ct] = pFull->uvMax[ct] - pFull->uvStepDown[ct] * (time - pControl->time);
                    } else {
                        pFull->uvCurr[ct] -= pFull->uvStepDown[ct];
                    }
                } else {
                    pFull->fovStepDir = 1;
                    pFull->uvCurr[ct] = pFull->uvMin[ct];
                    pFull->uvStepDir = 0;
                }
            }
        } else if (pFull->uvStepDir == 0) {
            for (ct = 0; ct < pFull->numLayers; ct++) {
                if (pFull->uvCurr[ct] < pFull->uvMax[ct]) {
                    if (time < pControl->timePhase) {
                        pFull->uvCurr[ct] = pFull->uvMin[ct] + pFull->uvStepUp[ct] * (time - pControl->timeAlpha);
                    } else {
                        pFull->uvCurr[ct] += pFull->uvStepUp[ct];
                    }
                } else {
                    pFull->uvCurr[ct] = pFull->uvMax[ct];
                    pFull->uvStepDir = 1;
                }
            }
        }

        if (pFull->fovStepDir == 1) {
            if (pFull->fovCurr > pFull->fovMin) {
                pFull->fovCurr -= pFull->fovStepDown;
                if (pFull->fovCurr < pFull->fovMin) {
                    pFull->fovCurr = pFull->fovMin;
                }
            }
        } else if (pFull->fovStepDir == 0) {
            if (pFull->fovCurr < pFull->fovMax) {
                pFull->fovCurr += pFull->fovStepUp;
                if (pFull->fovCurr > pFull->fovMax) {
                    pFull->fovCurr = pFull->fovMax;
                }
            }
        }
    }
}

/*
================
SoundbarrierRender

Draws the picture over itself, each layer a little larger
================
*/
void SoundbarrierRender(u32 cameraNum)
{
    sSoundbarrierClass *pSoundbarrierVars;
    sSoundbarrierFull *pFull;
    sSoundbarrierControl *pControl;
    sXSprite spr;
    u32 ct;

    pSoundbarrierVars = &gSoundbarrierVar;
    pFull = &pSoundbarrierVars->full[cameraNum];
    pControl = &pSoundbarrierVars->control[cameraNum];

    if (pControl->active) {
        XEnable(X_BLEND);
        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XDisable(X_FOG);
        XEnable(X_TEXTURE_PASS_0);
        XEnable(X_DEPTH_TEST);
        XEnable(X_CLIPPING);
        XDepthMask(false);
        XDisable(X_LIGHTING);
        XSetTexture(0, (sXTexture *) -1);
        XTexClamp(X_CLAMP_CLAMP);

        for (ct = 0; ct < pFull->numLayers; ct++) {
            if (cameraNum == 0 && gXG4CameraVar.numActive == 2) {
                f32 sizeOffset;

                sizeOffset = -pFull->size[ct].y;

                spr.pos[0].x = pFull->pos[ct].x + pFull->size[ct].x;
                spr.pos[0].y = pFull->pos[ct].y + sizeOffset + pFull->size[ct].y;
                spr.pos[0].z = pFull->pos[ct].z;
                spr.pos[1].x = pFull->pos[ct].x - pFull->size[ct].x;
                spr.pos[1].y = pFull->pos[ct].y + sizeOffset + pFull->size[ct].y;
                spr.pos[1].z = pFull->pos[ct].z;
                spr.pos[2].x = pFull->pos[ct].x - pFull->size[ct].x;
                spr.pos[2].y = pFull->pos[ct].y + sizeOffset - pFull->size[ct].y;
                spr.pos[2].z = pFull->pos[ct].z;
                spr.pos[3].x = pFull->pos[ct].x + pFull->size[ct].x;
                spr.pos[3].y = pFull->pos[ct].y + sizeOffset - pFull->size[ct].y;
                spr.pos[3].z = pFull->pos[ct].z;
            } else if (gXG4CameraVar.numActive == 2) {
                u32 sizeOffset;

                sizeOffset = pFull->size[ct].y;

                spr.pos[0].x = pFull->pos[ct].x + pFull->size[ct].x;
                spr.pos[0].y = pFull->pos[ct].y + sizeOffset + pFull->size[ct].y;
                spr.pos[0].z = pFull->pos[ct].z;
                spr.pos[1].x = pFull->pos[ct].x - pFull->size[ct].x;
                spr.pos[1].y = pFull->pos[ct].y + sizeOffset + pFull->size[ct].y;
                spr.pos[1].z = pFull->pos[ct].z;
                spr.pos[2].x = pFull->pos[ct].x - pFull->size[ct].x;
                spr.pos[2].y = pFull->pos[ct].y + sizeOffset - pFull->size[ct].y;
                spr.pos[2].z = pFull->pos[ct].z;
                spr.pos[3].x = pFull->pos[ct].x + pFull->size[ct].x;
                spr.pos[3].y = pFull->pos[ct].y + sizeOffset - pFull->size[ct].y;
                spr.pos[3].z = pFull->pos[ct].z;
            } else {
                spr.pos[0].x = pFull->pos[ct].x + pFull->size[ct].x;
                spr.pos[0].y = pFull->pos[ct].y + pFull->size[ct].y;
                spr.pos[0].z = pFull->pos[ct].z;
                spr.pos[1].x = pFull->pos[ct].x - pFull->size[ct].x;
                spr.pos[1].y = pFull->pos[ct].y + pFull->size[ct].y;
                spr.pos[1].z = pFull->pos[ct].z;
                spr.pos[2].x = pFull->pos[ct].x - pFull->size[ct].x;
                spr.pos[2].y = pFull->pos[ct].y - pFull->size[ct].y;
                spr.pos[2].z = pFull->pos[ct].z;
                spr.pos[3].x = pFull->pos[ct].x + pFull->size[ct].x;
                spr.pos[3].y = pFull->pos[ct].y - pFull->size[ct].y;
                spr.pos[3].z = pFull->pos[ct].z;
            }

            spr.texture[0].x = pFull->pos[ct].x + pFull->size[ct].x * pFull->uvCurr[ct];
            spr.texture[0].y = pFull->pos[ct].y + pFull->size[ct].y * pFull->uvCurr[ct];
            spr.texture[1].x = pFull->pos[ct].x - pFull->size[ct].x * pFull->uvCurr[ct];
            spr.texture[1].y = pFull->pos[ct].y + pFull->size[ct].y * pFull->uvCurr[ct];
            spr.texture[2].x = pFull->pos[ct].x - pFull->size[ct].x * pFull->uvCurr[ct];
            spr.texture[2].y = pFull->pos[ct].y - pFull->size[ct].y * pFull->uvCurr[ct];
            spr.texture[3].x = pFull->pos[ct].x + pFull->size[ct].x * pFull->uvCurr[ct];
            spr.texture[3].y = pFull->pos[ct].y - pFull->size[ct].y * pFull->uvCurr[ct];

            spr.r = pFull->RGBA[ct].x;
            spr.g = pFull->RGBA[ct].y;
            spr.b = pFull->RGBA[ct].z;
            spr.a = pFull->RGBA[ct].w;

            XSprite(&spr);
        }
    }
}

/*
================
SoundbarrierStripInit

Prepares the effect of the boost strip
================
*/
void SoundbarrierStripInit(u32 numScreens)
{
    u32 ct;
    sSoundbarrierStrip *pStrip;
    sXG4Camera *pCamera;

    for (ct = 0; ct < numScreens; ct++) {
        pStrip = &gSoundbarrierVar.strip[ct];
        pCamera = &gXG4CameraVar.XG4Camera[ct];

        XG4CameraSetFOV(ct, gXG4CameraVar.fovDefault);

        if (numScreens == 2) {
            if (ct == 0) {
                pCamera->bikeCamOffset.z = gXG4CameraVar.offsets2Player[gXG4CameraVar.defaultMode[2] * 2].z;
                pStrip->offsetCurr = -gXG4CameraVar.offsets2Player[gXG4CameraVar.defaultMode[2] * 2].z;
            } else {
                pCamera->bikeCamOffset.z = gXG4CameraVar.offsets2Player[gXG4CameraVar.defaultMode[ct] * 2].z;
                pStrip->offsetCurr = -gXG4CameraVar.offsets2Player[gXG4CameraVar.defaultMode[ct] * 2].z;
            }
        } else {
            if (ct == 0 && numScreens > 2) {
                pCamera->bikeCamOffset.z = gXG4CameraVar.offsets[gXG4CameraVar.defaultMode[2] * 2].z;
                pStrip->offsetCurr = -gXG4CameraVar.offsets[gXG4CameraVar.defaultMode[2] * 2].z;
            } else {
                pCamera->bikeCamOffset.z = gXG4CameraVar.offsets[gXG4CameraVar.defaultMode[ct] * 2].z;
                pStrip->offsetCurr = -gXG4CameraVar.offsets[gXG4CameraVar.defaultMode[ct] * 2].z;
            }
        }

        pStrip->active = FALSE;
        pStrip->mode = 0;
        pStrip->fovCurr = gXG4CameraVar.fovDefault;
        pStrip->fovMax = gXG4CameraVar.fovDefault;
        pStrip->fovMin = gXG4CameraVar.fovDefault - 10.0f;
        pStrip->fovStepDir = 1;
        pStrip->fovStepDown = 0.1f;
        pStrip->fovStepUp = 0.1f;

        pStrip->offsetMax = -pCamera->bikeCamOffset.z + 6.06f;
        pStrip->offsetMin = -pCamera->bikeCamOffset.z;
        pStrip->offsetStepDir = 0;
        pStrip->offsetStepDown = 0.1f;
        pStrip->offsetStepUp = 0.1f;
    }
}

/*
================
SoundbarrierStripStart

Starts it: the view gets wider, and the camera moves closer
================
*/
s32 SoundbarrierStripStart(u32 playerNum, u32 time)
{
    sSoundbarrierStrip *pStrip;
    sXG4Camera *pCamera;
    f32 stepUp;
    f32 stepDn;

    pStrip = &gSoundbarrierVar.strip[playerNum];
    pCamera = &gXG4CameraVar.XG4Camera[playerNum];

    if (!gSoundbarrierVar.enable[playerNum]) {
        return 0;
    }

    if (pStrip->mode == 1) {
        return 1;
    }

    if (pStrip->mode == 0) {
        if (gXG4CameraVar.numActive == 2) {
            pStrip->offsetCurr = -gXG4CameraVar.offsets2Player[pCamera->cameraMode * 2].z;
        } else {
            pStrip->offsetCurr = -gXG4CameraVar.offsets[pCamera->cameraMode * 2].z;
        }
        pStrip->fovCurr = gXG4CameraVar.fovDefault;
    }

    pStrip->rampScaleStep = 0.02f;

    pStrip->fovMax = gXG4CameraVar.fovDefault + 35.0f;
    pStrip->fovMin = gXG4CameraVar.fovDefault;
    pStrip->fovStepDir = 0;
    pStrip->fovStepDown = 0.12f;
    pStrip->fovStepUp = 1.4f;

    // the offset takes as many steps as the field of view
    stepUp = (pStrip->fovMax - pStrip->fovMin) / pStrip->fovStepUp;
    stepDn = (pStrip->fovMax - pStrip->fovMin) / pStrip->fovStepDown;

    if (gXG4CameraVar.numActive == 2) {
        pStrip->offsetMax = -gXG4CameraVar.offsets2Player[pCamera->cameraMode * 2].z;
    } else {
        pStrip->offsetMax = -gXG4CameraVar.offsets[pCamera->cameraMode * 2].z;
    }
    pStrip->offsetMin = pStrip->offsetMax - 2.4f;
    pStrip->offsetSlow = pStrip->offsetMin + 0.8f;
    pStrip->offsetStepDir = 1;
    pStrip->offsetStepDown = (pStrip->offsetMax - pStrip->offsetMin) / stepUp;
    pStrip->offsetStepUp = (pStrip->offsetMax - pStrip->offsetMin) / stepDn;

    pStrip->active = TRUE;
    pStrip->mode = 1;
    pStrip->rampScale = pStrip->rampScaleStep;

    return 1;
}

/*
================
SoundbarrierStripStop

Ends it: both go back slowly
================
*/
s32 SoundbarrierStripStop(u32 playerNum, u32 time)
{
    sSoundbarrierStrip *pStrip;

    pStrip = &gSoundbarrierVar.strip[playerNum];

    if (!pStrip->active) {
        return 0;
    }

    if (pStrip->mode != 2) {
        pStrip->mode = 2;
        pStrip->rampScale = 2.0f;
        pStrip->fovStepDir = 1;
        pStrip->offsetStepDir = 0;
    }

    return 0;
}

/*
================
SoundbarrierStripControl

Goes on with it
================
*/
void SoundbarrierStripControl(u32 playerNum, u32 time)
{
    sSoundbarrierStrip *pStrip;
    sXG4Camera *pCamera;
    u32 finished;

    pStrip = &gSoundbarrierVar.strip[playerNum];
    pCamera = &gXG4CameraVar.XG4Camera[playerNum];
    finished = FALSE;

    if (pStrip->active) {
        if (pStrip->fovStepDir == 1) {
            if (pStrip->fovCurr > pStrip->fovMin) {
                pStrip->fovCurr -= pStrip->fovStepDown * pStrip->rampScale;
                if (pStrip->fovCurr < pStrip->fovMin) {
                    pStrip->fovCurr = pStrip->fovMin;
                    finished = TRUE;
                }
            }
        } else if (pStrip->fovStepDir == 0) {
            if (pStrip->fovCurr < pStrip->fovMax) {
                pStrip->fovCurr += pStrip->fovStepUp * pStrip->rampScale;
                if (pStrip->fovCurr > pStrip->fovMax) {
                    pStrip->fovCurr = pStrip->fovMax;
                }
            }
        }

        if (pStrip->offsetStepDir == 1) {
            if (pStrip->offsetCurr > pStrip->offsetMin) {
                pStrip->offsetCurr -= pStrip->offsetStepDown * pStrip->rampScale;
                if (pStrip->offsetCurr < pStrip->offsetMin) {
                    pStrip->offsetCurr = pStrip->offsetMin;
                }
            }
        } else if (pStrip->offsetStepDir == 0) {
            if (pStrip->offsetCurr < pStrip->offsetMax) {
                pStrip->offsetCurr += pStrip->offsetStepUp * pStrip->rampScale;
                if (pStrip->offsetCurr > pStrip->offsetMax) {
                    pStrip->offsetCurr = pStrip->offsetMax;
                    finished = TRUE;
                }
            }
        }

        // faster at first, and slower near the end
        if (pStrip->mode == 1) {
            if (pStrip->offsetCurr > pStrip->offsetSlow) {
                if (pStrip->rampScale < 1.0f) {
                    pStrip->rampScale += pStrip->rampScaleStep;
                    if (pStrip->rampScale > 1.0f) {
                        pStrip->rampScale = 1.0f;
                    }
                }
            } else {
                if (pStrip->rampScale > 0.15f) {
                    pStrip->rampScale -= pStrip->rampScaleStep * 2.0f;
                    if (pStrip->rampScale < 0.15f) {
                        pStrip->rampScale = 0.15f;
                    }
                }
            }
        }

        if (pStrip->mode == 2) {
            if (pStrip->rampScale > 0.5f) {
                pStrip->rampScale -= pStrip->rampScaleStep;
                if (pStrip->rampScale <= 0.5f) {
                    pStrip->rampScale = 0.5f;
                }
            }

            if (finished) {
                pStrip->mode = 0;
                pStrip->active = FALSE;

                if (gXG4CameraVar.numActive == 2) {
                    pStrip->offsetCurr = -gXG4CameraVar.offsets2Player[pCamera->cameraMode * 2].z;
                } else {
                    pStrip->offsetCurr = -gXG4CameraVar.offsets[pCamera->cameraMode * 2].z;
                }
                pStrip->fovCurr = gXG4CameraVar.fovDefault;
                XG4CameraSetFOV(playerNum, pStrip->fovCurr);
            }
        }
    }
}

/*
================
SoundbarrierBoostInit

Prepares the effect of the boost
================
*/
void SoundbarrierBoostInit(u32 numScreens)
{
    u32 ct;
    sSoundbarrierBoost *pBoost;

    for (ct = 0; ct < numScreens; ct++) {
        pBoost = &gSoundbarrierVar.boost[ct];
        pBoost->active = FALSE;
        pBoost->mode = 0;
        pBoost->fovCurr = 0.0f;
        pBoost->offsetCurr = 0.0f;
        pBoost->fovDiff = -7.0f;
        pBoost->offsetDiff = 2.4f;
    }
}

/*
================
SoundbarrierBoostControl

Sets it. amount is how much of the boost is on
================
*/
void SoundbarrierBoostControl(u32 playerNum, f32 amount, u32 time)
{
    sSoundbarrierBoost *pBoost;

    pBoost = &gSoundbarrierVar.boost[playerNum];

    if (gSoundbarrierVar.enable[playerNum]) {
        pBoost->fovCurr = pBoost->fovDiff * amount;
        pBoost->offsetCurr = pBoost->offsetDiff * amount;
    }
}
