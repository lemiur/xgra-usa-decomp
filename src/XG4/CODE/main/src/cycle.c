// cycle.c -- the cycles: creates, moves and draws them, with their effects, shield and lights

#include "common.h"
#include "xg4col/inc/xg4colprivate.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "maths/inc/qtn.h"
#include "player.h"
#include "xai.h"
#include "maths/inc/mathtrig.h"
#include "cycle.h"
#include "utility/inc/utility.h"
#include "res/inc/res.h"
#include "x/inc/xsimple_ps2.inl"
#include "xg4camera.h"
#include "x/inc/xmem_ps2.inl"
#include "input/inc/input.h"
#include "maths/inc/plane.h"

static void CycleDoRespawn(sCycle *pCycle);

sCycleClass gCycleVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
f32 *gpShieldUVMem;
sHeadlightMgr gBikeHeadlightMgr;
sFxReSpawn gFxReSpawn[4];
bool b2DModeOldZTest;
sVec3 gCurrDepthRefPoint;

f32 g111 = 0.0f;
f32 g222 = 0.0f;
f32 gSlerpRate = 0.1f;
f32 gSlerpLim = 1.0f;
f32 gLowTyreSpeed = 20.0f;
f32 gMediumTyreSpeed = 80.0f;
f32 gLowBrakeAmount = 0.2f;
f32 gMediumBrakeAmount = 0.6f;
f32 gShieldMinTheta = 0.0f;
f32 gShieldMaxTheta = 0.45f;
f32 gShieldMinBeta = 0.0f;
f32 gShieldMaxBeta = 0.75f;
f32 gRandomHitDelay = 0.001f;
s32 gGlobalNumberDecalVert = 0;
s32 gGlobalNumberDecal = 0;
sBikeShieldParms gBikeShieldParms = {
    0, 2000.0f, 5, 2.5f, 0.3f, 1.0f, 1.2f, 2.0f, { 180.0f, 200.0f, 255.0f, 255.0f },
    { 180.0f, 100.0f, 255.0f, 255.0f }, { 255.0f, 140.0f, 140.0f, 255.0f }, { 255.0f, 140.0f, 140.0f, 255.0f },
    { 0.0f, 1.0f, 0.0f }, 5, 0, { 180, 255, 180, 255 }, { 180, 255, 180, 255 }
};

sBikeExplodeParms gBikeExplodeParms = { 0, 1, 0, 0, 0.7f, 0.8f, 2.0f, { 0.0f, 0.5f, 0.0f } };
sBikeHeadlightParms gBikeHeadlightParms = { 1.0f, 1.0f, 2.0f, 2.0f, { 230, 240, 255 } };
static float gCycleModelAdjustY[3] = { -0.25f, 0.05f, -0.2f };
static float gCycleFrontForkAdjust[3] = { 0.23f, 0.22f, 0.28f };
static float gCycleRearForkAdjust[3] = { -0.23f, -0.22f, -0.28f };
sObject *pDong[10] = { NULL };
s32 gGrudgeBike[4] = { -1, -1, -1, -1 };
sVec3 gHeadlightOriginPos = { 0.0f, 0.0f, -3.0f };

// for each of the four models: the left light and the right one
f32 gBikeHeadlightPos[24] = {
    -0.14f, 1.093f, 0.754f, 0.14f, 1.093f, 0.754f,
    -0.214f, 0.595f, 0.787f, 0.214f, 0.595f, 0.787f,
    -0.096f, 1.291f, 0.65f, 0.096f, 1.291f, 0.65f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f
};

/*
================
BikeShieldMorphRow

The five vertices of a row, each between where it starts and where it ends, by the two weights in pSize
================
*/
static inline void BikeShieldMorphRow(sVec4 *pVertices, sVec4 *pSize)    // our name
{
    __asm__ __volatile__(
        "lqc2         vf1, 0x00(%1)\n"
        "lqc2         vf2, 0x10(%0)\n"
        "lqc2         vf3, 0x20(%0)\n"
        "lqc2         vf4, 0x40(%0)\n"
        "lqc2         vf5, 0x50(%0)\n"
        "lqc2         vf6, 0x70(%0)\n"
        "lqc2         vf7, 0x80(%0)\n"
        "lqc2         vf8, 0xA0(%0)\n"
        "lqc2         vf9, 0xB0(%0)\n"
        "lqc2         vf10, 0xD0(%0)\n"
        "lqc2         vf11, 0xE0(%0)\n"
        "vmulay.xyz   ACC, vf2, vf1y\n"
        "vmaddx.xyz   vf20, vf3, vf1x\n"
        "sqc2         vf20, 0x00(%0)\n"
        "vmulay.xyz   ACC, vf4, vf1y\n"
        "vmaddx.xyz   vf21, vf5, vf1x\n"
        "sqc2         vf21, 0x30(%0)\n"
        "vmulay.xyz   ACC, vf6, vf1y\n"
        "vmaddx.xyz   vf22, vf7, vf1x\n"
        "sqc2         vf22, 0x60(%0)\n"
        "vmulay.xyz   ACC, vf8, vf1y\n"
        "vmaddx.xyz   vf23, vf9, vf1x\n"
        "sqc2         vf23, 0x90(%0)\n"
        "vmulay.xyz   ACC, vf10, vf1y\n"
        "vmaddx.xyz   vf24, vf11, vf1x\n"
        "sqc2         vf24, 0xC0(%0)\n"
        : : "r"(pVertices), "r"(pSize));
}

/*
================
XDir

The X axis of a matrix
================
*/
static inline sVec3 *XDir(sMat33 *pMat)
{
    return (sVec3 *) &pMat->Xx;
}

/*
================
ZDir

The Z axis of a matrix
================
*/
static inline sVec3 *ZDir(sMat33 *pMat)
{
    return (sVec3 *) &pMat->Zx;
}

/*
================
CycleSetPos

Sets the position of a bike
================
*/
static inline void CycleSetPos(sCycle *pCycle, sVec3 *pPos)
{
    pCycle->pos = *pPos;
}

/*
================
CycleSetMat

Sets the direction of a bike
================
*/
static inline void CycleSetMat(sCycle *pCycle, sMat33 *pMat)
{
    pCycle->mat = *pMat;
}

/*
================
BikeShieldGetPoint

A point of the ellipsoid with the half axes a, b and c
================
*/
static inline void BikeShieldGetPoint(sVec3 *pPoint, f32 a, f32 b, f32 c, f32 theta, f32 beta)    // our name
{
    f32 sinbeta;
    f32 sintheta;
    f32 cosbeta;
    f32 costheta;
    s32 betaLUT;
    s32 thetaLUT;

    thetaLUT = theta * (1024.0f / (2.0f * PI));
    betaLUT = beta * (1024.0f / (2.0f * PI));

    if (thetaLUT < 0) {
        thetaLUT = 0;
    }
    if (thetaLUT > 1023) {
        thetaLUT = 1023;
    }
    if (betaLUT < 0) {
        betaLUT = 0;
    }
    if (betaLUT > 1023) {
        betaLUT = 1023;
    }

    costheta = gPSysClass.rotateTable[thetaLUT].y;
    cosbeta = gPSysClass.rotateTable[betaLUT].y;
    sintheta = gPSysClass.rotateTable[thetaLUT].x;
    sinbeta = gPSysClass.rotateTable[betaLUT].x;

    pPoint->x = a * costheta * sinbeta;
    pPoint->y = b * sintheta * sinbeta;
    pPoint->z = c * cosbeta;
}

u8 gXAICycleCounter = 0;
static bool gNoCycleRdr = false;
u32 gBikeShowLODInfo = 0;
f32 gBikeHighDis = 10.0f;
f32 gBikeMedDis = 20.0f;
f32 gBikeLowDis = 200.0f;
f32 gBikeBounceMag = 0.09f;
f32 gBikeBounceMagAdd = -0.05f;
f32 gBikeMaxPitch = 0.07f;
f32 gBikeWheelieMaxSpeedMPH = 120.0f;
f32 gBikeMaxWheelieAngle = 0.4f;
f32 gBikeWheelieRiseRate = 0.007f;
f32 gBikeWheelieFallRate = 0.01f;
f32 gBikeBlurWheelMPH = 20.0f;
u32 gBikeTeamLivery = 0;
u32 gBikeTier = 0;
u32 gBikeModel = 0;
u32 gAlterBike = 0;
u32 gBikeLODModel = 0;
u32 gBikeRiderModel = 0;
u32 gRenderClosestBikeLights = 0;
sVec2 gBikeRiderModelPos = { 0.0f, 0.0f };
f32 gFORWARDFRACTION_SCALER = 10.0f;
f32 gXAI_SPEEDSCALER = 0.5f;
u32 XAIDEBUG_STOP_AIBIKES = 0;
u32 XAIDEBUG_STOP_ALL_BIKES = 0;
s32 gBarrierHitCycleDamage = 15;
f32 AB_scale_factor = 20.0f;
f32 AB_MinSpeed = 0.02f;
f32 timeDelta = 0.0f;
u32 lastTime = 0;
s32 gShieldMaxDecal = 0;
u32 COMPUTER_SAY_TIMEDELAY = 1200;
f32 gMJARadius = 80.0f;
f32 gMJAR = 0.7f;
f32 gMJAG = 0.8f;
f32 gMJAB = 1.0f;
f32 gShieldLev1Distance = 40.0f;
f32 gShieldLev2Distance = 80.0f;
f32 gTempShieldOffset = -0.6f;
f32 gGlowColR = 10.0f;
f32 gGlowColG = 10.0f;
f32 gGlowColB = 16.0f;
f32 gGlowColRNoShield = 25.0f;
f32 gGlowColGNoShield = 10.0f;
f32 gGlowColBNoShield = 10.0f;
f32 gGlowColRInv = 25.0f;
f32 gGlowColGInv = 30.0f;
f32 gGlowColBInv = 26.0f;
f32 gReSpawnFxFadeOutSpeed = 150.0f;
f32 gExplosionFlareDecay = 0.1f;
s32 gNoHeadlight = 0;
s32 gHeadlightRot = 8000;
f32 gHeadlightScaleSize = 0.2f;
s32 gHeadlightNoBlend = 0;
s32 gHeadlightIntensity = 175;
f32 gHeadlightBoxHeight = 1.0f;
f32 gHeadlightBoxRadius = 10.0f;
s32 gHeadlightDebugDraw = 0;
f32 gBikeHeadlightFlareOffset = -0.85f;
f32 gBikeHeadlightFadeinAmount = 3.0f;
f32 gHeadlightOffset = 0.1f;
f32 gCurrDepthOffset = 0.0f;
f32 gCurrDepthDistance = 0.0f;

/*
================
_BillboardCreate

Sets the four corners of a rectangle at pPos that faces the camera
================
*/
void _BillboardCreate(sVec3 *pPos, sVec3 *pCamera, f32 width, f32 height, sVec4 *pMesh)
{
    sVec3 up;
    sVec3 side;
    sVec3 view;
    sVec3 upneg;
    sVec3 sideneg;

    Vec3_Sub(&view, pCamera, pPos);
    Vec3_Normalise(&view);

    Vec3_Set(&up, 0.0f, 1.0f, 0.0f);
    Vec3_Cross(&side, &up, &view);
    Vec3_Normalise(&side);

    Vec3_Cross(&up, &side, &view);
    Vec3_Cross(&side, &up, &view);

    Vec3_Scale(&side, width * 0.5f);
    Vec3_Scale(&up, height * 0.5f);

    upneg.x = -up.x;
    upneg.y = -up.y;
    upneg.z = -up.z;
    sideneg.x = -side.x;
    sideneg.y = -side.y;
    sideneg.z = -side.z;

    *(sVec3 *) &pMesh[0] = *pPos;
    *(sVec3 *) &pMesh[1] = *pPos;
    *(sVec3 *) &pMesh[2] = *pPos;
    *(sVec3 *) &pMesh[3] = *pPos;

    Vec3_Add((sVec3 *) &pMesh[0], (sVec3 *) &pMesh[0], &up);
    Vec3_Add((sVec3 *) &pMesh[0], (sVec3 *) &pMesh[0], &side);

    Vec3_Add((sVec3 *) &pMesh[1], (sVec3 *) &pMesh[1], &up);
    Vec3_Add((sVec3 *) &pMesh[1], (sVec3 *) &pMesh[1], &sideneg);

    Vec3_Add((sVec3 *) &pMesh[2], (sVec3 *) &pMesh[2], &upneg);
    Vec3_Add((sVec3 *) &pMesh[2], (sVec3 *) &pMesh[2], &side);

    Vec3_Add((sVec3 *) &pMesh[3], (sVec3 *) &pMesh[3], &upneg);
    Vec3_Add((sVec3 *) &pMesh[3], (sVec3 *) &pMesh[3], &sideneg);
}

/*
================
CycleTargetInit

Clears the marks on the display that point at targets
================
*/
void CycleTargetInit(sCycle *pCycle)
{
    u32 i;

    for (i = 0; i < 6; i++) {
        pCycle->targetInfo.info[i].flag = 0;
    }
    pCycle->targetInfo.targetLastTime[0] = 0;
    pCycle->targetInfo.targetLastTime[1] = 0;
    pCycle->targetInfo.targetLastTime[2] = 0;
}

/*
================
ReInitCycleSuspVars

Works out from the bike's model where the forks sit, how far the wheels are from them and how large the wheels are
================
*/
void ReInitCycleSuspVars(sCycle *pCycle)
{
    sNEWBikeXMDList *pBikeXMDList;
    sNEWSingleBikeRes *pBikeRes;
    sVec3 modelOffset;
    s32 modelNo;

    modelNo = CycleGetModel(pCycle);
    pBikeRes = gCycleVar.pBikeResource->pBikes[modelNo];
    pBikeXMDList = pBikeRes->pLODBike[BIKE_LOD_HIGH];

    Vec3_Copy(&modelOffset, (sVec3 *) &pBikeXMDList->pBody->mat.Wx);
    Vec3_Neg(&modelOffset);
    modelOffset.y += gCycleModelAdjustY[modelNo];

    Vec3_Add(&pCycle->frontForksOffset, (sVec3 *) &pBikeXMDList->pFrontFork->mat.Wx, &modelOffset);
    Vec3_Add(&pCycle->rearForksOffset, (sVec3 *) &pBikeXMDList->pBackFork->mat.Wx, &modelOffset);

    Vec3_Sub(&pCycle->frontForkWhlVec, (sVec3 *) &pBikeXMDList->pFrontWheel->mat.Wx,
            (sVec3 *) &pBikeXMDList->pFrontFork->mat.Wx);
    Vec3_Sub(&pCycle->rearForkWhlVec, (sVec3 *) &pBikeXMDList->pBackWheel->mat.Wx,
            (sVec3 *) &pBikeXMDList->pBackFork->mat.Wx);

    pCycle->frontWheelRdrRad = pBikeXMDList->pFrontWheel->mat.Wy;
    pCycle->rearWheelRdrRad = pBikeXMDList->pBackWheel->mat.Wy;

    pCycle->frontForksRestAngle = gCycleFrontForkAdjust[modelNo];
    pCycle->rearForksRestAngle = gCycleRearForkAdjust[modelNo];
}

/*
================
CycleInitConditions

Which levels have weather, and in which the big weapons don't work. The sun shines in all of them
================
*/
void CycleInitConditions(sCycle *pCycle)
{
    switch (gGameVar.raceInfo.levelNo) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 9:
    case 10:
        pCycle->bBigWeaponsDisabled = false;
        pCycle->bBikeWeather = true;
        break;
    case 21:
    case 22:
    case 23:
    case 24:
        pCycle->bBigWeaponsDisabled = false;
        pCycle->bBikeWeather = false;
        break;
    case 25:
    case 26:
    case 27:
    case 28:
        pCycle->bBigWeaponsDisabled = true;
        pCycle->bBikeWeather = true;
        break;
    default:
        pCycle->bBigWeaponsDisabled = true;
        pCycle->bBikeWeather = false;
        break;
    }
    pCycle->bBikeSunlight = true;
    pCycle->lastCLTrigger = 0;
}

/*
================
CycleCreate

Puts a new bike on the start grid, with the model, the level of tuning and the colours of its player, and its items
================
*/
void CycleCreate(sPlayer *pPlayer)
{
    sCycle *pCycle;
    sVec3 pos;
    sMat33 mat;
    sCriteria criteria;

    gCycleVar.numCycles++;

    pPlayer->cycleNo = pPlayer->playerNo;
    pCycle = &gCycleVar.cycle[pPlayer->cycleNo];

    // the criteria were set before the cycle was created
    criteria = pCycle->criteria;

    memset(pCycle, 0, sizeof(*pCycle));

    pCycle->cycleNo = pPlayer->cycleNo;
    pCycle->pPlayer = pPlayer;

    pCycle->headlightState = 0;
    if (!(gGameVar.raceInfo.levelNo & 1)) {
        pCycle->headlightState = 1;
    }

    pCycle->criteria = criteria;

    XAIGetGridMat(pCycle->cycleNo, &mat);
    pos = *XAIGetGridPos(pCycle->cycleNo);

    CycleSetModel(pCycle, pPlayer->bikeNo - 1);
    CycleSetSubModel(pCycle, pPlayer->bikeEvo - 1);
    CycleSetLivery(pCycle, pPlayer->team);

    pCycle->engineSoundNum = -1;
    pCycle->sfxShieldHitLoop = -1;
    pCycle->sfxItemSource = -1;
    pCycle->sfxSurfaceSound = -1;
    pCycle->sfxMasterSource = -1;
    pCycle->sfxSkidSource = -1;
    pCycle->sfxSkidSound = -1;
    pCycle->sfxSkidVol = 0;
    pCycle->sfxScrapeSource = -1;
    Vec3_Zero(&pCycle->sfxShieldHitPos);

    pCycle->team = pPlayer->team;

    PhysicsInitCycle(pCycle, &pos, &mat);

    ReInitCycleSuspVars(pCycle);

    Vec3_Copy(&pCycle->pos, &pos);
    Vec3_Copy(&pCycle->lastpos, &pos);

    pCycle->pCycleResVeffect =
            gCycleVar.pBikeResource->pBikes[CycleGetModel(pCycle)]->pVeffectRes[CycleGetLivery(pCycle)];

    if (pPlayer->playerType == PLAYER_AI) {
        pCycle->cameraNum = -1;
    } else {
        pCycle->cameraNum = pCycle->cycleNo;
    }

    Criteria_Init(pCycle);

    CycleVeffectInit(pCycle);
    CycleWeaponInit(pCycle);
    CycleStatusInit(pCycle);
    CycleEnvInit(pCycle);
    CycleTargetInit(pCycle);

    pCycle->status.renderModel = 1;

    MemBlockAllocLo((memHandle *) &pCycle->items.pPrimary, sizeof(sWeaponHeld));
    MemBlockAllocLo((memHandle *) &pCycle->items.pSecondary, sizeof(sWeaponHeld));

    ItemsCycleInit(&pCycle->items, pCycle->cycleNo, pCycle->team);

    pCycle->pAIBike = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    CycleInitConditions(pCycle);

    gCycleVar.cycleToKill = -1;
}

/*
================
XAI_Physics_ReInitCycle

Hands a bike that has followed its spline over to the physics, with its place, direction and speed
================
*/
void XAI_Physics_ReInitCycle(sCycle *pCycle, sAIBikeDetails *pBikeDetails)
{
    sPhysics *pPhysics;
    sVec3 temp;

    pPhysics = &pCycle->physics;

    if (!pCycle->status.alive) {
        pPhysics->controlMode = PHYSICS_CONTROL_ON;
        pPhysics->basePos = pBikeDetails->pos;

        Mat33_IsUnit(&pBikeDetails->mat);    // the answer isn't used
        pPhysics->baseMat = pBikeDetails->mat;
        pPhysics->renderMat = pBikeDetails->mat;

        // BUG: clears the front wheel's contact twice and leaves the rear wheel's
        pPhysics->bFrontWheelContact = false;
        Vec3_Set(&pPhysics->frontWheelContactNorm, 0.0f, 0.0f, 0.0f);
        pPhysics->bFrontWheelContact = false;
        Vec3_Set(&pPhysics->rearWheelContactNorm, 0.0f, 0.0f, 0.0f);

        pPhysics->trackColType = TRACK_ROAD;

        Vec3_ScaleCopy(&temp, (sVec3 *) &pBikeDetails->mat.Zx, pBikeDetails->currentSpeed);
        pPhysics->baseVel = temp;

        pPhysics->oldBasePos = pPhysics->basePos;

        pPhysics->speed = Vec3_Len(&pPhysics->baseVel);

        Vec3_MulMat(&pPhysics->frontWheelPos, &pPhysics->frontWheelOffset, &pPhysics->baseMat);
        Vec3_AddEq(&pPhysics->frontWheelPos, &pPhysics->basePos);

        Vec3_MulMat(&pPhysics->rearWheelPos, &pPhysics->rearWheelOffset, &pPhysics->baseMat);
        Vec3_AddEq(&pPhysics->rearWheelPos, &pPhysics->basePos);
    }
}

/*
================
CycleClearInput

Lets go of all controls
================
*/
void CycleClearInput(sCycleInput *pInput)
{
    pInput->changeView = 0;
    pInput->firePrimary = 0;
    pInput->fireSecondary = 0;
    pInput->dump = 0;
    pInput->oldWeaponSelect = false;
    pInput->oldDump = false;
    pInput->pitch = 0;
    pInput->steer = 0;
    pInput->thrust = 0;
}

