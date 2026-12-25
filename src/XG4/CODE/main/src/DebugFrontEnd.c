// DebugFrontEnd.c -- the debug front end: a list of settings to change before and during a race

#include "common.h"
#include "input/inc/Input.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/plane.h"
#include "xg4camera.h"
#include "utility.h"
#include "xai.h"

u32 gPooNumPlayers = 1;
u32 gPooNumTotalPlayers = 8;
u32 gPooNumLaps = 3;
// pValue is the variable that an item changes. 0xFFFFFFFE stands for the item's own value, shown as one of its texts, and 0xFFFFFFFF for the same,
// shown as a number. inMenu has a bit for each menu in which it stands
sDebugMenuItem gDebugFrontEndData[] = {
    {
        "Menu Select", -1, 1, 1, 4, (void *) 0xFFFFFFFE, false, DebugFrontEnd_SetMode,
        { "Startup", "Front End", "Race Menu", "Engine Editor" }
    },
    {
        "Character", 1, 0, 0, 7, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Team,
        { "Diva", "Mark IV", "Gekko", "Jakar", "Inferno", "Romulus", "Katerina", "Jesuit" }
    },
    {
        "Team", 1, 0, 0, 8, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Team,
        {
            "Independent", "Terranova", "Vixen", "Palus", "Starcom", "Talon", "Manta", "Scarecrow",
            "Templar Racing"
        }
    },
    {
        "Class", 1, 0, 0, 4, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Class,
        { "Qualify", "Class 4", "Class 3", "Class 2", "Global" }
    },
    { "Time", 1, 0, 0, 1, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Time, { "Day", "Night" } },
    {
        "Weather", 1, 0, 0, 8, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Weather,
        { "Off", "Clear", "Dusk", "Rain", "Snow", "Dust", "Rain Light", "Snow Light", "Dust Light" }
    },
    { "Num Laps", 1, 3, 1, 20, &gPooNumLaps, false, DebugFrontEnd_NumLaps, { NULL } },
    {
        "Race Type", 1, 0, 0, 4, (void *) 0xFFFFFFFE, false, DebugFrontEnd_RaceType,
        { "Normal", "Warmonger", "Peacekeeper", "Boost", "No Turbo" }
    },
    { "Portals", 1, 1, 0, 1, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Portals, { "Off", "On" } },
    { "Num Human Players", 1, 1, 0, 4, &gPooNumPlayers, false, DebugFrontEnd_NumHumanPlayers, { NULL } },
    { "Num Total Players", 1, 8, 1, 16, &gPooNumTotalPlayers, false, DebugFrontEnd_NumTotalPlayers, { NULL } },
    {
        "Criteria", 1, 0, 0, 22, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Criteria,
        {
            "None", "Race Position 1st", "Race Position 3rd", "Race Position 5th", "Beat Terranova Team",
            "Beat Palus Team", "Beat Talon Team", "Beat Scarecrow Team", "Best Lap", "Best Race Time",
            "Beat World Record", "Destroy Terranova Team", "Destroy Palus Team", "Destroy Talon Team",
            "Destroy Scarecrow Team", "Destroy Gekko Rider", "Destroy Diva Rider", "Destroy Romulus Rider",
            "Destroy Jesuit Rider", "Destroy 2 Riders", "Destroy 4 Riders", "Destroy 6 Riders", "Destroy 8 Riders"
        }
    },
    {
        "Level", 1, 2, 0, 15, (void *) 0xFFFFFFFE, false, DebugFrontEnd_Start,
        {
            "1  Scavenger A", "3  Scavenger B", "5  Vostok A", "7  Vostok B", "9  Aerodrome A", "11 Aerodrome B",
            "13 Space A", "15 Space B", "17 Ocean A", "19 Ocean B", "21 Factory A", "23 Factory B", "25 Mars A",
            "27 Mars B", "29 Destroyed City A", "31 Destroyed City B"
        }
    },
    { "Restart", 4, 0, 0, 0, NULL, false, DebugFrontEnd_Restart, { NULL } },
    { "Exit Front End", 2, 0, 0, 1, &gFrontEndVar.bExit, false, NULL, { NULL } },
    { "Current Menu", 2, 0, 0, 83, &gFeckLibVar.currentMenu, false, DebugFrontEnd_SetCurrentMenu, { NULL } },
    { "Start Menu Idx", 2, -1, -1, 83, &gFeckLibVar.startMenuIdx, false, NULL, { NULL } },
    { "Reload FE", 2, 0, 0, 3, (void *) 0xFFFFFFFF, false, DebugFrontEnd_RestartFE, { NULL } },
    { "Menu Frac", 2, 0, 0, 99999, &gFeckLibVar.menuFrac, true, NULL, { NULL } },
    { "Option Frac", 2, 0, 0, 99999, &gFeckLibVar.optionFrac, true, NULL, { NULL } },
    { "Link Mode", 2, 0, 0, 7, &gFeckLibInputVar.linkMode, false, NULL, { NULL } },
    { "Resume", -1, 0, 0, 0, NULL, false, DebugFrontEnd_Resume, { NULL } },
    { "Replay", 4, 0, 0, 0, NULL, false, DebugFrontEnd_Replay, { NULL } },
    { "Exit", 4, 0, 0, 0, NULL, false, DebugFrontEnd_ExitRace, { NULL } },
    { NULL, 0, 0, 0, 0, NULL, false, NULL, { NULL } }
};
sDebugFrontEndClass gDebugFrontEndVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
DebugFrontEnd_RestartFE

