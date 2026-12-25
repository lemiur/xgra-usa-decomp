// FeckLib.c -- the menu library: runs a menu's layers, objects, options and scripts, and switches between menus

#include "common.h"
#include "utility/inc/Utility.h"
#include "input/inc/input.h"
#include "maths/inc/vecmat.h"

f32 defaultVerts128[8] = { 100.0f, 228.0f, 228.0f, 228.0f, 100.0f, 100.0f, 228.0f, 100.0f };
sFeckLibClass gFeckLibVar;

/*
================
FeckLibTest

Runs the menus alone until start is pressed, for a test
================
*/
void FeckLibTest(void)
{
    bool bExit = false;

    do {
        DebugPrintf(4, "Welcome to the Feck Sys Tester...\n\n");

        FeckLibInit();

        FeckLibSetCurrentMenu(FeckLibResGetStartMenuIdx());

        while (bExit == false) {
            InputPadClearHitsAllPads();
            InputPadUpdateState();
            bExit = InputPadIsButtonHit(0, PAD_START);

            FeckLibProcess();
        }

        FeckLibTerm();
    } while (bExit == false);
}

/*
================
FeckLibExecuteScript

Runs a script of an object
================
*/
void FeckLibExecuteScript(sFeckObject *pObj, sScript *pScript)
{
    if (pScript) {
        sScriptInstance scriptInst;

        scriptInst.numObjectVars = 0;
        scriptInst.pObject = NULL;
        scriptInst.pObjectVars = NULL;

        gFeckLibVar.pCurrentObj = pObj;

        ScriptExecute(&scriptInst, pScript);
    }
}

/*
================
FeckLibProcessObjectState

Goes on with the change of an object from one state to another. renderFrac goes from 0 to 1
================
*/
void FeckLibProcessObjectState(sFeckObject *pObj)
{
    sFeckLibClass *pG = &gFeckLibVar;

    if (pObj->renderFrac < 1.0f) {
        f32 optionFade = FeckLibResGetOptionFade();

        if (optionFade > 0.0f) {
            pObj->renderFrac += pG->frameTimeMS / optionFade;
        } else {
            pObj->renderFrac += 0.08f;
        }

        if (pObj->renderFrac > 1.0f) {
            pObj->renderFrac = 1.0f;
        }
    }
}

/*
================
FeckLibProcessObjectScripts

Runs the script that an object has for an event
================
*/
void FeckLibProcessObjectScripts(sFeckObject *pObj, eFeckLibScriptEvents event)
{
    if (pObj->events[event].eventEnabled) {
        sScript *pScript = pObj->events[event].script;

        if (pScript) {
            FeckLibExecuteScript(pObj, pScript);
        }
    }
}

/*
================
FeckLibProcessLayer

Does nothing
================
*/
void FeckLibProcessLayer(sFeckObjectLayer *pLayer)
{
}

/*
================
FeckLibProcessObjects

Runs the scripts of all objects of the menu, and goes on with their changes of state. When the menu is new it also runs those for its
start
================
*/
void FeckLibProcessObjects(void)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckObjectLayer *pLayerPtr;
    sFeckObject *pObj;
    bool bMenuChanged;
    s32 tag;

    bMenuChanged = pG->bMenuChanged;
    pG->bMenuChanged = false;

    if (pG->pCurrentMenu) {
        pLayerPtr = (sFeckObjectLayer *) pG->pCurrentMenu->pLayerLst;
        while (pLayerPtr) {
            pG->pCurrentLayer = pLayerPtr;

            FeckLibProcessLayer(pLayerPtr);

            if (bMenuChanged) {
                FeckLibProcessObjectScripts((sFeckObject *) pLayerPtr, FECKLIB_EVENT_PRE_DISPLAY);
            }

            pObj = pLayerPtr->pObjectLst;
            while (pObj) {
                pG->pCurrentObj = pObj;

                if (bMenuChanged) {
                    FeckLibProcessObjectScripts(pObj, FECKLIB_EVENT_PRE_DISPLAY);
                }

                pObj = pObj->pNext;
            }
            pLayerPtr = (sFeckObjectLayer *) pLayerPtr->objHead.pNext;
        }

        pLayerPtr = (sFeckObjectLayer *) pG->pCurrentMenu->pLayerLst;
        while (pLayerPtr) {
            pG->pCurrentLayer = pLayerPtr;

            FeckLibProcessObjectScripts((sFeckObject *) pLayerPtr, FECKLIB_EVENT_PER_FRAME_PRE_DISPLAY);
            FeckLibProcessObjectState((sFeckObject *) pLayerPtr);

            pObj = pLayerPtr->pObjectLst;
            while (pObj) {
                pG->pCurrentObj = pObj;

                FeckLibProcessObjectScripts(pObj, FECKLIB_EVENT_PER_FRAME_PRE_DISPLAY);
                FeckLibProcessObjectState(pObj);
                pObj = pObj->pNext;
            }

            pLayerPtr = (sFeckObjectLayer *) pLayerPtr->objHead.pNext;
        }

        if (bMenuChanged) {
            if (pG->pCurrentMenu->pCurrentLayer
                    && pG->pCurrentMenu->pCurrentLayer->layerOptions.currentOption < pG->pCurrentMenu->pCurrentLayer->layerOptions.numOptions) {
                // tag is a script here
                tag = pG->pCurrentMenu->pCurrentLayer->layerOptions
                        .options[pG->pCurrentMenu->pCurrentLayer->layerOptions.currentOption].scriptHighlight;
                if (tag) {
                    DebugPrintf(4, "Initial Option Highlight Script Executed\n");
                    FeckLibExecuteScript(NULL, (sScript *) tag);
                }
            }
        }
    }
}

