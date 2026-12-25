// game.c -- the game's states, defaults, clock and pause

#include "common.h"
#include "utility/inc/utility.h"
#include "cycle.h"
#include "input/inc/input.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/plane.h"
#include "xg4camera.h"
#include "xai.h"

u32 peakMemUsage = 0;
u32 gUpdateAlt = 0;
s16 gGamePausedBy = -1;
int cycleHistory;
sGameClass gGameVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
GameUpdateState

Goes over to the state that GameChangeState has asked for
================
*/
static void GameUpdateState(sGameClass *pGameVar)
{
    if (pGameVar->newgameState) {
        if (pGameVar->newgameState == GAME_STATE_RACEFLYBY || pGameVar->newgameState == GAME_STATE_COUNTDOWN
                || pGameVar->newgameState == GAME_STATE_ATTRACTMODE) {
            gGameVar.gameTimeUS = 0;
            gGameVar.gameTimeMS = 0;
            gGameVar.gameTick = 0;
        }

        if (pGameVar->newgameState == GAME_STATE_COUNTDOWN) {
            gGameVar.b1TickPerFrame = false;

            VControlResetTimes(gLevelVar.pLevelRes->pVControlInstances, gVControlVar.pVControlListStart,
                    gGameVar.gameTimeMS);
            WeatherTypeStartGrid(gGameVar.raceInfo.levelNo);
            gGameVar.endCountDown = gGameVar.gameTimeMS + 6000;
        }

        if (pGameVar->newgameState == GAME_STATE_RACE) {
            ReplaySeedHandle(1);

            if (gGameVar.bIsReplay) {
                s16 grudgeList[4][12];

                // a replay runs with the grudges its race began with: the two lists change places
                memcpy(grudgeList, gFrontEndVar.saveInfoData.grudgeList, sizeof(grudgeList));
                memcpy(gFrontEndVar.saveInfoData.grudgeList, gFrontEndVar.saveInfoData.grudgeListSave, sizeof(grudgeList));
                memcpy(gFrontEndVar.saveInfoData.grudgeListSave, grudgeList, sizeof(grudgeList));

                gGameVar.grudgeListSaved = true;
            } else {
                memcpy(gFrontEndVar.saveInfoData.grudgeListSave, gFrontEndVar.saveInfoData.grudgeList,
                        sizeof(gFrontEndVar.saveInfoData.grudgeListSave));
            }
        }

        if (pGameVar->newgameState == GAME_STATE_FRONTEND) {
            if (gGameVar.grudgeListSaved == true) {
                memcpy(gFrontEndVar.saveInfoData.grudgeList, gFrontEndVar.saveInfoData.grudgeListSave,
                        sizeof(gFrontEndVar.saveInfoData.grudgeList));
                gGameVar.grudgeListSaved = false;
            }
        }

        if (pGameVar->newgameState == GAME_STATE_ATTRACTMODE) {
            gGameVar.endCountDown = gGameVar.gameTimeMS;
            gItemsVar.activateTime = 8000;

            AttractmodeCopyData();

            ReplaySetMode(2);
            ReplaySetPlayMode(0);
            gPlayerVar.player[0]->inputType = PLAYER_REPLAY;

            ReplaySeedHandle(1);
        }

        // on the way into a race
        if (pGameVar->gameState != GAME_STATE_RACE && pGameVar->gameState != GAME_STATE_RACERESTART
                && pGameVar->gameState != GAME_STATE_RACEFLYBY && pGameVar->gameState != GAME_STATE_ATTRACTMODE
                && (pGameVar->newgameState == GAME_STATE_RACEFLYBY || pGameVar->newgameState == GAME_STATE_COUNTDOWN
                || pGameVar->newgameState == GAME_STATE_ATTRACTMODE)) {
            XSwapBuffers();
            XVideoMode(gMainVar.VideoMode, X_32BIT, X_32BIT, 512, 512);
            XSwapBuffers();

            if (pGameVar->newgameState == GAME_STATE_RACEFLYBY) {
                gGameVar.b1TickPerFrame = true;
                XG4CameraPlayersInit(1, XG4CAMERA_MODE_INTRO);
                WeatherStart(gWeatherVar.flags, 0, gWeatherVar.rate, gWeatherVar.startMode, 0);
            } else {
                XG4CameraPlayersInit(gGameVar.raceInfo.numHumanPlayers, XG4CAMERA_MODE_FOLLOW_BIKE);
            }
            SoundbarrierInit(gGameVar.raceInfo.numHumanPlayers);
        }

        pGameVar->gameState = pGameVar->newgameState;
        pGameVar->newgameState = GAME_STATE_NULL;

        DebugPrintf(0xDFFFFFFF, "Changed to state %s\n", GameGetStateName(pGameVar->gameState));
    }
}

