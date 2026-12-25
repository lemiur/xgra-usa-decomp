// logitech_ps2.c -- Logitech's USB steering wheels: finds them, reads them and plays the force feedback (PS2)

#include "common.h"
#include "input.h"

static bool LogitechStopDeviceEffects(int devNo, bool bDelete);
static bool LogitechDeviceDetect(void);
static bool LogitechInitDevice(sLGDevice *pLGDevice);
static bool LogitechUpdateEffects(void);
static bool PlaySpringForce(sLGDevice *pLGDevice, int magnitude, int offset);
static bool PlayConstantForce(sLGDevice *pLGDevice, int magnitude, int direction, int time);
static bool PlaySquareForce(sLGDevice *pLGDevice, int magnitude, int direction, int time, int period);

static sLGDevice lgDevice[2];
static bool bLGSupport;

/*
================
_lgDevSetForceEffect

Makes an effect, or changes the one that is there
================
*/
static int _lgDevSetForceEffect(int device, int *effectid, struct lgDevForceEffect *forceeffect)
{
    if (*effectid == LG_NEW_EFFECTID) {
        return lgDevDownloadForceEffect(device, effectid, forceeffect);
    } else {
        return lgDevUpdateForceEffect(*effectid, forceeffect);
    }
}

/*
================
_lgDevStartForceEffect

Starts an effect
================
*/
static int _lgDevStartForceEffect(int device, int effectid)
{
    return lgDevStartForceEffect(effectid);
}

/*
================
_lgDevStopForceEffect

Stops an effect
================
*/
static int _lgDevStopForceEffect(int device, int effectid)
{
    return lgDevStopForceEffect(effectid);
}

/*
================
_lgDevDestroyForceEffect

Deletes an effect
================
*/
static int _lgDevDestroyForceEffect(int device, int effectid)
{
    return lgDevDestroyForceEffect(effectid);
}

/*
================
_lgDevASync

Waits for the library, or asks whether it is ready
================
*/
static int _lgDevASync(int mode)
{
    return lgDevASync(mode, NULL);
}

/*
================
LogitechSupportInit

Starts the library if its module is there
================
*/
bool LogitechSupportInit(void)
{
    if (sceSifSearchModuleByName("LgDev_tb_rb_Driver") >= 0) {
        lgDevInit();
        bLGSupport = true;
        memset(lgDevice, 0, sizeof(lgDevice));
        lgDevice[0].handle = -1;
        lgDevice[1].handle = -1;
        return true;
    }

    bLGSupport = false;

    return false;
}

/*
================
LogitechSupportTerm

Closes all devices
================
*/
bool LogitechSupportTerm(void)
{
    int devNo;

    for (devNo = 0; devNo < 2; devNo++) {
        if (lgDevice[devNo].handle != -1) {
            LogitechStopDeviceEffects(devNo, true);
            lgDevClose(lgDevice[devNo].handle);
        }
        memset(&lgDevice[devNo], 0, sizeof(lgDevice[devNo]));
        lgDevice[devNo].handle = -1;
    }
    bLGSupport = false;

    return true;
}