/*
================
FeckLibProcess

Runs the menus for a frame: the time, the change to another menu, the objects and the buttons
================
*/
void FeckLibProcess(void)
{
    sFeckLibClass *pG = &gFeckLibVar;
    u32 newTime;
    f32 menuFade;
    f32 optionFade;
    static f32 totalTime = 0.0f;       // unused in the original as well
    static f32 maxTotalTime = 0.0f;    // unused in the original as well

    if (pG->bInitialised == false) {
        return;
    }

restart:
    newTime = GetTimeMS();
    pG->frameTimeMS = newTime - pG->startFrameTime;

    menuFade = FeckLibResGetMenuFade();
    if (menuFade > 0.0f) {
        pG->menuFrac += pG->frameTimeMS / menuFade;
    } else {
        pG->menuFrac = 1.0f;
    }

    optionFade = FeckLibResGetOptionFade();
    if (optionFade > 0.0f) {
        pG->optionFrac += pG->frameTimeMS / optionFade;
    } else {
        pG->optionFrac = 1.0f;
    }

    pG->startFrameTime = newTime;

    if (pG->nextMenu != pG->currentMenu) {
        pG->previousMenu = pG->currentMenu;
        pG->currentMenu = pG->nextMenu;

        FeckLibSwitchMenuPtr(gFeckLibResVar.pFeckProject->pMenuArray[pG->currentMenu]);
        pG->startFrameTime = GetTimeMS();
    }

    FeckLibProcessObjects();
    if (pG->nextMenu != pG->currentMenu) {
        goto restart;
    }

    FeckLibInput();
}

/*
================
FeckLibSetStartMenu

Sets the menu to start with. Returns the old one
================
*/
s32 FeckLibSetStartMenu(s32 startMenuIdx)
{
    sFeckLibClass *pG = &gFeckLibVar;
    s32 oldValue = pG->startMenuIdx;

    pG->startMenuIdx = startMenuIdx;

    printf("Start Menu Set To %d.\n", startMenuIdx);

    return oldValue;
}

/*
================
FeckLibPreInit

Prepares the library when the program starts
================
*/
void FeckLibPreInit(void)
{
    FeckLibSetStartMenu(-1);

    FeckLibInputInit();
}

/*
================
FeckLibInit

Starts the library
================
*/
void FeckLibInit(void)
{
    sFeckLibClass *pG = &gFeckLibVar;

    pG->bInitialised = true;
    PerfMonInit(&pG->perfMon);

    FeckLibInitFrontEnd();

    FeckLibResInit();

    srand((int) GetCPUTicks());

    FeckRegisterScripts();
}

/*
================
FeckLibTerm

Ends the library
================
*/
void FeckLibTerm(void)
{
    sFeckLibClass *pG = &gFeckLibVar;

    if (pG->bInitialised) {
        XSetTexture(0, NULL);
        XSetTexture(1, NULL);
        XSetTexture(2, NULL);
        XSetTexture(3, NULL);

        FeckLibResTerm();
    }

    pG->pCurrentLayer = NULL;
    pG->pCurrentMenu = NULL;
    pG->pCurrentObj = NULL;

    pG->bInitialised = false;
}

/*
================
FeckLibInitFrontEnd

Forgets which menu is open
================
*/
bool FeckLibInitFrontEnd(void)
{
    sFeckLibClass *pG = &gFeckLibVar;

    pG->nextMenu = pG->currentMenu = pG->previousMenu = 0;
    pG->pPrevMenu = pG->pCurrentMenu = NULL;
    pG->parentMenuTag = 0;

    pG->menuFrac = pG->optionFrac = 1.0f;
    pG->startFrameTime = GetTimeMS();

    return true;
}

/*
================
FeckLibFreeFrontEnd

Frees all menus
================
*/
void FeckLibFreeFrontEnd(void)
{
    sFeckMenu *pMenu;
    s32 i;

    for (i = 0; i < 512; i++) {
        pMenu = FeckLibGetMenuTag(i);
        if (pMenu) {
            FeckLibFreeMenu(pMenu);
        }
    }
}

/*
================
FeckLibSetCurrentMenu

Goes to a menu. 0 is the first one
================
*/
void FeckLibSetCurrentMenu(s32 menuTag)
{
    if (menuTag == 0) {
        menuTag = 1;
    }
    FeckLibSwitchMenuTag(menuTag);
}

/*
================
FeckLibSetCurrentMenuIdx

Goes to a menu by its place among those that exist
================
*/
void FeckLibSetCurrentMenuIdx(s32 menuIdx)
{
    sFeckLibResClass *pRes = &gFeckLibResVar;
    s32 i;
    s32 menuTag;

    menuTag = -1;

    for (i = 0; i < 512; i++) {
        if (pRes->pFeckProject->pMenuArray[i]) {
            menuTag++;
        }

        if (menuIdx == menuTag) {
            FeckLibSwitchMenuTag(i);
            return;
        }
    }
}

/*
================
FeckLibMenuCount

How many menus there are
================
*/
s32 FeckLibMenuCount(void)
{
    if (gFeckLibResVar.pFeckProject) {
        return gFeckLibResVar.pFeckProject->numMenus;
    } else {
        return 0;
    }
}

/*
================
FeckLibGetObjectIdx

An object of a list by its place
================
*/
sFeckObject *FeckLibGetObjectIdx(sFeckObject *pObjList, s32 idx)
{
    sFeckObject *pObj = pObjList;

    while (pObj && idx-- != 0) {
        pObj = pObj->pNext;
    }

    return pObj;
}

