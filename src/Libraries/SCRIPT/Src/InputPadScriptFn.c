// InputPadScriptFn.c -- the scripts' functions for the pads

#include "common.h"
#include "input/inc/input.h"

bool gEmulateStartAsFire = false;
s16 RestrictPadUsage = -1;

/*
================
InputPadRegisterScripts

Tells the script system about the functions of this file
================
*/
void InputPadRegisterScripts(void)
{
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADISANYBUTTONHIT, ScriptFnPadIsAnyButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADISBUTTONHIT, ScriptFnPadIsButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADISFIREBUTTONHIT, ScriptFnPadIsFireButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADISSTARTBUTTONHIT, ScriptFnPadIsStartButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADISBACKBUTTONHIT, ScriptFnPadIsBackButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADISPRESENT, ScriptFnPadIsPresent);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADCLEARALLHITS, ScriptFnPadClearAllHits);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADISBUTTONHELD, ScriptFnPadIsButtonHeld);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PADVIBRATION, ScriptFnPadVibration);
}

/*
================
ScriptFnPadMappedToPort

Script function: InputPadMappedToPort
================
*/
s32 ScriptFnPadMappedToPort(sScriptParameters *pParams)
{
    u8 mapped = pParams->uParameters.scInt[0];

    return InputPadMappedToPort(mapped);
}

/*
================
ScriptFnPadPortToMapped

Script function: InputPadPortToMapped
================
*/
s32 ScriptFnPadPortToMapped(sScriptParameters *pParams)
{
    u8 port = pParams->uParameters.scInt[0];

    return InputPadPortToMapped(port);
}

/*
================
ScriptFnPadRemap

Script function: InputPadMapping, always for pad 0
================
*/
void ScriptFnPadRemap(sScriptParameters *pParams)
{
    InputPadMapping(0, 0);
}

/*
================
ScriptFnPadVibration

Script function: turns the vibration of a pad on or off
================
*/
void ScriptFnPadVibration(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];
    s32 bEnable = pParams->uParameters.scInt[1];

    InputPadEffectSettings(padNo, bEnable ? 255 : 0, 0);

    // more than 1: play a hit of this strength, to show what it feels like
    if (bEnable > 1) {
        if (bEnable > 255) {
            bEnable = 255;
        }
        InputPadPlayEffect(padNo, PAD_EFFECT_COLLISION, bEnable, 1);

        if (padNo < 2) {
            InputPadPlayEffect(padNo + 2, PAD_EFFECT_COLLISION, bEnable, 1);
        }
    }
}

/*
================
ScriptFnPadIsButtonHit

Script function: whether a button was pressed, on any pad or on that of RestrictPadUsage. The number of the pad makes no difference
================
*/
s32 ScriptFnPadIsButtonHit(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];
    s32 button = pParams->uParameters.scInt[1];

    if (RestrictPadUsage == -1) {
        // a direction is on the pad's cross and on its left stick
        if (button >= 0 && button < 4) {
            if (padNo < 2) {
                return InputPadIsButtonHit(0, button) || InputPadIsButtonHit(0, button + 4)
                        || InputPadIsButtonHit(1, button) || InputPadIsButtonHit(1, button + 4)
                        || InputPadIsButtonHit(2, button) || InputPadIsButtonHit(2, button + 4)
                        || InputPadIsButtonHit(3, button) || InputPadIsButtonHit(3, button + 4);
            } else {
                return InputPadIsButtonHit(0, button) || InputPadIsButtonHit(0, button + 4)
                        || InputPadIsButtonHit(1, button) || InputPadIsButtonHit(1, button + 4)
                        || InputPadIsButtonHit(2, button) || InputPadIsButtonHit(2, button + 4)
                        || InputPadIsButtonHit(3, button) || InputPadIsButtonHit(3, button + 4);
            }
        } else {
            return InputPadIsButtonHit(0, button) || InputPadIsButtonHit(1, button) || InputPadIsButtonHit(2, button)
                    || InputPadIsButtonHit(3, button);
        }
    } else {
        if (button >= 0 && button < 4) {
            if (padNo < 2) {
                return InputPadIsButtonHit(RestrictPadUsage, button) || InputPadIsButtonHit(RestrictPadUsage, button + 4);
            } else {
                return InputPadIsButtonHit(RestrictPadUsage, button) || InputPadIsButtonHit(RestrictPadUsage, button + 4);
            }
        } else {
            return InputPadIsButtonHit(RestrictPadUsage, button);
        }
    }
}