/*
================
LogitechUpdateState

Reads the devices. They are the pads 2 and 3. type is 0x11 or 0x12 for a wheel, and 0x21 or 0x22 for a joystick
================
*/
bool LogitechUpdateState(void)
{
    static const u8 lgPs2ButtonOrder[10] = {
        PAD_CROSS, PAD_SQUARE, PAD_CIRCLE, PAD_TRIANGLE, PAD_START, PAD_SELECT, PAD_L1, PAD_R1, PAD_L2, PAD_R2
    };
    static u8 lgJoyButtonOrder[7] = {
        PAD_CROSS, PAD_SQUARE, PAD_CIRCLE, PAD_TRIANGLE, PAD_FIRE_5, PAD_FIRE_6, PAD_L1
    };
    static u8 lgGTButtonOrder[8] = {
        PAD_L3, PAD_R3, PAD_L1, PAD_R1, PAD_L2, PAD_R2, PAD_START, PAD_SELECT
    };
    lgDevPosition *pLGPad;
    sInputPadState *pPad;
    eInputPadButton index;
    int devNo;
    int result;
    unsigned int pressedBits;
    unsigned char pov;
    int i;
    int x;
    int y;

    if (bLGSupport == false) {
        return true;
    }
    LogitechDeviceDetect();

    for (devNo = 0; devNo < 2; devNo++) {
        pPad = &gInputPad[devNo + 2];

        pLGPad = &lgDevice[devNo].data;

        result = -1;
        if (lgDevice[devNo].type == 0x11 || lgDevice[devNo].type == 0x12 || lgDevice[devNo].type == 0x21
                || lgDevice[devNo].type == 0x22) {
            result = lgDevRead(lgDevice[devNo].handle, 1, pLGPad);
        }

        if (result == LG_SUCCESS && pLGPad->Status != 255) {
            pPad->caps = 0x23;
            if (lgDevice[devNo].type == 0x11) {
                pPad->caps |= 0x40;
            } else if (lgDevice[devNo].type == 0x12) {
                pPad->caps |= 0xC0;
            } else if (lgDevice[devNo].type == 0x21) {
                pPad->caps |= 0x100;
            } else if (lgDevice[devNo].type == 0x22) {
                pPad->caps |= 0x300;
            }

            pov = pLGPad->POV0;
            if (pov != 255) {
                if (pov < 2 || pov >= 7) {
                    pPad->buttonState[PAD_DPAD_UP] = 1;
                }
                if (pov >= 3 && pov < 6) {
                    pPad->buttonState[PAD_DPAD_DOWN] = 1;
                }
                if (pov && pov < 4) {
                    pPad->buttonState[PAD_DPAD_RIGHT] = 1;
                }
                if (pov >= 5 && pov < 8) {
                    pPad->buttonState[PAD_DPAD_LEFT] = 1;
                }
            }

            x = pLGPad->X1 - 127;
            y = 128 - pLGPad->Y1;
            if (x > 0) {
                x--;
            }
            if (y > 0) {
                y--;
            }
            pPad->stick[0][0] = x;

            if (x < -80) {
                pPad->buttonState[PAD_STICK1_LEFT] = 1;
            } else if (x >= 81) {
                pPad->buttonState[PAD_STICK1_RIGHT] = 1;
            }
            pPad->stick[0][1] = y;
            if (y < -80) {
                pPad->buttonState[PAD_STICK1_DOWN] = 1;
            } else if (y >= 81) {
                pPad->buttonState[PAD_STICK1_UP] = 1;
            }

            pressedBits = pLGPad->Buttons;
            for (i = 0; i < sizeof(lgPs2ButtonOrder); i++) {
                index = lgPs2ButtonOrder[i];
                if ((pressedBits >> (i + 16)) & 1) {
                    pPad->buttonState[index] = 1;
                }
            }
            if (pPad->caps & 0x40) {
                x = pLGPad->Brake - 127;
                y = pLGPad->Accelerator - 127;
                if (x > 0) {
                    x--;
                }
                if (y > 0) {
                    y--;
                }
                pPad->stick[1][0] = x;
                pPad->stick[1][1] = y;

                for (i = 0; i < sizeof(lgGTButtonOrder); i++) {
                    index = lgGTButtonOrder[i];
                    if ((pressedBits >> i) & 1) {
                        pPad->buttonState[index] = 1;
                    }
                }
            } else {
                if (pPad->caps & 0x100) {
                    x = pLGPad->Twist - 127;
                    y = pLGPad->Throttle - 127;
                    if (x > 0) {
                        x--;
                    }
                    if (y > 0) {
                        y--;
                    }
                    pPad->stick[1][0] = x;
                    pPad->stick[1][1] = y;

                    for (i = 0; i < sizeof(lgJoyButtonOrder); i++) {
                        index = lgJoyButtonOrder[i];
                        if ((pressedBits >> i) & 1) {
                            pPad->buttonState[index] = 1;
                        }
                    }
                }
            }
            continue;
        }

        pPad->caps = 0;
    }

    LogitechUpdateEffects();

    return true;
}

