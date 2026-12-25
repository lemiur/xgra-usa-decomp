// physics.c -- the cycles' physics: steering, speed, grip, and contact with the track and walls

#include "common.h"
#include "xg4col/inc/xg4colPrivate.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "player.h"
#include "cycle.h"
#include "input/inc/input.h"
#include "XG4Camera.h"
#include "utility.h"

static void PhysicsBikeObjectCollisions(void);
static void PhysicsBikeBikeCollisions(void);
static inline void PhysicsBikeBikeCollisionHandler(sPhysics *pPhysicsA, sPhysics *pPhysicsB);

sPhysicsVars gPhysicsVar;
sPhysicsDef gPhysicsBikeBaseDef[3];
sPhysicsDef gPhysicsEditDef;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;
static bool bMaxAccel;

static const sPhysicsDef gPhysicsBikeBaseDefInit[3] = {
    {
        0.00335f, 0.00887f, 0.00409f, 0.00271f, 0.0052f, 0.95f, 0.007f, 0.001f, 0.03f, 0.0247f, 0.793f, 0.0401f,
        0.02f, 10, 20, 50, 50, 0, 0, 50, 10, { 0 }, { 0 }
    },
    {
        0.00335f, 0.00887f, 0.01111f, 0.00347f, 0.0036f, 0.933f, 0.007f, 0.001f, 0.031f, 0.0212f, 0.793f, 0.0401f,
        0.02f, 10, 20, 50, 50, 0, 0, 50, 10, { 0 }, { 0 }
    },
    {
        0.0035f, 0.00874f, 0.0085f, 0.003f, 0.00554f, 0.949f, 0.007f, 0.001f, 0.03f, 0.0212f, 0.793f, 0.0401f,
        0.02f, 10, 20, 50, 50, 0, 0, 50, 10, { 0 }, { 0 }
    }
};

static float gBoostStripIncrement = 0.08f;
static float gBoostStripConsume = 0.01f;
static float gMaxBoostTime = 5.0f;
static float wheel_resistance = 0.002f;
static float thrust_factor = 0.005f;
static float wheel_inertia = 1.0f;
static float grip_threshold = 0.004f;
static float regrip_threshold = 0.004f;

/*
================
XDir

The x axis of a matrix: to the right of the cycle
================
*/
static inline sVec3 *XDir(sMat33 *pMat)
{
    return (sVec3 *) &pMat->Xx;
}

/*
================
YDir

The y axis of a matrix: up from the cycle
================
*/
static inline sVec3 *YDir(sMat33 *pMat)
{
    return (sVec3 *) &pMat->Yx;
}

/*
================
ZDir

The z axis of a matrix: forwards
================
*/
static inline sVec3 *ZDir(sMat33 *pMat)
{
    return (sVec3 *) &pMat->Zx;
}

/*
================
PhysicsInit

Sets up what all cycles have in common, and the curves of the brakes
================
*/
void PhysicsInit(void *unused)
{
    sControlsCurve curve;
    int i;

    memcpy(gPhysicsBikeBaseDef, gPhysicsBikeBaseDefInit, sizeof(gPhysicsBikeBaseDef));

    gPhysicsVar.trackGravityStrength = 1.0f / 1440.0f;
    gPhysicsVar.flightGravityStrength = 0.0021875f;

    gPhysicsVar.accelPowerFactor = 2.0f;
    gPhysicsVar.accelDragFactor = 1.5f;
    gPhysicsVar.topSpeedDragFactor = 2.0f;
    gPhysicsVar.topSpeedPowerFactor = 0.1f;
    gPhysicsVar.gripStrengthFactor = 1.0f;

    gPhysicsVar.speedModFactor = 1.5f;
    gPhysicsVar.handlingModFactor = 1.3f;
    gPhysicsVar.accelModFactor = 0.701f;

    gPhysicsVar.colSpeedLoss = 0.1f;
    gPhysicsVar.colVelDirBounce = 0.01f;
    gPhysicsVar.colRepulse = 0.005f;

    gPhysicsVar.physicsMPHScale = 2.2f;

    gPhysicsVar.ntDragFactor = 1.1f;
    gPhysicsVar.ntPowerFactor = 0.8f;
    gPhysicsVar.ntSteerFactor = 1.45f;
    gPhysicsVar.ntGripFactor = 0.93f;

    for (i = 0; i < 3; i++) {
        curve.deadzone = gPhysicsBikeBaseDef[i].ABZeroZone;
        curve.fullzone = gPhysicsBikeBaseDef[i].ABFullZone;
        curve.ramp1 = gPhysicsBikeBaseDef[i].ABRampBot;
        curve.ramp2 = gPhysicsBikeBaseDef[i].ABRampTop;
        ControlsCalcInputCurve(&curve, (char *) gPhysicsBikeBaseDef[i].ABtable);

        curve.deadzone = gPhysicsBikeBaseDef[i].WBZeroZone;
        curve.fullzone = gPhysicsBikeBaseDef[i].WBFullZone;
        curve.ramp1 = gPhysicsBikeBaseDef[i].WBRampBot;
        curve.ramp2 = gPhysicsBikeBaseDef[i].WBRampTop;
        ControlsCalcInputCurve(&curve, (char *) gPhysicsBikeBaseDef[i].WBtable);
    }
}

/*
================
PhysicsGetCycleNo

The number of the cycle that this physics belongs to
================
*/
static int PhysicsGetCycleNo(sPhysics *pPhysics)
{
    int cycleNo;

    for (cycleNo = 0; cycleNo < 8; cycleNo++) {
        if (pPhysics == &gCycleVar.cycle[cycleNo].physics) {
            return cycleNo;
        }
    }
    return 0;
}

/*
================
PhysicsGetCycle

The cycle that this physics belongs to
================
*/
static sCycle *PhysicsGetCycle(sPhysics *pPhysics)
{
    int cycleNo;

    for (cycleNo = 0; cycleNo < 8; cycleNo++) {
        if (pPhysics == &gCycleVar.cycle[cycleNo].physics) {
            return &gCycleVar.cycle[cycleNo];
        }
    }
    return NULL;
}

/*
================
PhysicsUpdateControls

Turns the input into thrust, brakes and steering, which change only so fast
================
*/
static void PhysicsUpdateControls(sCycle *pCycle)
{
    sPhysics *pPhysics;
    sPhysicsDef *pDef;
    sCycleInput *pInput;
    float targetSteer;
    float comboChange;
    int idx;

    pPhysics = &pCycle->physics;
    pInput = &pCycle->input;
    pDef = &pPhysics->def;

    if (gGameVar.gameState == GAME_STATE_COUNTDOWN) {
        pPhysics->rawcombothrust = 0.0f;
        pPhysics->combothrust = 0.0f;
        pPhysics->thrust = 0.0f;
        pPhysics->airbrake = 0.0f;
        pPhysics->brake = 0.0f;
        pPhysics->pitch = 0.0f;
        pPhysics->steering = 0.0f;
        return;
    }

    pPhysics->rawcombothrust = pInput->thrust / 127.0f;
    comboChange = pPhysics->rawcombothrust - pPhysics->combothrust;
    if ((pPhysics->rawcombothrust > 0.0f && pPhysics->combothrust < 0.0f)
            || (pPhysics->rawcombothrust < 0.0f && pPhysics->combothrust > 0.0f)) {
        comboChange = -pPhysics->combothrust;
    } else if (comboChange > pDef->thrustChangeLimit) {
        comboChange = pDef->thrustChangeLimit;
    } else if (comboChange < -pDef->thrustChangeLimit) {
        comboChange = -pDef->thrustChangeLimit;
    }
    pPhysics->combothrust += comboChange;

    if (comboChange == pDef->thrustChangeLimit || pPhysics->combothrust >= 0.99f || pPhysics->rawcombothrust <= 0.01f) {
        bMaxAccel = true;
    } else {
        bMaxAccel = false;
    }

    if (pPhysics->combothrust > 0.0f) {
        pPhysics->thrust = pPhysics->combothrust;
    } else {
        pPhysics->thrust = 0.0f;
    }

    idx = 63.5f - pPhysics->combothrust * 63.5f;
    pPhysics->airbrake = pPhysics->pBase->ABtable[idx] / 127.0f;

    if (pPhysics->combothrust < 0.0f) {
        idx = -(pPhysics->combothrust * 127.0f);
        pPhysics->brake = pPhysics->pBase->WBtable[idx] / 127.0f;
    } else {
        pPhysics->brake = 0.0f;
    }

    // no wheel brake below 10 miles per hour
    if (pPhysics->speed < 10.0f / (gPhysicsVar.physicsMPHScale * 225.0f)) {
        pPhysics->brake = 0.0f;
    }

    pPhysics->pitch = pInput->pitch;

    targetSteer = pInput->steer / 127.0f;
    targetSteer = targetSteer < -1.0f ? -1.0f : targetSteer > 1.0f ? 1.0f : targetSteer;
    pPhysics->steering = ControlsDampedInput(targetSteer, pPhysics->steering, &pPhysics->steerChange,
            pDef->steerChangeLimit, pDef->steerChangeLimitD2);
}

