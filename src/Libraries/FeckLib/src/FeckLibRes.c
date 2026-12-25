// FeckLibRes.c -- loads the files of the menus: the project and its texts

#include "common.h"
#include "maths/inc/vecmat.h"
#include "input/inc/input.h"
#include "utility/inc/Utility.h"

sXTexture **gppTVTextures = NULL;
sFeckLibResClass gFeckLibResVar;

/*
================
FeckLibResInit

Forgets all tables of texts
================
*/
void FeckLibResInit(void)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    pG->bInitialised = true;

    memset(pG->pSTCResources, 0, sizeof(pG->pSTCResources));
}

/*
================
FeckLibResTerm

Frees everything
================
*/
void FeckLibResTerm(void)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    FeckLibResSTCFreeAll();

    FeckLibResFree();

    pG->bInitialised = false;
}

/*
================
FeckLibResLoad

Loads a project, which is a file with all menus, and goes to its first menu
================
*/
bool FeckLibResLoad(char *pFilename)
{
    sFeckLibResClass *pG = &gFeckLibResVar;
    bool bLoaded;

    bLoaded = ResLoad(pFilename, (void **) &pG->pFeckProject, 0xFFFFFFFF);

    FeckLibSetCurrentMenu(FeckLibResGetStartMenuIdx());

    pG->pFeckProject->m_platform = 0;

    // such a project has a television round its menus
    if (pG->pFeckProject->m_altY == 61) {
        ResLoad("TVBodge.txl", (void **) &gppTVTextures, 0xFFFFFFFF);
    }

    gFeckLibVar.bMenuChanged = true;

    return bLoaded;
}

/*
================
FeckLibResAttachProject

Uses a project that is in the memory already
================
*/
void FeckLibResAttachProject(sFeckProject *pProject)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    pG->pFeckProject = pProject;
}

/*
================
FeckLibResFree

Frees the project
================
*/
void FeckLibResFree(void)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    if (gppTVTextures) {
        ResFree((void **) &gppTVTextures);
    }
    if (pG->pFeckProject) {
        ResFree((void **) &pG->pFeckProject);
    }
}

/*
================
FeckLibResSTCLoad

Loads a file with tables of texts. Always returns false
================
*/
bool FeckLibResSTCLoad(char *pFilename)
{
    sFeckLibResClass *pG = &gFeckLibResVar;
    sStringTable *pRes = NULL;

    if (ResLoad(pFilename, (void **) &pRes, 0xFFFFFFFF)) {
        sStringTable *pTable;
        s32 i;

        for (i = 0; i < 4; i++) {
            if (!pG->pSTCResources[i]) {
                pG->pSTCResources[i] = (s32 *) pRes;
                break;
            }
        }

        // the file is a list of pointers to tables, which ends with NULL
        while ((pTable = (sStringTable *) *((s32 *) pRes)++) != NULL) {
            StringTableAdd(pTable);
        }
    }

    return false;
}

/*
================
FeckLibResSTCFreeAll

Frees all tables of texts
================
*/
void FeckLibResSTCFreeAll(void)
{
    sFeckLibResClass *pG = &gFeckLibResVar;
    int i;

    for (i = 0; i < 4; i++) {
        if (pG->pSTCResources[i]) {
            sStringTable *pTable;
            s32 *pRes;

            pRes = pG->pSTCResources[i];

            while ((pTable = (sStringTable *) *pRes++) != NULL) {
                StringTableRemove(pTable);
            }

            ResFree((void **) &pG->pSTCResources[i]);
        }
    }
}

/*
================
FeckLibResGetMenu

A menu by its tag
================
*/
sFeckMenu *FeckLibResGetMenu(u32 menuIdx)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    return pG->pFeckProject->pMenuArray[menuIdx];
}

/*
================
FeckLibResGetStartMenuIdx

The menu to start with: that of FeckLibSetStartMenu, or else the project's
================
*/
s32 FeckLibResGetStartMenuIdx(void)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    if (gFeckLibVar.startMenuIdx == -1) {
        return pG->pFeckProject->startMenu;
    } else {
        return gFeckLibVar.startMenuIdx;
    }
}

/*
================
FeckLibResGetMenuFade

How many milliseconds the change to another menu takes
================
*/
f32 FeckLibResGetMenuFade(void)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    return pG->pFeckProject->m_menuFade;
}

/*
================
FeckLibResGetOptionFade

How many milliseconds the change to another option takes
================
*/
f32 FeckLibResGetOptionFade(void)
{
    sFeckLibResClass *pG = &gFeckLibResVar;

    return pG->pFeckProject->m_optionFade;
}