/*
================
LogitechStopAllEffects

Stops the effects of all devices
================
*/
bool LogitechStopAllEffects(void)
{
    int devNo;

    if (bLGSupport == false) {
        return false;
    }
    for (devNo = 0; devNo < 2; devNo++) {
        LogitechStopDeviceEffects(devNo, false);
    }

    return true;
}

/*
================
LogitechStopDeviceEffects

Stops the effects of a device, and deletes them with bDelete
================
*/
static bool LogitechStopDeviceEffects(int devNo, bool bDelete)
{
    if (lgDevice[devNo].ffConstantId) {
        _lgDevStopForceEffect(lgDevice[devNo].handle, lgDevice[devNo].ffConstantId);
    }
    if (lgDevice[devNo].ffSquareId) {
        _lgDevStopForceEffect(lgDevice[devNo].handle, lgDevice[devNo].ffSquareId);
    }

    if (bDelete) {
        if (lgDevice[devNo].ffSpringId) {
            _lgDevStopForceEffect(lgDevice[devNo].handle, lgDevice[devNo].ffSpringId);
        }

        // BUG: the spring goes twice and the constant force never
        if (lgDevice[devNo].ffSpringId) {
            _lgDevDestroyForceEffect(lgDevice[devNo].handle, lgDevice[devNo].ffSpringId);
        }
        if (lgDevice[devNo].ffSpringId) {
            _lgDevDestroyForceEffect(lgDevice[devNo].handle, lgDevice[devNo].ffSpringId);
        }
        if (lgDevice[devNo].ffSquareId) {
            _lgDevDestroyForceEffect(lgDevice[devNo].handle, lgDevice[devNo].ffSquareId);
        }

        lgDevice[devNo].ffSpringId = LG_NEW_EFFECTID;
        lgDevice[devNo].ffConstantId = LG_NEW_EFFECTID;
        lgDevice[devNo].ffSquareId = LG_NEW_EFFECTID;
    }

    return true;
}

/*
================
GetUSBPortId

A number for the place where a device is plugged in
================
*/
static u32 GetUSBPortId(unsigned char *Topology)
{
    unsigned int dn = 0;
    int i;

    for (i = 0; i < 8; i++) {
        dn <<= 4;
        dn |= Topology[7 - i] & 0xF;
    }
    return dn;
}

/*
================
LogitechDeviceDetect

Looks for new devices, and for those that are gone. It asks in one frame, and takes the answer in a later one
================
*/
static bool LogitechDeviceDetect(void)
{
    static bool bAsyncEnumHintInProgress;
    static int enumHint;
    lgDevDeviceDesc desc;
    int devNo;
    int result;
    u32 portId;
    int i;

    if (bAsyncEnumHintInProgress && !_lgDevASync(LGASYNC_MODE_NOWAIT)) {
        if (enumHint == 1) {
            for (devNo = 0; devNo < 2; devNo++) {
                lgDevice[devNo].type = 0;
            }

            for (i = 0; i < 2; i++) {
                result = lgDevEnumerate(i, &desc);
                if (result) {
                    break;
                }

                portId = GetUSBPortId(desc.Topology);

                // the slot this port had before, then the one it should have, then a free one
                if (portId == lgDevice[0].portId) {
                    devNo = 0;
                } else if (portId == lgDevice[1].portId) {
                    devNo = 1;
                } else if (lgDevice[portId & 2 ? 0 : 1].portId == 0) {
                    devNo = portId & 2 ? 0 : 1;
                } else if (lgDevice[0].portId == 0) {
                    devNo = 0;
                } else if (lgDevice[1].portId == 0) {
                    devNo = 1;
                }

                lgDevice[devNo].type = desc.DevClass;
                lgDevice[devNo].portId = portId;

                if (lgDevice[devNo].handle != -1 && desc.ExistingHandle == lgDevice[devNo].handle) {
                    continue;
                }
                if (lgDevice[devNo].handle != -1) {
                    LogitechStopDeviceEffects(devNo, true);
                    result = lgDevClose(lgDevice[devNo].handle);
                    lgDevice[devNo].handle = -1;
                }

                result = lgDevOpen(i, &lgDevice[devNo].handle);
                if (result == LGERR_DEVICE_LOST) {
                    lgDevice[devNo].type = 0;
                } else {
                    LogitechInitDevice(&lgDevice[devNo]);
                }
            }

            for (devNo = 0; devNo < 2; devNo++) {
                if (lgDevice[devNo].type == 0) {
                    if (lgDevice[devNo].handle != -1) {
                        result = lgDevClose(lgDevice[devNo].handle);
                    }
                    memset(&lgDevice[devNo], 0, sizeof(lgDevice[devNo]));
                    lgDevice[devNo].handle = -1;
                }
            }
        }
        bAsyncEnumHintInProgress = false;
    } else if (bAsyncEnumHintInProgress == false) {
        _lgDevASync(0);
        result = lgDevAEnumHint(&enumHint);
        bAsyncEnumHintInProgress = true;
    }

    return true;
}

