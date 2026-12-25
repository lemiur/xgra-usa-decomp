// FeckLibScriptFn.c -- the scripts' functions for the menus and their objects

#include "common.h"
#include "maths/inc/vecmat.h"
#include "input/inc/input.h"
#include "utility/inc/Utility.h"

/*
================
ScriptFnFeckSetActivePad

Script function: sets the only pad that controls the menus
================
*/
void ScriptFnFeckSetActivePad(sScriptParameters *pParams)
{
    s32 pad = pParams->uParameters.scInt[0];

    FeckLibInputSetActivePad(pad);
}

/*
================
ScriptFnFeckIsButtonHit

Script function: whether a button was pressed
================
*/
bool ScriptFnFeckIsButtonHit(sScriptParameters *pParams)
{
    s32 button = pParams->uParameters.scInt[0];

    return FeckLibInputIsButtonHit(button);
}

/*
================
ScriptFnFeckIsFireButtonHit

Script function: whether the button that chooses was pressed
================
*/
bool ScriptFnFeckIsFireButtonHit(sScriptParameters *pParams)
{
    return FeckLibInputIsFireButtonHit();
}

/*
================
ScriptFnFeckIsBackButtonHit

Script function: whether the button that goes back was pressed
================
*/
bool ScriptFnFeckIsBackButtonHit(sScriptParameters *pParams)
{
    return FeckLibInputIsBackButtonHit();
}

/*
================
ScriptFnFeckActivatePad

Script function: lets a pad control the menus as well
================
*/
void ScriptFnFeckActivatePad(sScriptParameters *pParams)
{
    s32 pad = pParams->uParameters.scInt[0];

    FeckLibInputActivatePad(pad);
}

/*
================
ScriptFnFeckIsPadActive

Script function: whether a pad controls the menus
================
*/
bool ScriptFnFeckIsPadActive(sScriptParameters *pParams)
{
    s32 pad = pParams->uParameters.scInt[0];

    return FeckLibInputIsPadActive(pad);
}

/*
================
ScriptFnFeckKeyPressed

Script function: acts as if a button was pressed on all pads
================
*/
void ScriptFnFeckKeyPressed(sScriptParameters *pParams)
{
    s32 button = pParams->uParameters.scInt[1];

    FeckLibKeyPressed(0, button);
    FeckLibKeyPressed(1, button);
    FeckLibKeyPressed(2, button);
    FeckLibKeyPressed(3, button);
}

/*
================
ScriptFnFeckGetMenu

Script function: the menu that is open
================
*/
s32 ScriptFnFeckGetMenu(sScriptParameters *pParams)
{
    return gFeckLibVar.currentMenu;
}

/*
================
ScriptFnFeckMenuClock

Script function: how long ago the option changed, in milliseconds
================
*/
s32 ScriptFnFeckMenuClock(sScriptParameters *pParams)
{
    u32 ms;

    ms = (int) (gFeckLibVar.optionFrac * gFeckLibResVar.pFeckProject->m_optionFade);

    return ms;
}

/*
================
ScriptFnFeckSwitchMenu

Script function: goes to a menu
================
*/
void ScriptFnFeckSwitchMenu(sScriptParameters *pParams)
{
    s32 menuTag = pParams->uParameters.scInt[0];

    FeckLibSwitchMenuTag(menuTag);
    gFeckLibVar.optionFrac = 0.0f;
}

/*
================
ScriptFnFeckObjSetColour

Script function: sets the colour of the current object in its state
================
*/
void ScriptFnFeckObjSetColour(sScriptParameters *pParams)
{
    u32 colour = pParams->uParameters.scInt[0];

    if (gFeckLibVar.pCurrentObj) {
        switch (gFeckLibVar.pCurrentObj->type) {
        case FECK_OBJ_TYPE_SPRITE: {
            sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

            pSprite->state[(int) pSprite->objHead.state].colour = colour;
            break;
        }
        case FECK_OBJ_TYPE_ANIM: {
            sFeckObjectAnim *pAnim = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            pAnim->state[(int) pAnim->objHead.state].colour = colour;
            break;
        }
        case FECK_OBJ_TYPE_LAYER: {
            sFeckObjectLayer *pLayer = (sFeckObjectLayer *) gFeckLibVar.pCurrentObj;

            pLayer->state[(int) pLayer->objHead.state].colour = colour;
            break;
        }
        case FECK_OBJ_TYPE_TEXT: {
            sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

            pText->state[(int) pText->objHead.state].colour = colour;
            break;
        }
        default:
            gFeckLibVar.pCurrentObj->colour = colour;
            break;
        }
    }
}