Loads another front end
================
*/
void DebugFrontEnd_RestartFE(f32 value)
{
    u32 val = value;

    if (val < gFrontEndVar.pFeckDataDat->frontEndCount) {
        FrontEndUseRes(val);
    }

    if (gGameVar.gameState == GAME_STATE_DEBUG_FRONTEND) {
        GameChangeState(GAME_STATE_FRONTEND, __FILE__, 345);
    } else {
        gFrontEndVar.bReload = true;
        DebugFrontEnd_Resume(0.0f);
    }
}

/*
================
DebugFrontEnd_Restart

Starts the race again
================
*/
void DebugFrontEnd_Restart(f32 value)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;

    DebugPrintf(0xDFFFFFFF, "Debug Menu: Restart Game\n");
    ReplayReset(1);
    GameChangeState(GAME_STATE_RACERESTART, __FILE__, 363);

    pG->bMenuActive = false;
    gGameVar.bRacePaused = false;
}

/*
================
DebugFrontEnd_EndSession

Leaves the race for menu 35
================
*/
void DebugFrontEnd_EndSession(f32 value)
{
    DebugPrintf(0xDFFFFFFF, "Demo Pause: End Session\n");
    GameChangeState(GAME_STATE_LEVEL_TERM, __FILE__, 373);

    SoundStopMusic(false);
    XClear(3);
    XSwapBuffers();
    XClear(3);
    XSwapBuffers();

    FeckLibSetStartMenu(35);
}

/*
================
DebugFrontEnd_ExitRace

Leaves the race
================
*/
void DebugFrontEnd_ExitRace(f32 value)
{
    DebugPrintf(0xDFFFFFFF, "Demo Pause: Exit Game\n");
    GameChangeState(GAME_STATE_LEVEL_TERM, __FILE__, 387);

    SoundStopMusic(false);
    XClear(3);
    XSwapBuffers();
    XClear(3);
    XSwapBuffers();

    FeckLibSetStartMenu(-1);
}

/*
================
DebugFrontEnd_SetCurrentMenu

Goes to a menu of the front end
================
*/
void DebugFrontEnd_SetCurrentMenu(f32 value)
{
    u32 menuIdx = value;

    if (gFeckLibResVar.pFeckProject && value >= 0.0f && gFeckLibResVar.pFeckProject->numMenus >= value) {
        FeckLibSwitchMenuTag(menuIdx);
    }
}

/*
================
DebugFrontEnd_NumHumanPlayers

Sets the number of players
================
*/
void DebugFrontEnd_NumHumanPlayers(f32 value)
{
    gPooNumPlayers = value;
}

/*
================
DebugFrontEnd_NumTotalPlayers

Does nothing: the menu sets gPooNumTotalPlayers itself
================
*/
void DebugFrontEnd_NumTotalPlayers(f32 value)
{
}

/*
================
DebugFrontEnd_NumLaps

Sets the number of laps
================
*/
void DebugFrontEnd_NumLaps(f32 value)
{
    gPooNumLaps = value;
}

/*
================
DebugFrontEnd_Time

Does nothing: DebugFrontEnd_Start reads the item
================
*/
void DebugFrontEnd_Time(f32 value)
{
}

/*
================
DebugFrontEnd_Class

Does nothing
================
*/
void DebugFrontEnd_Class(f32 value)
{
}