/*
================
CycleSlerpAim

Turns the direction in which the weapons point towards the bike's own, a part of the way each time. pRetMat gets the direction between the two
================
*/
void CycleSlerpAim(sCycle *pCycle, sMat33 *pRetMat)
{
    sQtn qtnOld;
    sQtn qtnNew;

    if (pCycle->slerpAim.updateMats) {
        sVec3 src = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
        sVec3 dst = { 0.0f, 0.0f, 1.0f };    // unused in the original as well
        sVec3 delta;    // unused in the original as well

        Mat33_Copy(&pCycle->slerpAim.targetMat, &pCycle->physics.baseMat);

        pCycle->slerpAim.updateMats = 0;
    }

    Qtn_FromMat(&qtnNew, &pCycle->slerpAim.targetMat);

    pCycle->slerpAim.slerp += gSlerpRate * pCycle->slerpAim.slerpRateMod;

    if (pCycle->slerpAim.slerp >= 0.9999f) {
        pCycle->slerpAim.slerp = 1.0f;
        pCycle->slerpAim.updateMats = 1;
    }

    Qtn_FromMat(&qtnOld, &pCycle->slerpAim.sourceMat);
    Qtn_Slerp(&qtnNew, &qtnOld, &qtnNew, pCycle->slerpAim.slerp);
    Qtn_ToMat(pRetMat, &qtnNew);

    if (pCycle->slerpAim.updateMats) {
        Mat33_Copy(&pCycle->slerpAim.sourceMat, &pCycle->slerpAim.targetMat);
        pCycle->slerpAim.slerp = 0.0f;
    }
}

/*
================
CycleUpdatePosMat

Moves a bike: along its spline while it has no physics, otherwise from what the physics has worked out for the body, the wheels, the forks and the
weapon
================
*/
void CycleUpdatePosMat(sCycle *pCycle)
{
    sMat33 mat;
    sMat33 m33;    // unused in the original as well
    sMat33 mat2;
    sVec3 offset;
    sVec3 pos;    // unused in the original as well
    sVec3 v1;    // unused in the original as well
    sVec3 v2;    // unused in the original as well
    sVec3 w1;    // unused in the original as well
    sVec3 w2;    // unused in the original as well
    static bool AINULL = false;    // unused in the original as well
    sPlayer *pPlayer;
    sAIBikeDetails *pBikeDetails;

    pPlayer = PlayerGetPlayer(pCycle->cycleNo);
    pBikeDetails = &gAIVar.raceAIBikeDetails[pPlayer->cycleNo];

    if (gAIVar.dFreezeBikes) {
        gXG4CameraVar.XG4Camera[0].cycleNo = gXAI_CYCLE_NUM;
    }

    XAI_UpdateSecondaryWeapons(pCycle->cycleNo);

    if (XAIBikeIsDead(pCycle)) {
        if (XAI_InitDeadBike(pCycle)) {
            return;
        }
    }

    pCycle->physics.controlMode = XAIBikeUsesPhysics(pCycle);

    pCycle->lastpos.x = pCycle->pos.x;
    pCycle->lastpos.y = pCycle->pos.y;
    pCycle->lastpos.z = pCycle->pos.z;

    CycleAICheckAILOD(pCycle);

    if (pCycle->physics.controlMode == PHYSICS_CONTROL_OFF) {
        // the bike follows its spline
        CycleSetPos(pCycle, &pBikeDetails->pos);
        CycleSetMat(pCycle, &pBikeDetails->mat);

        pCycle->physics.speed = pBikeDetails->currentSpeed * gXAI_SPEEDSCALER;
    } else {
        f32 fwdspeed;

        // the wheels turn with the speed along the bike
        fwdspeed = Vec3_Dot(&pCycle->physics.baseVel, ZDir(&pCycle->physics.baseMat));

        pCycle->frontWheelRot += fwdspeed / pCycle->frontWheelRdrRad;
        pCycle->frontWheelRot -= (int) (pCycle->frontWheelRot / DEG2RAD(360.0f)) * DEG2RAD(360.0f);

        pCycle->rearWheelRot += fwdspeed / pCycle->rearWheelRdrRad;
        pCycle->rearWheelRot -= (int) (pCycle->rearWheelRot / DEG2RAD(360.0f)) * DEG2RAD(360.0f);

        {
            sVec3 frontWhlPos;
            sVec3 frontSuspPos;    // unused in the original as well
            sVec3 rearWhlPos;
            sVec3 rearSuspPos;    // unused in the original as well
            sMat33 m33;

            // the bike leans about the point where it stands, not about its middle
            Mat33_SetRotZFloat(&mat, pCycle->physics.leanAngle);
            Mat33_Mul(&pCycle->mat, &mat, &pCycle->physics.bodyMat);

            Vec3_Sub(&offset, &pCycle->physics.bodyPos, &pCycle->physics.basePos);
            Vec3_MulMatTransp(&offset, &offset, &pCycle->physics.bodyMat);
            Vec3_MulMat(&offset, &offset, &pCycle->mat);
            Vec3_Add(&pCycle->pos, &pCycle->physics.basePos, &offset);

            // the forks point at the wheels
            Vec3_Sub(&frontWhlPos, &pCycle->physics.frontWheelPos, &pCycle->physics.bodyPos);
            Vec3_MulMatTransp(&frontWhlPos, &frontWhlPos, &pCycle->physics.bodyMat);
            frontWhlPos.y += pCycle->frontWheelRdrRad - BIKE_WHEEL_RADIUS;
            Vec3_Sub(&offset, &frontWhlPos, &pCycle->frontForksOffset);
            pCycle->frontForksAngle = -atan2f(offset.y, offset.z);
            pCycle->frontForksAngle -= pCycle->frontForksRestAngle;

            Vec3_Sub(&rearWhlPos, &pCycle->physics.rearWheelPos, &pCycle->physics.bodyPos);
            Vec3_MulMatTransp(&rearWhlPos, &rearWhlPos, &pCycle->physics.bodyMat);
            rearWhlPos.y += pCycle->rearWheelRdrRad - BIKE_WHEEL_RADIUS;
            Vec3_Sub(&offset, &rearWhlPos, &pCycle->rearForksOffset);
            pCycle->rearForksAngle = atan2f(offset.y, -offset.z);
            pCycle->rearForksAngle -= pCycle->rearForksRestAngle;

            CycleSlerpAim(pCycle, &mat2);

            Mat33_SetRotXFloat(&m33, pCycle->pitch * 1.8f);
            Mat33_Mul(&pCycle->weaponInfo.mat, &m33, &mat2);
            Mat33_Copy(&pCycle->weaponInfo.matTarget, &pCycle->weaponInfo.mat);

            // a target turns the weapon towards it
            if (pCycle->items.target != -1 || pCycle->items.targetOld != pCycle->items.target) {
                Mat33_SetRotXYZ(&m33, -pCycle->items.targetLocalOffset.y * 8192.0f, pCycle->items.targetLocalOffset.x * 8192.0f, 0);

                if (pCycle->items.targetMode == 2) {
                    Mat33_Mul(&pCycle->weaponInfo.mat, &m33, &pCycle->weaponInfo.matTarget);
                } else {
                    Mat33_Mul(&pCycle->weaponInfo.mat, &m33, &pCycle->physics.bodyMat);
                }
            }
        }

        CycleAI(pCycle);

        Criteria_Update(pCycle, CRITERIA_SPEED);
    }
}

/*
================
CycleAICheckAILOD

Switches a bike without physics over to physics when a camera is near, and moves it along its spline otherwise
================
*/
void CycleAICheckAILOD(sCycle *pCycle)
{
    sPlayer *pPlayer = NULL;
    sAIBikeDetails *pBikeDetails = NULL;

    if (gLevelVar.pLevelRes->pAINodes) {
        pPlayer = PlayerGetPlayer(pCycle->cycleNo);
        pBikeDetails = &gAIVar.raceAIBikeDetails[pPlayer->cycleNo];

        // a bike that only follows its spline gets physics when a camera comes near
        if (pCycle->physics.controlMode == PHYSICS_CONTROL_OFF) {
            if (XAI_CheckCamera2Cycle_InsideTargetDistance(pCycle, gXAI_MIN_BIKE2CAMERA_DIST)) {
                pBikeDetails->bikeFlags = BIKE_FLAG_PHYSICS;

                pCycle->physics.speed = pBikeDetails->currentSpeed;

                pBikeDetails->track_normal.x = 0.0f;
                pBikeDetails->track_normal.y = 0.0f;
                pBikeDetails->track_normal.z = 0.0f;

                XAI_Physics_ReInitCycle(pCycle, pBikeDetails);
            }

            if (pCycle->physics.controlMode == PHYSICS_CONTROL_OFF) {
                XAIBikeSplineUpdateCommon2(pCycle, pBikeDetails, pBikeDetails->pLastNode, pBikeDetails->pTargetNode);
            }
        }
    }
}

/*
================
CycleAI

Finds the bike's place on the track's spline, or says that the level has none
================
*/
void CycleAI(sCycle *pCycle)
{
    sPlayer *pPlayer = NULL;
    sAIBikeDetails *pBikeDetails = NULL;

    pPlayer = PlayerGetPlayer(pCycle->cycleNo);
    pBikeDetails = &gAIVar.raceAIBikeDetails[pPlayer->cycleNo];

    if (pCycle->physics.controlMode != PHYSICS_CONTROL_OFF) {
        static bool AINULL = false;

        if (!pBikeDetails->pTargetNode || !pBikeDetails->pLastNode || !gLevelVar.pLevelRes->pAINodes) {
            if (!AINULL) {
                DebugPrintf(0xDFFFFFFF, "\n!!! AI NODES ARE NULL!!!!");
                DebugPrintf(0xDFFFFFFF, "\n!!! AI NODES ARE NULL!!!!");
                DebugPrintf(0xDFFFFFFF, "\n!!! AI NODES ARE NULL!!!!");
                AINULL = true;
            }
        } else if (!XAIDEBUG_STOP_AIBIKES) {
            XAIGet_t_Pos(pCycle, pBikeDetails, &pCycle->physics.basePos);
        }
    }
}

/*
================
CycleEnableCycles

Gives all bikes physics and shows them
================
*/
void CycleEnableCycles(void)
{
    u32 cycleNo;

    for (cycleNo = 0; cycleNo < CycleGetNumCycles(); cycleNo++) {
        CycleGetCycle(cycleNo)->physics.controlMode = PHYSICS_CONTROL_ON;
        CycleGetCycle(cycleNo)->status.renderModel = 1;
    }
    gXAICycleCounter = 0;
}

/*
================
XAI_UpdateCycleCounter

Goes on to the next bike that is still in the race
================
*/
void XAI_UpdateCycleCounter(u32 numCycles)
{
    u32 start;
    u32 dead_bikes;

    start = gXAICycleCounter;
    dead_bikes = 0;

    gXAICycleCounter = gXAICycleCounter < numCycles - 1 ? gXAICycleCounter + 1 : 0;

    // skip the bikes that are out of the race
    while (CycleGetCycle(gXAICycleCounter)->status.alive == CYCLE_DEAD) {
        dead_bikes++;
        if (dead_bikes >= numCycles) {
            gXAICycleCounter = start;
            break;
        }

        gXAICycleCounter = gXAICycleCounter < numCycles - 1 ? gXAICycleCounter + 1 : 0;
    }
}

/*
================
CycleUpdateCycles

Updates all bikes: input, physics, position, tasks, what they know about one another, weapons, items and energy
================
*/
void CycleUpdateCycles(u32 timeDeltaUS)
{
    u32 cycleNo;
    u32 numCycles;
    sCycle *pCycle;

    if (gGameVar.gameState == GAME_STATE_COUNTDOWN || gGameVar.gameState == GAME_STATE_RACE
            || gGameVar.gameState == GAME_STATE_ATTRACTMODE) {
        u32 freeze;

        numCycles = CycleGetNumCycles();

        if (!gAIVar.dFreezeBikes || !XAIDEBUG_STOP_ALL_BIKES) {
            freeze = XAIDEBUG_STOP_AIBIKES == 1;

            for (cycleNo = 0; cycleNo < numCycles; cycleNo++) {
                if (!freeze || cycleNo == gXAI_CYCLE_NUM || cycleNo < gGameVar.raceInfo.numHumanPlayers) {
                    pCycle = CycleGetCycle(cycleNo);

                    PlayerUpdateInput(pCycle->pPlayer);

                    CyclePitchUpdate(pCycle);
                }
            }

            PhysicsCycleControl(timeDeltaUS);

            gAIVar.bikePhysicsBitfield = 0;

            for (cycleNo = 0; cycleNo < numCycles; cycleNo++) {
                if (!freeze || cycleNo == gXAI_CYCLE_NUM) {
                    pCycle = CycleGetCycle(cycleNo);

                    CycleUpdatePosMat(pCycle);

                    Criteria_CheckInRange(pCycle);
                }
            }

            XAI_CheckGrudgeTimers();

            // one computer bike per frame looks around, the players' bikes do in every frame
            XAI_UpdateCycleCounter(numCycles);

            if (gXAICycleCounter >= gGameVar.raceInfo.numHumanPlayers) {
                XAICalcBike2BikeInfo(gXAICycleCounter);
            }

            for (cycleNo = 0; cycleNo < gGameVar.raceInfo.numHumanPlayers; cycleNo++) {
                XAICalcBike2BikeInfo(cycleNo);
            }

            XAI_PlayerDistanceChecks(gXAICycleCounter, 40000.0f);

            gUpdateNearest_t_pos_Counter++;

            if (gUpdateNearest_t_pos_Counter >= numCycles) {
                gUpdateNearest_t_pos_Counter = 1;
            }
        }

        if (gGameVar.gameState != GAME_STATE_COUNTDOWN) {
            for (cycleNo = 0; cycleNo < numCycles; cycleNo++) {
                sCycle *pBike = CycleGetCycle(cycleNo);

                CycleWeaponUpdate(pBike, gGameVar.gameTimeMS);

                CycleItemsAction(pBike, gGameVar.gameTimeMS);

                CycleStatusUpdate(pBike, gGameVar.gameTimeMS);

                CycleEnvUpdate(pBike, gGameVar.gameTimeMS);

                if (gCycleVar.cycleToKill == cycleNo) {
                    CycleKill(pBike, 0, gGameVar.gameTimeMS);
                    gCycleVar.cycleToKill = -1;
                }

                if (pBike->delayedRespawn) {
                    pBike->delayedRespawn++;

                    if (pBike->delayedRespawn > 150) {
                        pBike->delayedRespawn = 0;

                        CycleDoRespawn(pBike);
                    }
                }
            }
        }

        if (gBikeExplodeParms.killBike) {
            pCycle = CycleGetCycle(0);
            gBikeExplodeParms.killBike = 0;
            CycleKill(pCycle, -1, gGameVar.gameTimeMS);
        }
    }
}

/*
================
CyclePitchUpdate

Lets the pitch of the bike follow the stick
================
*/
void CyclePitchUpdate(sCycle *pCycle)
{
    f32 desiredPitch;
    f32 pitchDelta;

    desiredPitch = pCycle->input.pitch * gBikeMaxPitch / 127.0f;
    pitchDelta = (desiredPitch - pCycle->pitch) * 0.1f;

    pCycle->pitch += pitchDelta;
}

/*
================
CycleGetGlows

How many glows the engines of this model have
================
*/
u8 CycleGetGlows(sCycle *pCycle)
{
    switch (pCycle->SubModel) {
    case 0:
        switch (pCycle->Model) {
        case 0:
            return 6;
        case 1:
            return 2;
        case 2:
            return 2;
        }
        break;
    case 1:
        switch (pCycle->Model) {
        case 0:
            return 10;
        case 1:
            return 6;
        case 2:
            return 4;
        }
        break;
    case 2:
        switch (pCycle->Model) {
        case 0:
            return 16;
        case 1:
            return 7;
        case 2:
            return 6;
        }
        break;
    }
    return 0;
}

/*
================
CycleVeffectInit

Starts the effects that a bike always has, and clears the others
================
*/
void CycleVeffectInit(sCycle *pCycle)
{
    s32 ct;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    gAIDEBUG_BreakPoint = 0;

    if (pCycle->pCycleResVeffect->pHeadlights) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pHeadlights->num; ct++) {
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pHeadlights->vr + ct;
            pCycle->veffectInfo.pHeadlight[ct] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, &pCycleVR2->offset,
                    &norm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pHeadlight[ct], 0);
        }
    }

    if (pCycle->pCycleResVeffect->pEngineTrailLeft) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineTrailLeft->num; ct++) {
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pEngineTrailLeft->vr + ct;
            pCycle->veffectInfo.pEngineTrailLeft[ct] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, &pCycleVR2->offset,
                    &norm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pEngineTrailLeft[ct], 0);
        }
    }

    if (pCycle->pCycleResVeffect->pEngineTrailRight) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineTrailRight->num; ct++) {
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pEngineTrailRight->vr + ct;
            pCycle->veffectInfo.pEngineTrailRight[ct] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, &pCycleVR2->offset,
                    &norm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pEngineTrailRight[ct], 0);
        }
    }

    if (pCycle->pCycleResVeffect->pEngineGlow) {
        u8 numGlows;

        numGlows = CycleGetGlows(pCycle);

        for (ct = 0; ct < numGlows; ct++) {
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pEngineGlow->vr + ct;
            pCycle->veffectInfo.pEngineGlow[ct] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, &pCycleVR2->offset,
                    &norm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pEngineGlow[ct], 0);
        }
    }

    if (pCycle->pCycleResVeffect->pExplosion) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pExplosion->num; ct++) {
            pCycle->veffectInfo.pExplosion[ct] = NULL;
        }
    }

    for (ct = 0; ct < 2; ct++) {
        pCycle->veffectInfo.pTyreMark[ct] = NULL;
    }

    for (ct = 0; ct < 2; ct++) {
        pCycle->veffectInfo.pDust[ct] = NULL;
    }
    pCycle->veffectInfo.oldDustMtl = 0;

    for (ct = 0; ct < 2; ct++) {
        pCycle->veffectInfo.pSpray[ct] = NULL;
    }
    pCycle->veffectInfo.oldSprayMtl = 0;

    for (ct = 0; ct < 2; ct++) {
        pCycle->veffectInfo.pOilTrail[ct] = NULL;
    }

    for (ct = 0; ct < 1; ct++) {
        pCycle->veffectInfo.pFire[ct] = NULL;
    }

    for (ct = 0; ct < 3; ct++) {
        pCycle->veffectInfo.pSoundbarrier[ct] = NULL;
    }

    for (ct = 0; ct < 3; ct++) {
        pCycle->veffectInfo.pSparks[ct] = NULL;
    }

    for (ct = 0; ct < 2; ct++) {
        pCycle->veffectInfo.pBoost[ct] = NULL;
    }

    pCycle->veffectInfo.sparksLanding = 0;
    pCycle->veffectInfo.sparksWorld = 0;
    pCycle->veffectInfo.sparksWorldSide = 0;
    pCycle->veffectInfo.sparksBike = 0;
    pCycle->veffectInfo.sparksBikeSide = 0;
    pCycle->veffectInfo.oldSparkFW = 0;
    pCycle->veffectInfo.oldSparkRW = 0;
    pCycle->veffectInfo.speedStripTint = 1.0f;
    pCycle->veffectInfo.pickupTint = 1.0f;
    pCycle->veffectInfo.soundbarrierTint = 0.0f;
    pCycle->veffectInfo.soundbarrierWakeTint = 0.0f;
}

