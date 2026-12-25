// FeckLibInput.c -- the menu library's input: turns the pads' buttons into moves between options and menus

#include "common.h"
#include "input/inc/input.h"
#include "maths/inc/vecmat.h"
#include "utility/inc/Utility.h"

sFeckLibInputClass gFeckLibInputVar;

/*
================
FeckLibInputInit

Lets all pads control the menus
================
*/
void FeckLibInputInit(void)
{
    sFeckLibInputClass *pG = &gFeckLibInputVar;

    pG->activePadBitField = 0x1E;    // all four pads: pad n has the bit n + 1
    pG->linkMode = 0;
    pG->numLinkModes = 0;
}

/*
================
FeckLibInputActivatePad

Lets a pad control the menus, and the steering wheel that belongs to it (pad + 2)
================
*/
void FeckLibInputActivatePad(s32 pad)
{
    gFeckLibInputVar.activePadBitField |= 1 << (pad + 1);
    gFeckLibInputVar.activePadBitField |= 1 << (pad + 3);
}

/*
================
FeckLibInputDeActivatePad

Takes that away
================
*/
void FeckLibInputDeActivatePad(s32 pad)
{
    gFeckLibInputVar.activePadBitField &= ~(1 << (pad + 1));
    gFeckLibInputVar.activePadBitField &= ~(1 << (pad + 3));
}

/*
================
FeckLibInputSetActivePad

Lets only this pad control the menus
================
*/
void FeckLibInputSetActivePad(s32 pad)
{
    gFeckLibInputVar.activePadBitField = 1 << (pad + 1);
    gFeckLibInputVar.activePadBitField |= 1 << (pad + 3);
}

/*
================
FeckLibInputIsPadActive

Whether a pad controls the menus
================
*/
bool FeckLibInputIsPadActive(s32 pad)
{
    return gFeckLibInputVar.activePadBitField & (1 << (pad + 1));
}

/*
================
FeckLibInputIsGTWheelActive

Whether a steering wheel is connected and in use
================
*/
bool FeckLibInputIsGTWheelActive(s32 wheel)
{
    if (wheel == 0) {
        return gFeckLibInputVar.activeWheels & 1;
    } else if (wheel == 1) {
        return gFeckLibInputVar.activeWheels & 2;
    }

    return false;
}

/*
================
FeckLibInputIsButtonHit

Whether a button was pressed on one of these pads
================
*/
bool FeckLibInputIsButtonHit(eInputPadButton button)
{
    s32 pad;

    for (pad = 0; pad < 4; pad++) {
        if (FeckLibInputIsPadActive(pad)) {
            sScriptParameters params;

            params.numValidParams = 2;
            params.uParameters.scInt[0] = pad;
            params.uParameters.scInt[1] = button;

            if (ScriptFnPadIsButtonHit(&params)) {
                return true;
            }
        }
    }

    return false;
}

/*
================
FeckLibInputIsFireButtonHit

Whether cross was pressed on one of these pads
================
*/
bool FeckLibInputIsFireButtonHit(void)
{
    s32 pad;

    for (pad = 0; pad < 4; pad++) {
        if (FeckLibInputIsPadActive(pad)) {
            if (InputPadIsButtonHit(pad, PAD_CROSS)) {
                return true;
            }
        }
    }

    return false;
}

/*
================
FeckLibInputIsBackButtonHit

Whether triangle was pressed on one of these pads
================
*/
bool FeckLibInputIsBackButtonHit(void)
{
    s32 pad;

    for (pad = 0; pad < 4; pad++) {
        if (FeckLibInputIsPadActive(pad)) {
            if (InputPadIsButtonHit(pad, PAD_TRIANGLE)) {
                return true;
            }
        }
    }

    return false;
}

/*
================
FeckLibInputSetLinkMode

Sets which of the up to eight links of an option or button count
================
*/
void FeckLibInputSetLinkMode(s32 linkMode)
{
    sFeckLibInputClass *pG = &gFeckLibInputVar;

    if (linkMode < 8) {
        pG->linkMode = linkMode;
    }
}

/*
================
FeckLibInputGetLinkMode

Which of them count
================
*/
u8 FeckLibInputGetLinkMode(void)
{
    sFeckLibInputClass *pG = &gFeckLibInputVar;

    return pG->linkMode;
}

int gDisableUpDownSelection = 0;
int gDisableLeftRightSelection = 0;

/*
================
FeckLibLeftRightOptionOnly

Has only left and right go through the options
================
*/
void FeckLibLeftRightOptionOnly(void)
{
    gDisableUpDownSelection = 1;
    gDisableLeftRightSelection = 0;
}

/*
================
FeckLibUpDownOptionOnly

Has only up and down go through the options
================
*/
void FeckLibUpDownOptionOnly(void)
{
    gDisableUpDownSelection = 0;
    gDisableLeftRightSelection = 1;
}

/*
================
FeckLibAllKeyOptions

Has all four directions go through the options
================
*/
void FeckLibAllKeyOptions(void)
{
    gDisableUpDownSelection = 0;
    gDisableLeftRightSelection = 0;
}