/*
================
ScriptFnFeckObjGetColour

Script function: the colour of the current object
================
*/
u32 ScriptFnFeckObjGetColour(sScriptParameters *pParams)
{
    u32 colour = 0;

    if (gFeckLibVar.pCurrentObj) {
        switch (gFeckLibVar.pCurrentObj->type) {
        case FECK_OBJ_TYPE_SPRITE: {
            sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

            colour = pSprite->state[(int) pSprite->objHead.state].colour;
            break;
        }
        case FECK_OBJ_TYPE_ANIM: {
            sFeckObjectAnim *pAnim = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            colour = pAnim->state[(int) pAnim->objHead.state].colour;
            break;
        }
        case FECK_OBJ_TYPE_LAYER: {
            sFeckObjectLayer *pLayer = (sFeckObjectLayer *) gFeckLibVar.pCurrentObj;

            colour = pLayer->state[(int) pLayer->objHead.state].colour;
            break;
        }
        case FECK_OBJ_TYPE_TEXT: {
            sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

            colour = pText->state[(int) pText->objHead.state].colour;
            break;
        }
        default:
            colour = gFeckLibVar.pCurrentObj->colour;
            break;
        }
    } else {
        colour = 0xFFFFFFFF;
    }

    return colour;
}

/*
================
ScriptFnFeckObjSetState

Script function: has the current object change to another state
================
*/
void ScriptFnFeckObjSetState(sScriptParameters *pParams)
{
    f32 state = pParams->uParameters.scFloat[0];

    if (gFeckLibVar.pCurrentObj) {
        // a state with a fraction lies between two states, and is shown at once
        if (state != (int) state || (gFeckLibVar.pCurrentObj->numStates > state && state != gFeckLibVar.pCurrentObj->state)) {
            if (state != (int) state) {
                gFeckLibVar.pCurrentObj->prevState = state;
                gFeckLibVar.pCurrentObj->state = state;
                gFeckLibVar.pCurrentObj->renderFrac = 1.0f;
            } else {
                gFeckLibVar.pCurrentObj->prevState = gFeckLibVar.pCurrentObj->state;
                gFeckLibVar.pCurrentObj->state = state;
                if (gFeckLibVar.menuFrac == 0.0f) {
                    gFeckLibVar.pCurrentObj->renderFrac = 1.0f;
                } else {
                    gFeckLibVar.pCurrentObj->renderFrac = 0.0f;
                }
            }
        }
    }
}

/*
================
ScriptFnFeckObjGetState

Script function: the state of the current object
================
*/
u32 ScriptFnFeckObjGetState(sScriptParameters *pParams)
{
    f32 state = 0.0f;

    if (gFeckLibVar.pCurrentObj) {
        state = gFeckLibVar.pCurrentObj->state;
    }

    return *(u32 *) &state;
}

/*
================
ScriptFnFeckObjSetTextNum

Script function: sets the number of the text of the current object
================
*/
void ScriptFnFeckObjSetTextNum(sScriptParameters *pParams)
{
    u32 textNum = pParams->uParameters.scInt[0];

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_TEXT) {
            sFeckObjectText *pT = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

            pT->translationNumber = textNum;
        }
    }
}

/*
================
ScriptFnFeckObjGetTextNum

Script function: that number
================
*/
u32 ScriptFnFeckObjGetTextNum(sScriptParameters *pParams)
{
    u32 textNum = 0;

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_TEXT) {
            sFeckObjectText *pT = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

            textNum = pT->translationNumber;
        }
    }

    return textNum;
}