/*
================
CycleVeffectSoundbarrier

The effects near the speed of sound: the bike shakes from 600 to 750 mph, and beyond that it draws a wake behind it
================
*/
void CycleVeffectSoundbarrier(sCycle *pCycle, u32 time)
{
    f32 speed;
    f32 speedPercent;
    sVec3 norm = { 0.0f, 0.0f, 1.0f };

    speedPercent = 0.0f;
    speed = pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale);

    // close to the speed of sound the bike shakes
    if (!pCycle->status.soundbarrierLocalPre) {
        if (speed >= 600.0f && speed < 750.0f) {
            sVec3 norm = { 0.0f, 0.0f, 1.0f };
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pSoundbarrier->vr + 2;

            pCycle->status.soundbarrierLocalPre = 1;
            pCycle->status.sbWobble.time = time + pCycle->status.sbWobble.timeLimit;
            pCycle->status.sbWobble.rotXDest = RandomGetNDRange2(0, pCycle->status.sbWobble.amplitude * 2.0f) - pCycle->status.sbWobble.amplitude;
            pCycle->status.sbWobble.rotYDest = RandomGetNDRange2(0, pCycle->status.sbWobble.amplitude * 2.0f) - pCycle->status.sbWobble.amplitude;
            pCycle->status.sbWobble.rotZDest = RandomGetNDRange2(0, pCycle->status.sbWobble.amplitude * 2.0f) - pCycle->status.sbWobble.amplitude;
            pCycle->status.sbWobble.rotXSrc = 0.0f;
            pCycle->status.sbWobble.rotYSrc = 0.0f;
            pCycle->status.sbWobble.rotZSrc = 0.0f;
            pCycle->status.sbWobble.rotX = 0.0f;
            pCycle->status.sbWobble.rotY = 0.0f;
            pCycle->status.sbWobble.rotZ = 0.0f;

            if (!pCycle->veffectInfo.pSoundbarrier[2]) {
                Vec3_MulMat(&norm, &norm, &pCycle->mat);

                pCycle->veffectInfo.pSoundbarrier[2] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, NULL, &norm, VEFFECT_PARENT_CYCLE,
                        &pCycle->veffectInfo.pSoundbarrier[2], 0);
                pCycle->veffectInfo.soundbarrierTint = 1.0f;
            }
        }
    } else {
        if (speed < 600.0f) {
            pCycle->status.soundbarrierLocalPre = 0;
        } else if (speed > 750.0f) {
            speedPercent = 1.0f;
            pCycle->status.soundbarrierLocalPre = 0;
        } else {
            speedPercent = (speed - 600.0f) / 150.0f;
            if (speedPercent > 1.0f) {
                speedPercent = 1.0f;
            }

            // the faster, the wider and the quicker
            pCycle->status.sbWobble.amplitude = speedPercent * 200.0f;
            pCycle->status.sbWobble.timeLimit = (s32) (80.0f - speedPercent * 50.0f);

            if (time < pCycle->status.sbWobble.time) {
                f32 percent;

                percent = 1.0f - (f32) (s32) (pCycle->status.sbWobble.time - time) / (s32) pCycle->status.sbWobble.timeLimit;

                pCycle->status.sbWobble.rotX = pCycle->status.sbWobble.rotXSrc * (1.0f - percent) + pCycle->status.sbWobble.rotXDest * percent;
                pCycle->status.sbWobble.rotY = pCycle->status.sbWobble.rotYSrc * (1.0f - percent) + pCycle->status.sbWobble.rotYDest * percent;
                pCycle->status.sbWobble.rotZ = pCycle->status.sbWobble.rotZSrc * (1.0f - percent) + pCycle->status.sbWobble.rotZDest * percent;
            } else {
                pCycle->status.sbWobble.time = time + pCycle->status.sbWobble.timeLimit;
                pCycle->status.sbWobble.rotXSrc = pCycle->status.sbWobble.rotXDest;
                pCycle->status.sbWobble.rotYSrc = pCycle->status.sbWobble.rotYDest;
                pCycle->status.sbWobble.rotZSrc = pCycle->status.sbWobble.rotZDest;
                pCycle->status.sbWobble.rotXDest = (s16) RandomGetNDRange2(0,
                        pCycle->status.sbWobble.amplitude * 2.0f) - pCycle->status.sbWobble.amplitude;
                pCycle->status.sbWobble.rotYDest = (s16) RandomGetNDRange2(0,
                        pCycle->status.sbWobble.amplitude * 2.0f) - pCycle->status.sbWobble.amplitude;
                pCycle->status.sbWobble.rotZDest = (s16) RandomGetNDRange2(0,
                        pCycle->status.sbWobble.amplitude * 2.0f) - pCycle->status.sbWobble.amplitude;
            }
        }
    }

    if (speed > 600.0f) {
        if (pCycle->veffectInfo.pSoundbarrier[2]) {
            pCycle->veffectInfo.soundbarrierTint = speedPercent;
            pCycle->veffectInfo.pSoundbarrier[2]->pPsys[0]->tint = pCycle->veffectInfo.soundbarrierTint;
            pCycle->veffectInfo.pSoundbarrier[2]->pPsys[1]->tint = pCycle->veffectInfo.soundbarrierTint;
        }
    } else if (pCycle->veffectInfo.pSoundbarrier[2]) {
        VeffectRemove(pCycle->veffectInfo.pSoundbarrier[2]);
        pCycle->veffectInfo.pSoundbarrier[2] = NULL;
        pCycle->veffectInfo.soundbarrierTint = 0.0f;
    }

    // the wake behind a bike that is faster than sound
    if (!pCycle->veffectInfo.pSoundbarrier[0]
            && pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) >= 750.0f) {
        sCycleVR2 *pCycleVR2;

        pCycleVR2 = &pCycle->pCycleResVeffect->pSoundbarrier->vr + 1;
        pCycle->veffectInfo.pSoundbarrier[0] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, &pCycleVR2->offset,
                &norm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pSoundbarrier[0], 0);
    }

    if (speed > 600.0f && pCycle->veffectInfo.pSoundbarrier[0]) {
        speedPercent = (speed - 600.0f) / 150.0f;
        if (speedPercent > 1.0f) {
            speedPercent = 1.0f;
        }

        pCycle->veffectInfo.soundbarrierWakeTint = speedPercent;
        pCycle->veffectInfo.pSoundbarrier[0]->pPsys[0]->tint = pCycle->veffectInfo.soundbarrierWakeTint;
    }

    if (pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) < 600.0f
            && pCycle->veffectInfo.pSoundbarrier[0]) {
        VeffectRemove(pCycle->veffectInfo.pSoundbarrier[0]);
        pCycle->veffectInfo.pSoundbarrier[0] = NULL;
    }
}

/*
================
CycleVeffectSparks

Sparks when the bike scrapes along a wall or comes down leaning
================
*/
void CycleVeffectSparks(sCycle *pCycle, u32 time)
{
    u32 sparksLandingDir;

    // the bike scrapes along a wall
    if (!pCycle->veffectInfo.pSparks[0] && pCycle->veffectInfo.sparksWorld) {
        sVec3 pos;
        sCycleVR2 *pCycleVR2;
        sVec3 barHit;
        s32 i;

        pCycleVR2 = &pCycle->pCycleResVeffect->pSparks->vr;

        if (pCycle->veffectInfo.sparksWorldSide == 1) {
            switch (pCycle->Model) {
            case 0:
                pos.x = 0.35f;
                break;
            case 1:
                pos.x = 0.35f;
                break;
            case 2:
                pos.x = 0.25f;
                break;
            }
        } else {
            switch (pCycle->Model) {
            case 0:
                pos.x = -0.35f;
                break;
            case 1:
                pos.x = -0.35f;
                break;
            case 2:
                pos.x = -0.25f;
                break;
            }
        }
        pos.y = 0.0f;
        pos.z = -1.0f;

        pCycle->veffectInfo.pSparks[0] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, &pos,
                &pCycle->veffectInfo.sparksWorldNorm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pSparks[0], VEFFECT_FLAG_KEEP_POINTER);

        for (i = 0; i < 5; i++) {
            _BikeShieldHit(pCycle, NULL, &barHit);
        }

        CycleDamageReceive(pCycle, gBarrierHitCycleDamage, 0, -1, -1, NULL);
    }

    if (pCycle->veffectInfo.pSparks[0] && !pCycle->veffectInfo.sparksWorld) {
        VeffectRemove(pCycle->veffectInfo.pSparks[0]);
        pCycle->veffectInfo.pSparks[0] = NULL;
    }

    // a wheel has just come down: sparks for 50 frames when the bike is steered to a side
    if (((!pCycle->veffectInfo.oldSparkRW && pCycle->physics.bRearWheelContact)
            || (!pCycle->veffectInfo.oldSparkFW && pCycle->physics.bFrontWheelContact)) && gGameVar.gameTimeMS > 2000) {
        if (PlayerGetPlayer(pCycle->cycleNo)->inputType == PLAYER_HUMAN) {
            InputPadPlayEffect(pCycle->cycleNo, PAD_EFFECT_IMPACT, 255, 0);
        }

        if (ABS(pCycle->physics.steering) < 0.2f) {
            pCycle->veffectInfo.sparksLanding = 0;
        } else if (pCycle->physics.steering < -0.2f) {
            pCycle->veffectInfo.sparksLanding = 50;
            sparksLandingDir = 0;
        } else if (pCycle->physics.steering > 0.2f) {
            pCycle->veffectInfo.sparksLanding = 50;
            sparksLandingDir = 1;
        }
    } else if (pCycle->veffectInfo.sparksLanding) {
        pCycle->veffectInfo.sparksLanding--;
    }

    if (!pCycle->veffectInfo.pSparks[1] && !pCycle->veffectInfo.pSparks[2] && pCycle->veffectInfo.sparksLanding) {
        sVec3 pos = { 0.0f, -0.8f, 0.0f };
        sVec3 norm = { 0.0f, 1.0f, 0.0f };
        sCycleVR2 *pCycleVR2;

        if (sparksLandingDir == 0) {
            pCycleVR2 = &pCycle->pCycleResVeffect->pSparks->vr;
            pos.x = -0.2f;
            pCycle->veffectInfo.pSparks[1] = VeffectAdd((u32) pCycleVR2[1].pVeffect, pCycle, &pos, &norm, VEFFECT_PARENT_CYCLE,
                    &pCycle->veffectInfo.pSparks[1], VEFFECT_FLAG_KEEP_POINTER);
        } else if (sparksLandingDir == 1) {
            pCycleVR2 = &pCycle->pCycleResVeffect->pSparks->vr;
            pos.x = 0.2f;
            pCycle->veffectInfo.pSparks[2] = VeffectAdd((u32) pCycleVR2[2].pVeffect, pCycle, &pos, &norm, VEFFECT_PARENT_CYCLE,
                    &pCycle->veffectInfo.pSparks[2], VEFFECT_FLAG_KEEP_POINTER);
        }
    }

    if (pCycle->veffectInfo.pSparks[1] && !pCycle->veffectInfo.sparksLanding) {
        VeffectRemove(pCycle->veffectInfo.pSparks[1]);
        pCycle->veffectInfo.pSparks[1] = NULL;
    }

    if (pCycle->veffectInfo.pSparks[2] && !pCycle->veffectInfo.sparksLanding) {
        VeffectRemove(pCycle->veffectInfo.pSparks[2]);
        pCycle->veffectInfo.pSparks[2] = NULL;
    }

    pCycle->veffectInfo.oldSparkFW = pCycle->physics.bFrontWheelContact;
    pCycle->veffectInfo.oldSparkRW = pCycle->physics.bRearWheelContact;
}

/*
================
CycleVeffectBoost

The effects of the speed strips on the track and of the speed item
================
*/
void CycleVeffectBoost(sCycle *pCycle, u32 time)
{
    if (gGameVar.raceInfo.raceSubType == CAREER_RACE_NOTURBO) {
        return;
    }

    // the speed strips on the track
    if (!pCycle->veffectInfo.pBoost[0] && pCycle->physics.trackColType == TRACK_SPEED_STRIP && pCycle->physics.speed > 0.1f) {
        sVec3 norm = { 0.0f, 0.0f, 1.0f };
        sCycleVR2 *pCycleVR2;

        pCycleVR2 = &pCycle->pCycleResVeffect->pBoost->vr;
        Vec3_MulMat(&norm, &norm, &pCycle->mat);
        pCycle->veffectInfo.pBoost[0] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, NULL, &norm, VEFFECT_PARENT_CYCLE,
                &pCycle->veffectInfo.pBoost[0], 0);
        pCycle->veffectInfo.speedStripTint = 1.0f;
    }

    if (pCycle->veffectInfo.pBoost[0]) {
        u32 removed;

        removed = 0;

        if (pCycle->physics.trackColType == TRACK_SPEED_STRIP && pCycle->physics.speed > 0.1f) {
            pCycle->veffectInfo.speedStripTint = 1.0f;
        } else {
            pCycle->veffectInfo.speedStripTint -= 0.01f;
            if (pCycle->veffectInfo.speedStripTint <= 0.0f) {
                VeffectRemove(pCycle->veffectInfo.pBoost[0]);
                pCycle->veffectInfo.pBoost[0] = NULL;
                removed = 1;
            }
        }

        if (!removed) {
            pCycle->veffectInfo.pBoost[0]->pPsys[0]->tint = pCycle->veffectInfo.speedStripTint;
            pCycle->veffectInfo.pBoost[0]->pPsys[1]->tint = pCycle->veffectInfo.speedStripTint;
        }
    }

    // the speed item
    if (!pCycle->veffectInfo.pBoost[1] && pCycle->items.speedIncreaseValue != 0.0f) {
        sVec3 norm = { 0.0f, 0.0f, 1.0f };
        sCycleVR2 *pCycleVR2;

        pCycleVR2 = &pCycle->pCycleResVeffect->pBoost->vr;
        Vec3_MulMat(&norm, &norm, &pCycle->mat);
        pCycle->veffectInfo.pBoost[1] = VeffectAdd((u32) pCycleVR2[1].pVeffect, pCycle, NULL, &norm, VEFFECT_PARENT_CYCLE,
                &pCycle->veffectInfo.pBoost[1], 0);
        pCycle->veffectInfo.pickupTint = 1.0f;
    }

    if (pCycle->items.speedIncreaseValue != 0.0f) {
        if (pCycle->items.speedIncrease == 1) {
            pCycle->veffectInfo.pickupTint = pCycle->items.speedIncreaseValue * 2.0f / 55.0f;
            if (pCycle->veffectInfo.pickupTint > 1.0f) {
                pCycle->veffectInfo.pickupTint = 1.0f;
            }
        } else {
            pCycle->veffectInfo.pickupTint = pCycle->items.speedIncreaseValue / 55.0f;
        }

        pCycle->veffectInfo.pBoost[1]->pPsys[0]->tint = pCycle->veffectInfo.pickupTint;
        pCycle->veffectInfo.pBoost[1]->pPsys[1]->tint = pCycle->veffectInfo.pickupTint;
    }

    if (pCycle->veffectInfo.pBoost[1] && pCycle->items.speedIncreaseValue == 0.0f) {
        VeffectRemove(pCycle->veffectInfo.pBoost[1]);
        pCycle->veffectInfo.pBoost[1] = NULL;
    }
}

/*
================
CycleVeffectDust

The dust behind a bike on ground that has some, more the faster it goes
================
*/
void CycleVeffectDust(sCycle *pCycle)
{
    s32 ct;
    s32 whichDust;
    s32 onDust;
    sVec3 dustOffset = { 0.0f, -1.0f, -0.6f };

    onDust = 0;

    if (!gLevelVar.pLevelRes->pVControlInstances) {
        return;
    }

    if (!gLevelVar.pLevelRes->pVControlInstances->numDust) {
        return;
    }

    if (pCycle->physics.trackColType >= 10 && pCycle->physics.trackColType < 26) {
        whichDust = pCycle->physics.trackColType - 10;
        onDust = 1;
    }

    if ((gGameVar.raceInfo.levelNo == 15 || gGameVar.raceInfo.levelNo == 16) && pCycle->physics.trackColType == 7) {
        whichDust = 0;
        onDust = 1;
    }

    if (onDust) {
        f32 valueRate = 0.0f;

        if (pCycle->physics.speed != 0.0f) {
            valueRate = pCycle->physics.speed * 2.0f;
        }

        if (!pCycle->veffectInfo.pDust[0]) {
            sVec3 norm;
            sVeffectRes **ppDustRes;
            sVeffectRes *pDustRes;

            ppDustRes = gLevelVar.pLevelRes->pVControlInstances->ppVeffectDust;
            pDustRes = ppDustRes[whichDust];

            if (pDustRes) {
                // BUG: the normal that is put right here isn't the one that the effect gets
                Vec3_Copy(&norm, &pCycle->physics.rearWheelContactNorm);
                if (pCycle->physics.rearWheelContactNorm.x == 0.0f && pCycle->physics.rearWheelContactNorm.y == 0.0f
                        && pCycle->physics.rearWheelContactNorm.z == 0.0f) {
                    norm.y = 1.0f;
                }

                pCycle->veffectInfo.pDust[0] = VeffectAdd((u32) pDustRes, pCycle, &dustOffset,
                        &pCycle->physics.rearWheelContactNorm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pDust[0], VEFFECT_FLAG_KEEP_POINTER);
            } else {
                pCycle->veffectInfo.oldDustMtl = pCycle->physics.trackColType;
                return;
            }
        } else if (pCycle->veffectInfo.oldDustMtl != pCycle->physics.trackColType) {
            // other ground: stop the old dust, the new one starts in the next frame
            for (ct = 0; ct < 2; ct++) {
                if (pCycle->veffectInfo.pDust[ct]) {
                    VeffectStop(pCycle->veffectInfo.pDust[ct], 0);
                }
            }

            pCycle->veffectInfo.oldDustMtl = pCycle->physics.trackColType;
            return;
        }

        if (valueRate > 1.0f) {
            valueRate = 1.0f;
        }
        if (valueRate < 0.0f && pCycle->physics.speed > 0.1f) {
            valueRate = 0.0f;
        }

        VeffectUpdateParams(pCycle->veffectInfo.pDust[0], 0, valueRate, 1);

        if (pCycle->physics.speed < 0.25f) {
            pCycle->veffectInfo.pDust[0]->pPsys[0]->tint = 1.0f - (0.25f - pCycle->physics.speed) * 4.0f;
        } else {
            pCycle->veffectInfo.pDust[0]->pPsys[0]->tint = 1.0f;
        }
    } else {
        for (ct = 0; ct < 2; ct++) {
            if (pCycle->veffectInfo.pDust[ct]) {
                VeffectStop(pCycle->veffectInfo.pDust[ct], 0);
            }
        }
    }

    pCycle->veffectInfo.oldDustMtl = pCycle->physics.trackColType;
}

/*
================
CycleVeffectSpray

Only notes the ground the bike is on: the spray itself is gone
================
*/
void CycleVeffectSpray(sCycle *pCycle)
{
    sVec3 sprayOffset = { 0.0f, 0.3f, -1.3f };    // unused in the original as well

    if (!gLevelVar.pLevelRes->pVControlInstances) {
        return;
    }

    if (!gLevelVar.pLevelRes->pVControlInstances->numSpray) {
        return;
    }

    {
        sVec3 norm;    // unused in the original as well

        pCycle->veffectInfo.oldSprayMtl = pCycle->physics.trackColType;
    }
}

/*
================
CycleVeffectTyreMarks

The marks that hard braking, sliding and spinning wheels leave on the track. Those of the front wheel only when the bike slides
================
*/
void CycleVeffectTyreMarks(sCycle *pCycle)
{
    f32 abrasion;
    f32 forwardSpeed;

    abrasion = 0.0f;
    forwardSpeed = Vec3_Dot(ZDir(&pCycle->physics.baseMat), &pCycle->physics.baseVel);    // not used

    // hard braking, sliding sideways and spinning wheels leave marks
    if (pCycle->physics.rawcombothrust < -0.8f) {
        abrasion = MAX(ABS(pCycle->physics.rawcombothrust + 0.8f) * 5.0f, abrasion);
    }
    if (pCycle->physics.bSlipping) {
        abrasion = MAX(Vec3_Dot(XDir(&pCycle->physics.baseMat), &pCycle->physics.baseVel) * 8.0f, abrasion);
    }
    if (pCycle->physics.bWheelSpin) {
        abrasion = MAX(abrasion, 0.5f);
    }

    if (abrasion > 0.125f) {
        if (!pCycle->veffectInfo.pTyreMark[0]) {
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pTyreMark->vr;
            pCycle->veffectInfo.pTyreMark[0] = VeffectAdd((u32) pCycleVR2->pVeffect, NULL, &pCycleVR2->offset,
                    &pCycle->physics.rearWheelContactNorm, 3, &pCycle->veffectInfo.pTyreMark[0], 0);
            if (!pCycle->veffectInfo.pTyreMark[0]) {
                return;
            }
            pCycle->veffectInfo.pTyreMark[0]->lifetime = -4.0f;
        }
        Vec3_Copy(&pCycle->veffectInfo.pTyreMark[0]->pos, &pCycle->physics.rearWheelContactPos);
        Vec3_Copy(&pCycle->veffectInfo.pTyreMark[0]->norm, &pCycle->physics.rearWheelContactNorm);
        pCycle->veffectInfo.pTyreMark[0]->misc = MIN(abrasion, 1.0f) * 0.25f;
    } else if (pCycle->veffectInfo.pTyreMark[0]) {
        pCycle->veffectInfo.pTyreMark[0]->lifetime = 10.0f;
        pCycle->veffectInfo.pTyreMark[0] = NULL;
    }

    if (abrasion > 0.125f && pCycle->physics.bSlipping) {
        if (!pCycle->veffectInfo.pTyreMark[1]) {
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pTyreMark->vr;
            pCycle->veffectInfo.pTyreMark[1] = VeffectAdd((u32) pCycleVR2->pVeffect, NULL, &pCycleVR2->offset,
                    &pCycle->physics.frontWheelContactNorm, 3, &pCycle->veffectInfo.pTyreMark[1], 0);
            if (!pCycle->veffectInfo.pTyreMark[1]) {
                return;
            }
            pCycle->veffectInfo.pTyreMark[1]->lifetime = -4.0f;
        }
        Vec3_Copy(&pCycle->veffectInfo.pTyreMark[1]->pos, &pCycle->physics.frontWheelContactPos);
        Vec3_Copy(&pCycle->veffectInfo.pTyreMark[1]->norm, &pCycle->physics.frontWheelContactNorm);
        pCycle->veffectInfo.pTyreMark[1]->misc = MIN(abrasion, 1.0f) * 0.2f;
    } else if (pCycle->veffectInfo.pTyreMark[1]) {
        pCycle->veffectInfo.pTyreMark[1]->lifetime = 10.0f;
        pCycle->veffectInfo.pTyreMark[1] = NULL;
    }
}

/*
================
CycleVeffectOilTrail

The trail of a bike that has oil on its tyres
================
*/
void CycleVeffectOilTrail(sCycle *pCycle, u32 time)
{
    if (pCycle->env.oil) {
        if (time < pCycle->env.oil) {
            if (!pCycle->veffectInfo.pOilTrail[0]) {
                sCycleVR2 *pCycleVR2;

                pCycleVR2 = &pCycle->pCycleResVeffect->pOilTrail->vr;
                pCycle->veffectInfo.pOilTrail[0] = VeffectAdd((u32) pCycleVR2->pVeffect, NULL, &pCycleVR2->offset,
                        &pCycle->physics.rearWheelContactNorm, 3, NULL, 0);
            }
            Vec3_Copy(&pCycle->veffectInfo.pOilTrail[0]->pos, &pCycle->physics.rearWheelContactPos);
            Vec3_Copy(&pCycle->veffectInfo.pOilTrail[0]->norm, &pCycle->physics.rearWheelContactNorm);
            pCycle->veffectInfo.pOilTrail[0]->misc = 0.125f;
        } else if (time > pCycle->env.oil) {
            pCycle->env.oil = 0;
            if (pCycle->veffectInfo.pOilTrail[0]) {
                VeffectRemove(pCycle->veffectInfo.pOilTrail[0]);
                pCycle->veffectInfo.pOilTrail[0] = NULL;
            }
        }
    }
}

