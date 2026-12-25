// Replay.c -- records and plays back the players' input

#include "common.h"
#include "cycle.h"
#include "input/inc/input.h"
#include "maths/inc/vecmat.h"

sReplayClass gReplayVar;
u16 gRaceResults_Pos[8];
u16 gRaceResults_ContractStatus[8];
u16 gRaceResults_KillsAwarded[8];
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
ReplayInit

Gets the memory for the input of 60000 steps, and starts recording
================
*/
void ReplayInit(u32 numPlayers)
{
    sReplayClass *pReplayVar = &gReplayVar;
    u32 ct;

    for (ct = 0; ct < numPlayers; ct++) {
        pReplayVar->pReplay[ct] = NULL;
        if (!MemBlockAllocLo((memHandle *) &pReplayVar->pReplay[ct], 60000 * sizeof(sReplay))) {
            printf("ERROR : failed to allocate replay space : PANIC !\n");
        }
        pReplayVar->countMax[ct] = 0;
        pReplayVar->count[ct] = 0;
        pReplayVar->countMaxAll = 0;
    }

    pReplayVar->pBikeBit = NULL;
    pReplayVar->pBikeBitInner = NULL;
    pReplayVar->pBikeBitOuter = NULL;

    MemBlockAllocLo((memHandle *) &pReplayVar->pBikeBit, 60002);
    MemBlockAllocLo((memHandle *) &pReplayVar->pBikeBitInner, 60002);
    MemBlockAllocLo((memHandle *) &pReplayVar->pBikeBitOuter, 60002);

    pReplayVar->pBikeBitCurr = pReplayVar->pBikeBit;
    pReplayVar->pBikeBitInnerCurr = pReplayVar->pBikeBitInner;
    pReplayVar->pBikeBitOuterCurr = pReplayVar->pBikeBitOuter;

    pReplayVar->mode = 0;
    pReplayVar->numReplays = numPlayers;
    pReplayVar->speed = 1.0f;
    pReplayVar->seed = 1234567;
    pReplayVar->seedPostCountdown = 1234567;
    pReplayVar->countPostCountdown = 1234567;

    ReplaySetMode(1);
}

/*
================
ReplayTerm

Frees the memory
================
*/
void ReplayTerm(void)
{
    sReplayClass *pReplayVar = &gReplayVar;
    u32 ct;

    gGameVar.bIsReplay = false;

    for (ct = 0; ct < pReplayVar->numReplays; ct++) {
        if (pReplayVar->pReplay[ct]) {
            MemBlockFree((memHandle *) &pReplayVar->pReplay[ct]);
        }
    }

    MemBlockFree((memHandle *) &pReplayVar->pBikeBit);
    MemBlockFree((memHandle *) &pReplayVar->pBikeBitInner);
    MemBlockFree((memHandle *) &pReplayVar->pBikeBitOuter);
}

/*
================
ReplaySetMode

Lets the game record with mode 1, or play back with mode 2
================
*/
void ReplaySetMode(u32 mode)
{
    sReplayClass *pReplayVar = &gReplayVar;

    pReplayVar->mode = mode;
}

/*
================
ReplaySetPlayMode

Pauses a replay with subMode 1, or lets it go on with 0 and 2
================
*/
void ReplaySetPlayMode(u32 subMode)
{
    sReplayClass *pReplayVar = &gReplayVar;

    pReplayVar->subMode = subMode;

    if (subMode == 1) {
        gGameVar.bRacePaused = true;
    }

    if (pReplayVar->subMode == 0 || pReplayVar->subMode == 2) {
        gGameVar.bRacePaused = false;
    }
}

/*
================
ReplayReset

Goes back to the start of the recording, or with erase begins a new one
================
*/
void ReplayReset(u32 erase)
{
    sReplayClass *pReplayVar = &gReplayVar;
    u32 ct;

    for (ct = 0; ct < pReplayVar->numReplays; ct++) {
        pReplayVar->count[ct] = 0;
        if (erase) {
            pReplayVar->countMax[ct] = 0;
            pReplayVar->countMaxAll = 0;
        }
    }
}

/*
================
ReplayLevelReset

Begins a new recording, with the players at the controls
================
*/
void ReplayLevelReset(void)
{
    sReplayClass *pReplayVar = &gReplayVar;
    sPlayer *pPlayer;
    u32 ct;

    ReplayReset(1);

    gGameVar.bIsReplay = false;
    ReplaySetMode(1);

    for (ct = 0; ct < pReplayVar->numReplays; ct++) {
        pPlayer = gCycleVar.cycle[ct].pPlayer;
        pPlayer->inputType = pPlayer->playerType;
    }
}

