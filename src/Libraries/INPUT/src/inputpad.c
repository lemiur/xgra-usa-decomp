// inputpad.c -- the parts of the pad library that every platform has

#include "common.h"
#include "input.h"
#include "utility/inc/Utility.h"

u16 gInputPadLastPadAction = 0;
sInputPadLibData gInputPadVar = { false, 0, { 0 }, gInputPad, gInputPadEx };
sInputPadState gInputPad[4];
u8 gInputPadMapping[4];
sInputPadStateEx gInputPadEx[4];

/*
================
InputPadMapping

Gives a player a port. The player who has it gets the port of the other
================
*/
void InputPadMapping(u8 port, u8 player)
{
    u8 swapWith;
    u8 oldPort;

    // the player who has this port gets the other one's
    for (swapWith = 0; swapWith < PAD_MAX_PADS; swapWith++) {
        if (gInputPadMapping[swapWith] == port) {
            break;
        }
    }

    oldPort = gInputPadMapping[player];
    gInputPadMapping[player] = port;
    gInputPadMapping[swapWith] = oldPort;
}

/*
================
InputPadMappedToPort

The port of a player
================
*/
u8 InputPadMappedToPort(u8 mapped)
{
    return gInputPadMapping[mapped];
}

/*
================
InputPadPortToMapped

The player of a port
================
*/
u8 InputPadPortToMapped(u8 port)
{
    u8 mapped;

    for (mapped = 0; mapped < PAD_MAX_PADS; mapped++) {
        if (port == gInputPadMapping[mapped]) {
            return mapped;
        }
    }

    return 0;
}

/*
================
InputPadInit

Starts the pads. The parameter isn't used
================
*/
bool InputPadInit(u32 unused)
{
    int pad;

    gInputPadVar.lastUpdateTimeMS = GetTimeMS();
    memset(gInputPadVar.buttonRepeatTime, 0, sizeof(gInputPadVar.buttonRepeatTime));

    gInputPadVar.bInited = true;

    InputPadInit2();

    for (pad = 0; pad < PAD_MAX_PADS; pad++) {
        gInputPadMapping[pad] = pad;

        InputPadEffectSettings(pad, 255, 255);
    }

    return true;
}

/*
================
InputPadTerm

Ends the pads
================
*/
bool InputPadTerm(void)
{
    InputPadStopAllEffects();

    InputPadTerm2();

    gInputPadVar.bInited = false;

    return true;
}

/*
================
InputPadUpdateState

Reads all pads, and finds out what was pressed or let go since the last time. A stick counts as a button when it is far enough
to one side
================
*/
bool InputPadUpdateState(void)
{
    sInputPadStateEx *pPadEx;
    sInputPadState *pPad;
    int pad;
    int stick;
    int value;
    int i;
    int deltaTime;
    int repeatTime;
    int heldTime;

    InputPadClearHitsAllPads();

    for (pad = 0; pad < PAD_MAX_PADS; pad++) {
        memcpy(gInputPadEx[pad].oldButtonState, gInputPad[pad].buttonState, sizeof(gInputPadEx[pad].oldButtonState));

        // all but buttonHit and buttonRelease
        memset(&gInputPad[pad], 0, 56);
        memset(gInputPad[pad].stick, 0, sizeof(gInputPad[pad].stick));
    }

    InputPadUpdateState2();

    deltaTime = (int) (GetTimeMS() - gInputPadVar.lastUpdateTimeMS) / 10;
    gInputPadVar.lastUpdateTimeMS += deltaTime * 10;

    InputPadUpdateEffects(deltaTime * 10);

    for (pad = 0; pad < PAD_MAX_PADS; pad++) {
        pPad = &gInputPad[pad];
        pPadEx = &gInputPadEx[pad];

        for (stick = 0; stick < 2; stick++) {
            value = pPad->stick[stick][0];
            if (value < -80) {
                pPad->buttonState[PAD_STICK1_LEFT + stick * 4] = 1;
            } else if (value >= 81) {
                pPad->buttonState[PAD_STICK1_RIGHT + stick * 4] = 1;
            }

            value = pPad->stick[stick][1];
            if (value < -80) {
                pPad->buttonState[PAD_STICK1_DOWN + stick * 4] = 1;
            } else if (value >= 81) {
                pPad->buttonState[PAD_STICK1_UP + stick * 4] = 1;
            }
        }

        for (stick = 0; stick < 2; stick++) {
            value = pPad->stick[stick][0];
            if (value < 0) {
                pPad->buttonAnalogue[PAD_STICK1_LEFT + stick * 4] = -value * 2 + 1;
            } else if (value > 0) {
                pPad->buttonAnalogue[PAD_STICK1_RIGHT + stick * 4] = value * 2 + 1;
            }

            value = pPad->stick[stick][1];
            if (value < 0) {
                pPad->buttonAnalogue[PAD_STICK1_DOWN + stick * 4] = -value * 2 + 1;
            } else if (value > 0) {
                pPad->buttonAnalogue[PAD_STICK1_UP + stick * 4] = value * 2 + 1;
            }
        }

        for (i = 0; i < PAD_MAX_BUTTONS; i++) {
            if (pPad->buttonState[i] && pPadEx->oldButtonState[i] == 0) {
                pPad->buttonHit[i] = 1;
            }
            if (pPad->buttonState[i] == 0 && pPadEx->oldButtonState[i]) {
                pPad->buttonRelease[i] = 1;
            }
        }

        for (i = 0; i < PAD_MAX_BUTTONS; i++) {
            repeatTime = gInputPadVar.buttonRepeatTime[i];
            if (repeatTime) {
                if (pPad->buttonState[i]) {
                    heldTime = pPadEx->buttonHeldTime[i] + deltaTime;
                    if (heldTime >= repeatTime) {
                        pPad->buttonHit[i] = 1;
                        pPadEx->buttonHeldTime[i] = 0;
                    } else {
                        pPadEx->buttonHeldTime[i] = heldTime;
                    }
                    continue;
                }

                pPadEx->buttonHeldTime[i] = 0;
            }
        }
    }

    return true;
}