/*
================
ResetWheelPos

Puts the wheels where they belong under the cycle
================
*/
static void ResetWheelPos(sPhysics *pPhysics)
{
    sVec3 delta;

    Vec3_MulMat(&delta, &pPhysics->frontWheelOffset, &pPhysics->baseMat);
    Vec3_Add(&pPhysics->frontWheelPos, &pPhysics->basePos, &delta);
    Vec3_MulMat(&delta, &pPhysics->rearWheelOffset, &pPhysics->baseMat);
    Vec3_Add(&pPhysics->rearWheelPos, &pPhysics->basePos, &delta);
}

/*
================
PhysicsMtlIsOffTrack

Whether this is the ground beside the track
================
*/
static inline bool PhysicsMtlIsOffTrack(int mtlId)    // our name
{
    if (mtlId >= 10 && mtlId <= 25) {
        return true;
    }
    return false;
}

/*
================
PhysicsMtlIsTrack

Whether this is the track
================
*/
static inline bool PhysicsMtlIsTrack(int mtlId)    // our name
{
    if (mtlId >= 1 && mtlId <= 7) {
        return true;
    }
    return false;
}

/*
================
PhysicsMtlIsWall

Whether this is a wall
================
*/
static inline bool PhysicsMtlIsWall(int mtlId)    // our name
{
    if (mtlId >= 30 && mtlId <= 35) {
        return true;
    }
    return false;
}

/*
================
PhysicsMtlIsGround

Whether a cycle can ride on this
================
*/
static inline bool PhysicsMtlIsGround(int mtlId)    // our name
{
    if (mtlId >= 1 && mtlId <= 25) {
        return true;
    }
    return false;
}

/*
================
PhysicsCheckEmbedded

Pushes a cycle away from a wall that its front wheel is stuck in, on either side
================
*/
void PhysicsCheckEmbedded(sVec3 *pVel, sPhysics *pPhysics)
{
    float dotp;
    sVec3 wheelPos;
    sVec3 start;
    sVec3 end;
    sVec3 hitPos;
    sVec3 hitNorm;
    sVec3 vec;
    int hitMtl;

    PhysicsGetCycleNo(pPhysics);    // the result isn't used

    wheelPos = pPhysics->frontWheelPos;
    start = wheelPos;
    Vec3_Add(&end, &start, XDir(&pPhysics->baseMat));

    if (XG4ColRayCast(&start, &end, &hitPos, &hitNorm, &hitMtl)) {
        if (PhysicsMtlIsWall(hitMtl)) {
            Vec3_Sub(&vec, &hitPos, &wheelPos);
            dotp = Vec3_Len(&vec);
            if (dotp < BIKE_WHEEL_RADIUS) {
                Vec3_ScaleAdd(pVel, XDir(&pPhysics->baseMat), dotp - BIKE_WHEEL_RADIUS);
                pPhysics->bProblemPoly = true;
                pPhysics->problemNormal = hitNorm;
            }
        }
        return;
    }

    start = wheelPos;
    Vec3_Sub(&end, &start, XDir(&pPhysics->baseMat));

    if (XG4ColRayCast(&start, &end, &hitPos, &hitNorm, &hitMtl)) {
        if (PhysicsMtlIsWall(hitMtl)) {
            Vec3_Sub(&vec, &hitPos, &wheelPos);
            dotp = Vec3_Len(&vec);
            if (dotp < BIKE_WHEEL_RADIUS) {
                Vec3_ScaleAdd(pVel, XDir(&pPhysics->baseMat), BIKE_WHEEL_RADIUS - dotp);
                pPhysics->bProblemPoly = true;
                pPhysics->problemNormal = hitNorm;
            }
        }
    }
}

