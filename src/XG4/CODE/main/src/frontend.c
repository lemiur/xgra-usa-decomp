// frontend.c -- the front end: its data, its state and the functions its scripts call

#include "common.h"
#include "input/inc/input.h"
#include "res/inc/res.h"
#include "maths/inc/vecmat.h"
#include "Utility.h"

s32 gCharSelected = 0;
s32 gCharPlayed = 0;
sVec2 gScreenPos = { 160.0f, 120.0f };
int gFEGraphicsOptionsState = 0;
int gHudTarget = 0;
int gLastHudCompass = 0;
sFrontEndClass gFrontEndVar;
bool gbRaceQuit;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
sCharSelectAnim gCharSelectAnim;
s32 gOnCharSelectScreen;
float gMainOffsetX;
float gMainOffsetY;
float gMainScaleX;
float gMainScaleY;

/*
================
CharSelectInit

Opens the screen on which the player chooses a rider
================
*/
void CharSelectInit(void)
{
    sCharSelectAnim *pCharSelectAnim = &gCharSelectAnim;

    pCharSelectAnim->currChar = gScriptVar.pGameVarStruct->CharacterSelected;
    pCharSelectAnim->nextChar = (gScriptVar.pGameVarStruct->CharacterSelected + 1) % 8;

    pCharSelectAnim->prevChar = gScriptVar.pGameVarStruct->CharacterSelected - 1;
    if (pCharSelectAnim->prevChar < 0) {
        pCharSelectAnim->prevChar += 8;
    }

    gCharSelected = 0;
    gOnCharSelectScreen = 0;
}

/*
================
CharSelectTerm

Leaves that screen
================
*/
void CharSelectTerm(void)
{
    FeAnimStop();

    gCharSelected = 0;
    gOnCharSelectScreen = 0;
}

/*
================
CharSelectUpdate

Shows the film of the rider that is chosen now
================
*/
void CharSelectUpdate(void)
{
    sCharSelectAnim *pCharSelectAnim = &gCharSelectAnim;

    if (pCharSelectAnim->currChar != gScriptVar.pGameVarStruct->CharacterSelected) {
        gCharSelected = 0;
    }

    pCharSelectAnim->currChar = gScriptVar.pGameVarStruct->CharacterSelected;
    FeAnimSetAnim(pCharSelectAnim->currChar, gCharSelected);
}

float TEST_X_ORIGIN = 0.0f;
float TEST_Y_ORIGIN = 0.0f;
f32 gResultsScrollPos = 115.0f;
f32 gResultsScrollSpeed = 0.5f;
f32 feckZNear = 0.3f;
u32 gAbandonDemo = 0;
int gP1BikeSelected = 0;
int gP2BikeSelected = 0;
int gP3BikeSelected = 1;
int gP4BikeSelected = 1;
int gNumBikesSelected = 0;
int gBikeSelectedWithPad[4] = { -1, -1, -1, -1 };
int gMultiPlayerBikes[4] = { 0 };
int gCareerCheatOn = 0;
int MenuControlSys[256] = {
    0, 2, 0, 2, 2, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 2, 2, 2, 2, 0, 2, 1, 2, 1, 0, 0, 0, 2, 1, 0, 0, 2, 0, 0,
    0, 0, 0, 2, 1, 1, 1, 1, 2, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 2,
    0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 0, 1, 0, 0, 1, 0,
    0, 0, 2, 0, 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 0,
    0, 0, 0, 0, 2, 2, 2, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2
};
int gArcadeWeatherFlag = 0;
int gArcadeDayNight = 0;
int gArcadeAIBikes = 4;
int gDefaultArcadeRaceType = 0;
int gDefaultArcadeTier = 0;
int gDefaultArcadeAIBikes = 5;
int gDefaultArcadeDayNight = 0;

/*
================
MyInputPadIsButtonHit

Whether a button was just pressed on any of the four pads
================
*/
bool MyInputPadIsButtonHit(u32 button)
{
    return InputPadIsButtonHit(0, button) || InputPadIsButtonHit(1, button) || InputPadIsButtonHit(2, button)
            || InputPadIsButtonHit(3, button);
}

/*
================
MyInputPadIsButtonHeld

Whether a button is held on any of the four pads
================
*/
bool MyInputPadIsButtonHeld(u32 button)
{
    return InputPadIsButtonHeld(0, button) || InputPadIsButtonHeld(1, button) || InputPadIsButtonHeld(2, button)
            || InputPadIsButtonHeld(3, button);
}

/*
================
FrontEndPreInit

Loads the front end's data when the program starts, and sets the options to what a new player gets
================
*/
void FrontEndPreInit(char *pFeckDataResFilename)
{
    sFrontEndClass *pG = &gFrontEndVar;

    XSpriteTransform(TEST_X_ORIGIN, TEST_Y_ORIGIN, 1.0f, 1.0f);

    pG->pFeckDataDat = NULL;
    FrontEndChangeState(FE_STATE_NOT_LOADED);

    ResLoad(pFeckDataResFilename, (void **) &pG->pFeckDataDat, 8);

    memset(&pG->saveInfoData.grudgeList, 0, sizeof(pG->saveInfoData.grudgeList));

    memset(&pG->config, 0, sizeof(pG->config));
    memset(&pG->gameData, 0, sizeof(pG->gameData));

    pG->nextFrontEnd = pG->pFeckDataDat->activeFrontEnd;

    pG->linkModeStore[0] = pG->linkModeStore[1] = pG->linkModeStore[2] = pG->linkModeStore[3] = 0;

    ScriptSetGameVar(SCRIPT_GAMEVAR_PCHEATCODETEXT, (u32) gFrontEndVar.cheatCodeText);
    ScriptSetGameVar(SCRIPT_GAMEVAR_PNAMETEXT, (u32) gFrontEndVar.nameEntryText);

    gScriptVar.pGameVarStruct->RideHeight = 2;
    gScriptVar.pGameVarStruct->AirbrakePower = 2;
    gScriptVar.pGameVarStruct->DownForce = 2;

    gScriptVar.pGameVarStruct->RideHeightTemp = gScriptVar.pGameVarStruct->RideHeight;
    gScriptVar.pGameVarStruct->AirbrakePowerTemp = gScriptVar.pGameVarStruct->AirbrakePower;
    gScriptVar.pGameVarStruct->DownForceTemp = gScriptVar.pGameVarStruct->DownForce;

    gScriptVar.pGameVarStruct->EngineVol = 7.0f;
    gScriptVar.pGameVarStruct->MusicTrack = 2;
    gScriptVar.pGameVarStruct->MusicVol = 8.0f;
    gScriptVar.pGameVarStruct->SfxVol = 9.0f;
    gScriptVar.pGameVarStruct->CoPilotVol = 6.0f;
    gScriptVar.pGameVarStruct->Vibration1 = gScriptVar.pGameVarStruct->Vibration2 = 0;

    gScriptVar.pGameVarStruct->EngineVolTemp = gScriptVar.pGameVarStruct->EngineVol;
    gScriptVar.pGameVarStruct->MusicTrackTemp = gScriptVar.pGameVarStruct->MusicTrack;
    gScriptVar.pGameVarStruct->MusicVolTemp = gScriptVar.pGameVarStruct->MusicVol;
    gScriptVar.pGameVarStruct->SfxVolTemp = gScriptVar.pGameVarStruct->SfxVol;
    gScriptVar.pGameVarStruct->CoPilotVolTemp = gScriptVar.pGameVarStruct->CoPilotVol;
    gScriptVar.pGameVarStruct->Vibration1Temp = gScriptVar.pGameVarStruct->Vibration1;
    gScriptVar.pGameVarStruct->Vibration2Temp = gScriptVar.pGameVarStruct->Vibration2;

    gScriptVar.pGameVarStruct->CardSelectedCard = 0;

    gScriptVar.pGameVarStruct->CurrentEdit = 6;
    gScriptVar.pGameVarStruct->PosFire1 = 0;
    gScriptVar.pGameVarStruct->PosFire2 = 1;
    gScriptVar.pGameVarStruct->PosFire3 = 2;
    gScriptVar.pGameVarStruct->PosFire4 = 3;
    gScriptVar.pGameVarStruct->PosL1 = 4;
    gScriptVar.pGameVarStruct->PosR1 = 5;
    gScriptVar.pGameVarStruct->PosL2 = 50;
    gScriptVar.pGameVarStruct->PosR2 = 51;

    gScriptVar.pGameVarStruct->ArcadeTrack = 22;

    pG->gameData.OpenedArcadeTracks[4] = 1;
    pG->gameData.OpenedArcadeTracks[12] = 1;
    pG->gameData.OpenedArcadeTracks[20] = 1;

    FrontEndRegisterScriptFunctions();

    FontSetScrollSpeedModifier(4.0f, 1.0f);
}

/*
================
FrontEndInit

Starts the front end: its library, the memory card system, and the variables of the scripts
================
*/
void FrontEndInit(void)
{
    sFrontEndClass *pG = &gFrontEndVar;
    s32 configSize;

    pG->bInitialised = true;

    sprintf(pG->cheatCodeText, "        ");
    sprintf(pG->nameEntryText, "A       ");

    pG->bExit = false;
    pG->bReload = false;

    FeckLibInit();

    configSize = sizeof(pG->config);
    if (gMainVar.BasicTVMode != X_TV_MODE_PAL) {
        configSize += 5120;
    }

    CardSysInit(&pG->gameData, &pG->config, sizeof(pG->gameData), configSize, 5);

    ScriptSetGameVar(SCRIPT_GAMEVAR_PGAMEDATA, (u32) &pG->gameData);
    ScriptSetGameVar(SCRIPT_GAMEVAR_PSAVEINFODATA, (u32) &pG->saveInfoData);

    ScriptSetGameVar(SCRIPT_GAMEVAR_CURRENTCLASS, 0);
    ScriptSetGameVar(SCRIPT_GAMEVAR_UNLOCKEDCLASS, 0);

    gScriptVar.pGameVarStruct->ArcadeTrack = 22;
    pG->gameData.OpenedArcadeTracks[4] = 1;
    pG->gameData.OpenedArcadeTracks[6] = 1;
    pG->gameData.OpenedArcadeTracks[20] = 1;
    pG->gameData.OpenedArcadeTracks[22] = 1;
}

/*
================
FrontEndSetScale

Sets how the menus are scaled for the TV system. They are drawn for PAL
================
*/
void FrontEndSetScale(void)
{
    if (gMainVar.BasicTVMode == X_TV_MODE_PAL) {
        gMainOffsetX = 0.0f;
        gMainOffsetY = 8.0f;
        gMainScaleX = 1.0f;
        gMainScaleY = 1.0f;
    } else {
        gMainOffsetX = 0.0f;
        gMainOffsetY = 8.0f;
        gMainScaleX = 1.0f;
        gMainScaleY = 0.86f;
    }
}

/*
================
FrontEndSetScaleForInGame

The same for the menus in a race, which are narrower
================
*/
void FrontEndSetScaleForInGame(void)
{
    FrontEndSetScale();
    gMainScaleX *= 0.8f;
}

/*
================
FrontEndReScaleEverything

Moves and scales all objects of all menus to fit the screen. Done once after a front end is loaded
================
*/
void FrontEndReScaleEverything(void)
{
    sFeckMenu *pMenu;
    sFeckObject *pObj;
    sFeckObject *pLayer;
    f32 layerX;
    f32 layerY;
    bool bSetNextSprite;
    bool bSetNextLayersSprite;

    layerX = layerY = 0.0f;
    bSetNextSprite = false;
    bSetNextLayersSprite = false;

    if (gFrontEndVar.pFeckDataDat->activeFrontEnd == 1) {
        FrontEndSetScaleForInGame();
    } else {
        FrontEndSetScale();
    }

    pMenu = FeckLibGetNextMenu(true);

    while (pMenu) {
        bool bDontScaleThisLayer;

        pLayer = pMenu->pLayerLst;
        bDontScaleThisLayer = false;

        while (pLayer) {
            pObj = pLayer;
            while (pObj) {
                sVec2 *pVerts;
                s32 state;
                s32 v;
                bool bMovieSprite;

                if (pObj->type != FECK_OBJ_TYPE_LAYER) {
                    bMovieSprite = strncmp(pObj->name, "AVI_marker", 10) == 0;

                    if (bSetNextLayersSprite) {
                        if (pObj->type == FECK_OBJ_TYPE_SPRITE) {
                            sFeckObjectSprite *pSprite = (sFeckObjectSprite *) pObj;

                            // the thin lines get fainter towards the middle
                            if (fabsf(pSprite->state[0].vert[2].y - pSprite->state[0].vert[0].y) <= 3.0f) {
                                s32 alpha;

                                alpha = (s32) (fabsf(pSprite->state[0].vert[0].y - 220.0f) / 6.0f) + 28;
                                pSprite->state[0].colour = alpha << 24;
                            }
                        }
                    }

                    if (bSetNextSprite) {
                        bSetNextSprite = false;
                        if (pObj->type == FECK_OBJ_TYPE_SPRITE) {
                            sVec2 *pVerts = ((sFeckObjectSprite *) pObj)->state[0].vert;

                            if (pVerts[0].y <= 2.0f) {
                                pVerts[0].x = 0.0f;
                                pVerts[0].y = 0.0f;
                                pVerts[1].x = 640.0f;
                                pVerts[1].y = 0.0f;
                                pVerts[2].x = 0.0f;
                                pVerts[2].y = 576.0f;
                                pVerts[3].x = 640.0f;
                                pVerts[3].y = 576.0f;
                            }
                        }
                    }

                    if (!bDontScaleThisLayer || bMovieSprite) {
                        bool scaleLeft = true;
                        bool scaleRight = true;
                        bool scaleTop = true;
                        bool scaleBot = true;

                        // what reaches over an edge of the screen stays there
                        if (pObj->numStates == 1) {
                            if (pObj->type == FECK_OBJ_TYPE_TEXT
                                    || (pObj->type == FECK_OBJ_TYPE_SPRITE && !((sFeckObjectSprite *) pObj)->state[0].pTexture)) {
                                pVerts = FeckLibGetVerts(pObj, 0);

                                if (pVerts[0].x + layerX < 0.0f) {
                                    scaleLeft = false;
                                }
                                if (pVerts[1].x + layerX > 640.0f) {
                                    scaleRight = false;
                                }
                                // BUG: layerX is added to the heights too
                                if (pVerts[0].y + layerX < 0.0f) {
                                    scaleTop = false;
                                }
                                if (pVerts[2].y + layerX > 480.0f) {
                                    scaleBot = false;
                                }
                            }
                        }

                        for (state = 0; state < pObj->numStates; state++) {
                            pVerts = FeckLibGetVerts(pObj, state);

                            if (scaleLeft) {
                                pVerts[0].x = (pVerts[0].x + layerX) * gMainScaleX - layerX + gMainOffsetX;
                                pVerts[2].x = (pVerts[2].x + layerX) * gMainScaleX - layerX + gMainOffsetX;
                            }
                            if (scaleRight) {
                                pVerts[1].x = (pVerts[1].x + layerX) * gMainScaleX - layerX + gMainOffsetX;
                                pVerts[3].x = (pVerts[3].x + layerX) * gMainScaleX - layerX + gMainOffsetX;
                            }
                            if (scaleTop) {
                                pVerts[0].y = (pVerts[0].y + layerY) * gMainScaleY - layerY + gMainOffsetY;
                                pVerts[1].y = (pVerts[1].y + layerY) * gMainScaleY - layerY + gMainOffsetY;
                            }
                            if (scaleBot) {
                                pVerts[2].y = (pVerts[2].y + layerY) * gMainScaleY - layerY + gMainOffsetY;
                                pVerts[3].y = (pVerts[3].y + layerY) * gMainScaleY - layerY + gMainOffsetY;
                            }

                            for (v = 0; v < 4; v++) {
                                pVerts[v].x = (s32) (pVerts[v].x + 0.5f);
                                pVerts[v].y = (s32) (pVerts[v].y + 0.5f);
                            }

                            {
                                s32 width;
                                s32 height;

                                width = fabsf(pVerts[1].x - pVerts[0].x) + 0.5f;
                                height = fabsf(pVerts[2].y - pVerts[0].y) + 0.5f;

                                if (pObj->type == FECK_OBJ_TYPE_TEXT || width < 3 || height < 3) {
                                    // to even sizes
                                    width += width & 1;
                                    height += height & 1;

                                    pVerts[1].x = pVerts[0].x + width;
                                    pVerts[3].x = pVerts[0].x + width;
                                    pVerts[2].y = pVerts[0].y + height;
                                    pVerts[3].y = pVerts[0].y + height;
                                }
                            }
                        }
                    }
                } else {
                    pVerts = FeckLibGetVerts(pObj, 0);

                    layerX = pVerts[0].x;
                    layerY = pVerts[0].y;

                    bSetNextLayersSprite = false;

                    if (strncmp(pObj->name, "back lines", 10) == 0) {
                        bDontScaleThisLayer = true;

                        ((sFeckObjectLayer *) pObj)->state[0].colour = 0x32000000;

                        bSetNextLayersSprite = true;
                        bSetNextSprite = true;
                    }
                }

                if (pObj == pLayer) {
                    pObj = ((sFeckObjectLayer *) pLayer)->pObjectLst;
                } else {
                    pObj = pObj->pNext;
                }
            }
            pLayer = pLayer->pNext;
            bDontScaleThisLayer = false;
        }

        pMenu = FeckLibGetNextMenu(false);
    }

    gMainScaleX = gMainScaleY = 1.0f;
    gMainOffsetX = gMainOffsetY = 0.0f;
}

/*
================
FrontEndLoad

Loads the menus of the front end, or those of a race (activeFrontEnd 1)
================
*/
void FrontEndLoad(void)
{
    sFrontEndClass *pG = &gFrontEndVar;

    pG->pFeckDataDat->activeFrontEnd = pG->nextFrontEnd;
    FeckLibInitFrontEnd();
    FeckLibResLoad(pG->pFeckDataDat->ppFekFilenames[pG->pFeckDataDat->activeFrontEnd]);

    FeckLibInputSetLinkMode(pG->linkModeStore[pG->pFeckDataDat->activeFrontEnd]);

    FeckLibResSTCLoad(pG->pFeckDataDat->ppSTCFilenames[pG->pFeckDataDat->activeFrontEnd]);

    FrontEndChangeState(FE_STATE_LOADED);

    FrontEndReScaleEverything();

    if (pG->pFeckDataDat->activeFrontEnd == 1) {
        u32 ct = 0;

        while (!ResIsStreamLoaded(&pG->pFeckDataDat->pResultFaces)) {
            ResStreamLoad(pG->pFeckDataDat, (void **) &pG->pFeckDataDat->pResultFaces, NULL);

            if (gGameVar.pCoreRes && ct < 4) {
                DebugDemoLoadingScreen(".");
            }

            XSwapBuffers();
            ct++;
        }
    }

    gFontVar.ZoomLargeMod = 1.1f;
    gFontVar.ZoomSmallMod = 1.1f;

    if (pG->pFeckDataDat->activeFrontEnd == 0) {
        gInputPadMapping[0] = 0;
        gInputPadMapping[1] = 1;
        gInputPadMapping[2] = 2;
        gInputPadMapping[3] = 3;

        FeAnimInit();
        gOnCharSelectScreen = 0;
        BikeSelectInitAndLoad();
    }
}

