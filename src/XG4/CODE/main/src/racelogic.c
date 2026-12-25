// racelogic.c -- sets races up, starts and ends them; points, credits and contracts of a career; attributes for the menus

#include "common.h"
#include "xg4camera.h"
#include "cycle.h"
#include "maths/inc/vecmat.h"
#include "input/inc/Input.h"
#include "maths/inc/plane.h"
#include "utility.h"
#include "xai.h"

u32 gloo = 0;
bool TEST_EndRacing = false;
bool TEST_AbandonDemo = false;
u32 gRaceOver = 0;
static u32 cnstRaceTypeTranslation[] = { 0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384 };
eWeather gArcadeWeather[32] = {
    WEATHER_RAIN, WEATHER_RAIN, WEATHER_RAIN, WEATHER_RAIN, WEATHER_SNOW, WEATHER_SNOW, WEATHER_SNOW, WEATHER_SNOW,
    WEATHER_RAIN, WEATHER_RAIN, WEATHER_RAIN, WEATHER_RAIN, WEATHER_CLEAR_SKIES, WEATHER_CLEAR_SKIES,
    WEATHER_CLEAR_SKIES, WEATHER_CLEAR_SKIES, WEATHER_CLEAR_SKIES, WEATHER_CLEAR_SKIES, WEATHER_CLEAR_SKIES,
    WEATHER_CLEAR_SKIES, WEATHER_RAIN, WEATHER_RAIN, WEATHER_RAIN, WEATHER_RAIN, WEATHER_DUST, WEATHER_DUST,
    WEATHER_DUST, WEATHER_DUST
};
char *gTrackName[] = {
    "ERROR - No track 0", "Scavenger A (Day)", "Scavenger A (Night)", "Scavenger B (Day)", "Scavenger B (Night)",
    "Vostok A (Day)", "Vostok A (Night)", "Vostok B (Day)", "Vostok B (Night)", "Aerodrome A (Day)",
    "Aerodrome A (Night)", "Aerodrome B (Day)", "Aerodrome B (Night)", "Space A (Day)", "Space A (Night)",
    "Space B (Day)", "Space B (Night)", "Ocean A (Day)", "Ocean A (Night)", "Ocean B (Day)", "Ocean B (Night)",
    "Factory A (Day)", "Factory A (Night)", "Factory B (Day)", "Factory B (Night)", "Mars A (Day)",
    "Mars A (Night)", "Mars B (Day)", "Mars B (Night)", "Destroyed City A (Day)", "Destroyed City A (Night)",
    "Destroyed City B (Day)", "Destroyed City B (Night)"
};
sRaceLogicClass gRaceLogicVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
char gNameText2[32];
char gPointsToDateText[8];
char gKillsToDateText[8];

/*
================
TerminateExtraSystems

Takes the weapons of the bikes away
================
*/
void TerminateExtraSystems(void)
{
    WeaponRemoveCycleWeapons();
}

/*
================
ResetExtraSystems

Puts the parts of a level that a race changes back to how they are at the start
================
*/
void ResetExtraSystems(void)
{
    X_ATXReset();

    WeaponRemoveCycleWeapons();

    ObjectLevelTerm();

    gGameVar.gameTimeMS = 0;
    gGameVar.gameTimeUS = 0;
    gGameVar.gameTick = 0;

    VControlInstancesTerm(gLevelVar.pLevelRes->pVControlInstances);
    VControlInstancesInit(gLevelVar.pLevelRes->pVControlInstances, (f32) gGameVar.gameTimeMS);

    VeffectLevelTerm(gLevelVar.pLevelRes->pVeffectInstances);

    VeffectStopAll();

    ParticleSystemLevelTerm(NULL);
    ParticleSystemLevelInit(NULL, XG4CameraGetMatrix(0), XG4CameraGetPos(0));

    DestructLevelTerm();
    DestructLevelInit();

    WeaponLev_Term(gLevelVar.pLevelRes->pWeaponInstances);
    WeaponLev_Init(gLevelVar.pLevelRes->pWeaponInstances);

    VeffectLevelInit(gLevelVar.pLevelRes->pVeffectInstances);

    WorldSplineAnimReset(gLevelVar.pLevelRes->pSplineAnims, gGameVar.gameTimeUS);
}

/*
================
RaceLogicRaceInit

Prepares the level and the bikes for the start of a race
================
*/
void RaceLogicRaceInit(void)
{
    u32 i;
    sMat33 mat;
    sCycle *pCycle;

    WorldObjAnimVeffectStart(gLevelVar.pLevelRes->pWorld);

    VControlInstancesInit(gLevelVar.pLevelRes->pVControlInstances, 0);

    ParticleSystemLevelInit(NULL, XG4CameraGetMatrix(0), XG4CameraGetPos(0));

    DestructLevelInit();

    WeaponLev_Init(gLevelVar.pLevelRes->pWeaponInstances);

    VeffectLevelInit(gLevelVar.pLevelRes->pVeffectInstances);

    WorldSplineAnimReset(gLevelVar.pLevelRes->pSplineAnims, 0);

    WeatherReset();

    PickupReset();

    HudPlayerInit();

    VptReset();

    for (i = 0; i < gCycleVar.numCycles; i++) {
        pCycle = CycleGetCycle(i);
        XAIGetGridMat(i, &mat);
        PhysicsInitCycle(pCycle, XAIGetGridPos(i), &mat);

        // a player whom the computer replaced behind the finishing line gets the bike back
        if (pCycle->raceOverStatsOn) {
            pCycle->pPlayer->inputType = PLAYER_HUMAN;
            pCycle->pPlayer->playerType = PLAYER_HUMAN;
            pCycle->raceOverStatsOn = 0;
        }

        Vec3_Copy(&pCycle->pos, XAIGetGridPos(i));
        Vec3_Copy(&pCycle->lastpos, XAIGetGridPos(i));

        CycleVeffectInit(pCycle);
        CycleWeaponInit(pCycle);
        CycleStatusInit(pCycle);

        ItemsCycleInit(&pCycle->items, i, pCycle->team);

        CycleEnvInit(pCycle);

        CycleClearInput(&pCycle->input);

        CycleTargetInit(pCycle);
    }

    Criteria_NemesisInit();

    gAIVar.numBikesAlive = gCycleVar.numCycles;
    gAIVar.aiGameStatus &= ~AI_STATUS_RACE_READY;

    CycleEnableCycles();

    gItemsVar.activateTime = 9500;

    XG4CameraPlayersInit(gGameVar.raceInfo.numHumanPlayers, XG4CAMERA_MODE_FOLLOW_BIKE);

    SoundbarrierInit(gGameVar.raceInfo.numHumanPlayers);

    if (!gGameVar.bIsReplay) {
        ReplayLevelReset();
    }

    BikeVFXInit();

    TriggersInit(false);
}

/*
================
RaceLogicRaceTerm

Ends what a race needs of the level
================
*/
void RaceLogicRaceTerm(void)
{
    X_ATXReset();

    WorldObjAnimVeffectStop();

    WeaponRemoveCycleWeapons();

    WeaponLev_Term(gLevelVar.pLevelRes->pWeaponInstances);

    WeaponSubLevelTerm();

    ObjectLevelTerm();

    VControlInstancesTerm(gLevelVar.pLevelRes->pVControlInstances);

    DestructLevelTerm();

    BikeVFXTerm();

    VeffectLevelTerm(gLevelVar.pLevelRes->pVeffectInstances);

    VeffectStopAll();

    ParticleSystemLevelTerm(NULL);
}

int gOnePlayerPadNo = -1;