/*
================
FeckLibGetObjectTag

An object of a list by its tag
================
*/
sFeckObject *FeckLibGetObjectTag(sFeckObject *pObjList, u32 tag)
{
    sFeckObject *pObj = pObjList;

    while (pObj) {
        if (pObj->tag == tag) {
            return pObj;
        }

        pObj = pObj->pNext;
    }

    return NULL;
}

/*
================
FeckLibGetObjectMenuTag

An object or layer of a menu by its tag
================
*/
sFeckObject *FeckLibGetObjectMenuTag(sFeckMenu *pMenu, u32 tag)
{
    sFeckObjectLayer *pLayer = (sFeckObjectLayer *) pMenu->pLayerLst;

    while (pLayer) {
        sFeckObject *pObj = pLayer->pObjectLst;

        if (pLayer->objHead.tag == tag) {
            return (sFeckObject *) pLayer;
        }

        while (pObj) {
            if (pObj->tag == tag) {
                return pObj;
            }

            pObj = pObj->pNext;
        }

        pLayer = (sFeckObjectLayer *) pLayer->objHead.pNext;
    }

    return NULL;
}

/*
================
FeckLibGetTexture

The texture of an object in a state. -1 is the state that it has now
================
*/
sFeckTexture *FeckLibGetTexture(sFeckObject *pObj, s32 state)
{
    sFeckTexture *pTexture = NULL;

    if (state == -1) {
        state = (int) pObj->state;
    }
    if (pObj->numStates > state) {
        switch (pObj->type) {
        case FECK_OBJ_TYPE_LAYER: {
            sFeckObjectLayer *pL;

            pL = (sFeckObjectLayer *) pObj;
            pTexture = pL->state[state].pTexture;
            break;
        }
        case FECK_OBJ_TYPE_SPRITE: {
            sFeckObjectSprite *pS;

            pS = (sFeckObjectSprite *) pObj;
            pTexture = pS->state[state].pTexture;
            break;
        }
        case FECK_OBJ_TYPE_TEXT:
            break;
        case FECK_OBJ_TYPE_ANIM:
        case FECK_OBJ_TYPE_MODEL:
            break;
        }
    }
    return pTexture;
}

/*
================
FeckLibGetVerts

The corners of an object in a state. -1 is the state that it has now, and -2 gives them where they are drawn: between two states, and
moved with the layer
================
*/
sVec2 *FeckLibGetVerts(sFeckObject *pObj, s32 state)
{
    sVec2 *pVerts = NULL;

    if (state == -1) {
        state = pObj->state;
    } else {
        if (state == -2) {
            static sVec2 dstVerts[4];

            FeckLibRenderLERPVerts(dstVerts, FeckLibGetVerts(pObj, pObj->state),
                    FeckLibGetVerts(pObj, pObj->prevState), pObj->renderFrac);

            FeckLibRenderMoveVerts(dstVerts, gFeckLibRenderVar.layerX, gFeckLibRenderVar.layerY);

            return dstVerts;
        }
    }
    if (pObj->numStates <= state) {
        state = 0;
    }
    if (pObj->numStates > state) {
        switch (pObj->type) {
        case FECK_OBJ_TYPE_LAYER: {
            sFeckObjectLayer *pL;

            pL = (sFeckObjectLayer *) pObj;
            pVerts = pL->state[state].vert;
            break;
        }
        case FECK_OBJ_TYPE_TEXT: {
            sFeckObjectText *pT;

            pT = (sFeckObjectText *) pObj;
            pVerts = pT->state[state].vert;
            break;
        }
        case FECK_OBJ_TYPE_SPRITE: {
            sFeckObjectSprite *pS;

            pS = (sFeckObjectSprite *) pObj;
            pVerts = pS->state[state].vert;
            break;
        }
        case FECK_OBJ_TYPE_ANIM: {
            sFeckObjectAnim *pA;

            pA = (sFeckObjectAnim *) pObj;
            pVerts = pA->state[state].vert;
            break;
        }
        case FECK_OBJ_TYPE_MODEL: {
            sFeckObjectModel *pM;

            pM = (sFeckObjectModel *) pObj;
            pVerts = pM->state[state].vert;
            break;
        }
        default:
            break;
        }
    }
    return pVerts;
}

/*
================
FeckLibNudgeObjectPos

Moves an object in the state that it has now
================
*/
void FeckLibNudgeObjectPos(sFeckObject *pObj, f32 x, f32 y)
{
    sVec2 *pV = FeckLibGetVerts(pObj, -1);

    pV[0].x += x;
    pV[0].y += y;
    pV[1].x += x;
    pV[1].y += y;
    pV[2].x += x;
    pV[2].y += y;
    pV[3].x += x;
    pV[3].y += y;
}

/*
================
FeckLibSizeOf

How much memory an object needs. It ends after the states that it has
================
*/
u32 FeckLibSizeOf(sFeckObject *pObj)
{
    s32 size;

    switch (pObj->type) {
    case FECK_OBJ_TYPE_MODEL:
        size = sizeof(sFeckObjectModel);
        size -= (16 - pObj->numStates) * sizeof(sFeckObjectModelState);
        break;
    case FECK_OBJ_TYPE_ANIM:
        size = sizeof(sFeckObjectAnim);
        size -= (16 - pObj->numStates) * sizeof(sFeckObjectAnimState);
        break;
    case FECK_OBJ_TYPE_LAYER:
        size = sizeof(sFeckObjectLayer);
        size -= (16 - pObj->numStates) * sizeof(sFeckObjectLayerState);
        break;
    case FECK_OBJ_TYPE_SPRITE:
        size = sizeof(sFeckObjectSprite);
        size -= (16 - pObj->numStates) * sizeof(sFeckObjectSpriteState);
        break;
    case FECK_OBJ_TYPE_TEXT:
        size = sizeof(sFeckObjectText);
        size -= (16 - pObj->numStates) * sizeof(sFeckObjectTextState);
        break;
    default:
        return 1;
    }

    return size;
}