/*
================
CycleVeffectFire

The fire on a burning bike
================
*/
void CycleVeffectFire(sCycle *pCycle, u32 time)
{
    if (pCycle->env.fire) {
        if (!pCycle->veffectInfo.pFire[0]) {
            sCycleVR2 *pCycleVR2;

            pCycleVR2 = &pCycle->pCycleResVeffect->pFire->vr;
            pCycle->veffectInfo.pFire[0] = VeffectAdd((u32) pCycleVR2->pVeffect, pCycle, &pCycleVR2->offset,
                    &pCycle->physics.rearWheelContactNorm, VEFFECT_PARENT_CYCLE, &pCycle->veffectInfo.pFire[0], 0);
        } else if (time >= pCycle->env.fire - 300) {
            f32 tint;

            // the fire fades away in its last 0.3 seconds
            tint = (time - (pCycle->env.fire - 300)) / 300.0f;
            tint = 1.0f - tint;
            if (tint < 0.0f) {
                tint = 0.0f;
            }
            pCycle->veffectInfo.pFire[0]->pPsys[0]->tint = tint;
        }

        if (time >= pCycle->env.fire) {
            pCycle->env.fire = 0;
            if (pCycle->veffectInfo.pFire[0]) {
                VeffectRemove(pCycle->veffectInfo.pFire[0]);
                pCycle->veffectInfo.pFire[0] = NULL;
            }
        }
    }
}

/*
================
CycleVeffectUpdate

Updates the effects of all bikes, and lets those that are out of the race burn, explode and disappear
================
*/
void CycleVeffectUpdate(u32 time)
{
    u32 cycle;
    f32 currentSpeed;    // set, but not used

    timeDelta = (time - lastTime) * 0.000001f;
    lastTime = time;

    gShieldMaxDecal = 0;

    for (cycle = 0; cycle < CycleGetNumCycles(); cycle++) {
        sCycle *pCycle;

        pCycle = CycleGetCycle(cycle);

        // a bike that is out of the race burns, blows up and disappears
        if (pCycle->status.alive) {
            if (pCycle->status.alive == CYCLE_DYING) {
                if (pCycle->status.explosion.active) {
                    if (!pCycle->status.dyingState) {
                        if (time > pCycle->status.dyingTime || pCycle->veffectInfo.sparksWorld) {
                            _BikeExplosionSmoking_Stop(pCycle);
                            _BikeExplosionExplode_Start(pCycle, time);

                            pCycle->status.dyingTime = time + 5000;
                            pCycle->status.dyingState = 1;

                            pCycle->physics.controlMode = PHYSICS_CONTROL_OFF;

                            if (pCycle->cycleNo < gPlayerVar.numHumanPlayers) {
                                sVec3 pos = { 2.0f, 18.0f, -30.0f };

                                Vec3_MulMat(&pos, &pos, &pCycle->mat);
                                Vec3_Add(&pos, &pos, &pCycle->pos);
                                XG4CameraSetMode(pCycle->cycleNo, XG4CAMERA_MODE_RACEOVER, pCycle->cycleNo, &pos, &pCycle->mat);
                            }

                            pCycle->status.renderModel = 0;
                        }
                    }

                    if (pCycle->status.dyingState == 1) {
                        if (pCycle->cycleNo >= gGameVar.raceInfo.numHumanPlayers) {
                            pCycle->status.dyingTime = time;
                        }

                        if (time >= pCycle->status.dyingTime) {
                            if (pCycle->status.alive != CYCLE_DEAD) {
                                pCycle->status.alive = CYCLE_DEAD;
                                gAIVar.numBikesAlive--;
                                XAIUpdateRacePos(0);
                            }

                            pCycle->status.explosion.active = 0;
                            pCycle->physics.controlMode = PHYSICS_CONTROL_OFF;
                        }
                    }
                }
            }

            _BikeExplosionUpdate(pCycle, time);

            _BikeShieldUpdate(pCycle, timeDelta);
            _BikeReSpawnFxUpdate(timeDelta);

            gShieldMaxDecal += pCycle->shield.numDecal;

            continue;
        }

        if (gBikeShieldParms.gRandomHit) {
            if (pCycle->shield.globTime >= pCycle->shield.randHitLastTime + gRandomHitDelay) {
                sVec3 hitPoint;

                _BikeShieldHit(pCycle, NULL, &hitPoint);
                pCycle->shield.randHitLastTime = pCycle->shield.globTime;
            }

            pCycle->shield.globTime += time;
        }

        if (pCycle->items.invincible != 0.0f && !gBikeShieldParms.gRandomHit) {
            if (pCycle->shield.globTime >= pCycle->shield.randHitLastTime + gRandomHitDelay
                    && pCycle->shield.numDecal < 5) {
                sVec3 hitPoint;

                _BikeShieldHit(pCycle, NULL, &hitPoint);
                pCycle->shield.randHitLastTime = pCycle->shield.globTime;
            }

            pCycle->shield.globTime += time;
        }

        _BikeShieldUpdate(pCycle, timeDelta);
        gShieldMaxDecal += pCycle->shield.numDecal;
        _BikeReSpawnFxUpdate(timeDelta);

        CycleVeffectDust(pCycle);

        CycleVeffectTyreMarks(pCycle);

        CycleVeffectOilTrail(pCycle, time);

        CycleVeffectFire(pCycle, time);

        CycleVeffectSoundbarrier(pCycle, time);

        CycleVeffectSparks(pCycle, time);

        CycleVeffectBoost(pCycle, time);

        if (VeffectCheckCameraVisibility(pCycle)) {
            sPlayer *pPlayer;
            u8 ct;

            pPlayer = PlayerGetPlayer(pCycle->cycleNo);

            // BUG: ends the update for the bikes behind this one too
            if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].bikeFlags & BIKE_FLAG_START_SPLINE) {
                return;
            }

            // the glow below takes its size from the thrust and not from this speed
            if (pPlayer && pPlayer->playerType == PLAYER_HUMAN) {
                currentSpeed = pCycle->physics.speed;
            } else {
                currentSpeed = gAIVar.raceAIBikeDetails[pCycle->cycleNo].currentSpeed;
            }

            // the engines glow with the thrust
            if (pCycle->pCycleResVeffect->pEngineGlow) {
                for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineGlow->num; ct++) {
                    if (pCycle->veffectInfo.pEngineGlow[ct]) {
                        pCycle->veffectInfo.pEngineGlow[ct]->misc = MIN(pCycle->physics.thrust, 1.0f) * 0.5f + 0.5f;
                        pCycle->veffectInfo.pEngineGlow[ct]->misc2 = MIN(pCycle->physics.thrust, 1.0f) * 0.5f + 0.75f;
                    }
                }
            }

            if (pCycle->pCycleResVeffect->pEngineTrailLeft) {
                for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineTrailLeft->num; ct++) {
                    if (pCycle->veffectInfo.pEngineTrailLeft[ct]) {
                        pCycle->veffectInfo.pEngineTrailLeft[ct]->misc = MIN(pCycle->physics.thrust, 1.0f);
                    }
                }
            }

            if (pCycle->pCycleResVeffect->pEngineTrailRight) {
                for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineTrailRight->num; ct++) {
                    if (pCycle->veffectInfo.pEngineTrailRight[ct]) {
                        pCycle->veffectInfo.pEngineTrailRight[ct]->misc = MIN(pCycle->physics.thrust, 1.0f);
                    }
                }
            }
        } else {
            currentSpeed = 0.0f;    // a guess: something without an effect stood here
        }
    }
}

/*
================
CycleVeffectTerm

Ends all effects of a bike
================
*/
void CycleVeffectTerm(sCycle *pCycle)
{
    s32 ct;

    if (pCycle->pCycleResVeffect->pHeadlights) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pHeadlights->num; ct++) {
            if (pCycle->veffectInfo.pHeadlight[ct]) {
                VeffectStop(pCycle->veffectInfo.pHeadlight[ct], 0);
            }
        }
    }

    if (pCycle->pCycleResVeffect->pBrakelights) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pBrakelights->num; ct++) {
            if (pCycle->veffectInfo.pBrakeLights[ct]) {
                VeffectStop(pCycle->veffectInfo.pBrakeLights[ct], 0);
            }
        }
    }

    if (pCycle->pCycleResVeffect->pEngineGlow) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineGlow->num; ct++) {
            if (pCycle->veffectInfo.pEngineGlow[ct]) {
                VeffectStop(pCycle->veffectInfo.pEngineGlow[ct], 0);
            }
        }
    }

    if (pCycle->pCycleResVeffect->pEngineConeLeft) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineConeLeft->num; ct++) {
            if (pCycle->veffectInfo.pEngineConeLeft[ct]) {
                VeffectStop(pCycle->veffectInfo.pEngineConeLeft[ct], 0);
            }
        }
    }

    if (pCycle->pCycleResVeffect->pEngineConeRight) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineConeRight->num; ct++) {
            if (pCycle->veffectInfo.pEngineConeRight[ct]) {
                VeffectStop(pCycle->veffectInfo.pEngineConeRight[ct], 0);
            }
        }
    }

    if (pCycle->pCycleResVeffect->pEngineTrailLeft) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineTrailLeft->num; ct++) {
            if (pCycle->veffectInfo.pEngineTrailLeft[ct]) {
                VeffectStop(pCycle->veffectInfo.pEngineTrailLeft[ct], 0);
            }
        }
    }

    if (pCycle->pCycleResVeffect->pEngineTrailRight) {
        for (ct = 0; ct < pCycle->pCycleResVeffect->pEngineTrailRight->num; ct++) {
            if (pCycle->veffectInfo.pEngineTrailRight[ct]) {
                VeffectStop(pCycle->veffectInfo.pEngineTrailRight[ct], 0);
            }
        }
    }

    for (ct = 0; ct < 2; ct++) {
        if (pCycle->veffectInfo.pTyreMark[ct]) {
            VeffectStop(pCycle->veffectInfo.pTyreMark[ct], 0);
        }
    }

    for (ct = 0; ct < 3; ct++) {
        if (pCycle->veffectInfo.pSoundbarrier[ct]) {
            VeffectStop(pCycle->veffectInfo.pSoundbarrier[ct], 0);
        }
    }

    for (ct = 0; ct < 3; ct++) {
        if (pCycle->veffectInfo.pSparks[ct]) {
            VeffectStop(pCycle->veffectInfo.pSparks[ct], 0);
        }
    }

    for (ct = 0; ct < 2; ct++) {
        if (pCycle->veffectInfo.pBoost[ct]) {
            VeffectStop(pCycle->veffectInfo.pBoost[ct], 0);
        }
    }

    for (ct = 0; ct < 2; ct++) {
        if (pCycle->veffectInfo.pDust[ct]) {
            VeffectStop(pCycle->veffectInfo.pDust[ct], 0);
        }
    }

    for (ct = 0; ct < 2; ct++) {
        if (pCycle->veffectInfo.pSpray[ct]) {
            VeffectStop(pCycle->veffectInfo.pSpray[ct], 0);
        }
    }
}

/*
================
CycleWeaponInit

Clears what the weapons of others do to this bike
================
*/
void CycleWeaponInit(sCycle *pCycle)
{
    u32 ct;

    for (ct = 0; ct < 8; ct++) {
        pCycle->weaponInfo.empHitMe[ct] = 0;
    }
    pCycle->weaponInfo.empHitMeTotal = 0;
    pCycle->weaponInfo.canFire = 0;
    pCycle->weaponInfo.lockBikes = 0;
    pCycle->weaponInfo.smokeHitMe = 0;
    pCycle->weaponInfo.smokeHitMePlayers = 0;
    pCycle->weaponInfo.pSmokeVeffect = NULL;
    pCycle->weaponInfo.leeched = -1;
    pCycle->weaponInfo.reAim = 0;
}

/*
================
CycleWeaponUpdate

Chooses targets and items, and fires. A bike of the computer decides here whether to
================
*/
void CycleWeaponUpdate(sCycle *pCycle, u32 time)
{
    if (!pCycle->items.active) {
        return;
    }

    if (pCycle->status.alive) {
        return;
    }

    if (pCycle->cycleNo >= gGameVar.raceInfo.numHumanPlayers) {
        if (XAIWeaponBikeTargets(pCycle->cycleNo, 1) != -1) {
            XAI_WeaponsFireTimerSet(pCycle->cycleNo);
        }
        XAI_SelectSecondaryWeaponOthers(pCycle);
    }

    pCycle->status.underAttack = -1;

    ItemsNewTarget(&pCycle->items, pCycle->cycleNo);

    WeaponControls(pCycle->items.pPrimary, pCycle->pPlayer->playerNo, &pCycle->input, 0, time);

    ItemsSecondarySelect(&pCycle->items, pCycle->pPlayer->playerNo, &pCycle->input, time);

    WeaponControls(pCycle->items.pSecondary, pCycle->pPlayer->playerNo, &pCycle->input, 1, time);
}

/*
================
CycleWeaponTerm

Removes the weapons that are in use
================
*/
void CycleWeaponTerm(sCycle *pCycle, s32 mode)
{
    if (pCycle->items.pPrimary->active && pCycle->items.pPrimary->pWeapon) {
        WeaponRemove(pCycle->items.pPrimary, 0, mode);
    }

    if (pCycle->items.pSecondary->active && pCycle->items.pSecondary->pWeapon) {
        WeaponRemove(pCycle->items.pSecondary, 0, mode);
    }
}

/*
================
CycleItemsAction

Lets the items work that take some time: full shield, full weapon, more speed and invincibility
================
*/
void CycleItemsAction(sCycle *pCycle, u32 time)
{
    // the race has started: the weapons work from here on
    if (time > gItemsVar.activateTime && pCycle->items.whichPrimary != ITEM_NONE) {
        if (!pCycle->items.active && pCycle == CycleGetCycle(0)) {
            SoundBikeComputerSay(55, 0, 1);
        }

        pCycle->items.active = 1;
    }

    if (pCycle->items.pSecondary->active && !pCycle->items.pSecondary->pWeapon && pCycle->items.pSecondary->fired) {
        pCycle->items.secondaryHeld = pCycle->items.secondaryHeldNext;
        pCycle->items.secondaryHeldNext = -1;
        pCycle->items.secondaryActive = 0;
        pCycle->items.pSecondary->active = 0;
    }

    if (pCycle->items.fullShield) {
        if (time > pCycle->items.fullShieldTimeStep) {
            pCycle->items.fullShieldTimeStep = time + 200;
            pCycle->status.shieldEnergy += pCycle->status.shieldMax * 0.1f;

            if (pCycle->status.shieldEnergy > pCycle->status.shieldMax) {
                pCycle->status.shieldEnergy = pCycle->status.shieldMax;
                pCycle->items.fullShield = 0;
                pCycle->items.secondaryHeld = pCycle->items.secondaryHeldNext;
                pCycle->items.secondaryHeldNext = -1;
                pCycle->items.secondaryActive = 0;
            }
        }
    }

    if (pCycle->items.fullWeapon) {
        if (time > pCycle->items.fullWeaponTimeStep) {
            pCycle->items.fullWeaponTimeStep = time + 200;
            pCycle->status.weaponEnergy += pCycle->status.weaponMax * 0.1f;

            if (pCycle->status.weaponEnergy > pCycle->status.weaponMax) {
                pCycle->status.weaponEnergy = pCycle->status.weaponMax;
                pCycle->items.fullWeapon = 0;
                pCycle->items.secondaryHeld = pCycle->items.secondaryHeldNext;
                pCycle->items.secondaryHeldNext = -1;
                pCycle->items.secondaryActive = 0;
            }
        }
    }

    // more speed: 1 rises for a second, 2 holds, 3 falls in the last second
    if (pCycle->items.speedIncrease) {
        if (pCycle->items.speedIncrease == 1) {
            if (time < pCycle->items.speedIncreaseTimeRamp) {
                f32 percentage;

                percentage = 1.0f - (pCycle->items.speedIncreaseTimeRamp - time) / 1000.0f;
                pCycle->items.speedIncreaseValue = percentage * 55.0f;
            } else {
                pCycle->items.speedIncreaseValue = 55.0f;
                pCycle->items.speedIncrease = 2;
                pCycle->items.speedIncreaseTimeRamp = pCycle->items.speedIncreaseTime - 1000;
            }
        }

        if (pCycle->items.speedIncrease == 2) {
            if (time >= pCycle->items.speedIncreaseTimeRamp) {
                pCycle->items.speedIncrease = 3;
            }
        }

        if (pCycle->items.speedIncrease == 3) {
            if (time < pCycle->items.speedIncreaseTime) {
                f32 percentage;

                percentage = (pCycle->items.speedIncreaseTime - time) / 1000.0f;
                pCycle->items.speedIncreaseValue = percentage * 55.0f;
            } else {
                SoundItemSpeedUpEnd(pCycle);
                pCycle->items.speedIncreaseValue = 0.0f;
                pCycle->items.speedIncrease = 0;
                pCycle->items.secondaryHeld = pCycle->items.secondaryHeldNext;
                pCycle->items.secondaryHeldNext = -1;
                pCycle->items.secondaryActive = 0;
            }
        }
    }

    if (pCycle->items.invincible != 0.0f) {
        if (time > pCycle->items.invincibleTime) {
            SoundItemInvincibleEnd(pCycle);
            pCycle->items.invincible = 0.0f;
            pCycle->items.invincibleTime = 0;
            pCycle->items.secondaryHeld = pCycle->items.secondaryHeldNext;
            pCycle->items.secondaryHeldNext = -1;
            pCycle->items.secondaryActive = 0;
        }
    }
}

/*
================
CycleCriteriaSet

Gives a bike a task
================
*/
void CycleCriteriaSet(s32 cycleNo, u32 criteriaTask, sCriteriaValues *pCriteriaValues)
{
    sCycle *pCycle;

    pCycle = &gCycleVar.cycle[cycleNo];
    pCycle->criteria.info.task = criteriaTask;

    if (pCriteriaValues) {
        pCycle->criteria.info.value.target.U32 = pCriteriaValues->target.U32;
    } else {
        pCycle->criteria.info.value.target.U32 = 0;
    }

    Criteria_Init(pCycle);
}

/*
================
CycleStatusUpdate

Updates the energy of a bike, also when another one leeches it, damage from the scenery, and for a player the sound barrier and the speed strips
================
*/
void CycleStatusUpdate(sCycle *pCycle, u32 time)
{
    if (!time) {
        return;
    }

    if (pCycle->status.alive) {
        return;
    }

    if (!pCycle->physics.bFrontWheelContact && !pCycle->physics.bRearWheelContact) {
        s32 sceneryCol;

        sceneryCol = DestructColTemp(&pCycle->pos);
        if (sceneryCol != -1) {
            DestructDamageReceive(sceneryCol, 2000.0f, 0, pCycle->cycleNo);

            CycleDamageReceive(pCycle, 300.0f, 0, -1, -1, NULL);

            if (pCycle->pPlayer->playerType == PLAYER_HUMAN && !gGameVar.bIsReplay) {
                XG4CameraShakeSet(&gXG4CameraVar.XG4Camera[pCycle->cycleNo].shake, 600, 3, 1200, 40, 0, 0, time);
            }
        }
    }

    pCycle->status.shieldEnergy += pCycle->status.shieldRegen;
    if (pCycle->status.shieldEnergy > pCycle->status.shieldMax) {
        pCycle->status.shieldEnergy = pCycle->status.shieldMax;
    }

    pCycle->status.weaponEnergy += pCycle->status.weaponRegen;
    if (pCycle->status.weaponEnergy > pCycle->status.weaponMax) {
        pCycle->status.weaponEnergy = pCycle->status.weaponMax;
    }

    // another bike takes this one's energy
    if (pCycle->weaponInfo.leeched != -1 && !pCycle->status.alive) {
        sCycle *pLeecher;
        f32 damage;

        pLeecher = CycleGetCycle(pCycle->weaponInfo.leeched);
        damage = pCycle->status.shieldMax * 0.001f;
        CycleDamageReceive(pCycle, damage, 0, pCycle->weaponInfo.leeched, 17, NULL);

        damage = pCycle->status.weaponMax * 0.001f;
        pCycle->status.weaponEnergy -= damage;
        if (pCycle->status.weaponEnergy < 0.0f) {
            pCycle->status.weaponEnergy = 0.0f;
        }

        pLeecher->status.weaponEnergy += damage;
        pLeecher->status.shieldEnergy += damage;
        if (pLeecher->status.weaponEnergy > pLeecher->status.weaponMax) {
            pLeecher->status.weaponEnergy = pLeecher->status.weaponMax;
        }
        if (pLeecher->status.shieldEnergy > pLeecher->status.shieldMax) {
            pLeecher->status.shieldEnergy = pLeecher->status.shieldMax;
        }
    }

    if (gGameVar.bIsReplay) {
        return;
    }

    if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        if (!pCycle->status.soundbarrier) {
            if (pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) >= 750.0f) {
                pCycle->status.soundbarrier = SoundbarrierStart(pCycle->cycleNo, time);
                pCycle->status.soundbarrierShutdown = 10;
            }
        } else {
            if (pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) < 700.0f) {
                if (pCycle->status.soundbarrierShutdown) {
                    pCycle->status.soundbarrierShutdown--;
                } else {
                    pCycle->status.soundbarrier = SoundbarrierStop(pCycle->cycleNo, time);
                }
            }

            if (pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale) >= 750.0f
                    && gSoundbarrierVar.control[pCycle->cycleNo].stopRequest) {
                pCycle->status.soundbarrier = SoundbarrierStart(pCycle->cycleNo, time);
                pCycle->status.soundbarrierShutdown = 10;
            }
        }

        SoundbarrierControl(pCycle->cycleNo, time);

        if (pCycle->pPlayer->playerType == PLAYER_HUMAN && gGameVar.raceInfo.raceSubType != CAREER_RACE_NOTURBO) {
            if (pCycle->physics.trackColType == TRACK_SPEED_STRIP && pCycle->physics.speed > 0.1f) {
                pCycle->status.speedstrip = SoundbarrierStripStart(pCycle->cycleNo, time);
            } else if (pCycle->status.speedstrip) {
                pCycle->status.speedstrip = SoundbarrierStripStop(pCycle->cycleNo, time);
            }

            SoundbarrierStripControl(pCycle->cycleNo, time);
        }

        if (pCycle->pPlayer->playerType == PLAYER_HUMAN && gGameVar.raceInfo.raceSubType != CAREER_RACE_NOTURBO) {
            SoundbarrierBoostControl(pCycle->cycleNo, pCycle->items.speedIncreaseValue / 55.0f, time);
        }

        if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
            SoundbarrierControlFOV(pCycle->cycleNo);
        }
    }
}