/*
================
RaceLogicSetUpRacing

Sets up the race that was chosen in the menus: its track, laps, players and rules. Then the level is loaded, or with bFakeGame
the race ends at once
================
*/
void RaceLogicSetUpRacing(bool bFakeGame)
{
    static int RaceTypeTranslation[] = { CAREER_RACE_NORMAL, CAREER_RACE_BURNOFF, CAREER_RACE_ENDURANCE, CAREER_RACE_WARMONGER,
        CAREER_RACE_EXTREMEWEATHER, CAREER_RACE_NO_WEAPON, CAREER_RACE_NOTURBO, CAREER_RACE_BOOST };
    sRaceInfo *pRaceInfo;
    u32 i;
    sCycle *pCycle;
    int TeamNo;

    gFeckLibVar.pCurrentMenu = NULL;

    gOnePlayerPadNo = gInputPadLastPadAction;

    gbRaceQuit = false;
    TEST_AbandonDemo = false;

    TeamNo = gScriptVar.pGameVarStruct->PlayerTeam + 1;
    if (TeamNo < 0) {
        TeamNo = 0;
    }
    if (TeamNo > 9) {
        TeamNo = 0;
    }

    pRaceInfo = &gGameVar.raceInfo;

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_ARCADE || gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        pRaceInfo->classNo = gScriptVar.pGameVarStruct->ArcadeTier;
    } else {
        pRaceInfo->classNo = gScriptVar.pGameVarStruct->CurrentClass;
    }
    pRaceInfo->eventNo = gScriptVar.pGameVarStruct->CurrentEvent;
    pRaceInfo->raceNo = gScriptVar.pGameVarStruct->CurrentRace;

    pRaceInfo->raceType = gScriptVar.pGameVarStruct->GameMode;
    pRaceInfo->raceSubType = CAREER_RACE_NONE;

    pRaceInfo->bAIPlayers = true;
    pRaceInfo->bNoTurbo = false;
    pRaceInfo->bGhostPlayers = false;
    pRaceInfo->bReplayAllowed = true;
    pRaceInfo->bRestartAllowed = true;

    gItemsVar.activateTime = 9500;

    gInputPadMapping[0] = 0;
    gInputPadMapping[1] = 1;
    gInputPadMapping[2] = 2;
    gInputPadMapping[3] = 3;

    switch (gScriptVar.pGameVarStruct->GameMode) {
    case RACE_TYPE_BOOSTMODE:
        pRaceInfo->raceType = RACE_TYPE_ARCADE;
        pRaceInfo->raceSubType = CAREER_RACE_BOOST;
        break;
    case RACE_TYPE_ARCADE:
        pRaceInfo->raceType = gScriptVar.pGameVarStruct->GameMode;
        pRaceInfo->raceSubType = gScriptVar.pGameVarStruct->ArcadeRaceType;
        break;
    case RACE_TYPE_TIMETRIAL:
        pRaceInfo->raceType = gScriptVar.pGameVarStruct->GameMode;
        pRaceInfo->raceSubType = CAREER_RACE_NORMAL;
        break;
    default:
        pRaceInfo->raceType = gScriptVar.pGameVarStruct->GameMode;
        pRaceInfo->raceSubType = CAREER_RACE_NORMAL;
        break;
    }

    switch (pRaceInfo->raceType) {
    case RACE_TYPE_CAREER:
        pRaceInfo->levelNo = FEGetTrackNFO(pRaceInfo->classNo, pRaceInfo->eventNo, pRaceInfo->raceNo, NFO_TRACKNUM) + 1;
        pRaceInfo->numLaps = FEGetTrackNFO(pRaceInfo->classNo, pRaceInfo->eventNo, pRaceInfo->raceNo, NFO_NUMLAPS) + 1;
        pRaceInfo->raceSubType = FEGetTrackNFO(pRaceInfo->classNo, pRaceInfo->eventNo, pRaceInfo->raceNo, NFO_TRACKTYPE);

        // a new event starts
        if (pRaceInfo->raceNo == 0) {
            int i;

            gScriptVar.pGameVarStruct->Contract1Status = -1;
            gScriptVar.pGameVarStruct->Contract2Status = -1;
            gScriptVar.pGameVarStruct->Contract3Status = -1;
            gScriptVar.pGameVarStruct->Contract4Status = -1;
            gScriptVar.pGameVarStruct->Contract5Status = -1;
            gScriptVar.pGameVarStruct->Contract6Status = -1;
            gScriptVar.pGameVarStruct->Contract7Status = -1;
            gScriptVar.pGameVarStruct->Contract8Status = -1;

            gScriptVar.pGameVarStruct->EventPoints = 0;
            gScriptVar.pGameVarStruct->EventCredits = 0;

            for (i = 0; i < 12; i++) {
                gFrontEndVar.gameData.TotalEventCredits[i] = 0;
            }
        }

        pRaceInfo->numHumanPlayers = 1;
        pRaceInfo->numTotalPlayers = 8;

        pRaceInfo->bAIPlayers = true;
        pRaceInfo->bNoTurbo = false;
        pRaceInfo->bGhostPlayers = false;

        pRaceInfo->bReplayAllowed = true;
        pRaceInfo->bRestartAllowed = true;

        pCycle = &gCycleVar.cycle[0];
        GetContract(&gScriptVar.pGameVarStruct->RaceCriteria, (u32 *) &pCycle->criteria.info.value, &pCycle->criteria.info.task);

        if (pRaceInfo->raceNo < 8) {
            int *pContractStatus = &gScriptVar.pGameVarStruct->Contract1Status;

            if (!gFrontEndVar.gameData.ContractsCompleted[pRaceInfo->classNo][pRaceInfo->eventNo][pRaceInfo->raceNo][TeamNo]) {
                pContractStatus[pRaceInfo->raceNo] = 0;
            } else {
                pContractStatus[pRaceInfo->raceNo] = -1;
                pCycle->criteria.info.task = 0;
            }
        }

        gFrontEndVar.returnMenu = 36;
        FrontEndUseRes(1);
        FeckLibSetStartMenu(-1);
        break;
    case RACE_TYPE_DEMO:
        pRaceInfo->levelNo = gAttractmodeVar.pReplay[gAttractmodeVar.which]->level;
        pRaceInfo->numTotalPlayers = gAttractmodeVar.pReplay[gAttractmodeVar.which]->numBikes;
        pRaceInfo->numLaps = 1;
        pRaceInfo->raceSubType = CAREER_RACE_NONE;
        pRaceInfo->numHumanPlayers = 1;
        gFrontEndVar.returnMenu = 91;
        FrontEndUseRes(1);
        FeckLibSetStartMenu(-1);
        break;
    case RACE_TYPE_ARCADE:
        pRaceInfo->levelNo = gScriptVar.pGameVarStruct->ArcadeTrack + 1;
        if (gArcadeDayNight == 1) {
            pRaceInfo->levelNo++;
        }

        pRaceInfo->raceSubType = RaceTypeTranslation[gScriptVar.pGameVarStruct->ArcadeRaceType];
        switch (pRaceInfo->raceSubType) {
        case CAREER_RACE_BURNOFF:
            pRaceInfo->numLaps = 2;
            gScriptVar.pGameVarStruct->RaceWeather = WEATHER_CLEAR_SKIES;
            break;
        case CAREER_RACE_ENDURANCE:
            pRaceInfo->numLaps = 5;
            gScriptVar.pGameVarStruct->RaceWeather = WEATHER_CLEAR_SKIES;
            break;
        case CAREER_RACE_EXTREMEWEATHER:
            pRaceInfo->numLaps = 3;
            gScriptVar.pGameVarStruct->RaceWeather = gArcadeWeather[pRaceInfo->levelNo];
            break;
        case CAREER_RACE_NORMAL:
        case CAREER_RACE_WARMONGER:
        case CAREER_RACE_NO_WEAPON:
        case CAREER_RACE_NOTURBO:
        case CAREER_RACE_BOOST:
            pRaceInfo->numLaps = 3;
            gScriptVar.pGameVarStruct->RaceWeather = WEATHER_CLEAR_SKIES;
            break;
        }

        pRaceInfo->numHumanPlayers = gScriptVar.pGameVarStruct->NumPlayers;
        pRaceInfo->numTotalPlayers = pRaceInfo->numHumanPlayers + gArcadeAIBikes;
        FrontEndUseRes(1);
        FeckLibSetStartMenu(-1);
        gFrontEndVar.returnMenu = 19;
        break;
    case RACE_TYPE_TIMETRIAL:
        pRaceInfo->levelNo = gScriptVar.pGameVarStruct->ArcadeTrack + 1;
        if (gScriptVar.pGameVarStruct->ArcadeEnvironment == 1) {
            pRaceInfo->levelNo++;
        }

        switch (pRaceInfo->raceSubType) {
        case CAREER_RACE_BURNOFF:
            pRaceInfo->numLaps = 2;
            break;
        case CAREER_RACE_ENDURANCE:
            pRaceInfo->numLaps = 5;
            break;
        case CAREER_RACE_EXTREMEWEATHER:
            pRaceInfo->numLaps = 3;
            gScriptVar.pGameVarStruct->RaceWeather = gArcadeWeather[pRaceInfo->levelNo];
            break;
        case CAREER_RACE_NORMAL:
        case CAREER_RACE_WARMONGER:
        case CAREER_RACE_NO_WEAPON:
        case CAREER_RACE_NOTURBO:
        case CAREER_RACE_BOOST:
            pRaceInfo->numLaps = 3;
            break;
        }

        pRaceInfo->numHumanPlayers = gScriptVar.pGameVarStruct->NumPlayers;
        pRaceInfo->numTotalPlayers = gScriptVar.pGameVarStruct->NumPlayers;
        FrontEndUseRes(1);
        FeckLibSetStartMenu(-1);
        gFrontEndVar.returnMenu = 19;
        break;
    case RACE_TYPE_COVERDEMO:
        pRaceInfo->levelNo = 17;
        pRaceInfo->raceSubType = CAREER_RACE_NORMAL;
        pRaceInfo->numLaps = 2;
        pRaceInfo->numTotalPlayers = 4;
        pRaceInfo->numHumanPlayers = 1;
        gFrontEndVar.returnMenu = 4;
        FrontEndUseRes(1);
        pRaceInfo->bRestartAllowed = false;
        FeckLibSetStartMenu(-1);
        break;
    default:
        pRaceInfo->numLaps = 3;

        pRaceInfo->numHumanPlayers = gScriptVar.pGameVarStruct->NumPlayers;
        pRaceInfo->numTotalPlayers = 8;

        FrontEndUseRes(1);
        FeckLibSetStartMenu(-1);
        gFrontEndVar.returnMenu = 19;
        break;
    }

    // no opponents from the computer in a deathmatch
    if (pRaceInfo->raceType == RACE_TYPE_DEATHMATCH) {
        pRaceInfo->numTotalPlayers = pRaceInfo->numHumanPlayers;
    }

    printf("\n\n******************************************\n");
    printf("* Setting up race at line %d in file %s\n", 834, __FILE__);
    printf("* Track number    = %d ('%s')\n", pRaceInfo->levelNo, gTrackName[pRaceInfo->levelNo]);
    printf("* Race type       = %d\n", pRaceInfo->raceType);
    printf("* Sub type        = %d\n", pRaceInfo->raceSubType);
    printf("* num laps        = %d\n", pRaceInfo->numLaps);
    printf("* numHumanPlayers = %d\n", pRaceInfo->numHumanPlayers);
    printf("* numTotalPlayers = %d\n", pRaceInfo->numTotalPlayers);
    printf("* bAIPlayers      = %d\n", pRaceInfo->bAIPlayers);
    printf("* bNoTurbo        = %d\n", pRaceInfo->bNoTurbo);
    printf("* bGhostPlayers   = %d\n", pRaceInfo->bGhostPlayers);
    printf("* bReplayAllowed  = %d\n", pRaceInfo->bReplayAllowed);
    printf("* bRestartAllowed = %d\n", pRaceInfo->bRestartAllowed);

    printf("* weather         = %d\n", gScriptVar.pGameVarStruct->RaceWeather);
    printf("\n\n");

    gScriptVar.pGameVarStruct->GameSubState = 1;

    if (bFakeGame) {
        RaceLogicEndRacing(true);
        return;
    }

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        pRaceInfo->numTotalPlayers = pRaceInfo->numHumanPlayers;
    }

    switch (gScriptVar.pGameVarStruct->GameMode) {
    case RACE_TYPE_DEMO:
    case RACE_TYPE_ARCADE:
    case RACE_TYPE_TIMETRIAL:
    case RACE_TYPE_DEATHMATCH:
    case RACE_TYPE_BOOSTMODE:
    case RACE_TYPE_COVERDEMO:
        for (i = 0; i < pRaceInfo->numHumanPlayers; i++) {
            char *PlayerNames[4] = { "PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4" };

            PlayerCreateHumanPlayerTEMP(i, gMultiPlayerBikes[i], gMultiPlayerBikes[i], PlayerNames[i]);
        }
        break;
    case RACE_TYPE_CAREER:
        for (i = 0; i < pRaceInfo->numHumanPlayers; i++) {
            if (gScriptVar.pGameVarStruct->PlayerTeam < 0) {
                gScriptVar.pGameVarStruct->PlayerTeam = 0;
            }
            PlayerCreateHumanPlayerTEMP(i, gScriptVar.pGameVarStruct->CharacterSelected, gScriptVar.pGameVarStruct->PlayerTeam, "Temp");
        }
        break;
    }

    WeatherTypeSetup(pRaceInfo->numHumanPlayers, gScriptVar.pGameVarStruct->RaceWeather);

    if (pRaceInfo->raceType == RACE_TYPE_DEMO) {
        GameChangeState(GAME_STATE_ATTRACTMODE_LOADLEVEL, __FILE__, 916);
    } else {
        GameChangeState(GAME_STATE_PRERACE_LOADINTRO, __FILE__, 920);
    }

    SoundStopMusic(1);
}