/*
================
FeckLibKeyPressed

Does what a button does in the menu: goes to another option, takes the one that is chosen, or follows the link that the menu has for the
button. button is 0 for accept, 1 back, 2 start, 3 square, 4 left, 5 right, 6 up, 7 down
================
*/
void FeckLibKeyPressed(s32 pad, s32 button)
{
    sFeckMenu *pMenu = FeckLibCurrentMenu();
    u32 tag;
    s32 linkMode;
    sFeckMenu *pNewMenu;

    linkMode = FeckLibInputGetLinkMode();
    pNewMenu = NULL;

    if (!pMenu) {
        return;
    }

    // BUG: an else is missing after this one, so up also goes to the links at the end
    if (button == 6 && !gDisableUpDownSelection && pMenu->pCurrentLayer && pMenu->pCurrentLayer->layerOptions.numOptions
            && pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
        if (FeckLibSetCurrentOption(pMenu->pCurrentLayer->layerOptions.currentOption - 1, true)) {
            if (pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
                SoundFeckSound(0);

                tag = pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].scriptHighlight;
                if (tag) {
                    DebugPrintf(4, "Option Highlight Script Executed\n");
                    FeckLibExecuteScript(NULL, (sScript *) tag);
                }
            }
        } else if (gFeckLibVar.optionFrac >= 1.0f) {
            SoundFeckSound(4);
        }
    }

    if (button == 4 && !gDisableLeftRightSelection && pMenu->pCurrentLayer
            && pMenu->pCurrentLayer->layerOptions.numOptions
            && pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
        if (FeckLibSetCurrentOption(pMenu->pCurrentLayer->layerOptions.currentOption - 1, true)) {
            if (pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
                SoundFeckSound(0);

                tag = pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].scriptHighlight;
                if (tag) {
                    DebugPrintf(4, "Option Highlight Script Executed\n");
                    FeckLibExecuteScript(NULL, (sScript *) tag);
                }
            }
        } else if (gFeckLibVar.optionFrac >= 1.0f) {
            SoundFeckSound(4);
        }
    } else if (button == 7 && !gDisableUpDownSelection && pMenu->pCurrentLayer
            && pMenu->pCurrentLayer->layerOptions.numOptions
            && pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
        if (FeckLibSetCurrentOption(pMenu->pCurrentLayer->layerOptions.currentOption + 1, true)) {
            if (pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
                SoundFeckSound(1);

                tag = pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].scriptHighlight;
                if (tag) {
                    DebugPrintf(4, "Option Highlight Script Executed\n");
                    FeckLibExecuteScript(NULL, (sScript *) tag);
                }
            }
        } else if (gFeckLibVar.optionFrac >= 1.0f) {
            SoundFeckSound(4);
        }
    } else if (button == 5 && !gDisableLeftRightSelection && pMenu->pCurrentLayer
            && pMenu->pCurrentLayer->layerOptions.numOptions
            && pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
        if (FeckLibSetCurrentOption(pMenu->pCurrentLayer->layerOptions.currentOption + 1, true)) {
            if (pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
                SoundFeckSound(1);

                tag = pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].scriptHighlight;
                if (tag) {
                    DebugPrintf(4, "Option Highlight Script Executed\n");
                    FeckLibExecuteScript(NULL, (sScript *) tag);
                }
            }
        } else if (gFeckLibVar.optionFrac >= 1.0f) {
            SoundFeckSound(4);
        }
    } else if (button == 0 && pMenu->pCurrentLayer && pMenu->pCurrentLayer->layerOptions.numOptions
            && pMenu->pCurrentLayer->layerOptions.currentOption < pMenu->pCurrentLayer->layerOptions.numOptions) {
        u8 optFlags =
                pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].optionFlags;

        if (!(optFlags & 4)) {
            bool bWrong = true;
            s32 lm = 0;

            tag = pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].link.scriptTag;
            if (tag) {
                DebugPrintf(4, "Option Activate Script Executed\n");
                FeckLibExecuteScript(NULL, (sScript *) tag);
                bWrong = false;
            }

            tag = pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].link.menuTag[linkMode];
            if (tag) {
                pNewMenu = FeckLibSwitchMenuTag(tag);
                if (pNewMenu) {
                    bWrong = false;
                }

                SoundFeckSound(2);
            } else {
                if (bWrong) {
                    SoundFeckSound(4);
                }
            }

            if (bWrong == false) {
                lm = pMenu->pCurrentLayer->layerOptions.options[pMenu->pCurrentLayer->layerOptions.currentOption].link.setLinkMode;
                if (lm > 0) {
                    FeckLibInputSetLinkMode(lm - 1);
                }
            }
        } else {
            SoundFeckSound(4);
        }
    } else {
        u32 tag;

        tag = pMenu->links[button].scriptTag;
        if (tag) {
            sScript *pScript = (sScript *) pMenu->links[button].scriptTag;

            if (pScript) {
                DebugPrintf(4, "Link Script Executed\n");
                FeckLibExecuteScript((sFeckObject *) pMenu->pCurrentLayer, pScript);
                DebugPrintf(0xDFFFFFFF, "Link AND Script both being executed.\n");
            } else {
                DebugPrintf(4, "Warning: Invalid script tag in link\n");
            }
        }

        // back to the menu that this one was opened from
        if (button == 1 && (pMenu->menuFlags & 0x100)) {
            pMenu->links[button].menuTag[linkMode] = gFeckLibVar.parentMenuTag;
        }

        if (pMenu->links[button].menuTag && pMenu->links[button].menuTag[linkMode]) {
            pNewMenu = FeckLibSwitchMenuTag(pMenu->links[button].menuTag[linkMode]);
            if (pNewMenu) {
                switch (button) {
                case 0:
                    SoundFeckSound(2);
                    break;
                case 1:
                    SoundFeckSound(3);
                    break;
                default:
                    SoundFeckSound(2);
                    break;
                }
            }
        }

        if (pNewMenu && pMenu->links[button].setLinkMode) {
            FeckLibInputSetLinkMode(pMenu->links[button].setLinkMode - 1);
        }
    }
}