/*
================
CycleEnvInit

Clears fire, oil, water and steam
================
*/
void CycleEnvInit(sCycle *pCycle)
{
    pCycle->env.fire = 0;
    pCycle->env.oil = 0;
    pCycle->env.water = 0;
    pCycle->env.steam = 0;

    pCycle->env.firePercent = 1.0f;
}

/*
================
Cycle_SetAttackIndex

Notes who attacks this bike, and whom that bike attacks
================
*/
void Cycle_SetAttackIndex(sCycle *pCycle, s32 who)
{
    if (who != -1) {
        pCycle->status.underAttack = who;

        if (who < (s32) gGameVar.raceInfo.numTotalPlayers) {
            CycleGetCycle(who)->status.currentlyAttacking = pCycle->cycleNo;
        }
    }
}

/*
================
Cycle_UpdateGrudgeCounter

Changes the grudge that this bike has against a player (who). It doesn't go below 0
================
*/
void Cycle_UpdateGrudgeCounter(sCycle *pCycle, u32 who, s16 value)
{
    if (who < gGameVar.raceInfo.numHumanPlayers) {
        sFrontEndClass *pG = &gFrontEndVar;

        pG->gameData.grudgeList[who][pCycle->cycleNo] += value;

        if (pG->gameData.grudgeList[who][pCycle->cycleNo] < 0) {
            pG->gameData.grudgeList[who][pCycle->cycleNo] = 0;
        }
    }
}

/*
================
Cycle_UpdateGrudgeBikes

Finds for each player the bike that has the largest grudge against that player. Only in the career
================
*/
void Cycle_UpdateGrudgeBikes(void)
{
    sFrontEndClass *pG;
    u32 i;
    u32 j;

    pG = &gFrontEndVar;

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_CAREER) {
        for (i = 0; i < gGameVar.raceInfo.numHumanPlayers; i++) {
            s32 grudgeIndex = gGrudgeBike[i];
            s16 grudgeLevel = 0;

            for (j = 0; j < gGameVar.raceInfo.numTotalPlayers; j++) {
                if (pG->gameData.grudgeList[i][j] > grudgeLevel) {
                    grudgeLevel = pG->gameData.grudgeList[i][j];
                    grudgeIndex = j;
                }
            }
            gGrudgeBike[i] = grudgeIndex;
        }
    }
}

/*
================
Cycle_UpdateGrudgeList

This bike has been hit by who: if that was a player the grudge grows
================
*/
void Cycle_UpdateGrudgeList(sCycle *pCycle, s32 who)
{
    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_CAREER) {
        if (who < gGameVar.raceInfo.numHumanPlayers) {
            Cycle_UpdateGrudgeCounter(pCycle, who, 1);

            Cycle_UpdateGrudgeBikes();
        }
    }
}

/*
================
CycleEnvUpdate

A burning bike takes damage, less and less in the last second
================
*/
void CycleEnvUpdate(sCycle *pCycle, u32 time)
{
    if (pCycle->env.fire) {
        if (time < pCycle->env.fire) {
            pCycle->env.firePercent = (pCycle->env.fire - time) / 1000.0f;
        } else {
            pCycle->env.firePercent = 0.0f;
        }
        CycleDamageReceive(pCycle, pCycle->env.firePercent * 2.0f, 0, -1, -1, NULL);
    }
}

/*
================
CycleDamage_CheckCriteria

Whether this bike is safe from who because a player has the task to destroy it. Nothing is safe from the players themselves
================
*/
u8 CycleDamage_CheckCriteria(sCycle *pCycle, s32 who)
{
    s32 i;
    u32 process_damage;

    process_damage = 0;

    for (i = 0; i < (s32) gGameVar.raceInfo.numHumanPlayers; i++) {
        sCriteriaInfo *pInfo = &CycleGetCycle(i)->criteria.info;
        if (who == i) {
            return 0;
        }

        switch (pInfo->task) {
        case CRITERIA_DESTROY_RIDER:
            if (pInfo->value.target.U32 == pCycle->cycleNo) {
                return who != i;
            }
            break;
        case CRITERIA_DESTROY_TEAM:
            if (pInfo->value.target.U32 == pCycle->team) {
                return who != i;
            }
            break;
        case CRITERIA_DESTROY_RIDERS:
            if (pInfo->value.current.U32 < pInfo->value.target.U32) {
                if (gGameVar.raceInfo.numHumanPlayers + (pInfo->value.target.U32
                        - pInfo->value.current.U32) >= gGameVar.raceInfo.numTotalPlayers) {
                    return who != i;
                }
            }
            break;
        }
    }

    return process_damage;
}

/*
================
CycleDamage_CheckGrudgeBike

Whether this bike is safe from who because it has a grudge against a player: only the players can harm it then
================
*/
u8 CycleDamage_CheckGrudgeBike(sCycle *pCycle, s32 who)
{
    s32 i;

    for (i = 0; i < (s32) gGameVar.raceInfo.numHumanPlayers; i++) {
        if (who == i) {
            return 0;
        }

        if (gGrudgeBike[i] == pCycle->cycleNo) {
            return 1;
        }
    }

    return 0;
}

/*
================
Cycle_PlayDamageMessage

The computer of a player's bike says when the shield is low or gone, and when the body is nearly or quite destroyed
================
*/
void Cycle_PlayDamageMessage(sCycle *pCycle, f32 damage)
{
    if (pCycle->cycleNo < gGameVar.raceInfo.numHumanPlayers) {
        if (gGameVar.gameTimeMS - pCycle->status.lastComputerSayTime >= COMPUTER_SAY_TIMEDELAY) {
            f32 shield_energy;
            f32 body_energy;
            s32 speech;

            speech = -1;
            shield_energy = pCycle->status.shieldEnergy;
            body_energy = pCycle->status.bodyEnergy;

            shield_energy -= damage;

            if (shield_energy > 0.0f) {
                // the shield sinks below 30 percent
                if (shield_energy <= pCycle->status.shieldMax * 0.3f
                        && pCycle->status.shieldEnergy > pCycle->status.shieldMax * 0.3f) {
                    speech = 43;
                }
            } else {
                if (pCycle->status.shieldEnergy != 0.0f) {
                    speech = 44;
                } else {
                    body_energy += shield_energy;
                    if (body_energy >= 0.0f) {
                        if (body_energy <= pCycle->status.bodyMax * 0.3f
                                && pCycle->status.bodyEnergy > pCycle->status.bodyMax * 0.3f) {
                            speech = 8;
                        }
                    } else {
                        speech = 28;
                    }
                }
            }

            if (speech >= 0) {
                pCycle->status.lastComputerSayTime = gGameVar.gameTimeMS;
                SoundBikeComputerSay(speech, 0, 1);
            }
        }
    }
}

/*
================
CycleDamageReceive

Takes energy from a bike: first from the shield, then from the body. quad doubles the damage. who is the attacker, or -1
================
*/
void CycleDamageReceive(sCycle *pCycle, f32 damage, s32 quad, s32 who, s32 weapon, sVec3 *pWeaponNormal)
{
    f32 overflow;
    f32 shield;
    f32 body;
    s32 message;

    if (quad) {
        damage *= 2.0f;
    }

    if (pCycle->items.invincible != 0.0f) {
        return;
    }

    // a bike that is some player's target is safe from all others
    if (CycleDamage_CheckCriteria(pCycle, who)) {
        return;
    }

    if (CycleDamage_CheckGrudgeBike(pCycle, who)) {
        return;
    }

    if (pCycle->pPlayer->playerType == PLAYER_AI && who >= 0 && who < gGameVar.raceInfo.numHumanPlayers) {
        f32 extra;

        // the better the shield of a computer bike, the harder a player hits it
        extra = damage * 0.25f;
        damage += pCycle->status.shieldLevel * extra;
    }

    pCycle->status.lastAttackTime = gGameVar.gameTimeMS;

    XAI_ScrambleDefence(pCycle);

    pCycle->status.weaponHitMe = weapon;

    Cycle_SetAttackIndex(pCycle, who);

    Cycle_UpdateGrudgeList(pCycle, who);

    Cycle_PlayDamageMessage(pCycle, damage);

    if (pCycle->status.shieldEnergy != 0.0f) {
        pCycle->status.shieldEnergy -= damage;

        if (pCycle->status.shieldEnergy < 0.0f) {
            // the shield is gone, the rest goes to the body
            overflow = -pCycle->status.shieldEnergy;
            pCycle->status.bodyEnergy -= overflow;
            pCycle->status.shieldEnergy = 0.0f;

            SoundNoShieldHit(pCycle);

            if (pCycle->status.bodyEnergy <= 0.0f) {
                CycleKill(pCycle, who, gGameVar.gameTimeMS);
                return;
            }
        } else {
            s32 amountHit;
            s32 i;
            sVec3 hitPoint;

            hitPoint.x = 0.0f;
            hitPoint.y = 0.0f;
            hitPoint.z = 0.0f;

            amountHit = damage * 0.5f;
            if (amountHit == 0) {
                amountHit = 1;
            }

            if (amountHit > 0) {
                for (i = 0; i < amountHit; i++) {
                    _BikeShieldHit(pCycle, NULL, &hitPoint);
                }

                if (pCycle->items.invincible > 0.0f) {
                    SoundInvincibleShieldHit(&hitPoint, pCycle);
                } else {
                    SoundShieldHit(&hitPoint, pCycle);
                }
            }
        }

        damage = 0.0f;
    }

    // the riders comment on hits: here one that the first player has hit, below one that has hit the first player
    if (who == 0) {
        body = pCycle->status.bodyEnergy / 300.0f;
        shield = pCycle->status.shieldEnergy / 500.0f;

        if (body < 1.0f) {
            if (body < 0.5f) {
                message = 3;
            } else {
                message = 2;
            }
        } else {
            if (shield < 0.5f) {
                message = 1;
            } else {
                message = 0;
            }
        }

        if (!pCycle->status.alive && pCycle->pPlayer->rider < RIDER_WHOCARES && RandomGetNDRange2(0, 10) >= 8) {
            PopupCharRequest(pCycle->pPlayer->rider, message);
        }
    }

    if (pCycle->cycleNo == 0 && who > 0) {
        sCycle *pCycleWhoHitUs;

        pCycleWhoHitUs = CycleGetCycle(who);

        body = pCycle->status.bodyEnergy / 300.0f;
        shield = pCycle->status.shieldEnergy / 500.0f;

        if (body < 1.0f) {
            if (body < 0.5f) {
                message = 7;
            } else {
                message = 6;
            }
        } else {
            if (shield < 0.5f) {
                message = 5;
            } else {
                message = 4;
            }
        }

        if (!pCycle->status.alive && pCycleWhoHitUs->pPlayer->rider < RIDER_WHOCARES && RandomGetNDRange2(0, 10) >= 8) {
            PopupCharRequest(pCycleWhoHitUs->pPlayer->rider, message);
        }
    }

    if (pCycle->status.bodyEnergy != 0.0f) {
        pCycle->status.bodyEnergy -= damage;

        if (pCycle->status.bodyEnergy <= 0.0f) {
            CycleKill(pCycle, who, gGameVar.gameTimeMS);
        }
    }
}

/*
================
CycleKill

Destroys a bike. who is the one that did it, or -1
================
*/
void CycleKill(sCycle *pCycle, s32 who, u32 time)
{
    sVec3 norm = { 0.0f, 1.0f, 0.0f };
    sVec3 offset = { 0.0f, 0.0f, 0.0f };    // unused in the original as well

    Vec3_MulMat(&norm, &norm, &pCycle->mat);

    pCycle->status.bodyEnergy = 0.0f;
    pCycle->status.whoKilledMe = who;

    SoundPlayExplosion(&pCycle->physics.basePos);

    pCycle->status.alive = CYCLE_DYING;

    if (who != -1) {
        sCycle *pKiller = CycleGetCycle(who);

        Criteria_UpdateKills(pKiller, who);

        if (pKiller->items.whichPrimary != ITEM_NONE) {
            ItemsCycleUpdate(&pKiller->items, pKiller->cycleNo, 0, gGameVar.gameTimeMS);
        }

        Cycle_UpdateGrudgeCounter(pCycle, who, 20);
    }

    CycleVeffectTerm(pCycle);

    // some weapons blow the bike up at once, after the others it burns for 7 seconds
    if (pCycle->status.weaponHitMe == WEAPON_DEATHSTRIKE || pCycle->status.weaponHitMe == WEAPON_NUKE) {
        _BikeExplosionExplode_Start(pCycle, time);

        pCycle->status.dyingState = 1;

        pCycle->physics.controlMode = PHYSICS_CONTROL_OFF;

        pCycle->status.renderModel = 0;

        pCycle->status.explosion.active = 1;
    } else {
        pCycle->status.explosion.active = 1;

        pCycle->status.dyingState = 0;

        pCycle->status.dyingTime = time + 7000;

        _BikeExplosionSmoking_Start(pCycle, time);
    }

    CycleWeaponTerm(pCycle, 1);
}

/*
================
CycleExplode

Starts the two explosions of a bike and throws four parts of it around
================
*/
void CycleExplode(sCycle *pCycle, u32 time)
{
    sVec3 norm = { 0.0f, 1.0f, 0.0f };

    if (pCycle->veffectInfo.pExplosion[0]) {
        VeffectStop(pCycle->veffectInfo.pExplosion[0], 0);
        pCycle->veffectInfo.pExplosion[0] = NULL;
    }

    if (pCycle->veffectInfo.pExplosion[1]) {
        VeffectStop(pCycle->veffectInfo.pExplosion[1], 0);
        pCycle->veffectInfo.pExplosion[1] = NULL;
    }

    {
        sCycleVR2 *pCycleVR2;
        sVec3 objPos;

        pCycleVR2 = &pCycle->pCycleResVeffect->pExplosion->vr;
        VeffectAdd((u32) pCycleVR2->pVeffect, NULL, &pCycle->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);

        pCycleVR2 = &pCycle->pCycleResVeffect->pExplosion->vr;
        VeffectAdd((u32) pCycleVR2[1].pVeffect, NULL, &pCycle->pos, &norm, VEFFECT_PARENT_POS, NULL, 0);

        memset(&objPos, 0, sizeof(objPos));
        Vec3_Add(&objPos, &objPos, &pCycle->pos);

        pCycle->pObjects[0] = ObjectAdd(gCycleVar.pBikeResource->pBikes[0]->pObjects[0], &objPos, pCycle,
                gGameVar.gameTimeMS);

        pCycle->pObjects[1] = ObjectAdd(gCycleVar.pBikeResource->pBikes[0]->pObjects[1], &objPos, pCycle,
                gGameVar.gameTimeMS);
        pCycle->pObjects[2] = ObjectAdd(gCycleVar.pBikeResource->pBikes[0]->pObjects[1], &objPos, pCycle,
                gGameVar.gameTimeMS);
        pCycle->pObjects[3] = ObjectAdd(gCycleVar.pBikeResource->pBikes[0]->pObjects[1], &objPos, pCycle,
                gGameVar.gameTimeMS);
    }
}

/*
================
CycleFreeBikeRes

Frees the bikes' models
================
*/
void CycleFreeBikeRes(void)
{
    sGameCoreRes *pCoreRes;

    pCoreRes = gGameVar.pCoreRes;

    ResStreamFree(pCoreRes, &pCoreRes->pStreamedBikes);
}

/*
================
CycleLoadBikeRes

Goes on loading the bikes' models. Returns whether they are there
================
*/
bool CycleLoadBikeRes(void)
{
    sGameCoreRes *pCoreRes;

    pCoreRes = gGameVar.pCoreRes;

    ResStreamLoad(pCoreRes, &pCoreRes->pStreamedBikes, NULL);
    if (!ResIsStreamLoaded(&pCoreRes->pStreamedBikes)) {
        ResStreamLoad(pCoreRes, &pCoreRes->pStreamedBikes, NULL);
        return false;
    }

    gCycleVar.pBikeResource = pCoreRes->pStreamedBikes;
    return true;
}

/*
================
CycleDeleteCycles

Removes all bikes
================
*/
void CycleDeleteCycles(void)
{
    u32 cycleNo;

    for (cycleNo = 0; cycleNo < gCycleVar.numCycles; cycleNo++) {
        sCycle *pCycle = CycleGetCycle(cycleNo);

        CycleVeffectTerm(pCycle);

        ItemsCycleTerm(&pCycle->items);

        pCycle->pPlayer->cycleNo = -1;
    }

    gCycleVar.numCycles = 0;
    memset(gCycleVar.cycle, 0, sizeof(gCycleVar.cycle));
}

/*
================
DrawCycleMatrix

Draws the axes of a bike as lines, for debugging. The one in the direction of travel is longer
================
*/
static void DrawCycleMatrix(sCycle *pCycle)
{
    float axisLength = 2.0f;

    XBegin(X_LINES);

    XColor(255, 128, 128, 255);
    XVertex(pCycle->pos.x, pCycle->pos.y, pCycle->pos.z);
    XColor(255, 0, 0, 255);
    XVertex(pCycle->pos.x + pCycle->mat.Xx * axisLength, pCycle->pos.y + pCycle->mat.Xy * axisLength,
            pCycle->pos.z + pCycle->mat.Xz * axisLength);

    XColor(128, 255, 128, 255);
    XVertex(pCycle->pos.x, pCycle->pos.y, pCycle->pos.z);
    XColor(0, 200, 0, 255);
    XVertex(pCycle->pos.x + pCycle->mat.Yx * axisLength, pCycle->pos.y + pCycle->mat.Yy * axisLength,
            pCycle->pos.z + pCycle->mat.Yz * axisLength);

    XColor(128, 128, 255, 255);
    XVertex(pCycle->pos.x, pCycle->pos.y, pCycle->pos.z);
    XColor(0, 0, 255, 255);
    XVertex(pCycle->pos.x + pCycle->mat.Zx * axisLength, pCycle->pos.y + pCycle->mat.Zy * axisLength,
            pCycle->pos.z + pCycle->mat.Zz * axisLength);

    axisLength = 200.0f;
    XColor(128, 128, 255, 255);
    XVertex(pCycle->pos.x, pCycle->pos.y, pCycle->pos.z);
    XColor(128, 128, 255, 255);
    XVertex(pCycle->pos.x + pCycle->mat.Zx * axisLength, pCycle->pos.y + pCycle->mat.Zy * axisLength,
            pCycle->pos.z + pCycle->mat.Zz * axisLength);

    XEnd();
}

/*
================
CycleDebugInfo

Does nothing visible in this release
================
*/
void CycleDebugInfo(void)
{
    sAIBikeDetails *pBikeDetails;
    sVec3 pos;    // unused in the original as well

    if (gCycleVar.bDebugInfo) {
        static float tValue = -1.0f;

        pBikeDetails = &gAIVar.raceAIBikeDetails[CycleGetCycle(0)->cycleNo];

        if (tValue == -1.0f) {
            tValue = pBikeDetails->splineFrac;
        }

        XEnable(X_CLIPPING);
    }
}

/*
================
Enter2DMode

Clears the matrices for drawing on the screen. Returns the depth at which one unit is one pixel
================
*/
float Enter2DMode(void)
{
    float pixelZ;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();
    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();

    pixelZ = XGetInteger(X_INTEGER_WIDTH) / 2 / tanf(XGetFloat(X_FLOAT_FOV) / 2.0f * ONE_DEGREE);
    b2DModeOldZTest = XIsEnabled(X_DEPTH_TEST);

    XDisable(X_DEPTH_TEST);
    return pixelZ;
}

/*
================
Exit2DMode

Restores what Enter2DMode has changed
================
*/
void Exit2DMode(void)
{
    XMatrixMode(X_MODEL);
    XPopMatrix();
    XMatrixMode(X_VIEW);
    XPopMatrix();
    if (b2DModeOldZTest) {
        XEnable(X_DEPTH_TEST);
    }
}

/*
================
CycleCacheCommonRenderData

Chooses the lights for each bike
================
*/
void CycleCacheCommonRenderData(void)
{
    s32 n;
    s32 i;
    sCycle *pCycle;

    n = CycleGetNumCycles();

    for (i = 0; i < n; i++) {
        pCycle = CycleGetCycle(i);
        if (!pCycle->status.alive) {
            DynLightingSelectLights(&pCycle->pos, &pCycle->lightData);
        }
    }
}

/*
================
CycleSetLivery

Sets the colours of a bike, those of a team
================
*/
void CycleSetLivery(sCycle *pCycle, u32 val)
{
    pCycle->TeamLivery = val;
}

/*
================
CycleSetModel

Sets the model of a bike
================
*/
void CycleSetModel(sCycle *pCycle, u32 val)
{
    pCycle->Model = val;
}

/*
================
CycleSetSubModel

Sets which version of the model it is
================
*/
void CycleSetSubModel(sCycle *pCycle, u32 val)
{
    pCycle->SubModel = val;
}

/*
================
CycleGetLivery

See CycleSetLivery
================
*/
u32 CycleGetLivery(sCycle *pCycle)
{
    return pCycle->TeamLivery;
}

/*
================
CycleGetModel

See CycleSetModel
================
*/
u32 CycleGetModel(sCycle *pCycle)
{
    return pCycle->Model;
}

/*
================
CycleGetSubModel

See CycleSetSubModel
================
*/
u32 CycleGetSubModel(sCycle *pCycle)
{
    return pCycle->SubModel;
}

/*
================
CycleHitDeathPoly

The bike has touched a place that is deadly: it starts again
================
*/
void CycleHitDeathPoly(sCycle *pCycle)
{
    XAI_RespawnBike(pCycle);
}