char gContractsToDateText[3][32] = { "NONE", "NONE", "NONE" };
int gTestTeam = 0;

/*
================
RaceLogicSetReturnMenu

Chooses the menu that comes after the race. In a career it also fills its texts, and after the last race of an event it
stores the place and opens teams
================
*/
void RaceLogicSetReturnMenu(void)
{
    sRaceInfo *pRaceInfo;
    sScriptGameVars *pGV = gScriptVar.pGameVarStruct;
    int RacePos;
    static char *PosString[] = { "Retired", "You won the race", "You came second", "You came third", "You came fourth", "Unclassified" };
    int TestMenu[8] = { 93, 99, 37, 111, 105, 108, 102, 96 };    // unused in the original as well

    pRaceInfo = &gGameVar.raceInfo;
    switch (pRaceInfo->raceType) {
    case RACE_TYPE_ARCADE:
    case RACE_TYPE_TIMETRIAL:
    case RACE_TYPE_DEATHMATCH:
        gFrontEndVar.returnMenu = 19;
        break;
    case RACE_TYPE_DEMO:
        gFrontEndVar.returnMenu = 91;
        break;
    case RACE_TYPE_COVERDEMO:
        gFrontEndVar.returnMenu = 4;
        break;
    case RACE_TYPE_BOOSTMODE:
        gFrontEndVar.returnMenu = 124;
        break;
    case RACE_TYPE_CAREER:
        RacePos = gRaceResults_Pos[0];
        if (RacePos > 0) {
            pGV->RacePosition = RacePos - 1;
        } else {
            pGV->RacePosition = 11;
        }

        if (RacePos >= 1 && RacePos <= 3) {
            pGV->PositionResultText = (int) PosString[RacePos];
        } else {
            pGV->PositionResultText = (int) PosString[5];
        }

        sprintf(gNameText2, "Race %d of %d", pGV->CurrentRace, gFrontEndVar.pFeckDataDat->pTracksNFO->pEvents[pRaceInfo->classNo]->numRaces);
        pGV->pNameText2 = (int) gNameText2;

        sprintf(gPointsToDateText, "%d", pGV->PlayerPoints);
        pGV->PosFire1 = (int) gPointsToDateText;

        sprintf(gKillsToDateText, "%d", gRaceLogicVar.killAwards[0]);
        pGV->KillsTxtPtr = (int) gKillsToDateText;

        pGV->PosFire3 = (int) gContractsToDateText;

        gFrontEndVar.returnMenu = 34;

        // the last race of the event
        if (pRaceInfo->raceNo >= gFrontEndVar.pFeckDataDat->pTracksNFO->pEvents[pRaceInfo->classNo]->numRaces - 1) {
            {
                int i;
                int EventPos;

                EventPos = 11;
                for (i = 1; i < 12; i++) {
                    if (gFrontEndVar.gameData.TotalEventPoints[0] >= gFrontEndVar.gameData.TotalEventPoints[i]) {
                        EventPos--;
                    }
                }

                scePrintf("Event position = %d\n", EventPos);

                switch (pGV->CurrentClass) {
                case 1:
                    gFrontEndVar.gameData.Class1EventsPos[pRaceInfo->eventNo] = EventPos + 1;
                    gFrontEndVar.gameData.Class1EventsLock[pRaceInfo->eventNo] = 1;
                    break;
                case 2:
                    gFrontEndVar.gameData.Class2EventsPos[pRaceInfo->eventNo] = EventPos + 1;
                    gFrontEndVar.gameData.Class2EventsLock[pRaceInfo->eventNo] = 1;
                    break;
                case 3:
                    gFrontEndVar.gameData.Class3EventsPos[pRaceInfo->eventNo] = EventPos + 1;
                    gFrontEndVar.gameData.Class3EventsLock[pRaceInfo->eventNo] = 1;
                    break;
                case 4:
                    gFrontEndVar.gameData.Class4EventsPos[pRaceInfo->eventNo] = EventPos + 1;
                    gFrontEndVar.gameData.Class4EventsLock[pRaceInfo->eventNo] = 1;
                    break;
                }
            }

            pGV->SavePoint = 1;

            RaceLogic_CalculateCurrentPoints();

            // enough points open teams
            switch (pGV->CurrentClass) {
            case 0:
                if (pGV->PlayerPoints > 12) {
                    pGV->UnlockTerranova = 1;
                    pGV->UnlockVixen = 1;
                    pGV->UnlockPalus = 1;
                    pGV->UnlockStarcom = 1;
                    pGV->UnlockTalon = 1;
                }
                break;
            case 1:
                if (pGV->PlayerPoints >= 192) {
                    pGV->UnlockTerranova = 1;
                    pGV->UnlockVixen = 1;
                    pGV->UnlockPalus = 1;
                    pGV->UnlockStarcom = 1;
                    pGV->UnlockTalon = 1;
                    pGV->UnlockManta = 1;
                }
                break;
            case 2:
                if (pGV->PlayerPoints >= 408) {
                    pGV->UnlockTerranova = 1;
                    pGV->UnlockVixen = 1;
                    pGV->UnlockPalus = 1;
                    pGV->UnlockStarcom = 1;
                    pGV->UnlockTalon = 1;
                    pGV->UnlockManta = 1;
                    pGV->UnlockScarecrow = 1;
                }
                break;
            case 3:
                if (pGV->PlayerPoints >= 792) {
                    pGV->UnlockTerranova = 1;
                    pGV->UnlockVixen = 1;
                    pGV->UnlockPalus = 1;
                    pGV->UnlockStarcom = 1;
                    pGV->UnlockTalon = 1;
                    pGV->UnlockManta = 1;
                    pGV->UnlockScarecrow = 1;
                    pGV->UnlockTemplar = 1;
                }
                break;
            }

            {
                int i;
                int completed = 0;
                int NumTracks = gFrontEndVar.pFeckDataDat->pTracksNFO->pEvents[pRaceInfo->classNo]->numRaces;

                for (i = 0; i < NumTracks; i++) {
                    if (gFrontEndVar.gameData.ContractsCompleted[pGV->CurrentClass][pGV->CurrentEvent][i][pGV->PlayerTeam + 1] == 1) {
                        completed++;
                    }
                }

                if (completed >= NumTracks - 1) {
                    pGV->TrackTypeAwarded = gGameVar.raceInfo.raceSubType;
                    pGV->bWeaponAwarded = 1;
                }
            }
        }
        break;
    }
}