/*
================
PhysicsUpdateVelocity

Adds all forces up, and moves the cycle by its new speed
================
*/
static void PhysicsUpdateVelocity(sPhysics *pPhysics)
{
    sPhysicsDef *pDef;
    sVec3 dragAcc;
    sVec3 brakeAcc;
    sVec3 thrustAcc;
    sVec3 gravityAcc;
    sVec3 magneticAcc;
    sVec3 gripAcc;
    sVec3 sideslipAcc;
    sVec3 velocity;
    sVec3 delta;
    sVec3 oldVel;
    float drag;
    float power;
    float f;
    float brake;
    sVec3 forward;
    sVec3 upwards;
    sVec3 right;
    sVec3 start;
    sVec3 end;
    sVec3 vec;
    sVec3 hitPos;
    sVec3 hitNorm;
    float lateralVel;
    int hitMtl;
    int cycleNo;

    cycleNo = PhysicsGetCycleNo(pPhysics);
    pDef = &pPhysics->def;

    // at least half thrust with a speed item, and on a boost strip
    if (gCycleVar.cycle[cycleNo].items.speedIncreaseValue != 0.0f) {
        if (pPhysics->thrust < 0.5f) {
            pPhysics->thrust = 0.5f;
        }
    }
    if (pPhysics->trackColType == TRACK_SPEED_STRIP && !PhysicsLevelSkipSpeedStrips()) {
        if (pPhysics->thrust < 0.5f) {
            pPhysics->thrust = 0.5f;
        }
    }

    power = pPhysics->thrust * pDef->enginePower;

    if (pPhysics->trackColType == TRACK_SPEED_STRIP && !PhysicsLevelSkipSpeedStrips()) {
        pPhysics->powerBooster += gBoostStripIncrement;
        pPhysics->powerBooster -= pPhysics->powerBooster * (gBoostStripIncrement - gBoostStripConsume) / gMaxBoostTime;
    }
    if (pPhysics->powerBooster > 0.0f) {
        pPhysics->powerBooster -= gBoostStripConsume;
        if (pPhysics->powerBooster < 0.0f) {
            pPhysics->powerBooster = 0.0f;
        }
    }

    if (pPhysics->bRearWheelContact == false) {
        power = 0.0f;
    }
    Vec3_ScaleCopy(&thrustAcc, ZDir(&pPhysics->baseMat), power);

    drag = pPhysics->speed * pDef->drag;

    if (PhysicsMtlIsOffTrack(pPhysics->trackColType) || pPhysics->trackColType == 7) {
        if (PlayerGetPlayer(cycleNo)->inputType == PLAYER_HUMAN) {
            InputPadPlayEffect(cycleNo, PAD_EFFECT_ABRASION, 64, 0);
        }
    }
    Vec3_ScaleCopy(&dragAcc, &pPhysics->baseVel, -drag);

    Vec3_Set(&pPhysics->gravityDirection, 0.0f, -1.0f, 0.0f);

    if (pPhysics->trackColType == TRACK_IN_AIR) {
        Vec3_ScaleCopy(&gravityAcc, &pPhysics->gravityDirection, gPhysicsVar.flightGravityStrength);
    } else {
        Vec3_ScaleCopy(&gravityAcc, &pPhysics->gravityDirection, gPhysicsVar.trackGravityStrength);
    }

    // the track holds the cycle, also upside down
    if (PhysicsMtlIsTrack(pPhysics->trackColType)) {
        Vec3_ScaleCopy(&magneticAcc, &pPhysics->trackNormal, gravityAcc.y * 5.0f);
    } else {
        Vec3_Zero(&magneticAcc);
    }

    // next to the track it slips down a slope
    Vec3_Zero(&sideslipAcc);
    if (PhysicsMtlIsOffTrack(pPhysics->trackColType)) {
        f = Vec3_Dot(&gravityAcc, &pPhysics->trackNormal);
        Vec3_Copy(&sideslipAcc, &gravityAcc);
        Vec3_ScaleAdd(&sideslipAcc, &pPhysics->trackNormal, -f);
    }

    if (pPhysics->combothrust < -0.9f && pPhysics->speed > 0.02f) {
        pPhysics->bWheelLock = true;
        brake = pPhysics->brake * pDef->wheelBrakeSlipStrength;
        if (PlayerGetPlayer(cycleNo)->inputType == PLAYER_HUMAN) {
            InputPadPlayEffect(cycleNo, PAD_EFFECT_ABRASION, 64, 0);
        }
    } else {
        pPhysics->bWheelLock = false;
        brake = pPhysics->brake * pDef->wheelBrakeStrength;
    }

    if (pPhysics->rawcombothrust > 0.9f && pPhysics->speed < 0.04f
            && (pPhysics->combothrust < 0.3f || pPhysics->bWheelSpin)) {
        pPhysics->bWheelSpin = true;
        if (PlayerGetPlayer(cycleNo)->inputType == PLAYER_HUMAN) {
            InputPadPlayEffect(cycleNo, PAD_EFFECT_ABRASION, 64, 0);
        }
    } else {
        pPhysics->bWheelSpin = false;
    }

    if (PhysicsMtlIsGround(pPhysics->trackColType)) {
        Vec3_Copy(&vec, &pPhysics->baseVel);
        Vec3_Normalise(&vec);
        Vec3_ScaleCopy(&brakeAcc, &vec, -brake);

        lateralVel = Vec3_Dot(XDir(&pPhysics->baseMat), &pPhysics->baseVel);
        if (lateralVel > pDef->gripStrength) {
            pPhysics->gripMag = -pDef->slipStrength;
            pPhysics->bSlipping = true;
        } else if (lateralVel < -pDef->gripStrength) {
            pPhysics->gripMag = pDef->slipStrength;
            pPhysics->bSlipping = true;
        } else {
            pPhysics->gripMag = -lateralVel;
            pPhysics->bSlipping = false;
        }
        pPhysics->lateralVel = lateralVel;
        Vec3_ScaleCopy(&gripAcc, XDir(&pPhysics->baseMat), pPhysics->gripMag);
    } else {
        pPhysics->bSlipping = false;
        Vec3_Zero(&gripAcc);
        Vec3_Zero(&brakeAcc);
    }

    velocity = pPhysics->baseVel;
    Vec3_AddEq(&velocity, &thrustAcc);
    Vec3_AddEq(&velocity, &brakeAcc);
    Vec3_AddEq(&velocity, &dragAcc);
    Vec3_AddEq(&velocity, &gravityAcc);
    Vec3_AddEq(&velocity, &magneticAcc);
    Vec3_AddEq(&velocity, &sideslipAcc);
    Vec3_AddEq(&velocity, &gripAcc);

    Vec3_AddEq(&velocity, &pPhysics->directForce);
    Vec3_Set(&pPhysics->directForce, 0.0f, 0.0f, 0.0f);
    Vec3_AddEq(&velocity, &pPhysics->directDampedForce);
    Vec3_Scale(&pPhysics->directDampedForce, pPhysics->directDampRate);

    PhysicsCheckEmbedded(&velocity, pPhysics);

    pPhysics->frontWheelVel = velocity;
    pPhysics->rearWheelVel = velocity;

    if (pPhysics->bFrontWheelContact) {
        f = Vec3_Dot(&pPhysics->frontWheelContactNorm, &velocity);
        if (f < 0.0f) {
            Vec3_ScaleAdd(&pPhysics->frontWheelVel, &pPhysics->frontWheelContactNorm, -f);
        }
    }
    if (pPhysics->bRearWheelContact) {
        f = Vec3_Dot(&pPhysics->rearWheelContactNorm, &velocity);
        if (f < 0.0f) {
            Vec3_ScaleAdd(&pPhysics->rearWheelVel, &pPhysics->rearWheelContactNorm, -f);
        }
    }

    Vec3_AddEq(&pPhysics->frontWheelPos, &pPhysics->frontWheelVel);
    Vec3_AddEq(&pPhysics->rearWheelPos, &pPhysics->rearWheelVel);

    // the wheels say where the cycle is and which way it faces
    Vec3_Sub(&forward, &pPhysics->frontWheelPos, &pPhysics->rearWheelPos);
    Vec3_Normalise(&forward);
    Vec3_Cross(&right, &forward, YDir(&pPhysics->baseMat));
    Vec3_Normalise(&right);
    Vec3_Cross(&upwards, &right, &forward);
    Vec3_Normalise(&upwards);
    *XDir(&pPhysics->baseMat) = right;
    *YDir(&pPhysics->baseMat) = upwards;
    *ZDir(&pPhysics->baseMat) = forward;
    Mat33_IsUnit(&pPhysics->baseMat);    // the result isn't used

    Vec3_MulMat(&delta, &pPhysics->frontWheelOffset, &pPhysics->baseMat);
    Vec3_Sub(&pPhysics->basePos, &pPhysics->frontWheelPos, &delta);

    oldVel = pPhysics->baseVel;
    Vec3_Sub(&pPhysics->baseVel, &pPhysics->basePos, &pPhysics->oldBasePos);
    Vec3_Sub(&pPhysics->acc, &pPhysics->baseVel, &oldVel);

    if (CycleGetCycle(cycleNo)->status.dyingState == 1) {
        Vec3_Zero(&pPhysics->baseVel);
    }

    // never slower than 10 miles per hour
    f = Vec3_Dot(&pPhysics->baseVel, ZDir(&pPhysics->baseMat));
    if (f < 10.0f / (gPhysicsVar.physicsMPHScale * 225.0f)) {
        Vec3_ScaleAdd(&pPhysics->baseVel, ZDir(&pPhysics->baseMat), 10.0f / (gPhysicsVar.physicsMPHScale * 225.0f) - f);
    }

    pPhysics->speed = Vec3_Len(&pPhysics->baseVel);
    if (pPhysics->speed > 0.0f) {
        Vec3_ScaleCopy(&pPhysics->dir, &pPhysics->baseVel, 1.0f / pPhysics->speed);
    } else {
        Vec3_Set(&pPhysics->dir, 0.0f, 0.0f, 0.0f);
    }

    // the ground under the cycle
    Vec3_ScaleCopy(&vec, YDir(&pPhysics->baseMat), 5.0f);
    Vec3_Sub(&end, &pPhysics->basePos, &vec);
    Vec3_ScaleCopy(&vec, YDir(&pPhysics->baseMat), 1.5f);
    Vec3_Add(&start, &pPhysics->basePos, &vec);
    hitMtl = 0;
    if (XG4ColRayCast(&start, &end, &hitPos, &hitNorm, &hitMtl) && PhysicsMtlIsGround(hitMtl)) {
        pPhysics->trackNormal = hitNorm;
    } else {
        pPhysics->trackNormal.y += 0.01f;
        Vec3_Normalise(&pPhysics->trackNormal);
    }
    pPhysics->trackColType = hitMtl;
}

