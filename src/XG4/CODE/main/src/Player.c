// Player.c -- the players, human or not, and what they press

#define PLAYER_C
#include "common.h"
#include "player.h"
#include "cycle.h"
#include "input/inc/input.h"
#include "x/inc/xsimple_ps2.inl"
#include "maths/inc/vecmat.h"
#include "xg4camera.h"
#include "xai.h"
#include "utility.h"

sPlayerClass gPlayerVar;
sHumanPlayer gHumanPlayer[8];
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
static char point[20];
char analogueInputXLate[128];

static void DrawInputCurve(void);

/*
================
PlayerCreateHumanPlayerTEMP

Adds a player with a rider and a team
================
*/
void PlayerCreateHumanPlayerTEMP(s32 player, eXGRider rider, eXGTeam team, char *name)
{
    sHumanPlayer *pHuman;
    sPlayer *pPlayer;
    int config;

    pHuman = &gHumanPlayer[player];
    pPlayer = &gHumanPlayer[player].base;
    pPlayer->cycleNo = -1;
    pPlayer->playerNo = player;
    pPlayer->playerType = PLAYER_HUMAN;
    pPlayer->wasHuman = true;

    if (gGameVar.bIsReplay) {
        pPlayer->inputType = PLAYER_REPLAY;
    } else {
        pPlayer->inputType = PLAYER_HUMAN;
    }

    pPlayer->rider = rider;
    pPlayer->team = team;

    pPlayer->bikeEvo = FEGetBikeEvoNFO(gGameVar.raceInfo.classNo, pPlayer->team, false) + 1;
    pPlayer->bikeNo = FEGetBikeEvoNFO(gGameVar.raceInfo.classNo, pPlayer->team, true) + 1;

    pPlayer->agility = gScriptVar.pGameVarStruct->PlayerAgility;
    pPlayer->weight = gScriptVar.pGameVarStruct->PlayerWeight;
    pPlayer->balance = gScriptVar.pGameVarStruct->PlayerBalance;

    switch (player) {
    case 0:
        config = gScriptVar.pGameVarStruct->ControllerConfigP1Temp;
        break;
    case 1:
        config = gScriptVar.pGameVarStruct->ControllerConfigP2Temp;
        break;
    default:
        config = 0;
        break;
    }

    ControlsGetControls(config, &pHuman->controlsConfig);
    strcpy(pHuman->name, name);

    gPlayerVar.numPlayers = player + 1;
    gPlayerVar.player[player] = &gHumanPlayer[player].base;
    gPlayerVar.numHumanPlayers = gPlayerVar.numPlayers;
}

// the teams and riders of the other bikes, by the team or rider of the first player and the number of the bike
static u8 teamTable[9][9] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8 },
    { 1, 2, 3, 4, 5, 6, 7, 8, 0 },
    { 2, 3, 4, 5, 6, 7, 8, 0, 1 },
    { 3, 4, 5, 6, 7, 8, 0, 1, 2 },
    { 4, 5, 6, 7, 8, 0, 1, 2, 3 },
    { 5, 6, 7, 8, 0, 1, 2, 3, 4 },
    { 6, 7, 8, 0, 1, 2, 3, 4, 5 },
    { 7, 8, 0, 1, 2, 3, 4, 5, 6 },
    { 8, 0, 1, 2, 3, 4, 5, 6, 7 }
};
static u8 riderTable[8][8] = {
    { 0, 1, 2, 3, 4, 5, 6, 7 },
    { 1, 2, 3, 4, 5, 6, 7, 0 },
    { 2, 3, 4, 5, 6, 7, 0, 1 },
    { 3, 4, 5, 6, 7, 0, 1, 2 },
    { 4, 5, 6, 7, 0, 1, 2, 3 },
    { 5, 6, 7, 0, 1, 2, 3, 4 },
    { 6, 7, 0, 1, 2, 3, 4, 5 },
    { 7, 0, 1, 2, 3, 4, 5, 6 }
};

/*
================
PlayerLevelInit

Fills the race up with bikes that the game drives, and makes the bikes of all
================
*/
void PlayerLevelInit(void)
{
    sPlayer *pPlayer;
    u32 playerNo;
    sPlayer *pHumanPlayer = &gHumanPlayer[0].base;

    for (playerNo = gPlayerVar.numPlayers; playerNo < gGameVar.raceInfo.numTotalPlayers; playerNo++) {
        int playerClass;

        pPlayer = &gHumanPlayer[playerNo].base;
        pPlayer->cycleNo = -1;
        pPlayer->playerNo = playerNo;
        pPlayer->playerType = PLAYER_AI;
        pPlayer->inputType = PLAYER_AI;
        pPlayer->wasHuman = false;

        pPlayer->rider = riderTable[pHumanPlayer->rider][playerNo];

        if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_ARCADE || gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
            playerClass = gScriptVar.pGameVarStruct->ArcadeTier;
        } else {
            playerClass = gScriptVar.pGameVarStruct->CurrentClass;
        }

        if (playerClass == 0) {
            pPlayer->team = XG_TEAM_INDEPENDENT;
        } else {
            pPlayer->team = teamTable[pHumanPlayer->team][playerNo];
        }

        pPlayer->bikeEvo = FEGetBikeEvoNFO(gGameVar.raceInfo.classNo, pPlayer->team, false) + 1;
        pPlayer->bikeNo = FEGetBikeEvoNFO(gGameVar.raceInfo.classNo, pPlayer->team, true) + 1;

        gPlayerVar.player[playerNo] = pPlayer;
        gPlayerVar.numPlayers++;
    }

    for (playerNo = 0; playerNo < gPlayerVar.numPlayers; playerNo++) {
        pPlayer = PlayerGetPlayer(playerNo);
        CycleCreate(pPlayer);
    }

    Criteria_NemesisInit();

    gAIVar.numBikesAlive = gPlayerVar.numPlayers;

    ControlsLevelInit(gGameVar.bIsReplay);

    BikeVFXInit();
}