u32 gPointsRequirements[5] = { 12, 192, 408, 792, 1142 };

/*
================
RaceLogicGetPoints

The points for a place, more in a higher class
================
*/
u16 RaceLogicGetPoints(u16 pos, u16 currentEvent, u16 currentClass)
{
    u16 BasePoints[9] = { 0, 10, 8, 6, 4, 3, 2, 1, 0 };
    u16 Modifier[5][8] = {
        { 1, 1, 1, 1, 1, 1, 1, 1 },
        { 2, 2, 2, 2, 2, 2, 2, 2 },
        { 3, 3, 3, 3, 3, 3, 3, 3 },
        { 4, 4, 4, 4, 4, 4, 4, 4 },
        { 5, 5, 5, 5, 5, 5, 5, 5 }
    };

    return Modifier[currentClass][currentEvent] * BasePoints[pos];
}

/*
================
RaceLogicGetCredits

The credits for a place, the same in all classes
================
*/
u16 RaceLogicGetCredits(u16 pos, u16 currentEvent, u16 currentClass)
{
    u16 BasePoints[9] = { 0, 10000, 5000, 2500, 2000, 1000, 500, 0, 0 };
    u16 Modifier[5][8] = {
        { 1, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 1, 1, 1, 1, 1, 1, 1 }
    };

    return Modifier[currentClass][currentEvent] * BasePoints[pos];
}

/*
================
RaceLogicEndRacing

Stores the results of a race. In a career it gives points and credits, and settles the contract
================
*/
void RaceLogicEndRacing(bool bFakeGame)
{
    sRaceLogicClass *pRaceLogic = &gRaceLogicVar;
    sRaceInfo *pRaceInfo = &gGameVar.raceInfo;
    sScriptGameVars *pGV = gScriptVar.pGameVarStruct;

    pRaceLogic->racePosition[0] = gRaceResults_Pos[0];
    pRaceLogic->bTaskAchieved[0] = gRaceResults_ContractStatus[0];

    RestrictPadUsage = -1;

    if (gbRaceQuit) {
        int iPlayer;

        // whoever gives up is the last one
        for (iPlayer = 0; iPlayer < gPlayerVar.numHumanPlayers; iPlayer++) {
            pRaceLogic->racePosition[iPlayer] = 9;
            gRaceResults_Pos[iPlayer] = 9;
            gRaceResults_ContractStatus[iPlayer] = 0;
            gRaceResults_KillsAwarded[iPlayer] = 0;

            pRaceLogic->bTaskAchieved[iPlayer] = 0;
            pRaceLogic->killAwards[iPlayer] = 0;

            if (gAIVar.raceAIBikeDetails[iPlayer].racePos >= gAIVar.raceAIBikeDetails[0].racePos) {
                gAIVar.raceAIBikeDetails[iPlayer].racePos--;
            }
        }
        gAIVar.raceAIBikeDetails[0].racePos = 0;
    } else {
        int iPlayer;

        for (iPlayer = 0; iPlayer < gPlayerVar.numHumanPlayers; iPlayer++) {
            pRaceLogic->racePosition[iPlayer] = gRaceResults_Pos[iPlayer];

            pRaceLogic->bTaskAchieved[iPlayer] = gRaceResults_ContractStatus[iPlayer];
            pRaceLogic->killAwards[iPlayer] = gRaceResults_KillsAwarded[iPlayer];
        }
    }

    if (pRaceInfo->raceType == RACE_TYPE_CAREER) {
        int Bike;
        int pos;
        int points;
        int credits;
        int currentEvent = pGV->CurrentEvent;
        int currentClass = pGV->CurrentClass;

        for (Bike = 0; Bike < 8; Bike++) {
            pos = gRaceResults_Pos[Bike];
            if (pos >= 1 && pos <= 10) {
                points = RaceLogicGetPoints(pos, currentEvent, currentClass);

                if (pRaceInfo->raceSubType == CAREER_RACE_WARMONGER) {
                    points += pRaceLogic->killAwards[Bike];
                }
                gFrontEndVar.gameData.TotalEventPoints[Bike] += points;

                credits = RaceLogicGetCredits(pos, currentEvent, currentClass);
                gFrontEndVar.gameData.TotalEventCredits[Bike] += credits;

                scePrintf("Giving rider %d %d points and %d credits for position %d\n", Bike, points, credits, pos);
            }
        }

        pos = gRaceResults_Pos[0];
        if (pos >= 0 && pos <= 10) {
            gScriptVar.pGameVarStruct->EventPoints += RaceLogicGetPoints(pos, currentEvent, currentClass);
            gScriptVar.pGameVarStruct->EventCredits += RaceLogicGetCredits(pos, currentEvent, currentClass);
        }

        ScriptSetGameVar(SCRIPT_GAMEVAR_BTASK1COMPLETE, pRaceLogic->bTaskAchieved[0]);
        ScriptSetGameVar(SCRIPT_GAMEVAR_POSFIRE2, pRaceLogic->killAwards[0]);

        // the reward of a contract is given once
        if (pRaceLogic->bTaskAchieved[0]
                && !gFrontEndVar.gameData.ContractsCompleted[pRaceInfo->classNo][pRaceInfo->eventNo][pRaceInfo->raceNo][pGV->PlayerTeam + 1]) {
            int Class, Event, Race;
            int Reward;

            Class = pGV->CurrentClass;
            Event = pGV->CurrentEvent;
            Race = pGV->CurrentRace;

            switch (pGV->PlayerTeam + 1) {
            case 0:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK0_REWARD);
                break;
            case 1:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK1_REWARD);
                break;
            case 2:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK2_REWARD);
                break;
            case 3:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK3_REWARD);
                break;
            case 4:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK4_REWARD);
                break;
            case 5:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK5_REWARD);
                break;
            case 6:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK6_REWARD);
                break;
            case 7:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK7_REWARD);
                break;
            case 8:
                Reward = FEGetTrackNFO(Class, Event, Race, NFO_TASK8_REWARD);
                break;
            }

            pGV->RewardGranted_Type = gFrontEndVar.pFeckDataDat->pRewardNFO->pRewardItem[Reward].Type;
            pGV->RewardGranted_Parm1 = gFrontEndVar.pFeckDataDat->pRewardNFO->pRewardItem[Reward].info1;
            pGV->RewardGranted_Parm2 = gFrontEndVar.pFeckDataDat->pRewardNFO->pRewardItem[Reward].info2;
            pGV->RewardGranted_Parm3 = gFrontEndVar.pFeckDataDat->pRewardNFO->pRewardItem[Reward].info3;
        } else {
            pGV->RewardGranted_Type = -1;
            pGV->RewardGranted_Parm1 = 0;
            pGV->RewardGranted_Parm2 = 0;
            pGV->RewardGranted_Parm3 = 0;
        }

        {
            int *Completed = &gScriptVar.pGameVarStruct->Contract1Status;
            int TeamNo;

            TeamNo = gScriptVar.pGameVarStruct->PlayerTeam + 1;
            if (TeamNo < 0) {
                TeamNo = 0;
            }
            if (TeamNo > 9) {
                TeamNo = 0;
            }

            if (!gFrontEndVar.gameData.ContractsCompleted[pRaceInfo->classNo][pRaceInfo->eventNo][pRaceInfo->raceNo][TeamNo]) {
                Completed[pRaceInfo->raceNo] = pRaceLogic->bTaskAchieved[0];
            } else {
                Completed[pRaceInfo->raceNo] = -1;
            }

            if (pRaceLogic->bTaskAchieved[0]) {
                gFrontEndVar.gameData.ContractsCompleted[pRaceInfo->classNo][pRaceInfo->eventNo][pRaceInfo->raceNo][TeamNo] = 1;
            } else {
                int Class, Event, Race;
                int Frequency;
                sRaceInfo *pRaceInfo = &gGameVar.raceInfo;

                Class = gScriptVar.pGameVarStruct->CurrentClass;
                Event = gScriptVar.pGameVarStruct->CurrentEvent;
                Race = gScriptVar.pGameVarStruct->CurrentRace;

                Frequency = FEGetTrackNFO(Class, Event, Race, TeamNo * 4 + NFO_TASK0_FREQUENCY);

                // whether it can be tried again
                switch (Frequency) {
                case 2:
                    gFrontEndVar.gameData.ContractsCompleted[pRaceInfo->classNo][pRaceInfo->eventNo][pRaceInfo->raceNo][TeamNo] = -2;
                    break;
                case 1:
                    gFrontEndVar.gameData.ContractsCompleted[pRaceInfo->classNo][pRaceInfo->eventNo][pRaceInfo->raceNo][TeamNo] = 0;
                    break;
                }
            }
        }

        RaceLogicProgress();
    }

    ScriptSetGameVar(SCRIPT_GAMEVAR_KILLSTOAWARDP1, pRaceLogic->killAwards[0]);
    ScriptSetGameVar(SCRIPT_GAMEVAR_KILLSTOAWARDP2, pRaceLogic->killAwards[1]);

    RaceLogicSetReturnMenu();

    if (bFakeGame) {
        FeckLibSwitchMenuTag(gFrontEndVar.returnMenu);
    } else {
        FeckLibSetStartMenu(gFrontEndVar.returnMenu);
        gFrontEndVar.bExit = true;
        RaceLogicExit();
    }
}