/*
================
GameDefaultsInit

Begins with the menus, and sets a race to its defaults
================
*/
void GameDefaultsInit(void)
{
    sRaceInfo *pRaceInfo;

    GameChangeState(GAME_STATE_FRONTEND, __FILE__, 339);

    GameUpdateState(&gGameVar);

    gGameVar.bFreeze = false;
    gGameVar.bFrameAdvance = false;

    pRaceInfo = &gGameVar.raceInfo;
    pRaceInfo->levelNo = 1;
    pRaceInfo->raceType = RACE_TYPE_CAREER;
    pRaceInfo->raceSubType = CAREER_RACE_NORMAL;

    pRaceInfo->classNo = 0;
    pRaceInfo->eventNo = 0;
    pRaceInfo->raceNo = 0;

    pRaceInfo->numHumanPlayers = 1;
    pRaceInfo->numTotalPlayers = 8;
    pRaceInfo->numLaps = 3;
    pRaceInfo->bAIPlayers = true;
    pRaceInfo->bNoTurbo = false;
    pRaceInfo->bGhostPlayers = false;
    pRaceInfo->bReplayAllowed = true;
    pRaceInfo->bRestartAllowed = true;

    FeckLibPreInit();
    FrontEndPreInit("FeckData.DAT");
}

/*
================
GameUpdateSysTime

Works out how many frames have gone by, and how many of them the race makes up for
================
*/
static void GameUpdateSysTime(sGameClass *pGameVar)
{
    u32 elapsedTime;

    if (gGameVar.sysTime == 0) {
        gGameVar.sysTime = GetTimeUS() - FRAME_TIME_US;
    }

    elapsedTime = GetTimeUS() - pGameVar->sysTime;
    pGameVar->numFramesElapsed = elapsedTime / FRAME_TIME_US;

    pGameVar->sysTime += pGameVar->numFramesElapsed * FRAME_TIME_US;

    if (pGameVar->numFramesElapsed < 4) {
        pGameVar->numFramesToProcess = pGameVar->numFramesElapsed;
    } else if (pGameVar->numFramesElapsed < 20) {
        pGameVar->numFramesToProcess = 4;
    } else {
        pGameVar->numFramesToProcess = 1;
    }
    if (gGameVar.b1TickPerFrame) {
        pGameVar->numFramesToProcess = 1;
    }
}

/*
================
GamePauseRace

Pauses the race, or lets it go on. Meanwhile only the pad that paused it can be used
================
*/
void GamePauseRace(bool bPause)
{
    gGameVar.bRacePaused = bPause;

    if (!bPause) {
        gGamePausedBy = -1;
    }
    RestrictPadUsage = gGamePausedBy;
}

/*
================
GameIsRacePaused

Whether the race is paused
================
*/
bool GameIsRacePaused(void)
{
    return gGameVar.bRacePaused;
}

/*
================
GameGetSysTime

The time of the game's clock, in microseconds
================
*/
u64 GameGetSysTime(void)
{
    return gGameVar.sysTime;
}

