// worldsort.c -- lists of objects, sorted by their distance, and draws them

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "main/inc/xg4camera.h"

/*
================
DYNWorldAddSolidEntry

Has pFunction draw a solid object in this frame
================
*/
void DYNWorldAddSolidEntry(void *pObject, pFnRender pFunction)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;

    pWorldRender->DYNSolidBuffer[pWorldRender->DYNSolidListPosition].pObject = pObject;
    pWorldRender->DYNSolidBuffer[pWorldRender->DYNSolidListPosition].pRenderFunction = pFunction;

    pWorldRender->DYNSolidListPosition++;
}

/*
================
DYNWorldAddAlphaEntry

Has pFunction draw an object with alpha in this frame, for both cameras
================
*/
void DYNWorldAddAlphaEntry(void *pObject, pFnRender pFunction, sVec3 *pPos)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++) {
        j = pWorldRender->QSortNumEntries[i];
        pWorldRender->QSortSortBuffer[i][j].pObject = pObject;
        pWorldRender->QSortSortBuffer[i][j].pPos = pPos;
        pWorldRender->QSortSortBuffer[i][j].pRenderFunction = pFunction;

        pWorldRender->QSortNumEntries[i]++;
    }
}

/*
================
STATICWorldAddAlphaEntry

Has pFunction draw an object with alpha in this frame, for the camera that is being drawn
================
*/
void STATICWorldAddAlphaEntry(void *pObject, pFnRender pFunction, sVec3 *pPos)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    s32 i;
    s32 j;

    i = pWorldRender->cameraNum;

    j = pWorldRender->QSortNumEntries[i];
    pWorldRender->QSortSortBuffer[i][j].pObject = pObject;
    pWorldRender->QSortSortBuffer[i][j].pPos = pPos;
    pWorldRender->QSortSortBuffer[i][j].pRenderFunction = pFunction;

    pWorldRender->QSortNumEntries[i]++;
}

/*
================
DYNWorldSolidResetList

Forgets all solid objects
================
*/
void DYNWorldSolidResetList(void)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;

    pWorldRender->DYNSolidListPosition = 0;
}

/*
================
DYNWorldRenderList

Draws all solid objects. Returns how many there are
================
*/
u32 DYNWorldRenderList(void)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    u32 i;

    for (i = 0; i < pWorldRender->DYNSolidListPosition; i++) {
        pWorldRender->DYNSolidBuffer[i].pRenderFunction(pWorldRender->DYNSolidBuffer[i].pObject);
    }

    return pWorldRender->DYNSolidListPosition;
}

/*
================
QSORTWorldRenderList

Draws all objects with alpha, in their order. Returns how many there are
================
*/
u32 QSORTWorldRenderList(s32 xd, s32 yd)
{
    sWorldRenderClass *pWorldRender = &gWorldRender;
    u32 i;
    s32 j;

    j = pWorldRender->cameraNum;

    for (i = 0; i < pWorldRender->QSortNumEntries[j]; i++) {
        XDrawOffset(xd, yd);
        pWorldRender->QSortSortBuffer[j][i].pRenderFunction(pWorldRender->QSortSortBuffer[j][i].pObject);
    }

    return pWorldRender->QSortNumEntries[j];
}