/*
================
RaceLogicAbortRacing

Ends a race before its time
================
*/
void RaceLogicAbortRacing(void)
{
    RaceLogicEndRacing(false);

    DebugPrintf(0xDFFFFFFF, "Race Aborted\n");

    FeckLibSetStartMenu(gFrontEndVar.returnMenu);

    RaceLogicExit();
}

/*
================
RaceLogicExit

Leaves the level
================
*/
void RaceLogicExit(void)
{
    TerminateExtraSystems();

    GameChangeState(GAME_STATE_LEVEL_TERM, __FILE__, 1765);

    SoundStopMusic(0);
}

/*
================
RaceLogicStartEvent

Starts a race of an event. Its event comes from the menus, the parameter isn't used
================
*/
void RaceLogicStartEvent(s32 numBikes, s32 numHuman, s32 currentClass, s32 currentEvent, s32 currentRace)
{
    sRaceInfo *pRaceInfo = &gGameVar.raceInfo;

    pRaceInfo->numHumanPlayers = numHuman;
    pRaceInfo->numTotalPlayers = numBikes;

    currentEvent = gScriptVar.pGameVarStruct->CurrentEvent;

    pRaceInfo->classNo = currentClass;
    pRaceInfo->eventNo = currentEvent;
    pRaceInfo->raceNo = currentRace;

    printf("\n\n******************************************\nSetting next race to %d at line %d in file %s\n", pRaceInfo->levelNo,
            1877, __FILE__);

    pRaceInfo->bAIPlayers = true;
    pRaceInfo->bGhostPlayers = false;
    pRaceInfo->bNoTurbo = false;

    pRaceInfo->bReplayAllowed = true;
    pRaceInfo->bRestartAllowed = true;

    gScriptVar.pGameVarStruct->Contract1Status = -1;
    gScriptVar.pGameVarStruct->Contract2Status = -1;
    gScriptVar.pGameVarStruct->Contract3Status = -1;
    gScriptVar.pGameVarStruct->Contract4Status = -1;
    gScriptVar.pGameVarStruct->Contract5Status = -1;
    gScriptVar.pGameVarStruct->Contract6Status = -1;
    gScriptVar.pGameVarStruct->Contract7Status = -1;
    gScriptVar.pGameVarStruct->Contract8Status = -1;

    gScriptVar.pGameVarStruct->EventPoints = 0;
    gScriptVar.pGameVarStruct->EventCredits = 0;

    {
        u16 *Points = gFrontEndVar.gameData.TotalEventPoints;
        u32 *Credits = gFrontEndVar.gameData.TotalEventCredits;
        int i;

        for (i = 0; i < 8; i++) {
            *Points++ = 0;
            *Credits++ = 0;
        }
    }

    GameChangeState(GAME_STATE_PRERACE_LOADINTRO, __FILE__, 1915);
    SoundStopMusic(1);
}

/*
================
RaceLogicStartup

Starts a race with these rules, without the menus
================
*/
void RaceLogicStartup(s32 numBikes, s32 numHuman, s32 levelNo, eRaceType raceType, eRaceSubType raceSubType, eXGRider rider, eXGTeam team,
        eXGClass speedClass, eWeather weather, s32 laps, bool portals, u32 criteriaTask, sCriteriaValues *pCriteriaValues)
{
    sRaceInfo *pRaceInfo = &gGameVar.raceInfo;
    s32 i;

    pRaceInfo->classNo = speedClass;
    pRaceInfo->eventNo = 0;
    pRaceInfo->raceNo = 0;

    pRaceInfo->levelNo = levelNo;
    pRaceInfo->raceType = raceType;
    pRaceInfo->raceSubType = raceSubType;
    pRaceInfo->numHumanPlayers = numHuman;
    pRaceInfo->numTotalPlayers = numBikes;
    pRaceInfo->numLaps = laps;
    pRaceInfo->bAIPlayers = true;
    pRaceInfo->bNoTurbo = false;
    pRaceInfo->bGhostPlayers = false;
    pRaceInfo->bReplayAllowed = true;
    pRaceInfo->bRestartAllowed = true;

    WeatherTypeSetup(numHuman, weather);

    FrontEndUseRes(1);
    FeckLibSetStartMenu(-1);
    gFrontEndVar.returnMenu = 19;

    for (i = 0; i < pRaceInfo->numHumanPlayers; i++) {
        PlayerCreateHumanPlayerTEMP(i, rider, team, "Nova");

        CycleCriteriaSet(i, criteriaTask, pCriteriaValues);
    }

    GameChangeState(GAME_STATE_PRERACE_LOADINTRO, __FILE__, 1984);
    SoundStopMusic(1);
}