/*
================
ScriptFnFeckObjSetRotAngle

Script function: turns the current object
================
*/
void ScriptFnFeckObjSetRotAngle(sScriptParameters *pParams)
{
    f32 rotAngle = pParams->uParameters.scFloat[0];

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_SPRITE) {
            sFeckObjectSprite *pS = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

            pS->state[(int) pS->objHead.state].rotAngle = rotAngle;
        }
    }
}

/*
================
ScriptFnFeckObjGetRotAngle

Script function: how far it is turned
================
*/
u32 ScriptFnFeckObjGetRotAngle(sScriptParameters *pParams)
{
    f32 rotAngle = 0.0f;

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_SPRITE) {
            sFeckObjectSprite *pS = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

            rotAngle = pS->state[(int) pS->objHead.state].rotAngle;
        }
    }

    return *(u32 *) &rotAngle;
}

/*
================
ScriptFnFeckObjSetAnimNum

Script function: sets the animation of the current object. A new one starts now
================
*/
void ScriptFnFeckObjSetAnimNum(sScriptParameters *pParams)
{
    u32 animNum = pParams->uParameters.scInt[0];

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_ANIM) {
            sFeckObjectAnim *pA = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            if (pA->numAnims > animNum) {
                if (pA->animNum != animNum) {
                    pA->animCtrl.startTime = GetTimeMS();
                }
                pA->animNum = animNum;
            }
        }
    }
}

/*
================
ScriptFnFeckObjGetAnimNum

Script function: the number of its animation
================
*/
u32 ScriptFnFeckObjGetAnimNum(sScriptParameters *pParams)
{
    u32 animNum = 0;

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_ANIM) {
            sFeckObjectAnim *pA = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            animNum = pA->animNum;
        }
    }

    return animNum;
}

/*
================
ScriptFnFeckObjSetSkelNum

Script function: sets the skeleton of the current object
================
*/
void ScriptFnFeckObjSetSkelNum(sScriptParameters *pParams)
{
    u32 skelNum = pParams->uParameters.scInt[0];

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_ANIM) {
            sFeckObjectAnim *pA = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            if (pA->numSkels > skelNum) {
                pA->skelNum = skelNum;
            }
        }
    }
}

/*
================
ScriptFnFeckObjGetSkelNum

Script function: the number of its skeleton
================
*/
u32 ScriptFnFeckObjGetSkelNum(sScriptParameters *pParams)
{
    u32 skelNum = 0;

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_ANIM) {
            sFeckObjectAnim *pA = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            if (pA->numSkels > skelNum) {
                skelNum = pA->skelNum;
            }
        }
    }

    return skelNum;
}

/*
================
ScriptFnFeckObjSetSkinNum

Script function: sets the skin of the current object
================
*/
void ScriptFnFeckObjSetSkinNum(sScriptParameters *pParams)
{
    u32 skinNum = pParams->uParameters.scInt[0];

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_ANIM) {
            sFeckObjectAnim *pA = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            if (pA->numSkins > skinNum) {
                pA->skinNum = skinNum;
            }
        }
    }
}

/*
================
ScriptFnFeckObjGetSkinNum

Script function: the number of its skin
================
*/
u32 ScriptFnFeckObjGetSkinNum(sScriptParameters *pParams)
{
    u32 skinNum = 0;

    if (gFeckLibVar.pCurrentObj) {
        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_ANIM) {
            sFeckObjectAnim *pA = (sFeckObjectAnim *) gFeckLibVar.pCurrentObj;

            if (pA->numSkins > skinNum) {
                skinNum = pA->skinNum;
            }
        }
    }

    return skinNum;
}

