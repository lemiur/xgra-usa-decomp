// FeckEd.c -- the menu library's editing functions: adds, copies and frees menus, objects and their states

#include "common.h"
#include "maths/inc/vecmat.h"
#include "input/inc/input.h"
#include "utility/inc/Utility.h"

/*
================
FeckLibAddMenu

Makes a new menu, and opens it. bSetupNew gives it two layers
================
*/
sFeckMenu *FeckLibAddMenu(char *pName, bool bSetupNew, u32 menuTag, u32 *pObjectTag)
{
    sFeckLibResClass *pRes = &gFeckLibResVar;    // unused in the original as well
    sFeckMenu *pMenu;

    pMenu = NULL;
    MemBlockAllocLoAlign((memHandle *) &pMenu, sizeof(*pMenu) + 16, 4);

    memset(pMenu, 0, sizeof(*pMenu));

    if (menuTag > gFeckLibResVar.pFeckProject->numMenus) {
        gFeckLibResVar.pFeckProject->numMenus = menuTag;
    }

    gFeckLibResVar.pFeckProject->pMenuArray[menuTag] = pMenu;
    gFeckLibVar.currentMenu = menuTag;
    gFeckLibVar.previousMenu = 0;

    strcpy(pMenu->name, pName);
    pMenu->menuTag = menuTag;
    pMenu->shadowDirection = 135.0f;

    gFeckLibVar.pPrevMenu = NULL;
    gFeckLibVar.previousMenu = 0;
    gFeckLibVar.pCurrentMenu = pMenu;
    gFeckLibVar.currentMenu = menuTag;

    if (bSetupNew) {
        sFeckObjectLayer *pLayer;

        pLayer = (sFeckObjectLayer *) FeckLibNewObject(FECK_OBJ_TYPE_LAYER, "Background", true, (*pObjectTag)++);
        FeckLibLinkAddObject((sFeckObject *) pLayer);
        pLayer->state[0].colour = 0xFF001010;
        pLayer->objHead.tag = 5000;

        pLayer = (sFeckObjectLayer *) FeckLibNewObject(FECK_OBJ_TYPE_LAYER, "Foreground", true, (*pObjectTag)++);
        FeckLibLinkAddObject((sFeckObject *) pLayer);
        pLayer->state[0].colour = 0xFFFFFF;
        pLayer->objHead.tag = 5001;

        pMenu->pCurrentLayer = pLayer;
    }

    return pMenu;
}

/*
================
FeckLibFreeMenu

Frees a menu with its objects
================
*/
void FeckLibFreeMenu(sFeckMenu *pDeleteMenu)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckObject *pObj;
    sFeckObject *pNextObj;
    s32 i;

    if (gFeckLibResVar.pFeckProject) {
        for (i = 0; i < 512; i++) {
            if (pDeleteMenu == gFeckLibResVar.pFeckProject->pMenuArray[i]) {
                gFeckLibResVar.pFeckProject->pMenuArray[i] = NULL;
                break;
            }
        }
    }

    pG->pCurrentMenu = pDeleteMenu;

    pObj = pDeleteMenu->pLayerLst;
    while (pObj) {
        pNextObj = pObj->pNext;
        FeckLibFreeObject(pObj);
        pObj = pNextObj;
    }

    if (pDeleteMenu == pG->pCurrentMenu) {
        FeckLibSetCurrentMenuIdx(0);
        FeckLibSetCurrentMenuIdx(0);
    }

    MemBlockFree((memHandle *) &pDeleteMenu);
}