/*
================
FeckLibRotatePoint

Turns a point round another one
================
*/
void FeckLibRotatePoint(f32 *x, f32 *y, f32 aboutX, f32 aboutY, f32 angleDeg)
{
    f32 xtemp;
    f32 ytemp;
    f32 cosz;
    f32 sinz;
    f32 pointX = *x - aboutX;
    f32 pointY = *y - aboutY;

    angleDeg *= ONE_DEGREE;
    cosz = cosf(angleDeg);
    sinz = sinf(angleDeg);

    xtemp = pointX * cosz + pointY * sinz;
    ytemp = pointY * cosz - pointX * sinz;

    xtemp += aboutX;
    ytemp += aboutY;

    *x = xtemp;
    *y = ytemp;
}

/*
================
FeckLibRotateVerts

Turns some points round another one
================
*/
void FeckLibRotateVerts(sVec2 *pVerts, s32 numVerts, f32 aboutX, f32 aboutY, f32 angle)
{
    if (angle != 0.0f) {
        while (--numVerts >= 0) {
            FeckLibRotatePoint(&pVerts[numVerts].x, &pVerts[numVerts].y, aboutX, aboutY, angle);
        }
    }
}

/*
================
FeckLibRotateSpriteVerts

Turns the corners of a sprite as its state says
================
*/
void FeckLibRotateSpriteVerts(sFeckObject *pObj, sVec2 *pVerts)
{
    sFeckObjectSprite *pS = (sFeckObjectSprite *) pObj;
    sFeckObjectSpriteState *pSS = &pS->state[(int) pObj->state];

    FeckLibRotateSpriteStateVerts(pSS, pVerts);
}

/*
================
FeckLibRotateSpriteStateVerts

The same for a given state. It turns round the middle, moved by aboutX and aboutY
================
*/
void FeckLibRotateSpriteStateVerts(sFeckObjectSpriteState *pSS, sVec2 *pVerts)
{
    f32 x;
    f32 y;

    x = (pVerts[1].x + pVerts[0].x) / 2.0f;
    y = (pVerts[2].y + pVerts[0].y) / 2.0f;
    x += pSS->aboutX;
    y += pSS->aboutY;

    FeckLibRotateVerts(pVerts, 4, x, y, pSS->rotAngle);
}

/*
================
FeckLibGetMenuTag

A menu by its tag
================
*/
sFeckMenu *FeckLibGetMenuTag(u32 menuTag)
{
    return gFeckLibResVar.pFeckProject->pMenuArray[menuTag];
}

/*
================
FeckLibGetMenuIdx

A menu by its place among those that exist
================
*/
sFeckMenu *FeckLibGetMenuIdx(s32 idx)
{
    sFeckLibResClass *pRes = &gFeckLibResVar;
    s32 i;
    s32 menuTag;

    menuTag = -1;

    for (i = 0; i < 512; i++) {
        if (pRes->pFeckProject->pMenuArray[i]) {
            menuTag++;
        }

        if (idx == menuTag) {
            return gFeckLibResVar.pFeckProject->pMenuArray[i];
        }
    }

    return NULL;
}

/*
================
FeckLibGetMenuName

A menu by its name
================
*/
sFeckMenu *FeckLibGetMenuName(char *pName)
{
    sFeckMenu *pMenu;
    s32 i;

    for (i = 0; i < gFeckLibResVar.pFeckProject->numMenus; i++) {
        pMenu = gFeckLibResVar.pFeckProject->pMenuArray[i];
        if (pMenu && !strcasecmp(pName, pMenu->name)) {
            return pMenu;
        }
    }

    return NULL;
}

/*
================
FeckLibGetDefaultLayer

The layer of a menu that is chosen at first, or NULL
================
*/
sFeckObjectLayer *FeckLibGetDefaultLayer(sFeckMenu *pMenu)
{
    sFeckObject *pObj;

    pObj = pMenu->pLayerLst;
    while (pObj) {
        if (pObj->objectFlags & FECK_OBJ_DEFAULT_LAYER) {
            pMenu->pCurrentLayer = (sFeckObjectLayer *) pObj;
            break;
        }
        pObj = pObj->pNext;
    }

    return (sFeckObjectLayer *) pObj;
}

/*
================
FeckLibSetDefaultLayer

Chooses that layer. False if there is none
================
*/
bool FeckLibSetDefaultLayer(sFeckMenu *pMenu)
{
    sFeckObjectLayer *pLayer;

    pLayer = FeckLibGetDefaultLayer(pMenu);
    if (pLayer) {
        pMenu->pCurrentLayer = pLayer;
    }

    return pLayer != NULL;
}

/*
================
FeckLibSwitchMenuPtr

Goes to a menu at once
================
*/
bool FeckLibSwitchMenuPtr(sFeckMenu *pMenu)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckLibResClass *pRes = &gFeckLibResVar;

    if (!pMenu) {
        return false;
    }

    DebugPrintf(0xDFFFFFFF, "Menu Changed to %s (%d)\n", pMenu->name, pMenu->menuTag);

    pG->bMenuChanged = true;
    pG->pPrevMenu = pG->pCurrentMenu;
    pG->pCurrentMenu = pMenu;

    InputPadClearHitsAllPads();

    FeckLibSetDefaultLayer(pMenu);

    if (pMenu->pCurrentLayer) {
        if (pMenu->pCurrentLayer->objHead.objectFlags & FECK_OBJ_DEFAULT_OPTION) {
            FeckLibSetCurrentOption(pMenu->pCurrentLayer->layerOptions.defaultOption, false);
        } else {
            FeckLibSetCurrentOption(pMenu->pCurrentLayer->layerOptions.currentOption, false);
        }
    }

    if (pMenu->menuFlags & 0x80) {
        pG->parentMenuTag = pMenu->menuTag;
    }

    if (pRes->pFeckProject->m_menuFade) {
        pG->menuFrac = 0.0f;
    } else {
        pG->menuFrac = 1.0f;
    }
    pG->optionFrac = 1.0f;

    return true;
}