/*
================
PlayerLevelTerm

Ends the bikes
================
*/
void PlayerLevelTerm(void)
{
    BikeVFXTerm();

    CycleDeleteCycles();
}

/*
================
PlayerGetNumPlayers

How many bikes take part
================
*/
u32 PlayerGetNumPlayers(void)
{
    return gPlayerVar.numPlayers;
}

/*
================
PlayerGetNumHumanPlayers

How many of them are driven by players
================
*/
u32 PlayerGetNumHumanPlayers(void)
{
    return gPlayerVar.numHumanPlayers;
}

/*
================
PlayerGetHumanPlayer

A player by number, or NULL if the game drives that bike
================
*/
sHumanPlayer *PlayerGetHumanPlayer(u32 playerNo)
{
    sPlayer *pPlayer;

    pPlayer = PlayerGetPlayer(playerNo);

    if (!pPlayer || pPlayer->playerType != PLAYER_HUMAN) {
        return NULL;
    }
    return (sHumanPlayer *) pPlayer;
}

/*
================
PlayerUpdateInput

What a bike is told to do in this frame, by the player or by the game. The buttons are 3 when they were just pressed, and 1 while they are
held
================
*/
void PlayerUpdateInput(sPlayer *pPlayer)
{
    sControlsPacket inputPacket;
    sCycleInput *pInput;

    if (pPlayer->inputType == PLAYER_AI) {
        pInput = CycleGetInput(pPlayer->cycleNo);

        XAIPlayerUpdateAIInput(pPlayer->cycleNo);

        pInput->fireSecondary = 0;
        return;
    }

    XAI_CalcDistanceToEndOfLap(pPlayer->cycleNo);

    ControlsGetInput(pPlayer->playerNo, &inputPacket);

    pInput = CycleGetInput(pPlayer->cycleNo);

    pInput->steer = inputPacket.steer;

    pInput->pitch = inputPacket.pitch;

    pInput->thrust = inputPacket.thrust;

    if (!inputPacket.fire1) {
        pInput->firePrimary = 0;
    } else if (pInput->firePrimary) {
        pInput->firePrimary = 1;
    } else {
        pInput->firePrimary = 3;
    }

    if (!inputPacket.fire2) {
        pInput->fireSecondary = 0;
    } else if (pInput->fireSecondary) {
        pInput->fireSecondary = 1;
    } else {
        pInput->fireSecondary = 3;
    }

    if (!inputPacket.dump) {
        pInput->dump = 0;
    } else if (pInput->dump) {
        pInput->dump = 1;
    } else {
        pInput->dump = 3;
    }

    if (!inputPacket.changeview) {
        pInput->changeView = 0;
    } else if (pInput->changeView) {
        pInput->changeView = 1;
    } else {
        pInput->changeView = 3;
    }
}

/*
================
DrawInputCurve

Draws how the stick of pad 1 is moved, for a test
================
*/
static void DrawInputCurve(void)
{
    static bool bInit;
    float pixelZ;
    int i;

    if (bInit == false) {
        for (i = 0; i < sizeof(point); i++) {
            point[i] = RandomGetND2();
        }
        bInit = true;
    }

    pixelZ = Enter2DMode();
    {
        float f;
        float x;
        float y;
        int ix;
        int iy;

        ix = InputPadGetStick1X(1);
        iy = InputPadGetStick1Y(1);
        ControlsApplyDeadZone(&ix, &iy);
        x = ix * 2.0f;
        y = iy * 2.0f;

        XBegin(X_LINES);
        XColor(128, 64, 64, 255);
        XVertex(x - 5.0f, y, pixelZ);
        XColor(128, 64, 64, 255);
        XVertex(x + 5.0f, y, pixelZ);
        XColor(128, 64, 64, 255);
        XVertex(x, y - 5.0f, pixelZ);
        XColor(128, 64, 64, 255);
        XVertex(x, y + 5.0f, pixelZ);
        XEnd();

        XBegin(X_LINE_STRIP);
        for (f = 0.0f; f <= 2.0 * 3.14159265358979323846 + 0.001f; f += 2.0f * PI / 64.0f) {
            XColor(128, 64, 64, 255);
            XVertex(sinf(f) * 255.0f, cosf(f) * 255.0f, pixelZ);
        }
        XEnd();

        XBegin(X_POINTS);
        for (i = 0; i < sizeof(point); i += 2) {
            XColor(128, 128, 128, 255);
            XVertex(point[i] * 2.0f, point[i + 1] * 2.0f, pixelZ);
        }
        XEnd();
    }

    XBegin(X_LINES);
    for (i = 0; i < 127; i++) {
        XColor(255, 255, 255, 255);
        XVertex(i, gControlsVar.stickXLate[i], pixelZ);
    }
    XEnd();

    Exit2DMode();
}

/*
================
PlayerDebugInfo

Draws that if bDebugInfo is set
================
*/
void PlayerDebugInfo(void)
{
    if (gPlayerVar.bDebugInfo == false) {
        return;
    }
    XSetTexture(0, NULL);
    XSetTexture(1, NULL);
    XSetTexture(2, NULL);
    XSetTexture(3, NULL);
    XDisable(X_BLEND);

    DrawInputCurve();
}