/*
================
ScriptFnPadIsAnyButtonHit

Script function: whether any button was pressed. For the pads 0 and 1 the wheel that belongs to them counts as well, and 2 means all
pads. The same goes for the next three
================
*/
s32 ScriptFnPadIsAnyButtonHit(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];

    if (padNo < 2) {
        return InputPadIsAnyButtonHit(padNo) || InputPadIsAnyButtonHit(padNo + 2);
    } else {
        if (RestrictPadUsage == -1) {
            return InputPadIsAnyButtonHit(0) || InputPadIsAnyButtonHit(1) || InputPadIsAnyButtonHit(2)
                    || InputPadIsAnyButtonHit(3);
        } else {
            return InputPadIsAnyButtonHit(RestrictPadUsage);
        }
    }
}

/*
================
ScriptFnPadIsFireButtonHit

Script function: whether cross was pressed
================
*/
s32 ScriptFnPadIsFireButtonHit(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];

    if (padNo < 2) {
        return InputPadIsButtonHit(padNo, PAD_CROSS) || InputPadIsButtonHit(padNo + 2, PAD_CROSS);
    } else {
        if (RestrictPadUsage == -1) {
            return InputPadIsButtonHit(0, PAD_CROSS) || InputPadIsButtonHit(1, PAD_CROSS)
                    || InputPadIsButtonHit(2, PAD_CROSS) || InputPadIsButtonHit(3, PAD_CROSS);
        } else {
            return InputPadIsButtonHit(RestrictPadUsage, PAD_CROSS);
        }
    }
}

/*
================
ScriptFnPadIsStartButtonHit

Script function: whether start was pressed
================
*/
s32 ScriptFnPadIsStartButtonHit(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];

    if (padNo < 2) {
        return InputPadIsButtonHit(padNo, PAD_START) || InputPadIsButtonHit(padNo + 2, PAD_START);
    } else {
        if (RestrictPadUsage == -1) {
            return InputPadIsButtonHit(0, PAD_START) || InputPadIsButtonHit(1, PAD_START)
                    || InputPadIsButtonHit(2, PAD_START) || InputPadIsButtonHit(3, PAD_START);
        } else {
            return InputPadIsButtonHit(RestrictPadUsage, PAD_START);
        }
    }
}

/*
================
ScriptFnPadIsBackButtonHit

Script function: whether triangle was pressed
================
*/
s32 ScriptFnPadIsBackButtonHit(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];

    if (padNo < 2) {
        return InputPadIsButtonHit(padNo, PAD_TRIANGLE) || InputPadIsButtonHit(padNo + 2, PAD_TRIANGLE);
    } else {
        if (RestrictPadUsage == -1) {
            return InputPadIsButtonHit(0, PAD_TRIANGLE) || InputPadIsButtonHit(1, PAD_TRIANGLE)
                    || InputPadIsButtonHit(2, PAD_TRIANGLE) || InputPadIsButtonHit(3, PAD_TRIANGLE);
        } else {
            return InputPadIsButtonHit(RestrictPadUsage, PAD_TRIANGLE);
        }
    }
}

/*
================
ScriptFnPadIsPresent

Script function: whether a pad is connected
================
*/
s32 ScriptFnPadIsPresent(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];

    return InputPadIsPresent(padNo);
}

/*
================
ScriptFnPadIsButtonHeld

Script function: whether a button is held
================
*/
s32 ScriptFnPadIsButtonHeld(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];
    s32 button = pParams->uParameters.scInt[1];

    if (RestrictPadUsage != -1) {
        padNo = RestrictPadUsage;
    }

    if (padNo < 2) {
        return InputPadIsButtonHeld(padNo, button) || InputPadIsButtonHeld(padNo + 2, button);
    } else {
        return InputPadIsButtonHeld(padNo, button);
    }
}

/*
================
ScriptFnPadClearAllHits

Script function: forgets what was pressed on all pads
================
*/
s32 ScriptFnPadClearAllHits(sScriptParameters *pParams)
{
    s32 padNo = pParams->uParameters.scInt[0];

    if (padNo < 2) {
        InputPadClearHits(padNo + 2);
    }

    InputPadClearHits(0);
    InputPadClearHits(1);
    InputPadClearHits(2);
    InputPadClearHits(3);

    return InputPadClearHits(padNo);
}

/*
================
ScriptFnSetStartEmulation

Sets gEmulateStartAsFire. Returns the old value
================
*/
bool ScriptFnSetStartEmulation(bool state)
{
    bool current = gEmulateStartAsFire;

    gEmulateStartAsFire = state;

    return current;
}

/*
================
ScriptFnGetStartEmulation

Returns gEmulateStartAsFire
================
*/
bool ScriptFnGetStartEmulation(bool state)
{
    return gEmulateStartAsFire;
}