/*
================
PhysicsKeepWheelAboveGround

Puts a wheel on the ground below it, if there is any near enough
================
*/
static void PhysicsKeepWheelAboveGround(sPhysics *pPhysics, int wheelNo)
{
    sVec3 *pWheelPos;
    sVec3 *pWheelContactNorm;
    sVec3 *pWheelContactPos;
    sVec3 start;
    sVec3 end;
    sVec3 vec;
    sVec3 hitPos;
    sVec3 hitNorm;
    sVec3 impactVec;
    bool *pbWheelContact;
    int hitMtl;
    float dist;
    float wheelRadius;

    PhysicsGetCycleNo(pPhysics);    // the result isn't used

    if (wheelNo == 0) {
        pWheelPos = &pPhysics->frontWheelPos;
        pWheelContactNorm = &pPhysics->frontWheelContactNorm;
        pWheelContactPos = &pPhysics->frontWheelContactPos;
        pbWheelContact = &pPhysics->bFrontWheelContact;
        wheelRadius = BIKE_WHEEL_RADIUS;
    } else {
        pWheelPos = &pPhysics->rearWheelPos;
        pWheelContactNorm = &pPhysics->rearWheelContactNorm;
        pWheelContactPos = &pPhysics->rearWheelContactPos;
        pbWheelContact = &pPhysics->bRearWheelContact;
        wheelRadius = BIKE_WHEEL_RADIUS;
    }

    // the longer the cycle has been in the air, the nearer the ground must be
    dist = 3.5 - pPhysics->airbourneTickCount * 0.06;
    if (dist < BIKE_WHEEL_RADIUS) {
        dist = BIKE_WHEEL_RADIUS;
    }

    Vec3_ScaleCopy(&vec, YDir(&pPhysics->baseMat), dist);
    Vec3_Add(&start, pWheelPos, &vec);
    Vec3_Sub(&end, pWheelPos, &vec);

    Vec3_Set(&hitNorm, 0.0f, 0.0f, 0.0f);
    if (XG4ColRayCast(&start, &end, &hitPos, &hitNorm, &hitMtl)) {
        if (PhysicsMtlIsGround(hitMtl)) {
            Vec3_Sub(&impactVec, &hitPos, pWheelPos);
            dist = -Vec3_Dot(&impactVec, &hitNorm);

            Vec3_ScaleAdd(pWheelPos, &hitNorm, wheelRadius - dist);

            *pbWheelContact = true;
            *pWheelContactNorm = hitNorm;
            *pWheelContactPos = hitPos;
        } else if (PhysicsMtlIsWall(hitMtl) && *pbWheelContact) {
            Vec3_Sub(&impactVec, pWheelContactPos, pWheelPos);
            dist = -Vec3_Dot(&impactVec, pWheelContactNorm);

            Vec3_ScaleAdd(pWheelPos, pWheelContactNorm, wheelRadius - dist);

            *pbWheelContact = false;
            Vec3_Set(pWheelContactNorm, 0.0f, 0.0f, 0.0f);
            Vec3_Set(pWheelContactPos, 0.0f, 0.0f, 0.0f);
        }
        return;
    }

    *pbWheelContact = false;
    Vec3_Set(pWheelContactNorm, 0.0f, 0.0f, 0.0f);
    Vec3_Set(pWheelContactPos, 0.0f, 0.0f, 0.0f);
}

/*
================
PhysicsUpdateMatrix

Steers the cycle, and works out its position from its wheels
================
*/
void PhysicsUpdateMatrix(sPhysics *pPhysics)
{
    // unused in the original as well
    static float mphA = 30.0f;
    static float valA = 0.1f;
    static float mphB = 200.0f;
    sPhysicsDef *pDef;
    sMat33 m;
    sVec3 delta;
    sVec3 right;
    sVec3 upwards;
    sVec3 forwards;
    float steerFactor;
    float f;

    pDef = &pPhysics->def;

    f = fabsf(pPhysics->speed);
    if (f < 1.0f) {
        steerFactor = f * 2.0f;
    } else {
        steerFactor = 2.0f;
    }

    if (pPhysics->bFrontWheelContact == false) {
        steerFactor *= 0.1f;
    }

    pPhysics->extraSteer = pPhysics->airbrake * pPhysics->steering * pDef->airBrakeSteerEffect;

    if (pPhysics->bWheelLock) {
        if (PlayerGetPlayer(PhysicsGetCycleNo(pPhysics))->playerType == PLAYER_HUMAN) {
            steerFactor *= 2.0f;
        }
    }

    f = steerFactor * (pPhysics->steering + pPhysics->extraSteer) * pDef->steerEffect;
    Mat33_SetRotYFloat(&m, f);
    Mat33_Mul(&pPhysics->baseMat, &m, &pPhysics->baseMat);
    Mat33_IsUnit(&pPhysics->baseMat);    // the result isn't used

    ResetWheelPos(pPhysics);

    PhysicsKeepWheelAboveGround(pPhysics, 0);
    PhysicsKeepWheelAboveGround(pPhysics, 1);

    if (!pPhysics->bFrontWheelContact && !pPhysics->bRearWheelContact) {
        pPhysics->airbourneTickCount++;
    } else {
        if (pPhysics->airbourneTickCount) {
            SoundBikeLanding(pPhysics);
        }
        pPhysics->airbourneTickCount = 0;
    }

    Vec3_Sub(&forwards, &pPhysics->frontWheelPos, &pPhysics->rearWheelPos);

    // don't face into a wall
    if (pPhysics->bProblemPoly) {
        f = Vec3_Dot(&forwards, &pPhysics->problemNormal);
        if (f < 0.0f) {
            Vec3_ScaleAdd(&forwards, &pPhysics->problemNormal, -f);
        }
        pPhysics->bProblemPoly = false;
        Vec3_Set(&pPhysics->problemNormal, 0.0f, 0.0f, 0.0f);
    }
    Vec3_Normalise(&forwards);

    // lean towards the ground
    if (PhysicsMtlIsOffTrack(pPhysics->trackColType)) {
        Vec3_ScaleCopy(&upwards, &pPhysics->gravityDirection, -0.5f);
    } else {
        Vec3_ScaleCopy(&upwards, &pPhysics->trackNormal, 0.1f);
    }
    Vec3_AddEq(&upwards, YDir(&pPhysics->baseMat));

    Vec3_Cross(&right, &forwards, &upwards);
    Vec3_Normalise(&right);
    Vec3_Cross(&upwards, &right, &forwards);
    Vec3_Normalise(&upwards);

    *XDir(&pPhysics->baseMat) = right;
    *YDir(&pPhysics->baseMat) = upwards;
    *ZDir(&pPhysics->baseMat) = forwards;
    Mat33_IsUnit(&pPhysics->baseMat);    // the result isn't used

    Vec3_MulMat(&delta, &pPhysics->frontWheelOffset, &pPhysics->baseMat);
    Vec3_Sub(&pPhysics->basePos, &pPhysics->frontWheelPos, &delta);

    ResetWheelPos(pPhysics);
}

float gPhysicsSuspK = 0.1f;
float gPhysicsSuspD = 0.3f;