/*
================
FeckLibGetNextObject

Goes through all layers and objects of a menu, one with each call. bRestart starts with the first
================
*/
sFeckObject *FeckLibGetNextObject(sFeckMenu *pMenu, bool bRestart)
{
    static sFeckObjectLayer *pLayer = NULL;
    static sFeckObject *pObj = NULL;
    static bool bLayer = true;
    sFeckObject *pReturn;

    if (bRestart) {
        pLayer = (sFeckObjectLayer *) pMenu->pLayerLst;
        bLayer = true;

        if (pLayer) {
            pObj = pLayer->pObjectLst;
        }
    }
    if (!pMenu || !pLayer) {
        return NULL;
    }

    if (bLayer == false) {
        if (pObj) {
            pReturn = pObj;
            pObj = pObj->pNext;
            return pReturn;
        }
    }

    bLayer = false;
    pReturn = (sFeckObject *) pLayer;
    if (pLayer) {
        pObj = pLayer->pObjectLst;
        pLayer = (sFeckObjectLayer *) pLayer->objHead.pNext;
    }

    return pReturn;
}

/*
================
FeckLibGetNextMenu

Goes through all menus, one with each call. bRestart starts with the first
================
*/
sFeckMenu *FeckLibGetNextMenu(bool bRestart)
{
    static u32 startIdx = 0;
    sFeckMenu *pMenu;
    u32 i;

    if (bRestart) {
        startIdx = 0;
    }
    if (!gFeckLibResVar.pFeckProject) {
        return NULL;
    }
    for (i = startIdx; i < gFeckLibResVar.pFeckProject->m_menuCounter; i++) {
        pMenu = gFeckLibResVar.pFeckProject->pMenuArray[i];
        startIdx++;
        if (pMenu) {
            return pMenu;
        }
    }

    return NULL;
}

/*
================
FeckLibSwitchMenu

Goes to a menu by its name, at once
================
*/
bool FeckLibSwitchMenu(char *pName)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckLibResClass *pRes = &gFeckLibResVar;
    bool bFound = false;
    s32 i;
    sFeckMenu *pMenu;

    for (i = 0; i < 512; i++) {
        pMenu = pRes->pFeckProject->pMenuArray[i];
        if (pMenu) {
            if (!strcasecmp(pName, pMenu->name)) {
                bFound = true;

                pG->nextMenu = pG->previousMenu = pG->currentMenu;
                pG->currentMenu = i;
                break;
            }
        }
    }

    if (bFound) {
        FeckLibSwitchMenuPtr(pMenu);
    }

    return bFound;
}

/*
================
FeckLibSwitchMenuTag

Goes to a menu by its tag, in the next frame. A menu can name another one that takes its place on a console
================
*/
sFeckMenu *FeckLibSwitchMenuTag(u32 menuTag)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckLibResClass *pRes = &gFeckLibResVar;
    bool bFound;
    sFeckMenu *pMenu;
    s32 divertCount;

    divertCount = 0;

divert:
    bFound = false;

    pMenu = pRes->pFeckProject->pMenuArray[menuTag];
    if (pMenu) {
        if (menuTag == pMenu->menuTag) {
            bFound = true;
            pG->nextMenu = menuTag;
        } else {
            printf("\nFeckLib WARNING: Tried to set a menu that doesnt exist!\n\n");
        }
    } else {
        printf("\nFeckLib WARNING: Tried to set a menu that doesnt exist!\n\n");
    }

    divertCount++;
    if (divertCount < 4 && bFound) {
        switch (gFeckLibResVar.pFeckProject->m_platform) {
        case 0:
            if (pMenu->divertPS2 && pMenu->divertPS2 != menuTag) {
                divertCount++;
                menuTag = pMenu->divertPS2;
                goto divert;
            }
            break;
        case 1:
            if (pMenu->divertNGC && pMenu->divertNGC != menuTag) {
                divertCount++;
                menuTag = pMenu->divertNGC;
                goto divert;
            }
            break;
        case 2:
            if (pMenu->divertXBox && pMenu->divertXBox != menuTag) {
                divertCount++;
                menuTag = pMenu->divertXBox;
                goto divert;
            }
            break;
        }
    }

    if (bFound) {
        return pMenu;
    } else {
        return NULL;
    }
}

