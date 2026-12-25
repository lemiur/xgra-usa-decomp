// inputpad_ps2.c -- the pads: reads sticks and buttons and drives the vibration motors (PS2)

#include "common.h"
#include "input.h"

static void PS2UpdateRumbleEffects(void);
static bool InputPadStateMachine(int pad);
static int RequestAnalogueMode(int pad, int slot);
static int RequestRumbleMode(int pad, int slot);
static int RequestPressureMode(int pad, int slot);

static u8 gPadActAlign[6] = { 0, 1, 255, 255, 255, 255 };
static sRumbleInfo gPadRumble[2];
static u32 gPadCaps[2];
static int gPadState[2];
static u8 gPadActBuffer[2][6];
static u_long128 gPadDmaBuffer1[16];
static u_long128 gPadDmaBuffer2[16];
static sPs2PadData gPadPs2Data[2];

/*
================
InputPadInit2

Opens the two ports, and starts the USB devices
================
*/
bool InputPadInit2(void)
{
    memset(gPadActBuffer, 0, sizeof(gPadActBuffer));

    scePadInit(0);

    scePadPortOpen(0, 0, gPadDmaBuffer1);

    scePadPortOpen(1, 0, gPadDmaBuffer2);

    LogitechSupportInit();

    return true;
}

/*
================
InputPadTerm2

Closes them
================
*/
bool InputPadTerm2(void)
{
    LogitechSupportTerm();

    scePadPortClose(0, 0);
    scePadPortClose(1, 0);
    scePadEnd();

    return true;
}

/*
================
Scale127

Scales a value of a stick by scale256 / 256, and keeps it between -127 and 127
================
*/
static inline s8 Scale127(int value, int scale256)
{
    value = value * scale256 / 256;

    if (value > 127) {
        return 127;
    }
    if (value < -127) {
        return -127;
    }
    return value;
}

/*
================
InputPadUpdateState2

Reads the pads. The bits of caps are 1 a pad, 2 its sticks, 8 the pressure of its buttons and 0x10 its motors
================
*/
bool InputPadUpdateState2(void)
{
    static const u8 ps2ButtonOrder[16] = {
        PAD_SELECT, PAD_L3, PAD_R3, PAD_START, PAD_DPAD_UP, PAD_DPAD_RIGHT, PAD_DPAD_DOWN, PAD_DPAD_LEFT, PAD_L2,
        PAD_R2, PAD_L1, PAD_R1, PAD_TRIANGLE, PAD_CIRCLE, PAD_CROSS, PAD_SQUARE
    };
    static const u8 ps2PressureOrder[12] = {
        PAD_DPAD_RIGHT, PAD_DPAD_LEFT, PAD_DPAD_UP, PAD_DPAD_DOWN, PAD_TRIANGLE, PAD_CIRCLE, PAD_CROSS, PAD_SQUARE,
        PAD_L1, PAD_R1, PAD_L2, PAD_R2
    };
    u16 pressedBits;
    sPs2PadData *pPs2Pad;
    sInputPadState *pOurPad;
    int padNo;
    int result;
    int i;
    int index;
    int pressure;
    int x;
    int y;

    for (padNo = 0; padNo < 2; padNo++) {
        pOurPad = &gInputPad[padNo];
        pPs2Pad = &gPadPs2Data[padNo];

        result = InputPadStateMachine(padNo);

        if (result == 0) {
            pOurPad->caps = 0;
        } else {
            pOurPad->caps = gPadCaps[padNo];

            result = scePadRead(padNo, 0, (unsigned char *) pPs2Pad);
            if (result == 0) {
                memset(pPs2Pad, 0, 4);
                pPs2Pad->releasedButtons = -1;
            }

            pressedBits = ~pPs2Pad->releasedButtons;

            for (i = 0; i < 16; i++) {
                index = ps2ButtonOrder[i];
                if ((pressedBits >> i) & 1) {
                    pOurPad->buttonState[index] = 1;
                }
            }

            if (pOurPad->caps & 8) {
                for (i = 0; i < 12; i++) {
                    index = ps2PressureOrder[i];
                    pressure = pPs2Pad->pressure[i];

                    pOurPad->buttonAnalogue[index] = pressure;
                    if (pressure >= 200) {
                        pOurPad->buttonState[index] |= 2;
                    }
                }
            }

            if (pOurPad->caps & 2) {
                x = pPs2Pad->stick1X - 127;
                y = 128 - pPs2Pad->stick1Y;
                if (x > 0) {
                    x--;
                }
                if (y > 0) {
                    y--;
                }
                pOurPad->stick[0][0] = Scale127(x, 280);
                pOurPad->stick[0][1] = Scale127(y, 280);

                x = pPs2Pad->stick2X - 127;
                y = 128 - pPs2Pad->stick2Y;
                if (x > 0) {
                    x--;
                }
                if (y > 0) {
                    y--;
                }
                pOurPad->stick[1][0] = Scale127(x, 280);
                pOurPad->stick[1][1] = Scale127(y, 280);
            }
        }
    }

    PS2UpdateRumbleEffects();

    LogitechUpdateState();

    return true;
}