/*
================
InputPadSetAutoRepeat

Sets how often a button counts as pressed again while it is held, or 0 for never
================
*/
bool InputPadSetAutoRepeat(eInputPadButton button, int repeatRateMS)
{
    // BUG: the cast comes before the division, so only times up to 255 ms are right
    gInputPadVar.buttonRepeatTime[button] = (unsigned char) repeatRateMS / 10;

    return true;
}

/*
================
InputPadSetDirectionAutoRepeat

The same for all directions of the pad and the sticks
================
*/
bool InputPadSetDirectionAutoRepeat(int repeatRateMS)
{
    eInputPadButton button;
    int repeatRateHS;

    repeatRateHS = repeatRateMS / 10;
    for (button = PAD_DPAD_LEFT; button < PAD_CROSS; button++) {
        gInputPadVar.buttonRepeatTime[button] = repeatRateHS;
    }

    return true;
}

/*
================
InputPadSetAllAutoRepeat

The same for all buttons
================
*/
bool InputPadSetAllAutoRepeat(int repeatRateMS)
{
    eInputPadButton button;
    int repeatRateHS;

    repeatRateHS = repeatRateMS / 10;
    for (button = PAD_DPAD_LEFT; button < PAD_MAX_BUTTONS; button++) {
        gInputPadVar.buttonRepeatTime[button] = repeatRateHS;
    }

    return true;
}

/*
================
InputPadClearHitsAllPads

InputPadClearHits for all pads
================
*/
bool InputPadClearHitsAllPads(void)
{
    int padNo;

    for (padNo = 0; padNo < PAD_MAX_PADS; padNo++) {
        InputPadClearHits(padNo);
    }
    return true;
}

/*
================
InputPadClearHits

Forgets which buttons were pressed and let go
================
*/
bool InputPadClearHits(int padNo)
{
    memset(gInputPad[gInputPadMapping[padNo]].buttonHit, 0, sizeof(gInputPad[0].buttonHit));

    memset(gInputPad[gInputPadMapping[padNo]].buttonRelease, 0, sizeof(gInputPad[0].buttonRelease));

    // BUG: the only one that doesn't go through the mapping
    memset(gInputPadEx[padNo].buttonHeldTime, 0, sizeof(gInputPadEx[padNo].buttonHeldTime));

    return true;
}

/*
================
InputPadIsAnyButtonHit

Whether any button was pressed
================
*/
bool InputPadIsAnyButtonHit(int padNo)
{
    int i;

    for (i = 0; i < PAD_MAX_BUTTONS; i++) {
        if (gInputPad[gInputPadMapping[padNo]].buttonHit[i]) {
            return true;
        }
    }

    return false;
}

/*
================
InputPadIsAnyButtonHeld

Whether any button is held
================
*/
bool InputPadIsAnyButtonHeld(int padNo)
{
    int i;

    for (i = 0; i < PAD_MAX_BUTTONS; i++) {
        if (gInputPad[gInputPadMapping[padNo]].buttonState[i]) {
            return true;
        }
    }

    return false;
}

/*
================
InputPadFakeButtonHit

Lets a button count as pressed
================
*/
void InputPadFakeButtonHit(int padNo, eInputPadButton button)
{
    gInputPad[gInputPadMapping[padNo]].buttonHit[button] = 1;
}