/*
================
BikeVFXInit

Creates the shields, explosions and headlights of all bikes, and the texture coordinates that all shields share
================
*/
void BikeVFXInit(void)
{
    s32 i;

    for (i = 0; i < CycleGetNumCycles(); i++) {
        sCycle *pCycle = CycleGetCycle(i);

        _BikeShieldCreate(pCycle);
        _BikeExplosionInit(pCycle);
    }

    _BikeHeadlightInit();

    // the texture coordinates that all decals of the shields share: 10 decals of 4 strips with 10 vertices
    {
        sVec4 *pList;
        s32 i;
        f32 u;
        f32 v;
        f32 udelta;
        s32 rowAmount;
        s32 decalMeshVertices;

        decalMeshVertices = 40;

        MemBlockAllocLo((memHandle *) &gpShieldUVMem, 400 * sizeof(sVec4));

        rowAmount = 10;
        udelta = 0.25f;

        pList = (sVec4 *) gpShieldUVMem;

        for (i = 0; i < 400; i += 2) {
            sVec4 *pNext = pList + 1;

            // w is 1.0f. With its bit 15 set, the first two vertices of a strip don't draw a triangle with those before them
            if (i % rowAmount == 0) {
                if (i % decalMeshVertices == 0) {
                    u = 0.0f;
                    v = 0.0f;
                } else {
                    u = 0.0f;
                    v += udelta;
                }

                ((u32 *) pList)[3] = 0x3F808000;
                ((u32 *) pNext)[3] = 0x3F808000;
                pList->z = 1.0f;
                pNext->z = 1.0f;
            } else {
                ((u32 *) pList)[3] = 0x3F800000;
                ((u32 *) pNext)[3] = 0x3F800000;
                pList->z = 1.0f;
                pNext->z = 1.0f;
            }

            pList->x = u;
            pList->y = v;

            pNext->x = u;
            pNext->y = v + udelta;

            pList += 2;
            u += udelta;
        }
    }

    for (i = 0; i < 4; i++) {
        gFxReSpawn[i].intensity = 0.0f;
        gFxReSpawn[i].fadeState = RESPAWN_FADE_NONE;
    }
}

/*
================
BikeVFXTerm

Frees them
================
*/
void BikeVFXTerm(void)
{
    s32 i;

    for (i = 0; i < CycleGetNumCycles(); i++) {
        _BikeShieldDestroy(CycleGetCycle(i));
        _BikeExplosionDestroy(CycleGetCycle(i));
    }

    _BikeHeadlightTerm();

    MemBlockFree((memHandle *) &gpShieldUVMem);
    gpShieldUVMem = NULL;

    for (i = 0; i < 4; i++) {
        gFxReSpawn[i].intensity = 0.0f;
        gFxReSpawn[i].fadeState = RESPAWN_FADE_NONE;
    }
}

/*
================
_BikeShieldCreate

Allocates the ten decals that a shield can show
================
*/
void _BikeShieldCreate(sCycle *pCycle)
{
    sBikeShield *pShield;
    s32 i;
    s32 size;
    s32 maxVertices;

    pShield = &pCycle->shield;

    pShield->numDecal = 0;
    pShield->globTime = 0.0f;
    pShield->randHitLastTime = 0.0f;

    for (i = 0; i < 10; i++) {
        sBikeDecal *pDecal = &pShield->decal[i];

        pDecal->pVertices = NULL;
    }

    maxVertices = 25;
    pShield->decalNumVertices = maxVertices;
    size = maxVertices * 3 * sizeof(sVec4);
    pShield->decalSize = size;
    pShield->shieldSize = size * 10;
    pShield->maxDecal = 10;

    MemBlockAllocLo((memHandle *) &pShield->pVertices, pShield->shieldSize);

    for (i = 0; i < 10; i++) {
        sBikeDecal *pDecal = &pShield->decal[i];

        pDecal->pVertices = (sVec4 *) ((u8 *) pShield->pVertices + pShield->decalSize * i);
    }
}

/*
================
_BikeShieldDestroy

Frees them
================
*/
void _BikeShieldDestroy(sCycle *pCycle)
{
    sBikeShield *pShield;
    s32 i;
    s32 checksum;

    pShield = &pCycle->shield;

    checksum = pShield->numDecal;    // unused in the original as well

    for (i = 0; i < pShield->numDecal; i++) {
        sBikeDecal *pDecal = &pShield->decal[i];

        if (pDecal->pVertices) {
            pDecal->pVertices = NULL;
            gGlobalNumberDecal--;
        }
    }

    pShield->numDecal = 0;
    MemBlockFree((memHandle *) &pShield->pVertices);
}

/*
================
_BikeShieldUpdate

Lets the decals of a shield grow and fade, and works out their colours: by the energy of the shield, or those of invincibility
================
*/
void _BikeShieldUpdate(sCycle *pCycle, f32 time)
{
    s32 i;
    sBikeShield *pShield;
    sBikeDecal *pDecal;
    sFXColor newColor;
    sVec4 sizeList[10];

    pShield = &pCycle->shield;

    // the farther from the first camera, the fewer decals
    {
        sVec3 *pCameraPos;
        sVec3 vec;

        for (i = 0; i < gXG4CameraVar.numActive; i++) {
            if (XG4CameraActive(i)) {
                pCameraPos = XG4CameraGetPos(i);
                break;
            }
        }

        // BUG: without an active camera pCameraPos has no value
        Vec3_Sub(&vec, pCameraPos, &pCycle->pos);
        pShield->distanceCamera = Vec3_Len(&vec);

        if (pShield->distanceCamera >= 0.0f && pShield->distanceCamera <= gShieldLev1Distance) {
            pShield->maxDecal = 10;
        } else if (pShield->distanceCamera > gShieldLev1Distance && pShield->distanceCamera <= gShieldLev2Distance) {
            pShield->maxDecal = 5;
        } else {
            pShield->maxDecal = 2;
        }
    }

    for (i = 0; i < pShield->numDecal; ) {
        pDecal = &pShield->decal[i];

        pDecal->intensity -= gBikeShieldParms.gShieldFadeout * time;
        pDecal->size = 1.0f - pDecal->intensity;

        if (pDecal->intensity <= 0.0f) {
            sVec4 *pCurrVert;

            // it has faded away: the last decal takes its place
            pCurrVert = pDecal->pVertices;

            if (i < pShield->numDecal - 1) {
                sBikeDecal *pLastDecal;

                pLastDecal = &pShield->decal[pShield->numDecal - 1];

                *pDecal = *pLastDecal;

                pDecal->pVertices = pCurrVert;

                memcpy(pDecal->pVertices, pLastDecal->pVertices, pShield->decalSize);
            }
            pShield->numDecal--;
        } else {
            i++;
        }
    }

    for (i = 0; i < pShield->numDecal; i++) {
        f32 size;
        f32 invSize;
        f32 intensity;

        pDecal = &pShield->decal[i];

        sizeList[i].x = pDecal->size;
        sizeList[i].y = 1.0f - pDecal->size;
        sizeList[i].z = 0.0f;
        sizeList[i].w = 0.0f;

        size = sizeList[i].x;
        invSize = sizeList[i].y;
        intensity = pDecal->intensity;

        if (pCycle->items.invincible != 0.0f || gBikeShieldParms.gForceInvincibility) {
            u32 r;
            u32 g;
            u32 b;
            u32 a;

            r = (invSize * gBikeShieldParms.gShieldColorStartInv[0] + size * gBikeShieldParms.gShieldColorEndInv[0]) * intensity;
            g = (invSize * gBikeShieldParms.gShieldColorStartInv[1] + size * gBikeShieldParms.gShieldColorEndInv[1]) * intensity;
            b = (invSize * gBikeShieldParms.gShieldColorStartInv[2] + size * gBikeShieldParms.gShieldColorEndInv[2]) * intensity;
            a = (invSize * gBikeShieldParms.gShieldColorStartInv[3] + size * gBikeShieldParms.gShieldColorEndInv[3]) * intensity;

            if (r > 255) {
                r = 255;
            }
            if (g > 255) {
                g = 255;
            }
            if (b > 255) {
                b = 255;
            }
            if (a > 255) {
                a = 255;
            }

            newColor.r = r;
            newColor.g = g;
            newColor.b = b;
            newColor.a = a;
        } else {
            f32 startCol[4];
            f32 endCol[4];
            f32 shieldRat;
            f32 shieldRatMinus;
            u32 r;
            u32 g;
            u32 b;
            u32 a;

            shieldRat = pCycle->status.shieldEnergy / pCycle->status.shieldMax;
            shieldRatMinus = 1.0f - shieldRat;

            startCol[0] = shieldRat * gBikeShieldParms.gShieldColorStartFULL[0] + shieldRatMinus * gBikeShieldParms.gShieldColorStartEMPTY[0];
            startCol[1] = shieldRat * gBikeShieldParms.gShieldColorStartFULL[1] + shieldRatMinus * gBikeShieldParms.gShieldColorStartEMPTY[1];
            startCol[2] = shieldRat * gBikeShieldParms.gShieldColorStartFULL[2] + shieldRatMinus * gBikeShieldParms.gShieldColorStartEMPTY[2];
            startCol[3] = shieldRat * gBikeShieldParms.gShieldColorStartFULL[3] + shieldRatMinus * gBikeShieldParms.gShieldColorStartEMPTY[3];

            endCol[0] = shieldRat * gBikeShieldParms.gShieldColorEndFULL[0] + shieldRatMinus * gBikeShieldParms.gShieldColorEndEMPTY[0];
            endCol[1] = shieldRat * gBikeShieldParms.gShieldColorEndFULL[1] + shieldRatMinus * gBikeShieldParms.gShieldColorEndEMPTY[1];
            endCol[2] = shieldRat * gBikeShieldParms.gShieldColorEndFULL[2] + shieldRatMinus * gBikeShieldParms.gShieldColorEndEMPTY[2];
            endCol[3] = shieldRat * gBikeShieldParms.gShieldColorEndFULL[3] + shieldRatMinus * gBikeShieldParms.gShieldColorEndEMPTY[3];

            r = (invSize * startCol[0] + size * endCol[0]) * intensity;
            g = (invSize * startCol[1] + size * endCol[1]) * intensity;
            b = (invSize * startCol[2] + size * endCol[2]) * intensity;
            a = (invSize * startCol[3] + size * endCol[3]) * intensity;

            if (r > 255) {
                r = 255;
            }
            if (g > 255) {
                g = 255;
            }
            if (b > 255) {
                b = 255;
            }
            if (a > 255) {
                a = 255;
            }

            newColor.r = r;
            newColor.g = g;
            newColor.b = b;
            newColor.a = a;
        }

        pDecal->decalColor = *(u32 *) &newColor;
    }

    // move the vertices from where the decals start to where they end
    {
        sVec4 *pVertices;
        s32 numVertex;
        s32 numDecal;
        s32 j;

        numDecal = pShield->numDecal;
        numVertex = pShield->decalNumVertices;
        pVertices = pShield->pVertices;

        for (i = 0; i < numDecal; i++) {
            for (j = 0; j < numVertex; j += 5) {
                BikeShieldMorphRow(pVertices, &sizeList[i]);
                pVertices += 15;
            }
        }
    }
}

/*
================
_BikeShieldHit

Shows a new decal at a random place of the shield, unless there are enough. pHitPoint gets the place. pWeaponVector isn't used
================
*/
void _BikeShieldHit(sCycle *pCycle, sVec3 *pWeaponVector, sVec3 *pHitPoint)
{
    sBikeShield *pShield;
    sBikeDecal *pDecal;
    f32 theta;
    f32 beta;
    sVec3 shieldHitPos;

    pShield = &pCycle->shield;

    if (pShield->numDecal < pShield->maxDecal) {
        f32 random1;
        f32 random2;

        pDecal = &pShield->decal[pShield->numDecal];

        // any point of the shield, not the one that was hit
        random1 = (rand() % 100) * 0.01f;
        random2 = (rand() % 100) * 0.01f;

        theta = random1 + gShieldMinTheta;
        beta = random2 + gShieldMinBeta;

        if (theta >= 1.0f) {
            theta = 1.0f;
        }
        if (beta >= 1.0f) {
            beta = 1.0f;
        }

        theta = theta * gShieldMaxTheta * (2.0f * PI);
        beta = beta * gShieldMaxBeta * PI;

        BikeShieldGetPoint(&shieldHitPos, gBikeShieldParms.gShieldA, gBikeShieldParms.gShieldB,
                gBikeShieldParms.gShieldC, theta, beta);

        pDecal->centerPos = shieldHitPos;
        *pHitPoint = pDecal->centerPos;

        pDecal->intensity = (rand() % 100) * 0.01f + 0.75f;
        if (pDecal->intensity >= 1.0f) {
            pDecal->intensity = 1.0f;
        }

        pDecal->size = 0.0f;
        pDecal->startSize = gBikeShieldParms.gShieldMinSize;
        pDecal->endSize = gBikeShieldParms.gShieldMaxSize;
        pDecal->decalColor = 0xFFFFFFFF;

        _BikeShieldSegMesh(pDecal, pDecal->startSize, pDecal->endSize, 5, theta, beta);

        pShield->numDecal++;
    }
}

/*
================
_BikeShieldSegMesh

Sets the vertices of a decal: a grid on the ellipsoid of the shield, in its smallest and its largest size
================
*/
void _BikeShieldSegMesh(sBikeDecal *pDecal, f32 startSize, f32 endSize, s32 subdivide, f32 theta, f32 beta)
{
    f32 startStartTheta;
    f32 startEndTheta;
    f32 curStartTheta;
    f32 curStartBeta;
    f32 curEndTheta;
    f32 curEndBeta;
    s32 i;
    s32 j;
    sFXColor startCol;
    f32 incStart;
    f32 incEnd;
    f32 A;
    f32 B;
    f32 C;
    sVec4 *pVertices;

    startCol.r = gBikeShieldParms.gShieldColorStartFULL[0];
    startCol.g = gBikeShieldParms.gShieldColorStartFULL[1];
    startCol.b = gBikeShieldParms.gShieldColorStartFULL[2];
    startCol.a = gBikeShieldParms.gShieldColorStartFULL[3];

    A = gBikeShieldParms.gShieldA;
    B = gBikeShieldParms.gShieldB;
    C = gBikeShieldParms.gShieldC;

    pVertices = pDecal->pVertices;

    incStart = startSize / (subdivide + 1);
    incEnd = endSize / (subdivide + 1);

    startStartTheta = theta - incStart * (subdivide >> 1);
    startEndTheta = theta - incEnd * (subdivide >> 1);

    curStartBeta = beta - incStart * (subdivide >> 1);
    curEndBeta = beta - incEnd * (subdivide >> 1);

    pDecal->decalColor = *(u32 *) &startCol;

    // three points for each vertex: where it is now, where it starts, and where it ends
    for (i = 0; i < subdivide; i++) {
        curStartTheta = startStartTheta;
        curEndTheta = startEndTheta;
        for (j = 0; j < subdivide; j++) {
            BikeShieldGetPoint((sVec3 *) &pVertices[0], A, B, C, curStartTheta, curStartBeta);
            pVertices[1] = pVertices[0];
            BikeShieldGetPoint((sVec3 *) &pVertices[2], A, B, C, curEndTheta, curEndBeta);

            curStartTheta += incStart;
            curEndTheta += incEnd;

            pVertices += 3;
        }
        curStartBeta += incStart;
        curEndBeta += incEnd;
    }
}

/*
================
BikeShieldRenderAll

Draws the shields of all bikes. A player doesn't see their own from the bike
================
*/
void BikeShieldRenderAll(s32 cameraNum)
{
    s32 i;

    for (i = 0; i < gCycleVar.numCycles; i++) {
        sCycle *pCycle = &gCycleVar.cycle[i];

        if (pCycle->pPlayer->playerType == PLAYER_HUMAN && pCycle->cameraNum == cameraNum) {
            if (gHudVar.bike[cameraNum].firstPersonMode) {
                continue;
            }
        }
        _BikeShieldRender(pCycle, cameraNum);
    }
}

/*
================
_BikeShieldRender

Draws the shield of a bike
================
*/
void _BikeShieldRender(sCycle *pCycle, s32 cameraNum)
{
    XDepthMask(true);
    XDisable(X_LIGHTING);
    XEnable(X_CLIPPING);

    XMatrixMode(X_MODEL);

    XPushMatrix();
    XLoadIdentity();
    XTranslate(pCycle->pos.x, pCycle->pos.y, pCycle->pos.z);
    XMultMatrix33(&pCycle->mat);
    XTranslate(0.0f, gTempShieldOffset, 0.0f);
    _BikeShieldRender_Shield(pCycle);
    XPopMatrix();

    XDisable(X_DEPTH_TEST);
    _BikeShieldRender_Flares(pCycle, cameraNum);
    XEnable(X_DEPTH_TEST);
}

/*
================
_BikeShieldRender_Shield

Draws the decals of a shield as one model: four strips of ten vertices for each
================
*/
void _BikeShieldRender_Shield(sCycle *pCycle)
{
    sCycleClass *pCycleVar;
    sBikeShield *pShield;
    sXTexture *pTexture;
    s32 i;
    s32 j;
    s32 k;

    pCycleVar = &gCycleVar;

    if (pCycle->items.invincible != 0.0f || gBikeShieldParms.gForceInvincibility) {
        pTexture = pCycleVar->pBikeResource->pShield->pShieldInvinsibility;
    } else {
        pTexture = pCycleVar->pBikeResource->pShield->pTextures[gBikeShieldParms.gWhichTexture];
    }

    pShield = &pCycle->shield;

    if (pShield->numDecal) {
        s32 totalVertices;
        s32 totalTriangles;
        s32 size;
        sXMD *pXMD;

        // strips between the rows of the decals' vertices
        totalVertices = (pShield->decalNumVertices * 2 - 10) * pShield->numDecal;

        totalTriangles = pShield->numDecal * 16;

        // the header with its material, a colour and a point for each vertex
        size = 144 + ((totalVertices * 4 + 15) & ~15);
        pXMD = XMemAlloc(size + totalVertices * 16);

        if (pXMD) {
            sVec4 *pXMDVert;
            sVec4 *pShieldVert;
            u32 *pXMDColor;

            pXMD->materials = 1;
            pXMD->flags = 0x20000;
            pXMD->vertices = totalVertices;
            pXMD->triangles = totalTriangles;
            pXMD->pMaterialList[0] = (sXMDMat *) ((u8 *) pXMD + 32);
            pXMD->pMaterialList[0]->format.flexible.pXYZ = (f32 *) ((u8 *) pXMD + 144);
            pXMD->pMaterialList[0]->format.flexible.pRGB = (f32 *) ((u8 *) pXMD + 144 + totalVertices * 16);
            pXMD->pMaterialList[0]->format.flexible.pUV[0] = gpShieldUVMem;
            pXMD->pMaterialList[0]->format.flexible.pNorm = NULL;
            pXMD->pMaterialList[0]->numPasses = 1;
            pXMD->pMaterialList[0]->selfIllumination = 0.0f;
            pXMD->pMaterialList[0]->pass[0].texCoordMode = X_TEXCOORD_PASS_THRU;
            pXMD->pMaterialList[0]->pass[0].blend = X_BLEND_ADDITIVE;
            pXMD->pMaterialList[0]->pass[0].pTexture = pTexture;
            pXMD->pMaterialList[0]->vertices = pXMD->vertices;

            pXMDVert = (sVec4 *) pXMD->pMaterialList[0]->format.flexible.pXYZ;
            pXMDColor = (u32 *) pXMD->pMaterialList[0]->format.flexible.pRGB;
            pShieldVert = pShield->pVertices;

            for (k = 0; k < pShield->numDecal; k++) {
                sBikeDecal *pDecal = &pShield->decal[k];

                for (i = 0; i < 4; i++) {
                    for (j = 0; j < 5; j++) {
                        pXMDVert[0] = pShieldVert[0];
                        pXMDVert[1] = pShieldVert[15];

                        pXMDColor[0] = pDecal->decalColor;
                        pXMDColor[1] = pDecal->decalColor;
                        pXMDColor += 2;
                        pShieldVert += 3;
                        pXMDVert += 2;
                    }
                }
                pShieldVert += 15;
            }

            XDepthMask(false);
            XRenderObject(pXMD);
            XDepthMask(true);
        }
    }
}