/*
================
FeckLibSetOptionStates

Shows which option of the current layer is chosen. An option that can't be chosen is greyed out
================
*/
void FeckLibSetOptionStates(s32 option, bool bFade)
{
    sFeckMenu *pMenu = gFeckLibVar.pCurrentMenu;
    sFeckOptions *pOptions = &pMenu->pCurrentLayer->layerOptions;
    sFeckOption *pOption;
    s32 i;
    s32 o;

    pOption = &pOptions->options[option];

    if (pOption->deselectedState == pOption->selectedState) {
        for (o = 0; o < pOption->numObjects; o++) {
            if (bFade) {
                FeckLibSetState(pOption->pObject[o], MIN(pOption->selectedState, pOption->pObject[o]->numStates - 1));
            } else {
                FeckLibSetStateNoPrev(pOption->pObject[o], MIN(pOption->selectedState, pOption->pObject[o]->numStates - 1));
            }
        }
        return;
    }

    for (i = 0; i < pOptions->numOptions; i++) {
        pOption = &pOptions->options[i];
        for (o = 0; o < pOption->numObjects; o++) {
            sFeckObject *pObj = pOption->pObject[o];
            bool bGrey;

            bGrey = pOption->optionFlags & FECK_OPTION_GREY;
            if (bGrey) {
                pObj->objectFlags |= FECK_OBJ_GREYED;
            } else {
                pObj->objectFlags &= ~FECK_OBJ_GREYED;
            }

            if (option == i) {
                if (bGrey && pObj->numStates >= 3 && pOption->selectedState == 1 && pOption->deselectedState == 0) {
                    pObj->objectFlags &= ~FECK_OBJ_GREYED;
                    if (bFade) {
                        FeckLibSetState(pObj, 2.0f);
                    } else {
                        FeckLibSetStateNoPrev(pObj, 2.0f);
                    }
                } else if (bFade) {
                    FeckLibSetState(pObj, pOption->selectedState);
                } else {
                    FeckLibSetStateNoPrev(pObj, pOption->selectedState);
                }
            } else {
                if (bGrey && pObj->numStates >= 3 && pOption->selectedState == 1 && pOption->deselectedState == 0) {
                    if (bFade) {
                        FeckLibSetState(pObj, 2.0f);
                    } else {
                        FeckLibSetStateNoPrev(pObj, 2.0f);
                    }
                } else if (bFade) {
                    FeckLibSetState(pObj, pOption->deselectedState);
                } else {
                    FeckLibSetStateNoPrev(pObj, pOption->deselectedState);
                }
            }
        }
    }
}

/*
================
FeckLibSetSubOptionStates

The same for a given layer
================
*/
void FeckLibSetSubOptionStates(sFeckObjectLayer *Layer, s32 option, bool bFade)
{
    sFeckOptions *pOptions = &Layer->layerOptions;
    sFeckOption *pOption;
    s32 i;
    s32 o;

    pOption = &pOptions->options[option];

    if (pOption->deselectedState == pOption->selectedState) {
        for (o = 0; o < pOption->numObjects; o++) {
            if (bFade) {
                FeckLibSetState(pOption->pObject[o], MIN(pOption->selectedState, pOption->pObject[o]->numStates - 1));
            } else {
                FeckLibSetStateNoPrev(pOption->pObject[o], MIN(pOption->selectedState, pOption->pObject[o]->numStates - 1));
            }
        }
        return;
    }

    for (i = 0; i < pOptions->numOptions; i++) {
        pOption = &pOptions->options[i];
        for (o = 0; o < pOption->numObjects; o++) {
            sFeckObject *pObj = pOption->pObject[o];
            bool bGrey;

            bGrey = pOption->optionFlags & FECK_OPTION_GREY;
            if (bGrey) {
                pObj->objectFlags |= FECK_OBJ_GREYED;
            } else {
                pObj->objectFlags &= ~FECK_OBJ_GREYED;
            }

            if (option == i) {
                if (bGrey && pObj->numStates >= 3 && pOption->selectedState == 1 && pOption->deselectedState == 0) {
                    pObj->objectFlags &= ~FECK_OBJ_GREYED;
                    if (bFade) {
                        FeckLibSetState(pObj, 2.0f);
                    } else {
                        FeckLibSetStateNoPrev(pObj, 2.0f);
                    }
                } else if (bFade) {
                    FeckLibSetState(pObj, pOption->selectedState);
                } else {
                    FeckLibSetStateNoPrev(pObj, pOption->selectedState);
                }
            } else {
                if (bGrey && pObj->numStates >= 3 && pOption->selectedState == 1 && pOption->deselectedState == 0) {
                    if (bFade) {
                        FeckLibSetState(pObj, 2.0f);
                    } else {
                        FeckLibSetStateNoPrev(pObj, 2.0f);
                    }
                } else if (bFade) {
                    FeckLibSetState(pObj, pOption->deselectedState);
                } else {
                    FeckLibSetStateNoPrev(pObj, pOption->deselectedState);
                }
            }
        }
    }
}

/*
================
FeckLibGetOptionCount

How many options the current layer has
================
*/
s32 FeckLibGetOptionCount(void)
{
    sFeckMenu *pMenu = gFeckLibVar.pCurrentMenu;

    if (pMenu && pMenu->pCurrentLayer) {
        sFeckOptions *pOptions = &pMenu->pCurrentLayer->layerOptions;

        return pOptions->numOptions;
    }

    return 0;
}

/*
================
FeckLibGetCurrentOption

The option that is chosen
================
*/
s32 FeckLibGetCurrentOption(void)
{
    sFeckMenu *pMenu = gFeckLibVar.pCurrentMenu;

    if (pMenu && pMenu->pCurrentLayer) {
        sFeckOptions *pOptions = &pMenu->pCurrentLayer->layerOptions;

        return pOptions->currentOption;
    }

    return -1;
}