/*
================
GameGetStateName

The name of a state
================
*/
char *GameGetStateName(eGameState state)
{
    switch (state) {
    case GAME_STATE_NULL:
        return "GAME_STATE_NULL";
    case GAME_STATE_DEBUG_FRONTEND:
        return "GAME_STATE_DEBUG_FRONTEND";
    case GAME_STATE_FRONTEND:
        return "GAME_STATE_FRONTEND";
    case GAME_STATE_PRERACE_LOADINTRO:
        return "GAME_STATE_PRERACE_LOADINTRO";
    case GAME_STATE_RACEINTRO_LOADLEVEL:
        return "GAME_STATE_RACEINTRO_LOADLEVEL";
    case GAME_STATE_RACE:
        return "GAME_STATE_RACE";
    case GAME_STATE_LEVEL_TERM:
        return "GAME_STATE_LEVEL_TERM";
    case GAME_STATE_RACEINIT:
        return "GAME_STATE_RACEINIT";
    case GAME_STATE_RACERESTART:
        return "GAME_STATE_RACERESTART";
    case GAME_STATE_RACEFLYBY:
        return "GAME_STATE_RACEFLYBY";
    case GAME_STATE_COUNTDOWN:
        return "GAME_STATE_COUNTDOWN";
    case GAME_STATE_ATTRACTMODE:
        return "GAME_STATE_ATTRACTMODE";
    case GAME_STATE_ATTRACTMODE_INIT:
        return "GAME_STATE_ATTRACTMODE_INIT";
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        return "GAME_STATE_ATTRACTMODE_LOADLEVEL";
    }
    return NULL;
}

/*
================
GameRaceUpdate

Moves everything in a race. The bikes go two steps for each frame, the effects one
================
*/
static void GameRaceUpdate(sGameClass *pGameVar)
{
    u32 elapsedTimeUS;
    u32 timeDelta;
    int tick;
    int numTicks;
    float vfxTimeDelta;
    u32 abortFlag;

    abortFlag = 0;

    if (pGameVar->gameState == GAME_STATE_RACEFLYBY || pGameVar->gameState == GAME_STATE_COUNTDOWN
            || pGameVar->gameState == GAME_STATE_RACE || pGameVar->gameState == GAME_STATE_ATTRACTMODE) {
        if (pGameVar->bFrameAdvance) {
            pGameVar->bFreeze = false;
        }

        if (!pGameVar->bRacePaused && !pGameVar->bFreeze) {
            elapsedTimeUS = pGameVar->numFramesToProcess * FRAME_TIME_US;

            numTicks = pGameVar->numFramesToProcess * 2;
            if (numTicks > 4) {
                numTicks = 4;
            }
            if (pGameVar->bFrameAdvance) {
                numTicks = 1;
            }

            timeDelta = 8337;
            for (tick = 0; tick < numTicks && !abortFlag; tick++) {
                pGameVar->gameTimeUS += timeDelta;
                pGameVar->gameTimeMS = pGameVar->gameTimeUS / 1000;

                CountDownUpdate(pGameVar);
                CycleUpdateCycles(timeDelta);
                XG4CameraGameloopUpdate(pGameVar->gameTimeMS);
                WorldSplineAnimUpdateProcess(pGameVar);
                XAIGameloopUpdate(timeDelta);
                PickupProcessAll(pGameVar->gameTimeUS);
                DestructProcess(pGameVar->gameTimeMS);
                VControlUpdate(pGameVar->gameTimeMS);
                WeaponUpdate(pGameVar->gameTimeMS);
                ObjectUpdate(pGameVar->gameTimeMS);
                CycleVeffectUpdate(pGameVar->gameTimeMS);

                ParticleSystemUpdate(timeDelta / 1000000.0f, 1);
                VeffectUpdate(timeDelta / 1000000.0f, 1);

                VptControlAll(pGameVar->gameTimeMS);

                if (gGameVar.gameState == GAME_STATE_COUNTDOWN) {
                    if (gGameVar.gameTimeMS > gGameVar.endCountDown) {
                        GameChangeState(GAME_STATE_RACE, __FILE__, 571);
                        abortFlag = 1;
                    }
                }

                gGameVar.gameTick++;
            }

            // modes 2 and 3 take turns: each is updated every other frame
            vfxTimeDelta = elapsedTimeUS / 1000000.0f;
            gPSysClass.updated++;
            gPSysClass.updatedTimeDelta1 += vfxTimeDelta;
            gPSysClass.updatedTimeDelta2 += vfxTimeDelta;

            if (gPSysClass.updated == 1) {
                VeffectUpdate(gPSysClass.updatedTimeDelta1, 2);
                ParticleSystemUpdate(gPSysClass.updatedTimeDelta1, 2);
                gPSysClass.updatedTimeDelta1 = 0.0f;
            } else if (gPSysClass.updated == 2) {
                gPSysClass.updated = 0;
                VeffectUpdate(gPSysClass.updatedTimeDelta2, 3);
                ParticleSystemUpdate(gPSysClass.updatedTimeDelta2, 3);
                gPSysClass.updatedTimeDelta2 = 0.0f;
            }

            VeffectUpdate(vfxTimeDelta, 0);
            ParticleSystemUpdate(vfxTimeDelta, 0);

            WeatherUpdate(pGameVar->gameTimeMS);

            ReplayCheckEndCondition();

            RaceLogicCheckEndCondition();
        }

        if (pGameVar->bFreeze || pGameVar->bFrameAdvance) {
            if (pGameVar->bFrameAdvance) {
                pGameVar->bFreeze = true;
            }
            pGameVar->bFrameAdvance = false;

            VptControlAll(pGameVar->gameTimeMS);
            XG4CameraGameloopUpdate(pGameVar->gameTimeMS);
        }
    }
}