/*
================
_BikeShieldRender_Flares

Draws a flare in the middle of each decal, in the colour of the shield's energy or of invincibility
================
*/
void _BikeShieldRender_Flares(sCycle *pCycle, s32 cameraNum)
{
    s32 i;
    sVec2 flareUV[4] = { { 1.0f, 1.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f } };
    f32 glowCol[3];
    sVec3 *pCameraPos;
    sBikeShield *pShield;
    sXTexture *pFlareTexture;
    f32 flareWidth;
    f32 flareHeight;
    sCycleClass *pCycleVar;

    pCycleVar = &gCycleVar;
    pCameraPos = XG4CameraGetPos(cameraNum);
    pShield = &pCycle->shield;

    if (pCycle->items.invincible != 0.0f || gBikeShieldParms.gForceInvincibility) {
        pFlareTexture = pCycleVar->pBikeResource->pShield->pShieldINVFlare;

        glowCol[0] = gGlowColRInv;
        glowCol[1] = gGlowColGInv;
        glowCol[2] = gGlowColBInv;

        flareWidth = 12.5f;
        flareHeight = 4.5f;
    } else {
        f32 shieldRat;
        f32 oneMinusShieldRat;

        pFlareTexture = pCycleVar->pBikeResource->pShield->pShieldFlare;

        shieldRat = pCycle->status.shieldEnergy / pCycle->status.shieldMax;
        oneMinusShieldRat = 1.0f - shieldRat;

        glowCol[0] = gGlowColR * shieldRat + gGlowColRNoShield * oneMinusShieldRat;
        glowCol[1] = gGlowColG * shieldRat + gGlowColGNoShield * oneMinusShieldRat;
        glowCol[2] = gGlowColB * shieldRat + gGlowColBNoShield * oneMinusShieldRat;

        flareHeight = 4.0f;
        flareWidth = 4.0f;
    }

    {
        s32 sizeVertices;
        s32 sizeColor;
        s32 totalVertices;
        s32 size;
        sXMD *pXMD;

        totalVertices = pShield->numDecal * 4;

        sizeVertices = totalVertices * sizeof(sVec4);
        sizeColor = totalVertices * sizeof(u32);

        // the header with its material, the points, the colours and the texture coordinates
        size = 144 + sizeColor;
        pXMD = XMemAlloc(sizeVertices + size + sizeVertices);

        if (pXMD) {
            sVec4 *pXMDVertices;
            sVec4 *pXMDUV;
            f32 *pXMDColor;

            pXMD->materials = 1;
            pXMD->flags = 0x20000;
            pXMD->vertices = totalVertices;
            pXMD->triangles = totalVertices;
            pXMD->pMaterialList[0] = (sXMDMat *) ((u8 *) pXMD + 32);
            pXMD->pMaterialList[0]->format.flexible.pXYZ = (f32 *) ((u8 *) pXMD + 144);
            pXMD->pMaterialList[0]->format.flexible.pRGB = (f32 *) ((u8 *) pXMD + 144 + sizeVertices);
            pXMD->pMaterialList[0]->format.flexible.pUV[0] = (f32 *) ((u8 *) pXMD + 144 + sizeVertices + sizeColor);
            pXMD->pMaterialList[0]->format.flexible.pNorm = NULL;
            pXMD->pMaterialList[0]->numPasses = 1;
            pXMD->pMaterialList[0]->selfIllumination = 0.0f;
            pXMD->pMaterialList[0]->pass[0].texCoordMode = X_TEXCOORD_PASS_THRU;
            pXMD->pMaterialList[0]->pass[0].blend = X_BLEND_ADDITIVE;
            pXMD->pMaterialList[0]->pass[0].pTexture = pFlareTexture;
            pXMD->pMaterialList[0]->vertices = pXMD->vertices;

            pXMDVertices = (sVec4 *) pXMD->pMaterialList[0]->format.flexible.pXYZ;
            pXMDUV = (sVec4 *) pXMD->pMaterialList[0]->format.flexible.pUV[0];
            pXMDColor = pXMD->pMaterialList[0]->format.flexible.pRGB;

            for (i = 0; i < pShield->numDecal; i++) {
                sVec3 worldDecalPos;
                sVec3 view;    // unused in the original as well
                sVec3 side;    // unused in the original as well
                sVec3 up;    // unused in the original as well
                sMat33 rot;    // unused in the original as well
                sMat44 transform;    // unused in the original as well

                worldDecalPos = pShield->decal[i].centerPos;
                worldDecalPos.y += gTempShieldOffset;
                Vec3_MulMat(&worldDecalPos, &worldDecalPos, &pCycle->mat);
                Vec3_Add(&worldDecalPos, &worldDecalPos, &pCycle->pos);

                _BillboardCreate(&worldDecalPos, pCameraPos, flareWidth, flareHeight, pXMDVertices);

                pXMDVertices[0].w = 1.0f;
                pXMDVertices[1].w = 1.0f;
                pXMDVertices[2].w = 1.0f;
                pXMDVertices[3].w = 1.0f;

                pXMDVertices += 4;
            }

            for (i = 0; i < pShield->numDecal; i++) {
                sFXColor newCol;
                u32 r;
                u32 g;
                u32 b;

                r = glowCol[0] * pShield->decal[i].intensity;
                g = glowCol[1] * pShield->decal[i].intensity;
                b = glowCol[2] * pShield->decal[i].intensity;

                if (r > 255) {
                    r = 255;
                }
                if (g > 255) {
                    g = 255;
                }
                if (b > 255) {
                    b = 255;
                }

                newCol.r = r;
                newCol.g = g;
                newCol.b = b;
                newCol.a = 255;

                ((u32 *) pXMDColor)[0] = *(u32 *) &newCol;
                ((u32 *) pXMDColor)[1] = *(u32 *) &newCol;
                ((u32 *) pXMDColor)[2] = *(u32 *) &newCol;
                ((u32 *) pXMDColor)[3] = *(u32 *) &newCol;

                pXMDColor += 4;
            }

            for (i = 0; i < pShield->numDecal; i++) {
                *(sVec2 *) &pXMDUV[0] = flareUV[0];
                pXMDUV[0].z = 1.0f;
                ((u32 *) &pXMDUV[0])[3] = 0x3F808000;

                *(sVec2 *) &pXMDUV[1] = flareUV[1];
                pXMDUV[1].z = 1.0f;
                ((u32 *) &pXMDUV[1])[3] = 0x3F808000;

                *(sVec2 *) &pXMDUV[2] = flareUV[2];
                pXMDUV[2].z = 1.0f;
                ((u32 *) &pXMDUV[2])[3] = 0x3F800000;

                *(sVec2 *) &pXMDUV[3] = flareUV[3];
                pXMDUV[3].z = 1.0f;
                ((u32 *) &pXMDUV[3])[3] = 0x3F800000;

                pXMDUV += 4;
            }

            XMatrixMode(X_MODEL);
            XPushMatrix();
            XLoadIdentity();

            XRenderObject(pXMD);

            XPopMatrix();
        }
    }
}

/*
================
BikeReSpawnFxStart

Starts the fade from black for a player who starts again
================
*/
void BikeReSpawnFxStart(s32 playerNo)
{
    sFxReSpawn *pReSpawn;

    pReSpawn = &gFxReSpawn[playerNo];

    pReSpawn->fadeState = RESPAWN_FADE_IN;
    pReSpawn->intensity = 1.0f;
}

/*
================
_BikeReSpawnFxUpdate

Lets the black fade away
================
*/
void _BikeReSpawnFxUpdate(f32 time)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        sFxReSpawn *pReSpawn = &gFxReSpawn[i];

        if (pReSpawn->fadeState != RESPAWN_FADE_NONE) {
            pReSpawn->intensity -= gReSpawnFxFadeOutSpeed * time;

            if (pReSpawn->intensity <= 0.0f) {
                pReSpawn->intensity = 0.0f;
                pReSpawn->fadeState = RESPAWN_FADE_NONE;
            }
        }
    }
}

/*
================
BikeReSpawnFxRender

Covers the player's part of the screen with black, as far as it hasn't faded
================
*/
void BikeReSpawnFxRender(void)
{
    s32 i;
    sXSprite spr;

    for (i = 0; i < 4; i++) {
        sFxReSpawn *pReSpawn;

        pReSpawn = &gFxReSpawn[i];

        if (pReSpawn->fadeState) {
            sXG4CameraRect *pRect;
            f32 theFade;

            theFade = (u8) (pReSpawn->intensity * 254.0f);
            pRect = XG4CameraGetRect(i);

            XDisable(X_LIGHTING);
            XEnable(X_BLEND);
            XBlendFunc(0, X_BLEND_ALPHACHANNEL);
            XDepthMask(false);
            XDisable(X_DEPTH_TEST);

            spr.a = (u8) (u32) theFade;
            spr.r = 0;
            spr.g = 0;
            spr.b = 0;
            spr.pos[0].x = pRect->x;
            spr.pos[0].y = pRect->y;
            spr.pos[0].z = 0.001f;
            spr.pos[1].x = pRect->x;
            spr.pos[1].y = pRect->y + pRect->height;
            spr.pos[1].z = 0.001f;
            spr.pos[2].x = pRect->x + pRect->width;
            spr.pos[2].y = pRect->y + pRect->height;
            spr.pos[2].z = 0.001f;
            spr.pos[3].x = pRect->x + pRect->width;
            spr.pos[3].y = pRect->y;
            spr.pos[3].z = 0.001f;

            XSetTexture(0, NULL);
            XSprite(&spr);
        }
    }
}

/*
================
_BikeExplosionInit

Clears the explosion of a bike
================
*/
void _BikeExplosionInit(sCycle *pCycle)
{
    sBikeExplode *pExplode;
    s32 i;

    pExplode = &pCycle->explode;

    pExplode->pRes = gCycleVar.pBikeResource->pExplosion;

    pExplode->doSmoking = 0;
    pExplode->doExploding = 0;

    pExplode->pFireball = NULL;

    for (i = 9; i >= 0; i--) {
        pExplode->pDebris[i] = NULL;
    }
}

/*
================
_BikeExplosionSmoking_Start

The bike starts to burn
================
*/
void _BikeExplosionSmoking_Start(sCycle *pCycle, f32 time)
{
    sBikeExplode *pExplode;
    sExplosionRes *pRes;
    sVec3 norm;
    sVec3 pos;

    pExplode = &pCycle->explode;

    Vec3_Set(&norm, 0.0f, 1.0f, 0.0f);
    Vec3_Zero(&pos);

    pExplode->doSmoking = 1;
    pRes = pExplode->pRes;

    SoundBikeExplosionFireball(pCycle);

    pExplode->pFireball = VeffectAdd((u32) pRes->pFireballVeffect, pCycle, &pos, &norm, VEFFECT_PARENT_CYCLE, &pCycle->explode.pFireball, 0);
}

/*
================
_BikeExplosionSmoking_Stop

The bike stops burning
================
*/
void _BikeExplosionSmoking_Stop(sCycle *pCycle)
{
    sBikeExplode *pExplode;

    pExplode = &pCycle->explode;

    pExplode->doSmoking = 0;

    SoundBikeExplosionFireballEnd(pCycle);

    VeffectStop(pExplode->pFireball, 0);
    pExplode->pFireball = NULL;
}

/*
================
_BikeExplosionExplode_Start

The bike explodes: sound, effect, ten pieces and what is left of the bike
================
*/
void _BikeExplosionExplode_Start(sCycle *pCycle, f32 time)
{
    sBikeExplode *pExplode;
    sExplosionRes *pRes;
    s32 i;
    sVec3 up;
    sVec3 pos;

    pExplode = &pCycle->explode;
    pRes = pExplode->pRes;

    pExplode->doSmoking = 0;
    pExplode->doExploding = 1;
    Vec3_Set(&up, 0.0f, 1.0f, 0.0f);
    Vec3_Zero(&pos);

    SoundBikeExplosionBang(pCycle);

    Vec3_Set(&pos, 0.0f, 0.0f, 0.0f);
    pExplode->pExplodeFx = VeffectAdd((u32) pRes->pExplosionKaboom, pCycle, &pos, &up, VEFFECT_PARENT_CYCLE, &pCycle->explode.pExplodeFx, 0);

    for (i = 0; i < 10; i++) {
        sVec3 objPos;

        objPos = pCycle->pos;
        objPos.y -= 1.0f;
        pExplode->pDebris[i] = ObjectAdd((sObjectRes *) gCycleVar.pBikeResource->pExplosion->pExplosionChunks, &objPos,
                pCycle, gGameVar.gameTimeMS);
    }

    {
        sVec3 objPos = { 0.0f, 0.0f, 0.0f };

        Vec3_Add(&objPos, &objPos, &pCycle->pos);
        objPos.y -= 1.0f;
        pExplode->pBikeChunk = ObjectAdd((sObjectRes *) gCycleVar.pBikeResource->pExplosion->pExplosionDebris, &objPos,
                pCycle, gGameVar.gameTimeMS);
    }

    pExplode->flareAge = 0.0f;
}

/*
================
_BikeExplosionUpdate

Lets the smoke of a burning bike follow its speed
================
*/
void _BikeExplosionUpdate(sCycle *pCycle, f32 time)
{
    sBikeExplode *pExplode;

    pExplode = &pCycle->explode;

    if (pExplode->doExploding) {
        pExplode->flareAge += gExplosionFlareDecay * time;
        if (pExplode->flareAge > 1.0f) {
            pExplode->flareAge = 1.0f;
        }
    }

    // the faster the cycle, the longer its trail of smoke
    if (pExplode->doSmoking) {
        f32 scalepos;
        s32 j;

        scalepos = pCycle->physics.speed + 0.4f;
        if (scalepos > 1.0f) {
            scalepos = 1.0f;
        }

        for (j = 0; pExplode->pFireball && j < pExplode->pFireball->numParticles; j++) {
            sParticleSystem *pSystem;

            pSystem = pExplode->pFireball->pPsys[j];

            pSystem->pDesc->pInitialEnergyRamp->pEntries[0].value = (1.0f - scalepos) * 1.8f + scalepos * 0.1f;
            pSystem->pDesc->pInitialEnergyRamp->pEntries[1].value = (1.0f - scalepos) * 2.5f + scalepos * 0.5f;

            pSystem->pDesc->pInitialSpeedRamp->pEntries[0].value = (1.0f - scalepos) * 0.5f + scalepos * 7.0f;
            pSystem->pDesc->pInitialSpeedRamp->pEntries[1].value = (1.0f - scalepos) * 1.2f + scalepos * 8.0f;

            pSystem->emitterRate = (1.0f - scalepos) * 40.0f + scalepos * 120.0f;
        }
    }
}

/*
================
_BikeExplosionRender

Empty in this release
================
*/
void _BikeExplosionRender(sCycle *pCycle)
{
}

/*
================
_BikeExplosionDestroy

Empty in this release
================
*/
void _BikeExplosionDestroy(sCycle *pCycle)
{
}

/*
================
_BikeHeadlightInit

Allocates the vertices for the light on the ground
================
*/
void _BikeHeadlightInit(void)
{
    sHeadlightMgr *pBikeMgr = &gBikeHeadlightMgr;

    MemBlockAllocLo((memHandle *) &pBikeMgr->pXYZ, 501 * sizeof(*pBikeMgr->pXYZ));
    MemBlockAllocLo((memHandle *) &pBikeMgr->pEdge, 501 * sizeof(*pBikeMgr->pEdge));
    MemBlockAllocLo((memHandle *) &pBikeMgr->pColor, 501 * sizeof(*pBikeMgr->pColor));
    MemBlockAllocLo((memHandle *) &pBikeMgr->pUV, 501 * sizeof(*pBikeMgr->pUV));
}

/*
================
_BikeHeadlightTerm

Frees them
================
*/
void _BikeHeadlightTerm(void)
{
    sHeadlightMgr *pBikeMgr = &gBikeHeadlightMgr;

    MemBlockFree((memHandle *) &pBikeMgr->pXYZ);
    MemBlockFree((memHandle *) &pBikeMgr->pEdge);
    MemBlockFree((memHandle *) &pBikeMgr->pColor);
    MemBlockFree((memHandle *) &pBikeMgr->pUV);

    pBikeMgr->pXYZ = NULL;
    pBikeMgr->pEdge = NULL;
    pBikeMgr->pColor = NULL;
    pBikeMgr->pUV = NULL;
}

/*
================
BikeHeadlightRenderAll

Draws the headlights of all bikes. A player doesn't see their own from the bike
================
*/
void BikeHeadlightRenderAll(s32 cameraNum)
{
    s32 i;

    for (i = 0; i < gCycleVar.numCycles; i++) {
        sCycle *pCycle = &gCycleVar.cycle[i];

        if (pCycle->pPlayer->playerType == PLAYER_HUMAN && pCycle->cameraNum == cameraNum) {
            if (gHudVar.bike[cameraNum].firstPersonMode) {
                continue;
            }
        }
        _BikeHeadlightRenderGround(pCycle, cameraNum);
        _BikeHeadlightRenderBeam(pCycle);
        _BikeHeadlightRenderFlare(pCycle, cameraNum);
    }
}

/*
================
_BikeHeadlightRenderFlare

Draws a flare on both lights, larger and brighter the more they point at the camera
================
*/
void _BikeHeadlightRenderFlare(sCycle *pCycle, s32 cameraNum)
{
    sVec3 *pCameraPos;
    sVec3 headlightPos;
    sVec3 view;
    s32 i;
    s32 modelNo;
    sXTexture *pFlareTex;
    f32 flareWidthMax;
    f32 flareHeightMax;
    f32 flareWidthMin;
    f32 flareHeightMin;
    f32 flareCol[3];

    flareWidthMax = gBikeHeadlightParms.gBikeHeadlightFlareWidthMax;
    flareHeightMax = gBikeHeadlightParms.gBikeHeadlightFlareHeightMax;
    flareWidthMin = gBikeHeadlightParms.gBikeHeadlightFlareWidthMin;
    flareHeightMin = gBikeHeadlightParms.gBikeHeadlightFlareHeightMin;

    flareCol[0] = gBikeHeadlightParms.gBikeHeadlightFlareCol[0];
    flareCol[1] = gBikeHeadlightParms.gBikeHeadlightFlareCol[1];
    flareCol[2] = gBikeHeadlightParms.gBikeHeadlightFlareCol[2];

    if (pCycle->headlightState && !gNoHeadlight) {
        pCameraPos = XG4CameraGetPos(cameraNum);

        pFlareTex = gCycleVar.pBikeResource->pHeadlight->pHeadlightFlare;

        modelNo = CycleGetModel(pCycle);

        XMatrixMode(X_MODEL);
        XPushMatrix();
        XLoadIdentity();

        for (i = 0; i < 2; i++) {
            sVec3 tempPos;
            f32 currWidth;
            f32 currHeight;
            sMat33 camInv;    // unused in the original as well
            f32 dot;

            tempPos = ((sVec3 *) &gBikeHeadlightPos[modelNo * 6])[i];
            headlightPos = *(sVec3 *) &gCycleVar.pBikeResource->pBikes[modelNo]->pLODBike[0]->pHeadLightMat->Wx;
            headlightPos.x = tempPos.x;

            headlightPos.y += gBikeHeadlightFlareOffset;

            Vec3_MulMat(&headlightPos, &headlightPos, &pCycle->mat);
            Vec3_Add(&headlightPos, &headlightPos, &pCycle->pos);

            Vec3_Sub(&view, pCameraPos, &headlightPos);
            Vec3_Normalise(&view);

            // the flare is largest when the light points at the camera
            dot = Vec3_Dot(&view, ZDir(&pCycle->mat));

            currWidth = dot * flareWidthMax + (1.0f - dot) * flareWidthMin;
            currHeight = dot * flareHeightMax + (1.0f - dot) * flareHeightMin;

            if (dot > 0.0f) {
                sVec4 posList[4];
                u32 colList[4];
                sFXColor convCol;
                sVec2 uvList[4] = { { 1.0f, 1.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f } };
                s32 r;
                s32 g;
                s32 b;
                f32 lightDot;

                lightDot = dot * gBikeHeadlightFadeinAmount;

                if (lightDot > 1.0f) {
                    lightDot = 1.0f;
                } else if (lightDot < 0.0f) {
                    lightDot = 0.0f;
                }

                r = flareCol[0] * lightDot;
                g = flareCol[1] * lightDot;
                b = flareCol[2] * lightDot;

                if (r < 0) {
                    r = 0;
                } else if (r > 255) {
                    r = 255;
                }

                if (g < 0) {
                    g = 0;
                } else if (g > 255) {
                    g = 255;
                }

                if (b < 0) {
                    b = 0;
                } else if (b > 255) {
                    b = 255;
                }

                convCol.r = r;
                convCol.g = g;
                convCol.b = b;
                convCol.a = 255;

                colList[0] = *(u32 *) &convCol;
                colList[1] = *(u32 *) &convCol;
                colList[2] = *(u32 *) &convCol;
                colList[3] = *(u32 *) &convCol;

                _BillboardCreate(&headlightPos, pCameraPos, currWidth, currHeight, posList);

                XDepthMask(false);
                XEnable(X_DEPTH_TEST);

                XEnable(X_BLEND);
                XEnable(X_TEXTURE_PASS_0);
                XBlendFunc(0, X_BLEND_ADDITIVE);
                XDisable(X_LIGHTING);
                XSetTexture(0, pFlareTex);
                XEnable(X_CLIPPING);

                XVertexPointer((f32 *) posList, sizeof(posList[0]));
                XColorPointer((u8 *) colList, sizeof(colList[0]));
                XEdgeFlagPointer(NULL, 0);
                XTexCoordPointer(0, (f32 *) uvList, sizeof(uvList[0]));

                XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

                XDisable(X_CLIPPING);
                XVertexPointer(NULL, 0);
                XColorPointer(NULL, 0);
                XEdgeFlagPointer(NULL, 0);
                XTexCoordPointer(0, NULL, 0);
                XSetTexture(0, NULL);

                XDisable(X_TEXTURE_PASS_0);
                XDisable(X_BLEND);
                XBlendFunc(0, X_BLEND_NONE);

                XEnable(X_LIGHTING);
            }
        }

        XPopMatrix();
    }
}

/*
================
_BikeHeadlightRenderBeam

Empty in this release
================
*/
void _BikeHeadlightRenderBeam(sCycle *pCycle)
{
}