/*
================
RaceLogicCheckEndCondition

Looks who has crossed the finishing line: the computer rides on for them. Ends the race when no player is left. Returns
whether it has
================
*/
s32 RaceLogicCheckEndCondition(void)
{
    s32 numCycles;
    s32 cycle;
    sCycle *pCycle;
    s32 humansStillRacing = 0;
    bool bRaceOver = false;

    if (gGameVar.gameState == GAME_STATE_ATTRACTMODE) {
        return 0;
    }

    if (gScriptVar.pGameVarStruct->GameSubState < 3) {
        numCycles = CycleGetNumCycles();

        for (cycle = 0; cycle < numCycles; cycle++) {
            pCycle = CycleGetCycle(cycle);

            if (pCycle->status.alive == CYCLE_ALIVE || pCycle->status.alive == CYCLE_DYING) {
                if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].lapNo > (s32) gGameVar.raceInfo.numLaps) {
                    if (pCycle->pPlayer->playerType != PLAYER_AI) {
                        pCycle->pPlayer->inputType = PLAYER_AI;
                        pCycle->pPlayer->playerType = PLAYER_AI;
                        pCycle->raceOverStatsOn = 1;
                        ReplaySaveResult(pCycle->cycleNo);    // the function takes no parameter
                        DebugPrintf(0x40000, "player %d over line, switching to AI\n", pCycle->cycleNo + 1);
                    } else {
                        if (gRaceOver && pCycle->raceOverStatsOn) {
                            s32 time;

                            time = gGameVar.gameTimeMS - gRaceOver;
                            if (time > 5000) {
                                pCycle->pPlayer->inputType = PLAYER_HUMAN;
                                pCycle->pPlayer->playerType = PLAYER_HUMAN;
                                pCycle->raceOverStatsOn = 0;
                                DebugPrintf(0x40000, "race over, player %d switching to HUMAN\n", pCycle->cycleNo + 1);
                            }
                        }
                    }
                } else {
                    if (pCycle->raceOverStatsOn) {
                        pCycle->pPlayer->inputType = PLAYER_HUMAN;
                        pCycle->pPlayer->playerType = PLAYER_HUMAN;
                        pCycle->raceOverStatsOn = 0;
                    }
                    if (pCycle->pPlayer->playerType == PLAYER_HUMAN && pCycle->pPlayer->inputType == PLAYER_HUMAN) {
                        humansStillRacing++;
                    }
                }
            }
        }

        if (TEST_EndRacing) {
            humansStillRacing = 0;
        }

        // the replay begins five seconds after the last player has finished
        if (humansStillRacing == 0) {
            s32 time;

            if (!gRaceOver) {
                gRaceOver = gGameVar.gameTimeMS;
            }
            time = gGameVar.gameTimeMS - gRaceOver;

            if (time > 5000) {
                gRaceOver = 0;
                ReplayBegin();
            }

            humansStillRacing = 1;
        }

        if (gReplayVar.replayStart) {
            ReplayBegin();
            gReplayVar.replayStart = 0;
        }

        if (gGameVar.raceInfo.raceType == RACE_TYPE_DEMO || gGameVar.raceInfo.raceType == RACE_TYPE_DEATHMATCH) {
            bRaceOver = InputPadIsAnyButtonHit(0);
        } else {
            bRaceOver = humansStillRacing < 1;
        }

        if (gGameVar.bIsReplay) {
            bRaceOver = false;
        }

        if (TEST_AbandonDemo) {
            bRaceOver = true;
            TEST_AbandonDemo = false;
        }

        if (bRaceOver) {
            RaceLogicSwitchToResults();
        }
    }

    return bRaceOver;
}

/*
================
RaceLogicSwitchToResults

Ends the race and shows the results
================
*/
void RaceLogicSwitchToResults(void)
{
    RaceLogicEndRacing(false);

    gScriptVar.pGameVarStruct->GameSubState = 3;
}

/*
================
RaceLogicSetupNextChampionshipRace

Takes the track and the laps of the next race from the table of the career
================
*/
void RaceLogicSetupNextChampionshipRace(void)
{
    int currentClass;
    int currentEvent;
    int currentRace;
    sRaceInfo *pRaceInfo = &gGameVar.raceInfo;

    currentRace = gScriptVar.pGameVarStruct->CurrentRace;
    currentEvent = gScriptVar.pGameVarStruct->CurrentEvent;
    currentClass = gScriptVar.pGameVarStruct->CurrentClass;

    pRaceInfo->levelNo = FEGetTrackNFO(currentClass, currentEvent, currentRace, NFO_TRACKNUM) + 1;

    pRaceInfo->numLaps = FEGetTrackNFO(currentClass, currentEvent, currentRace, NFO_NUMLAPS) + 1;

    printf("\n\n******************************************\nSetting next race to %d at line %d in file %s\n", pRaceInfo->levelNo,
            2201, __FILE__);
}

/*
================
RaceLogicGetFECriteria

Gives a bike the contract that is set in the menus. Returns the number of its text
================
*/
u32 RaceLogicGetFECriteria(int cycleNo)
{
    sCycle *pCycle;

    pCycle = &gCycleVar.cycle[cycleNo];

    GetContract(&gScriptVar.pGameVarStruct->RaceCriteria, (u32 *) &pCycle->criteria.info.value, &pCycle->criteria.info.task);

    pCycle->criteria.info.FEtask = cnstRaceTypeTranslation[gScriptVar.pGameVarStruct->RaceCriteria];
    pCycle->criteria.info.FEcomplete = 0;

    return gScriptVar.pGameVarStruct->RaceCriteria;
}

/*
================
RaceLogicGetFEWeather

The weather of the race that is set in the menus
================
*/
u32 RaceLogicGetFEWeather(void)
{
    int currentClass;
    int currentEvent;
    int currentRace;

    currentRace = gScriptVar.pGameVarStruct->CurrentRace;
    currentEvent = gScriptVar.pGameVarStruct->CurrentEvent;

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_ARCADE || gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        currentClass = gScriptVar.pGameVarStruct->ArcadeTier;
    } else {
        currentClass = gScriptVar.pGameVarStruct->CurrentClass;
    }

    return FEGetTrackNFO(currentClass, currentEvent, currentRace, NFO_WEATHER);
}

static char gEventPointsText[12] = "";
static char gEventContractCreditsText[8][12] = { "100", "200", "300", "400", "500", "600", "700", "800" };
static char gEventContractTotalCreditsText[12] = "1234567";

/*
================
ScriptFnRaceInfoUpdate

Fills the texts of the menu about the next race: weather, contract, points and credits
================
*/
u32 ScriptFnRaceInfoUpdate(sScriptParameters *pParams)
{
    int currentClass;
    int currentEvent;
    int currentRace;
    int i;
    int *pContractStatus = &gScriptVar.pGameVarStruct->Contract1Status;
    char **pCreditsTxt = (char **) &gScriptVar.pGameVarStruct->TxtPtr1;
    int TeamNo;
    sScriptGameVars *gVar = gScriptVar.pGameVarStruct;

    currentRace = gVar->CurrentRace;
    currentEvent = gVar->CurrentEvent;

    if (gVar->GameMode == RACE_TYPE_ARCADE || gVar->GameMode == RACE_TYPE_TIMETRIAL) {
        currentClass = gVar->ArcadeTier;
    } else {
        currentClass = gVar->CurrentClass;
    }

    TeamNo = gVar->PlayerTeam + 1;
    if (TeamNo < 0) {
        TeamNo = 0;
    }
    if (TeamNo > 9) {
        TeamNo = 0;
    }

    gVar->RaceWeather = FEGetTrackNFO(currentClass, currentEvent, currentRace, NFO_WEATHER);

    {
        int iCriteriaParm;
        int iFECriteria;
        int iTaskType;

        iTaskType = FEGetTrackNFO(currentClass, currentEvent, currentRace, TeamNo * 4 + NFO_TASK0_TYPE);
        iCriteriaParm = FEGetTrackNFO(currentClass, currentEvent, currentRace, TeamNo * 4 + NFO_TASK0_PARM);

        switch (iTaskType) {
        case 15:
            iFECriteria = iCriteriaParm + 1;
            break;
        case 7:
            iFECriteria = iCriteriaParm + 23;
            break;
        case 8:
            iFECriteria = iCriteriaParm + 46;
            break;
        case 1:
            iFECriteria = iCriteriaParm + 30;
            break;
        case 2:
            iFECriteria = iCriteriaParm + 31;
            break;
        case 3:
            iFECriteria = iCriteriaParm + 32;
            break;
        case 5:
            iFECriteria = iCriteriaParm + 41;
            break;
        case 6:
            iFECriteria = iCriteriaParm + 45;
            break;
        case 9:
            iFECriteria = iCriteriaParm + 54;
            break;
        case 10:
            iFECriteria = iCriteriaParm + 139;
            break;
        case 4:
        case 11:
            iFECriteria = iCriteriaParm + 33;
            break;
        case 13:
            iFECriteria = iCriteriaParm + 61;
            break;
        case 12:
        case 14:
            iFECriteria = iCriteriaParm + 68;
            break;
        case 0:
        default:
            iFECriteria = 0;
            break;
        }

        gVar->RaceCriteria = iFECriteria;
    }

    sprintf(gEventPointsText, "%d", gVar->EventPoints);
    gVar->TxtPtr0 = (int) gEventPointsText;

    for (i = 0; i < 8; i++) {
        int iReward;

        switch (*pContractStatus++) {
        case 1:
            iReward = FEGetTrackNFO(currentClass, currentEvent, i, TeamNo * 4 + NFO_TASK0_REWARD);

            *pCreditsTxt++ = gEventContractCreditsText[i];
            sprintf(gEventContractCreditsText[i], "%d", iReward * 1000);
            break;
        case 0:
            *pCreditsTxt++ = gEventContractCreditsText[i];
            sprintf(gEventContractCreditsText[i], "0");
            break;
        default:
            *pCreditsTxt++ = gEventContractCreditsText[i];
            sprintf(gEventContractCreditsText[i], " ");
            break;
        }
    }

    sprintf(gEventContractTotalCreditsText, "%d", gVar->PlayerCredits);
    gVar->TxtPtr9 = (int) gEventContractTotalCreditsText;

    gVar->SavePoint = 1;

    return 0;
}