/*
================
LogitechInitDevice

Sets a new device up, with a spring that keeps the wheel in the middle
================
*/
static bool LogitechInitDevice(sLGDevice *pLGDevice)
{
    lgDevSetDeviceProperty(pLGDevice->handle, 2, NULL);
    lgDevSetDeviceProperty(pLGDevice->handle, 3, (void *) 0xFF);

    PlaySpringForce(pLGDevice, 200, 0);

    return true;
}

/*
================
PadEffectAbrasion

The wheel shakes a little. For all of these, playtime is 1 when the effect begins and then counts the milliseconds
================
*/
static void PadEffectAbrasion(sLGDevice *pLGDev, sInputPadEffectInfo *pEffect, int time)
{
    int direction;
    int intensity;

    if (pEffect->playtime == 1) {
        direction = 90;
        intensity = ((unsigned int) pEffect->intensity / 5) & 0xFF;
        if (abs(time - pLGDev->abrasionStartTime) > 120) {
            PlaySquareForce(pLGDev, intensity, direction, 250, 30);
            pLGDev->abrasionStartTime = time;
        }
    }
}

/*
================
PadEffectScrape

The wheel shakes
================
*/
static void PadEffectScrape(sLGDevice *pLGDev, sInputPadEffectInfo *pEffect, int time)
{
    int direction;
    int intensity;

    if (pEffect->playtime == 1) {
        direction = 90;
        intensity = pEffect->intensity / 2;
        if (abs(time - pLGDev->scrapeStartTime) > 120) {
            PlaySquareForce(pLGDev, intensity, direction, 250, 30);
            pLGDev->scrapeStartTime = time;
        }
    }
}

/*
================
PadEffectImpact

A push to one side
================
*/
static void PadEffectImpact(sLGDevice *pLGDev, sInputPadEffectInfo *pEffect, int time)
{
    int direction;
    int intensity;

    if (pEffect->playtime == 1) {
        if (pEffect->direction < 0) {
            direction = 270;
        } else {
            direction = 90;
        }
        if (abs(pEffect->direction) < 20) {
            intensity = pEffect->intensity / 2;
        } else {
            intensity = pEffect->intensity;
        }
        PlayConstantForce(pLGDev, intensity, direction, 100);
    }
}