/*
================
GameLoadCoreRes

Loads what is always in memory
================
*/
static bool GameLoadCoreRes(void)
{
    ResLoad("XG4Core.cor", (void **) &gGameVar.pCoreRes, 7);

    if (gGameVar.pCoreRes->numLevels) {
        DebugPrintf(0xDFFFFFFF, "\n**** ERROR **** ******************* **** ERROR ****\n");
        DebugPrintf(0xDFFFFFFF, "**** ERROR **** GET NEW XG4Core.Cor **** ERROR ****\n");
        DebugPrintf(0xDFFFFFFF, "**** ERROR **** ******************* **** ERROR ****\n\n");
        __asm__("break 1");
    }

    return true;
}

static u32 mpegDelayer = 0;

struct timerReport gReportOn[10] = {
    { 13, 1000000 },
    { 14, 500000 },
    { 12, 100000 },
    { 1, 500000 },
    { 15, 250000 },
    { 16, 250000 },
    { 0, 500000 },
    { 7, 100000 },
    { 9, 500000 },
    { 17, 5000000 }
};

const u32 pureGreen = 0xFF00C000;
const u32 pureRed = 0xFFC00000;
const u32 pureBlue = 0xFF0000C0;
const u32 stepGreen = 0x100;
const u32 stepRed = 0x10000;
const u32 stepBlue = 0x1;

/*
================
ReportGameTimers

Prints how long the parts of the game take, in percent of what they may take
================
*/
void ReportGameTimers(void)
{
    s32 x;
    s32 y;
    s32 i;
    u8 scale;
    u32 target;
    u32 actual;
    u32 colour;
    char buffer[64];

    y = 100;
    FontSetDefaults();
    FontSetResidentFont(0);
    FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
    FontSetJustify(FONT_JUSTIFY_LEFT, FONT_V_TOP);

    for (x = 0; x < sizeof(gReportOn) / sizeof(gReportOn[0]); x++) {
        i = gReportOn[x].timer;
        actual = gGameTimers[i].average;
        target = gReportOn[x].target;

        if (actual) {
            sprintf(buffer, ": %3d\n", actual * 100 / target);

            // blue, green at half the target, yellow at the target, red at twice the target
            if (actual < target / 2) {
                scale = actual * 192 * 2 / target;
                colour = pureBlue + scale * stepGreen - scale * stepBlue;
            } else if (actual < target) {
                scale = (actual - target / 2) * 192 / (target / 2);
                colour = pureGreen + scale * stepRed;
            } else if (actual < target * 2) {
                scale = (target * 2 - actual) * 192 / target;
                colour = pureRed + scale * stepGreen;
            } else {
                colour = pureRed;
            }

            FontSetColour(0xFF101010);
            FontPrintf(22.0f, y + 2.0f, true, gGameTimers[i].name);
            FontPrintf(282.0f, y + 2.0f, true, buffer);

            FontSetColour(colour);
            FontPrintf(20.0f, y, true, gGameTimers[i].name);
            FontPrintf(280.0f, y, true, buffer);
        }
        y += 20.0f;
    }
}