/*
================
PhysicsUpdateSusp

The suspension: moves the body above the two wheels
================
*/
void PhysicsUpdateSusp(sPhysics *pPhysics)
{
    sVec3 dv;
    sVec3 forwards;
    sVec3 right;
    sVec3 upwards;
    float dy;
    float dy2;
    float frontSuspForce;
    float rearSuspForce;

    // the front: a damped spring between the wheel and the body
    Vec3_Sub(&dv, &pPhysics->frontBodyPos, &pPhysics->frontWheelPos);
    dy = Vec3_Dot(&dv, YDir(&pPhysics->baseMat));
    dy -= pPhysics->frontSuspRestLen;
    dy += pPhysics->pitch * pPhysics->frontSuspLimit * 0.0025f;

    Vec3_Sub(&dv, &pPhysics->frontBodyVel, &pPhysics->frontWheelVel);
    dy2 = Vec3_Dot(&dv, YDir(&pPhysics->baseMat));

    if ((dy < -pPhysics->frontSuspLimit && dy2 < 0.0f) || (dy > pPhysics->frontSuspLimit && dy2 > 0.0f)) {
        frontSuspForce = -dy;
    } else {
        frontSuspForce = -dy * gPhysicsSuspK - dy2 * gPhysicsSuspD;
    }

    Vec3_ScaleAdd(&pPhysics->frontBodyVel, YDir(&pPhysics->baseMat), frontSuspForce);
    Vec3_AddEq(&pPhysics->frontBodyPos, &pPhysics->frontBodyVel);

    // the rear
    Vec3_Sub(&dv, &pPhysics->rearBodyPos, &pPhysics->rearWheelPos);
    dy = Vec3_Dot(&dv, YDir(&pPhysics->baseMat));
    dy -= pPhysics->rearSuspRestLen;
    // BUG: the front's limit
    dy -= pPhysics->pitch * pPhysics->frontSuspLimit * 0.0025f;

    Vec3_Sub(&dv, &pPhysics->rearBodyVel, &pPhysics->rearWheelVel);
    dy2 = Vec3_Dot(&dv, YDir(&pPhysics->baseMat));

    if ((dy < -pPhysics->rearSuspLimit && dy2 < 0.0f) || (dy > pPhysics->rearSuspLimit && dy2 > 0.0f)) {
        rearSuspForce = -dy;
    } else {
        rearSuspForce = -dy * gPhysicsSuspK - dy2 * gPhysicsSuspD;
    }

    Vec3_ScaleAdd(&pPhysics->rearBodyVel, YDir(&pPhysics->baseMat), rearSuspForce);
    Vec3_AddEq(&pPhysics->rearBodyPos, &pPhysics->rearBodyVel);

    // keep both within the limits, straight above the wheels
    Vec3_Sub(&dv, &pPhysics->frontBodyPos, &pPhysics->frontWheelPos);
    dy = Vec3_Dot(&dv, YDir(&pPhysics->baseMat));
    if (dy < pPhysics->frontSuspRestLen - pPhysics->frontSuspLimit) {
        dy = pPhysics->frontSuspRestLen - pPhysics->frontSuspLimit;
    } else if (dy > pPhysics->frontSuspRestLen + pPhysics->frontSuspLimit) {
        dy = pPhysics->frontSuspRestLen + pPhysics->frontSuspLimit;
    }
    Vec3_ScaleAddCopy(&pPhysics->frontBodyPos, &pPhysics->frontWheelPos, YDir(&pPhysics->baseMat), dy);

    Vec3_Sub(&dv, &pPhysics->rearBodyPos, &pPhysics->rearWheelPos);
    dy = Vec3_Dot(&dv, YDir(&pPhysics->baseMat));
    if (dy < pPhysics->rearSuspRestLen - pPhysics->rearSuspLimit) {
        dy = pPhysics->rearSuspRestLen - pPhysics->rearSuspLimit;
    } else if (dy > pPhysics->rearSuspRestLen + pPhysics->rearSuspLimit) {
        dy = pPhysics->rearSuspRestLen + pPhysics->rearSuspLimit;
    }
    Vec3_ScaleAddCopy(&pPhysics->rearBodyPos, &pPhysics->rearWheelPos, YDir(&pPhysics->baseMat), dy);

    Vec3_Add(&pPhysics->bodyPos, &pPhysics->frontBodyPos, &pPhysics->rearBodyPos);
    Vec3_Scale(&pPhysics->bodyPos, 0.5f);

    Vec3_Sub(&forwards, &pPhysics->frontBodyPos, &pPhysics->rearBodyPos);
    Vec3_Norm(&forwards);
    Vec3_Cross(&right, &forwards, YDir(&pPhysics->baseMat));
    Vec3_Norm(&right);
    Vec3_Cross(&upwards, &right, &forwards);
    Vec3_Norm(&upwards);
    Mat33_SetFromVec3(&pPhysics->bodyMat, &right, &upwards, &forwards);
}

/*
================
PhysicsCompleteFrame

Ends a step, and leans the cycle into the bend for the picture
================
*/
static void PhysicsCompleteFrame(sCycle *pCycle)
{
    sPhysics *pPhysics;
    sPhysicsDef *pDef;
    sMat33 mat;
    float tan;
    float desiredLean;
    float leanChange;

    pPhysics = &pCycle->physics;
    pDef = &pPhysics->def;

    pPhysics->oldBasePos = pPhysics->basePos;
    pPhysics->oldBaseMat = pPhysics->baseMat;

    tan = pPhysics->speed * pPhysics->steering;
    if (PhysicsMtlIsOffTrack(pPhysics->trackColType)) {
        tan *= 2.0f;
    }
    tan = atanf(-tan);

    if (pPhysics->bSlipping == false) {
        desiredLean = pDef->leanScale * tan;
    } else {
        desiredLean = pDef->leanScale * -pPhysics->gripMag * 150.0f;
    }
    leanChange = desiredLean - pPhysics->leanAngle;

    if (leanChange < 0.0f) {
        if (leanChange * pDef->leanRate < pPhysics->leanAngleChange) {
            pPhysics->leanAngleChange = leanChange * pDef->leanRate;
        }
    } else {
        if (leanChange * pDef->leanRate > pPhysics->leanAngleChange) {
            pPhysics->leanAngleChange = leanChange * pDef->leanRate;
        }
    }

    if (leanChange < 0.0f) {
        if (leanChange > pPhysics->leanAngleChange) {
            pPhysics->leanAngleChange = leanChange;
        }
    } else {
        if (leanChange < pPhysics->leanAngleChange) {
            pPhysics->leanAngleChange = leanChange;
        }
    }

    pPhysics->leanAngle += pPhysics->leanAngleChange;

    Mat33_SetRotZFloat(&mat, pPhysics->leanAngle);
    Mat33_Mul(&mat, &mat, &pPhysics->baseMat);
    pPhysics->renderMat = mat;
}

/*
================
PhysicsSpecialTriggers

Looks whether the cycle goes the wrong way, and does what a trigger on the track says. Returns whether mtl is one
================
*/
static bool PhysicsSpecialTriggers(int cycleNo, int mtl)
{
    sCycle *pCycle;

    pCycle = CycleGetCycle(cycleNo);

    if (gGameVar.gameState != GAME_STATE_ATTRACTMODE && pCycle->status.alive != CYCLE_DEAD) {
        sAIBikeDetails *pBikeDetails;
        sVec3 dir;
        float t;

        t = 0.0f;
        pBikeDetails = &gAIVar.raceAIBikeDetails[cycleNo];
        if (pBikeDetails->pCurrSpline) {
            SplineGetPosVel(pBikeDetails->pCurrSpline, NULL, &dir, pBikeDetails->splineFrac);
            Vec3_Norm(&dir);
            t = Vec3_Dot(&dir, ZDir(&pCycle->physics.baseMat));
        }
        CycleGoingWrongWay(pCycle, t < 0.0f);
    }

    if (mtl < 40 || mtl > 61) {
        pCycle->lastCLTrigger = 0;
        return false;
    }

    // each trigger once, until the cycle leaves it
    if (mtl == pCycle->lastCLTrigger) {
        return true;
    }
    pCycle->lastCLTrigger = mtl;

    switch (mtl) {
    case 40:
        break;
    case TRACK_TRIGGER_BIG_WEAPONS_ON:
        CycleHitEnableBigWeaponsPoly(pCycle);
        return true;
    case TRACK_TRIGGER_BIG_WEAPONS_OFF:
        CycleHitDisableBigWeaponsPoly(pCycle);
        return true;
    case TRACK_TRIGGER_WEATHER_IN:
        CycleHitEnteringWeatherPoly(pCycle);
        return true;
    case TRACK_TRIGGER_WEATHER_OUT:
        CycleHitLeavingWeatherPoly(pCycle);
        return true;
    case TRACK_TRIGGER_SUNLIGHT_IN:
        CycleHitEnteringSunlightPoly(pCycle);
        return true;
    case TRACK_TRIGGER_SUNLIGHT_OUT:
        CycleHitLeavingSunlightPoly(pCycle);
        return true;
    case TRACK_TRIGGER_TUNNEL_IN:
        CycleHitLeavingSunlightPoly(pCycle);
        CycleHitDisableBigWeaponsPoly(pCycle);
        CycleHitLeavingWeatherPoly(pCycle);
        return true;
    case TRACK_TRIGGER_TUNNEL_OUT:
        CycleHitEnteringSunlightPoly(pCycle);
        CycleHitEnableBigWeaponsPoly(pCycle);
        CycleHitEnteringWeatherPoly(pCycle);
        return true;
    case TRACK_TRIGGER_DEATH:
        CycleHitDeathPoly(pCycle);
        return true;
    }

    return true;
}