// what a steering wheel's buttons do in a menu, as the numbers of FeckLibKeyPressed
sFeckPadExtras FeckGTWheelExtras[7] = {
    { PAD_R2, 2 },
    { PAD_L3, 6 },
    { PAD_R3, 7 },
    { PAD_STICK1_UP, 0 },
    { PAD_STICK1_DOWN, 1 },
    { PAD_STICK1_LEFT, 4 },
    { PAD_STICK1_RIGHT, 5 }
};
int gExternalInputDisable = 0;
int gExternOnePad = 0;

/*
================
FeckLibInput

Looks which buttons were pressed, and handles the first. RestrictPadUsage is the only pad that counts, or -1
================
*/
void FeckLibInput(void)
{
    s32 numButtons = 12;    // leaves out the last four of buttonCodes
    s32 buttonCodes[] = {
        PAD_CROSS, PAD_TRIANGLE, PAD_START, PAD_SQUARE, PAD_DPAD_LEFT, PAD_DPAD_RIGHT, PAD_DPAD_UP, PAD_DPAD_DOWN,
        PAD_STICK1_LEFT, PAD_STICK1_RIGHT, PAD_STICK1_UP, PAD_STICK1_DOWN, PAD_STICK2_LEFT, PAD_STICK2_RIGHT,
        PAD_STICK2_UP, PAD_STICK2_DOWN
    };
    s32 pad = 0;
    s32 button;
    s32 bWheelWithOutPS2;
    bool bButtonPressed = false;

    if (gFeckLibVar.menuFrac < 1.0f) {
        return;
    }
    if (gFeckLibVar.optionFrac < 0.5f) {
        return;
    }

    if (gExternalInputDisable) {
        return;
    }

    for (pad = 0; pad < 2; pad++) {
        bWheelWithOutPS2 = 0;
        if (FeckLibInputIsGTWheelActive(pad)) {
            bWheelWithOutPS2 = pad + 2;
        }

        if (bWheelWithOutPS2) {
            u32 i;

            for (i = 0; i < 7; i++) {
                if (InputPadIsButtonHit(bWheelWithOutPS2, FeckGTWheelExtras[i].button)) {
                    FeckLibKeyPressed(bWheelWithOutPS2, FeckGTWheelExtras[i].pressed);
                    bButtonPressed = true;
                    break;
                }
            }
        }
    }

    if (RestrictPadUsage == -1) {
        for (pad = 0; pad < 4; pad++) {
            if (pad > 0 && gExternOnePad == 1) {
                continue;
            }

            if (FeckLibInputIsPadActive(pad) && !bButtonPressed) {
                for (button = 0; button < numButtons; button++) {
                    bool bHit = false;

                    if (InputPadIsButtonHit(pad, buttonCodes[button])) {
                        bHit = true;
                    }

                    if (bHit) {
                        s32 adjust = 0;

                        if (button >= 8) {
                            adjust = 4;
                        }
                        if (button >= 12) {
                            adjust = 8;
                        }
                        FeckLibKeyPressed(pad, button - adjust);
                        bButtonPressed = true;
                        break;
                    }
                }
            }
        }
    } else {
        pad = RestrictPadUsage;

        if (FeckLibInputIsPadActive(pad) && !bButtonPressed) {
            for (button = 0; button < numButtons; button++) {
                bool bHit = false;

                if (InputPadIsButtonHit(pad, buttonCodes[button])) {
                    bHit = true;
                }

                if (bHit) {
                    s32 adjust = 0;

                    if (button >= 8) {
                        adjust = 4;
                    }
                    if (button >= 12) {
                        adjust = 8;
                    }
                    FeckLibKeyPressed(pad, button - adjust);
                    bButtonPressed = true;
                    break;
                }
            }
        }
    }
}