/*
================
InputPadStopAllEffects2

Stops the motors
================
*/
bool InputPadStopAllEffects2(void)
{
    int pad;

    for (pad = 0; pad < 2; pad++) {
        gPadActBuffer[pad][0] = 0;
        gPadActBuffer[pad][1] = 0;
        scePadSetActDirect(pad, 0, gPadActBuffer[pad]);
    }

    LogitechStopAllEffects();

    return true;
}

/*
================
PadEffectAbrasion

The small motor for a second, weaker and weaker. For all of these, playtime is 1 when the effect begins and then counts the milliseconds
================
*/
static void PadEffectAbrasion(sRumbleInfo *pRumbler, sInputPadEffectInfo *pEffect, int time)
{
    int i = pEffect->intensity >> 1;

    if (pEffect->playtime && pEffect->playtime < 1000) {
        pRumbler->small += i * (1000 - pEffect->playtime) / 1000;
    }
}

/*
================
PadEffectScrape

Both motors for a second, weaker and weaker
================
*/
static void PadEffectScrape(sRumbleInfo *pRumbler, sInputPadEffectInfo *pEffect, int time)
{
    int i = pEffect->intensity >> 1;

    if (pEffect->playtime && pEffect->playtime < 1000) {
        pRumbler->small += i * (1000 - pEffect->playtime) / 1000;
        pRumbler->large += i * (1000 - pEffect->playtime) / 1000;
    }
}

/*
================
PadEffectFiring1

The small motor for half a second, in every fourth 50 milliseconds
================
*/
static void PadEffectFiring1(sRumbleInfo *pRumbler, sInputPadEffectInfo *pEffect, int time)
{
    int i = (pEffect->intensity >> 1) & 0xFF;

    if (pEffect->playtime == 0 && pRumbler->firingStartTime) {
        pRumbler->firingStartTime = 0;
    } else {
        if (pEffect->playtime == 1 && pRumbler->firingStartTime == 0) {
            pRumbler->firingStartTime = time;
        } else {
            if (pEffect->playtime && pEffect->playtime < 500) {
                time = abs(pRumbler->firingStartTime - time);
                if (((time / 50) & 3) == 3) {
                    pRumbler->small += i;
                }
            }
        }
    }
}

/*
================
PadEffectImpact

Both motors for half a second, weaker and weaker
================
*/
static void PadEffectImpact(sRumbleInfo *pRumbler, sInputPadEffectInfo *pEffect, int time)
{
    int i = pEffect->intensity;

    if (pEffect->playtime && pEffect->playtime < 500) {
        pRumbler->large += i * (500 - pEffect->playtime) / 500;
        pRumbler->small += i * (500 - pEffect->playtime) / 500;
    }
}

/*
================
PadEffectCollision

Both motors for a second. In every fourth tenth of it only the small one runs
================
*/
static void PadEffectCollision(sRumbleInfo *pRumbler, sInputPadEffectInfo *pEffect, int time)
{
    int i = pEffect->intensity;

    if (pEffect->playtime == 0 && pRumbler->collisionStartTime) {
        pRumbler->collisionStartTime = 0;
    } else {
        if (pEffect->playtime == 1 && pRumbler->collisionStartTime == 0) {
            pRumbler->collisionStartTime = time;
        } else {
            if (pEffect->playtime && pEffect->playtime < 1000) {
                time = abs(pRumbler->collisionStartTime - time);
                if (((time / 100) & 3) != 3) {
                    pRumbler->large += i;
                    pRumbler->small += i / 2;
                } else {
                    pRumbler->small += i;
                }
            }
        }
    }
}

/*
================
PadEffectNop

For the effects that only wheels have
================
*/
static void PadEffectNop(sRumbleInfo *pRumbler, sInputPadEffectInfo *pEffect, int time)
{
}

static struct { eInputPadEffect effect; void (*func)(); } EffectList[] = {
    { PAD_EFFECT_ABRASION, PadEffectAbrasion },
    { PAD_EFFECT_SCRAPE, PadEffectScrape },
    { PAD_EFFECT_FIRING1, PadEffectFiring1 },
    { PAD_EFFECT_NOCENTERING, PadEffectNop },
    { PAD_EFFECT_OFFSETCENTER, PadEffectNop },
    { PAD_EFFECT_IMPACT, PadEffectImpact },
    { PAD_EFFECT_COLLISION, PadEffectCollision }
};