/*
================
FrontEndFree

Frees what FrontEndLoad has loaded
================
*/
void FrontEndFree(void)
{
    sFrontEndClass *pG = &gFrontEndVar;
    u32 i;
    u32 j;

    FeckLibResFree();
    FeckLibResSTCFreeAll();

    if (pG->pFeckDataDat->activeFrontEnd == 1) {
        ResStreamFree(pG->pFeckDataDat, (void **) &pG->pFeckDataDat->pResultFaces);
    }

    if (pG->pFeckDataDat->activeFrontEnd == 0) {
        FeAnimTerm();
        BikeSelectTerm();

        if (gOnCharSelectScreen == 1) {
            CharSelectTerm();
        }
    }

    for (i = 0; i < gFrontEndVar.pFeckDataDat->pGalleryRes->numSets; i++) {
        for (j = 0; j < gFrontEndVar.pFeckDataDat->pGalleryRes->pSets[i]->numPics; j++) {
            if (ResIsStreamLoaded(&gFrontEndVar.pFeckDataDat->pGalleryRes->pSets[i]->pPic[j])) {
                ResStreamFree(gFrontEndVar.pFeckDataDat, (void **) &gFrontEndVar.pFeckDataDat->pGalleryRes->pSets[i]->pPic[j]);
            }
        }
    }

    SoundStopMusic(false);

    FrontEndChangeState(FE_STATE_NOT_LOADED);
}

/*
================
FrontEndTerm

Ends the front end
================
*/
void FrontEndTerm(void)
{
    sFrontEndClass *pG = &gFrontEndVar;

    pG->bInitialised = false;

    FrontEndFree();

    DebugPrintf(0xDFFFFFFF, "Front End Term : Information\n");
    DebugPrintf(0xDFFFFFFF, "----------------------------\n\n");
    DebugPrintf(0xDFFFFFFF, "MusicGenre = %d\n", ScriptGetGameVar(SCRIPT_GAMEVAR_MUSICGENRE));
    DebugPrintf(0xDFFFFFFF, "NumBikes = %d\n", ScriptGetGameVar(SCRIPT_GAMEVAR_NUMBIKES));
    DebugPrintf(0xDFFFFFFF, "DemoCharacter = %d\n", ScriptGetGameVar(SCRIPT_GAMEVAR_DEMOCHARACTER));
    DebugPrintf(0xDFFFFFFF, "DemoBikeNum = %d\n", ScriptGetGameVar(SCRIPT_GAMEVAR_DEMOBIKENUM));
    DebugPrintf(0xDFFFFFFF, "NumPlayers = %d\n", ScriptGetGameVar(SCRIPT_GAMEVAR_NUMPLAYERS));

    FeckLibTerm();
    CardSysTerm();
}

/*
================
FrontEndChangeState

Sets the state
================
*/
void FrontEndChangeState(eFEState state)
{
    sFrontEndClass *pG = &gFrontEndVar;

    pG->state = state;
}

char *FMV_Files[27] = {
    "arcade.fmv", "denser.fmv", "fobos_02.fmv", "fobos_03.fmv", "globalELITE.fmv", "globalprog.fmv", "global_01.fmv",
    "heel_02.fmv", "inoca_02.fmv", "jentor_02.fmv", "load and save.fmv", "manta.fmv", "options.fmv", "OutsideScene06.fmv",
    "palus.fmv", "patriot.fmv", "reward.fmv", "scarecrowt.fmv", "scarecrow_02.fmv", "splodgetest2.fmv", "starcom.fmv",
    "talon.fmv", "templar_01.fmv", "TERRAnova.fmv", "timetrial.fmv", "twilight.fmv", "vixen.fmv"
};

/*
================
FrontEndUpdate

Runs the front end for a frame: loads it if need be, starts the demo, and handles the menus
================
*/
void FrontEndUpdate(sGameClass *pGameVar)
{
    static u16 CurrentFMV = 65535;
    sFrontEndClass *pG = &gFrontEndVar;

    if (!pG->bInitialised) {
        FrontEndInit();
    }

    if (pG->state == FE_STATE_NOT_LOADED
            && (pGameVar->gameState == GAME_STATE_DEBUG_FRONTEND || pGameVar->gameState == GAME_STATE_FRONTEND
            || pGameVar->gameState == GAME_STATE_RACEINTRO_LOADLEVEL
            || pGameVar->gameState == GAME_STATE_ATTRACTMODE_LOADLEVEL)) {
        FrontEndLoad();
    }

    if (pG->state == FE_STATE_LOADED) {
        // a recorded race starts when nobody has left the first menu for half a minute
        if (gFeckLibVar.currentMenu == 91) {
            if (gAttractmodeVar.timerReset) {
                gAttractmodeVar.timerReset = 0;
                gAttractmodeVar.timer = (u32) (gGameVar.sysTime / 1000) + 30000;
            }

            if (gGameVar.sysTime / 1000 > gAttractmodeVar.timer) {
                u32 whichDemo;

                whichDemo = RandomGetNDRange2(0, 2);
                while (whichDemo == gAttractmodeVar.lastlevel) {
                    whichDemo = RandomGetNDRange2(0, 2);
                }

                gAttractmodeVar.lastlevel = whichDemo;
                AttractmodeBegin(whichDemo, 1);
            }
        }

        if (gFeckLibVar.currentMenu == 176) {
            gFrontEndVar.gameData.CheckNum = 0;
        }

        XVideoAdjust(gScriptVar.pGameVarStruct->ScreenOffsetXTemp, gScriptVar.pGameVarStruct->ScreenOffsetYTemp);
        StringTableSetLanguage(ScriptGetGameVar(SCRIPT_GAMEVAR_LANGUAGE));

        if (gFeckLibVar.pCurrentMenu && gFeckLibVar.currentMenu) {
            if (MenuControlSys[gFeckLibVar.pCurrentMenu->menuTag] == 0) {
                FeckLibAllKeyOptions();
            } else if (MenuControlSys[gFeckLibVar.pCurrentMenu->menuTag] == 1) {
                FeckLibLeftRightOptionOnly();
            } else if (MenuControlSys[gFeckLibVar.pCurrentMenu->menuTag] == 2) {
                FeckLibUpDownOptionOnly();
            }
        }

        // the film of the chosen rider runs to its end before the menu gets the button
        if (gOnCharSelectScreen && InputPadIsButtonHit(0, PAD_CROSS)) {
            if (!gCharSelected) {
                gCharSelected = 1;
                InputPadClearHitsAllPads();
            }
        }

        if (gOnCharSelectScreen && gCharSelected) {
            if (FeAnimGetState() == 4) {
                InputPadFakeButtonHit(0, PAD_CROSS);
                gCharSelected = 0;
            }
        }

        FeckLibProcess();

        if (pGameVar->gameState == GAME_STATE_FRONTEND) {
            if (gFeckLibVar.pCurrentMenu->menuTag == 4) {
                if (!gOnCharSelectScreen) {
                    CharSelectInit();
                    gOnCharSelectScreen = 1;
                } else {
                    CharSelectUpdate();
                }
            } else {
                if (gOnCharSelectScreen == 1) {
                    CharSelectTerm();
                    gOnCharSelectScreen = 0;
                }
            }

            FeAnimUpdate();
        }

        if (pG->bReload) {
            FrontEndTerm();
            FrontEndChangeState(FE_STATE_NOT_LOADED);
            GameChangeState(GAME_STATE_FRONTEND, __FILE__, 1334);
        }
    }
}

f32 gCamZ = 0.0f;
float gMySpriteTransform_PAL_SCALEX = 0.8f;
float gMySpriteTransform_PAL_SCALEY = 1.0f;
float gMySpriteTransform_NTSC_SCALEX = 0.8f;
float gMySpriteTransform_NTSC_SCALEY = 1.0f;
int gPAL_HEIGHT = 512;
int gNTSC_HEIGHT = 512;

/*
================
FrontEndUseRes

Chooses the menus that are loaded next. Returns the number of those in use
================
*/
u32 FrontEndUseRes(u32 fekIdx)
{
    sFrontEndClass *pG = &gFrontEndVar;
    u32 prevIdx = pG->pFeckDataDat->activeFrontEnd;

    pG->linkModeStore[pG->pFeckDataDat->activeFrontEnd] = FeckLibInputGetLinkMode();

    pG->nextFrontEnd = fekIdx;

    return prevIdx;
}

/*
================
FEGetBikeEvoNFO

Which model a team rides in a class, or how far it has evolved
================
*/
u8 FEGetBikeEvoNFO(eXGClass classNum, eXGTeam teamNum, bool bGetBikeModel)
{
    sFrontEndClass *pG = &gFrontEndVar;

    if (bGetBikeModel) {
        return pG->pFeckDataDat->pBikeEvoNFO->bikeModel[classNum][teamNum];
    } else {
        return pG->pFeckDataDat->pBikeEvoNFO->bikeEvo[classNum][teamNum];
    }
}

/*
================
ScriptFnFeckTerm

Script function: leaves the front end
================
*/
void ScriptFnFeckTerm(sScriptParameters *pParams)
{
    gFrontEndVar.bExit = true;
}

/*
================
ScriptFnFEGetSaveInfo

Script function: the text for a saved game, with the profile's name and class
================
*/
u32 ScriptFnFEGetSaveInfo(sScriptParameters *pParams)
{
    static char pFEScriptBuf[256];
    sFrontEndClass *pG = &gFrontEndVar;
    s32 cardId = pParams->uParameters.scInt[0];
    s32 cardSlot = pParams->uParameters.scInt[1];
    char *ClassName[5] = { "Invitation Class", "Sub Sonic", "Sonic", "Super Sonic", "Ultra Sonic" };

    CardSlotGetSaveInfo(cardId, cardSlot, (char *) &pG->saveInfoData);
    if (pG->saveInfoData.CheckNum >= 6) {
        sprintf(pFEScriptBuf, "%s    (%s)", pG->saveInfoData.profileName, ClassName[pG->saveInfoData.CurrentClass],
                pG->saveInfoData.CurrentEvent + 1);
    } else {
        strcpy(pFEScriptBuf, StringTableGetString(1275));
    }

    return (u32) pFEScriptBuf;
}

/*
================
FEPrepareSave

The save data and the scripts' variables hold the same things in two forms. This copies them from the variables to the save data (bForSave)
or back
================
*/
void FEPrepareSave(bool bForSave)
{
    sFrontEndClass *pG = &gFrontEndVar;

    scePrintf("Prepare to save front end data\n");

    if (bForSave) {
        pG->saveInfoData = pG->gameData;

        strncpy(pG->gameData.profileName, gFrontEndVar.nameEntryText, 15);
        pG->gameData.profileName[15] = '\0';

        pG->gameData.TrackNum = gScriptVar.pGameVarStruct->TrackNum;
        pG->gameData.MusicGenre = gScriptVar.pGameVarStruct->MusicGenre;
        pG->gameData.MusicVol = gScriptVar.pGameVarStruct->MusicVol;
        pG->gameData.SfxVol = gScriptVar.pGameVarStruct->SfxVol;
        pG->gameData.Language = gScriptVar.pGameVarStruct->Language;

        pG->gameData.ScreenOffsetX = gScriptVar.pGameVarStruct->ScreenOffsetX;
        pG->gameData.ScreenOffsetY = gScriptVar.pGameVarStruct->ScreenOffsetY;
        pG->gameData.EngineVol = gScriptVar.pGameVarStruct->EngineVol;
        pG->gameData.PlayerTeam = gScriptVar.pGameVarStruct->PlayerTeam;
        pG->gameData.PlayerPoints = gScriptVar.pGameVarStruct->PlayerPoints;
        pG->gameData.ScreenMode = gScriptVar.pGameVarStruct->ScreenMode;
        pG->gameData.ControllerConfigP1 = gScriptVar.pGameVarStruct->ControllerConfigP1;
        pG->gameData.ControllerConfigP2 = gScriptVar.pGameVarStruct->ControllerConfigP2;
        pG->gameData.EventPoints = gScriptVar.pGameVarStruct->EventPoints;
        pG->gameData.EventCredits = gScriptVar.pGameVarStruct->EventCredits;
        pG->gameData.UnlockComplete = gScriptVar.pGameVarStruct->UnlockComplete;
        pG->gameData.UnlockTerranova = gScriptVar.pGameVarStruct->UnlockTerranova;
        pG->gameData.UnlockVixen = gScriptVar.pGameVarStruct->UnlockVixen;
        pG->gameData.UnlockPalus = gScriptVar.pGameVarStruct->UnlockPalus;
        pG->gameData.UnlockStarcom = gScriptVar.pGameVarStruct->UnlockStarcom;
        pG->gameData.UnlockTalon = gScriptVar.pGameVarStruct->UnlockTalon;
        pG->gameData.UnlockManta = gScriptVar.pGameVarStruct->UnlockManta;
        pG->gameData.UnlockScarecrow = gScriptVar.pGameVarStruct->UnlockScarecrow;
        pG->gameData.UnlockTemplar = gScriptVar.pGameVarStruct->UnlockTemplar;
        pG->gameData.RacesInEvent = gScriptVar.pGameVarStruct->RacesInEvent;
        pG->gameData.UnlockDeathmatch = gScriptVar.pGameVarStruct->UnlockDeathmatch;
        pG->gameData.UnlockBoost = gScriptVar.pGameVarStruct->UnlockBoost;
        pG->gameData.UnlockGallery = gScriptVar.pGameVarStruct->UnlockGallery;
        pG->gameData.UnlockGalleryCharacters = gScriptVar.pGameVarStruct->UnlockGalleryCharacters;
        pG->gameData.UnlockGalleryTracks = gScriptVar.pGameVarStruct->UnlockGalleryTracks;
        pG->gameData.UnlockGalleryBikes = gScriptVar.pGameVarStruct->UnlockGalleryBikes;
        pG->gameData.UnlockGalleryOther = gScriptVar.pGameVarStruct->UnlockGalleryOther;
        pG->gameData.UnlockGalleryCredits = gScriptVar.pGameVarStruct->UnlockGalleryCredits;

        pG->gameData.UnlockedClass = gScriptVar.pGameVarStruct->UnlockedClass;
        pG->gameData.UnlockedEvent = gScriptVar.pGameVarStruct->UnlockedEvent;
        pG->gameData.UnlockedRace = gScriptVar.pGameVarStruct->UnlockedRace;
        pG->gameData.CurrentClass = gScriptVar.pGameVarStruct->CurrentClass;
        pG->gameData.CurrentEvent = gScriptVar.pGameVarStruct->CurrentEvent;
        pG->gameData.CurrentRace = gScriptVar.pGameVarStruct->CurrentRace;

        pG->gameData.PlayerAgility = gScriptVar.pGameVarStruct->PlayerAgility;
        pG->gameData.PlayerBalance = gScriptVar.pGameVarStruct->PlayerBalance;
        pG->gameData.PlayerWeight = gScriptVar.pGameVarStruct->PlayerWeight;

        pG->gameData.AirbrakePower = gScriptVar.pGameVarStruct->AirbrakePower;
        pG->gameData.DownForce = gScriptVar.pGameVarStruct->DownForce;
        pG->gameData.RideHeight = gScriptVar.pGameVarStruct->RideHeight;

        pG->gameData.CharacterSelected = gScriptVar.pGameVarStruct->CharacterSelected;

        pG->gameData.Contract1Status = gScriptVar.pGameVarStruct->Contract1Status;
        pG->gameData.Contract2Status = gScriptVar.pGameVarStruct->Contract2Status;
        pG->gameData.Contract3Status = gScriptVar.pGameVarStruct->Contract3Status;
        pG->gameData.Contract4Status = gScriptVar.pGameVarStruct->Contract4Status;
        pG->gameData.Contract5Status = gScriptVar.pGameVarStruct->Contract5Status;
        pG->gameData.Contract6Status = gScriptVar.pGameVarStruct->Contract6Status;
        pG->gameData.Contract7Status = gScriptVar.pGameVarStruct->Contract7Status;
        pG->gameData.Contract8Status = gScriptVar.pGameVarStruct->Contract8Status;

        pG->gameData.TyreCompound = gScriptVar.pGameVarStruct->TyreCompound;

        pG->gameData.config.language = gScriptVar.pGameVarStruct->Language;
        pG->gameData.config.musicVol = gScriptVar.pGameVarStruct->MusicVol;
        pG->gameData.config.sfxVol = gScriptVar.pGameVarStruct->SfxVol;
        pG->gameData.config.coPilotVol = gScriptVar.pGameVarStruct->CoPilotVol;
        pG->gameData.config.engineVol = gScriptVar.pGameVarStruct->EngineVol;
        pG->gameData.config.bDolby = gScriptVar.pGameVarStruct->Speaker;
        pG->gameData.config.genre = gScriptVar.pGameVarStruct->MusicGenre;

        pG->gameData.config.ScreenMode = gScriptVar.pGameVarStruct->ScreenMode;
        pG->gameData.config.screenOffsetX = gScriptVar.pGameVarStruct->ScreenOffsetX;

        pG->gameData.config.screenOffsetY = gScriptVar.pGameVarStruct->ScreenOffsetY;
    } else {
        pG->saveInfoData = pG->gameData;

        strncpy(gFrontEndVar.nameEntryText, pG->gameData.profileName, 15);
        gFrontEndVar.nameEntryText[15] = '\0';

        gScriptVar.pGameVarStruct->TrackNum = pG->gameData.TrackNum;
        gScriptVar.pGameVarStruct->MusicGenre = pG->gameData.MusicGenre;
        gScriptVar.pGameVarStruct->MusicVol = pG->gameData.MusicVol;
        gScriptVar.pGameVarStruct->SfxVol = pG->gameData.SfxVol;
        gScriptVar.pGameVarStruct->Language = pG->gameData.Language;

        gScriptVar.pGameVarStruct->ScreenOffsetX = pG->gameData.ScreenOffsetX;
        gScriptVar.pGameVarStruct->ScreenOffsetY = pG->gameData.ScreenOffsetY;
        gScriptVar.pGameVarStruct->EngineVol = pG->gameData.EngineVol;
        gScriptVar.pGameVarStruct->PlayerTeam = pG->gameData.PlayerTeam;
        gScriptVar.pGameVarStruct->PlayerPoints = pG->gameData.PlayerPoints;
        gScriptVar.pGameVarStruct->ScreenMode = pG->gameData.ScreenMode;
        gScriptVar.pGameVarStruct->ControllerConfigP1 = pG->gameData.ControllerConfigP1;
        gScriptVar.pGameVarStruct->ControllerConfigP1Temp = gScriptVar.pGameVarStruct->ControllerConfigP1;
        gScriptVar.pGameVarStruct->ControllerConfigP2 = pG->gameData.ControllerConfigP2;
        gScriptVar.pGameVarStruct->ControllerConfigP2Temp = gScriptVar.pGameVarStruct->ControllerConfigP2;
        gScriptVar.pGameVarStruct->ControllerConfigP3 = pG->gameData.ControllerConfigP3;
        gScriptVar.pGameVarStruct->ControllerConfigP3Temp = gScriptVar.pGameVarStruct->ControllerConfigP3;
        gScriptVar.pGameVarStruct->ControllerConfigP4 = pG->gameData.ControllerConfigP4;
        gScriptVar.pGameVarStruct->ControllerConfigP4Temp = gScriptVar.pGameVarStruct->ControllerConfigP4;
        gScriptVar.pGameVarStruct->EventPoints = pG->gameData.EventPoints;
        gScriptVar.pGameVarStruct->EventCredits = pG->gameData.EventCredits;
        gScriptVar.pGameVarStruct->UnlockComplete = pG->gameData.UnlockComplete;
        gScriptVar.pGameVarStruct->UnlockTerranova = pG->gameData.UnlockTerranova;
        gScriptVar.pGameVarStruct->UnlockVixen = pG->gameData.UnlockVixen;
        gScriptVar.pGameVarStruct->UnlockPalus = pG->gameData.UnlockPalus;
        gScriptVar.pGameVarStruct->UnlockStarcom = pG->gameData.UnlockStarcom;
        gScriptVar.pGameVarStruct->UnlockTalon = pG->gameData.UnlockTalon;
        gScriptVar.pGameVarStruct->UnlockManta = pG->gameData.UnlockManta;
        gScriptVar.pGameVarStruct->UnlockScarecrow = pG->gameData.UnlockScarecrow;
        gScriptVar.pGameVarStruct->UnlockTemplar = pG->gameData.UnlockTemplar;
        gScriptVar.pGameVarStruct->RacesInEvent = pG->gameData.RacesInEvent;
        gScriptVar.pGameVarStruct->UnlockDeathmatch = pG->gameData.UnlockDeathmatch;
        gScriptVar.pGameVarStruct->UnlockBoost = pG->gameData.UnlockBoost;
        gScriptVar.pGameVarStruct->UnlockGallery = pG->gameData.UnlockGallery;
        gScriptVar.pGameVarStruct->UnlockGalleryCharacters = pG->gameData.UnlockGalleryCharacters;
        gScriptVar.pGameVarStruct->UnlockGalleryTracks = pG->gameData.UnlockGalleryTracks;
        gScriptVar.pGameVarStruct->UnlockGalleryBikes = pG->gameData.UnlockGalleryBikes;
        gScriptVar.pGameVarStruct->UnlockGalleryOther = pG->gameData.UnlockGalleryOther;
        gScriptVar.pGameVarStruct->UnlockGalleryCredits = pG->gameData.UnlockGalleryCredits;
        gScriptVar.pGameVarStruct->CharacterSelected = pG->gameData.CharacterSelected;

        gScriptVar.pGameVarStruct->Contract1Status = pG->gameData.Contract1Status;
        gScriptVar.pGameVarStruct->Contract2Status = pG->gameData.Contract2Status;
        gScriptVar.pGameVarStruct->Contract3Status = pG->gameData.Contract3Status;
        gScriptVar.pGameVarStruct->Contract4Status = pG->gameData.Contract4Status;
        gScriptVar.pGameVarStruct->Contract5Status = pG->gameData.Contract5Status;
        gScriptVar.pGameVarStruct->Contract6Status = pG->gameData.Contract6Status;
        gScriptVar.pGameVarStruct->Contract7Status = pG->gameData.Contract7Status;
        gScriptVar.pGameVarStruct->Contract8Status = pG->gameData.Contract8Status;
        if (gScriptVar.pGameVarStruct->Contract1Status == 255) {
            gScriptVar.pGameVarStruct->Contract1Status = -1;
        }
        if (gScriptVar.pGameVarStruct->Contract2Status == 255) {
            gScriptVar.pGameVarStruct->Contract2Status = -1;
        }
        if (gScriptVar.pGameVarStruct->Contract3Status == 255) {
            gScriptVar.pGameVarStruct->Contract3Status = -1;
        }
        if (gScriptVar.pGameVarStruct->Contract4Status == 255) {
            gScriptVar.pGameVarStruct->Contract4Status = -1;
        }
        if (gScriptVar.pGameVarStruct->Contract5Status == 255) {
            gScriptVar.pGameVarStruct->Contract5Status = -1;
        }
        if (gScriptVar.pGameVarStruct->Contract6Status == 255) {
            gScriptVar.pGameVarStruct->Contract6Status = -1;
        }
        if (gScriptVar.pGameVarStruct->Contract7Status == 255) {
            gScriptVar.pGameVarStruct->Contract7Status = -1;
        }
        if (gScriptVar.pGameVarStruct->Contract8Status == 255) {
            gScriptVar.pGameVarStruct->Contract8Status = -1;
        }

        gScriptVar.pGameVarStruct->TyreCompound = pG->gameData.TyreCompound;

        // twice each in the original as well
        gScriptVar.pGameVarStruct->UnlockedClass = pG->gameData.UnlockedClass;
        gScriptVar.pGameVarStruct->UnlockedClass = pG->gameData.UnlockedClass;
        gScriptVar.pGameVarStruct->UnlockedEvent = pG->gameData.UnlockedEvent;
        gScriptVar.pGameVarStruct->UnlockedEvent = pG->gameData.UnlockedEvent;
        gScriptVar.pGameVarStruct->UnlockedRace = pG->gameData.UnlockedRace;
        gScriptVar.pGameVarStruct->UnlockedRace = pG->gameData.UnlockedRace;
        gScriptVar.pGameVarStruct->CurrentClass = pG->gameData.CurrentClass;
        gScriptVar.pGameVarStruct->CurrentClass = pG->gameData.CurrentClass;
        gScriptVar.pGameVarStruct->CurrentEvent = pG->gameData.CurrentEvent;
        gScriptVar.pGameVarStruct->CurrentEvent = pG->gameData.CurrentEvent;
        gScriptVar.pGameVarStruct->CurrentRace = pG->gameData.CurrentRace;
        gScriptVar.pGameVarStruct->CurrentRace = pG->gameData.CurrentRace;

        gScriptVar.pGameVarStruct->PlayerAgility = pG->gameData.PlayerAgility;
        gScriptVar.pGameVarStruct->PlayerAgility = pG->gameData.PlayerAgility;
        gScriptVar.pGameVarStruct->PlayerBalance = pG->gameData.PlayerBalance;
        gScriptVar.pGameVarStruct->PlayerBalance = pG->gameData.PlayerBalance;
        gScriptVar.pGameVarStruct->PlayerWeight = pG->gameData.PlayerWeight;
        gScriptVar.pGameVarStruct->PlayerWeight = pG->gameData.PlayerWeight;

        gScriptVar.pGameVarStruct->AirbrakePower = pG->gameData.AirbrakePower;
        gScriptVar.pGameVarStruct->AirbrakePowerTemp = pG->gameData.AirbrakePower;
        gScriptVar.pGameVarStruct->DownForce = pG->gameData.DownForce;
        gScriptVar.pGameVarStruct->DownForceTemp = pG->gameData.DownForce;
        gScriptVar.pGameVarStruct->RideHeight = pG->gameData.RideHeight;
        gScriptVar.pGameVarStruct->RideHeightTemp = pG->gameData.RideHeight;

        gScriptVar.pGameVarStruct->Language = pG->gameData.config.language;
        gScriptVar.pGameVarStruct->MusicVol = pG->gameData.config.musicVol;
        gScriptVar.pGameVarStruct->SfxVol = pG->gameData.config.sfxVol;
        gScriptVar.pGameVarStruct->CoPilotVol = pG->gameData.config.coPilotVol;
        gScriptVar.pGameVarStruct->EngineVol = pG->gameData.config.engineVol;
        gScriptVar.pGameVarStruct->Speaker = pG->gameData.config.bDolby;
        gScriptVar.pGameVarStruct->MusicGenre = pG->gameData.config.genre;

        gScriptVar.pGameVarStruct->ScreenMode = pG->gameData.config.ScreenMode;
        gScriptVar.pGameVarStruct->ScreenOffsetX = pG->gameData.config.screenOffsetX;
        gScriptVar.pGameVarStruct->ScreenOffsetY = pG->gameData.config.screenOffsetY;
    }

    scePrintf("Done.\n");
}