/*
================
FeckLibSetCurrentOption

Chooses an option. Goes round at the ends, and past the options that are removed. True if it is another one now
================
*/
bool FeckLibSetCurrentOption(s32 option, bool bFade)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckMenu *pMenu = gFeckLibVar.pCurrentMenu;
    sFeckOptions *pOptions = &pMenu->pCurrentLayer->layerOptions;
    sFeckOption *pOption;
    f32 newOptionFrac;
    static s32 recurseCheck = 0;
    static s32 removedDir = -10;

    // the direction in which to look for another option if this one is removed. -10 is none yet
    if (removedDir == -10) {
        if (pOptions->currentOption > option && pOptions->currentOption < pOptions->numOptions) {
            removedDir = -1;
        } else {
            removedDir = 1;
        }
    }

    newOptionFrac = pG->optionFrac;
    if (bFade) {
        if (option < 16 && option != pOptions->currentOption && pOptions->currentOption < 16) {
            newOptionFrac = 0.0f;
        }
    } else if (newOptionFrac < 1.0f) {
        newOptionFrac = 1.0f;
    }

    if (option >= pOptions->numOptions) {
        option = 0;
    } else if (option < 0) {
        option = pOptions->numOptions - 1;
    }

    pOption = &pOptions->options[option];

    if (pOption->optionFlags & FECK_OPTION_REMOVED) {
        if (recurseCheck++ >= 17) {
            option = 50;
        } else {
            return FeckLibSetCurrentOption(option + removedDir, bFade);
        }
    }

    removedDir = -10;
    recurseCheck = 0;

    if (bFade && pOption->deselectedState == pOption->selectedState && pG->optionFrac < 1.0f) {
        return false;
    }

    if (pOptions->currentOption != option && option < pOptions->numOptions) {
        pOptions->currentOption = option;
        pG->optionFrac = newOptionFrac;

        FeckLibSetOptionStates(option, bFade);

        return true;
    }

    return false;
}

/*
================
FeckLibSetState

Has an object change to another state. A layer takes its objects with it, unless they have FECK_OBJ_OWN_STATE
================
*/
void FeckLibSetState(sFeckObject *pObj, f32 state)
{
    if (state == pObj->state) {
        return;
    }

    if (pObj->numStates - 1 <= state) {
        state = pObj->numStates - 1;
        if (state < 0.0f) {
            state = 0.0f;
        }
    }
    if (pObj->renderFrac < 1.0f && state != pObj->prevState) {
        FeckLibResGetOptionFade();    // the result isn't used

        if (pObj->renderFrac > 1.0f) {
            pObj->renderFrac = 1.0f;
        }
        return;
    }
    if (pObj->renderFrac < 1.0f) {
        pObj->prevState = pObj->state;
        pObj->state = state;
        pObj->renderFrac = 1.0f - pObj->renderFrac;
    } else {
        pObj->prevState = pObj->state;
        pObj->state = state;
        pObj->renderFrac = 0.0f;
    }

    if (pObj->type == FECK_OBJ_TYPE_LAYER) {
        f32 setState;

        pObj = ((sFeckObjectLayer *) pObj)->pObjectLst;

        while (pObj) {
            if (pObj->objectFlags & FECK_OBJ_OWN_STATE) {
                pObj = pObj->pNext;
                continue;
            }
            setState = state;

            if (pObj->numStates - 1 <= setState) {
                setState = pObj->numStates - 1;
            }

            pObj->prevState = pObj->state;
            pObj->state = setState;
            pObj->renderFrac = 0.0f;

            pObj = pObj->pNext;
        }
    }
}

/*
================
FeckLibSetStateNoPrev

The same at once, without the change
================
*/
void FeckLibSetStateNoPrev(sFeckObject *pObj, f32 state)
{
    if (pObj->numStates - 1 <= state) {
        state = pObj->numStates - 1;
        if (state < 0.0f) {
            state = 0.0f;
        }
    }
    pObj->state = state;
    pObj->prevState = state;
    pObj->renderFrac = 1.0f;

    if (pObj->type == FECK_OBJ_TYPE_LAYER) {
        f32 setState;

        pObj = ((sFeckObjectLayer *) pObj)->pObjectLst;

        while (pObj) {
            if (pObj->objectFlags & FECK_OBJ_OWN_STATE) {
                pObj = pObj->pNext;
                continue;
            }
            setState = state;

            if (pObj->numStates - 1 <= setState) {
                setState = pObj->numStates - 1;
                if (setState < 0.0f) {
                    // BUG: setState is meant
                    state = 0.0f;
                }
            }
            pObj->state = setState;
            pObj->prevState = setState;
            pObj->renderFrac = 1.0f;

            pObj = pObj->pNext;
        }
    }
}

/*
================
FeckLibCurrentMenu

The menu that is open
================
*/
sFeckMenu *FeckLibCurrentMenu(void)
{
    return gFeckLibVar.pCurrentMenu;
}

/*
================
FeckLibPrevMenu

The menu that was open before
================
*/
sFeckMenu *FeckLibPrevMenu(void)
{
    return gFeckLibVar.pPrevMenu;
}

/*
================
FeckLibCurrentLayer

The layer that is chosen
================
*/
sFeckObjectLayer *FeckLibCurrentLayer(void)
{
    if (gFeckLibVar.pCurrentMenu) {
        return gFeckLibVar.pCurrentMenu->pCurrentLayer;
    } else {
        return NULL;
    }
}

/*
================
FeckLibCopyObjects

Copies a list of objects
================
*/
void FeckLibCopyObjects(sFeckObject *pObj, sFeckMenu *pMenu, bool bClone, u32 *pObjectTag)
{
    while (pObj) {
        FeckLibCopyObject(pObj, bClone, pObjectTag);

        pObj = pObj->pNext;
    }
}