/*
================
DebugFrontEnd_Team

Does nothing
================
*/
void DebugFrontEnd_Team(f32 value)
{
}

/*
================
DebugFrontEnd_Weather

Does nothing
================
*/
void DebugFrontEnd_Weather(f32 value)
{
}

/*
================
DebugFrontEnd_RaceType

Does nothing
================
*/
void DebugFrontEnd_RaceType(f32 value)
{
}

/*
================
DebugFrontEnd_Portals

Does nothing
================
*/
void DebugFrontEnd_Portals(f32 value)
{
}

/*
================
DebugFrontEnd_Criteria

Does nothing
================
*/
void DebugFrontEnd_Criteria(f32 value)
{
}

/*
================
DebugFrontEnd_EngineEditorMenuToModel

Does nothing in the release
================
*/
void DebugFrontEnd_EngineEditorMenuToModel(void)
{
}

/*
================
DebugFrontEnd_EngineEditorModelTomenu

Does nothing in the release
================
*/
void DebugFrontEnd_EngineEditorModelTomenu(void)
{
}

/*
================
DebugFrontEnd_EngineEditorUpdate

Does nothing in the release
================
*/
void DebugFrontEnd_EngineEditorUpdate(f32 value)
{
}

/*
================
DebugFrontEnd_EngineEditorKillMusic

Turns the music off
================
*/
void DebugFrontEnd_EngineEditorKillMusic(f32 value)
{
    gScriptVar.pGameVarStruct->MusicVolTemp = 0.0f;
    SndSetGroupVol(0, 0);
}

/*
================
DebugFrontEnd_EngineEditorUpdateLayerNum

Does nothing in the release
================
*/
void DebugFrontEnd_EngineEditorUpdateLayerNum(f32 value)
{
    DebugFrontEnd_EngineEditorModelTomenu();
}

/*
================
DebugFrontEnd_EngineEditorSave

Does nothing in the release
================
*/
void DebugFrontEnd_EngineEditorSave(f32 value)
{
}

/*
================
DebugFrontEnd_EngineEditorLoad

Does nothing in the release
================
*/
void DebugFrontEnd_EngineEditorLoad(f32 value)
{
}