/*
================
ScriptFnContractStatus

The state of the race's contract: 1 if it is completed, -2 if it can't be tried again
================
*/
u32 ScriptFnContractStatus(sScriptParameters *pParams)
{
    sScriptGameVars *gVar = gScriptVar.pGameVarStruct;
    int Team;
    u32 Target;
    u32 GameContract;

    Team = gVar->PlayerTeam + 1;
    if (Team < 0) {
        Team = 0;
    }
    if (Team > 9) {
        Team = 0;
    }

    GetContract(&gVar->RaceCriteria, &Target, &GameContract);

    return gFrontEndVar.gameData.ContractsCompleted[gVar->CurrentClass][gVar->CurrentEvent][gVar->CurrentRace][Team];
}

/*
================
GetContract

The contract of the race for the player's team: the number of its text, its parameter and its task
================
*/
void GetContract(int *FEContract, u32 *Parm, u32 *GameContract)
{
    sScriptGameVars *gVar = gScriptVar.pGameVarStruct;
    int Team;
    int currentClass = gVar->CurrentClass;
    int currentEvent = gVar->CurrentEvent;
    int currentRace = gVar->CurrentRace;
    int iCriteriaType;
    int iTaskType;
    int Rider = gVar->CharacterSelected;
    int tParmTeam;
    int tParmChar;

    // the other functions take PlayerTeam + 1
    Team = gVar->PlayerTeam;
    if (Team < 0) {
        Team = 0;
    }
    if (Team > 9) {
        Team = 0;
    }

    iTaskType = FEGetTrackNFO(currentClass, currentEvent, currentRace, Team * 4 + NFO_TASK0_TYPE);
    tParmTeam = FEGetTrackNFO(currentClass, currentEvent, currentRace, Team * 4 + NFO_TASK0_PARM);
    tParmChar = FEGetTrackNFO(currentClass, currentEvent, currentRace, Rider * 4 + NFO_TASK0_PARM);

    iCriteriaType = cnstRaceTypeTranslation[iTaskType];

    switch (iCriteriaType) {
    case CRITERIA_PLACE:
        *FEContract = tParmTeam;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam - 1;
        break;
    case CRITERIA_BEAT_TEAM:
        *FEContract = tParmTeam + 23;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_BEST_LAP:
        *FEContract = 30;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_BEST_RACE:
        *FEContract = 31;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_JUMP:
        *FEContract = tParmTeam + 32;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_KILLS:
        *FEContract = tParmTeam + 33;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_SPEED:
        *FEContract = tParmTeam + 41;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_FINISH:
        *FEContract = tParmTeam + 45;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_DESTROY_TEAM:
        *FEContract = tParmTeam + 54;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_DESTROY_RIDERS:
        *FEContract = tParmTeam + 32;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_DESTROY_OBJECTS:
        *FEContract = tParmTeam + 68;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_DESTROY_ADVERTS:
        *FEContract = tParmTeam + 61;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_UNUSED:
        *FEContract = tParmTeam + 68;
        *GameContract = iCriteriaType;
        *Parm = tParmTeam;
        break;
    case CRITERIA_BEAT_RIDER:
        *FEContract = tParmChar + 46;
        *GameContract = iCriteriaType;
        *Parm = tParmChar;
        break;
    case CRITERIA_DESTROY_RIDER:
        *FEContract = tParmChar + 139;
        *GameContract = iCriteriaType;
        *Parm = tParmChar;
        break;
    case 0x0:
    default:
        *FEContract = 0;
        *GameContract = 0;
        *Parm = 0;
        break;
    }
}

/*
================
ScriptFnFillPointsText9

Puts the player's points into the menu
================
*/
u32 ScriptFnFillPointsText9(sScriptParameters *pParams)
{
    sprintf(gEventContractTotalCreditsText, "%d", gScriptVar.pGameVarStruct->PlayerPoints);
    gScriptVar.pGameVarStruct->TxtPtr9 = (int) gEventContractTotalCreditsText;

    return 1;
}

/*
================
ScriptFntest

Does nothing
================
*/
u32 ScriptFntest(sScriptParameters *pParams)
{
    return 1;
}

/*
================
ScriptFnNextArcadeTrack

The next track that is open
================
*/
u32 ScriptFnNextArcadeTrack(sScriptParameters *pParams)
{
    int i = 0;
    int track;

    track = gScriptVar.pGameVarStruct->ArcadeTrack;

    // two entries for each track, day and night
    do {
        i++;

        track = (track & 0xFE) + 2;
        if (track >= 28) {
            track = 0;
        }
    } while (!gFrontEndVar.gameData.OpenedArcadeTracks[track] && i < 28);

    return track;
}

/*
================
ScriptFnPrevArcadeTrack

The previous track that is open
================
*/
u32 ScriptFnPrevArcadeTrack(sScriptParameters *pParams)
{
    int i = 0;
    int track;

    track = gScriptVar.pGameVarStruct->ArcadeTrack;

    do {
        i++;

        track = (track & 0xFE) - 2;
        if (track < 0) {
            track += 28;
        }
    } while (!gFrontEndVar.gameData.OpenedArcadeTracks[track] && i < 28);

    return track;
}

u16 gAgility = 4;
u16 gWeight = 3;
u16 gBalance = 5;

/*
================
RlSetAttributes

Lights the boxes that show the attributes of the rider
================
*/
void RlSetAttributes(sFeckObjectLayer *pLayer)
{
    sFeckObject *pObject = pLayer->pObjectLst;

    while (pObject) {
        if (strncmp(pObject->name, "agility_1", 9) == 0) {
            if (gAgility >= 1) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "agility_2", 9) == 0) {
            if (gAgility >= 2) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "agility_3", 9) == 0) {
            if (gAgility >= 3) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "agility_4", 9) == 0) {
            if (gAgility >= 4) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "agility_5", 9) == 0) {
            if (gAgility >= 5) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "agility_6", 9) == 0) {
            if (gAgility >= 6) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "weight_1", 8) == 0) {
            if (gWeight >= 1) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "weight_2", 8) == 0) {
            if (gWeight >= 2) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "weight_3", 8) == 0) {
            if (gWeight >= 3) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "weight_4", 8) == 0) {
            if (gWeight >= 4) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "weight_5", 8) == 0) {
            if (gWeight >= 5) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "weight_6", 8) == 0) {
            if (gWeight >= 6) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "balance_1", 9) == 0) {
            if (gBalance >= 1) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "balance_2", 9) == 0) {
            if (gBalance >= 2) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "balance_3", 9) == 0) {
            if (gBalance >= 3) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "balance_4", 9) == 0) {
            if (gBalance >= 4) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "balance_5", 9) == 0) {
            if (gBalance >= 5) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "balance_6", 9) == 0) {
            if (gBalance >= 6) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }

        pObject = pObject->pNext;
    }
}

u16 gRegeneration = 4;
u16 gHandling = 3;
u16 gSpeed = 5;
u16 gAcceleration = 5;
u16 gShielding = 5;