/*
================
FeckLibInitialNewObject

Gives a new object its first state. It is white, and has a fixed place
================
*/
void FeckLibInitialNewObject(sFeckObject *pObj)
{
    pObj->colour = 0xFFFFFFFF;
    pObj->numStates = 0;

    switch (pObj->type) {
    case FECK_OBJ_TYPE_TEXT: {
        sFeckObjectText *pT = (sFeckObjectText *) pObj;

        pObj->numStates = 1;

        pT->fontNum = 0;
        pT->horizJustify = FONT_JUSTIFY_CENTRE;
        pT->translationNumber = 0;
        pT->vertJustify = FONT_V_CENTRE;
        pT->bNonProportional = 0;
        pT->horizSpacing = 1;
        pT->vertSpacing = 1;
        pT->widthScale = 100;

        pT->scrollOffset.x = pT->scrollOffset.y = 0.0f;

        pT->state[0].height = 0;
        pT->state[0].zoom = 100;
        pT->state[0].colour = 0xFFFFFFFF;
        pT->state[0].scrollRate.x = 0.0f;
        pT->state[0].scrollRate.y = 0.0f;
        pT->state[0].vert[0].x = 10.0f;
        pT->state[0].vert[0].y = 10.0f;
        pT->state[0].vert[1].x = 210.0f;
        pT->state[0].vert[1].y = 10.0f;
        pT->state[0].vert[2].x = 10.0f;
        pT->state[0].vert[2].y = 160.0f;
        pT->state[0].vert[3].x = 210.0f;
        pT->state[0].vert[3].y = 160.0f;
        break;
    }
    case FECK_OBJ_TYPE_LAYER: {
        sFeckObjectLayer *pL = (sFeckObjectLayer *) pObj;

        pObj->objectFlags &= ~FECK_OBJ_COLOURS_CHILDREN;
        pObj->objectFlags |= FECK_OBJ_FULL_SCREEN;
        pObj->objectFlags |= 2;
        pObj->numStates = 1;

        pL->state[0].colour = 0xFFFFFFFF;

        pL->state[0].vert[0].x = 0.0f;
        pL->state[0].vert[0].y = 0.0f;
        pL->state[0].vert[1].x = 640.0f;
        pL->state[0].vert[1].y = 0.0f;
        pL->state[0].vert[2].x = 0.0f;
        pL->state[0].vert[2].y = 512.0f;
        pL->state[0].vert[3].x = 640.0f;
        pL->state[0].vert[3].y = 512.0f;
        break;
    }
    case FECK_OBJ_TYPE_SPRITE:
        break;
    case FECK_OBJ_TYPE_ANIM: {
        sFeckObjectAnim *pA = (sFeckObjectAnim *) pObj;

        pObj->numStates = 1;

        pA->state[0].colour = 0xFFFFFFFF;
        pA->state[0].vert[0].x = 100.0f;
        pA->state[0].vert[0].y = 100.0f;
        pA->state[0].vert[1].x = 300.0f;
        pA->state[0].vert[1].y = 100.0f;
        pA->state[0].vert[2].x = 100.0f;
        pA->state[0].vert[2].y = 200.0f;
        pA->state[0].vert[3].x = 300.0f;
        pA->state[0].vert[3].y = 200.0f;

        pA->state[0].origin.x = 0.0f;
        pA->state[0].origin.y = 0.0f;
        pA->state[0].origin.z = 200.0f;

        Mat33_SetIdentity(&pA->state[0].rotMat);
        break;
    }
    case FECK_OBJ_TYPE_MODEL: {
        sFeckObjectModel *pM = (sFeckObjectModel *) pObj;

        pObj->numStates = 1;

        pM->state[0].vert[0].x = 100.0f;
        pM->state[0].vert[0].y = 100.0f;
        pM->state[0].vert[1].x = 300.0f;
        pM->state[0].vert[1].y = 100.0f;
        pM->state[0].vert[2].x = 100.0f;
        pM->state[0].vert[2].y = 200.0f;
        pM->state[0].vert[3].x = 300.0f;
        pM->state[0].vert[3].y = 200.0f;

        pM->state[0].origin.x = 0.0f;
        pM->state[0].origin.y = 0.0f;
        pM->state[0].origin.z = 200.0f;

        Mat33_SetIdentity(&pM->state[0].rotMat);
        break;
    }
    }
}