s32 reportControl;

/*
================
ReportLights

Prints the lights that shine on the first bike
================
*/
void ReportLights(void)
{
    s32 x;
    s32 i;
    sLightingData *pLights;

    pLights = &CycleGetCycle(0)->lightData;

    x = 20;
    FontSetDefaults();
    FontSetResidentFont(0);
    FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
    FontSetJustify(FONT_JUSTIFY_LEFT, FONT_V_TOP);

    for (i = 0; i < pLights->numLights; i++) {
        FontSetColour(0xFFF0C0A0);
        FontPrintf(x, 100.0f, true, "R: %4.1f", pLights->lights[i].color.r);
        FontPrintf(x, 120.0f, true, "G: %4.1f", pLights->lights[i].color.g);
        FontPrintf(x, 140.0f, true, "B: %4.1f", pLights->lights[i].color.b);

        FontPrintf(x, 170.0f, true, "X: %4.0f", pLights->lights[i].position.x);
        FontPrintf(x, 190.0f, true, "Y: %4.0f", pLights->lights[i].position.y);
        FontPrintf(x, 210.0f, true, "Z: %4.0f", pLights->lights[i].position.z);

        FontPrintf(x, 240.0f, true, "I: %4.1f", pLights->lights[i].intensity);
        x += 100.0f;
    }
}