/*
================
ScriptFnFeckObjSetFontBox

Script function: sets the font and its box to those of the current object
================
*/
void ScriptFnFeckObjSetFontBox(sScriptParameters *pParams)
{
    sVec2 *pVerts;

    if (gFeckLibVar.pCurrentObj) {
        pVerts = FeckLibGetVerts(gFeckLibVar.pCurrentObj, -2);
        if (pVerts) {
            FontSetOffset(0.0f, 0.0f);
            FontSetBox(pVerts[0].x, pVerts[0].y, pVerts[1].x, pVerts[2].y);
        }

        if (gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_TEXT) {
            sFeckObjectText *pT = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

            FontSetNonProportional(pT->bNonProportional > 0);
            FontSetZoom(pT->state[(int) pT->objHead.state].zoom / 100.0f);
            FontSetColour(pT->state[(int) pT->objHead.state].colour);
            FontSetResidentFont(pT->fontNum);
            FontSetOffset(pT->scrollOffset.x, pT->scrollOffset.y);
            FontSetScissor(pT->bScissor);
            FontSetJustify(pT->horizJustify, pT->vertJustify);
            FontSetVertSpacing(pT->vertSpacing);
            FontSetHorizSpacing(pT->horizSpacing);
            FontSetWidthScale(pT->widthScale / 100.0f);
        }
    }
}

/*
================
ScriptFnFeckGetCurrentOption

Script function: the option that is chosen
================
*/
u32 ScriptFnFeckGetCurrentOption(sScriptParameters *pParams)
{
    u32 option;

    option = FeckLibGetCurrentOption();

    return option;
}

/*
================
ScriptFnFeckSetCurrentOption

Script function: chooses an option
================
*/
void ScriptFnFeckSetCurrentOption(sScriptParameters *pParams)
{
    u32 option = pParams->uParameters.scInt[0];
    u32 bFade = pParams->uParameters.scInt[1];

    FeckLibSetCurrentOption(option, bFade);
}

/*
================
ScriptFnFeckObjGetTag

Script function: the tag of the current object
================
*/
u32 ScriptFnFeckObjGetTag(sScriptParameters *pParams)
{
    u32 tag = 0;

    if (gFeckLibVar.pCurrentObj) {
        tag = gFeckLibVar.pCurrentObj->tag;
    }

    return tag;
}

/*
================
ScriptFnFeckSetOptionGrey

Script function: greys an option out, disables it or removes it
================
*/
void ScriptFnFeckSetOptionGrey(sScriptParameters *pParams)
{
    u32 option = pParams->uParameters.scInt[0];
    u32 bGrey = pParams->uParameters.scInt[1];
    u32 bDisable = pParams->uParameters.scInt[2];
    u32 bRemove = pParams->uParameters.scInt[3];
    bool bChanged;

    if (gFeckLibVar.pCurrentLayer) {
        sFeckOptions *pOpt = &gFeckLibVar.pCurrentLayer->layerOptions;

        if (pOpt->numOptions > option) {
            bChanged = bGrey != (pOpt->options[option].optionFlags & FECK_OPTION_GREY);
            bChanged |= bDisable != ((pOpt->options[option].optionFlags >> 2) & 1);
            bChanged |= bRemove != ((pOpt->options[option].optionFlags >> 1) & 1);

            if (bGrey) {
                pOpt->options[option].optionFlags |= FECK_OPTION_GREY;
            } else {
                pOpt->options[option].optionFlags &= ~FECK_OPTION_GREY;
            }
            if (bDisable) {
                pOpt->options[option].optionFlags |= FECK_OPTION_DISABLED;
            } else {
                pOpt->options[option].optionFlags &= ~FECK_OPTION_DISABLED;
            }
            if (bRemove) {
                pOpt->options[option].optionFlags |= FECK_OPTION_REMOVED;
            } else {
                pOpt->options[option].optionFlags &= ~FECK_OPTION_REMOVED;
            }

            option = gFeckLibVar.pCurrentMenu->pCurrentLayer->layerOptions.currentOption;

            if (pOpt->options[option].optionFlags & FECK_OPTION_GREY) {
                FeckLibSetCurrentOption(0, true);
            }

            if (bChanged) {
                option = gFeckLibVar.pCurrentMenu->pCurrentLayer->layerOptions.currentOption;
                if (option >= gFeckLibVar.pCurrentMenu->pCurrentLayer->layerOptions.numOptions) {
                    option = 0;
                }

                FeckLibSetOptionStates(option, true);
            }
        }
    }
}