/*
================
ScriptFnFEPrepareSave

Script function: FEPrepareSave
================
*/
void ScriptFnFEPrepareSave(sScriptParameters *pParams)
{
    bool bForSave = pParams->uParameters.scInt[0];

    FEPrepareSave(bForSave);
}

/*
================
ScriptFnFEGetRiderStat

Script function: a value of a rider
================
*/
s32 ScriptFnFEGetRiderStat(sScriptParameters *pParams)
{
    sFrontEndClass *pG = &gFrontEndVar;
    s32 rider;
    s32 stat;

    rider = pParams->uParameters.scInt[0];
    stat = pParams->uParameters.scInt[1];

    return pG->pFeckDataDat->pRiderStats->stats[rider][stat];
}

/*
================
ScriptFnFESetRiderStat

Script function: sets a value of a rider
================
*/
void ScriptFnFESetRiderStat(sScriptParameters *pParams)
{
    sFrontEndClass *pG = &gFrontEndVar;
    s32 rider;
    s32 stat;
    s32 value;

    rider = pParams->uParameters.scInt[0];
    stat = pParams->uParameters.scInt[1];
    value = pParams->uParameters.scInt[2];

    pG->pFeckDataDat->pRiderStats->stats[rider][stat] = value;
}

float TEST_AnimX = 30.0f;
float TEST_AnimY = 60.0f;
float TEST_AnimZ = 300.0f;
bool TEST_ANIM_ABS = true;
u32 TEST_Time = 0;
float TEST_XAngle = 0.0f;
float TEST_ZAngle = 6.0f;
float TEST_Y_Offset = 0.0f;

/*
================
ScriptFnFERenderAnim

Script function that does nothing
================
*/
void ScriptFnFERenderAnim(sScriptParameters *pParams)
{
}

/*
================
FEGetTrackNFO

What the data of the career says about a race. NFOCode is the place of the byte in sRaceNFO
================
*/
u8 FEGetTrackNFO(s32 classNum, s32 eventNum, s32 raceNum, eNFOCodes NFOCode)
{
    sFrontEndClass *pG = &gFrontEndVar;
    sEventNFO *pEventNFO;
    sRaceNFO *pRaceNFO;
    u8 *pNFO;
    s32 i;
    s32 numRaces;

    pEventNFO = pG->pFeckDataDat->pTracksNFO->pEvents[classNum];
    numRaces = pEventNFO->numRaces;

    // each event ends after its last race. This takes all events to have as many as the first
    for (i = 0; i < eventNum; i++) {
        pEventNFO++;

        pEventNFO = (sEventNFO *) &pEventNFO[-1].raceNFO[numRaces];
    }

    pRaceNFO = &pEventNFO->raceNFO[raceNum];

    pNFO = (u8 *) ((int) pRaceNFO + NFOCode);

    return *pNFO;
}

/*
================
ScriptFnFEGetTrackNFO

Script function: FEGetTrackNFO
================
*/
u32 ScriptFnFEGetTrackNFO(sScriptParameters *pParams)
{
    s32 classNum = pParams->uParameters.scInt[0];
    s32 eventNum = pParams->uParameters.scInt[1];
    s32 raceNum = pParams->uParameters.scInt[2];
    s32 NFOCode = pParams->uParameters.scInt[3];

    return FEGetTrackNFO(classNum, eventNum, raceNum, NFOCode);
}

/*
================
ScriptFnRaceLogicStartup

Script function: sets up a race with fixed values for the most part
================
*/
void ScriptFnRaceLogicStartup(sScriptParameters *pParams)
{
    sScriptGameVars *pGV = gScriptVar.pGameVarStruct;
    s32 numBikes = pGV->NumBikes;
    s32 numHuman = pGV->NumPlayers;
    s32 currentRace = pGV->CurrentRace;
    s32 raceType = pGV->GameMode;
    s32 raceSubType = pGV->GameSubMode;

    RaceLogicStartup(numBikes, numHuman, currentRace + 1, raceType, raceSubType, RIDER_DIVA, XG_TEAM_INDEPENDENT,
            XG_CLASS_OPEN, WEATHER_CLEAR_SKIES, 3, true, 0, NULL);
}

/*
================
ScriptFnRaceLogicStartEvent

Script function: starts the race that was chosen in the menus
================
*/
void ScriptFnRaceLogicStartEvent(sScriptParameters *pParams)
{
    sScriptGameVars *pGV = gScriptVar.pGameVarStruct;
    sRaceInfo *pRaceInfo = &gGameVar.raceInfo;
    s32 numBikes;
    s32 numHuman;
    s32 raceType;
    s32 currentEvent;
    s32 currentClass;
    s32 currentRace;

    numBikes = pGV->NumBikes;
    numHuman = pGV->NumPlayers;
    currentRace = pGV->CurrentRace;
    raceType = pGV->GameMode;

    currentEvent = pGV->CurrentEvent;
    currentClass = pGV->CurrentClass;

    if (raceType == RACE_TYPE_ARCADE || raceType == RACE_TYPE_TIMETRIAL) {
        currentClass = pGV->ArcadeTier;
    }

    switch (raceType) {
    case RACE_TYPE_ARCADE:
        numBikes = 12;
        numHuman = pGV->NumPlayers;
        pRaceInfo->levelNo = pGV->ArcadeTrack + 1;
        pRaceInfo->numLaps = 3;
        break;

    case RACE_TYPE_TIMETRIAL:
        numBikes = 1;
        numHuman = 1;
        break;

    case RACE_TYPE_DEATHMATCH:
    case RACE_TYPE_DEMO:
        numBikes = gAttractmodeVar.pReplay[gAttractmodeVar.which]->numBikes;
        numHuman = 1;
        pRaceInfo->levelNo = gAttractmodeVar.pReplay[gAttractmodeVar.which]->level;
        pRaceInfo->numLaps = 1;
        break;

    case RACE_TYPE_BOOSTMODE:
        numBikes = 12;
        numHuman = pGV->NumPlayers;
        break;

    case RACE_TYPE_CAREER:
        pRaceInfo->levelNo = FEGetTrackNFO(currentClass, currentEvent, currentRace, NFO_TRACKNUM) + 1;
        pRaceInfo->numLaps = FEGetTrackNFO(currentClass, currentEvent, currentRace, NFO_NUMLAPS) + 1;
        pRaceInfo->raceType = RACE_TYPE_CAREER;
        pRaceInfo->raceSubType = FEGetTrackNFO(currentClass, currentEvent, currentRace, NFO_TRACKTYPE);
        numBikes = 12;
        numHuman = 1;
        break;

    case RACE_TYPE_COVERDEMO:
        numBikes = 4;
        numHuman = 1;
        pRaceInfo->levelNo = 17;
        pRaceInfo->numLaps = 2;
        break;
    }

    RaceLogicStartEvent(numBikes, numHuman, currentClass, currentEvent, currentRace);
}

/*
================
ScriptFnGetTimeMS

Script function: the time in milliseconds
================
*/
u32 ScriptFnGetTimeMS(sScriptParameters *pParams)
{
    u32 time = GetTimeMS();

    return time;
}

/*
================
FrontEndCheckCheatCode

Does what a cheat code asks for:
FREEPLAY opens all races of the career
WIBBLE   opens all tracks and kinds of races of the arcade mode
UPCLASS  and a letter from A to F: goes on with the career in that class, or with all of it complete
UPCLAST  the same, with the points for it
XGTEAM   and a letter from A to H: opens the teams, and joins one
================
*/
void FrontEndCheckCheatCode(char *pCheatCode)
{
    DebugPrintf(0xDFFFFFFF, "** Check Cheat Table for: ** \"%s\" **\n", pCheatCode);

    if (strcmp(pCheatCode, "FREEPLAY") == 0) {
        SoundFeckSound(6);

        DebugPrintf(0xDFFFFFFF, "** Cheat OK **\n");

        gScriptVar.pGameVarStruct->UnlockedClass = 20;
        gScriptVar.pGameVarStruct->UnlockedEvent = 20;
        gScriptVar.pGameVarStruct->UnlockedRace = 20;
    }

    if (strcmp(pCheatCode, "WIBBLE  ") == 0) {
        int track;

        SoundFeckSound(4);

        DebugPrintf(0xDFFFFFFF, "** Cheat OK **\n");

        for (track = 0; track < 28; track++) {
            gFrontEndVar.gameData.OpenedArcadeTracks[track] = 1;
        }
        gFrontEndVar.gameData.OpenedGameModes[0] = 1;
        gFrontEndVar.gameData.OpenedGameModes[1] = 1;
        gFrontEndVar.gameData.OpenedGameModes[2] = 1;
        gFrontEndVar.gameData.OpenedGameModes[3] = 1;
        gFrontEndVar.gameData.OpenedGameModes[4] = 1;
        gFrontEndVar.gameData.OpenedGameModes[5] = 1;
        gFrontEndVar.gameData.OpenedGameModes[6] = 1;
        gFrontEndVar.gameData.OpenedGameModes[7] = 1;

        gFrontEndVar.gameData.OpenedSecondryWeapon[0] = 7;
        gScriptVar.pGameVarStruct->GameMode = RACE_TYPE_ARCADE;
        gScriptVar.pGameVarStruct->UnlockedClass = 5;
        FeckLibSwitchMenuTag(18);
    }

    if (strncmp(pCheatCode, "UPCLASS", 7) == 0) {
        int Class = pCheatCode[7] - 'A';

        SoundFeckSound(4);

        DebugPrintf(0xDFFFFFFF, "** Cheat OK **\n");

        gScriptVar.pGameVarStruct->UnlockedClass = 20;
        gScriptVar.pGameVarStruct->UnlockedEvent = 20;
        gScriptVar.pGameVarStruct->UnlockedRace = 20;

        if (Class >= 0 && Class < 5) {
            gScriptVar.pGameVarStruct->CurrentClass = Class;
        }
        if (Class == 5) {
            gScriptVar.pGameVarStruct->UnlockComplete = 1;
        }
        if (gScriptVar.pGameVarStruct->PlayerTeam == 0) {
            gScriptVar.pGameVarStruct->PlayerTeam = 1;
        }
        gScriptVar.pGameVarStruct->GameMode = RACE_TYPE_CAREER;
        FeckLibSwitchMenuTag(5);
        gCareerCheatOn = 1;
    }

    if (strncmp(pCheatCode, "UPCLAST", 7) == 0) {
        int Class = pCheatCode[7] - 'A';
        int i;

        SoundFeckSound(4);

        DebugPrintf(0xDFFFFFFF, "** Cheat OK **\n");

        gScriptVar.pGameVarStruct->UnlockedClass = 20;
        gScriptVar.pGameVarStruct->UnlockedEvent = 20;
        gScriptVar.pGameVarStruct->UnlockedRace = 20;

        if (Class >= 0 && Class < 5) {
            gScriptVar.pGameVarStruct->CurrentClass = Class;
        }
        if (Class == 5) {
            gScriptVar.pGameVarStruct->UnlockComplete = 1;
        }

        // each class also gets the points of the classes below it
        switch (Class) {
        case 4:
            for (i = 0; i < 4; i++) {
                gFrontEndVar.gameData.HighestEventScores[3][i] = 96;
            }
        case 3:
            for (i = 0; i < 4; i++) {
                gFrontEndVar.gameData.HighestEventScores[2][i] = 54;
            }
        case 2:
            for (i = 0; i < 6; i++) {
                gFrontEndVar.gameData.HighestEventScores[1][i] = 30;
            }
        case 1:
            gFrontEndVar.gameData.HighestEventScores[0][0] = 12;
        }

        if (gScriptVar.pGameVarStruct->PlayerTeam == 0) {
            gScriptVar.pGameVarStruct->PlayerTeam = 1;
        }
        gScriptVar.pGameVarStruct->GameMode = RACE_TYPE_CAREER;
        FeckLibSwitchMenuTag(5);
        gCareerCheatOn = 1;
    }

    if (strncmp(pCheatCode, "XGTEAM", 6) == 0) {
        int Class = pCheatCode[6] - 'A';

        SoundFeckSound(4);

        DebugPrintf(0xDFFFFFFF, "** Cheat OK **\n");

        gScriptVar.pGameVarStruct->UnlockTerranova = 1;
        gScriptVar.pGameVarStruct->UnlockScarecrow = 1;
        gScriptVar.pGameVarStruct->UnlockTemplar = 1;
        gScriptVar.pGameVarStruct->UnlockVixen = 1;
        gScriptVar.pGameVarStruct->UnlockPalus = 1;
        gScriptVar.pGameVarStruct->UnlockManta = 1;
        gScriptVar.pGameVarStruct->UnlockStarcom = 1;
        // BUG: Manta for the second time, so Talon stays locked
        gScriptVar.pGameVarStruct->UnlockManta = 1;

        if (Class >= 0 && Class < 8) {
            gScriptVar.pGameVarStruct->PlayerTeam = Class;
            strcpy(pCheatCode, "UPCLASS");
        } else {
            gScriptVar.pGameVarStruct->PlayerTeam = 1;
        }
    } else {
        SoundFeckSound(4);
    }
}