/*
================
_BikeHeadlightRenderGround

Draws the light on the ground: the polygons in front of the bike once more, with the headlight's picture on them
================
*/
void _BikeHeadlightRenderGround(sCycle *pCycle, s32 cameraNum)
{
    sHeadlightMgr *pBikeMgr = &gBikeHeadlightMgr;
    sMat33 viewMat;    // unused in the original as well
    sVec3 min;
    sVec3 max;
    sCompactColPoly *pPoly;
    s32 i;
    s32 numVert;
    sMat43 texMat;
    sVec3 headlightSrc;
    sFXColor cacheCol;
    sVec3 *pXYZ;
    u32 *pCol;
    s8 *pEdge;
    sVec2 *pUV;

    pXYZ = pBikeMgr->pXYZ;
    pCol = pBikeMgr->pColor;
    pEdge = pBikeMgr->pEdge;
    pUV = pBikeMgr->pUV;

    if (!pCycle->headlightState) {
        return;
    }

    if (!pCycle->status.renderModel) {
        return;
    }

    if (gNoHeadlight) {
        return;
    }

    // the box in front of the light
    {
        sVec3 foward;

        headlightSrc = gHeadlightOriginPos;
        Vec3_MulMat(&headlightSrc, &headlightSrc, &pCycle->mat);
        Vec3_Add(&headlightSrc, &headlightSrc, &pCycle->pos);

        min = headlightSrc;

        foward = *(sVec3 *) &pCycle->mat.Zx;
        Vec3_Scale(&foward, gHeadlightBoxRadius);
        Vec3_Add(&min, &min, &foward);
        max = min;
    }

    min.y -= gHeadlightBoxHeight;
    min.x -= gHeadlightBoxRadius;
    min.z -= gHeadlightBoxRadius;

    max.y += gHeadlightBoxHeight;
    max.x += gHeadlightBoxRadius;
    max.z += gHeadlightBoxRadius;

    XG4ColFindPolysApproxInBox(&min, &max);

    Mat43_SetIdentity(&texMat);

    // from the world to the headlight, which is turned downwards by gHeadlightRot
    {
        sVec3 basisx;        // unused in the original as well
        sVec3 basisy;        // unused in the original as well
        sVec3 basisz;        // unused in the original as well
        sVec3 targetPos;     // unused in the original as well
        sVec3 offsetDown;    // unused in the original as well
        sMat33 inv;
        sMat33 rot;

        Mat33_SetRotX(&rot, gHeadlightRot);
        Mat33_Mul(&rot, &rot, &pCycle->mat);

        inv = rot;
        Mat33_Transpose(&inv);

        XMatrixMode(X_MODEL);
        XPushMatrix();
        XLoadIdentity();
        XMultMatrix33(&inv);
        XTranslate(-headlightSrc.x, -headlightSrc.y, -headlightSrc.z);
        XGetMatrix43(&texMat);
        XPopMatrix();
    }

    cacheCol.r = gHeadlightIntensity;
    cacheCol.g = gHeadlightIntensity;
    cacheCol.b = gHeadlightIntensity;
    cacheCol.a = gHeadlightIntensity;

    for (i = 0, numVert = 0; i < gXG4ColVar.numPolysFound; i++) {
        sVec3 pointVec;
        sVec3 *pVert0;
        sVec3 *pVert1;
        sVec3 *pVert2;

        pPoly = gXG4ColVar.pPolysFound[i];
        if (pPoly->noShadow) {
            continue;
        }

        pVert0 = XG4ColPolyV0(pPoly);
        pVert1 = XG4ColPolyV1(pPoly);
        pVert2 = XG4ColPolyV2(pPoly);

        if (pPoly->type < 40) {
            pointVec = *pVert0;
            *pXYZ = pointVec;
            *pEdge = 1;
            *pCol = *(u32 *) &cacheCol;
            Vec3_MulMat43(&pointVec, &pointVec, &texMat);
            Vec3_Scale(&pointVec, gHeadlightScaleSize);
            pUV->x = pointVec.x + 0.5f;
            pUV->y = pointVec.y + 0.5f - 1.0f;

            numVert++;
            pUV++;
            pXYZ++;
            pCol++;
            pEdge++;

            if (numVert > 500) {
                break;
            }

            pointVec = *pVert1;
            *pXYZ = pointVec;
            *pEdge = 0;
            *pCol = *(u32 *) &cacheCol;
            Vec3_MulMat43(&pointVec, &pointVec, &texMat);
            Vec3_Scale(&pointVec, gHeadlightScaleSize);
            pUV->x = pointVec.x + 0.5f;
            pUV->y = pointVec.y + 0.5f - 1.0f;

            numVert++;
            pUV++;
            pXYZ++;
            pCol++;
            pEdge++;

            if (numVert > 500) {
                break;
            }

            pointVec = *pVert2;
            *pXYZ = pointVec;
            *pEdge = 0;
            *pCol = *(u32 *) &cacheCol;
            Vec3_MulMat43(&pointVec, &pointVec, &texMat);
            Vec3_Scale(&pointVec, gHeadlightScaleSize);
            pUV->x = pointVec.x + 0.5f;
            pUV->y = pointVec.y + 0.5f - 1.0f;

            numVert++;
            pUV++;
            pXYZ++;
            pCol++;
            pEdge++;

            if (numVert > 500) {
                break;
            }

            if (i == 166) {    // 500 vertices are at most 166 triangles
                break;
            }
        }
    }

    // move the light towards the camera by the depth that gHeadlightOffset has there
    {
        f32 zoffset;
        sVec3 refPoint;
        sMat33 camMatInv;
        sVec3 *pCameraPos = XG4CameraGetPos(cameraNum);
        sMat33 *pCameraMat = XG4CameraGetMatrix(cameraNum);

        camMatInv = *pCameraMat;
        Mat33_Transpose(&camMatInv);    // not used after this

        refPoint = pCycle->pos;
        Vec3_Sub(&refPoint, &refPoint, pCameraPos);
        Vec3_MulMat(&refPoint, &refPoint, pCameraMat);

        zoffset = 2.0f * gWorldRender.zfar * gWorldRender.znear / (gWorldRender.zfar + gWorldRender.znear);
        zoffset *= gHeadlightOffset / (refPoint.z * (refPoint.z + gHeadlightOffset));

        gCurrDepthRefPoint = refPoint;
        gCurrDepthOffset = zoffset;
        gCurrDepthDistance = Vec3_Len(&refPoint);

        XDepthOffset(zoffset);
    }

    XDepthMask(false);
    XTexClamp(X_CLAMP_CLAMP);
    XEnable(X_CLIPPING);
    XDisable(X_LIGHTING);
    XMatrixMode(X_MODEL);
    XPushMatrix();
    XLoadIdentity();

    XVertexPointer((f32 *) pBikeMgr->pXYZ, sizeof(*pBikeMgr->pXYZ));
    XColorPointer((u8 *) pBikeMgr->pColor, sizeof(*pBikeMgr->pColor));
    XEdgeFlagPointer(pBikeMgr->pEdge, sizeof(*pBikeMgr->pEdge));
    XTexCoordPointer(0, (f32 *) pBikeMgr->pUV, sizeof(*pBikeMgr->pUV));

    XDisable(X_ALPHA_TEST);
    XEnable(X_DEPTH_TEST);
    XEnable(X_TEXTURE_PASS_0);
    XDisable(X_TEXTURE_PASS_1);
    XDisable(X_TEXTURE_PASS_2);
    XDisable(X_TEXTURE_PASS_3);

    if (gHeadlightNoBlend) {
        XDisable(X_BLEND);
        XBlendFunc(0, X_BLEND_NONE);
    } else {
        XEnable(X_BLEND);
        XBlendFunc(0, X_BLEND_ADDITIVE);
    }

    XSetTexture(0, gCycleVar.pBikeResource->pHeadlight->pHeadlightGround);
    XDrawArrays(X_TRIANGLE_STRIP, 0, numVert);

    XVertexPointer(NULL, 0);
    XEdgeFlagPointer(NULL, 0);
    XColorPointer(NULL, 0);
    XTexCoordPointer(0, NULL, 0);

    XPopMatrix();
    XDisable(X_CLIPPING);
    XEnable(X_LIGHTING);
}

/*
================
CycleDoRespawn

Puts a bike back on the track, where it stands still
================
*/
static void CycleDoRespawn(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails;
    sVec3 pos;
    sVec3 start;
    sVec3 end;
    sVec3 right;
    sVec3 upward;
    sVec3 forward;
    sVec3 trackpos;
    sVec3 tracknorm;
    sMat33 orientation;    // unused in the original as well

    if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        BikeReSpawnFxStart(pCycle->pPlayer->playerNo);
    }

    // put the bike on the spline that it followed, and from there on the track
    pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
    SplineGetPosVel(pBikeDetails->pCurrSpline, &pos, &forward, pBikeDetails->splineFrac);
    Vec3_Normalise(&forward);
    XAISplineGetUpVector(pBikeDetails->pCurrSpline, pBikeDetails->splineFrac, &upward);

    Vec3_ScaleAddCopy(&start, &pos, &upward, 4.0f);
    Vec3_ScaleAddCopy(&end, &pos, &upward, -4.0f);

    if (XG4ColRayCast(&start, &end, &trackpos, &tracknorm, NULL)) {
        upward = tracknorm;
        Vec3_ScaleAddCopy(&pos, &trackpos, &tracknorm, 0.1f);
    }

    Vec3_Cross(&right, &forward, &upward);
    Vec3_Normalise(&right);
    Vec3_Cross(&upward, &right, &forward);
    Vec3_Normalise(&upward);

    pCycle->physics.basePos = pos;
    Mat33_SetFromVec3(&pCycle->physics.baseMat, &right, &upward, &forward);
    Mat33_IsUnit(&pCycle->physics.baseMat);    // the answer isn't used

    Vec3_Zero(&pCycle->physics.baseVel);
    pCycle->physics.speed = 0.0f;
    Vec3_Copy(&pCycle->physics.oldBasePos, &pCycle->physics.basePos);

    PhysicsUpdateMatrix(&pCycle->physics);

    pCycle->goingWrongWay = 0;
    pCycle->delayedRespawn = 0;
}

/*
================
CycleGoingWrongWay

A bike that goes the wrong way starts again after a while, unless it turns round before that
================
*/
void CycleGoingWrongWay(sCycle *pCycle, bool bGoingWrongWay)
{
    if (bGoingWrongWay) {
        if (!pCycle->delayedRespawn) {
            pCycle->goingWrongWay = true;
            pCycle->delayedRespawn = true;
        }
    } else if (pCycle->goingWrongWay) {
        pCycle->goingWrongWay = false;
        pCycle->delayedRespawn = false;
    }
}

/*
================
CycleHitEnableBigWeaponsPoly

The bike has come to a place where the big weapons work
================
*/
void CycleHitEnableBigWeaponsPoly(sCycle *pCycle)
{
    pCycle->bBigWeaponsDisabled = false;
}

/*
================
CycleHitDisableBigWeaponsPoly

The bike has come to a place where the big weapons don't work
================
*/
void CycleHitDisableBigWeaponsPoly(sCycle *pCycle)
{
    pCycle->bBigWeaponsDisabled = true;
}

/*
================
CycleHitEnteringSunlightPoly

The bike has come into the sun
================
*/
void CycleHitEnteringSunlightPoly(sCycle *pCycle)
{
    pCycle->bBikeSunlight = true;
}

/*
================
CycleHitLeavingSunlightPoly

The bike has come into the shade
================
*/
void CycleHitLeavingSunlightPoly(sCycle *pCycle)
{
    pCycle->bBikeSunlight = false;
}

/*
================
CycleHitEnteringWeatherPoly

The bike has come out into the weather: it starts for the bike's camera
================
*/
void CycleHitEnteringWeatherPoly(sCycle *pCycle)
{
    s32 cameranum;

    cameranum = pCycle->cameraNum;
    if (cameranum >= 0) {
        if (gWeatherVar.weatherActive[cameranum]) {
            pCycle->bBikeWeather = true;

            if (!gGameVar.bIsReplay || gWeatherVar.weatherReplay[cameranum] != 1) {
                WeatherStart(gWeatherVar.flags, cameranum, gWeatherVar.rate, gWeatherVar.startMode, 0);
                gWeatherVar.weather[cameranum].whiteOutFade = 1;
            }
        }
    }
}

/*
================
CycleHitLeavingWeatherPoly

A player's bike has come under a roof: the weather stops for its camera
================
*/
void CycleHitLeavingWeatherPoly(sCycle *pCycle)
{
    s32 cameranum;

    if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        cameranum = pCycle->cameraNum;
        if (cameranum >= 0) {
            if (gWeatherVar.weatherActive[cameranum]) {
                pCycle->bBikeWeather = false;

                if (!gGameVar.bIsReplay || gWeatherVar.weatherReplay[cameranum] != 1) {
                    WeatherStop(0, cameranum, 0);
                    gWeatherVar.weather[cameranum].whiteOutFade = 2;
                }
            }
        }
    }
}

/*
================
CycleRenderBikeWithSusp

Draws a bike with its rider, its wheels and its suspension in the level of detail that suits the distance to the camera
================
*/
void CycleRenderBikeWithSusp(sCycle *pCycle)
{
    sNEWBikeXMDList *pBikeXMDList;
    s32 i;
    s32 modelNo;
    s32 LODLevel;
    sNEWSingleBikeRes *pBikeRes;
    sLightingData *pLightData;
    f32 distance;
    f32 speedScale;
    s32 visresult;
    sVec3 min;
    sVec3 max;
    sVec3 modelOffset;
    sVec3 pos;
    sVec3 forkvector;
    sMat33 m33;
    sVec3 *pBodyPos;
    sMat33 *pBodyMat;
    u32 riderModel;

    riderModel = pCycle->pPlayer->rider;

    pBodyPos = &pCycle->pos;
    pBodyMat = &pCycle->mat;

    if (!pCycle->status.renderModel) {
        return;
    }

    // the bike whose rider the camera looks through isn't drawn
    if (pCycle->pPlayer->wasHuman && (gGameVar.gameState == GAME_STATE_COUNTDOWN || gGameVar.gameState == GAME_STATE_RACE)) {
        if (gXG4CameraVar.XG4Camera[pCycle->cycleNo].cameraMode == XG4CAMERA_MODE_COCKPIT
                && gWorldRender.cameraNum == pCycle->cycleNo) {
            return;
        }
    }
    if (gGameVar.gameState == GAME_STATE_RACEFLYBY) {
        return;
    }

    distance = Vec3_Distance(WorldRenderGetActiveCameraPos(), pBodyPos);

    if (distance <= gBikeHighDis) {
        LODLevel = BIKE_LOD_HIGH;
    } else if (distance <= gBikeMedDis) {
        LODLevel = 1;
    } else if (distance <= gBikeLowDis) {
        LODLevel = 0;
    } else {
        // too far away, but a replay shows it all the same
        LODLevel = 0;
        if (!gGameVar.bIsReplay) {
            return;
        }
    }

    modelNo = CycleGetModel(pCycle);
    pBikeRes = gCycleVar.pBikeResource->pBikes[modelNo];
    pBikeXMDList = pBikeRes->pLODBike[LODLevel];

    min.x = pBodyPos->x + pBikeXMDList->pAABBMin->x;
    min.y = pBodyPos->y + pBikeXMDList->pAABBMin->y;
    min.z = pBodyPos->z + pBikeXMDList->pAABBMin->z;
    max.x = pBodyPos->x + pBikeXMDList->pAABBMax->x;
    max.y = pBodyPos->y + pBikeXMDList->pAABBMax->y;
    max.z = pBodyPos->z + pBikeXMDList->pAABBMax->z;

    visresult = WorldCullVisibilityAABB(&min, &max);
    if (visresult == ALL_OUT) {
        pCycle->visible = 0;
        return;
    }
    pCycle->visible = 1;

    if (visresult == INTERSECTION) {
        XEnable(X_CLIPPING);
    } else {
        XDisable(X_CLIPPING);
    }

    // this speed isn't used: speedScale is set again below, for the tyres
    if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        speedScale = pCycle->physics.speed;
    } else {
        speedScale = gAIVar.raceAIBikeDetails[pCycle->cycleNo].currentSpeed;
    }
    if (speedScale > 1.0f) {
        speedScale = 1.0f;
    }

    XEnable(X_LIGHTING);
    XLightingMode(X_LIGHT_DIRECTIONAL);

    pLightData = &pCycle->lightData;

    for (i = 0; i < pLightData->numLights; i++) {
        XEnable(X_LIGHT_0 + i);
        XLight(X_LIGHT0 + i, 10000.0f, pLightData->lights[i].direction.x, pLightData->lights[i].direction.y,
                pLightData->lights[i].direction.z, pLightData->lights[i].color.r * 255.0f,
                pLightData->lights[i].color.g * 255.0f, pLightData->lights[i].color.b * 255.0f);
    }
    for (; i < 4; i++) {
        XDisable(X_LIGHT_0 + i);
        XLight(X_LIGHT0 + i, 0.0f, 0.0f, -1.0f, 0.0f, 0, 0, 0);
    }

    WorldRenderSetAmbientLight();

    X_ATXSetToFrame(1, CycleGetLivery(pCycle));

    // the faster the bike, the more its tyres are blurred
    speedScale = pCycle->physics.speed * (225.0f * gPhysicsVar.physicsMPHScale);
    if (speedScale < gLowTyreSpeed * 2.2f) {
        X_ATXSetToFrame(2, 0);
    } else if (speedScale < gMediumTyreSpeed * 2.2f) {
        X_ATXSetToFrame(2, 1);
    } else {
        X_ATXSetToFrame(2, 2);
    }

    // the harder it brakes, the brighter its brake lights glow
    if (pCycle->physics.brake < 0.1) {
        X_ATXSetToFrame(5, 0);
    } else if (pCycle->physics.brake < 0.2) {
        X_ATXSetToFrame(5, 1);
    } else if (pCycle->physics.brake < 0.3) {
        X_ATXSetToFrame(5, 2);
    } else if (pCycle->physics.brake < 0.4) {
        X_ATXSetToFrame(5, 3);
    } else if (pCycle->physics.brake < 0.5) {
        X_ATXSetToFrame(5, 4);
    } else if (pCycle->physics.brake < 0.6) {
        X_ATXSetToFrame(5, 5);
    } else {
        X_ATXSetToFrame(5, 6);
    }

    if (gWorldRender.bFog == true) {
        XEnable(X_FOG);
    }

    Vec3_Copy(&modelOffset, (sVec3 *) &pBikeXMDList->pBody->mat.Wx);
    Vec3_Neg(&modelOffset);
    modelOffset.y += gCycleModelAdjustY[modelNo];

    XMatrixMode(X_MODEL);
    XPushMatrix();
    XTranslate(pBodyPos->x, pBodyPos->y, pBodyPos->z);
    XMultMatrix33(pBodyMat);

    // the rider
    XPushMatrix();
    pos.x = modelOffset.x;
    pos.y = modelOffset.y;
    pos.z = modelOffset.z;
    if (CycleGetModel(pCycle) == 1) {
        // on this model the rider sits a little lower and further back
        pos.z += -0.071f;
        pos.y += -0.006f;
    }
    XTranslate(pos.x, pos.y, pos.z);
    XRenderObject(gCycleVar.pBikeResource->pRiders[riderModel]);
    XPopMatrix();

    if (pBikeXMDList->pBody) {
        XPushMatrix();
        Vec3_Add(&pos, (sVec3 *) &pBikeXMDList->pBody->mat.Wx, &modelOffset);
        XTranslate(pos.x, pos.y, pos.z);
        XRenderObject(pBikeXMDList->pBody->pMesh);
        XPopMatrix();
    }

    // the front fork, and the wheel at its end
    if (pBikeXMDList->pFrontFork) {
        XPushMatrix();
        Vec3_Add(&pos, (sVec3 *) &pBikeXMDList->pFrontFork->mat.Wx, &modelOffset);
        XTranslate(pos.x, pos.y, pos.z);
        Mat33_SetRotXFloat(&m33, pCycle->frontForksAngle);
        XMultMatrix33(&m33);
        XRenderObject(pBikeXMDList->pFrontFork->pMesh);
        XPopMatrix();

        if (pBikeXMDList->pFrontWheel) {
            XPushMatrix();
            Vec3_Sub(&forkvector, (sVec3 *) &pBikeXMDList->pFrontWheel->mat.Wx, (sVec3 *) &pBikeXMDList->pFrontFork->mat.Wx);
            Vec3_MulMat(&forkvector, &forkvector, &m33);
            Vec3_AddEq(&pos, &forkvector);
            XTranslate(pos.x, pos.y, pos.z);
            Mat33_SetRotXFloat(&m33, pCycle->frontWheelRot);
            XMultMatrix33(&m33);
            XRenderObject(pBikeXMDList->pFrontWheel->pMesh);
            XPopMatrix();
        }
    }

    // the rear fork and its wheel
    if (pBikeXMDList->pBackFork) {
        XPushMatrix();
        Vec3_Add(&pos, (sVec3 *) &pBikeXMDList->pBackFork->mat.Wx, &modelOffset);
        XTranslate(pos.x, pos.y, pos.z);
        Mat33_SetRotXFloat(&m33, pCycle->rearForksAngle);
        XMultMatrix33(&m33);
        XRenderObject(pBikeXMDList->pBackFork->pMesh);
        XPopMatrix();

        if (pBikeXMDList->pBackWheel) {
            XPushMatrix();
            Vec3_Sub(&forkvector, (sVec3 *) &pBikeXMDList->pBackWheel->mat.Wx, (sVec3 *) &pBikeXMDList->pBackFork->mat.Wx);
            Vec3_MulMat(&forkvector, &forkvector, &m33);
            Vec3_AddEq(&pos, &forkvector);
            XTranslate(pos.x, pos.y, pos.z);
            Mat33_SetRotXFloat(&m33, pCycle->rearWheelRot);
            XMultMatrix33(&m33);
            XRenderObject(pBikeXMDList->pBackWheel->pMesh);
            XPopMatrix();
        }
    }

    if (pBikeXMDList->pCanopy) {
        XPushMatrix();
        Vec3_Add(&pos, (sVec3 *) &pBikeXMDList->pCanopy->mat.Wx, &modelOffset);
        XTranslate(pos.x, pos.y, pos.z);
        XRenderObject(pBikeXMDList->pCanopy->pMesh);
        XPopMatrix();
    }

    // the parts that an improved bike has
    if (pBikeXMDList->pTierOne && CycleGetSubModel(pCycle)) {
        XPushMatrix();
        Vec3_Add(&pos, (sVec3 *) &pBikeXMDList->pTierOne->mat.Wx, &modelOffset);
        XTranslate(pos.x, pos.y, pos.z);
        XRenderObject(pBikeXMDList->pTierOne->pMesh);
        XPopMatrix();
    }
    if (pBikeXMDList->pTierTwo && CycleGetSubModel(pCycle) == 2) {
        XPushMatrix();
        Vec3_Add(&pos, (sVec3 *) &pBikeXMDList->pTierTwo->mat.Wx, &modelOffset);
        XTranslate(pos.x, pos.y, pos.z);
        XRenderObject(pBikeXMDList->pTierTwo->pMesh);
        XPopMatrix();
    }

    XPopMatrix();

    XDisable(X_LIGHTING);
    XDisable(X_FOG);
}

/*
================
CycleRenderBike

Draws a bike
================
*/
void CycleRenderBike(sCycle *pCycle)
{
    CycleRenderBikeWithSusp(pCycle);
}