/*
================
DebugFrontEnd_Start

Starts a race on a level with the settings of the menu, or the front end with -1
================
*/
void DebugFrontEnd_Start(f32 level)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;
    s32 numBikes;
    s32 numHuman;
    s32 levelNo;
    s32 criteria;
    eRaceSubType raceSubType;
    eXGRider rider;
    eXGTeam team;
    eXGClass speedClass;
    eWeather weather;
    s32 laps;
    bool portals;
    u32 criteriaTask;
    sCriteriaValues criteriaValue;

    if (gGameVar.gameState == GAME_STATE_RACE) {
        gGameVar.bRacePaused = false;
    }

    if ((int) level == -1) {
        GameChangeState(GAME_STATE_FRONTEND, __FILE__, 630);
    } else {
        numBikes = gPooNumTotalPlayers;
        numHuman = gPooNumPlayers;
        levelNo = (int) level * 2 + DebugFrontEndGetValue(1, "Time") + 1;

        switch (DebugFrontEndGetValue(1, "Race Type")) {
        case 0:
            raceSubType = CAREER_RACE_NORMAL;
            break;

        case 1:
            raceSubType = CAREER_RACE_WARMONGER;
            break;

        case 2:
            raceSubType = CAREER_RACE_NO_WEAPON;
            break;

        case 3:
            raceSubType = CAREER_RACE_BOOST;
            break;

        case 4:
            raceSubType = CAREER_RACE_NOTURBO;
            break;
        }

        rider = DebugFrontEndGetValue(1, "Character");
        team = DebugFrontEndGetValue(1, "Team");
        speedClass = DebugFrontEndGetValue(1, "Class");
        weather = DebugFrontEndGetValue(1, "Weather");
        DebugFrontEndGetValue(1, "Num Laps");    // the menu writes this one to gPooNumLaps itself
        portals = DebugFrontEndGetValue(1, "Portals");
        criteria = DebugFrontEndGetValue(1, "Criteria");
        laps = gPooNumLaps;

        switch (criteria) {
        case 0:    // None
            criteriaTask = 0;
            criteriaValue.target.U32 = 0;
            criteriaValue.current.U32 = 0;
            break;

        case 1:    // Race Position 1st
            criteriaTask = CRITERIA_PLACE;
            criteriaValue.target.U32 = 1;
            criteriaValue.current.U32 = 0;
            break;

        case 2:    // Race Position 3rd
            criteriaTask = CRITERIA_PLACE;
            criteriaValue.target.U32 = 3;
            criteriaValue.current.U32 = 0;
            break;

        case 3:    // Race Position 5th
            criteriaTask = CRITERIA_PLACE;
            criteriaValue.target.U32 = 5;
            criteriaValue.current.U32 = 0;
            break;

        case 4:    // Beat Terranova Team
            criteriaTask = CRITERIA_BEAT_TEAM;
            criteriaValue.target.U32 = XG_TEAM_TERRANOVA;
            criteriaValue.current.U32 = XG_TEAM_TERRANOVA;
            break;

        case 5:    // Beat Palus Team
            criteriaTask = CRITERIA_BEAT_TEAM;
            criteriaValue.target.U32 = XG_TEAM_PALUS;
            criteriaValue.current.U32 = XG_TEAM_PALUS;
            break;

        case 6:    // Beat Talon Team
            criteriaTask = CRITERIA_BEAT_TEAM;
            criteriaValue.target.U32 = XG_TEAM_TALON;
            criteriaValue.current.U32 = XG_TEAM_TALON;
            break;

        case 7:    // Beat Scarecrow Team
            criteriaTask = CRITERIA_BEAT_TEAM;
            criteriaValue.target.U32 = XG_TEAM_SCARECROW;
            criteriaValue.current.U32 = XG_TEAM_SCARECROW;
            break;

        case 8:    // Best Lap
            criteriaTask = CRITERIA_BEST_LAP;
            criteriaValue.target.U32 = 158000;
            criteriaValue.current.U32 = 0;
            break;

        case 9:    // Best Race Time
            criteriaTask = CRITERIA_BEST_RACE;
            criteriaValue.target.U32 = 398000;
            criteriaValue.current.U32 = 0;
            break;

        case 10:    // Beat World Record
            criteriaTask = CRITERIA_JUMP;
            criteriaValue.target.U32 = 0;
            criteriaValue.current.U32 = 0;
            break;

        case 11:    // Destroy Terranova Team
            criteriaTask = CRITERIA_DESTROY_TEAM;
            criteriaValue.target.U32 = XG_TEAM_TERRANOVA;
            criteriaValue.current.U32 = 0;
            break;

        case 12:    // Destroy Palus Team
            criteriaTask = CRITERIA_DESTROY_TEAM;
            criteriaValue.target.U32 = XG_TEAM_PALUS;
            criteriaValue.current.U32 = 0;
            break;

        case 13:    // Destroy Talon Team
            criteriaTask = CRITERIA_DESTROY_TEAM;
            criteriaValue.target.U32 = XG_TEAM_TALON;
            criteriaValue.current.U32 = 0;
            break;

        case 14:    // Destroy Scarecrow Team
            criteriaTask = CRITERIA_DESTROY_TEAM;
            criteriaValue.target.U32 = XG_TEAM_SCARECROW;
            criteriaValue.current.U32 = 0;
            break;

        case 15:    // Destroy Gekko Rider
            criteriaTask = CRITERIA_DESTROY_RIDER;
            criteriaValue.target.U32 = RIDER_GEKKO;
            criteriaValue.current.U32 = 0;
            break;

        case 16:    // Destroy Diva Rider
            criteriaTask = CRITERIA_DESTROY_RIDER;
            criteriaValue.target.U32 = RIDER_DIVA;
            criteriaValue.current.U32 = 0;
            break;

        case 17:    // Destroy Romulus Rider
            criteriaTask = CRITERIA_DESTROY_RIDER;
            criteriaValue.target.U32 = RIDER_ROMULUS;
            criteriaValue.current.U32 = 0;
            break;

        case 18:    // Destroy Jesuit Rider
            criteriaTask = CRITERIA_DESTROY_RIDER;
            criteriaValue.target.U32 = RIDER_JESUIT;
            criteriaValue.current.U32 = 0;
            break;

        case 19:    // Destroy 2 Riders
            criteriaTask = CRITERIA_DESTROY_RIDERS;
            criteriaValue.target.U32 = 2;
            criteriaValue.current.U32 = 0;
            break;

        case 20:    // Destroy 4 Riders
            criteriaTask = CRITERIA_DESTROY_RIDERS;
            criteriaValue.target.U32 = 4;
            criteriaValue.current.U32 = 0;
            break;

        case 21:    // Destroy 6 Riders
            criteriaTask = CRITERIA_DESTROY_RIDERS;
            criteriaValue.target.U32 = 6;
            criteriaValue.current.U32 = 0;
            break;

        case 22:    // Destroy 8 Riders
            criteriaTask = CRITERIA_DESTROY_RIDERS;
            criteriaValue.target.U32 = 8;
            criteriaValue.current.U32 = 0;
            break;
        }

        RaceLogicStartup(numBikes, numHuman, levelNo, RACE_TYPE_ARCADE, raceSubType, rider, team, speedClass, weather, laps, portals,
                criteriaTask, &criteriaValue);
    }

    pG->bMenuActive = false;

    FeckLibSetStartMenu(-1);
}