/*
================
FeckLibCopyObject

Copies an object into the current menu. bClone keeps its tag, otherwise it gets the next one from pObjectTag
================
*/
sFeckObject *FeckLibCopyObject(sFeckObject *pObj, bool bClone, u32 *pObjectTag)
{
    sFeckObject *pNewObj;

    pNewObj = FeckLibNewObject(pObj->type, pObj->name, false, (*pObjectTag)++);
    FeckLibLinkAddObject(pNewObj);

    pNewObj->type = pObj->type;
    strcpy(pNewObj->name, pObj->name);

    if (bClone) {
        pNewObj->tag = pObj->tag;
    }

    memcpy(pNewObj->events, pObj->events, sizeof(pNewObj->events));

    pNewObj->objectFlags = pObj->objectFlags;
    pNewObj->colour = pObj->colour;
    pNewObj->numStates = pObj->numStates;
    pNewObj->state = pObj->state;

    switch (pObj->type) {
    case FECK_OBJ_TYPE_LAYER: {
        sFeckObjectLayer *pNewL = (sFeckObjectLayer *) pNewObj;
        sFeckObjectLayer *pL = (sFeckObjectLayer *) pObj;

        memcpy(&pNewL->spares, &pL->spares, sizeof(*pNewL) - sizeof(pNewL->objHead));

        memset(&pNewL->layerOptions, 0, sizeof(pNewL->layerOptions));
        pNewL->pObjectLst = NULL;

        FeckLibCopyObjects(pL->pObjectLst, FeckLibCurrentMenu(), bClone, pObjectTag);
        break;
    }
    case FECK_OBJ_TYPE_TEXT: {
        sFeckObjectText *pNewT = (sFeckObjectText *) pNewObj;
        sFeckObjectText *pT = (sFeckObjectText *) pObj;

        memcpy(&pNewT->translationNumber, &pT->translationNumber, sizeof(*pNewT) - sizeof(pNewT->objHead));
        break;
    }
    case FECK_OBJ_TYPE_SPRITE: {
        sFeckObjectSprite *pNewS = (sFeckObjectSprite *) pNewObj;
        sFeckObjectSprite *pS = (sFeckObjectSprite *) pObj;

        memcpy(&pNewS->spares, &pS->spares, sizeof(*pNewS) - sizeof(pNewS->objHead));
        break;
    }
    case FECK_OBJ_TYPE_ANIM: {
        sFeckObjectAnim *pNewA = (sFeckObjectAnim *) pNewObj;
        sFeckObjectAnim *pA = (sFeckObjectAnim *) pObj;

        memcpy(&pNewA->animCtrl, &pA->animCtrl, sizeof(*pNewA) - sizeof(pNewA->objHead));
        break;
    }
    case FECK_OBJ_TYPE_MODEL: {
        sFeckObjectModel *pNewM = (sFeckObjectModel *) pNewObj;
        sFeckObjectModel *pM = (sFeckObjectModel *) pObj;

        memcpy(&pNewM->pModelData, &pM->pModelData, sizeof(*pNewM) - sizeof(pNewM->objHead));
        break;
    }
    default:
        break;
    }

    return pNewObj;
}

/*
================
FeckLibDoPropagate

Copies all layers and objects that pDstMenu doesn't have from pSrcMenu
================
*/
void FeckLibDoPropagate(sFeckMenu *pSrcMenu, sFeckMenu *pDstMenu)
{
    sFeckMenu *pCurrentMenu = FeckLibCurrentMenu();
    sFeckObjectLayer *pCurrentLayer = FeckLibCurrentLayer();
    sFeckObjectLayer *pLayer;
    u32 ignore;

    ignore = 10000;

    gFeckLibVar.pCurrentMenu = pDstMenu;

    pLayer = (sFeckObjectLayer *) pSrcMenu->pLayerLst;
    while (pLayer) {
        sFeckObject *pObj = pLayer->pObjectLst;

        if (!FeckLibGetObjectMenuTag(pDstMenu, pLayer->objHead.tag)) {
            FeckLibCopyObject((sFeckObject *) pLayer, true, &ignore);
        }

        pDstMenu->pCurrentLayer = (sFeckObjectLayer *) FeckLibGetObjectTag(pDstMenu->pLayerLst, pLayer->objHead.tag);

        while (pObj) {
            if (!FeckLibGetObjectMenuTag(pDstMenu, pObj->tag)) {
                FeckLibCopyObject(pObj, true, &ignore);
            }

            pObj = pObj->pNext;
        }

        pLayer = (sFeckObjectLayer *) pLayer->objHead.pNext;
    }

    gFeckLibVar.pCurrentMenu = pCurrentMenu;
    gFeckLibVar.pCurrentMenu->pCurrentLayer = pCurrentLayer;
}

/*
================
FeckLibPropagate

Does this for all menus that the current one leads to
================
*/
void FeckLibPropagate(void)
{
    sFeckMenu *pCurrentMenu;
    sFeckMenu *pLinkMenu;
    s32 link;
    s32 option;
    sFeckObjectLayer *pLayer;
    s32 linkMode;

    linkMode = FeckLibInputGetLinkMode();

    pCurrentMenu = FeckLibCurrentMenu();
    if (pCurrentMenu) {
        for (link = 0; link < 8; link++) {
            u32 tag = pCurrentMenu->links[link].menuTag[linkMode];

            if (tag) {
                pLinkMenu = FeckLibGetMenuTag(tag);

                if (pLinkMenu) {
                    FeckLibDoPropagate(pCurrentMenu, pLinkMenu);
                }
            }
        }

        pLayer = (sFeckObjectLayer *) pCurrentMenu->pLayerLst;
        while (pLayer) {
            for (option = 0; pLayer->layerOptions.numOptions > option; option++) {
                u32 tag = pLayer->layerOptions.options[option].link.menuTag[linkMode];

                if (tag) {
                    pLinkMenu = FeckLibGetMenuTag(tag);

                    if (pLinkMenu) {
                        FeckLibDoPropagate(pCurrentMenu, pLinkMenu);
                    }
                }
            }
            pLayer = (sFeckObjectLayer *) pLayer->objHead.pNext;
        }
    }
}