/*
================
ReplayInitCapture

Keeps the items that a player begins with
================
*/
void ReplayInitCapture(u32 playerNum)
{
    sReplayClass *pReplayVar = &gReplayVar;

    pReplayVar->replayInit[playerNum].items = CycleGetCycle(playerNum)->items;
}

/*
================
ReplayInitSend

Gives a player the items back
================
*/
void ReplayInitSend(u32 playerNum)
{
    sReplayClass *pReplayVar = &gReplayVar;

    CycleGetCycle(playerNum)->items = pReplayVar->replayInit[playerNum].items;
}

/*
================
ReplayDataCapture

Records the input of a player for one step
================
*/
void ReplayDataCapture(u32 playerNum, sControlsPacket *pInput)
{
    sReplayClass *pReplayVar = &gReplayVar;
    sReplay *pData;
    u8 *pBitField;

    if (pReplayVar->pReplay[playerNum]) {
        if (pReplayVar->count[playerNum] < 60000) {
            u32 offset = pReplayVar->count[playerNum] * sizeof(sReplay);

            pData = (sReplay *) ((u32) pReplayVar->pReplay[playerNum] + offset);
            memcpy(&pData->input, pInput, sizeof(pData->input));

            // which bikes had their full physics belongs to the frame, not to a player
            if (playerNum == 0) {
                pBitField = pReplayVar->pBikeBit + pReplayVar->count[0];
                *pBitField = gAIVar.bikePhysicsBitfield;
                pBitField = pReplayVar->pBikeBitInner + pReplayVar->count[0];
                *pBitField = gAIVar.bikePhysicsBitfieldInner;
                pBitField = pReplayVar->pBikeBitOuter + pReplayVar->count[0];
                *pBitField = gAIVar.bikePhysicsBitfieldOuter;
            }

            pReplayVar->count[playerNum]++;
            pReplayVar->countMax[playerNum]++;
            if (pReplayVar->countMax[playerNum] > pReplayVar->countMaxAll) {
                pReplayVar->countMaxAll = pReplayVar->countMax[playerNum];
                pReplayVar->countMaxPlayer = playerNum;
            }
        }
    }
}

/*
================
ReplayDataSend

Plays the input of a player for one step back
================
*/
void ReplayDataSend(u32 playerNum, sControlsPacket *pInput)
{
    sReplayClass *pReplayVar = &gReplayVar;
    sReplay *pData;
    u32 offset;
    u32 bikeBitOffset;

    offset = pReplayVar->count[playerNum] * sizeof(sReplay);
    bikeBitOffset = pReplayVar->count[playerNum] + 1;

    if (pReplayVar->pReplay[playerNum]) {
        if (pReplayVar->subMode != 1) {
            pData = (sReplay *) ((u32) pReplayVar->pReplay[playerNum] + offset);

            pReplayVar->count[playerNum]++;
            if (pReplayVar->count[playerNum] >= pReplayVar->countMax[playerNum]) {
                pReplayVar->count[playerNum] = pReplayVar->countMax[playerNum];
            }

            memcpy(pInput, &pData->input, sizeof(pData->input));

            if (playerNum == 0) {
                pReplayVar->pBikeBitCurr = pReplayVar->pBikeBit + bikeBitOffset;
                pReplayVar->pBikeBitInnerCurr = pReplayVar->pBikeBitInner + bikeBitOffset;
                pReplayVar->pBikeBitOuterCurr = pReplayVar->pBikeBitOuter + bikeBitOffset;
            }
        }
    }
}