/*
================
DebugFrontEnd_Resume

Goes on with the race
================
*/
void DebugFrontEnd_Resume(f32 unused)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;

    pG->bMenuActive = false;

    gGameVar.bRacePaused = false;
}

/*
================
DebugFrontEnd_Replay

Shows the race again
================
*/
void DebugFrontEnd_Replay(f32 unused)
{
    ControlsLevelInit(true);
    DebugFrontEnd_Restart(0.0f);
}

/*
================
DebugFrontEnd_SetMode

Goes to one of the four menus, and counts its items
================
*/
void DebugFrontEnd_SetMode(f32 mode)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;

    pG->menuMode = 1 << ((int) mode - 1);

    strcpy(pG->menuModeTitle, "> ");
    strcat(pG->menuModeTitle, gDebugFrontEndData[0].pValueStrings[(int) mode - 1]);
    strcat(pG->menuModeTitle, " >");

    pG->numActiveOptions = 0;
    pG->totalOptions = 0;
    pG->option = -1;

    gDebugFrontEndData[0].value = (int) mode;

    while (gDebugFrontEndData[pG->totalOptions].pString) {
        if (gDebugFrontEndData[pG->totalOptions].inMenu & pG->menuMode) {
            if (pG->option < 0) {
                pG->option = pG->totalOptions;
            }
            pG->numActiveOptions++;
        }

        pG->totalOptions++;
    }
}

/*
================
DebugFrontEndInit

Prepares the menus
================
*/
void DebugFrontEndInit(void)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;

    pG->bInitialised = true;
    pG->bMenuActive = false;
    pG->increment = 1;

    pG->menuMode = 1;
    pG->option = 0;
    pG->totalOptions = 0;
    pG->numActiveOptions = 0;

    pG->spr.r = 0;
    pG->spr.g = 0;
    pG->spr.b = 70;
    pG->spr.a = 150;

    Vec3_Set(&pG->spr.pos[0], 0.0f, 0.0f, 1.0f);
    Vec3_Set(&pG->spr.pos[1], 640.0f, 0.0f, 1.0f);
    Vec3_Set(&pG->spr.pos[2], 640.0f, 512.0f, 1.0f);
    Vec3_Set(&pG->spr.pos[3], 0.0f, 512.0f, 1.0f);
}

/*
================
DebugFrontEndTerm

Ends the menus
================
*/
void DebugFrontEndTerm(void)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;

    pG->bInitialised = false;
    pG->bMenuActive = false;
}

/*
================
DebugFrontEndActivate

Opens the menu that fits what the game is doing
================
*/
void DebugFrontEndActivate(void)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;
    s32 modeVal;
    s32 calc;

    pG->bMenuActive = true;

    if (gGameVar.gameState == GAME_STATE_DEBUG_FRONTEND) {
        pG->menuMode = 1;
    } else {
        pG->menuMode = 1;
        if (gGameVar.gameState != GAME_STATE_DEBUG_FRONTEND) {
            if (gGameVar.gameState == GAME_STATE_FRONTEND) {
                pG->menuMode = 2;
            } else {
                pG->menuMode = 4;
            }
        }
    }

    modeVal = 1;
    calc = pG->menuMode;
    while (calc != 1) {
        calc >>= 1;
        modeVal++;
    }

    DebugFrontEnd_SetMode(modeVal);

    if (pG->numActiveOptions > 0) {
        pG->bMenuActive = true;
        if (gGameVar.gameState == GAME_STATE_RACE) {
            gGameVar.bRacePaused = true;
        }
    }
}