/*
================
ScriptFnNameEntryFunc

Script function: enters a text letter by letter. Up and down change the last letter, left takes it away and right adds one
================
*/
u32 ScriptFnNameEntryFunc(sScriptParameters *pParams)
{
    static s32 upTime = 0;
    static u32 downTime = 0;
    static u32 debounce = 700;
    char *pBuf = (char *) pParams->uParameters.scInt[0];
    s32 bufLen = pParams->uParameters.scInt[1];
    s32 len;
    char *pChar;

    len = strlen(pBuf);
    pChar = pBuf + len - 1;

    // a new press counts at once
    if (MyInputPadIsButtonHit(PAD_DPAD_UP) || MyInputPadIsButtonHit(PAD_STICK1_UP) || MyInputPadIsButtonHit(PAD_DPAD_DOWN)
            || MyInputPadIsButtonHit(PAD_STICK1_DOWN)) {
        debounce = 0;
    }

    if (MyInputPadIsButtonHeld(PAD_DPAD_UP) || MyInputPadIsButtonHeld(PAD_STICK1_UP)) {
        if (upTime + debounce < GetTimeMS()) {
            debounce = 150;
            upTime = GetTimeMS();
            (*pChar)++;

            if (*pChar < 'A') {
                *pChar = 'A';
            } else if (*pChar > 'Z') {
                *pChar = ' ';
            }
            SoundFeckSound(0);
        }
    } else if (MyInputPadIsButtonHeld(PAD_DPAD_DOWN) || MyInputPadIsButtonHeld(PAD_STICK1_DOWN)) {
        if (downTime + debounce < GetTimeMS()) {
            debounce = 150;
            downTime = GetTimeMS();
            (*pChar)--;

            if (*pChar < ' ') {
                *pChar = 'Z';
            } else if (*pChar < 'A') {
                *pChar = ' ';
            }
            SoundFeckSound(1);
        }
    } else if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
        if (len > 1) {
            *pChar = '\0';

            SoundFeckSound(3);
        } else {
            SoundFeckSound(4);

            *pChar = 'A';
        }
    } else if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
        if (len < bufLen) {
            strcat(pBuf, "A");

            SoundFeckSound(2);
        } else {
            SoundFeckSound(4);
        }
    } else if (MyInputPadIsButtonHit(PAD_CROSS)) {
        if (pBuf == gFrontEndVar.cheatCodeText) {
            FrontEndCheckCheatCode(pBuf);
        }
    } else {
        debounce = 700;
    }

    SetupNewCareer();

    return 1;
}

/*
================
ScriptFnGalleryViewer

Script function: shows the pictures of the gallery. Left and right go through a set, and triangle leaves it
================
*/
void ScriptFnGalleryViewer(sScriptParameters *pParams)
{
    s32 pictureSet = pParams->uParameters.scInt[0];
    sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
    u32 i;
    sGallerySet *pSet;
    sXTexture *pXTX;

    pSet = gFrontEndVar.pFeckDataDat->pGalleryRes->pSets[pictureSet];

    if (!pSprite->state[0].pTexture) {
        pSprite->objHead.state = 0.0f;
        pSprite->objHead.prevState = 0.0f;
        pSprite->objHead.renderFrac = 1.0f;
    }

    if (!ResIsStreamLoaded(&pSet->pPic[pSet->currentPic])) {
        ResStreamLoad(gFrontEndVar.pFeckDataDat, (void **) &pSet->pPic[pSet->currentPic], NULL);

        FeckLibSetState(gFeckLibVar.pCurrentObj, 0.0f);
        InputPadClearHitsAllPads();
    }

    if (ResIsStreamLoaded(&pSet->pPic[pSet->currentPic])) {
        if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
            for (i = 0; i < pSprite->objHead.numStates; i++) {
                pSprite->state[i].pTexture = NULL;
            }
            pSprite->objHead.state = 0.0f;
            pSprite->objHead.prevState = 0.0f;
            pSprite->objHead.renderFrac = 1.0f;

            ResStreamFree(gFrontEndVar.pFeckDataDat, (void **) &pSet->pPic[pSet->currentPic]);
            return;
        }

        if ((MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) && pSet->currentPic > 0) {
            for (i = 0; i < pSprite->objHead.numStates; i++) {
                pSprite->state[i].pTexture = NULL;
            }
            pSprite->objHead.state = 0.0f;
            pSprite->objHead.prevState = 0.0f;
            pSprite->objHead.renderFrac = 1.0f;
            XSetTexture(0, NULL);
            XSetTexture(1, NULL);
            XSetTexture(2, NULL);
            XSetTexture(3, NULL);
            ResStreamFree(gFrontEndVar.pFeckDataDat, (void **) &pSet->pPic[pSet->currentPic]);

            pSet->currentPic--;
        } else if ((MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) && pSet->currentPic < pSet->numPics - 1) {
            for (i = 0; i < pSprite->objHead.numStates; i++) {
                pSprite->state[i].pTexture = NULL;
            }
            pSprite->objHead.state = 0.0f;
            pSprite->objHead.prevState = 0.0f;
            pSprite->objHead.renderFrac = 1.0f;

            XSetTexture(0, NULL);
            XSetTexture(1, NULL);
            XSetTexture(2, NULL);
            XSetTexture(3, NULL);
            ResStreamFree(gFrontEndVar.pFeckDataDat, (void **) &pSet->pPic[pSet->currentPic]);

            pSet->currentPic++;
        } else {
            pXTX = pSet->pPic[pSet->currentPic];
            for (i = 0; i < pSprite->objHead.numStates; i++) {
                pSprite->state[i].pTexture = (sFeckTexture *) pXTX;
            }

            FeckLibSetState(gFeckLibVar.pCurrentObj, 1.0f);
        }
    }
}

/*
================
ScriptFnTrackViewer

Script function: shows the picture of the arcade track that is chosen
================
*/
void ScriptFnTrackViewer(sScriptParameters *pParams)
{
    s32 pictureSet = pParams->uParameters.scInt[0];
    sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
    u32 i;
    sGallerySet *pSet;
    sXTexture *pXTX;
    s32 currentPic;

    pSet = gFrontEndVar.pFeckDataDat->pGalleryRes->pSets[pictureSet];

    if (!pSprite->state[0].pTexture) {
        pSprite->objHead.state = 0.0f;
        pSprite->objHead.prevState = 0.0f;
        pSprite->objHead.renderFrac = 1.0f;
    }

    currentPic = gScriptVar.pGameVarStruct->ArcadeTrack;

    if (!ResIsStreamLoaded(&pSet->pPic[currentPic])) {
        ResStreamLoad(gFrontEndVar.pFeckDataDat, (void **) &pSet->pPic[currentPic], NULL);

        FeckLibSetState(gFeckLibVar.pCurrentObj, 0.0f);
        InputPadClearHitsAllPads();
    }

    if (ResIsStreamLoaded(&pSet->pPic[currentPic])) {
        if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
            for (i = 0; i < pSprite->objHead.numStates; i++) {
                pSprite->state[i].pTexture = NULL;
            }
            pSprite->objHead.state = 0.0f;
            pSprite->objHead.prevState = 0.0f;
            pSprite->objHead.renderFrac = 1.0f;

            ResStreamFree(gFrontEndVar.pFeckDataDat, (void **) &pSet->pPic[currentPic]);
            return;
        }

        pXTX = pSet->pPic[currentPic];
        for (i = 0; i < pSprite->objHead.numStates; i++) {
            pSprite->state[i].pTexture = (sFeckTexture *) pXTX;
        }

        FeckLibSetState(gFeckLibVar.pCurrentObj, 1.0f);
    }
}

/*
================
ScriptFnRestartRace

Script function: starts the race again
================
*/
void ScriptFnRestartRace(sScriptParameters *pParams)
{
    gGameVar.bIsReplay = false;
    GameChangeState(GAME_STATE_RACERESTART, __FILE__, 2617);
}

/*
================
ScriptFnQuitRace

Script function: gives up the race
================
*/
void ScriptFnQuitRace(sScriptParameters *pParams)
{
    SoundFeckSound(2);
    SoundUpdate(1);

    gbRaceQuit = true;
    RaceLogicEndRacing(0);
}

/*
================
ScriptFnPauseRace

Script function: pauses the race, or lets it go on
================
*/
void ScriptFnPauseRace(sScriptParameters *pParams)
{
    s32 bPause = pParams->uParameters.scInt[0];

    if (gGameVar.gameState != GAME_STATE_COUNTDOWN && gGameVar.gameState != GAME_STATE_RACE) {
        pParams->uParameters.scInt[0] = 0;
        bPause = 0;
    }

    gGameVar.bRacePaused = bPause != 0;

    if (bPause) {
        SndPauseAll();
    } else {
        gGamePausedBy = -1;
        RestrictPadUsage = -1;
        SndUnpauseAll();
        gControlsVar.resumed = 1;
    }
}

char *feRiderNames[12] = {
    "Diva", "Mark IV", "Gekko", "Jakar", "Inferno", "Romulus", "Katerina", "Jesuit", "Extra 1", "Extra 2", "Extra 3",
    "Extra 4"
};
int FERiderNameIndex[12][12] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 1, 0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
    { 2, 0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 3, 0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11 },
    { 4, 0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11 }, { 5, 0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11 },
    { 6, 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11 }, { 7, 0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11 },
    { 8, 0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11 }, { 9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11 },
    { 10, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11 }, { 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 }
};
int gPlaceSpacing = 25;

/*
================
ScriptFnFEShowResults

Script function: prints the places and points after a race. Whoever didn't finish comes last
================
*/
void ScriptFnFEShowResults(sScriptParameters *pParams)
{
    char buffer[64];
    char buffer2[64];
    s32 rider;
    sVec2 verts[4];
    f32 y;
    int rider_in_pos[12];
    int Finished[12];

    if (gScriptVar.pGameVarStruct->GameMode != RACE_TYPE_TIMETRIAL) {
        int pos;
        int bike;
        int tPos[12];

        FontSetDefaults();
        FontSetResidentFont(0);
        FontSetColour(0xFFFFFFFF);
        FontSetJustify(FONT_JUSTIFY_NONE, FONT_V_TOP);

        for (pos = 0; pos < (s32) gGameVar.raceInfo.numTotalPlayers; pos++) {
            tPos[pos] = gRaceResults_Pos[pos];
            rider_in_pos[pos] = 13;
        }

        for (pos = 0; pos < (s32) gGameVar.raceInfo.numTotalPlayers; pos++) {
            int lowest;
            int lowest_pos;
            int dnf = 0;

            lowest = 12;
            lowest_pos = -1;
            for (bike = 0; bike < (s32) gGameVar.raceInfo.numTotalPlayers; bike++) {
                if (tPos[bike] <= lowest && tPos[bike] < 9) {
                    lowest = tPos[bike];
                    lowest_pos = bike;
                }
                if (tPos[bike] == 9) {
                    dnf = bike;
                }
            }

            if (lowest_pos == -1) {
                Finished[pos] = 0;
                rider_in_pos[pos] = dnf;
                tPos[dnf] = 13;
            } else {
                Finished[lowest - 1] = 1;
                rider_in_pos[lowest - 1] = lowest_pos;
                tPos[lowest_pos] = 13;
            }
        }

        for (rider = 0; rider < (s32) gGameVar.raceInfo.numTotalPlayers; rider++) {
            y = gResultsScrollPos + gPlaceSpacing * rider;
            verts[0].x = 64.0f;
            verts[0].y = y;
            verts[1].x = 128.0f;
            verts[1].y = y;
            verts[2].x = 64.0f;
            verts[2].y = y + 64.0f;
            verts[3].x = 128.0f;
            verts[3].y = y + 64.0f;

            if (Finished[rider]) {
                int chr;
                int *name;
                int Points[14] = { 10, 8, 6, 4, 3, 2, 1, 0, 0, 0, 0, 0, 0, 0 };

                name = FERiderNameIndex[gScriptVar.pGameVarStruct->CharacterSelected];
                chr = name[rider_in_pos[rider]];

                sprintf(buffer, "%d. %s", rider + 1, feRiderNames[chr]);
                sprintf(buffer2, "PTS %d", Points[rider]);
            } else {
                int chr;
                int *name;

                name = FERiderNameIndex[gScriptVar.pGameVarStruct->CharacterSelected];
                chr = name[rider_in_pos[rider]];

                sprintf(buffer, "%d. %s", rider + 1, feRiderNames[chr]);
                sprintf(buffer2, "DNF");
            }

            FontSetColour(0xFFFFFFFF);
            FontPrint(150.0f, y + 26.0f, 1, buffer);
            FontPrint(400.0f, y + 26.0f, 1, buffer2);
        }
    }
}

/*
================
ControllerSwapNums

Swaps two of the eight numbers of the pad's settings
================
*/
void ControllerSwapNums(s32 find, s32 newNum)
{
    s32 *pNums = &gScriptVar.pGameVarStruct->PosFire1;
    s32 *pFind = NULL;
    s32 *pNew = NULL;
    s32 i;

    for (i = 0; i < 8; i++) {
        if (find == pNums[i]) {
            pFind = &pNums[i];
        }
    }

    for (i = 0; i < 8; i++) {
        if (newNum == pNums[i]) {
            pNew = &pNums[i];
        }
    }

    find = *pFind;
    *pFind = *pNew;
    *pNew = find;
}

u16 gFEControllerConfig[4][3][8] = {
    { { 2, 3, 5, 6, 0, 6, 1, 6 }, { 5, 3, 6, 2, 1, 4, 0, 6 }, { 5, 4, 3, 2, 1, 0, 1, 1 } },
    { { 2, 3, 5, 6, 0, 6, 1, 6 }, { 5, 3, 6, 2, 1, 4, 0, 6 }, { 4, 3, 2, 0, 5, 5, 1, 1 } },
    { { 2, 3, 5, 6, 0, 6, 1, 6 }, { 5, 3, 6, 2, 1, 4, 0, 6 }, { 5, 4, 3, 2, 1, 0, 1, 1 } },
    { { 2, 3, 5, 6, 0, 6, 1, 6 }, { 5, 3, 6, 2, 1, 4, 0, 6 }, { 4, 3, 2, 0, 5, 5, 1, 1 } }
};

/*
================
ScriptFnControllerSelection

Script function: forgets the presses of left and right
================
*/
int ScriptFnControllerSelection(sScriptParameters *pParams)
{
    // BUG: PAD_STICK1_LEFT is meant
    if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
        InputPadClearHitsAllPads();
    }

    if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
        InputPadClearHitsAllPads();
    }

    return 0;
}

/*
================
ScriptFnSetNextControllerItem

Script function: gives a button of the chosen setting its next use
================
*/
int ScriptFnSetNextControllerItem(sScriptParameters *pParams)
{
    s32 Item;
    sScriptGameVars *gVar = gScriptVar.pGameVarStruct;
    int Player;
    int SelectedConfig;

    Player = gVar->NumPlayers;

    if (gVar->CurrentPad == 1) {
        SelectedConfig = gVar->ControllerConfigP2Temp;
    } else {
        SelectedConfig = gVar->ControllerConfigP1Temp;
    }

    Item = pParams->uParameters.scInt[0];

    scePrintf("Increment item for option %d, player %d\n", Item, Player);

    if (Item >= 8) {
        Item = 0;
    }

    gFEControllerConfig[Player][SelectedConfig][Item]++;
    if (gFEControllerConfig[Player][SelectedConfig][Item] > 6) {
        gFEControllerConfig[Player][SelectedConfig][Item] = 0;
    }

    scePrintf("Increment item for option %d, player %d\n", Item, Player);

    return 0;
}

/*
================
ScriptFnControllerConfigFunc

Script function: asks for the buttons one after the other, then cross takes the setting over, triangle goes back to the old one and square
starts again
================
*/
void ScriptFnControllerConfigFunc(sScriptParameters *pParams)
{
    sScriptGameVars *pV = gScriptVar.pGameVarStruct;

    if (pV->CurrentEdit < 6) {
        if (InputPadIsButtonHit(pV->CurrentPad, PAD_CROSS)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosFire1);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_SQUARE)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosFire2);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_CIRCLE)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosFire3);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_TRIANGLE)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosFire4);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_L1)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosL1);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_L2)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosL2);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_R1)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosR1);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_R2)) {
            ControllerSwapNums(pV->CurrentEdit, pV->PosR2);
            pV->CurrentEdit++;
            SoundFeckSound(2);
        }

        InputPadClearHits(pV->CurrentPad);
    } else {
        if (InputPadIsButtonHit(pV->CurrentPad, PAD_CROSS)) {
            SoundFeckSound(2);
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][0] = pV->PosFire1;
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][1] = pV->PosFire2;
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][2] = pV->PosFire3;
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][3] = pV->PosFire4;
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][4] = pV->PosL1;
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][5] = pV->PosL2;
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][6] = pV->PosR1;
            gFrontEndVar.config.controllerConfig[pV->CurrentPad][7] = pV->PosR2;

            pV->CurrentPad = 0;
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_TRIANGLE)) {
            pV->PosFire1 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][0];
            pV->PosFire2 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][1];
            pV->PosFire3 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][2];
            pV->PosFire4 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][3];
            pV->PosL1 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][4];
            pV->PosL2 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][5];
            pV->PosR1 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][6];
            pV->PosR2 = gFrontEndVar.config.controllerConfig[pV->CurrentPad][7];

            SoundFeckSound(3);
        } else if (InputPadIsButtonHit(pV->CurrentPad, PAD_SQUARE)) {
            pV->CurrentEdit = 0;
            SoundFeckSound(2);
            InputPadClearHits(pV->CurrentPad);
        }
    }
}

/*
================
FrontEndRegisterScriptFunctions

Tells the script system about the functions of this file
================
*/
void FrontEndRegisterScriptFunctions(void)
{
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FEGETSAVEINFO, ScriptFnFEGetSaveInfo);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FEPREPARESAVE, ScriptFnFEPrepareSave);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FEGETRIDERSTAT, ScriptFnFEGetRiderStat);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FESETRIDERSTAT, ScriptFnFESetRiderStat);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FERENDERANIM, ScriptFnFERenderAnim);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FEGETTRACKNFO, ScriptFnFEGetTrackNFO);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_RACELOGICSTARTUP, ScriptFnRaceLogicStartup);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_RACELOGICSTARTEVENT, ScriptFnRaceLogicStartEvent);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_GETTIMEMS, ScriptFnGetTimeMS);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_RESTARTRACE, ScriptFnRestartRace);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PAUSERACE, ScriptFnPauseRace);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_QUITRACE, ScriptFnQuitRace);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_GALLERYVIEWER, ScriptFnGalleryViewer);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FETRACKVIEWER, ScriptFnTrackViewer);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FESHOWRESULTS, ScriptFnFEShowResults);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CONTROLLERSELECTION, ScriptFnControllerSelection);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_SETNEXTCONTROLLERITEM, ScriptFnSetNextControllerItem);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_LAYERCALLBACK, ScriptFnLayerCallback);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_OBJECTCALLBACK, ScriptFnObjectCallback);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_SOUNDSETLEVELS, ScriptFnSoundSetLevels);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYSMACHINE, ScriptFnCardSysMachine);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYSMAINTEXT, ScriptFnCardSysMainText);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYSLEFTTEXT, ScriptFnCardSysLeftText);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYSRIGHTTEXT, ScriptFnCardSysRightText);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYSSTART, ScriptFnCardSysStart);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYSDOESFILEEXIST, ScriptFnCardSysDoesFileExist);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYSDELETE, ScriptFnCardSysDelete);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSYS3RDBUTTONTEXT, ScriptFnCardSys3rdButtonText);
}