/*
================
PhysicsSphereCollision

Lets the cycle collide with the level. From a wall it bounces off, and becomes slower
================
*/
void PhysicsSphereCollision(sPhysics *pPhysics)
{
    sVec3 forwards;
    sVec3 right;
    sVec3 norm;
    sVec3 pos;
    int mtlId;
    int i;
    int cycleNo;
    float dotp;
    float len;
    sCycle *pCycle;

    cycleNo = PhysicsGetCycleNo(pPhysics);
    pCycle = CycleGetCycle(cycleNo);

    if (pCycle->veffectInfo.sparksWorld) {
        pCycle->veffectInfo.sparksWorld--;
    }

    // the cycle is three spheres: the rider and the wheels
    Vec3_Set(&pPhysics->colSphere[0].pos, 0.0f, 0.8f, 0.0f);
    Vec3_Set(&pPhysics->colSphere[1].pos, 0.0f, BIKE_WHEEL_RADIUS, 1.0f);
    Vec3_Set(&pPhysics->colSphere[2].pos, 0.0f, BIKE_WHEEL_RADIUS, -1.0f);
    pPhysics->colSphere[0].radius = 0.6f;
    pPhysics->colSphere[1].radius = 0.39f;
    pPhysics->colSphere[2].radius = 0.39f;

    for (i = 0; i < 3; i++) {
        Vec3_MulMat(&pPhysics->colSphere[i].pos, &pPhysics->colSphere[i].pos, &pPhysics->baseMat);
        Vec3_AddEq(&pPhysics->colSphere[i].pos, &pPhysics->basePos);
        pPhysics->colSphere[i].vel = pPhysics->baseVel;
    }

    i = XG4ColMultiSphereCast(pPhysics->colSphere, 3, &norm, &mtlId);
    if (PhysicsSpecialTriggers(cycleNo, mtlId)) {
        return;
    }
    if (i < 0) {
        pPhysics->collidedLastFrame = 0;
        return;
    }

    pPhysics->colSphere[i].id = 4;

    // push away harder and harder from a wall that the cycle can't leave
    if (PhysicsMtlIsWall(mtlId) && pPhysics->collidedLastFrame >= 5) {
        pPhysics->repeatCollisions++;
        Vec3_ScaleCopy(&right, &norm, pPhysics->repeatCollisions * gPhysicsVar.colRepulse);
        PhysicsApplyDampedForce(pPhysics, &right);
    } else {
        pPhysics->repeatCollisions = 0;
    }

    pPhysics->collidedLastFrame++;

    if (PhysicsMtlIsWall(mtlId) || i == 0) {
        if (mtlId == 35 && pPhysics->speed > 0.1f) {
            pCycle->veffectInfo.sparksWorld = 20;
            Vec3_Copy(&pCycle->veffectInfo.sparksWorldNorm, &norm);

            // which side of the cycle the sparks fly on
            {
                sVec3 bikeNorm = { 0.0f, 0.0f, 1.0f };

                Vec3_MulMatTransp(&bikeNorm, &norm, &pCycle->mat);
                if (bikeNorm.x < 0.0f) {
                    pCycle->veffectInfo.sparksWorldSide = 1;
                } else {
                    pCycle->veffectInfo.sparksWorldSide = 0;
                }
            }
        }

        pPhysics->boostAccel = 0.0f;
        pPhysics->boostTopSpeed = 0.0f;
        pPhysics->boostGrip = 0.0f;
    }

    if (PhysicsMtlIsWall(mtlId)) {
        // turn the cycle along the wall
        Vec3_Cross(&forwards, YDir(&pPhysics->baseMat), &norm);
        len = Vec3_Norm(&forwards);
        if (len > 0.01f) {
            dotp = Vec3_Dot(&forwards, ZDir(&pPhysics->baseMat));
            if (dotp < 0.0f) {
                forwards.x = -forwards.x;
                forwards.y = -forwards.y;
                forwards.z = -forwards.z;
                dotp = -dotp;
            }

            pos = pPhysics->colSphere[i].pos;
            Vec3_ScaleAdd(&pos, &norm, -1.0f);
            SoundBikePlayCollision(&pos, 1.0f - dotp, pCycle);

            Vec3_ScaleAdd(&forwards, &norm, 0.01f);

            Vec3_Cross(&right, &forwards, YDir(&pPhysics->baseMat));
            Vec3_Normalise(&right);
            Vec3_Cross(&forwards, YDir(&pPhysics->baseMat), &right);
            Vec3_Normalise(&forwards);
            *XDir(&pPhysics->baseMat) = right;
            *ZDir(&pPhysics->baseMat) = forwards;
            Mat33_IsUnit(&pPhysics->baseMat);    // the result isn't used

            ResetWheelPos(pPhysics);

            Vec3_ScaleAdd(&forwards, &norm, gPhysicsVar.colVelDirBounce);
            Vec3_Normalise(&forwards);
            len = Vec3_Len(&pPhysics->baseVel);
            if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
                len *= 1.0f - gPhysicsVar.colSpeedLoss;
            }
            Vec3_ScaleCopy(&pPhysics->baseVel, &forwards, len);

            // the more head-on, the slower
            dotp = fabsf(dotp);
            dotp *= 0.13f;
            dotp += 0.85f;
            pPhysics->speed *= dotp;
            Vec3_Scale(&pPhysics->baseVel, dotp);

            cycleNo = PhysicsGetCycleNo(pPhysics);
            if (PlayerGetPlayer(cycleNo)->inputType == PLAYER_HUMAN) {
                InputPadPlayEffect(cycleNo, PAD_EFFECT_IMPACT, 255, 0);
            }
        }
    }
}

/*
================
PhysicsGetBaseAndMods

The attributes of a cycle's team, and those of its rider: 0 for the computer's
================
*/
sTeamMod *PhysicsGetBaseAndMods(sCycle *pCycle, int *pCharModAgility, int *pCharModWeight, int *pCharModBalance, int *pPhysBikeNo)
{
    sPhysMods *pPhysMods;
    sTeamMod *pTeamMod;

    if (pCycle->pPlayer->playerType == PLAYER_AI) {
        if (pCharModAgility) {
            *pCharModAgility = 0;
        }
        if (pCharModWeight) {
            *pCharModWeight = 0;
        }
        if (pCharModBalance) {
            *pCharModBalance = 0;
        }
        if (pPhysBikeNo) {
            *pPhysBikeNo = 2;
        }
        pPhysMods = gGameVar.pCoreRes->pPhysMods;
        pTeamMod = &pPhysMods->pTeamMod[gGameVar.raceInfo.classNo][pCycle->pPlayer->team];
        return pTeamMod;
    }

    if (pCharModAgility) {
        *pCharModAgility = gScriptVar.pGameVarStruct->PlayerAgility;
    }
    if (pCharModWeight) {
        *pCharModWeight = gScriptVar.pGameVarStruct->PlayerWeight;
    }
    if (pCharModBalance) {
        *pCharModBalance = gScriptVar.pGameVarStruct->PlayerBalance;
    }
    if (pPhysBikeNo) {
        *pPhysBikeNo = pCycle->pPlayer->bikeNo;
    }
    pPhysMods = gGameVar.pCoreRes->pPhysMods;
    pTeamMod = &pPhysMods->pTeamMod[gGameVar.raceInfo.classNo][pCycle->pPlayer->team];
    return pTeamMod;
}

