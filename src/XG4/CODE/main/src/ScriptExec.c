// ScriptExec.c -- gives the scripts the game's functions, and runs them

#include "common.h"
#include "maths/inc/vecmat.h"
#include "XG4Camera.h"
#include "input/inc/input.h"

/*
================
ScriptExecRegisterCardSlot

Tells the script system about the functions of cardslot.c
================
*/
void ScriptExecRegisterCardSlot(void)
{
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTGETSTATE, ScriptFnCardSlotGetState);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTGETRESULT, ScriptFnCardSlotGetResult);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTFINDSAVEDGAME, ScriptFnCardSlotFindSavedGame);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTFORMATCARD, ScriptFnCardSlotFormatCard);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTCHECKFREESPACE, ScriptFnCardSlotCheckFreeSpace);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTGETSAVEINFO, ScriptFnCardSlotGetSaveInfo);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTLOAD, ScriptFnCardSlotLoad);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTSAVEGAME, ScriptFnCardSlotSaveGame);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTLOADGAME, ScriptFnCardSlotLoadGame);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTSAVECONFIG, ScriptFnCardSlotSaveConfig);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTLOADCONFIG, ScriptFnCardSlotLoadConfig);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CARDSLOTRESET, ScriptFnCardSlotReset);
}

/*
================
ScriptExecInit

Tells it about the functions of the game
================
*/
void ScriptExecInit(void)
{
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CAMERAOFFSETCHANGE, ScriptFnCameraOffsetChange);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CAMERATARGETOFFSETCHANGE, ScriptFnCameraTargetOffsetChange);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CAMERAOFFSETSPEEDCHANGE, ScriptFnCameraOffsetSpeedChange);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_NAMEENTRYFUNC, ScriptFnNameEntryFunc);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_SNDFECKSOUND, ScriptFnSndFeckSound);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_READMEMORYU32, ScriptFnReadMemoryU32);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_RACEINFOUPDATE, ScriptFnRaceInfoUpdate);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_CONTRACTSTATUS, ScriptFnContractStatus);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FILLPOINTSTEXT9, ScriptFnFillPointsText9);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_NEXTARCADETRACK, ScriptFnNextArcadeTrack);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_PREVARCADETRACK, ScriptFnPrevArcadeTrack);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_DISPLAYSTATS, ScriptFnDisplayStats);

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_FECKTERM, ScriptFnFeckTerm);

    ScriptExecRegisterCardSlot();
    FontRegisterScripts();
    InputPadRegisterScripts();
}

/*
================
ScriptExecTerm

Does nothing
================
*/
void ScriptExecTerm(void)
{
}

/*
================
ScriptExecExecuteScript

Runs a script that belongs to no object
================
*/
void ScriptExecExecuteScript(sScript *pScript)
{
    if (pScript) {
        sScriptInstance scriptInst;

        scriptInst.numObjectVars = 0;
        scriptInst.pObject = NULL;
        scriptInst.pObjectVars = NULL;

        ScriptExecute(&scriptInst, pScript);
    }
}

/*
================
ScriptFnCameraOffsetChange

Script function. It does nothing, nor do the next two
================
*/
s32 ScriptFnCameraOffsetChange(sScriptParameters *pParams)
{
    s32 cameraNo;
    sVec3 offset;

    cameraNo = pParams->uParameters.scInt[0];
    offset.x = pParams->uParameters.scFloat[1];
    offset.y = pParams->uParameters.scFloat[2];
    offset.z = pParams->uParameters.scFloat[3];

    // the function of this release takes no offset any more, and does nothing
    XG4CameraSetOffsetPos(cameraNo);

    return 1;
}

/*
================
ScriptFnCameraTargetOffsetChange

Script function
================
*/
s32 ScriptFnCameraTargetOffsetChange(sScriptParameters *pParams)
{
    s32 cameraNo;
    sVec3 offset;

    cameraNo = pParams->uParameters.scInt[0];
    offset.x = pParams->uParameters.scFloat[1];
    offset.y = pParams->uParameters.scFloat[2];
    offset.z = pParams->uParameters.scFloat[3];

    XG4CameraSetTargetOffsetPos(cameraNo);

    return 1;
}

/*
================
ScriptFnCameraOffsetSpeedChange

Script function
================
*/
s32 ScriptFnCameraOffsetSpeedChange(sScriptParameters *pParams)
{
    XG4CameraSetOffsetChangeSpeed(pParams->uParameters.scInt[0]);

    return 1;
}