/*
================
DebugFrontEndAdjustValue

Changes the value of the chosen item by the increment, up or down. It goes round at the ends
================
*/
void DebugFrontEndAdjustValue(s32 sign)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;
    s32 *pValue;
    f32 *pFValue;
    f32 floatInc;
    s32 intInc;
    bool bFloat;
    bool bExternalFloat;

    pFValue = NULL;
    floatInc = pG->increment;
    intInc = pG->increment;

    bFloat = gDebugFrontEndData[pG->option].bFloat;
    bExternalFloat = false;

    floatInc *= sign;
    intInc *= sign;

    if (gDebugFrontEndData[pG->option].pValue == (void *) 0xFFFFFFFE
            || gDebugFrontEndData[pG->option].pValue == (void *) 0xFFFFFFFF) {
        pValue = &gDebugFrontEndData[pG->option].value;
    } else {
        if (gDebugFrontEndData[pG->option].pValue) {
            pValue = gDebugFrontEndData[pG->option].pValue;
            bExternalFloat = true;
        } else {
            pValue = NULL;
            return;
        }
    }

    if (bFloat) {
        pFValue = (f32 *) pValue;
        if (bExternalFloat) {
            floatInc /= 1000.0f;
        }
    }

    if (bFloat == false && gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 6) {
        *pValue += sign;
    } else {
        if (bFloat && bExternalFloat) {
            *pFValue += floatInc;
        } else {
            *pValue += intInc;
        }
    }

    if (bFloat && bExternalFloat) {
        if (*pFValue < gDebugFrontEndData[pG->option].min / 1000.0f) {
            *pFValue = gDebugFrontEndData[pG->option].max / 1000.0f;
        } else {
            if (*pFValue > gDebugFrontEndData[pG->option].max / 1000.0f) {
                *pFValue = gDebugFrontEndData[pG->option].min / 1000.0f;
            }
        }
    } else {
        if (*pValue < gDebugFrontEndData[pG->option].min) {
            *pValue = gDebugFrontEndData[pG->option].max;
        } else {
            if (*pValue > gDebugFrontEndData[pG->option].max) {
                *pValue = gDebugFrontEndData[pG->option].min;
            }
        }
    }
    SndOneShotPlay(1, 5);
}

/*
================
DebugFrontEndGetValue

The value of an item, by its name
================
*/
int DebugFrontEndGetValue(int inMenu, char *heading)
{
    sDebugMenuItem *pItem = gDebugFrontEndData;

    while (pItem->pString && pItem->inMenu) {
        if (pItem->inMenu == inMenu && strcasecmp(heading, pItem->pString) == 0) {
            return pItem->value;
        }

        pItem++;
    }

    return -1;
}

