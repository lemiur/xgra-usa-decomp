// level.c -- loads, starts and ends the level of a race

#include "common.h"
#include "res/inc/res.h"
#include "xg4camera.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "utility.h"
#include "xai.h"

static void LevelIntroInit(void);
static void LevelLoad(void);
static void LevelInit(void);
static void LevelFree(void);

sLevelList gLevelList[63] = {
    { "level0.lvl", 0 },
    { "level1.lvl", 0 },
    { "level2.lvl", 0 },
    { "level3.lvl", 0 },
    { "level4.lvl", 0 },
    { "level5.lvl", 0 },
    { "level6.lvl", 0 },
    { "level7.lvl", 0 },
    { "level8.lvl", 0 },
    { "level9.lvl", 0 },
    { "level10.lvl", 0 },
    { "level11.lvl", 0 },
    { "level12.lvl", 0 },
    { "level13.lvl", 0 },
    { "level14.lvl", 0 },
    { "level15.lvl", 0 },
    { "level16.lvl", 0 },
    { "level17.lvl", 0 },
    { "level18.lvl", 0 },
    { "level19.lvl", 0 },
    { "level20.lvl", 0 },
    { "level21.lvl", 0 },
    { "level22.lvl", 0 },
    { "level23.lvl", 0 },
    { "level24.lvl", 0 },
    { "level25.lvl", 0 },
    { "level26.lvl", 0 },
    { "level27.lvl", 0 },
    { "level28.lvl", 0 },
    { "level29.lvl", 0 },
    { "level30.lvl", 0 },
    { "level31.lvl", 0 },
    { "level32.lvl", 0 },
    { "cycle0.lvl", 0 },
    { "cycle1.lvl", 0 },
    { "cycle2.lvl", 0 },
    { "cycle3.lvl", 0 },
    { "cycle4.lvl", 0 },
    { "cycle5.lvl", 0 },
    { "cycle6.lvl", 0 },
    { "cycle7.lvl", 0 },
    { "cycle8.lvl", 0 },
    { "cycle9.lvl", 0 },
    { "character0.lvl", 0 },
    { "character1.lvl", 0 },
    { "character2.lvl", 0 },
    { "character3.lvl", 0 },
    { "character4.lvl", 0 },
    { "character5.lvl", 0 },
    { "character6.lvl", 0 },
    { "character7.lvl", 0 },
    { "character8.lvl", 0 },
    { "character9.lvl", 0 },
    { "misc0.lvl", 0 },
    { "misc1.lvl", 0 },
    { "misc2.lvl", 0 },
    { "misc3.lvl", 0 },
    { "misc4.lvl", 0 },
    { "misc5.lvl", 0 },
    { "misc6.lvl", 0 },
    { "misc7.lvl", 0 },
    { "misc8.lvl", 0 },
    { "misc9.lvl", 0 }
};
u32 mikeHasCalledHisLoadFunction = 0;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
sLevelClass gLevelVar;

/*
================
LevelIntroLoad

Loads the bikes, and then goes on to the level
================
*/
static void LevelIntroLoad(u32 level)
{
    bool finished;

    finished = CycleLoadBikeRes();

    if (finished) {
        LevelIntroInit();
    }
}

/*
================
LevelIntroInit

Goes on to the level
================
*/
static void LevelIntroInit(void)
{
    GameChangeState(GAME_STATE_RACEINTRO_LOADLEVEL, __FILE__, 234);
}

/*
================
LevelIntroTerm

Does nothing
================
*/
void LevelIntroTerm(void)
{
}

/*
================
LevelLoad

Loads the level bit by bit. It is called in every frame until all is there, and starts the level then
================
*/
static void LevelLoad(void)
{
    static int tick;    // unused in the original as well
    sGameCoreRes *pCoreRes;

    pCoreRes = gGameVar.pCoreRes;    // unused in the original as well

    if (!gLevelVar.pHeader) {
        ResLoad(gLevelList[gGameVar.raceInfo.levelNo].pFilename, (void **) &gLevelVar.pHeader, 9);

        if (!gLevelVar.pHeader) {
            return;
        }
    }

    if (gLevelVar.pHeader->magicNum != 0x506C6F70) {    // "Plop"
        // an old file: the level itself, without a header
        gLevelVar.pLevelRes = (sLevel *) gLevelVar.pHeader;
        LevelIntroTerm();
        LevelInit();
        return;
    }

    if (!ResIsStreamLoaded(&gLevelVar.pHeader->pLevelRes)) {
        ResStreamLoad(gLevelVar.pHeader, (void **) &gLevelVar.pHeader->pLevelRes, NULL);
        return;
    }

    gLevelVar.pLevelRes = gLevelVar.pHeader->pLevelRes;

    if (!mikeHasCalledHisLoadFunction) {
        if (gLevelVar.pLevelRes->pTriggerData) {
            s32 bankToLoad;

            bankToLoad = (gGameVar.raceInfo.levelNo - 1) / 4;
            bankToLoad += 22;

            SndLoadBank(bankToLoad, 0);
        }

        mikeHasCalledHisLoadFunction = 1;
    }

    if (!SndAreAllBanksLoaded()) {
        return;
    }

    LevelIntroTerm();
    LevelInit();
    mikeHasCalledHisLoadFunction = 0;
}