/*
================
MyFeckLibSetOptionStates

Shows which option of a layer is chosen. An option that can't be chosen is greyed out
================
*/
void MyFeckLibSetOptionStates(sFeckOptions *pOptions, s32 option, bool bFade)
{
    sFeckOption *pOption = &pOptions->options[option];
    s32 i;
    s32 o;

    if (pOption->deselectedState == pOption->selectedState) {
        for (o = 0; o < pOption->numObjects; o++) {
            if (bFade) {
                FeckLibSetState(pOption->pObject[o], MIN(pOption->selectedState, pOption->pObject[o]->numStates - 1));
            } else {
                FeckLibSetStateNoPrev(pOption->pObject[o], MIN(pOption->selectedState, pOption->pObject[o]->numStates - 1));
            }
        }
    } else {
        for (i = 0; i < pOptions->numOptions; i++) {
            pOption = &pOptions->options[i];
            for (o = 0; o < pOption->numObjects; o++) {
                sFeckObject *pObj = pOption->pObject[o];
                bool bGrey = pOption->optionFlags & FECK_OPTION_GREY;

                if (bGrey) {
                    pObj->objectFlags |= FECK_OBJ_GREYED;
                } else {
                    pObj->objectFlags &= ~FECK_OBJ_GREYED;
                }

                if (option == i) {
                    if (bGrey && pObj->numStates >= 3 && pOption->deselectedState == 0 && pOption->selectedState == 1) {
                        pObj->objectFlags &= ~FECK_OBJ_GREYED;
                        if (bFade) {
                            FeckLibSetState(pObj, 2.0f);
                        } else {
                            FeckLibSetStateNoPrev(pObj, 2.0f);
                        }
                    } else {
                        if (bFade) {
                            FeckLibSetState(pObj, pOption->selectedState);
                        } else {
                            FeckLibSetStateNoPrev(pObj, pOption->selectedState);
                        }
                    }
                } else {
                    if (bGrey && pObj->numStates >= 3 && pOption->deselectedState == 0 && pOption->selectedState == 1) {
                        if (bFade) {
                            FeckLibSetState(pObj, 2.0f);
                        } else {
                            FeckLibSetStateNoPrev(pObj, 2.0f);
                        }
                    } else {
                        if (bFade) {
                            FeckLibSetState(pObj, pOption->deselectedState);
                        } else {
                            FeckLibSetStateNoPrev(pObj, pOption->deselectedState);
                        }
                    }
                }
            }
        }
    }
}

float gNTSCYScale = 0.95f;

/*
================
ScriptFnLayerCallback

Script function of the menus' layers: the name of the current layer says what is to be done
================
*/
void ScriptFnLayerCallback(void)
{
    static bool InitRaceType = false;
    static int LastRaceType = 3;
    sFeckObjectLayer *pCurrentLayer;
    sFeckObjectLayer *pCurrentLayer1;
    char *pLayerName;
    char *pLayerName1;

    pCurrentLayer = gFeckLibVar.pCurrentMenu->pCurrentLayer;
    pCurrentLayer1 = gFeckLibVar.pCurrentLayer;

    pLayerName = pCurrentLayer->objHead.name;
    pLayerName1 = pCurrentLayer1->objHead.name;

    if (strncmp(pLayerName1, "Foreground", 10) == 0) {
        if (gFeckLibVar.menuFrac < 1.0f) {
            pCurrentLayer1->layerOptions.currentOption = 0;
            InitRaceType = true;
            LastRaceType = 0;
        }
    }

    // the events of each class: one with its lock set can't be chosen, and when all are locked the points decide whether the career goes on
    if (strncmp(pLayerName1, "icons1", 6) == 0 && gScriptVar.pGameVarStruct->CurrentClass == 1) {
        int event;
        int NumComplete = 0;
        sFeckOption *pOption;

        for (event = 0; event < 6; event++) {
            pOption = &pCurrentLayer1->layerOptions.options[event];
            if (gFrontEndVar.gameData.Class1EventsLock[event] == 0 || gScriptVar.pGameVarStruct->UnlockComplete == 1) {
                pOption->optionFlags &= ~(FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED);
            } else {
                pOption->optionFlags |= FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED;
                NumComplete++;
            }
        }
        if (gScriptVar.pGameVarStruct->CurrentClass == 1 && gScriptVar.pGameVarStruct->UnlockComplete == 0) {
            if (NumComplete == 6) {
                if (gScriptVar.pGameVarStruct->PlayerPoints >= 192) {
                    FeckLibSwitchMenuTag(128);
                } else {
                    ResetCareer();
                    FeckLibSwitchMenuTag(182);
                }
            }
        }
        if (gFeckLibVar.optionFrac > 1.0f) {
            MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions, pCurrentLayer1->layerOptions.currentOption, false);
        }
    }

    if (strncmp(pLayerName1, "icons2", 6) == 0 && gScriptVar.pGameVarStruct->CurrentClass == 2) {
        int event;
        int NumComplete = 0;
        sFeckOption *pOption;

        for (event = 0; event < 4; event++) {
            pOption = &pCurrentLayer1->layerOptions.options[event];
            if (gFrontEndVar.gameData.Class2EventsLock[event] == 0 || gScriptVar.pGameVarStruct->UnlockComplete == 1) {
                pOption->optionFlags &= ~(FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED);
            } else {
                pOption->optionFlags |= FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED;
                NumComplete++;
            }
        }
        if (gScriptVar.pGameVarStruct->CurrentClass == 2 && gScriptVar.pGameVarStruct->UnlockComplete == 0) {
            if (NumComplete == 4) {
                if (gScriptVar.pGameVarStruct->PlayerPoints >= 408) {
                    FeckLibSwitchMenuTag(129);
                } else {
                    ResetCareer();
                    FeckLibSwitchMenuTag(182);
                }
            }
        }
        if (gFeckLibVar.optionFrac > 1.0f) {
            MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions, pCurrentLayer1->layerOptions.currentOption, false);
        }
    }

    if (strncmp(pLayerName1, "icons3", 6) == 0 && gScriptVar.pGameVarStruct->CurrentClass == 3) {
        int event;
        int NumComplete = 0;
        sFeckOption *pOption;

        for (event = 0; event < 3; event++) {
            pOption = &pCurrentLayer1->layerOptions.options[event];
            if (gFrontEndVar.gameData.Class3EventsLock[event] == 0 || gScriptVar.pGameVarStruct->UnlockComplete == 1) {
                pOption->optionFlags &= ~(FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED);
            } else {
                pOption->optionFlags |= FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED;
                NumComplete++;
            }
        }
        if (gScriptVar.pGameVarStruct->CurrentClass == 3 && gScriptVar.pGameVarStruct->UnlockComplete == 0) {
            if (NumComplete == 3) {
                if (gScriptVar.pGameVarStruct->PlayerPoints >= 792) {
                    FeckLibSwitchMenuTag(130);
                } else {
                    ResetCareer();
                    FeckLibSwitchMenuTag(182);
                }
            }
        }
        if (gFeckLibVar.optionFrac > 1.0f) {
            MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions, pCurrentLayer1->layerOptions.currentOption, false);
        }
    }

    if (strncmp(pLayerName1, "icon global", 11) == 0 && gScriptVar.pGameVarStruct->CurrentClass == 4) {
        int event;
        int NumComplete = 0;
        sFeckOption *pOption;

        for (event = 0; event < 1; event++) {
            pOption = &pCurrentLayer1->layerOptions.options[event];
            if (gFrontEndVar.gameData.Class4EventsLock[event] == 0 || gScriptVar.pGameVarStruct->UnlockComplete == 1) {
                pOption->optionFlags &= ~(FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED);
            } else {
                pOption->optionFlags |= FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED;
                NumComplete++;
            }
        }
        if (gScriptVar.pGameVarStruct->CurrentClass == 4 && gScriptVar.pGameVarStruct->UnlockComplete == 0) {
            if (NumComplete == 1) {
                if (gScriptVar.pGameVarStruct->PlayerPoints >= 1142) {
                    FeckLibSwitchMenuTag(131);
                } else {
                    ResetCareer();
                    FeckLibSwitchMenuTag(182);
                }
            }
        }
        if (gFeckLibVar.optionFrac > 1.0f) {
            MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions, pCurrentLayer1->layerOptions.currentOption, false);
        }
    }

    // the options of an arcade race
    if (strncmp(pLayerName1, "icons [02]", 10) == 0) {
        gArcadeAIBikes = MIN(8 - gScriptVar.pGameVarStruct->NumPlayers, gArcadeAIBikes);

        if (gScriptVar.pGameVarStruct->ArcadeTrack == 12 || gScriptVar.pGameVarStruct->ArcadeTrack == 14
                || gScriptVar.pGameVarStruct->ArcadeTrack == 16 || gScriptVar.pGameVarStruct->ArcadeTrack == 18) {
            gArcadeDayNight = 0;
        }

        switch (pCurrentLayer1->layerOptions.currentOption) {
        case 0:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                int Enabled = 0;

                do {
                    gScriptVar.pGameVarStruct->ArcadeRaceType++;
                    switch (gScriptVar.pGameVarStruct->ArcadeRaceType) {
                    case 0:
                        Enabled = 1;
                        break;
                    case 1:
                    case 2:
                    case 3:
                    case 4:
                    case 5:
                    case 6:
                        if (gFrontEndVar.gameData.OpenedGameModes[gScriptVar.pGameVarStruct->ArcadeRaceType] == 1) {
                            Enabled = 1;
                        } else {
                            Enabled = 0;
                        }
                        break;
                    case 7:
                        gScriptVar.pGameVarStruct->ArcadeRaceType = -1;
                        Enabled = 0;
                        break;
                    }
                } while (!Enabled);
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                int Enabled = 0;

                do {
                    gScriptVar.pGameVarStruct->ArcadeRaceType--;
                    switch (gScriptVar.pGameVarStruct->ArcadeRaceType) {
                    case -1:
                        gScriptVar.pGameVarStruct->ArcadeRaceType = 7;
                        Enabled = 0;
                        break;
                    case 0:
                        Enabled = 1;
                        break;
                    case 1:
                    case 2:
                    case 3:
                    case 4:
                    case 5:
                    case 6:
                        if (gFrontEndVar.gameData.OpenedGameModes[gScriptVar.pGameVarStruct->ArcadeRaceType] == 1) {
                            Enabled = 1;
                        } else {
                            Enabled = 0;
                        }
                        break;
                    }
                } while (!Enabled);
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
                RestoreGameParams();
                FeckLibSwitchMenuTag(19);
            }
            break;

        case 1:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                int Enabled = 0;

                do {
                    gScriptVar.pGameVarStruct->ArcadeTier++;
                    switch (gScriptVar.pGameVarStruct->ArcadeTier) {
                    case 0:
                        Enabled = 1;
                        break;
                    case 1:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 1) {
                            Enabled = 1;
                        }
                        break;
                    case 2:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 2) {
                            Enabled = 1;
                        }
                        break;
                    case 3:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 3) {
                            Enabled = 1;
                        }
                        break;
                    case 4:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 4) {
                            Enabled = 1;
                        }
                        break;
                    case 5:
                        gScriptVar.pGameVarStruct->ArcadeTier = -1;
                        break;
                    }
                } while (!Enabled);
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                int Enabled = 0;

                do {
                    gScriptVar.pGameVarStruct->ArcadeTier--;
                    switch (gScriptVar.pGameVarStruct->ArcadeTier) {
                    case -1:
                        Enabled = 0;
                        gScriptVar.pGameVarStruct->ArcadeTier = 5;
                        break;
                    case 0:
                        Enabled = 1;
                        break;
                    case 1:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 1) {
                            Enabled = 1;
                        }
                        break;
                    case 2:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 2) {
                            Enabled = 1;
                        }
                        break;
                    case 3:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 3) {
                            Enabled = 1;
                        }
                        break;
                    case 4:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 4) {
                            Enabled = 1;
                        }
                        break;
                    }
                } while (!Enabled);
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
                RestoreGameParams();
                FeckLibSwitchMenuTag(19);
            }
            break;

        case 2:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gArcadeAIBikes < 8 - gScriptVar.pGameVarStruct->NumPlayers) {
                    gArcadeAIBikes++;
                    SoundFeckSound(0);
                } else {
                    SoundFeckSound(4);
                }
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gArcadeAIBikes > 0) {
                    gArcadeAIBikes--;
                    SoundFeckSound(1);
                } else {
                    SoundFeckSound(4);
                }
            }
            if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
                RestoreGameParams();
                FeckLibSwitchMenuTag(19);
            }
            break;

        case 3:
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)
                    || MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->ArcadeTrack != 12 && gScriptVar.pGameVarStruct->ArcadeTrack != 14
                        && gScriptVar.pGameVarStruct->ArcadeTrack != 16
                        && gScriptVar.pGameVarStruct->ArcadeTrack != 18) {
                    gArcadeDayNight = 1 - gArcadeDayNight;
                    SoundFeckSound(0);
                } else {
                    gArcadeDayNight = 0;
                    SoundFeckSound(4);
                }
            }
            if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
                RestoreGameParams();
                FeckLibSwitchMenuTag(19);
            }
            break;

        case 4:
            if (MyInputPadIsButtonHit(PAD_CROSS)) {
                SetDefaultGameParams();
            }
            break;
        }
    }

    // the options of a time trial
    if (strncmp(pLayerName1, "TTOptions", 10) == 0) {
        gArcadeAIBikes = MIN(8 - gScriptVar.pGameVarStruct->NumPlayers, gArcadeAIBikes);

        if (gScriptVar.pGameVarStruct->ArcadeTrack == 12 || gScriptVar.pGameVarStruct->ArcadeTrack == 14
                || gScriptVar.pGameVarStruct->ArcadeTrack == 16 || gScriptVar.pGameVarStruct->ArcadeTrack == 18) {
            gArcadeDayNight = 0;
        }

        switch (pCurrentLayer1->layerOptions.currentOption) {
        case 0:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                int Enabled = 0;

                do {
                    gScriptVar.pGameVarStruct->ArcadeTier++;
                    switch (gScriptVar.pGameVarStruct->ArcadeTier) {
                    case 0:
                        Enabled = 1;
                        break;
                    case 1:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 1) {
                            Enabled = 1;
                        }
                        break;
                    case 2:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 2) {
                            Enabled = 1;
                        }
                        break;
                    case 3:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 3) {
                            Enabled = 1;
                        }
                        break;
                    case 4:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 4) {
                            Enabled = 1;
                        }
                        break;
                    case 5:
                        gScriptVar.pGameVarStruct->ArcadeTier = -1;
                        break;
                    }
                } while (!Enabled);
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                int Enabled = 0;

                do {
                    gScriptVar.pGameVarStruct->ArcadeTier--;
                    switch (gScriptVar.pGameVarStruct->ArcadeTier) {
                    case -1:
                        Enabled = 0;
                        gScriptVar.pGameVarStruct->ArcadeTier = 5;
                        break;
                    case 0:
                        Enabled = 1;
                        break;
                    case 1:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 1) {
                            Enabled = 1;
                        }
                        break;
                    case 2:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 2) {
                            Enabled = 1;
                        }
                        break;
                    case 3:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 3) {
                            Enabled = 1;
                        }
                        break;
                    case 4:
                        if (gScriptVar.pGameVarStruct->UnlockedClass >= 4) {
                            Enabled = 1;
                        }
                        break;
                    }
                } while (!Enabled);
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
                RestoreGameParams();
                FeckLibSwitchMenuTag(19);
            }
            break;

        case 1:
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)
                    || MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->ArcadeTrack != 12 && gScriptVar.pGameVarStruct->ArcadeTrack != 14
                        && gScriptVar.pGameVarStruct->ArcadeTrack != 16
                        && gScriptVar.pGameVarStruct->ArcadeTrack != 18) {
                    gArcadeDayNight = 1 - gArcadeDayNight;
                    SoundFeckSound(0);
                } else {
                    gArcadeDayNight = 0;
                    SoundFeckSound(4);
                }
            }
            if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
                RestoreGameParams();
                FeckLibSwitchMenuTag(19);
            }
            break;

        case 2:
            if (MyInputPadIsButtonHit(PAD_CROSS)) {
                SetDefaultGameParams();
            }
            break;
        }
    }

    switch (gScriptVar.pGameVarStruct->ArcadeTier) {
    case 1:
        feSelectP1SubSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP2SubSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP3SubSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP4SubSonicBike(pCurrentLayer1, pLayerName1);
        break;
    case 2:
        feSelectP1SonicBike(pCurrentLayer1, pLayerName1);
        feSelectP2SonicBike(pCurrentLayer1, pLayerName1);
        feSelectP3SonicBike(pCurrentLayer1, pLayerName1);
        feSelectP4SonicBike(pCurrentLayer1, pLayerName1);
        break;
    case 3:
        feSelectP1SuperSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP2SuperSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP3SuperSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP4SuperSonicBike(pCurrentLayer1, pLayerName1);
        break;
    case 4:
        feSelectP1HyperSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP2HyperSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP3HyperSonicBike(pCurrentLayer1, pLayerName1);
        feSelectP4HyperSonicBike(pCurrentLayer1, pLayerName1);
        break;
    }

    if (strncmp(pLayerName, "text", 4) == 0) {
        switch (gMainVar.BasicTVMode) {
        case X_TV_MODE_PAL:
            XSpriteTransform(TEST_X_ORIGIN, TEST_Y_ORIGIN, 1.0f, 1.0f);
            XEnable(X_SPRITE_TRANSFORM);
            break;
        case X_TV_MODE_NTSC:
            XSpriteTransform(TEST_X_ORIGIN, TEST_Y_ORIGIN, 1.0f, gNTSCYScale);
            XEnable(X_SPRITE_TRANSFORM);
            break;
        }
    }

    // the sound options
    if (strncmp(pLayerName, "lines2 [10]", 11) == 0) {
        switch (pCurrentLayer1->layerOptions.currentOption) {
        case 0:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                gScriptVar.pGameVarStruct->SpeakerTemp = 1 - gScriptVar.pGameVarStruct->SpeakerTemp;
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                gScriptVar.pGameVarStruct->SpeakerTemp = 1 - gScriptVar.pGameVarStruct->SpeakerTemp;
            }
            break;

        case 1:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->SfxVolTemp < 10.0f) {
                    gScriptVar.pGameVarStruct->SfxVolTemp += 1.0f;
                }
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gScriptVar.pGameVarStruct->SfxVolTemp > 0.0f) {
                    gScriptVar.pGameVarStruct->SfxVolTemp -= 1.0f;
                }
                InputPadClearHitsAllPads();
            }
            break;

        case 2:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->MusicVolTemp < 10.0f) {
                    gScriptVar.pGameVarStruct->MusicVolTemp += 1.0f;
                }
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gScriptVar.pGameVarStruct->MusicVolTemp > 0.0f) {
                    gScriptVar.pGameVarStruct->MusicVolTemp -= 1.0f;
                }
                InputPadClearHitsAllPads();
            }
            break;

        case 3:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->CoPilotVolTemp < 10.0f) {
                    gScriptVar.pGameVarStruct->CoPilotVolTemp += 1.0f;
                }
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gScriptVar.pGameVarStruct->CoPilotVolTemp > 0.0f) {
                    gScriptVar.pGameVarStruct->CoPilotVolTemp -= 1.0f;
                }
                InputPadClearHitsAllPads();
            }
            // no break: harmless, a press that was used here is cleared

        case 4:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->MusicGenreTemp == 1) {
                    gScriptVar.pGameVarStruct->MusicGenreTemp = 2;
                } else {
                    gScriptVar.pGameVarStruct->MusicGenreTemp = 1;
                }
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gScriptVar.pGameVarStruct->MusicGenreTemp == 1) {
                    gScriptVar.pGameVarStruct->MusicGenreTemp = 2;
                } else {
                    gScriptVar.pGameVarStruct->MusicGenreTemp = 1;
                }
            }
            break;
        }
    }

    if (strncmp(pLayerName1, "BikeSetup", 9) == 0 || strncmp(pLayerName, "BikeSetup", 9) == 0) {
        switch (pCurrentLayer1->layerOptions.currentOption) {
        case 0:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->DownForceTemp < 8) {
                    gScriptVar.pGameVarStruct->DownForceTemp++;
                }
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gScriptVar.pGameVarStruct->DownForceTemp > 1) {
                    gScriptVar.pGameVarStruct->DownForceTemp--;
                }
                InputPadClearHitsAllPads();
            }
            break;

        case 1:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->RideHeightTemp < 8) {
                    gScriptVar.pGameVarStruct->RideHeightTemp++;
                }
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gScriptVar.pGameVarStruct->RideHeightTemp > 1) {
                    gScriptVar.pGameVarStruct->RideHeightTemp--;
                }
                InputPadClearHitsAllPads();
            }
            break;

        case 2:
            if (MyInputPadIsButtonHit(PAD_DPAD_RIGHT) || MyInputPadIsButtonHit(PAD_STICK1_RIGHT)) {
                if (gScriptVar.pGameVarStruct->AirbrakePowerTemp < 8) {
                    gScriptVar.pGameVarStruct->AirbrakePowerTemp++;
                }
                InputPadClearHitsAllPads();
            }
            if (MyInputPadIsButtonHit(PAD_DPAD_LEFT) || MyInputPadIsButtonHit(PAD_STICK1_LEFT)) {
                if (gScriptVar.pGameVarStruct->AirbrakePowerTemp > 1) {
                    gScriptVar.pGameVarStruct->AirbrakePowerTemp--;
                }
                InputPadClearHitsAllPads();
            }
            break;
        }
    }

    if (strncmp(pLayerName1, "ResetCareer", 9) == 0) {
        int Player = gScriptVar.pGameVarStruct->CharacterSelected;

        gScriptVar.pGameVarStruct->PlayerAgility = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].agility;
        gScriptVar.pGameVarStruct->PlayerWeight = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].weight;
        gScriptVar.pGameVarStruct->PlayerBalance = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].balance;

        gAgility = gScriptVar.pGameVarStruct->PlayerAgility;
        gWeight = gScriptVar.pGameVarStruct->PlayerWeight;
        gBalance = gScriptVar.pGameVarStruct->PlayerBalance;
        RlSetAttributes(pCurrentLayer1);
        ResetCareer();
    }

    if (strncmp(pLayerName1, "NewCareerOption", 15) == 0) {
        if (gScriptVar.pGameVarStruct->CurrentClass == 0 && gScriptVar.pGameVarStruct->CurrentRace == 0
                && gScriptVar.pGameVarStruct->TyreCompound == 0.0f) {
            // there is no career to go on with
            pCurrentLayer1->layerOptions.options[0].optionFlags |= FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED;
            pCurrentLayer1->layerOptions.currentOption = 1;
        } else {
            pCurrentLayer1->layerOptions.options[0].optionFlags &= ~(FECK_OPTION_GREY | FECK_OPTION_REMOVED | FECK_OPTION_DISABLED);
        }
        if (gFeckLibVar.optionFrac > 1.0f) {
            MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions, pCurrentLayer1->layerOptions.currentOption, false);
        }
    }

    if (strncmp(pLayerName1, "ButtonConfig", 12) == 0) {
        int currentPad = gScriptVar.pGameVarStruct->CurrentPad;

        switch (currentPad) {
        case 0:
            if (!InputPadIsPresent(0)) {
                SoundFeckSound(4);
                FeckLibSwitchMenuTag(26);
            }
            break;
        case 1:
            if (!InputPadIsPresent(1)) {
                SoundFeckSound(4);
                FeckLibSwitchMenuTag(26);
            }
            break;
        case 2:
            if (!InputPadIsPresent(2)) {
                SoundFeckSound(4);
                FeckLibSwitchMenuTag(26);
            }
            break;
        case 3:
            if (!InputPadIsPresent(3)) {
                SoundFeckSound(4);
                FeckLibSwitchMenuTag(26);
            }
            break;
        }

        if (InputPadIsButtonHit(currentPad, PAD_DPAD_RIGHT) || InputPadIsButtonHit(currentPad, PAD_STICK1_RIGHT)) {
            switch (currentPad) {
            case 0:
                if (gScriptVar.pGameVarStruct->ControllerConfigP1Temp < 2) {
                    gScriptVar.pGameVarStruct->ControllerConfigP1Temp++;
                    SoundFeckSound(0);
                } else {
                    SoundFeckSound(4);
                }
                break;
            case 1:
                if (gScriptVar.pGameVarStruct->ControllerConfigP2Temp < 2) {
                    gScriptVar.pGameVarStruct->ControllerConfigP2Temp++;
                    SoundFeckSound(0);
                } else {
                    SoundFeckSound(4);
                }
                break;
            }
            InputPadClearHitsAllPads();
        }

        if (InputPadIsButtonHit(currentPad, PAD_DPAD_LEFT) || InputPadIsButtonHit(currentPad, PAD_STICK1_LEFT)) {
            switch (currentPad) {
            case 0:
                if (gScriptVar.pGameVarStruct->ControllerConfigP1Temp > 0) {
                    gScriptVar.pGameVarStruct->ControllerConfigP1Temp--;
                    SoundFeckSound(0);
                } else {
                    SoundFeckSound(4);
                }
                break;
            case 1:
                if (gScriptVar.pGameVarStruct->ControllerConfigP2Temp > 0) {
                    gScriptVar.pGameVarStruct->ControllerConfigP2Temp--;
                    SoundFeckSound(1);
                } else {
                    SoundFeckSound(4);
                }
                break;
            }
        }

        if (InputPadIsButtonHit(currentPad, PAD_CROSS)) {
            switch (currentPad) {
            case 0:
                gScriptVar.pGameVarStruct->ControllerConfigP1 = gScriptVar.pGameVarStruct->ControllerConfigP1Temp;
                SoundFeckSound(2);
                break;
            case 1:
                gScriptVar.pGameVarStruct->ControllerConfigP2 = gScriptVar.pGameVarStruct->ControllerConfigP2Temp;
                SoundFeckSound(2);
                break;
            }
            FeckLibSwitchMenuTag(26);
            InputPadClearHitsAllPads();
        }

        if (InputPadIsButtonHit(currentPad, PAD_TRIANGLE)) {
            switch (currentPad) {
            case 0:
                gScriptVar.pGameVarStruct->ControllerConfigP1Temp = gScriptVar.pGameVarStruct->ControllerConfigP1;
                SoundFeckSound(3);
                break;
            case 1:
                gScriptVar.pGameVarStruct->ControllerConfigP2Temp = gScriptVar.pGameVarStruct->ControllerConfigP2;
                SoundFeckSound(3);
                break;
            }
            FeckLibSwitchMenuTag(26);
            InputPadClearHitsAllPads();
        }

        switch (currentPad) {
        case 0:
            if (gFeckLibVar.optionFrac > 1.0f) {
                MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions,
                        gScriptVar.pGameVarStruct->ControllerConfigP1Temp, false);
            }
            break;
        case 1:
            if (gFeckLibVar.optionFrac > 1.0f) {
                MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions,
                        gScriptVar.pGameVarStruct->ControllerConfigP2Temp, false);
            }
            break;
        }
    }

    // this menu passes its choices in the variables of the tyre pressure: 1.0 in the one is on, and the other is the pad
    if (strncmp(pLayerName, "Vibration", 9) == 0) {
        if (gScriptVar.pGameVarStruct->TyrePressureTemp == 1.0f) {
            InputPadPlayEffect((int) gScriptVar.pGameVarStruct->TyrePressure, PAD_EFFECT_COLLISION, 255, 0);
            if (gScriptVar.pGameVarStruct->TyrePressure == 0.0f) {
                gScriptVar.pGameVarStruct->Vibration1Temp = 1;
                gScriptVar.pGameVarStruct->Vibration1 = 1;
            }
            if (gScriptVar.pGameVarStruct->TyrePressure == 1.0f) {
                gScriptVar.pGameVarStruct->Vibration2Temp = 1;
                gScriptVar.pGameVarStruct->Vibration2 = 1;
            }
        } else {
            if (gScriptVar.pGameVarStruct->TyrePressure == 0.0f) {
                gScriptVar.pGameVarStruct->Vibration1Temp = 0;
                gScriptVar.pGameVarStruct->Vibration1 = 0;
            }
            if (gScriptVar.pGameVarStruct->TyrePressure == 1.0f) {
                gScriptVar.pGameVarStruct->Vibration2Temp = 0;
                gScriptVar.pGameVarStruct->Vibration2 = 0;
            }
        }
    }

    if (strncmp(pLayerName1, "invitation class_Canopy", 23) == 0) {
        MyFeckLibSetOptionStates(&pCurrentLayer1->layerOptions, gScriptVar.pGameVarStruct->PlayerTeam, false);
    }

    // gFEGraphicsOptionsState is 0 while the player goes through the options, else the number of the open option plus 1
    if (strncmp(pLayerName1, "GraphicsOptions", 15) == 0) {
        int currentPad = gScriptVar.pGameVarStruct->CurrentPad;

        if (gFEGraphicsOptionsState == 0) {
            if (InputPadIsButtonHit(currentPad, PAD_CROSS)) {
                if (pCurrentLayer1->layerOptions.currentOption == 2) {
                    SoundFeckSound(2);
                    FeckLibSwitchMenuTag(22);
                }
                gFEGraphicsOptionsState = pCurrentLayer1->layerOptions.currentOption + 1;
                gLastHudCompass = gScriptVar.pGameVarStruct->HudCompass;
            }
        } else {
            switch (pCurrentLayer1->layerOptions.currentOption) {
            case 0:
                if (InputPadIsButtonHeld(currentPad, PAD_DPAD_LEFT) || InputPadIsButtonHeld(currentPad, PAD_STICK1_LEFT)) {
                    if (gScriptVar.pGameVarStruct->ScreenOffsetXTemp > -10) {
                        gScriptVar.pGameVarStruct->ScreenOffsetXTemp--;
                    }
                    XVideoAdjust(gScriptVar.pGameVarStruct->ScreenOffsetXTemp,
                            gScriptVar.pGameVarStruct->ScreenOffsetYTemp);
                }
                if (InputPadIsButtonHeld(currentPad, PAD_DPAD_RIGHT) || InputPadIsButtonHeld(currentPad, PAD_STICK1_RIGHT)) {
                    if (gScriptVar.pGameVarStruct->ScreenOffsetXTemp < 50) {
                        gScriptVar.pGameVarStruct->ScreenOffsetXTemp++;
                    }
                    XVideoAdjust(gScriptVar.pGameVarStruct->ScreenOffsetXTemp,
                            gScriptVar.pGameVarStruct->ScreenOffsetYTemp);
                }
                if (InputPadIsButtonHeld(currentPad, PAD_DPAD_UP) || InputPadIsButtonHeld(currentPad, PAD_STICK1_UP)) {
                    if (gScriptVar.pGameVarStruct->ScreenOffsetYTemp > -10) {
                        gScriptVar.pGameVarStruct->ScreenOffsetYTemp--;
                    }
                    XVideoAdjust(gScriptVar.pGameVarStruct->ScreenOffsetXTemp,
                            gScriptVar.pGameVarStruct->ScreenOffsetYTemp);
                }
                if (InputPadIsButtonHeld(currentPad, PAD_DPAD_DOWN) || InputPadIsButtonHeld(currentPad, PAD_STICK1_DOWN)) {
                    if (gScriptVar.pGameVarStruct->ScreenOffsetYTemp < 50) {
                        gScriptVar.pGameVarStruct->ScreenOffsetYTemp++;
                    }
                    XVideoAdjust(gScriptVar.pGameVarStruct->ScreenOffsetXTemp,
                            gScriptVar.pGameVarStruct->ScreenOffsetYTemp);
                }
                if (InputPadIsButtonHit(currentPad, PAD_CROSS)) {
                    gScriptVar.pGameVarStruct->ScreenOffsetX = gScriptVar.pGameVarStruct->ScreenOffsetXTemp;
                    gScriptVar.pGameVarStruct->ScreenOffsetY = gScriptVar.pGameVarStruct->ScreenOffsetYTemp;
                    XVideoAdjust(gScriptVar.pGameVarStruct->ScreenOffsetXTemp,
                            gScriptVar.pGameVarStruct->ScreenOffsetYTemp);
                    gFEGraphicsOptionsState = 0;
                }
                if (InputPadIsButtonHit(currentPad, PAD_TRIANGLE)) {
                    gScriptVar.pGameVarStruct->ScreenOffsetXTemp = gScriptVar.pGameVarStruct->ScreenOffsetX;
                    gScriptVar.pGameVarStruct->ScreenOffsetYTemp = gScriptVar.pGameVarStruct->ScreenOffsetY;
                    XVideoAdjust(gScriptVar.pGameVarStruct->ScreenOffsetXTemp,
                            gScriptVar.pGameVarStruct->ScreenOffsetYTemp);
                    gFEGraphicsOptionsState = 0;
                }
                InputPadClearHitsAllPads();
                break;

            case 1:
                if (InputPadIsButtonHit(currentPad, PAD_DPAD_LEFT) || InputPadIsButtonHit(currentPad, PAD_STICK1_LEFT)) {
                    gScriptVar.pGameVarStruct->HudCompass = 1 - gScriptVar.pGameVarStruct->HudCompass;
                }
                if (InputPadIsButtonHit(currentPad, PAD_DPAD_RIGHT) || InputPadIsButtonHit(currentPad, PAD_STICK1_RIGHT)) {
                    gScriptVar.pGameVarStruct->HudCompass = 1 - gScriptVar.pGameVarStruct->HudCompass;
                }
                if (InputPadIsButtonHit(currentPad, PAD_CROSS)) {
                    gFEGraphicsOptionsState = 0;
                }
                if (InputPadIsButtonHit(currentPad, PAD_TRIANGLE)) {
                    gScriptVar.pGameVarStruct->HudCompass = gLastHudCompass;
                    gFEGraphicsOptionsState = 0;
                }
                InputPadClearHitsAllPads();
                break;

            case 2:
                if (InputPadIsButtonHit(currentPad, PAD_CROSS)) {
                    gFEGraphicsOptionsState = 0;
                }
                break;
            }
        }
    }
}