/*
================
PadEffectCollision

Three pushes, each to the other side, and the wheel shakes
================
*/
static void PadEffectCollision(sLGDevice *pLGDev, sInputPadEffectInfo *pEffect, int time)
{
    if (pEffect->playtime == 1) {
        if (abs(time - pLGDev->collsionStartTime) > 120) {
            pLGDev->collsionState = 0;
            if (pEffect->direction < 0) {
                pLGDev->collsionDirection = 270;
            } else {
                pLGDev->collsionDirection = 90;
            }
            PlaySquareForce(pLGDev, pEffect->intensity * 3 / 4, pLGDev->collsionDirection, 500, 30);
            pLGDev->collsionStartTime = time;
            PlayConstantForce(pLGDev, pEffect->intensity, pLGDev->collsionDirection, 200);
        }
    } else if (pLGDev->collsionState == 0 && pEffect->playtime > 250) {
        // push the other way
        if (pLGDev->collsionDirection == 90) {
            pLGDev->collsionDirection = 270;
        } else {
            pLGDev->collsionDirection = 90;
        }
        PlayConstantForce(pLGDev, pEffect->intensity, pLGDev->collsionDirection, 200);
        pLGDev->collsionState = 1;
    } else if (pLGDev->collsionState == 1 && pEffect->playtime > 500) {
        if (pLGDev->collsionDirection == 90) {
            pLGDev->collsionDirection = 270;
        } else {
            pLGDev->collsionDirection = 90;
        }
        PlayConstantForce(pLGDev, pEffect->intensity * 3 / 4, pLGDev->collsionDirection, 200);
        PlaySquareForce(pLGDev, pEffect->intensity / 2, pLGDev->collsionDirection, 500, 40);
        pLGDev->collsionState = 2;
    }
}

/*
================
PadEffectFiring1

The wheel shakes slowly
================
*/
static void PadEffectFiring1(sLGDevice *pLGDev, sInputPadEffectInfo *pEffect, int time)
{
    int direction;
    int intensity;

    if (pEffect->playtime == 1) {
        direction = 90;
        intensity = ((unsigned int) pEffect->intensity / 3) & 0xFF;
        if (abs(time - pLGDev->firingStartTime) > 120) {
            PlaySquareForce(pLGDev, intensity, direction, 250, 100);
            pLGDev->firingStartTime = time;
        }
    }
}

/*
================
PadEffectNoCenter

The spring is off for a second
================
*/
static void PadEffectNoCenter(sLGDevice *pLGDev, sInputPadEffectInfo *pEffect, int time)
{
    int padNo = pLGDev == lgDevice ? 2 : 3;

    if (pEffect->playtime == 1) {
        pLGDev->centeringStopped = true;
        PlaySpringForce(pLGDev, 0, 0);
    } else if (pLGDev->centeringStopped && (pEffect->playtime == 0 || pEffect->playtime > 1000)) {
        PlaySpringForce(pLGDev, gInputPadEx[padNo].centeringForce, 0);
        pLGDev->centeringOldForce = gInputPadEx[padNo].centeringForce;
        pLGDev->centeringStopped = false;
    } else if (pLGDev->centeringOldForce != gInputPadEx[padNo].centeringForce) {
        PlaySpringForce(pLGDev, gInputPadEx[padNo].centeringForce, 0);
        pLGDev->centeringOldForce = gInputPadEx[padNo].centeringForce;
    }
}

/*
================
PadEffectOffsetCenter

The spring pulls to one side for a second
================
*/
static void PadEffectOffsetCenter(sLGDevice *pLGDev, sInputPadEffectInfo *pEffect, int time)
{
    u32 padNo = pLGDev == lgDevice ? 2 : 3;

    if (pEffect->playtime == 1) {
        PlaySpringForce(pLGDev, (gInputPadEx[padNo].centeringForce * pEffect->intensity) >> 8, pEffect->direction);
        pLGDev->centeringOldForce = gInputPadEx[padNo].centeringForce;
    } else if (pEffect->playtime > 1000) {
        PlaySpringForce(pLGDev, gInputPadEx[padNo].centeringForce, 0);
        pLGDev->centeringOldForce = gInputPadEx[padNo].centeringForce;
    }
}

static struct { eInputPadEffect effect; void (*func)(); } EffectList[] = {
    { PAD_EFFECT_ABRASION, PadEffectAbrasion },
    { PAD_EFFECT_SCRAPE, PadEffectScrape },
    { PAD_EFFECT_FIRING1, PadEffectFiring1 },
    { PAD_EFFECT_NOCENTERING, PadEffectNoCenter },
    { PAD_EFFECT_OFFSETCENTER, PadEffectOffsetCenter },
    { PAD_EFFECT_IMPACT, PadEffectImpact },
    { PAD_EFFECT_COLLISION, PadEffectCollision }
};

