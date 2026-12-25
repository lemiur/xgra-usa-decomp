// attractmode.c -- the recorded races that run when nobody touches the menus

#include "common.h"

sAttractmodeClass gAttractmodeVar;

/*
================
AttractmodeInit

Takes the three recorded races
================
*/
void AttractmodeInit(void *pRes)
{
    gAttractmodeVar.active = 0;
    gAttractmodeVar.timer = 0;
    gAttractmodeVar.which = 0;
    gAttractmodeVar.debugBegin = 0;
    gAttractmodeVar.pReplayData = NULL;
    gAttractmodeVar.timerReset = 1;

    gAttractmodeVar.team = 0;
    gAttractmodeVar.primWeapon = 0;
    gAttractmodeVar.lastlevel = 0;

    gAttractmodeVar.pReplay[0] = gGameVar.pCoreRes->pAttract1;
    gAttractmodeVar.pReplay[1] = gGameVar.pCoreRes->pAttract2;
    gAttractmodeVar.pReplay[2] = gGameVar.pCoreRes->pAttract3;
}

/*
================
AttractmodeTerm

Does nothing
================
*/
void AttractmodeTerm(void)
{
}

/*
================
AttractmodeBegin

Chooses one of them. debug is 1 for a start from the debug menu, which leaves the front end
================
*/
void AttractmodeBegin(u32 whichReplay, u32 debug)
{
    gAttractmodeVar.pReplayData = &gAttractmodeVar.pReplay[whichReplay]->replay;

    gAttractmodeVar.active = 1;
    gAttractmodeVar.which = whichReplay;

    gScriptVar.pGameVarStruct->GameMode = -1;

    if (debug == 1) {
        gFrontEndVar.bExit = true;
        FeckLibSetStartMenu(-1);
    }
}

/*
================
AttractmodeCopyData

Copies the recorded race to where the replays are
================
*/
void AttractmodeCopyData(void)
{
    sReplayClass *pReplayVar = &gReplayVar;
    u32 bikeBitOffset;
    u32 bikeBitInnerOffset;
    u32 bikeBitOuterOffset;
    u32 sizeBikeBit;

    pReplayVar->countMax[0] = gAttractmodeVar.pReplay[gAttractmodeVar.which]->replayMax;
    pReplayVar->countMaxAll = gAttractmodeVar.pReplay[gAttractmodeVar.which]->replayMax;
    pReplayVar->countMaxPlayer = 0;

    pReplayVar->seed = gAttractmodeVar.pReplay[gAttractmodeVar.which]->seed;
    pReplayVar->seedPostCountdown = gAttractmodeVar.pReplay[gAttractmodeVar.which]->seedPostCountdown;
    pReplayVar->countPostCountdown = gAttractmodeVar.pReplay[gAttractmodeVar.which]->countPostCountdown;

    bikeBitOffset = gAttractmodeVar.pReplay[gAttractmodeVar.which]->bikeBitOffset;
    bikeBitInnerOffset = gAttractmodeVar.pReplay[gAttractmodeVar.which]->bikeBitInnerOffset;
    bikeBitOuterOffset = gAttractmodeVar.pReplay[gAttractmodeVar.which]->bikeBitOuterOffset;

    sizeBikeBit = pReplayVar->countMax[0] + 1;

    memcpy(pReplayVar->pReplay[0], gAttractmodeVar.pReplayData, pReplayVar->countMax[0] * sizeof(sReplay));

    // the offsets are in bytes
    memcpy(pReplayVar->pBikeBit, &gAttractmodeVar.pReplayData[bikeBitOffset / sizeof(sReplay)], sizeBikeBit);
    memcpy(pReplayVar->pBikeBitInner, &gAttractmodeVar.pReplayData[bikeBitInnerOffset / sizeof(sReplay)], sizeBikeBit);
    memcpy(pReplayVar->pBikeBitOuter, &gAttractmodeVar.pReplayData[bikeBitOuterOffset / sizeof(sReplay)], sizeBikeBit);
}

/*
================
AttractmodeEnd

Does nothing
================
*/
void AttractmodeEnd(void)
{
}