/*
================
FeckLibCalcTag

Makes a tag from a name
================
*/
u32 FeckLibCalcTag(char *pName)
{
    u32 hashCode = 0;
    char buffer[512];

    if (pName) {
        u32 i;
        u32 ch;
        u32 length;
        u32 randVal;

        strcpy(buffer, pName);

        strupr(buffer);

        length = strlen(buffer);
        randVal = length;

        for (i = 0; i < length; i++) {
            randVal = randVal * 12345 + 1;
            ch = buffer[i];
            ch <<= randVal & 7;

            hashCode += ch;
        }
    }

    return hashCode;
}

/*
================
FeckLibLinkAddObject

Adds an object at the end of the current layer, or a layer at the end of the menu
================
*/
void FeckLibLinkAddObject(sFeckObject *pObj)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckMenu *pMenu;
    eFeckObjectType type;
    sFeckObjectLayer *pLyr;
    sFeckObject *pLook;
    sFeckObject *pTail;

    type = pObj->type;

    pTail = NULL;

    pMenu = pG->pCurrentMenu;

    if (type == FECK_OBJ_TYPE_LAYER) {
        pMenu->pCurrentLayer = (sFeckObjectLayer *) pObj;
    }

    pLyr = pMenu->pCurrentLayer;

    if (type == FECK_OBJ_TYPE_LAYER) {
        pLook = pMenu->pLayerLst;
    } else {
        pLook = pLyr->pObjectLst;
    }

    while (pLook) {
        pTail = pLook;
        pLook = pLook->pNext;
    }

    if (pTail) {
        pTail->pNext = pObj;
    } else {
        if (type == FECK_OBJ_TYPE_LAYER) {
            pMenu->pLayerLst = pObj;
        } else {
            pLyr->pObjectLst = pObj;
        }
    }
}

/*
================
FeckLibNewObject

Makes a new object of a type
================
*/
sFeckObject *FeckLibNewObject(eFeckObjectType type, char *pName, bool bSetupNew, u32 objectTag)
{
    sFeckObject *pObj;

    pObj = NULL;

    switch (type) {
    case FECK_OBJ_TYPE_TEXT:
        MemBlockAllocLo((memHandle *) &pObj, sizeof(sFeckObjectText));
        memset(pObj, 0, sizeof(sFeckObjectText));
        break;
    case FECK_OBJ_TYPE_SPRITE:
        MemBlockAllocLo((memHandle *) &pObj, sizeof(sFeckObjectSprite));
        memset(pObj, 0, sizeof(sFeckObjectSprite));
        break;
    case FECK_OBJ_TYPE_ANIM:
        MemBlockAllocLo((memHandle *) &pObj, sizeof(sFeckObjectAnim));
        memset(pObj, 0, sizeof(sFeckObjectAnim));
        break;
    case FECK_OBJ_TYPE_MODEL:
        MemBlockAllocLo((memHandle *) &pObj, sizeof(sFeckObjectModel));
        memset(pObj, 0, sizeof(sFeckObjectModel));
        break;
    case FECK_OBJ_TYPE_LAYER:
        MemBlockAllocLo((memHandle *) &pObj, sizeof(sFeckObjectLayer));
        memset(pObj, 0, sizeof(sFeckObjectLayer));
        break;
    }

    strcpy(pObj->name, pName);
    pObj->type = type;
    pObj->tag = objectTag;
    if (bSetupNew) {
        FeckLibInitialNewObject(pObj);
    }

    return pObj;
}