/*
================
ScriptFnFeckObjSetPos

Script function: moves the current object, in all of its states
================
*/
void ScriptFnFeckObjSetPos(sScriptParameters *pParams)
{
    f32 x = pParams->uParameters.scFloat[0];
    f32 y = pParams->uParameters.scFloat[1];
    s32 state = 0;
    f32 drawX;
    f32 drawY;

    if (gFeckLibVar.pCurrentObj) {
        for (state = 0; state < gFeckLibVar.pCurrentObj->numStates; state++) {
            sVec2 *pVerts;
            f32 width;
            f32 height;

            pVerts = FeckLibGetVerts(gFeckLibVar.pCurrentObj, state);
            if (pVerts) {
                width = pVerts[1].x - pVerts[0].x;
                height = pVerts[2].y - pVerts[0].y;

                // a flipped object: (x, y) is still its top left corner
                drawX = x;
                if (width < 0.0f) {
                    drawX -= width;
                }

                drawY = y;
                if (height < 0.0f) {
                    drawY -= height;
                }

                pVerts[0].x = drawX;
                pVerts[0].y = drawY;
                pVerts[1].x = drawX + width;
                pVerts[1].y = drawY;
                pVerts[2].x = drawX;
                pVerts[2].y = drawY + height;
                pVerts[3].x = drawX + width;
                pVerts[3].y = drawY + height;
            }
        }
    }
}

/*
================
ScriptFnFeckObjGetU

Script function: how far the texture of the current object is moved to the side
================
*/
u32 ScriptFnFeckObjGetU(sScriptParameters *pParams)
{
    if (gFeckLibVar.pCurrentObj && gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_SPRITE) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

        return *(u32 *) &pSprite->state[(int) pSprite->objHead.state].uOffset;
    }

    return 0;
}

/*
================
ScriptFnFeckObjGetV

Script function: how far it is moved up or down
================
*/
u32 ScriptFnFeckObjGetV(sScriptParameters *pParams)
{
    if (gFeckLibVar.pCurrentObj && gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_SPRITE) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

        return *(u32 *) &pSprite->state[(int) pSprite->objHead.state].vOffset;
    }

    return 0;
}

/*
================
ScriptFnFeckObjGetX

Script function: where the current object is
================
*/
u32 ScriptFnFeckObjGetX(sScriptParameters *pParams)
{
    // BUG: without an object, x has no value
    f32 x;

    if (gFeckLibVar.pCurrentObj) {
        sVec2 *pVerts = FeckLibGetVerts(gFeckLibVar.pCurrentObj, -1);

        if (pVerts) {
            x = pVerts[0].x;
        }
    }

    return *(u32 *) &x;
}

/*
================
ScriptFnFeckObjGetY

Script function: where the current object is
================
*/
u32 ScriptFnFeckObjGetY(sScriptParameters *pParams)
{
    // BUG: without an object, y has no value
    f32 y;

    if (gFeckLibVar.pCurrentObj) {
        sVec2 *pVerts = FeckLibGetVerts(gFeckLibVar.pCurrentObj, -1);

        if (pVerts) {
            y = pVerts[0].y;
        }
    }

    return *(u32 *) &y;
}

/*
================
ScriptFnFeckObjSetU

Script function: moves the texture of the current object to the side
================
*/
void ScriptFnFeckObjSetU(sScriptParameters *pParams)
{
    f32 u = pParams->uParameters.scFloat[0];

    if (gFeckLibVar.pCurrentObj && gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_SPRITE) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

        pSprite->state[(int) pSprite->objHead.state].uOffset = u;
    }
}

/*
================
ScriptFnFeckObjSetV

Script function: moves it up or down
================
*/
void ScriptFnFeckObjSetV(sScriptParameters *pParams)
{
    f32 v = pParams->uParameters.scFloat[0];

    if (gFeckLibVar.pCurrentObj && gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_SPRITE) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

        pSprite->state[(int) pSprite->objHead.state].vOffset = v;
    }
}