/*
================
GameLoop

The game: one round for each frame
================
*/
s32 GameLoop(void)
{
    sGameClass *pGameVar;
    bool bDemoLoadingScreen = true;    // always true: only the texts of the other screens are left in the program
    int i;

    pGameVar = &gGameVar;

    if (GameLoadCoreRes()) {
        ControlsInit(gGameVar.pCoreRes->pControlsInfo);
        PhysicsInit(NULL);
        ItemsInit(gGameVar.pCoreRes->pItemsList);
        AttractmodeInit(gGameVar.pCoreRes->pAttract1);
    }

    DebugFrontEndActivate();

    XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
    XClearColor(0, 0, 0, 0);
    XClear(3);

    ATXSetUpTimer(&pGameVar->gameTimeMS);

    MemListUsed();

    while (!gAbandonDemo) {
        GameUpdateSysTime(pGameVar);

        GameUpdateState(pGameVar);

        InputPadUpdateState();
        CheckControllerStatus();
        InputPadEffectSettings(0, gScriptVar.pGameVarStruct->Vibration1Temp ? 255 : 0, 0);
        InputPadEffectSettings(1, gScriptVar.pGameVarStruct->Vibration2Temp ? 255 : 0, 0);

        WorldRenderUpdate(pGameVar);

        LevelUpdate(pGameVar);

        GameRaceUpdate(pGameVar);

        FrontEndUpdate(pGameVar);

        XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH) + 1, XGetInteger(X_INTEGER_HEIGHT));
        XClearColor(0, 0, 0, 0);

        if (pGameVar->gameState == GAME_STATE_RACEFLYBY || pGameVar->gameState == GAME_STATE_COUNTDOWN
                || pGameVar->gameState == GAME_STATE_RACE || pGameVar->gameState == GAME_STATE_ATTRACTMODE
                || pGameVar->gameState == GAME_STATE_DEBUG_FRONTEND) {
            XClear(3);
        }

        if (pGameVar->gameState == GAME_STATE_ATTRACTMODE_INIT) {
            gReplayVar.seed = gAttractmodeVar.pReplay[gAttractmodeVar.which]->seed;
            gReplayVar.seedPostCountdown = gAttractmodeVar.pReplay[gAttractmodeVar.which]->seedPostCountdown;

            gGameVar.bIsReplay = true;

            XAIRaceInit();
            GameChangeState(GAME_STATE_ATTRACTMODE, __FILE__, 1147);
        }

        if (pGameVar->gameState == GAME_STATE_RACEINIT) {
            XAIRaceInit();
            GameChangeState(GAME_STATE_RACEFLYBY, __FILE__, 1155);

            SoundBeginIntroFlyby();
        } else if (pGameVar->gameState == GAME_STATE_RACERESTART) {
            RaceLogicRaceTerm();
            RaceLogicRaceInit();

            XAIRaceInit();
            SoundLevelTerm();
            TriggerLevelTerm();
            SoundLevelInit();
            GameChangeState(GAME_STATE_COUNTDOWN, __FILE__, 1169);
        } else if (pGameVar->gameState == GAME_STATE_COUNTDOWN || pGameVar->gameState == GAME_STATE_RACE
                || pGameVar->gameState == GAME_STATE_ATTRACTMODE || pGameVar->gameState == GAME_STATE_RACEFLYBY) {
            HudUpdate(pGameVar);

            DynLightingFrameUpdate();

            CycleCacheCommonRenderData();

            DestructRender(pGameVar);
            ObjectRender();
            PickupDisplayAll();
            VeffectRender();
            VeffectRenderParticleSystems();
            WeaponRender();

            WorldRenderRender(pGameVar, gLevelVar.pLevelRes->pWorld);

            VeffectRenderAll();

            XDrawOffset(0, 0);
            XScissor(0, 0, XGetInteger(X_INTEGER_WIDTH), XGetInteger(X_INTEGER_HEIGHT));
            BikeReSpawnFxRender();

            FrontEndRender();

            TriggerUpdate();

            SoundUpdate(gGameVar.bRacePaused);
        } else if (pGameVar->gameState == GAME_STATE_PRERACE_LOADINTRO) {
            if (bDemoLoadingScreen) {
                DebugDemoLoadingScreen(NULL);
            } else {
                XClearColor(16, 16, 80, 0);
                XClear(3);
                FontSetDefaults();
                FontSetResidentFont(1);
                FontPrintf(0.0f, 0.0f, true, "Pre-Race Screen");
                FontSetResidentFont(0);
                FontPrintf(0.0f, 20.0f, true, "(Frontend race information screen)");
                FontPrintf(0.0f, 160.0f, true, "GAME STATE PRERACE LOADINTRO");
                FontPrintf(0.0f, 180.0f, true, "(Streaming in bikes & level %d intro SBB)", pGameVar->raceInfo.levelNo);
            }
        } else if (pGameVar->gameState == GAME_STATE_RACEINTRO_LOADLEVEL
                || pGameVar->gameState == GAME_STATE_ATTRACTMODE_LOADLEVEL
                || (pGameVar->gameState == GAME_STATE_FRONTEND && gFrontEndVar.state == FE_STATE_NOT_LOADED)) {
            if (bDemoLoadingScreen) {
                switch (GetTimeMS() / 315 % 5) {
                case 0:
                    DebugDemoLoadingScreen("");
                    break;
                case 1:
                    DebugDemoLoadingScreen(".");
                    break;
                case 2:
                    DebugDemoLoadingScreen("..");
                    break;
                case 3:
                    DebugDemoLoadingScreen("...");
                    break;
                case 4:
                    DebugDemoLoadingScreen("....");
                    break;
                }
            } else {
                XClearColor(0, 96, 96, 0);
                XClear(3);
                FontSetDefaults();
                FontSetResidentFont(1);
                FontPrintf(0.0f, 0.0f, true, "In-Race Intro");
                FontSetResidentFont(0);
                FontPrintf(0.0f, 20.0f, true, "(In-game real time movie)");
                FontPrintf(0.0f, 160.0f, true, "GAME STATE RACEINTRO LOADLEVEL");
                FontPrintf(0.0f, 180.0f, true, "(Streaming in main SBB for level %d)", pGameVar->raceInfo.levelNo);
            }
            SoundUpdate(1);
        } else if (pGameVar->gameState == GAME_STATE_FRONTEND) {
            SoundUpdate(1);
            XClear(2);
            XEnable(X_DEPTH_TEST);
            FrontEndRender();
        }

        PopupCharProcess(pGameVar);

        if (pGameVar->gameState != GAME_STATE_FRONTEND) {
            for (i = 0; i < pGameVar->numFramesToProcess * 2; i++) {
                if (!(mpegDelayer & 3)) {
                    MpegPlayAllTextures();
                }
                mpegDelayer++;
            }
            MpegUploadAllTextures();
        }

        if (gMemVar.pContext->memUsed > peakMemUsage) {
            peakMemUsage = gMemVar.pContext->memUsed;
        }

        XSwapBuffers();

        if (pGameVar->gameState == GAME_STATE_FRONTEND) {
            XClear(3);
        }
    }

    return 0;
}