/*
================
FeckLibDelState

Takes the state that an object is in away from it. The last one stays
================
*/
void FeckLibDelState(sFeckObject *pObj)
{
    if (pObj->numStates < 2) {
        return;
    }
    switch (pObj->type) {
    case FECK_OBJ_TYPE_MODEL: {
        sFeckObjectModel *pM = (sFeckObjectModel *) pObj;

        if ((unsigned int) pObj->state < pObj->numStates - 1) {
            memmove(&pM->state[(int) pObj->state], &pM->state[(int) pObj->state + 1],
                    (pObj->numStates - (int) pObj->state - 1) * sizeof(pM->state[0]));
        } else {
            FeckLibSetStateNoPrev(pObj, pObj->numStates - 2.0f);
        }

        pObj->numStates--;
        break;
    }
    case FECK_OBJ_TYPE_ANIM: {
        sFeckObjectAnim *pA = (sFeckObjectAnim *) pObj;

        if ((unsigned int) pObj->state < pObj->numStates - 1) {
            memmove(&pA->state[(int) pObj->state], &pA->state[(int) pObj->state + 1],
                    (pObj->numStates - (int) pObj->state - 1) * sizeof(pA->state[0]));
        } else {
            FeckLibSetStateNoPrev(pObj, pObj->numStates - 2.0f);
        }

        pObj->numStates--;
        break;
    }
    case FECK_OBJ_TYPE_SPRITE: {
        sFeckObjectSprite *pS = (sFeckObjectSprite *) pObj;

        if ((unsigned int) pObj->state < pObj->numStates - 1) {
            memmove(&pS->state[(int) pObj->state], &pS->state[(int) pObj->state + 1],
                    (pObj->numStates - (int) pObj->state - 1) * sizeof(pS->state[0]));
        } else {
            FeckLibSetStateNoPrev(pObj, pObj->numStates - 2.0f);
        }

        pObj->numStates--;
        break;
    }
    case FECK_OBJ_TYPE_TEXT: {
        sFeckObjectText *pT = (sFeckObjectText *) pObj;

        if ((unsigned int) pObj->state < pObj->numStates - 1) {
            memmove(&pT->state[(int) pObj->state], &pT->state[(int) pObj->state + 1],
                    (pObj->numStates - (int) pObj->state - 1) * sizeof(pT->state[0]));
        } else {
            FeckLibSetStateNoPrev(pObj, pObj->numStates - 2.0f);
        }

        pObj->numStates--;
        break;
    }
    case FECK_OBJ_TYPE_LAYER: {
        sFeckObjectLayer *pL = (sFeckObjectLayer *) pObj;

        if ((unsigned int) pObj->state < pObj->numStates - 1) {
            memmove(&pL->state[(int) pObj->state], &pL->state[(int) pObj->state + 1],
                    (pObj->numStates - (int) pObj->state - 1) * sizeof(pL->state[0]));
        } else {
            FeckLibSetStateNoPrev(pObj, pObj->numStates - 2.0f);
        }

        pObj->numStates--;
        break;
    }
    }
}

/*
================
FeckLibFreeObject

Frees an object, and takes it out of its list. A layer is freed with its objects
================
*/
sFeckObject *FeckLibFreeObject(sFeckObject *pDeleteObj)
{
    sFeckLibClass *pG = &gFeckLibVar;
    sFeckMenu *pMenu;
    sFeckObjectLayer *pLyr;
    sFeckObject *pObj;
    sFeckObject *pPrev;
    sFeckObject *pNext;
    bool bCurrentLayerGone;
    bool bLayer;

    pPrev = NULL;
    bCurrentLayerGone = false;
    bLayer = false;

    pMenu = pG->pCurrentMenu;
    pLyr = pMenu->pCurrentLayer;
    pNext = pDeleteObj->pNext;

    if (pDeleteObj->type == FECK_OBJ_TYPE_LAYER) {
        sFeckObjectLayer *pL = (sFeckObjectLayer *) pDeleteObj;
        sFeckObject *pO = pL->pObjectLst;
        sFeckObject *pNO;

        while (pO) {
            pNO = pO->pNext;
            FeckLibFreeObject(pO);
            pO = pNO;
        }

        bLayer = true;
        if (!(pDeleteObj == (sFeckObject *) pLyr && !pDeleteObj->pNext && pMenu->pLayerLst == pDeleteObj)) {
            if (pDeleteObj == (sFeckObject *) pLyr) {
                bCurrentLayerGone = true;
            }
        }

        pObj = pMenu->pLayerLst;
    } else {
        if (pLyr) {
            pObj = pLyr->pObjectLst;
        } else {
            pObj = NULL;
        }
    }

    while (pObj && pObj != pDeleteObj) {
        pPrev = pObj;
        pObj = pObj->pNext;
    }

    MemBlockFree((memHandle *) &pDeleteObj);

    if (pPrev) {
        pPrev->pNext = pNext;
    } else {
        if (bLayer) {
            pMenu->pLayerLst = pNext;
        } else {
            pLyr->pObjectLst = pNext;
        }
    }

    if (bCurrentLayerGone) {
        pMenu->pCurrentLayer = (sFeckObjectLayer *) pMenu->pLayerLst;
    }

    return pObj;
}