/*
================
PhysicsApplyModifiers

Works out how a cycle rides at the moment, by its team, rider, ground, boosts and damage
================
*/
void PhysicsApplyModifiers(sCycle *pCycle)
{
    sPhysics *pPhysics;
    sPhysicsDef *pDef;
    sTeamMod *pTeamMod;
    int charModAgility;
    int charModWeight;
    int charModBalance;
    int physBikeNo;

    pTeamMod = PhysicsGetBaseAndMods(pCycle, &charModAgility, &charModWeight, &charModBalance, &physBikeNo);

    pPhysics = &pCycle->physics;
    pDef = &pPhysics->def;
    pPhysics->pBase = &gPhysicsBikeBaseDef[physBikeNo - 1];

    *pDef = *pPhysics->pBase;

    // the team's bike
    pDef->enginePower *= pTeamMod->acceleration * gPhysicsVar.accelModFactor * gPhysicsVar.accelPowerFactor * 0.1f + 1.0f;
    pDef->drag *= pTeamMod->acceleration * gPhysicsVar.accelModFactor * gPhysicsVar.accelDragFactor * 0.1f + 1.0f;

    pDef->enginePower /= pTeamMod->speed * gPhysicsVar.speedModFactor * gPhysicsVar.topSpeedPowerFactor * 0.1f + 1.0f;
    pDef->drag /= pTeamMod->speed * gPhysicsVar.speedModFactor * gPhysicsVar.topSpeedDragFactor * 0.1f + 1.0f;

    pDef->gripStrength *= pTeamMod->handling * gPhysicsVar.handlingModFactor * gPhysicsVar.gripStrengthFactor * 0.1f + 1.0f;
    pDef->slipStrength *= pTeamMod->handling * gPhysicsVar.handlingModFactor * gPhysicsVar.gripStrengthFactor * 0.1f + 1.0f;

    if (gGameVar.raceInfo.raceSubType == CAREER_RACE_BURNOFF) {
        pDef->enginePower /= gPhysicsVar.speedModFactor * gPhysicsVar.topSpeedPowerFactor * 0.1f + 1.0f;
        pDef->drag /= gPhysicsVar.speedModFactor * gPhysicsVar.topSpeedDragFactor * 0.1f + 1.0f;
    }

    // the rider
    pDef->steerChangeLimit += charModAgility * pDef->steerChangeLimit / 15.0f;
    pDef->thrustChangeLimit += charModWeight * pDef->thrustChangeLimit / 15.0f;

    // the ground
    if (PhysicsMtlIsOffTrack(pPhysics->trackColType) || pPhysics->trackColType == 7) {
        pDef->drag *= gPhysicsVar.ntDragFactor;
        pDef->enginePower *= gPhysicsVar.ntPowerFactor;
        pDef->steerEffect *= gPhysicsVar.ntSteerFactor;
        pDef->gripStrength *= gPhysicsVar.ntGripFactor;
        pDef->slipStrength *= gPhysicsVar.ntGripFactor;
    }

    if (gGameVar.raceInfo.raceSubType != CAREER_RACE_NOTURBO) {
        pDef->enginePower += pDef->enginePower * pCycle->items.speedIncreaseValue * 0.01f;
    }

    if (pPhysics->powerBooster > 0.0f) {
        pDef->enginePower *= 2.0f;
    }

    if (pCycle->pPlayer->inputType == PLAYER_AI) {
        pDef->enginePower *= gAIVar.raceAIBikeDetails[pCycle->cycleNo].ILT_Modifier;
    }

    // the boost items
    pDef->enginePower *= pPhysics->boostAccel * gPhysicsVar.accelPowerFactor * 0.1f + 1.0f;
    pDef->drag *= pPhysics->boostAccel * gPhysicsVar.accelDragFactor * 0.1f + 1.0f;

    pDef->enginePower /= pPhysics->boostTopSpeed * gPhysicsVar.topSpeedPowerFactor * 0.1f + 1.0f;
    pDef->drag /= pPhysics->boostTopSpeed * gPhysicsVar.topSpeedDragFactor * 0.1f + 1.0f;

    pDef->gripStrength *= pPhysics->boostGrip * gPhysicsVar.gripStrengthFactor * 0.1f + 1.0f;
    pDef->slipStrength *= pPhysics->boostGrip * gPhysicsVar.gripStrengthFactor * 0.1f + 1.0f;

    if (pCycle->weaponInfo.leeched != -1) {
        pDef->enginePower *= 0.8f;
    }

    if (pCycle->env.oil) {
        pDef->gripStrength = 0.0f;
        pDef->slipStrength = 0.0f;
    }

    // in the air
    if (!pPhysics->trackColType) {
        pDef->drag *= 0.1f;
    }
}

/*
================
PhysicsCycleControl

Moves all cycles by one step
================
*/
void PhysicsCycleControl(u32 timeDeltaUS)
{
    u32 cycleNo;
    u32 numCycles;
    sCycle *pCycle;
    sPhysics *pPhysics;
    u32 freeze;

    freeze = 0;
    if (gAIVar.dFreezeBikes && XAIDEBUG_STOP_AIBIKES) {
        freeze = 1;
    }

    gPhysicsVar.tickPeriod = 8337;

    numCycles = CycleGetNumCycles();
    for (cycleNo = 0; cycleNo < numCycles; cycleNo++) {
        if (freeze && cycleNo != gXAI_CYCLE_NUM) {
            continue;
        }

        pCycle = CycleGetCycle(cycleNo);
        pPhysics = &pCycle->physics;

        if (pPhysics->controlMode == PHYSICS_CONTROL_ON) {
            PhysicsApplyModifiers(pCycle);
            PhysicsUpdateControls(pCycle);

            PhysicsUpdateVelocity(pPhysics);
            if (gGameVar.gameState == GAME_STATE_COUNTDOWN) {
                Vec3_Zero(&pPhysics->baseVel);
            }

            PhysicsUpdateMatrix(pPhysics);
            PhysicsUpdateSusp(pPhysics);
        }
    }

    for (cycleNo = 0; cycleNo < numCycles; cycleNo++) {
        if (freeze && cycleNo != gXAI_CYCLE_NUM) {
            continue;
        }

        pCycle = CycleGetCycle(cycleNo);
        pPhysics = &pCycle->physics;

        if (pPhysics->controlMode == PHYSICS_CONTROL_ON) {
            PhysicsSphereCollision(pPhysics);
        }
    }

    PhysicsBikeBikeCollisions();
    PhysicsBikeObjectCollisions();

    for (cycleNo = 0; cycleNo < numCycles; cycleNo++) {
        if (freeze && cycleNo != gXAI_CYCLE_NUM) {
            continue;
        }

        pCycle = CycleGetCycle(cycleNo);
        pPhysics = &pCycle->physics;

        if (pPhysics->controlMode == PHYSICS_CONTROL_ON) {
            PhysicsCompleteFrame(pCycle);
        }
    }
}

/*
================
PhysicsBikeObjectCollisions

Lets the cycles collide with the objects that came loose
================
*/
static void PhysicsBikeObjectCollisions(void)
{
    sVec3 cycleDims = { 1.0f, 1.0f, 1.0f };
    sVec3 BBMin;
    sVec3 BBMax;
    u32 ct;
    sObject *pObject;

    for (ct = 0; ct < gCycleVar.numCycles; ct++) {
        sCycle *pCycle = CycleGetCycle(ct);

        if (!pCycle->status.alive) {
            Vec3_Add(&BBMax, &cycleDims, &pCycle->pos);
            Vec3_Sub(&BBMin, &pCycle->pos, &cycleDims);

            pObject = ObjectColBBTemp(&BBMin, &BBMax);
            if (pObject) {
                if (pObject->pRes->type == OBJECT_BIKE_MAIN) {
                    ObjectColBike(pObject, ct, 300.0f, 2, gGameVar.gameTimeMS);
                }
                if (pObject->pRes->type == OBJECT_ADVERT_SIDE || pObject->pRes->type == OBJECT_ADVERT_TOP) {
                    ObjectColBike(pObject, ct, 125.0f, 1, gGameVar.gameTimeMS);
                }
                if (pObject->pRes->type == OBJECT_OILPATCH) {
                    ObjectAffectBike(pObject, ct, gGameVar.gameTimeMS);
                }
                if (pObject->pRes->type == OBJECT_OILFIRE || pObject->pRes->type == OBJECT_FIRE || pObject->pRes->type == OBJECT_METEOR) {
                    ObjectAffectBike(pObject, ct, gGameVar.gameTimeMS);
                }
            }
        }
    }
}