/*
================
LogitechUpdateEffects

Goes on with the effects of all devices
================
*/
static bool LogitechUpdateEffects(void)
{
    sInputPadStateEx *pPadEx;
    sLGDevice *pLGDev;
    int time;
    int devNo;
    int i;

    time = gInputPadVar.lastUpdateTimeMS;

    for (devNo = 0; devNo < 2; devNo++) {
        pLGDev = &lgDevice[devNo];
        pPadEx = &gInputPadEx[devNo + 2];

        if (pLGDev->type == 0) {
            continue;
        }

        if (pPadEx->bRumble) {
            for (i = 0; i < 7; i++) {
                EffectList[i].func(pLGDev, &pPadEx->effectState[EffectList[i].effect], time);
            }
        } else {
            LogitechStopDeviceEffects(devNo, false);
        }
    }

    return true;
}

/*
================
PlaySpringForce

Starts a spring that pulls the wheel to offset, until it is changed
================
*/
static bool PlaySpringForce(sLGDevice *pLGDevice, int magnitude, int offset)
{
    lgDevForceEffect forceeffect;

    forceeffect.Type = 7;
    forceeffect.Duration = 0xFFFFFFFF;
    forceeffect.StartDelay = 0;
    forceeffect.p.condition[0].Offset = offset;
    forceeffect.p.condition[0].Deadband = 5;
    forceeffect.p.condition[0].SaturationNeg = magnitude;
    forceeffect.p.condition[0].SaturationPos = forceeffect.p.condition[0].SaturationNeg;
    forceeffect.p.condition[0].CoefficientNeg = 255;
    forceeffect.p.condition[0].CoefficientPos = forceeffect.p.condition[0].CoefficientNeg;
    forceeffect.p.condition[1] = forceeffect.p.condition[0];

    _lgDevSetForceEffect(pLGDevice->handle, &pLGDevice->ffSpringId, &forceeffect);
    _lgDevStartForceEffect(pLGDevice->handle, pLGDevice->ffSpringId);

    return true;
}

/*
================
PlayConstantForce

Starts a push
================
*/
static bool PlayConstantForce(sLGDevice *pLGDevice, int magnitude, int direction, int time)
{
    lgDevForceEffect forceeffect;

    forceeffect.Type = 0;
    forceeffect.Duration = time;
    forceeffect.StartDelay = 0;
    forceeffect.p.constant.Magnitude = magnitude;
    forceeffect.p.constant.Direction = direction;
    forceeffect.p.constant.envelope.AttackTime = 0;
    forceeffect.p.constant.envelope.AttackLevel = 0;
    forceeffect.p.constant.envelope.FadeTime = 70;
    forceeffect.p.constant.envelope.FadeLevel = 0;

    _lgDevSetForceEffect(pLGDevice->handle, &pLGDevice->ffConstantId, &forceeffect);
    _lgDevStartForceEffect(pLGDevice->handle, pLGDevice->ffConstantId);

    return true;
}

/*
================
PlaySquareForce

Starts a push to and fro. period is the time of both
================
*/
static bool PlaySquareForce(sLGDevice *pLGDevice, int magnitude, int direction, int time, int period)
{
    lgDevForceEffect forceeffect;

    forceeffect.Type = 3;
    forceeffect.Duration = time;
    forceeffect.StartDelay = 0;
    forceeffect.p.periodic.Magnitude = magnitude;
    forceeffect.p.periodic.Direction = direction;
    forceeffect.p.periodic.Period = period;
    forceeffect.p.periodic.Phase = 0;
    forceeffect.p.periodic.Offset = 0;
    forceeffect.p.periodic.envelope.AttackTime = 0;
    forceeffect.p.periodic.envelope.AttackLevel = 0;
    forceeffect.p.periodic.envelope.FadeTime = 400;
    forceeffect.p.periodic.envelope.FadeLevel = 0;

    _lgDevSetForceEffect(pLGDevice->handle, &pLGDevice->ffSquareId, &forceeffect);
    _lgDevStartForceEffect(pLGDevice->handle, pLGDevice->ffSquareId);

    return true;
}