/*
================
FeckLibSpriteInitState

Sets up a state of a sprite
================
*/
void FeckLibSpriteInitState(sFeckObjectSpriteState *pState, sFeckTexture *pTex, s32 x, s32 y, s32 width, s32 height)
{
    *(s32 *) &pState->colour = -1;

    pState->pTexture = pTex;

    pState->aboutX = 0.0f;
    pState->aboutY = 0.0f;
    pState->rotAngle = 0.0f;
    pState->height = 0;

    pState->vert[0].x = x;
    pState->vert[0].y = y;

    pState->vert[1].x = (float) x + width;
    pState->vert[1].y = y;

    pState->vert[2].x = x;
    pState->vert[2].y = (float) y + height;

    pState->vert[3].x = (float) x + width;
    pState->vert[3].y = (float) y + height;

    pState->spares[0] = pState->spares[1] = 0;

    pState->uOffset = pState->vOffset = pState->aboutX;
}

/*
================
FeckLibSpriteAddState

Adds a state to a sprite, and goes to it. False if it has 16 already
================
*/
bool FeckLibSpriteAddState(sFeckObjectSprite *pSprite, sFeckObjectSpriteState *pState)
{
    sFeckObjectSpriteState *pDstState;
    s32 numStates = pSprite->objHead.numStates;

    if (numStates >= 16) {
        return false;
    }

    pDstState = &pSprite->state[numStates];

    memcpy(pDstState, pState, sizeof(*pDstState));

    FeckLibSetStateNoPrev((sFeckObject *) pSprite, numStates);

    pSprite->objHead.numStates++;

    return true;
}

/*
================
FeckLibTextAddState

The same for a text
================
*/
bool FeckLibTextAddState(sFeckObjectText *pTextObj, sFeckObjectTextState *pState)
{
    sFeckObjectTextState *pDstState;
    s32 state = pTextObj->objHead.numStates;

    if (state >= 16) {
        return false;
    }

    pDstState = &pTextObj->state[state];

    memcpy(pDstState, pState, sizeof(*pDstState));

    pTextObj->objHead.state = state;
    FeckLibSetStateNoPrev((sFeckObject *) pTextObj, state);

    pTextObj->objHead.numStates++;

    return true;
}

/*
================
FeckLibAnimAddState

The same for an animation
================
*/
bool FeckLibAnimAddState(sFeckObjectAnim *pAnim, sFeckObjectAnimState *pState)
{
    sFeckObjectAnimState *pDstState;
    s32 numStates = pAnim->objHead.numStates;

    if (numStates >= 16) {
        return false;
    }

    pDstState = &pAnim->state[numStates];

    memcpy(pDstState, pState, sizeof(*pDstState));

    FeckLibSetStateNoPrev((sFeckObject *) pAnim, numStates);

    pAnim->objHead.numStates++;

    return true;
}

/*
================
FeckLibModelAddState

The same for a model
================
*/
bool FeckLibModelAddState(sFeckObjectModel *pModel, sFeckObjectModelState *pState)
{
    sFeckObjectModelState *pDstState;
    s32 numStates = pModel->objHead.numStates;

    if (numStates >= 16) {
        return false;
    }

    pDstState = &pModel->state[numStates];

    memcpy(pDstState, pState, sizeof(*pDstState));

    FeckLibSetStateNoPrev((sFeckObject *) pModel, numStates);

    pModel->objHead.numStates++;

    return true;
}

/*
================
FeckLibLayerAddState

The same for a layer
================
*/
bool FeckLibLayerAddState(sFeckObjectLayer *pLayer, sFeckObjectLayerState *pState)
{
    sFeckObjectLayerState *pDstState;
    s32 numStates = pLayer->objHead.numStates;

    if (numStates >= 16) {
        return false;
    }

    pDstState = &pLayer->state[numStates];

    memcpy(pDstState, pState, sizeof(*pDstState));

    FeckLibSetStateNoPrev((sFeckObject *) pLayer, numStates);

    pLayer->objHead.numStates++;

    return true;
}