/*
================
DebugFrontEndUpdate

Handles the buttons: up and down choose an item, left and right change it, L1 and R1 set the increment, and cross calls the item's
function
================
*/
void DebugFrontEndUpdate(void)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;

    if (gGameVar.gameState != GAME_STATE_DEBUG_FRONTEND) {
        return;
    }

    pG->bMenuActive = true;

    if (InputPadIsButtonHit(0, PAD_START)) {
        SndOneShotPlay(1, 6);

        gDebugFrontEndVar.bMenuActive = false;
    } else {
        if (InputPadIsButtonHit(0, PAD_CROSS)) {
            SndOneShotPlay(1, 6);
            if (gDebugFrontEndData[pG->option].pFn) {
                bool bFloat = gDebugFrontEndData[pG->option].bFloat;

                if (gDebugFrontEndData[pG->option].pValue == (void *) 0xFFFFFFFE
                        || gDebugFrontEndData[pG->option].pValue == (void *) 0xFFFFFFFF) {
                    if (bFloat) {
                        gDebugFrontEndData[pG->option].pFn(gDebugFrontEndData[pG->option].value / 1000.0f);
                    } else {
                        gDebugFrontEndData[pG->option].pFn(gDebugFrontEndData[pG->option].value);
                    }
                } else if (gDebugFrontEndData[pG->option].pValue) {
                    if (bFloat) {
                        gDebugFrontEndData[pG->option].pFn(*(float *) gDebugFrontEndData[pG->option].pValue);
                    } else {
                        gDebugFrontEndData[pG->option].pFn(*(s32 *) gDebugFrontEndData[pG->option].pValue);
                    }
                } else {
                    gDebugFrontEndData[pG->option].pFn(0.0f);
                }
            }
        } else if (InputPadIsButtonHit(0, PAD_L1)) {
            SndOneShotPlay(1, 6);
            if (pG->increment >= 2) {
                pG->increment /= 10;
            }
        } else {
            if (InputPadIsButtonHit(0, PAD_R1)) {
                SndOneShotPlay(1, 6);
                if (pG->increment <= 999999) {
                    pG->increment *= 10;
                }
            } else {
                if (InputPadIsButtonHit(0, PAD_DPAD_UP) || InputPadIsButtonHit(0, PAD_STICK1_UP)) {
                    do {
                        pG->option = (pG->option + pG->totalOptions - 1) % pG->totalOptions;
                    } while (!(gDebugFrontEndData[pG->option].inMenu & pG->menuMode));

                    if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 50) {
                        pG->increment = 1;
                    } else if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 100) {
                        pG->increment = 10;
                    } else if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 1000) {
                        pG->increment = 100;
                    } else if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 10000) {
                        pG->increment = 1000;
                    }
                    SndOneShotPlay(1, 5);
                } else if (InputPadIsButtonHit(0, PAD_DPAD_DOWN) || InputPadIsButtonHit(0, PAD_STICK1_DOWN)) {
                    do {
                        pG->option = (pG->option + 1) % pG->totalOptions;
                    } while (!(gDebugFrontEndData[pG->option].inMenu & pG->menuMode));

                    if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 50) {
                        pG->increment = 1;
                    } else if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 100) {
                        pG->increment = 10;
                    } else if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 1000) {
                        pG->increment = 100;
                    } else if (gDebugFrontEndData[pG->option].max - gDebugFrontEndData[pG->option].min < 10000) {
                        pG->increment = 1000;
                    }
                    SndOneShotPlay(1, 5);
                } else {
                    if (InputPadIsButtonHit(0, PAD_DPAD_LEFT) || InputPadIsButtonHit(0, PAD_STICK1_LEFT)) {
                        DebugFrontEndAdjustValue(-1);
                        if (pG->option == 0) {
                            DebugFrontEnd_SetMode(gDebugFrontEndData[0].value);
                        }
                    } else if (InputPadIsButtonHit(0, PAD_DPAD_RIGHT) || InputPadIsButtonHit(0, PAD_STICK1_RIGHT)) {
                        DebugFrontEndAdjustValue(1);
                        if (pG->option == 0) {
                            DebugFrontEnd_SetMode(gDebugFrontEndData[0].value);
                        }
                    }
                }
            }
        }
    }

    InputPadClearHitsAllPads();
    SndUpdate(0);
}