/*
================
GameChangeState

Asks for another state, which begins with the next frame
================
*/
void GameChangeState(eGameState newState, char *pFilename, u32 lineNum)
{
    sGameClass *pGameVar = &gGameVar;

    pGameVar->newgameState = newState;

    DebugPrintf(0xDFFFFFFF, ":Game State: %s -> %s by : %s Line :- %d\n", GameGetStateName(pGameVar->gameState),
            GameGetStateName(newState), pFilename, lineNum);

    if (newState == GAME_STATE_RACEFLYBY || newState == GAME_STATE_COUNTDOWN) {
        X_ATXReset();
    }
}

/*
================
GameDeathBowlInit

Sets up the arena of a deathmatch
================
*/
void GameDeathBowlInit(void)
{
    sGameClass *pGameVar;

    pGameVar = &gGameVar;

    pGameVar->raceInfo.deathBowl.state = GAME_DEATHBOWL_INACTIVE;
    pGameVar->raceInfo.deathBowl.time = 0;
    pGameVar->raceInfo.deathBowl.count = 0;

    if (pGameVar->raceInfo.levelNo) {
        pGameVar->raceInfo.deathBowl.areas = 1;
    } else {
        pGameVar->raceInfo.deathBowl.areas = 0;
    }
}

/*
================
GameDeathBowlTerm

Does nothing
================
*/
void GameDeathBowlTerm(void)
{
}