/*
================
LevelInit

Starts everything that belongs to a level
================
*/
static void LevelInit(void)
{
    XSwapBuffers();
    XTexResetVRAM();

    WorldRenderLevelInit(0, gLevelVar.pLevelRes->pWorld, gGameVar.raceInfo.levelNo, gLevelVar.pLevelRes->pSplineAnims);
    WorldShadowLevelInit();

    HudInit();

    PlayerLevelInit();

    XG4ColLevelInit(gLevelVar.pLevelRes->pBCR);

    ParticleSystemLevelInit(NULL, XG4CameraGetMatrix(0), XG4CameraGetPos(0));
    VeffectLevelInit(gLevelVar.pLevelRes->pVeffectInstances);
    WeaponLev_Init(gLevelVar.pLevelRes->pWeaponInstances);
    VControlInstancesInit(gLevelVar.pLevelRes->pVControlInstances, 0);
    VptInstancesAdd(gLevelVar.pLevelRes->pVptInstances);

    PickupInit();

    DestructLevelInit();

    HudPlayerInit();

    ReplayInit(gGameVar.raceInfo.numHumanPlayers);

    DemoPauseInit();

    SoundLevelInit();

    CycleEnableCycles();

    DynLightingReset();

    WeatherTypeStart(1);

    VeffectSetupSpecialFullScreen();

    if (gGameVar.gameState == GAME_STATE_ATTRACTMODE_LOADLEVEL) {
        GameChangeState(GAME_STATE_ATTRACTMODE_INIT, __FILE__, 660);
    } else {
        GameChangeState(GAME_STATE_RACEINIT, __FILE__, 664);
    }

    PopupCharInit();

    TriggersInit(true);

    StartRobotInit();
}

/*
================
LevelTerm

Ends all that
================
*/
static void LevelTerm(void)
{
    StartRobotTerm();

    PopupCharTerm();

    VeffectTermSpecialFullScreen();

    WorldRenderLevelTerm();

    WorldShadowLevelTerm();
    TriggerLevelTerm();
    SoundLevelTerm();
    SoundUpdate(1);

    SoundStopMusic(0);

    DemoPauseTerm();

    ObjectLevelTerm();

    DestructLevelTerm();

    PickupTerm();

    XAIRaceTerm();

    WeaponLev_Term(gLevelVar.pLevelRes->pWeaponInstances);
    WeaponRemoveCycleWeapons();
    VeffectLevelTerm(gLevelVar.pLevelRes->pVeffectInstances);
    VControlInstancesTerm(gLevelVar.pLevelRes->pVControlInstances);
    VptInstancesTerm(gLevelVar.pLevelRes->pVptInstances);

    WeatherTerm();

    ReplayTerm();

    WeaponSubLevelTerm();

    XG4ColLevelTerm();

    HudTerm();

    PlayerLevelTerm();

    VeffectStopAll();

    ParticleSystemLevelTerm(NULL);
}

/*
================
LevelFree

Frees the level and the bikes, and goes back to the menus
================
*/
static void LevelFree(void)
{
    sGameCoreRes *pCoreRes;

    CycleFreeBikeRes();

    pCoreRes = gGameVar.pCoreRes;    // unused in the original as well

    if (gLevelVar.pHeader->magicNum == 0x506C6F70) {    // "Plop"
        s32 bankToUnLoad;

        ResStreamFree(gLevelVar.pHeader, (void **) &gLevelVar.pHeader->pLevelRes);

        bankToUnLoad = (gGameVar.raceInfo.levelNo - 1) / 4;
        bankToUnLoad += 22;

        SndUnloadBank(bankToUnLoad);
    }

    gLevelVar.pLevelRes = NULL;
    ResFree((void **) &gLevelVar.pHeader);

    GameChangeState(GAME_STATE_FRONTEND, __FILE__, 801);

    SndStopAll();

    XSwapBuffers();
    XTexResetVRAM();
}

/*
================
LevelUpdate

Loads or ends the level, whichever the game's state asks for
================
*/
s32 LevelUpdate(sGameClass *pGameVar)
{
    switch (pGameVar->gameState) {
    case GAME_STATE_PRERACE_LOADINTRO:
        LevelIntroLoad(pGameVar->raceInfo.levelNo);
        break;
    case GAME_STATE_ATTRACTMODE_LOADLEVEL:
        if (CycleLoadBikeRes()) {
            LevelLoad();
        }
        break;
    case GAME_STATE_RACEINTRO_LOADLEVEL:
        LevelLoad();
        break;
    case GAME_STATE_LEVEL_TERM:
        LevelTerm();
        LevelFree();
        break;
    case GAME_STATE_NULL:
        break;
    default:
        break;
    }

    return 0;
}