/*
================
ReplayCheckEndCondition

Ends a replay when it is over or a button is pressed
================
*/
void ReplayCheckEndCondition(void)
{
    u32 ct;
    u32 finished = 0;
    sReplayClass *pReplayVar = &gReplayVar;

    if (gGameVar.bIsReplay) {
        for (ct = 0; ct < gPlayerVar.numHumanPlayers; ct++) {
            if (gGameVar.gameState == GAME_STATE_ATTRACTMODE) {
                u32 i;
                eInputPadButton list[5] = { PAD_CROSS, PAD_START, PAD_SQUARE, PAD_CIRCLE, PAD_TRIANGLE };

                for (i = 0; i < 5; i++) {
                    if (InputPadIsButtonHit(ct, list[i])) {
                        finished = 1;
                        break;
                    }
                }
            } else {
                if (InputPadIsButtonHit(ct, PAD_CROSS)) {
                    finished = 1;
                }
            }

            if (ct == pReplayVar->countMaxPlayer) {
                if (pReplayVar->count[ct] >= pReplayVar->countMaxAll) {
                    finished = 1;
                }
            }
        }

        if (gReplayVar.replayRepeat) {
            if (finished) {
                ReplayBegin();
                gGameVar.bIsReplay = true;
            }
        } else if (finished) {
            if (gGameVar.gameState == GAME_STATE_ATTRACTMODE) {
                RaceLogicSetReturnMenu();
                FeckLibSetStartMenu(gFrontEndVar.returnMenu);
                gFrontEndVar.bExit = true;
                RaceLogicExit();
                gAttractmodeVar.timerReset = 1;
            } else {
                RaceLogicSwitchToResults();
            }
        }
    }
}

/*
================
ReplaySeedHandle

Keeps the seed of the random numbers for a replay, or sets it again: with mode 0 at the start, with mode 1 after the countdown
================
*/
void ReplaySeedHandle(u32 mode)
{
    if (gGameVar.bIsReplay) {
        if (mode == 0) {
            RandomSetSeed2(gReplayVar.seed);
        } else {
            RandomSetSeed2(gReplayVar.seedPostCountdown);
            if (gGameVar.raceInfo.raceType == RACE_TYPE_DEMO) {
                gReplayVar.count[0] = gReplayVar.countPostCountdown;
            }
        }
    } else {
        if (mode == 0) {
            gReplayVar.seed = gRandomVar.seed;
        } else {
            gReplayVar.seedPostCountdown = gRandomVar.seed;
            if (gGameVar.raceInfo.raceType == RACE_TYPE_DEMO) {
                gReplayVar.countPostCountdown = gReplayVar.count[0];
            }
        }
    }
}

/*
================
ReplayBegin

Starts the race over as a replay
================
*/
void ReplayBegin(void)
{
    u32 ct;
    int iPlayer;
    sRaceLogicClass *pG = &gRaceLogicVar;

    for (iPlayer = 0; iPlayer < gPlayerVar.numHumanPlayers; iPlayer++) {
        pG->racePosition[iPlayer] = gAIVar.raceAIBikeDetails[iPlayer].racePos;
        pG->bTaskAchieved[iPlayer] = gRaceResults_ContractStatus[iPlayer];
        pG->killAwards[iPlayer] = gRaceResults_KillsAwarded[iPlayer];
    }

    if (Criteria_CheckTasks(0)) {
        printf("Congratulations..... you have completed your criteria\n");
    }

    Ranking_UpdateChampionshipPoints(0, 0, CAREER_RACE_NORMAL);

    ReplayReset(0);

    gFeckLibVar.nextMenu = 5;
    gGameVar.bIsReplay = true;
    gScriptVar.pGameVarStruct->GameSubState = 4;

    ReplaySaveResult();

    GameChangeState(GAME_STATE_RACERESTART, __FILE__, 787);
    ReplaySetMode(2);
    ReplaySetPlayMode(0);

    for (ct = 0; ct < gGameVar.raceInfo.numHumanPlayers; ct++) {
        sPlayer *pPlayer = gPlayerVar.player[ct];

        pPlayer->inputType = PLAYER_REPLAY;
    }
}

/*
================
ReplayDataSave

Does nothing
================
*/
u32 ReplayDataSave(void)
{
    return 0;
}

/*
================
ReplayDataLoad

Does nothing
================
*/
u32 ReplayDataLoad(void)
{
    char filename[80];    // unused in the original as well

    return 0;
}

/*
================
ReplaySaveLoadControl

Does nothing
================
*/
void ReplaySaveLoadControl(void)
{
}

/*
================
ReplaySaveResult

Keeps the place, the contract and the kills of each bike, before a replay changes them
================
*/
void ReplaySaveResult(void)
{
    int cycle;

    for (cycle = 0; cycle < gCycleVar.numCycles; cycle++) {
        gRaceResults_Pos[cycle] = gCycleVar.cycle[cycle].pAIBike->racePos;
        gRaceResults_ContractStatus[cycle] = gCycleVar.cycle[cycle].criteria.info.FEcomplete;
        gRaceResults_KillsAwarded[cycle] = gCycleVar.cycle[cycle].status.kills;
    }
}