/*
================
ScriptFnFeckObjSetCurrentLayer

Script function: chooses the current object, which has to be a layer
================
*/
void ScriptFnFeckObjSetCurrentLayer(sScriptParameters *pParams)
{
    if (gFeckLibVar.pCurrentObj && gFeckLibVar.pCurrentObj->type == FECK_OBJ_TYPE_LAYER) {
        sFeckMenu *pMenu = FeckLibCurrentMenu();

        pMenu->pCurrentLayer = (sFeckObjectLayer *) gFeckLibVar.pCurrentObj;
    }
}

/*
================
ScriptFnFeckSetLinkMode

Script function: sets which of the links between the menus count
================
*/
void ScriptFnFeckSetLinkMode(sScriptParameters *pParams)
{
    s32 linkMode = pParams->uParameters.scInt[0];

    FeckLibInputSetLinkMode(linkMode);
}

/*
================
ScriptFnFeckGetLinkMode

Script function: which of them count
================
*/
s32 ScriptFnFeckGetLinkMode(sScriptParameters *pParams)
{
    s32 linkMode;

    linkMode = FeckLibInputGetLinkMode();

    return linkMode;
}

/*
================
FeckRegisterScripts

Tells the script system about the functions of this file
================
*/
void FeckRegisterScripts(void)
{
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETPOS, ScriptFnFeckObjSetPos);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETU, ScriptFnFeckObjGetU);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETV, ScriptFnFeckObjGetV);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETU, ScriptFnFeckObjSetU);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETV, ScriptFnFeckObjSetV);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETX, ScriptFnFeckObjGetX);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETY, ScriptFnFeckObjGetY);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKGETMENU, ScriptFnFeckGetMenu);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKSWITCHMENU, ScriptFnFeckSwitchMenu);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETCOLOUR, ScriptFnFeckObjSetColour);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETCOLOUR, ScriptFnFeckObjGetColour);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETSTATE, ScriptFnFeckObjSetState);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETSTATE, ScriptFnFeckObjGetState);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETTEXTNUM, ScriptFnFeckObjSetTextNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETTEXTNUM, ScriptFnFeckObjGetTextNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETROTANGLE, ScriptFnFeckObjSetRotAngle);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETROTANGLE, ScriptFnFeckObjGetRotAngle);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETANIMNUM, ScriptFnFeckObjSetAnimNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETANIMNUM, ScriptFnFeckObjGetAnimNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETSKELNUM, ScriptFnFeckObjSetSkelNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETSKELNUM, ScriptFnFeckObjGetSkelNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETSKINNUM, ScriptFnFeckObjSetSkinNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETSKINNUM, ScriptFnFeckObjGetSkinNum);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETFONTBOX, ScriptFnFeckObjSetFontBox);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKGETCURRENTOPTION, ScriptFnFeckGetCurrentOption);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKSETCURRENTOPTION, ScriptFnFeckSetCurrentOption);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJGETTAG, ScriptFnFeckObjGetTag);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKSETOPTIONGREY, ScriptFnFeckSetOptionGrey);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKMENUCLOCK, ScriptFnFeckMenuClock);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKOBJSETCURRENTLAYER, ScriptFnFeckObjSetCurrentLayer);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKKEYPRESSED, ScriptFnFeckKeyPressed);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKSETACTIVEPAD, ScriptFnFeckSetActivePad);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKISBUTTONHIT, ScriptFnFeckIsButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKISFIREBUTTONHIT, FeckLibInputIsFireButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKISBACKBUTTONHIT, FeckLibInputIsBackButtonHit);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKACTIVATEPAD, ScriptFnFeckActivatePad);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKISPADACTIVE, ScriptFnFeckIsPadActive);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKGETLINKMODE, ScriptFnFeckGetLinkMode);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKSETLINKMODE, ScriptFnFeckSetLinkMode);
}