/*
================
RlSetBikeAttributes

Lights the boxes that show the attributes of the bikes. The names of the second player's begin with 2
================
*/
void RlSetBikeAttributes(sFeckObjectLayer *pLayer)
{
    sFeckObject *pObject;
    int Bike;
    int Bike2;
    int currentClass;

    Bike = gMultiPlayerBikes[0];
    Bike2 = gMultiPlayerBikes[1];

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_ARCADE || gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        currentClass = gScriptVar.pGameVarStruct->ArcadeTier;
        if (gScriptVar.pGameVarStruct->NumPlayers < 2) {
            Bike = gScriptVar.pGameVarStruct->PlayerTeam + 1;
        }
    } else {
        currentClass = gScriptVar.pGameVarStruct->CurrentClass;
        Bike = gScriptVar.pGameVarStruct->PlayerTeam;
    }

    gRegeneration = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike].regeneration;
    gHandling = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike].handling;
    gSpeed = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike].speed;
    gAcceleration = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike].acceleration;
    gShielding = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike].shielding;

    pObject = pLayer->pObjectLst;
    while (pObject) {
        if (strncmp(pObject->name, "regeneration_", 13) == 0) {
            int regen = pObject->name[13] - '1';

            if (regen < gRegeneration) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "handling_", 9) == 0) {
            int handling = pObject->name[9] - '1';

            if (handling < gHandling) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "speed_", 6) == 0) {
            int speed = pObject->name[6] - '1';

            if (speed < gSpeed) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "acceleration_", 13) == 0) {
            int acceleration = pObject->name[13] - '1';

            if (acceleration < gAcceleration) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "shielding_", 10) == 0) {
            int shielding = pObject->name[10] - '1';

            if (shielding < gShielding) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }

        // the second player's bike
        if (strncmp(pObject->name, "2regeneration_", 14) == 0) {
            int regen = pObject->name[14] - '1';

            if (regen < gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike2].regeneration) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "2handling_", 10) == 0) {
            int handling = pObject->name[10] - '1';

            if (handling < gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike2].handling) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "2speed_", 7) == 0) {
            int speed = pObject->name[7] - '1';

            if (speed < gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike2].speed) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "2acceleration_", 14) == 0) {
            int acceleration = pObject->name[14] - '1';

            if (acceleration < gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike2].acceleration) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }
        if (strncmp(pObject->name, "2shielding_", 11) == 0) {
            int shielding = pObject->name[11] - '1';

            if (shielding < gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Bike2].shielding) {
                pObject->state = 1.0f;
            } else {
                pObject->state = 0.0f;
            }
        }

        pObject = pObject->pNext;
    }
}

u16 gDefaultCharacterStats[8][3] = {
    { 5, 2, 2 }, { 2, 5, 4 }, { 3, 3, 4 }, { 2, 6, 5 }, { 4, 3, 3 }, { 5, 3, 2 }, { 1, 6, 6 }, { 5, 1, 3 }
};
u16 gDefaultBikeStats[8][5] = {
    { 5, 2, 2, 5, 1 }, { 2, 5, 4, 4, 2 }, { 3, 3, 4, 3, 3 }, { 2, 6, 5, 2, 4 },
    { 4, 3, 3, 1, 5 }, { 5, 3, 2, 0, 4 }, { 1, 6, 6, 1, 3 }, { 5, 1, 3, 2, 3 }
};

/*
================
ScriptFnDisplayStats

Shows the attributes of the rider and the bike in the menu
================
*/
void ScriptFnDisplayStats(sScriptParameters *pParams)
{
    sFeckObject *pLayer;
    u16 Player;
    int currentClass;

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_ARCADE || gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        currentClass = gScriptVar.pGameVarStruct->ArcadeTier;
    } else {
        currentClass = gScriptVar.pGameVarStruct->CurrentClass;
        Player = gScriptVar.pGameVarStruct->CharacterSelected;
    }

    pLayer = gFeckLibVar.pCurrentMenu->pLayerLst;
    while (pLayer) {
        if (strncmp(pLayer->name, "icons [30]", 10) == 0 || strncmp(pLayer->name, "on/off atributes", 16) == 0) {
            sFeckObjectLayer *pObjLayer;

            if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_CAREER) {
                if (currentClass == 0) {
                    gScriptVar.pGameVarStruct->PlayerAgility = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].agility;
                    gScriptVar.pGameVarStruct->PlayerWeight = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].weight;
                    gScriptVar.pGameVarStruct->PlayerBalance = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].balance;
                }

                gAgility = gScriptVar.pGameVarStruct->PlayerAgility;
                gWeight = gScriptVar.pGameVarStruct->PlayerWeight;
                gBalance = gScriptVar.pGameVarStruct->PlayerBalance;
            } else {
                Player = gScriptVar.pGameVarStruct->CharacterSelected;

                gScriptVar.pGameVarStruct->PlayerAgility = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].agility;
                gScriptVar.pGameVarStruct->PlayerWeight = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].weight;
                gScriptVar.pGameVarStruct->PlayerBalance = gGameVar.pCoreRes->pPhysMods->pCharMod[Player].balance;

                gAgility = gScriptVar.pGameVarStruct->PlayerAgility;
                gWeight = gScriptVar.pGameVarStruct->PlayerWeight;
                gBalance = gScriptVar.pGameVarStruct->PlayerBalance;
            }

            pObjLayer = (sFeckObjectLayer *) FeckLibGetObjectTag(gFeckLibVar.pCurrentMenu->pLayerLst, pLayer->tag);
            RlSetAttributes(pObjLayer);

            Player = gScriptVar.pGameVarStruct->PlayerTeam + 1;

            gRegeneration = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].regeneration;
            gHandling = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].handling;
            gSpeed = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].speed;
            gAcceleration = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].acceleration;
            gShielding = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].shielding;

            pObjLayer = (sFeckObjectLayer *) FeckLibGetObjectTag(gFeckLibVar.pCurrentMenu->pLayerLst, pLayer->tag);
            RlSetBikeAttributes(pObjLayer);
        }

        if (strncmp(pLayer->name, "attribute boxes on/off", 22) == 0) {
            sFeckObjectLayer *pObjLayer;

            Player = gScriptVar.pGameVarStruct->CharacterSelected;
            gAgility = gScriptVar.pGameVarStruct->PlayerAgility;
            gWeight = gScriptVar.pGameVarStruct->PlayerWeight;
            gBalance = gScriptVar.pGameVarStruct->PlayerBalance;

            pObjLayer = (sFeckObjectLayer *) FeckLibGetObjectTag(gFeckLibVar.pCurrentMenu->pLayerLst, pLayer->tag);
            RlSetAttributes(pObjLayer);
        }

        if (strncmp(pLayer->name, "player4", 7) == 0) {
            sFeckObjectLayer *pObjLayer;

            Player = gScriptVar.pGameVarStruct->DemoBikeNum;

            gRegeneration = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].regeneration;
            gHandling = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].handling;
            gSpeed = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].speed;
            gAcceleration = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].acceleration;
            gShielding = gGameVar.pCoreRes->pPhysMods->pTeamMod[currentClass][Player].shielding;

            pObjLayer = (sFeckObjectLayer *) FeckLibGetObjectTag(gFeckLibVar.pCurrentMenu->pLayerLst, pLayer->tag);
            RlSetBikeAttributes(pObjLayer);
        }

        pLayer = pLayer->pNext;
    }
}

/*
================
UnlockEventsInClass

Opens the events up to those of a class
================
*/
void UnlockEventsInClass(int Class)
{
    switch (Class) {
    case 1:
        gScriptVar.pGameVarStruct->UnlockedEvent = 9;
        break;
    case 2:
        gScriptVar.pGameVarStruct->UnlockedEvent = 15;
        break;
    case 3:
        gScriptVar.pGameVarStruct->UnlockedEvent = 20;
        break;
    case 4:
        gScriptVar.pGameVarStruct->UnlockedEvent = 22;
        break;
    }
}

/*
================
RaceLogic_CalculateCurrentPoints

Adds up the best points of all classes, and the best credits of the current one
================
*/
void RaceLogic_CalculateCurrentPoints(void)
{
    int i;
    int j;

    gScriptVar.pGameVarStruct->PlayerPoints = 0;
    gScriptVar.pGameVarStruct->PlayerCredits = 0;
    for (j = 0; j < 5; j++) {
        for (i = 0; i < 30; i++) {
            gScriptVar.pGameVarStruct->PlayerPoints += gFrontEndVar.gameData.HighestEventScores[j][i];
            if (j == gScriptVar.pGameVarStruct->CurrentClass) {
                gScriptVar.pGameVarStruct->PlayerCredits += gFrontEndVar.gameData.HighestEventCredits[j][i];
            }
        }
    }
}