/*
================
CheckControllerStatus

Pauses the race when a player presses START, or when a controller is missing
================
*/
void CheckControllerStatus(void)
{
    switch (gGameVar.raceInfo.raceType) {
    case RACE_TYPE_DEMO:
    case RACE_TYPE_CAREER:
    case RACE_TYPE_TIMETRIAL:
    case RACE_TYPE_COVERDEMO:
        break;
    case RACE_TYPE_ARCADE:
    case RACE_TYPE_DEATHMATCH:
    case RACE_TYPE_BOOSTMODE:
        gExternOnePad = false;
        break;
    }

    switch (gGameVar.gameState) {
    case GAME_STATE_COUNTDOWN:
    case GAME_STATE_RACE:
    case GAME_STATE_ATTRACTMODE:
        if (gGameVar.bIsReplay) {
            break;
        }

        if (!GameIsRacePaused()) {
            // START pauses the race for the pad that pressed it
            if (InputPadIsPresent(gInputPadMapping[0])) {
                if (InputPadIsButtonHit(0, PAD_START)) {
                    GamePauseRace(true);
                    FeckLibSwitchMenuTag(3);
                    gGamePausedBy = 0;
                    RestrictPadUsage = 0;
                    gScriptVar.pGameVarStruct->CurrentPad = 0;
                }
            }
            if (gScriptVar.pGameVarStruct->NumPlayers > 1 && InputPadIsPresent(gInputPadMapping[1])) {
                if (InputPadIsButtonHit(1, PAD_START)) {
                    GamePauseRace(true);
                    FeckLibSwitchMenuTag(3);
                    gGamePausedBy = 1;
                    RestrictPadUsage = 1;
                    gScriptVar.pGameVarStruct->CurrentPad = 1;
                }
            }
            if (gScriptVar.pGameVarStruct->NumPlayers > 2 && InputPadIsPresent(gInputPadMapping[2])) {
                if (InputPadIsButtonHit(2, PAD_START)) {
                    GamePauseRace(true);
                    FeckLibSwitchMenuTag(3);
                    gGamePausedBy = 2;
                    RestrictPadUsage = 2;
                    gScriptVar.pGameVarStruct->CurrentPad = 2;
                }
            }
            if (gScriptVar.pGameVarStruct->NumPlayers > 3 && InputPadIsPresent(gInputPadMapping[3])) {
                if (InputPadIsButtonHit(3, PAD_START)) {
                    GamePauseRace(true);
                    FeckLibSwitchMenuTag(3);
                    gGamePausedBy = 3;
                    RestrictPadUsage = 3;
                    gScriptVar.pGameVarStruct->CurrentPad = 3;
                }
            }
        }

        // a pad that was pulled out pauses the race as well, with a menu for each pad
        switch (gGameVar.raceInfo.raceType) {
        case RACE_TYPE_DEMO:
        case RACE_TYPE_CAREER:
        case RACE_TYPE_COVERDEMO:
            if (!InputPadIsPresent(gInputPadMapping[0])) {
                FeckLibSwitchMenuTag(gInputPadMapping[0] + 11);
                GamePauseRace(true);
            }
            break;
        case RACE_TYPE_ARCADE:
        case RACE_TYPE_TIMETRIAL:
        case RACE_TYPE_DEATHMATCH:
        case RACE_TYPE_BOOSTMODE:
            if (!InputPadIsPresent(gInputPadMapping[0])) {
                FeckLibSwitchMenuTag(gInputPadMapping[0] + 11);
                GamePauseRace(true);
            }
            if (gScriptVar.pGameVarStruct->NumPlayers > 1) {
                if (!InputPadIsPresent(gInputPadMapping[1])) {
                    FeckLibSwitchMenuTag(gInputPadMapping[1] + 11);
                    GamePauseRace(true);
                }
            }
            if (gScriptVar.pGameVarStruct->NumPlayers > 2) {
                if (!InputPadIsPresent(gInputPadMapping[2])) {
                    FeckLibSwitchMenuTag(gInputPadMapping[2] + 11);
                    GamePauseRace(true);
                }
            }
            if (gScriptVar.pGameVarStruct->NumPlayers > 3) {
                if (!InputPadIsPresent(gInputPadMapping[3])) {
                    FeckLibSwitchMenuTag(gInputPadMapping[3] + 11);
                    GamePauseRace(true);
                }
            }
            gExternOnePad = false;
            break;
        }

        gExternalInputDisable = false;
        ScriptFnSetStartEmulation(false);
        break;
    case GAME_STATE_RACEINTRO_LOADLEVEL:
    case GAME_STATE_RACEFLYBY:
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        gExternalInputDisable = true;
        break;
    case GAME_STATE_NULL:
    case GAME_STATE_DEBUG_FRONTEND:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_PRERACE_LOADINTRO:
    case GAME_STATE_RACEINIT:
    case GAME_STATE_RACERESTART:
    case GAME_STATE_LEVEL_TERM:
    case GAME_STATE_ATTRACTMODE_INIT:
        if (gFeckLibVar.pCurrentMenu) {
            if (gFeckLibVar.pCurrentMenu->menuTag == 91) {
                ScriptFnSetStartEmulation(false);
            } else {
                ScriptFnSetStartEmulation(true);
            }
        }
        gExternalInputDisable = false;
        break;
    }
}