/*
================
PhysicsBikeBikeCollisions

Lets the cycles collide with each other
================
*/
static void PhysicsBikeBikeCollisions(void)
{
    static const sVec3 cycleHalfSize = { 1.5f, 1.5f, 1.5f };
    u32 cycleA;
    u32 cycleB;
    u32 numCycles;
    int sphereA;
    int sphereB;
    sPhysics *pCycleA;
    sPhysics *pCycleB;
    sVec3 minA;
    sVec3 maxA;
    sVec3 minB;
    sVec3 maxB;
    float t;

    numCycles = CycleGetNumCycles();
    for (cycleA = 0; cycleA < numCycles; cycleA++) {
        pCycleA = &CycleGetCycle(cycleA)->physics;
        if (pCycleA->bikeCollisionLastFrame) {
            pCycleA->bikeCollisionLastFrame--;
        }
    }

    for (cycleA = 0; cycleA < numCycles; cycleA++) {
        pCycleA = &CycleGetCycle(cycleA)->physics;
        if (pCycleA->controlMode != PHYSICS_CONTROL_ON) {
            continue;
        }

        // the box that the cycle passes through in this step
        Vec3_Sub(&minA, &pCycleA->basePos, &cycleHalfSize);
        Vec3_Add(&maxA, &pCycleA->basePos, &cycleHalfSize);

        if (pCycleA->baseVel.x > 0.0f) {
            maxA.x += pCycleA->baseVel.x;
        } else {
            minA.x += pCycleA->baseVel.x;
        }
        if (pCycleA->baseVel.y > 0.0f) {
            maxA.y += pCycleA->baseVel.y;
        } else {
            minA.y += pCycleA->baseVel.y;
        }
        if (pCycleA->baseVel.z > 0.0f) {
            maxA.z += pCycleA->baseVel.z;
        } else {
            minA.z += pCycleA->baseVel.z;
        }

        for (cycleB = cycleA + 1; cycleB < numCycles; cycleB++) {
            pCycleB = &CycleGetCycle(cycleB)->physics;
            if (pCycleB->controlMode != PHYSICS_CONTROL_ON) {
                continue;
            }

            Vec3_Sub(&minB, &pCycleB->basePos, &cycleHalfSize);
            Vec3_Add(&maxB, &pCycleB->basePos, &cycleHalfSize);

            if (pCycleB->baseVel.x > 0.0f) {
                maxB.x += pCycleB->baseVel.x;
            } else {
                minB.x += pCycleB->baseVel.x;
            }
            if (pCycleB->baseVel.y > 0.0f) {
                maxB.y += pCycleB->baseVel.y;
            } else {
                minB.y += pCycleB->baseVel.y;
            }
            if (pCycleB->baseVel.z > 0.0f) {
                maxB.z += pCycleB->baseVel.z;
            } else {
                minB.z += pCycleB->baseVel.z;
            }

            if (maxA.x < minB.x) {
                continue;
            }
            if (minA.x > maxB.x) {
                continue;
            }
            if (maxA.y < minB.y) {
                continue;
            }
            if (minA.y > maxB.y) {
                continue;
            }
            if (maxA.z < minB.z) {
                continue;
            }
            if (minA.z > maxB.z) {
                continue;
            }

            for (sphereA = 0; sphereA < 3; sphereA++) {
                for (sphereB = 0; sphereB < 3; sphereB++) {
                    if (XG4ColSphereSpherePredict(&pCycleA->colSphere[sphereA], &pCycleB->colSphere[sphereB], &t)) {
                        pCycleA->colSphere[sphereA].id = 3;
                        pCycleB->colSphere[sphereB].id = 3;
                        PhysicsBikeBikeCollisionHandler(pCycleA, pCycleB);

                        sphereA = sphereB = 3;
                        break;
                    }
                }
            }
        }
    }
}

/*
================
PhysicsBikeBikeCollisionHandler

Pushes two cycles apart
================
*/
static inline void PhysicsBikeBikeCollisionHandler(sPhysics *pPhysicsA, sPhysics *pPhysicsB)
{
    sVec3 relVel;
    sVec3 norm;
    sVec3 impact;
    float spd;
    int cycleNo;

    Vec3_Sub(&relVel, &pPhysicsB->baseVel, &pPhysicsA->baseVel);

    Vec3_Sub(&norm, &pPhysicsA->basePos, &pPhysicsB->basePos);
    Vec3_Normalise(&norm);

    spd = Vec3_Dot(&norm, &relVel);
    if (spd < 0.0f) {
        spd = 0.01f;
    }
    Vec3_ScaleCopy(&impact, &norm, spd);

    Vec3_Scale(&impact, -1.01f);

    PhysicsApplyDirectForce(pPhysicsB, &impact);
    Vec3_Neg(&impact);
    PhysicsApplyDirectForce(pPhysicsA, &impact);

    cycleNo = PhysicsGetCycleNo(pPhysicsA);
    if (PlayerGetPlayer(cycleNo)->inputType == PLAYER_HUMAN) {
        InputPadPlayEffect(cycleNo, PAD_EFFECT_IMPACT, 255, 0);
    }

    {
        sVec3 hit;
        s32 num;
        sCycle *pCycle1;
        sCycle *pCycle2;

        pCycle1 = CycleGetCycle(PhysicsGetCycleNo(pPhysicsA));
        pCycle2 = CycleGetCycle(PhysicsGetCycleNo(pPhysicsB));

        for (num = 0; num < 5; num++) {
            _BikeShieldHit(pCycle1, NULL, &hit);
            if (!num) {
                SoundShieldHit(&hit, pCycle1);
            }
            _BikeShieldHit(pCycle2, NULL, &hit);
            if (!num) {
                SoundShieldHit(&hit, pCycle2);
            }
        }
    }

    cycleNo = PhysicsGetCycleNo(pPhysicsB);
    if (PlayerGetPlayer(cycleNo)->inputType == PLAYER_HUMAN) {
        InputPadPlayEffect(cycleNo, PAD_EFFECT_IMPACT, 255, 0);
    }
}

/*
================
PhysicsApplyDirectForce

Pushes a cycle once
================
*/
void PhysicsApplyDirectForce(sPhysics *pPhysics, sVec3 *pVec)
{
    Vec3_AddEq(&pPhysics->directForce, pVec);
}

/*
================
PhysicsApplyDampedForce

Pushes a cycle, less and less with each step
================
*/
void PhysicsApplyDampedForce(sPhysics *pPhysics, sVec3 *pVec)
{
    Vec3_AddEq(&pPhysics->directDampedForce, pVec);
}

/*
================
PhysicsInitCycle

Puts a cycle at a place, at rest
================
*/
void PhysicsInitCycle(sCycle *pCycle, sVec3 *pPos, sMat33 *pMat)
{
    sPhysics *pPhysics = &pCycle->physics;
    sVec3 dv;
    int charModAgility;
    int charModWeight;
    int charModBalance;
    int physBikeNo;

    PhysicsGetBaseAndMods(pCycle, &charModAgility, &charModWeight, &charModBalance, &physBikeNo);

    memset(pPhysics, 0, sizeof(*pPhysics));

    pPhysics->controlMode = PHYSICS_CONTROL_OFF;
    pPhysics->basePos = *pPos;
    Mat33_IsUnit(pMat);    // the result isn't used
    pPhysics->baseMat = *pMat;
    pPhysics->oldBasePos = *pPos;

    Vec3_Set(&pPhysics->baseVel, 0.0f, 0.0f, 0.0f);
    Vec3_Set(&pPhysics->frontWheelContactNorm, 0.0f, 0.0f, 0.0f);
    Vec3_Set(&pPhysics->rearWheelContactNorm, 0.0f, 0.0f, 0.0f);

    Vec3_Set(&pPhysics->frontWheelOffset, 0.0f, BIKE_WHEEL_RADIUS, 1.0f);
    Vec3_Set(&pPhysics->rearWheelOffset, 0.0f, BIKE_WHEEL_RADIUS, -1.0f);

    pPhysics->rearSuspRestLen = 0.38f;
    pPhysics->frontSuspRestLen = 0.38f;

    pPhysics->rearSuspLimit = 0.1f;
    pPhysics->frontSuspLimit = 0.1f;

    ResetWheelPos(pPhysics);

    Vec3_ScaleCopy(&dv, YDir(&pPhysics->baseMat), pPhysics->frontSuspRestLen);
    Vec3_Add(&pPhysics->frontBodyPos, &pPhysics->frontWheelPos, &dv);
    Vec3_ScaleCopy(&dv, YDir(&pPhysics->baseMat), pPhysics->rearSuspRestLen);
    Vec3_Add(&pPhysics->rearBodyPos, &pPhysics->rearWheelPos, &dv);

    Vec3_Add(&pPhysics->bodyPos, &pPhysics->rearBodyPos, &pPhysics->frontBodyPos);
    Vec3_Scale(&pPhysics->bodyPos, 0.5f);
    pPhysics->bodyMat = pPhysics->baseMat;
}

/*
================
PhysicsLevelSkipSpeedStrips

Whether the boost strips do nothing in this race
================
*/
s32 PhysicsLevelSkipSpeedStrips(void)
{
    return gGameVar.raceInfo.raceSubType == CAREER_RACE_NOTURBO;
}