/*
================
FeckLibAddState

Adds a copy of the state that an object is in
================
*/
bool FeckLibAddState(sFeckObject *pObj)
{
    switch (pObj->type) {
    case FECK_OBJ_TYPE_SPRITE: {
        sFeckObjectSprite *pS = (sFeckObjectSprite *) pObj;

        if (pObj->numStates < 16) {
            sFeckObjectSpriteState state;

            memcpy(&state, &pS->state[(int) pObj->state], sizeof(state));

            return FeckLibSpriteAddState(pS, &state);
        }
        break;
    }
    case FECK_OBJ_TYPE_TEXT: {
        sFeckObjectText *pT = (sFeckObjectText *) pObj;

        if (pObj->numStates < 16) {
            sFeckObjectTextState state;

            memcpy(&state, &pT->state[(int) pObj->state], sizeof(state));

            return FeckLibTextAddState(pT, &state);
        }
        break;
    }
    case FECK_OBJ_TYPE_ANIM: {
        sFeckObjectAnim *pA = (sFeckObjectAnim *) pObj;

        if (pObj->numStates < 16) {
            sFeckObjectAnimState state;

            memcpy(&state, &pA->state[(int) pObj->state], sizeof(state));

            return FeckLibAnimAddState(pA, &state);
        }
        break;
    }
    case FECK_OBJ_TYPE_MODEL: {
        sFeckObjectModel *pA = (sFeckObjectModel *) pObj;

        if (pObj->numStates < 16) {
            sFeckObjectModelState state;

            memcpy(&state, &pA->state[(int) pObj->state], sizeof(state));

            return FeckLibModelAddState(pA, &state);
        }
        break;
    }
    case FECK_OBJ_TYPE_LAYER: {
        sFeckObjectLayer *pL = (sFeckObjectLayer *) pObj;

        if (pObj->numStates < 16) {
            sFeckObjectLayerState state;

            memcpy(&state, &pL->state[(int) pObj->state], sizeof(state));

            return FeckLibLayerAddState(pL, &state);
        }
        break;
    }
    }

    return false;
}

/*
================
FeckLibLayerInitState

Sets up a state of a layer
================
*/
void FeckLibLayerInitState(sFeckObjectLayerState *pState, sFeckTexture *pTex, s32 x, s32 y, s32 width, s32 height)
{
    pState->colour = 0xFFFFFFFF;

    pState->pTexture = pTex;

    pState->vert[0].x = x;
    pState->vert[0].y = y;

    pState->vert[1].x = (float) x + width;
    pState->vert[1].y = y;

    pState->vert[2].x = x;
    pState->vert[2].y = (float) y + height;

    pState->vert[3].x = (float) x + width;
    pState->vert[3].y = (float) y + height;
}

/*
================
FeckLibTextInitState

Sets up a state of a text
================
*/
void FeckLibTextInitState(sFeckObjectTextState *pState, s32 x, s32 y, s32 width, s32 height)
{
    *(s32 *) &pState->colour = -1;

    pState->vert[0].x = x;
    pState->vert[0].y = y;

    pState->vert[1].x = (float) x + width;
    pState->vert[1].y = y;

    pState->vert[2].x = x;
    pState->vert[2].y = (float) y + height;

    pState->vert[3].x = (float) x + width;
    pState->vert[3].y = (float) y + height;
}