/*
================
RestoreGameParams

Takes the options of an arcade race back to what was kept
================
*/
void RestoreGameParams(void)
{
    gScriptVar.pGameVarStruct->ArcadeRaceType = gDefaultArcadeRaceType;
    gScriptVar.pGameVarStruct->ArcadeTier = gDefaultArcadeTier;
    gArcadeAIBikes = gDefaultArcadeAIBikes;
    gArcadeDayNight = gDefaultArcadeDayNight;
}

/*
================
SetDefaultGameParams

Keeps the options of an arcade race
================
*/
void SetDefaultGameParams(void)
{
    gDefaultArcadeRaceType = gScriptVar.pGameVarStruct->ArcadeRaceType;
    gDefaultArcadeTier = gScriptVar.pGameVarStruct->ArcadeTier;
    gDefaultArcadeAIBikes = gArcadeAIBikes;
    gDefaultArcadeDayNight = gArcadeDayNight;
}

/*
================
feSelectP1SubSonicBike

Handles the layer on which player 1 chooses a bike of the sub sonic class
================
*/
void feSelectP1SubSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "1_sub sonic", 11) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 0, pCurrentLayer1);
    }
}

/*
================
feSelectP2SubSonicBike

The same for player 2
================
*/
void feSelectP2SubSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "2_sub sonic", 11) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 1, pCurrentLayer1);
    }
}

/*
================
feSelectP3SubSonicBike

The same for player 3
================
*/
void feSelectP3SubSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "3_sub sonic", 11) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 2, pCurrentLayer1);
    }
}

/*
================
feSelectP4SubSonicBike

The same for player 4
================
*/
void feSelectP4SubSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "4_sub sonic", 11) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 3, pCurrentLayer1);
    }
}

/*
================
feSelectP1SonicBike

Handles the layer on which player 1 chooses a bike of the sonic class
================
*/
void feSelectP1SonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "1_sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 0, pCurrentLayer1);
    }
}

/*
================
feSelectP2SonicBike

The same for player 2
================
*/
void feSelectP2SonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "2_sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 1, pCurrentLayer1);
    }
}

/*
================
feSelectP3SonicBike

The same for player 3
================
*/
void feSelectP3SonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "3_sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 2, pCurrentLayer1);
    }
}

/*
================
feSelectP4SonicBike

The same for player 4
================
*/
void feSelectP4SonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "4_sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 3, pCurrentLayer1);
    }
}

/*
================
feSelectP1SuperSonicBike

Handles the layer on which player 1 chooses a bike of the super sonic class
================
*/
void feSelectP1SuperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "1_super sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 0, pCurrentLayer1);
    }
}

/*
================
feSelectP2SuperSonicBike

The same for player 2
================
*/
void feSelectP2SuperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "2_super sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 1, pCurrentLayer1);
    }
}

/*
================
feSelectP3SuperSonicBike

The same for player 3
================
*/
void feSelectP3SuperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "3_super sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 2, pCurrentLayer1);
    }
}

/*
================
feSelectP4SuperSonicBike

The same for player 4
================
*/
void feSelectP4SuperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "4_super sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 3, pCurrentLayer1);
    }
}

/*
================
feSelectP1HyperSonicBike

Handles the layer on which player 1 chooses a bike of the ultra sonic class
================
*/
void feSelectP1HyperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "1_ultra sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 0, pCurrentLayer1);
    }
}

/*
================
feSelectP2HyperSonicBike

The same for player 2
================
*/
void feSelectP2HyperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "2_ultra sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 1, pCurrentLayer1);
    }
}

/*
================
feSelectP3HyperSonicBike

The same for player 3
================
*/
void feSelectP3HyperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "3_ultra sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 2, pCurrentLayer1);
    }
}

/*
================
feSelectP4HyperSonicBike

The same for player 4
================
*/
void feSelectP4HyperSonicBike(sFeckObjectLayer *pCurrentLayer1, char *pLayerName1)
{
    if (strncmp(pLayerName1, "4_ultra sonic", 7) == 0) {
        GeneralBikeSelect(gScriptVar.pGameVarStruct->ArcadeTier, 3, pCurrentLayer1);
    }
}

/*
================
GeneralBikeSelect

Lets a player choose a bike. The race starts when all four have one
================
*/
void GeneralBikeSelect(int Tier, int Player, sFeckObjectLayer *pCurrentLayer1)
{
    int ThisPadUp;
    int ThisPadDown;
    int ThisPadFire;
    int ThisPadBack;
    int BikeSelected;
    int MaxBikes;

    switch (Tier) {
    case 1:
        MaxBikes = 5;
        break;
    case 2:
        MaxBikes = 5;
        break;
    case 3:
        MaxBikes = 5;
        break;
    case 4:
        MaxBikes = 5;
        break;
    }

    ThisPadUp = InputPadIsButtonHit(Player, PAD_DPAD_RIGHT);
    ThisPadDown = InputPadIsButtonHit(Player, PAD_DPAD_LEFT);
    ThisPadFire = InputPadIsButtonHit(Player, PAD_CROSS);
    ThisPadBack = InputPadIsButtonHit(Player, PAD_TRIANGLE);

    // a player who doesn't take part counts as one who has chosen
    if (Player + 1 > gScriptVar.pGameVarStruct->NumPlayers) {
        switch (Player) {
        case 0:
            gP1BikeSelected = 1;
            gNumBikesSelected++;
            break;
        case 1:
            gP2BikeSelected = 1;
            gNumBikesSelected++;
            break;
        case 2:
            gP3BikeSelected = 1;
            gNumBikesSelected++;
            break;
        case 3:
            gP4BikeSelected = 1;
            gNumBikesSelected++;
            break;
        }
    }

    switch (Player) {
    case 0:
        BikeSelected = gP1BikeSelected;
        break;
    case 1:
        BikeSelected = gP2BikeSelected;
        break;
    case 2:
        BikeSelected = gP3BikeSelected;
        break;
    case 3:
        BikeSelected = gP4BikeSelected;
        break;
    }

    if (BikeSelected == 0) {
        if (ThisPadUp) {
            if (pCurrentLayer1->layerOptions.currentOption < MaxBikes) {
                pCurrentLayer1->layerOptions.currentOption++;
            }
            FeckLibSetSubOptionStates(pCurrentLayer1, pCurrentLayer1->layerOptions.currentOption, true);
            InputPadClearHitsAllPads();
        }

        if (ThisPadDown) {
            if (pCurrentLayer1->layerOptions.currentOption > 0) {
                pCurrentLayer1->layerOptions.currentOption--;
            }
            FeckLibSetSubOptionStates(pCurrentLayer1, pCurrentLayer1->layerOptions.currentOption, true);
            InputPadClearHitsAllPads();
        }

        if (ThisPadFire) {
            switch (Player) {
            case 0:
                gP1BikeSelected = 1;
                break;
            case 1:
                gP2BikeSelected = 1;
                break;
            case 2:
                gP3BikeSelected = 1;
                break;
            case 3:
                gP4BikeSelected = 1;
                break;
            }
            InputPadClearHitsAllPads();
        }
    }

    if (ThisPadBack) {
        switch (Player) {
        case 0:
            if (gP1BikeSelected == 0) {
                FeckLibSwitchMenuTag(144);
            } else {
                gP1BikeSelected = 0;
                DeleteBikeSelectOrder(0);
            }
            break;
        case 1:
            gP2BikeSelected = 0;
            DeleteBikeSelectOrder(1);
            break;
        case 2:
            gP3BikeSelected = 0;
            DeleteBikeSelectOrder(2);
            break;
        case 3:
            gP4BikeSelected = 0;
            DeleteBikeSelectOrder(3);
            break;
        }
        InputPadClearHitsAllPads();
    }

    gMultiPlayerBikes[Player] = pCurrentLayer1->layerOptions.currentOption + 1;

    if (gP1BikeSelected == 1 && gP2BikeSelected == 1 && gP3BikeSelected == 1 && gP4BikeSelected == 1) {
        gFrontEndVar.bExit = true;
    }
}