/*
================
DebugFrontEndRender

Draws the menu, or the title when it is closed
================
*/
void DebugFrontEndRender(void)
{
    sDebugFrontEndClass *pG = &gDebugFrontEndVar;
    s32 i;
    char buf[256] = "";

    if (gGameVar.gameState != GAME_STATE_DEBUG_FRONTEND) {
        return;
    }

    if (pG->bMenuActive) {
        bool bFloat = false;
        s32 numOptionsDrawn;

        numOptionsDrawn = 0;

        XSetTexture(0, NULL);
        XSetTexture(1, NULL);
        XSetTexture(2, NULL);
        XSetTexture(3, NULL);
        XEnable(X_BLEND);
        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XSprite(&pG->spr);

        FontSetDefaults();
        FontSetZoom(1.0f);
        FontSetResidentFont(1);

        if (!gGameVar.pCoreRes) {
            FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
            FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH), 512);

            FontSetColour(0xDD000000);
            FontPrint(3.0f, 22.0f, true, "\n\n\nWarning: XG4Core.cor NOT LOADED");

            FontSetColour(0xFFFFCC99);
            FontPrint(-2.0f, 18.0f, true, "\n\n\nWarning: XG4Core.cor NOT LOADED");

            FontSetColour(0xFFDD2222);
            FontPrint(0.0f, 20.0f, true, "\n\n\nWarning: XG4Core.cor NOT LOADED");
        }

        FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
        FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH), 512);

        FontSetColour(0xDD000000);
        FontPrint(3.0f, 22.0f, true, pG->menuModeTitle);

        FontSetColour(0xFFFFCC99);
        FontPrint(-2.0f, 18.0f, true, pG->menuModeTitle);

        FontSetColour(0xFFDD2222);
        FontPrint(0.0f, 20.0f, true, pG->menuModeTitle);

        bFloat = gDebugFrontEndData[pG->option].bFloat;

        FontSetResidentFont(0);
        FontSetZoom(1.25f);
        if (bFloat) {
            FontSetColour(0xCC000000);
            FontPrintf(1.0f, 401.0f, true, "Increment = %0.3f", pG->increment / 1000.0f);
            FontSetColour(0xFF00C7FF);
            FontPrintf(0.0f, 400.0f, true, "Increment = %0.3f", pG->increment / 1000.0f);
        } else {
            FontSetColour(0xCC000000);
            FontPrintf(1.0f, 401.0f, true, "Increment = %d", pG->increment);
            FontSetColour(0xFF00C7FF);
            FontPrintf(0.0f, 400.0f, true, "Increment = %d", pG->increment);
        }

        FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_CENTRE);
        for (i = 0; i < pG->totalOptions; i++) {
            bool bExternalVar = false;
            s32 newLines;
            s32 pass;
            s32 *pValue;

            pass = 2;

            if (!(gDebugFrontEndData[i].inMenu & pG->menuMode)) {
                continue;
            }
            bFloat = gDebugFrontEndData[i].bFloat;

            if (gDebugFrontEndData[i].pValue == (void *) 0xFFFFFFFE || gDebugFrontEndData[i].pValue == (void *) 0xFFFFFFFF) {
                pValue = &gDebugFrontEndData[i].value;
            } else {
                if (gDebugFrontEndData[i].pValue) {
                    pValue = gDebugFrontEndData[i].pValue;
                    bExternalVar = true;
                } else {
                    pValue = NULL;
                }
            }

            FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH) / 2, 512);

            while (pass > 0) {
                buf[0] = '\0';

                newLines = 0;
                while (numOptionsDrawn > newLines++) {
                    strcat(buf, "\n");
                }
                if (pass == 2) {
                    strcat(buf, gDebugFrontEndData[i].pString);

                    if (pValue) {
                        pass = 1;
                    } else {
                        pass = 0;
                    }
                } else {
                    if (gDebugFrontEndData[i].pValue == (void *) 0xFFFFFFFE) {
                        strcat(buf, gDebugFrontEndData[i].pValueStrings[gDebugFrontEndData[i].value
                                - gDebugFrontEndData[i].min]);
                    } else {
                        if (pValue) {
                            char numBuf[128];

                            if (bFloat && bExternalVar) {
                                sprintf(numBuf, "%0.3f", *(float *) pValue);
                            } else if (bFloat) {
                                sprintf(numBuf, "%0.3f", *pValue / 1000.0f);
                            } else {
                                sprintf(numBuf, "%d", *pValue);
                            }
                            strcat(buf, numBuf);
                        }
                    }
                    pass = 0;
                }

                newLines = pG->numActiveOptions - numOptionsDrawn;
                while (--newLines >= 0) {
                    strcat(buf, "\n");
                }
                if (!pValue || pass > 0) {
                    newLines = 0;
                } else {
                    newLines = XGetInteger(X_INTEGER_WIDTH) / 2;
                }

                FontSetColour(0xFF000000);
                FontPrint(newLines + 1.0f, 2.0f, true, buf);

                if (i == pG->option) {
                    FontSetColour(0xFF22FF25);
                } else {
                    FontSetColour(0x77FFFFFF);
                }

                FontPrint(newLines, 0.0f, true, buf);
            }

            numOptionsDrawn++;
        }

    } else {
        char *pXG = "X.G.R.A";
        char *pSubHead = "Press Start";

        XClearColor(0, 4, 22, 128);
        XClear(3);

        FontSetDefaults();
        FontSetZoom(2.0f);
        FontSetResidentFont(1);

        FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_TOP);
        FontSetBox(0, 0, XGetInteger(X_INTEGER_WIDTH), 512);

        FontSetColour(0xDD000000);
        FontPrint(2.0f, 22.0f, true, pXG);
        FontPrint(2.0f, 422.0f, true, pXG);

        FontSetColour(0xFFFFFFFF);
        FontPrint(-2.0f, 18.0f, true, pXG);
        FontPrint(-2.0f, 418.0f, true, pXG);

        FontSetColour(0xFFD65522);
        FontPrint(0.0f, 20.0f, true, pXG);
        FontPrint(0.0f, 420.0f, true, pXG);

        FontSetJustify(FONT_JUSTIFY_CENTRE, FONT_V_CENTRE);
        FontSetResidentFont(0);
        FontSetZoom(1.2f);
        FontSetColour(0xFF55AFFF);
        FontPrint(0.0f, 0.0f, true, pSubHead);
        FontPrint(0.0f, 0.0f, true, pSubHead);
    }
}