/*
================
FeckLibMoveObject

Moves an object back or forward by one place in its layer. In pO are the object, in the middle, and the two on each side
================
*/
void FeckLibMoveObject(sFeckMenu *pMenu, sFeckObject *pObj, bool bMoveBack)
{
    sFeckObject *pO[5];
    sFeckObjectLayer *pLyr;

    if (!pMenu || !pMenu->pCurrentLayer || !pObj || !pMenu->pCurrentLayer->pObjectLst
            || !pMenu->pCurrentLayer->pObjectLst->pNext) {
        return;
    }

    pLyr = pMenu->pCurrentLayer;

    if (bMoveBack && pObj == pLyr->pObjectLst) {
        return;
    }

    if (bMoveBack == false && !pObj->pNext) {
        return;
    }

    pO[3] = NULL;
    pO[2] = NULL;
    pO[1] = NULL;
    pO[0] = NULL;
    pO[4] = pLyr->pObjectLst;

    while (pO[2] != pObj) {
        pO[0] = pO[1];
        pO[1] = pO[2];
        pO[2] = pO[3];
        pO[3] = pO[4];
        if (pO[4]) {
            pO[4] = pO[4]->pNext;
        } else {
            pO[4] = NULL;
        }
    }

    if (bMoveBack) {
        if (!pO[0]) {
            pLyr->pObjectLst = pO[2];
        } else {
            pO[0]->pNext = pO[2];
        }
        if (pO[1]) {
            pO[1]->pNext = pO[3];
        }
        if (pO[2]) {
            pO[2]->pNext = pO[1];
        }
        return;
    }

    if (!pO[1]) {
        pLyr->pObjectLst = pO[3];
    }
    if (pO[1]) {
        pO[1]->pNext = pO[3];
    }
    if (pO[2]) {
        pO[2]->pNext = pO[4];
    }
    if (pO[3]) {
        pO[3]->pNext = pO[2];
    }
}

/*
================
FeckLibMoveLayer

The same for a layer in its menu
================
*/
void FeckLibMoveLayer(sFeckMenu *pMenu, sFeckObject *pObj, bool bMoveBack)
{
    sFeckObject *pO[5];

    if (!pMenu || !pMenu->pCurrentLayer || !pObj || !pMenu->pLayerLst || !pMenu->pLayerLst->pNext) {
        return;
    }

    if (bMoveBack && pObj == pMenu->pLayerLst) {
        return;
    }

    if (bMoveBack == false && !pObj->pNext) {
        return;
    }

    pO[3] = NULL;
    pO[2] = NULL;
    pO[1] = NULL;
    pO[0] = NULL;
    pO[4] = pMenu->pLayerLst;

    while (pO[2] != pObj) {
        pO[0] = pO[1];
        pO[1] = pO[2];
        pO[2] = pO[3];
        pO[3] = pO[4];
        if (pO[4]) {
            pO[4] = pO[4]->pNext;
        } else {
            pO[4] = NULL;
        }
    }

    if (bMoveBack) {
        if (!pO[0]) {
            pMenu->pLayerLst = pO[2];
        } else {
            pO[0]->pNext = pO[2];
        }
        if (pO[1]) {
            pO[1]->pNext = pO[3];
        }
        if (pO[2]) {
            pO[2]->pNext = pO[1];
        }
        return;
    }

    if (!pO[1]) {
        pMenu->pLayerLst = pO[3];
    }
    if (pO[1]) {
        pO[1]->pNext = pO[3];
    }
    if (pO[2]) {
        pO[2]->pNext = pO[4];
    }
    if (pO[3]) {
        pO[3]->pNext = pO[2];
    }
}

/*
================
FeckLibSetTexture

Sets the texture of an object, for its state or for all of them
================
*/
void FeckLibSetTexture(sFeckObject *pObj, sFeckTexture *pTexture, bool bAllStates)
{
    sFeckTexture **pWrite;
    s32 state;

    if (bAllStates) {
        state = 0;
    } else {
        state = (int) pObj->state;
    }

    do {
        switch (pObj->type) {
        case FECK_OBJ_TYPE_LAYER: {
            sFeckObjectLayer *pL;

            pL = (sFeckObjectLayer *) pObj;
            pWrite = &pL->state[state].pTexture;
            break;
        }
        case FECK_OBJ_TYPE_SPRITE: {
            sFeckObjectSprite *pS;

            pS = (sFeckObjectSprite *) pObj;
            pWrite = &pS->state[state].pTexture;
            break;
        }
        default:
            return;
        }
        *pWrite = pTexture;
    } while (bAllStates && ++state < pObj->numStates);
}