/*
================
DeleteBikeSelectOrder

Does nothing
================
*/
void DeleteBikeSelectOrder(int selection)
{
}

/*
================
ResetCareer

Starts the career from the beginning
================
*/
void ResetCareer(void)
{
    gScriptVar.pGameVarStruct->CurrentClass = 0;
    gScriptVar.pGameVarStruct->CurrentEvent = 0;
    gScriptVar.pGameVarStruct->CurrentRace = 0;
    gScriptVar.pGameVarStruct->UnlockedClass = 0;
    gScriptVar.pGameVarStruct->UnlockedEvent = 0;
    gScriptVar.pGameVarStruct->UnlockedRace = 0;
    gScriptVar.pGameVarStruct->PlayerCredits = 0;
    gScriptVar.pGameVarStruct->PlayerTeam = 0;
    gScriptVar.pGameVarStruct->PlayerPoints = 0;
    gScriptVar.pGameVarStruct->Contract1Status = 0;
    gScriptVar.pGameVarStruct->Contract2Status = 0;
    gScriptVar.pGameVarStruct->Contract3Status = 0;
    gScriptVar.pGameVarStruct->Contract4Status = 0;
    gScriptVar.pGameVarStruct->Contract5Status = 0;
    gScriptVar.pGameVarStruct->Contract6Status = 0;
    gScriptVar.pGameVarStruct->Contract7Status = 0;
    gScriptVar.pGameVarStruct->Contract8Status = 0;
    gScriptVar.pGameVarStruct->EventPoints = 0;
    gScriptVar.pGameVarStruct->UnlockComplete = 0;
    gScriptVar.pGameVarStruct->UnlockTerranova = 0;
    gScriptVar.pGameVarStruct->UnlockVixen = 0;
    gScriptVar.pGameVarStruct->UnlockPalus = 0;
    gScriptVar.pGameVarStruct->UnlockStarcom = 0;
    gScriptVar.pGameVarStruct->UnlockTalon = 0;
    gScriptVar.pGameVarStruct->UnlockManta = 0;
    gScriptVar.pGameVarStruct->UnlockScarecrow = 0;
    gScriptVar.pGameVarStruct->UnlockTemplar = 0;

    gFrontEndVar.gameData.Class1EventsLock[0] = 0;
    gFrontEndVar.gameData.Class1EventsLock[1] = 0;
    gFrontEndVar.gameData.Class1EventsLock[2] = 0;
    gFrontEndVar.gameData.Class1EventsLock[3] = 0;
    gFrontEndVar.gameData.Class1EventsLock[4] = 0;
    gFrontEndVar.gameData.Class1EventsLock[5] = 0;

    gFrontEndVar.gameData.Class2EventsLock[0] = 0;
    gFrontEndVar.gameData.Class2EventsLock[1] = 0;
    gFrontEndVar.gameData.Class2EventsLock[2] = 0;
    gFrontEndVar.gameData.Class2EventsLock[3] = 0;

    gFrontEndVar.gameData.Class3EventsLock[0] = 0;
    gFrontEndVar.gameData.Class3EventsLock[1] = 0;
    gFrontEndVar.gameData.Class3EventsLock[2] = 0;
    gFrontEndVar.gameData.Class3EventsLock[3] = 0;

    gFrontEndVar.gameData.Class4EventsLock[0] = 0;
    gFrontEndVar.gameData.Class4EventsLock[1] = 0;

    {
        int Class;
        int Event;
        int Race;
        int Team;

        for (Class = 0; Class < 5; Class++) {
            for (Event = 0; Event < 30; Event++) {
                gFrontEndVar.gameData.HighestEventScores[Class][Event] = 0;
                gFrontEndVar.gameData.HighestEventCredits[Class][Event] = 0;
                for (Race = 0; Race < 8; Race++) {
                    for (Team = 0; Team < 9; Team++) {
                        gFrontEndVar.gameData.ContractsCompleted[Class][Event][Race][Team] = 0;
                    }
                }
            }
        }
    }
}

/*
================
MyRenderText

FeckLibRenderText with a text of the caller's
================
*/
void MyRenderText(sFeckObjectText *pText, char *Text)
{
    sFeckLibRenderClass *pG = &gFeckLibRenderVar;
    f32 smoothRenderFrac;
    sFeckObjectTextState textState;

    smoothRenderFrac = (sinf((pText->objHead.renderFrac * 180.0f - 90.0f) * ONE_DEGREE) + 1.0f) / 2.0f;

    memcpy(&textState, &pText->state[(int) pText->objHead.state], sizeof(textState));

    FeckLibRenderLERPTextState(&textState, pText, smoothRenderFrac);

    MODULATE_COLOUR(textState.colour, pG->objectColour);

    if (pG->bFlashCurrentOption) {
        textState.colour = FeckLibRenderOptionColour(&pText->objHead, textState.colour, pG->flashOptionColour);
    }

    FontSetColour(textState.colour);

    if (COLOUR_A(textState.colour) == 0) {
        return;
    }

    FeckLibRenderMoveVerts(textState.vert, pG->layerX, pG->layerY);

    FontSetResidentFont(pText->fontNum);
    FontSetZoom(textState.zoom / 100.0f);
    FontSetWidthScale(pText->widthScale / 100.0f);
    FontSetNonProportional(pText->bNonProportional > 0);
    FontSetHorizSpacing(pText->horizSpacing);
    FontSetVertSpacing(pText->vertSpacing);
    FontSetJustify(pText->horizJustify, pText->vertJustify);
    FontSetBox((int) textState.vert[0].x, (int) textState.vert[0].y, (int) textState.vert[3].x,
            (int) textState.vert[3].y);
    FontSetScissor(false);

    if (pText->bScissor) {
        // to the screen's coordinates
        textState.vert[0].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[3].x += XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[0].x *= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[3].x *= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[0].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
        textState.vert[3].y += XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
        textState.vert[0].y *= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
        textState.vert[3].y *= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);

        FeckLibRenderSubScissor((int) textState.vert[0].x, (int) textState.vert[0].y, (int) textState.vert[3].x,
                (int) textState.vert[3].y);

        // and back
        textState.vert[0].x /= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[3].x /= XGetFloat(X_FLOAT_SPRITE_SCALE_X);
        textState.vert[0].x -= XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[3].x -= XGetFloat(X_FLOAT_SPRITE_OFFSET_X);
        textState.vert[0].y /= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
        textState.vert[3].y /= XGetFloat(X_FLOAT_SPRITE_SCALE_Y);
        textState.vert[0].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
        textState.vert[3].y -= XGetFloat(X_FLOAT_SPRITE_OFFSET_Y);
    }

    if (textState.zoom == 1.0f) {
        XTexFilter(X_FILTER_NEAREST, X_FILTER_NEAREST);
    }

    FontUpdateScrollAsc(textState.scrollRate.x, textState.scrollRate.y, &pText->scrollOffset.x,
            &pText->scrollOffset.y, Text);
    FontSetOffset(pText->scrollOffset.x, pText->scrollOffset.y);
    FontPrintAsc(textState.vert[0].x, textState.vert[0].y, true, Text);

    if (pText->bScissor) {
        XScissor(pG->left, pG->top, pG->right - pG->left, pG->bottom - pG->top);
    }

    if (textState.zoom == 1.0f) {
        XTexFilter(X_FILTER_BILINEAR, X_FILTER_BILINEAR);
    }
}

int gAveragePosition = 1;
char GPlayerCredits[12] = "0";
char *GPointsRequired[6] = { "12", "192", "408", "792", "1142" };