/*
================
PS2UpdateRumbleEffects

Adds up all effects of a pad, and drives its motors. The small one is only on or off, so it is on more often for a stronger effect
================
*/
static void PS2UpdateRumbleEffects(void)
{
    static s16 accumulator[2];
    sRumbleInfo *pRumblerInfo;
    sInputPadStateEx *pPadEx;
    int time;
    int padNo;
    int i;
    int large;
    int small;

    time = gInputPadVar.lastUpdateTimeMS;

    for (padNo = 0; padNo < 2; padNo++) {
        pRumblerInfo = &gPadRumble[padNo];

        pRumblerInfo->large = 0;
        pRumblerInfo->small = 0;

        pPadEx = &gInputPadEx[padNo];
        if (pPadEx->bRumble) {
            for (i = 0; i < 7; i++) {
                EffectList[i].func(pRumblerInfo, &pPadEx->effectState[EffectList[i].effect], time);
            }
        }
    }

    for (padNo = 0; padNo < 2; padNo++) {
        large = gPadRumble[padNo].large;
        large = MAX(0, MIN(255, large));

        small = gPadRumble[padNo].small;
        small = MAX(0, MIN(255, small));

        gPadActBuffer[padNo][1] = large;

        accumulator[padNo] += small;
        if (accumulator[padNo] >= 255) {
            accumulator[padNo] -= 255;
            gPadActBuffer[padNo][0] = 255;
        } else {
            gPadActBuffer[padNo][0] = 0;
        }

        scePadSetActDirect(padNo, 0, gPadActBuffer[padNo]);
    }
}

/*
================
InputPadStateMachine

Finds out what a pad can do, and turns that on, step by step. True when it can be read. The states are 0 to look for a pad, 1 and 2 for the
sticks, 3 and 4 for the motors, 5 and 6 for the pressure (first to ask, then to wait), and 7 and 8 when all is done
================
*/
static bool InputPadStateMachine(int pad)
{
    int slot = 0;
    eScePadState padstate;
    int type;
    int result;

    padstate = scePadGetState(pad, slot);
    if (padstate == _scePadStateDiscon) {
        gPadState[pad] = 0;
        gPadActBuffer[pad][0] = 0;
        gPadActBuffer[pad][1] = 0;
        gPadCaps[pad] = 0;
    }

    switch (gPadState[pad]) {
    case 0:
        if (padstate == _scePadStateStable || padstate == _scePadStateFindCTP1) {
            type = scePadInfoMode(pad, slot, InfoModeCurExID, 0);
            if (type == 0) {
                type = scePadInfoMode(pad, slot, InfoModeCurID, 0);
            }
            switch (type) {
            case 4:
                gPadState[pad] = RequestAnalogueMode(pad, 0);
                gPadCaps[pad] |= 1;
                break;
            case PS2_TYPE_ANALOGUE:
                gPadState[pad] = RequestRumbleMode(pad, 0);
                gPadCaps[pad] |= 3;
                break;
            default:
                gPadState[pad] = 0;
                gPadCaps[pad] = 0;
                break;
            }
        }
        break;
    case 1:
        gPadState[pad] = RequestAnalogueMode(pad, 0);
        break;
    case 2:
        result = scePadGetReqState(pad, 0);
        if (result == scePadReqStateFaild) {
            gPadState[pad] = RequestAnalogueMode(pad, 0);
        } else {
            if (result == scePadReqStateComplete) {
                gPadCaps[pad] |= 2;

                gPadState[pad] = RequestRumbleMode(pad, 0);
            }
        }
        break;
    case 3:
        gPadState[pad] = RequestRumbleMode(pad, 0);
        break;
    case 4:
        result = scePadGetReqState(pad, 0);
        if (result == scePadReqStateFaild) {
            gPadState[pad] = RequestRumbleMode(pad, 0);
        } else {
            if (result == scePadReqStateComplete) {
                gPadCaps[pad] |= 0x10;

                gPadState[pad] = RequestPressureMode(pad, 0);
            }
        }
        break;
    case 5:
        gPadState[pad] = RequestPressureMode(pad, 0);
        break;
    case 6:
        result = scePadGetReqState(pad, 0);
        if (result == scePadReqStateFaild) {
            gPadState[pad] = RequestPressureMode(pad, 0);
        } else {
            if (result == scePadReqStateComplete) {
                gPadCaps[pad] |= 8;

                gPadState[pad] = 7;
            }
        }
        break;
    case 7:
        gPadState[pad] = 8;
        // fall through
    case 8:
        return true;
    }
    return false;
}

/*
================
RequestAnalogueMode

Asks for the sticks. Returns the next state, as do the next two
================
*/
static int RequestAnalogueMode(int pad, int slot)
{
    if (!scePadInfoMode(pad, slot, InfoModeIdTable, -1)) {
        return 7;
    }

    if (scePadSetMainMode(pad, slot, 1, 3)) {
        return 2;
    }

    return 1;
}

/*
================
RequestRumbleMode

Asks for the motors
================
*/
static int RequestRumbleMode(int pad, int slot)
{
    if (!scePadInfoAct(pad, slot, -1, 0)) {
        return 5;
    }

    if (scePadSetActAlign(pad, slot, gPadActAlign) == 1) {
        return 4;
    }

    return 3;
}

/*
================
RequestPressureMode

Asks for the pressure of the buttons
================
*/
static int RequestPressureMode(int pad, int slot)
{
    if (scePadInfoPressMode(pad, slot) != 1) {
        return 7;
    }

    if (scePadEnterPressMode(pad, slot) == 1) {
        return 6;
    }

    return 5;
}