/*
================
ScriptFnObjectCallback

Script function of the menus' objects: the name of the current object says what it shows
================
*/
void ScriptFnObjectCallback(void)
{
    sFeckObject *pObject;
    sFeckObject *pLayer;

    pLayer = gFeckLibVar.pCurrentMenu->pLayerLst;
    FeckLibGetObjectTag(pLayer, pLayer->tag);
    pObject = gFeckLibVar.pCurrentObj;

    if (pObject == NULL) {
        if (gScriptVar.pGameVarStruct->CurrentPad == 0) {
            InputPadEffectSettings(0, gScriptVar.pGameVarStruct->Vibration1 ? 255 : 0, 0);
            if (gScriptVar.pGameVarStruct->Vibration1Temp == 1) {
                InputPadPlayEffect(0, PAD_EFFECT_COLLISION, 255, 0);
            }
        } else if (gScriptVar.pGameVarStruct->CurrentPad == 1) {
            InputPadEffectSettings(1, gScriptVar.pGameVarStruct->Vibration2 ? 255 : 0, 0);
            if (gScriptVar.pGameVarStruct->Vibration2Temp == 1) {
                InputPadPlayEffect(1, PAD_EFFECT_COLLISION, 255, 0);
            }
        }
        return;
    }

    if (strncmp(pObject->name, "AvgPositionText", 15) == 0) {
        int i;
        int Pos = 0;
        int Done = 0;
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        if (gScriptVar.pGameVarStruct->CurrentClass == 1) {
            for (i = 0; i < 6; i++) {
                if (gFrontEndVar.gameData.Class1EventsPos[i]) {
                    Pos += gFrontEndVar.gameData.Class1EventsPos[i] - 1;
                    Done++;
                }
            }
            if (Done > 0) {
                gAveragePosition = (Pos * 2 / Done + 1) / 2;
            } else {
                gAveragePosition = 12;
            }
        }

        // the text is the points that the class asks for; the average position isn't shown
        MyRenderText(pText, GPointsRequired[gScriptVar.pGameVarStruct->CurrentClass]);
    }

    if (strncmp(pObject->name, "CareerEarningsValue", 18) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        int Units;
        int Thousands;
        int Millions;

        gScriptVar.pGameVarStruct->TyreCompound = 1.0f;
        RaceLogic_CalculateCurrentPoints();

        Units = gScriptVar.pGameVarStruct->PlayerPoints % 1000;
        Thousands = gScriptVar.pGameVarStruct->PlayerPoints / 1000 % 1000;
        Millions = gScriptVar.pGameVarStruct->PlayerPoints / 1000000 % 1000;

        if (Millions > 0) {
            sprintf(GPlayerCredits, "%3d,%03d,%03d", Millions, Thousands, Units);
        } else if (Thousands > 0) {
            sprintf(GPlayerCredits, "%3d,%03d", Thousands, Units);
        } else {
            sprintf(GPlayerCredits, "%d", Units);
        }

        MyRenderText(pText, GPlayerCredits);
    }

    if (strncmp(pObject->name, "SegmentEnd", 10) == 0) {
        gAbandonDemo = 1;
    }

    if (strncmp(pObject->name, "EventReward", 11) == 0) {
        // the kind of race that was won can be chosen in an arcade race now
        if (gFrontEndVar.gameData.OpenedGameModes[gGameVar.raceInfo.raceSubType] != 1) {
            gFrontEndVar.gameData.OpenedGameModes[gGameVar.raceInfo.raceSubType] = 1;
        }

        if (gScriptVar.pGameVarStruct->TrackTypeAwarded) {
            gFrontEndVar.gameData.OpenedSecondryWeapon[0]++;
            gScriptVar.pGameVarStruct->TrackTypeAwarded = 0;
        }
    }

    if (strncmp(pObject->name, "1BikeSelected", 13) == 0) {
        pObject->state = gP1BikeSelected;
    }

    if (strncmp(pObject->name, "2BikeSelected", 13) == 0) {
        pObject->state = gP2BikeSelected;
    }

    if (strncmp(pObject->name, "3BikeSelected", 13) == 0) {
        pObject->state = gP3BikeSelected;
    }

    if (strncmp(pObject->name, "4BikeSelected", 13) == 0) {
        pObject->state = gP4BikeSelected;
    }

    if (strncmp(pObject->name, "1BikeText", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        pText->translationNumber = gMultiPlayerBikes[0] + 2066;
    }

    if (strncmp(pObject->name, "2BikeText", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        pText->translationNumber = gMultiPlayerBikes[1] + 2066;
    }

    if (strncmp(pObject->name, "3BikeText", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        pText->translationNumber = gMultiPlayerBikes[2] + 2066;
    }

    if (strncmp(pObject->name, "4BikeText", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        pText->translationNumber = gMultiPlayerBikes[3] + 2066;
    }

    if (strncmp(pObject->name, "Class4Opened", 12) == 0) {
        int Tracks[19] = { 8, 16, 20, 0, 12, 5, 24, 9, 22, 18, 6, 16, 26, 14, 10, 1, 14, 7, -1 };
        int i = 0;

        do {
            gFrontEndVar.gameData.OpenedArcadeTracks[Tracks[i]] = 1;
            i++;
        } while (Tracks[i] != -1);
    }

    if (strncmp(pObject->name, "Class3Opened", 12) == 0) {
        int Tracks[13] = { 23, 18, 12, 11, 20, 27, 3, 16, 25, 26, 7, 22, -1 };
        int i = 0;

        do {
            gFrontEndVar.gameData.OpenedArcadeTracks[Tracks[i]] = 1;
            i++;
        } while (Tracks[i] != -1);
    }

    if (strncmp(pObject->name, "Class2Opened", 12) == 0) {
        int Tracks[13] = { 14, 0, 8, 18, 4, 11, 12, 24, 2, 7, 21, 26, -1 };
        int i = 0;

        do {
            gFrontEndVar.gameData.OpenedArcadeTracks[Tracks[i]] = 1;
            i++;
        } while (Tracks[i] != -1);
    }

    if (strncmp(pObject->name, "Class1Opened", 12) == 0) {
        int Tracks[8] = { 5, 12, 2, 10, 23, 18, 26, -1 };
        int i = 0;

        do {
            gFrontEndVar.gameData.OpenedArcadeTracks[Tracks[i]] = 1;
            i++;
        } while (Tracks[i] != -1);
    }

    if (strncmp(pObject->name, "namecode1", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[0]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "namecode2", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[1]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "namecode3", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[2]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "namecode4", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[3]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "namecode5", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[4]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "namecode6", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[5]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "namecode7", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[6]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "namecode8", 9) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.nameEntryText[7]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode1", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[0]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode2", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[1]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode3", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[2]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode4", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[3]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode5", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[4]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode6", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[5]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode7", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[6]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "CheatCode8", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;
        char txt[2];

        sprintf(txt, "%c", gFrontEndVar.cheatCodeText[7]);
        MyRenderText(pText, txt);
    }

    if (strncmp(pObject->name, "EnterCodeTitle", 14) == 0) {
        sprintf(gFrontEndVar.cheatCodeText, "        ");
    }

    // the letter that the box stands on: up and down change it
    if (strncmp(pObject->name, "codebox_tr", 10) == 0) {
        static s32 upTime = 0;
        static u32 downTime = 0;    // unused in the original as well
        static u32 debounce = 700;
        int state;

        state = (int) pObject->state;

        // a new press counts at once
        if (MyInputPadIsButtonHit(PAD_DPAD_UP) || MyInputPadIsButtonHit(PAD_STICK1_UP) || MyInputPadIsButtonHit(PAD_DPAD_DOWN)
                || MyInputPadIsButtonHit(PAD_STICK1_DOWN)) {
            debounce = 0;
        }

        if (MyInputPadIsButtonHeld(PAD_DPAD_UP) || MyInputPadIsButtonHeld(PAD_STICK1_UP)) {
            if (upTime + debounce < GetTimeMS()) {
                debounce = 150;
                upTime = GetTimeMS();
                if (gFrontEndVar.cheatCodeText[state] == 'Z') {
                    gFrontEndVar.cheatCodeText[state] = ' ';
                } else if (gFrontEndVar.cheatCodeText[state] == ' ') {
                    gFrontEndVar.cheatCodeText[state] = 'A';
                } else {
                    gFrontEndVar.cheatCodeText[state]++;
                    if (gFrontEndVar.cheatCodeText[state] > 'Z') {
                        gFrontEndVar.cheatCodeText[state] = ' ';
                    }
                }
                InputPadClearHitsAllPads();
            }
        } else if (MyInputPadIsButtonHeld(PAD_DPAD_DOWN) || MyInputPadIsButtonHeld(PAD_STICK1_DOWN)) {
            if (upTime + debounce < GetTimeMS()) {
                debounce = 150;
                upTime = GetTimeMS();
                if (gFrontEndVar.cheatCodeText[state] == 'A') {
                    gFrontEndVar.cheatCodeText[state] = ' ';
                } else if (gFrontEndVar.cheatCodeText[state] == ' ') {
                    gFrontEndVar.cheatCodeText[state] = 'Z';
                } else {
                    gFrontEndVar.cheatCodeText[state]--;
                    if (gFrontEndVar.cheatCodeText[state] < 'A') {
                        gFrontEndVar.cheatCodeText[state] = ' ';
                    }
                }
                InputPadClearHitsAllPads();
            }
        } else if (MyInputPadIsButtonHit(PAD_CROSS)) {
            FrontEndCheckCheatCode(gFrontEndVar.cheatCodeText);
        } else if (MyInputPadIsButtonHit(PAD_TRIANGLE)) {
            FeckLibSwitchMenuTag(22);
        } else {
            debounce = 700;
        }
    }

    if (strncmp(pObject->name, "namebox_tr", 10) == 0) {
        static s32 upTime = 0;
        static u32 downTime = 0;    // unused in the original as well
        static u32 debounce = 700;
        int state;

        state = (int) pObject->state;

        // a new press counts at once
        if (MyInputPadIsButtonHit(PAD_DPAD_UP) || MyInputPadIsButtonHit(PAD_STICK1_UP) || MyInputPadIsButtonHit(PAD_DPAD_DOWN)
                || MyInputPadIsButtonHit(PAD_STICK1_DOWN)) {
            debounce = 0;
        }

        if (MyInputPadIsButtonHeld(PAD_DPAD_UP) || MyInputPadIsButtonHeld(PAD_STICK1_UP)) {
            if (upTime + debounce < GetTimeMS()) {
                debounce = 150;
                upTime = GetTimeMS();
                if (gFrontEndVar.nameEntryText[state] == 'Z') {
                    gFrontEndVar.nameEntryText[state] = ' ';
                } else if (gFrontEndVar.nameEntryText[state] == ' ') {
                    gFrontEndVar.nameEntryText[state] = 'A';
                } else {
                    gFrontEndVar.nameEntryText[state]++;
                    if (gFrontEndVar.nameEntryText[state] > 'Z') {
                        gFrontEndVar.nameEntryText[state] = ' ';
                    }
                }
                InputPadClearHitsAllPads();
            }
        } else if (MyInputPadIsButtonHeld(PAD_DPAD_DOWN) || MyInputPadIsButtonHeld(PAD_STICK1_DOWN)) {
            if (upTime + debounce < GetTimeMS()) {
                debounce = 150;
                upTime = GetTimeMS();
                if (gFrontEndVar.nameEntryText[state] == 'A') {
                    gFrontEndVar.nameEntryText[state] = ' ';
                } else if (gFrontEndVar.nameEntryText[state] == ' ') {
                    gFrontEndVar.nameEntryText[state] = 'Z';
                } else {
                    gFrontEndVar.nameEntryText[state]--;
                    if (gFrontEndVar.nameEntryText[state] < 'A') {
                        gFrontEndVar.nameEntryText[state] = ' ';
                    }
                }
                InputPadClearHitsAllPads();
            }
        } else if (MyInputPadIsButtonHit(PAD_CROSS)) {
            FeckLibSwitchMenuTag(174);
        } else {
            debounce = 700;
        }
    }

    // the options of an arcade race
    if (strncmp(pObject->name, "RaceTypeOption", 14) == 0) {
        char *RaceTypeOptionText[7] = {
            "NORMAL",
            "BURN OFF",
            "ENDURANCE",
            "WARMONGER",
            "EXTREME WEATHER",
            "PEACEKEEPER",
            "SPEED LIMITED"
        };
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        MyRenderText(pText, RaceTypeOptionText[gScriptVar.pGameVarStruct->ArcadeRaceType]);
    }

    if (strncmp(pObject->name, "EnvironmentOption", 17) == 0) {
        char *EnvironmentOptionText[2] = { "DAY", "NIGHT" };
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        MyRenderText(pText, EnvironmentOptionText[gArcadeDayNight]);
    }

    if (strncmp(pObject->name, "NoOfAIOption", 12) == 0) {
        char NumAIText[4] = "4";
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        sprintf(NumAIText, "%3d", gArcadeAIBikes);
        MyRenderText(pText, NumAIText);
    }

    if (strncmp(pObject->name, "AISettingOption", 15) == 0) {
        char *EnvironmentOptionText[5] = {
            "INVITATION CLASS",
            "SUB SONIC CLASS",
            "SONIC CLASS",
            "SUPERSONIC CLASS",
            "ULTRA SONIC CLASS"
        };
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        MyRenderText(pText, EnvironmentOptionText[gScriptVar.pGameVarStruct->ArcadeTier]);
        gScriptVar.pGameVarStruct->CurrentClass = gScriptVar.pGameVarStruct->ArcadeTier;
    }

    // a pad that was pulled out is there again
    if (strncmp(pObject->name, "Pad1Removed", 11) == 0) {
        if (InputPadIsPresent(0)) {
            FeckLibSwitchMenuTag(3);
            gGamePausedBy = 0;
        }
    }

    if (strncmp(pObject->name, "Pad2Removed", 11) == 0) {
        if (InputPadIsPresent(1)) {
            FeckLibSwitchMenuTag(3);
            gGamePausedBy = 1;
        }
    }

    if (strncmp(pObject->name, "Pad3Removed", 11) == 0) {
        if (InputPadIsPresent(2)) {
            FeckLibSwitchMenuTag(3);
            gGamePausedBy = 2;
        }
    }

    if (strncmp(pObject->name, "Pad4Removed", 11) == 0) {
        if (InputPadIsPresent(3)) {
            FeckLibSwitchMenuTag(3);
            gGamePausedBy = 3;
        }
    }

    if (strncmp(pObject->name, "SoundSetup", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        pText->translationNumber = gScriptVar.pGameVarStruct->SpeakerTemp + 1444;
    }

    if (strncmp(pObject->name, "SFXVolumeBar", 12) == 0) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
        f32 size = gMainScaleX * 139.0f;
        f32 pos = pSprite->state[0].vert[0].x;

        pSprite->state[0].vert[1].x = pos + size * gScriptVar.pGameVarStruct->SfxVolTemp / 10.0f;
        pSprite->state[0].vert[3].x = pos + size * gScriptVar.pGameVarStruct->SfxVolTemp / 10.0f;
        pSprite->state[1].vert[1].x = pos + size * gScriptVar.pGameVarStruct->SfxVolTemp / 10.0f;
        pSprite->state[1].vert[3].x = pos + size * gScriptVar.pGameVarStruct->SfxVolTemp / 10.0f;
    }

    if (strncmp(pObject->name, "MusicVolumeBar", 14) == 0) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
        f32 size = gMainScaleX * 139.0f;
        f32 pos = pSprite->state[0].vert[0].x;

        pSprite->state[0].vert[1].x = pos + size * gScriptVar.pGameVarStruct->MusicVolTemp / 10.0f;
        pSprite->state[0].vert[3].x = pos + size * gScriptVar.pGameVarStruct->MusicVolTemp / 10.0f;
        pSprite->state[1].vert[1].x = pos + size * gScriptVar.pGameVarStruct->MusicVolTemp / 10.0f;
        pSprite->state[1].vert[3].x = pos + size * gScriptVar.pGameVarStruct->MusicVolTemp / 10.0f;
    }

    if (strncmp(pObject->name, "SpeechVolumeBar", 15) == 0) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
        f32 size = gMainScaleX * 139.0f;
        f32 pos = pSprite->state[0].vert[0].x;

        pSprite->state[0].vert[1].x = pos + size * gScriptVar.pGameVarStruct->CoPilotVolTemp / 10.0f;
        pSprite->state[0].vert[3].x = pos + size * gScriptVar.pGameVarStruct->CoPilotVolTemp / 10.0f;
        pSprite->state[1].vert[1].x = pos + size * gScriptVar.pGameVarStruct->CoPilotVolTemp / 10.0f;
        pSprite->state[1].vert[3].x = pos + size * gScriptVar.pGameVarStruct->CoPilotVolTemp / 10.0f;
    }

    if (strncmp(pObject->name, "SoundGenre", 10) == 0) {
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        pText->translationNumber = gScriptVar.pGameVarStruct->MusicGenreTemp + 1562;
    }

    if (strncmp(pObject->name, "DownForceBar", 12) == 0) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
        f32 size = gMainScaleX * 139.0f;
        f32 pos = pSprite->state[0].vert[0].x;

        pSprite->state[0].vert[1].x = pos + size * gScriptVar.pGameVarStruct->DownForceTemp / 8.0f;
        pSprite->state[0].vert[3].x = pos + size * gScriptVar.pGameVarStruct->DownForceTemp / 8.0f;
        pSprite->state[1].vert[1].x = pos + size * gScriptVar.pGameVarStruct->DownForceTemp / 8.0f;
        pSprite->state[1].vert[3].x = pos + size * gScriptVar.pGameVarStruct->DownForceTemp / 8.0f;
    }

    if (strncmp(pObject->name, "RideHeightBar", 13) == 0) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
        f32 size = gMainScaleX * 139.0f;
        f32 pos = pSprite->state[0].vert[0].x;

        pSprite->state[0].vert[1].x = pos + size * gScriptVar.pGameVarStruct->RideHeightTemp / 8.0f;
        pSprite->state[0].vert[3].x = pos + size * gScriptVar.pGameVarStruct->RideHeightTemp / 8.0f;
        pSprite->state[1].vert[1].x = pos + size * gScriptVar.pGameVarStruct->RideHeightTemp / 8.0f;
        pSprite->state[1].vert[3].x = pos + size * gScriptVar.pGameVarStruct->RideHeightTemp / 8.0f;
    }

    if (strncmp(pObject->name, "AirbrakeBar", 11) == 0) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;
        f32 size = gMainScaleX * 139.0f;
        f32 pos = pSprite->state[0].vert[0].x;

        pSprite->state[0].vert[1].x = pos + size * gScriptVar.pGameVarStruct->AirbrakePowerTemp / 8.0f;
        pSprite->state[0].vert[3].x = pos + size * gScriptVar.pGameVarStruct->AirbrakePowerTemp / 8.0f;
        pSprite->state[1].vert[1].x = pos + size * gScriptVar.pGameVarStruct->AirbrakePowerTemp / 8.0f;
        pSprite->state[1].vert[3].x = pos + size * gScriptVar.pGameVarStruct->AirbrakePowerTemp / 8.0f;
    }

    if (strncmp(pObject->name, "AVI_marker", 10) == 0) {
        sFeckObjectSprite *pSprite = (sFeckObjectSprite *) gFeckLibVar.pCurrentObj;

        feMovieRender(pSprite);
    }

    if (strncmp(pObject->name, "ResetCareer", 11) == 0) {
        int Player = gScriptVar.pGameVarStruct->CharacterSelected;
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        pText->translationNumber = Player + 1936;
        ResetCareer();
    }

    if (strncmp(pObject->name, "PreRaceCriteria", 11) == 0) {
        SetCriteriaText((sFeckObjectText *) gFeckLibVar.pCurrentObj);
    }

    // the picture of each team's bike is a frame of one animated texture
    if (strncmp(pObject->name, "Terranova_Bike", 14) == 0) {
        X_ATXSetToFrame(1, 1);
    }

    if (strncmp(pObject->name, "Vixen_Bike", 10) == 0) {
        X_ATXSetToFrame(1, 2);
    }

    if (strncmp(pObject->name, "Pallus_Bike", 10) == 0) {
        X_ATXSetToFrame(1, 3);
    }

    if (strncmp(pObject->name, "Starcom_Bike", 12) == 0) {
        X_ATXSetToFrame(1, 4);
    }

    if (strncmp(pObject->name, "Talon_Bike", 10) == 0) {
        X_ATXSetToFrame(1, 5);
    }

    if (strncmp(pObject->name, "Mantis_Bike", 12) == 0) {
        X_ATXSetToFrame(1, 6);
    }

    if (strncmp(pObject->name, "Scarecrow_Bike", 14) == 0) {
        X_ATXSetToFrame(1, 7);
    }

    if (strncmp(pObject->name, "Templar_Bike", 12) == 0) {
        X_ATXSetToFrame(1, 8);
    }

    // the graphics options: the arrows and the HUD option are in state 2 while their option is open
    if (strncmp(pObject->name, "GOArrowLeft", 11) == 0) {
        switch (gFEGraphicsOptionsState) {
        case 0:
            pObject->state = 0.0f;
            break;
        case 1:
        case 2:
            pObject->state = 2.0f;
            break;
        }
    }

    if (strncmp(pObject->name, "GOArrowRight", 11) == 0) {
        switch (gFEGraphicsOptionsState) {
        case 0:
            pObject->state = 0.0f;
            break;
        case 1:
        case 2:
            pObject->state = 2.0f;
            break;
        }
    }

    if (strncmp(pObject->name, "GOArrowUp", 11) == 0) {
        switch (gFEGraphicsOptionsState) {
        case 0:
            pObject->state = 0.0f;
            break;
        case 2:
            pObject->state = 0.0f;
            break;
        case 1:
            pObject->state = 2.0f;
            break;
        }
    }

    if (strncmp(pObject->name, "GOArrowDown", 11) == 0) {
        switch (gFEGraphicsOptionsState) {
        case 0:
            pObject->state = 0.0f;
            break;
        case 2:
            pObject->state = 0.0f;
            break;
        case 1:
            pObject->state = 2.0f;
            break;
        }
    }

    if (strncmp(pObject->name, "GOHUDOption", 11) == 0) {
        switch (gFEGraphicsOptionsState) {
        case 0:
        case 1:
            pObject->state = 0.0f;
            break;
        case 2:
            pObject->state = 2.0f;
            break;
        }

        if (gScriptVar.pGameVarStruct->HudCompass == 0) {
            sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

            pText->translationNumber = 1440;
        }
        if (gScriptVar.pGameVarStruct->HudCompass == 1) {
            sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

            pText->translationNumber = 1439;
        }
    }

    if (strncmp(pObject->name, "classmenuarrow", 14) == 0) {
        pObject->state = gScriptVar.pGameVarStruct->UnlockComplete;
    }

    // the options of a time trial
    if (strncmp(pObject->name, "TTEnvironmentOption", 19) == 0) {
        char *EnvironmentOptionText[2] = { "DAY", "NIGHT" };
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        MyRenderText(pText, EnvironmentOptionText[gArcadeDayNight]);
    }

    if (strncmp(pObject->name, "TTClassOption", 13) == 0) {
        char *EnvironmentOptionText[5] = {
            "INVITATION CLASS",
            "SUB SONIC CLASS",
            "SONIC CLASS",
            "SUPERSONIC CLASS",
            "ULTRA SONIC CLASS"
        };
        sFeckObjectText *pText = (sFeckObjectText *) gFeckLibVar.pCurrentObj;

        MyRenderText(pText, EnvironmentOptionText[gScriptVar.pGameVarStruct->ArcadeTier]);
        gScriptVar.pGameVarStruct->CurrentClass = gScriptVar.pGameVarStruct->ArcadeTier;
    }
}

/*
================
feMovieRender

Draws a frame of the film in a sprite
================
*/
void feMovieRender(void *pSprite)
{
    FeAnimRenderFrontEnd(pSprite);
}

/*
================
SetCriteriaText

Sets the text for the contract of the next race, or for one that is fulfilled already
================
*/
void SetCriteriaText(sFeckObjectText *pText)
{
    int ContractTextNum;
    int status;
    int CurrentClass = gScriptVar.pGameVarStruct->CurrentClass;
    int CurrentEvent = gScriptVar.pGameVarStruct->CurrentEvent;
    int CurrentRace = gScriptVar.pGameVarStruct->CurrentRace;
    int Team = gScriptVar.pGameVarStruct->PlayerTeam;

    status = gFrontEndVar.gameData.ContractsCompleted[CurrentClass][CurrentEvent][CurrentRace][Team];

    if (status == 0) {
        int Contract;
        int Target;

        GetContract(&ContractTextNum, (u32 *) &Contract, (u32 *) &Target);

        pText->translationNumber = ContractTextNum + 1805;
    } else if (status == 1) {
        pText->translationNumber = 1334;
    }
}

/*
================
SetupNewCareer

Takes back what the career has unlocked, unless a cheat has set it
================
*/
void SetupNewCareer(void)
{
    int Class;
    int Event;
    int i;

    if (!gCareerCheatOn) {
        for (Class = 0; Class < 5; Class++) {
            for (Event = 0; Event < 8; Event++) {
                gFrontEndVar.gameData.HighestEventScores[Class][Event] = 0;
                gFrontEndVar.gameData.HighestEventCredits[Class][Event] = 0;
            }
        }

        gScriptVar.pGameVarStruct->CurrentClass = 0;
        gFrontEndVar.gameData.UnlockTerranova = 0;
        gFrontEndVar.gameData.UnlockVixen = 0;
        gFrontEndVar.gameData.UnlockPalus = 0;
        gFrontEndVar.gameData.UnlockStarcom = 0;
        gFrontEndVar.gameData.UnlockTalon = 0;
        gFrontEndVar.gameData.UnlockManta = 0;
        gFrontEndVar.gameData.UnlockScarecrow = 0;
        gFrontEndVar.gameData.UnlockTemplar = 0;

        gFrontEndVar.gameData.UnlockComplete = 0;
        gScriptVar.pGameVarStruct->UnlockedClass = 0;
        gScriptVar.pGameVarStruct->UnlockedEvent = 0;
        gScriptVar.pGameVarStruct->UnlockedRace = 0;

        for (i = 0; i < 6; i++) {
            gFrontEndVar.gameData.Class1EventsLock[i] = 0;
            gFrontEndVar.gameData.Class1EventsPos[i] = 0;
        }

        for (i = 0; i < 4; i++) {
            gFrontEndVar.gameData.Class2EventsLock[i] = 0;
            gFrontEndVar.gameData.Class2EventsPos[i] = 0;
        }

        for (i = 0; i < 4; i++) {
            gFrontEndVar.gameData.Class3EventsLock[i] = 0;
            gFrontEndVar.gameData.Class3EventsPos[i] = 0;
        }

        for (i = 0; i < 2; i++) {
            gFrontEndVar.gameData.Class4EventsLock[i] = 0;
            gFrontEndVar.gameData.Class4EventsPos[i] = 0;
        }
    }
}

/*
================
ScriptFnCardSysStart

Script function: starts the memory card system in one of its modes
================
*/
void ScriptFnCardSysStart(sScriptParameters *pParams)
{
    s32 mode = pParams->uParameters.scInt[0];

    if (gCardSysVar.state == CARDSYS_STATE_IDLE) {
        if (mode == CARDSYS_MODE_SAVE) {
            FEPrepareSave(true);
        }

        gCardSysVar.bShowBootMsgs = true;

        CardSysStart(mode);
    }
}

/*
================
ScriptFnCardSysMachine

Script function: runs the memory card system for a frame, and opens the menu for the choice of a file when it asks for one
================
*/
s32 ScriptFnCardSysMachine(sScriptParameters *pParams)
{
    eCardSysResult result;

    FrontEndFiddleLowSpaceMsg();

    gScriptVar.pGameVarStruct->CardLoadResult = *(s32 *) gCardSlotVar.pSlotData;

    result = CardSysMachine();

    if (gCardSysVar.state == CARDSYS_STATE_CHOOSE_FILE) {
        if (gFeckLibVar.currentMenu != 175 && gFeckLibVar.nextMenu != 175) {
            FeckLibSwitchMenuTag(175);
        }

        gCardSysVar.slotNum = gScriptVar.pGameVarStruct->CardSelectedCard;
    }

    if (gFeckLibVar.currentMenu == 175) {
        if (gCardSysVar.state != CARDSYS_STATE_CHOOSE_FILE) {
            if (gCardSysVar.state == CARDSYS_STATE_IDLE) {
                if (gFeckLibVar.nextMenu != 176) {
                    if (gFeckLibVar.previousMenu == 174) {
                        FeckLibSwitchMenuTag(176);
                    } else if (gFeckLibVar.previousMenu == 177) {
                        FeckLibSwitchMenuTag(22);
                    } else if (gFeckLibVar.previousMenu == 178) {
                        FeckLibSwitchMenuTag(7);
                    } else {
                        FeckLibSwitchMenuTag(gFeckLibVar.previousMenu);
                    }
                }
            } else {
                if (gFeckLibVar.previousMenu != gFeckLibVar.currentMenu && gFeckLibVar.nextMenu != gFeckLibVar.previousMenu) {
                    FeckLibSwitchMenuTag(gFeckLibVar.previousMenu);
                }
            }
        }
    }

    return result;
}

/*
================
FrontEndFiddleLowSpaceMsg

Does nothing
================
*/
void FrontEndFiddleLowSpaceMsg(void)
{
}

/*
================
ScriptFnCardSysMainText

Script function: the message of the memory card system
================
*/
s32 ScriptFnCardSysMainText(sScriptParameters *pParams)
{
    return CardSysGetMessageNum();
}

/*
================
ScriptFnCardSysLeftText

Script function: the label of its back button
================
*/
s32 ScriptFnCardSysLeftText(sScriptParameters *pParams)
{
    return CardSysGetBackButtonLabel();
}

/*
================
ScriptFnCardSys3rdButtonText

Script function: the label of its extra button
================
*/
s32 ScriptFnCardSys3rdButtonText(sScriptParameters *pParams)
{
    return CardSysGetExtraButtonLabel();
}

/*
================
ScriptFnCardSysRightText

Script function: the label of its select button
================
*/
s32 ScriptFnCardSysRightText(sScriptParameters *pParams)
{
    return CardSysGetSelectButtonLabel();
}

/*
================
ScriptFnCardSysDoesFileExist

Script function: whether there is a saved game
================
*/
s32 ScriptFnCardSysDoesFileExist(sScriptParameters *pParams)
{
    return CardSysDoesFileExist();
}

/*
================
ScriptFnCardSysDelete

Script function that does nothing
================
*/
s32 ScriptFnCardSysDelete(sScriptParameters *pParams)
{
    return 0;
}
