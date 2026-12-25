// XAI.c -- the computer's riders: follow the track's splines, choose lines, boost, overtake and fire

#include "common.h"
#include "maths/inc/vecmat.h"
#include "xai.h"
#include "maths/inc/maths.h"
#include "cycle.h"
#include "xg4camera.h"
#include "x/inc/xsimple_ps2.inl"
#include "utility.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"

f32 AIDEBUG_BIKE_SIZE = 1.5f;
f32 AIDEBUG_NODE_SIZE = 0.5f;
f32 AIDEBUG_PLANNEDNODE_SIZE = 2.5f;
f32 AIDEBUG_LOOKAT_SIZE = 0.2f;
f32 gXAI_SWERVE_VALUE = 17.0f;
s32 gXAI_SWERVE_TIME = 10;
f32 gSPLINE_FRAC_SHIFT_NORMAL = 35.0f;
f32 gBIKE_RIDERSTYLE_NORMAL = 14941.175f;
f32 gSPLINE_FRAC_SHIFT_FORK = 45.0f;
f32 gBIKE_RIDERSTYLE_FORK = 25400.0f;
f32 gBIKE_RIDERSTYLE_CURBED = 635.0f;
sILTModifier gModifier[7] = {
    { 200.0f, 1.0f },
    { 50.0f, 1.25f },
    { 150.0f, 0.85f },
    { 500.0f, 1.0f },
    { 5.0f, 1.75f },
    { 25.0f, 0.1f },
    { 20.0f, 0.5f }
};
static sXAI_BargeInfo XAI_BargeInfo[5] = {
    { 2.0f, 20.0f },
    { 2.25f, 40.0f },
    { 2.5f, 60.0f },
    { 2.75f, 80.0f },
    { 3.0f, 100.0f }
};
s8 gXAI_CYCLE_NUM = 0;
static u32 fireFactor[29] =
        { 1, 3, 5, 1, 3, 5, 1, 3, 5, 3, 6, 9, 1, 3, 5, 100, 3, 10, 1, 2, 2, 100, 1, 10, 3, 5, 1, 3, 1 };
static f32 gHateTable[10][10] = {
    { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f },
    { 0.0f, 5.0f, 10.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f },
    { 5.0f, 10.0f, 5.0f, 5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f },
    { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 0.0f, 10.0f, 5.0f },
    { 5.0f, 5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 10.0f },
    { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 10.0f, 0.0f, 5.0f },
    { 5.0f, 5.0f, 5.0f, 0.0f, 5.0f, 10.0f, 5.0f, 5.0f, 5.0f },
    { 5.0f, 5.0f, 5.0f, 10.0f, 5.0f, 0.0f, 5.0f, 5.0f, 5.0f },
    { 5.0f, 0.0f, 5.0f, 5.0f, 10.0f, 5.0f, 5.0f, 5.0f, 5.0f }
};
static f32 gAggressionTable[10] = { 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f };
sSpline *gSplineList[20] = { NULL };
u16 gNumberOfSplines = 0;
sTeamStatus gTeamStatus[10];
sAIClass gAIVar;
u8 gAIDEBUG_BreakPoint;
rayCastLinePS2 gAIDEBUG_Lines[20];
sVec3 gAIDEBUG_SplinePos[8];
s32 gAIDEBUG_BikeColour[8];
sVec3 gAIDEBUG_TargetNodePos[8];
sVec3 gAIDEBUG_LastNodePos[8];
sVec3 gAIDEBUG_BikePos[8];
sVec3 gAIDEBUG_AISplinePos[8];
sVec3 gAIDEBUG_AISplineLookAheadTargetPos[8];
u32 gGrudgeTimer[4];

/*
================
XAI_GetAggression

How aggressive a team is
================
*/
static inline f32 XAI_GetAggression(u32 team)    // our name
{
    return gAggressionTable[team] - 5.0f;
}

/*
================
XAI_GetHate

How much a team hates another
================
*/
static inline f32 XAI_GetHate(u32 player_team, u32 target_team)    // our name
{
    return gHateTable[player_team][target_team] - 5.0f;
}

/*
================
XAIInit

Clears the data of the computer's riders
================
*/
void XAIInit(void)
{
    gAIVar.pAINodes = NULL;
    gAIVar.aiGameStatus = 0;

    gAIVar.bAIActive = true;

    Mat33_SetIdentity(&gAIVar.matI);
    gAIVar.pos000.x = 0.0f;
    gAIVar.pos000.y = 0.0f;
    gAIVar.pos000.z = 0.0f;

    gAIVar.dShowAIBikeInfo = 0;
    gAIVar.dFreezeBikes = 0;
    gAIVar.dTrackBikeNum = 0;
}

/*
================
XAITerm

Has nothing to do
================
*/
void XAITerm(void)
{
}

/*
================
XAICreateSplinesList

Collects the splines of all nodes, each once
================
*/
static void XAICreateSplinesList(void)
{
    sSpline **ppSpline;
    int i;
    u32 index;
    u8 newSpline;

    gNumberOfSplines = 0;
    memset(gSplineList, 0, sizeof(gSplineList));

    if (gAIVar.pAINodes) {
        for (i = 0; i < gAIVar.pAINodes->numberOfNodes; i++) {
            ppSpline = XAINodeGetSplineList(gAIVar.pAINodes->pAINodeList[i]);

            index = 0;
            newSpline = 1;

            while (gSplineList[index]) {
                if (gSplineList[index] == *ppSpline) {
                    newSpline = 0;
                    break;
                }
                index++;
            }

            if (newSpline) {
                gSplineList[index] = *ppSpline;
                gNumberOfSplines++;
            }
        }
    }
}

/*
================
XAICheckSplineUPs

Warns of the knots that have no track under them
================
*/
static bool XAICheckSplineUPs(void)
{
    sVec3 forward;
    sVec3 upward;
    sVec3 right;    // unused in the original as well
    sVec3 pos;
    sVec3 start;
    sVec3 end;
    sVec3 trackpos;
    sVec3 tracknorm;
    float t;
    int splineNo;
    int knotNo;
    int numSegs;

    for (splineNo = 0; splineNo < gNumberOfSplines; splineNo++) {
        // nothing in this loop in the release
    }

    for (splineNo = 0; splineNo < gNumberOfSplines; splineNo++) {
        if (gSplineList[splineNo]->flags & 1) {
            numSegs = gSplineList[splineNo]->numKnots;
        } else {
            numSegs = gSplineList[splineNo]->numKnots - 1;
        }

        for (knotNo = 0; knotNo < gSplineList[splineNo]->numKnots; knotNo++) {
            t = (float) knotNo / numSegs;

            SplineGetPosVel(gSplineList[splineNo], &pos, &forward, t);
            Vec3_Norm(&forward);
            XAISplineGetUpVector(gSplineList[splineNo], t, &upward);

            Vec3_ScaleAddCopy(&start, &pos, &upward, 4.0f);
            Vec3_ScaleAddCopy(&end, &pos, &upward, -10.0f);

            if (!XG4ColRayCast(&start, &end, &trackpos, &tracknorm, NULL)) {
                DebugPrintf(0xDFFFFFFF, "WARNING: Spline %d, knot %d not over track (or has bad up-vector)\r\n", splineNo, knotNo);
            }
        }
    }

    return true;
}

/*
================
XAIDebug_SplineFindTrackDefect

Returns 2.0f when the bike that is watched has passed frac on this spline, otherwise frac
================
*/
f32 XAIDebug_SplineFindTrackDefect(u32 cycle, sAIBikeDetails *pBikeDetails, sSpline *pSplineAddress, f32 frac)
{
    if (cycle == gXAI_CYCLE_NUM) {
        if (pBikeDetails->pCurrSpline == pSplineAddress && pBikeDetails->splineFrac > frac) {
            frac = 2.0f;
        }
    }
    return frac;
}

/*
================
XAIFixNodes

Walks every way through the nodes and takes out the links that lead nowhere
================
*/
void XAIFixNodes(void)
{
    sAINode *pCurrNode;
    sAINode *nodeStack[256];
    s32 stackdepth = 0;

    pCurrNode = gAIVar.pStartNode;

    while (pCurrNode != gAIVar.pEndNode || stackdepth > 0) {
        // done with this node: go back to the last one that has another way on
        if ((XAINodeGetFlags(pCurrNode) & AINODE_DONE) || pCurrNode == gAIVar.pEndNode) {
            while (stackdepth > 0) {
                stackdepth--;
                pCurrNode = nodeStack[stackdepth];

                if (XAINodeGetNumLinks(pCurrNode) == 1 && !(XAINodeGetFlags(pCurrNode) & AINODE_DONE)) {
                    XAINodeSetFlags(pCurrNode, AINODE_DONE);
                }

                if (XAINodeGetFlags(pCurrNode) & AINODE_DONE) {
                    if (stackdepth == 0) {
                        return;
                    }
                }

                if (XAINodeGetNumLinks(pCurrNode) > 1) {
                    break;
                }
            }
        }

        // a dead end: take the link to it out of the last node that has another
        if (XAINodeGetNumLinks(pCurrNode) == 0 || (XAINodeGetFlags(pCurrNode) & AINODE_DEAD_END)) {
            if (!(XAINodeGetFlags(pCurrNode) & AINODE_DEAD_END)) {
                printf("***********************************************\n");
                printf("**                                           **\n");
                printf("**             W.A.R.N.I.N.G.                **\n");
                printf("**                                           **\n");
                printf("**        Unattached A.I.Node found          **\n");
                printf("**                                           **\n");
                printf("***********************************************\n\n");
            }

            XAINodeSetFlags(pCurrNode, AINODE_DEAD_END);

            while (stackdepth > 0) {
                sAINode *pBadNode = pCurrNode;

                stackdepth--;
                pCurrNode = nodeStack[stackdepth];

                if (XAINodeGetNumLinks(pCurrNode) == 1) {
                    XAINodeSetFlags(pCurrNode, AINODE_DEAD_END);
                } else {
                    s32 x;

                    for (x = 0; x < (s32) XAINodeGetNumLinks(pCurrNode); x++) {
                        if (XAINodeGetLink(pCurrNode, x) == pBadNode) {
                            break;
                        }
                    }

                    XAINodeDropLastLink(pCurrNode);

                    for (; x < (s32) XAINodeGetNumLinks(pCurrNode); x++) {
                        XAINodeSetLink(pCurrNode, x, XAINodeGetLink(pCurrNode, x + 1));
                    }
                    break;
                }
            }
        }

        if (XAINodeGetNumLinks(pCurrNode) == 1) {
            nodeStack[stackdepth++] = pCurrNode;
            pCurrNode = XAINodeGetLink(pCurrNode, 0);
        } else if (XAINodeGetNumLinks(pCurrNode) > 1) {
            s32 x;

            for (x = 0; x < (s32) XAINodeGetNumLinks(pCurrNode); x++) {
                if (!(XAINodeGetFlags(XAINodeGetLink(pCurrNode, x)) & AINODE_DONE)) {
                    break;
                }

                if (XAINodeGetFlags(XAINodeGetLink(pCurrNode, x)) & AINODE_DEAD_END) {
                    s32 y;

                    XAINodeDropLastLink(pCurrNode);

                    for (y = x; y < (s32) XAINodeGetNumLinks(pCurrNode); y++) {
                        XAINodeSetLink(pCurrNode, y, XAINodeGetLink(pCurrNode, y + 1));
                    }
                    x--;
                }
            }

            if (x < (s32) XAINodeGetNumLinks(pCurrNode)) {
                nodeStack[stackdepth++] = pCurrNode;
                pCurrNode = XAINodeGetLink(pCurrNode, x);
            } else {
                XAINodeSetFlags(pCurrNode, AINODE_DONE);
            }
        }
    }
}

/*
================
XAI_GetBestLapTime

The best lap time of all. It is the same for every bike
================
*/
u32 XAI_GetBestLapTime(u32 cycle)
{
    sFrontEndClass *pG;

    pG = &gFrontEndVar;

    return pG->gameData.best_lap_times[0][0];
}

/*
================
XAI_UpdateBestLapTime

Keeps the bike's best lap time if it is the best of all
================
*/
void XAI_UpdateBestLapTime(u32 cycle)
{
    sFrontEndClass *pG;

    pG = &gFrontEndVar;

    if (pG->gameData.best_lap_times[0][0] == 0 || gAIVar.raceAIBikeDetails[cycle].lapBestTime < pG->gameData.best_lap_times[0][0]) {
        pG->gameData.best_lap_times[0][0] = gAIVar.raceAIBikeDetails[cycle].lapBestTime;
    }
}

/*
================
XAI_CalcTrackLength

From the end back to the start, and the piece between them
================
*/
void XAI_CalcTrackLength(void)
{
    XAIClearBikeDetail(&gAIVar.raceAIBikeDetails[0], 0);
    XAIBikeSplineRecalc(0, false, true);

    gAIVar.startGridDistance = gAIVar.raceAIBikeDetails[0].node2nodeDistance;
    gAIVar.trackLength = XAINodeGetDistanceToEnd(gAIVar.pStartNode) + gAIVar.raceAIBikeDetails[0].node2nodeDistance;
}

/*
================
XAIRaceInit

Prepares the riders for a race: nodes, splines, places on the grid, planned routes and lap times
================
*/
void XAIRaceInit(void)
{
    u32 cycle;

    if (gLevelVar.pLevelRes->pAINodes) {
        if (!(gAIVar.aiGameStatus & AI_STATUS_RACE_READY)) {
            u32 i;
            sLevel *pLevelRes;

            ReplaySeedHandle(0);

            gAIVar.aiGameStatus |= AI_STATUS_RACE_READY;

            pLevelRes = gLevelVar.pLevelRes;
            gAIVar.pAINodes = pLevelRes->pAINodes;

            gAIVar.aiSecondCount = 0;

            gAIVar.pStartNode = XAINodeGetFlaggedNode(AINODE_START);
            gAIVar.pEndNode = XAINodeGetFlaggedNode(AINODE_END);

            XAIFixNodes();
            XAI_CalcTrackLength();

            for (i = 0; i < CycleGetNumCycles(); i++) {
                gAIVar.WeaponsFireTimer[i] = 0;

                XAIClearBikeDetail(&gAIVar.raceAIBikeDetails[i], i);
                gAIVar.raceAIBikeDetails[i].cycleNo = i;
                XAISetBikeStartData(i);
                XAIRoutePlan(i);
            }

            for (i = 0; i < gGameVar.raceInfo.numHumanPlayers; i++) {
                gAIVar.raceAIBikeDetails[i].bikeFlags = BIKE_FLAG_HUMAN;
            }
        }
    }

    XAI_InitILTs();

    for (cycle = 0; cycle < CycleGetNumCycles(); cycle++) {
        gAIVar.raceAIBikeDetails[cycle].raceStartTime = 0;
        gAIVar.raceAIBikeDetails[cycle].lapStartTime = 0;
        gAIVar.raceAIBikeDetails[cycle].lapBestLap = 0;
        gAIVar.raceAIBikeDetails[cycle].lapBestTime = XAI_GetBestLapTime(cycle);
    }

    gGrudgeBike[0] = -1;
    gGrudgeBike[1] = -1;
    gGrudgeBike[2] = -1;
    gGrudgeBike[3] = -1;

    gGrudgeTimer[0] = 0;
    gGrudgeTimer[1] = 0;
    gGrudgeTimer[2] = 0;
    gGrudgeTimer[3] = 0;

    gAIVar.bikePhysicsBitfield = 0;
    gAIVar.bikePhysicsBitfieldInner = 0;
    gAIVar.bikePhysicsBitfieldOuter = 0;

    XAICreateSplinesList();
    XAICheckSplineUPs();
}

/*
================
XAIRaceTerm

Forgets the nodes of the level
================
*/
void XAIRaceTerm(void)
{
    gAIVar.pAINodes = NULL;
    gAIVar.aiGameStatus = 0;
}

/*
================
XAI_CalcDistanceToEndOfLap

The distance to the end of this lap: what is left of the race without the whole laps
================
*/
void XAI_CalcDistanceToEndOfLap(u32 cycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    pBikeDetails->lapDistanceLeft = pBikeDetails->distanceLeft;

    while (pBikeDetails->lapDistanceLeft > gAIVar.trackLength) {
        pBikeDetails->lapDistanceLeft -= gAIVar.trackLength;
    }
}

f32 gRayLength = 2.0f;
f32 XAI_BIKE_TURBO_OFF_SPEED = 0.00125f;
int gSTARTTIME_SCALER = 10;
f32 MIN_ACCELERATION = 0.001f;

/*
================
XAIPlayerUpdateAIInput

Lets a bike that isn't moved by the physics come nearer to its target speed; the first ones faster
================
*/
void XAIPlayerUpdateAIInput(s32 cycle)
{
    f32 targetSpeed;

    if (gCycleVar.cycle[cycle].physics.controlMode == PHYSICS_CONTROL_OFF) {
        sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];
        f32 accel;

        accel = 2.0f - cycle * 2.0f / 8.0f;

        accel *= XAI_BIKE_TURBO_OFF_SPEED;

        if (accel < MIN_ACCELERATION) {
            accel = MIN_ACCELERATION;
        }
        targetSpeed = pBikeDetails->targetSpeed;

        XAI_ModifyILTs(cycle, targetSpeed);

        if (pBikeDetails->pTargetNode) {
            if (!(XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_START)) {
                targetSpeed *= XAI_UpdateILTs(cycle);
            }
        }

        if (pBikeDetails->currentSpeed + accel <= targetSpeed) {
            pBikeDetails->currentSpeed += accel;
        } else {
            pBikeDetails->currentSpeed = targetSpeed;
        }
    }
}

/*
================
XAIGameloopUpdate

Updates the bikes' places in the race
================
*/
void XAIGameloopUpdate(u32 timeDeltaUS)
{
    if (gAIVar.pAINodes) {
        switch (gGameVar.gameState) {
        case GAME_STATE_RACE:
        case GAME_STATE_ATTRACTMODE:
            XAIUpdateRacePos(gXAICycleCounter);
            break;
        case GAME_STATE_NULL:
        case GAME_STATE_DEBUG_FRONTEND:
        case GAME_STATE_FRONTEND:
        case GAME_STATE_PRERACE_LOADINTRO:
        case GAME_STATE_RACEINTRO_LOADLEVEL:
        case GAME_STATE_RACEINIT:
        case GAME_STATE_RACEFLYBY:
        case GAME_STATE_COUNTDOWN:
        case GAME_STATE_RACERESTART:
        case GAME_STATE_LEVEL_TERM:
        case GAME_STATE_ATTRACTMODE_INIT:
        case GAME_STATE_ATTRACTMODE_LOADLEVEL:
            break;
        }
    }
}

/*
================
XAIGetGridPos

The position of a place on the starting grid
================
*/
sVec3 *XAIGetGridPos(int gridPos)
{
    sStartPos *pStartPos;

    pStartPos = gLevelVar.pLevelRes->pStartPos;

    if (pStartPos) {
        return &pStartPos->Entrys[gridPos].pos;
    }

    return &gAIVar.pos000;
}

/*
================
XAI_ColRayCast

Finds where a ray hits the track. p and n get the point and the normal there. cycleNo and colour aren't used
================
*/
u8 XAI_ColRayCast(u32 cycleNo, sVec3 *rayStart, sVec3 *rayEnd, sVec3 *p, sVec3 *n, u32 colour)
{
    sVec3 poi;
    sVec3 up;
    int mtlId;
    u8 hit = 0;

    if (XG4ColRayCast(rayStart, rayEnd, &poi, &up, &mtlId)) {
        Vec3_Copy(n, &up);
        Vec3_Copy(p, &poi);
        hit = 1;
    }

    return hit;
}

/*
================
XAIBike_CalcTrackNormal

Finds the normal of the track under a bike
================
*/
void XAIBike_CalcTrackNormal(sAIBikeDetails *pBikeDetails, sVec3 *bikepos)
{
    sVec3 up;
    sVec3 poi;
    sVec3 rayStart;
    sVec3 rayEnd;
    int normalflag;
    f32 normal_scaler;

    normalflag = 1;

    normal_scaler = 2.0f;

    Vec3_Copy(&rayStart, bikepos);
    Vec3_Copy(&rayEnd, bikepos);

    if (Vec3_Len(&pBikeDetails->track_normal) == 0.0f) {
        normalflag = 0;
    }

    if (normalflag) {
        Vec3_Copy(&up, &pBikeDetails->track_normal);

        Vec3_Scale(&up, normal_scaler);

        Vec3_Add(&rayStart, &rayStart, &up);
        Vec3_Sub(&rayEnd, &rayEnd, &up);
    } else {
        rayStart.y += normal_scaler;
        rayEnd.y -= normal_scaler;
    }

    XAI_ColRayCast(pBikeDetails->cycleNo, &rayStart, &rayEnd, &poi, &pBikeDetails->track_normal, 0);
}

f32 gDistanceScaler = 25.0f;

/*
================
XAI_ModifyILTs

Makes a bike slower that is far in front of the players, and faster one that is far behind them. With a grudge against a player, only that one counts
================
*/
void XAI_ModifyILTs(u32 cycle, f32 targetSpeed)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];
    u32 player;
    f32 leadDistLeft = FLT_MAX;
    s8 grudgebike = -1;

    if (!pBikeDetails || !pBikeDetails->pTargetNode) {
        return;
    }

    if ((XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_START) || (XAINodeGetFlags(pBikeDetails->pLastNode) & AINODE_START)) {
        return;
    }

    if (pBikeDetails->AIFlags & AI_FLAG_OVERTAKE) {
        pBikeDetails->ILT_Modifier = 1.25f;
        return;
    }

    for (player = 0; player < gGameVar.raceInfo.numHumanPlayers; player++) {
        if (CycleGetCycle(player)->status.alive == CYCLE_ALIVE) {
            if (gGrudgeBike[player] == cycle) {
                leadDistLeft = gAIVar.raceAIBikeDetails[player].distanceLeft;
                grudgebike = 1;
                break;
            }
        }
    }

    if (grudgebike == -1) {
        for (player = 0; player < gGameVar.raceInfo.numHumanPlayers; player++) {
            f32 playerDistLeft = gAIVar.raceAIBikeDetails[player].distanceLeft;

            if (playerDistLeft < 0.0f) {
                continue;
            }

            if (playerDistLeft < leadDistLeft) {
                leadDistLeft = playerDistLeft;
            }
        }

        if (Math_Fabs(pBikeDetails->distanceLeft - leadDistLeft) > gModifier[0].dist) {
            pBikeDetails->ILT_Modifier = gModifier[0].scaler;
            return;
        }

        if (pBikeDetails->distanceLeft + gModifier[2].dist < leadDistLeft) {
            f32 scaler = 1.0f - gModifier[2].scaler;

            pBikeDetails->ILT_Modifier = 1.0f - scaler * ((leadDistLeft - (pBikeDetails->distanceLeft + gModifier[2].dist)) / gModifier[0].dist);
            return;
        }

        if (pBikeDetails->distanceLeft + gModifier[1].dist > leadDistLeft) {
            f32 scaler = gModifier[1].scaler - 1.0f;

            pBikeDetails->ILT_Modifier = scaler * ((pBikeDetails->distanceLeft + gModifier[1].dist - leadDistLeft) / gModifier[0].dist) + 1.0f;
            return;
        }
    } else {
        if (Math_Fabs(pBikeDetails->distanceLeft - leadDistLeft) > gModifier[3].dist) {
            pBikeDetails->ILT_Modifier = gModifier[3].scaler;
            return;
        }

        if (pBikeDetails->distanceLeft + gModifier[5].dist < leadDistLeft) {
            f32 scaler = 1.0f - gModifier[5].scaler;

            pBikeDetails->ILT_Modifier = 1.0f - scaler * ((leadDistLeft - (pBikeDetails->distanceLeft + gModifier[5].dist)) / gDistanceScaler);

            if (pBikeDetails->ILT_Modifier < gModifier[5].scaler) {
                pBikeDetails->ILT_Modifier = gModifier[5].scaler;
            }
            return;
        }

        if (pBikeDetails->distanceLeft + gModifier[4].dist > leadDistLeft) {
            f32 scaler = gModifier[4].scaler - 1.0f;

            pBikeDetails->ILT_Modifier = scaler * ((pBikeDetails->distanceLeft + gModifier[4].dist - leadDistLeft) / gDistanceScaler) + 1.0f;

            if (pBikeDetails->ILT_Modifier > gModifier[4].scaler) {
                pBikeDetails->ILT_Modifier = gModifier[4].scaler;
            }
        }
    }
}

u32 GRUDGE_PEACE_TIME = 500;
f32 GRUDGE_DISTANCE = 300.0f;

/*
================
XAI_CheckGrudgeTimers

A bike that stays just in front of the player it has a grudge against for long enough forgets some of it
================
*/
void XAI_CheckGrudgeTimers(void)
{
    u32 player;

    for (player = 0; player < gGameVar.raceInfo.numHumanPlayers; player++) {
        if (gGrudgeBike[player] != -1) {
            u32 grudgeIndex = gGrudgeBike[player];
            f32 playerDistLeft = gAIVar.raceAIBikeDetails[player].distanceLeft;
            f32 grudgeDistLeft = gAIVar.raceAIBikeDetails[grudgeIndex].distanceLeft;
            f32 diff = playerDistLeft - grudgeDistLeft;

            if (diff < GRUDGE_DISTANCE && grudgeDistLeft <= playerDistLeft) {
                gGrudgeTimer[player]++;
            } else {
                gGrudgeTimer[player] = 0;
            }

            if (gGrudgeTimer[player] > GRUDGE_PEACE_TIME) {
                Cycle_UpdateGrudgeCounter(CycleGetCycle(grudgeIndex), player, -1);
                gGrudgeTimer[player] = 0;
            }
        }
    }
}

/*
================
XAI_UpdateTargetSpeed

The speed that a bike aims for, changed by how far it is from the players and by its lap time
================
*/
f32 XAI_UpdateTargetSpeed(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
    f32 targetSpeed;

    targetSpeed = pBikeDetails->targetSpeed;

    if (pBikeDetails->distanceLeft < 0.0f) {
        return targetSpeed;
    }

    XAI_ModifyILTs(pCycle->cycleNo, targetSpeed);

    if (pCycle->cycleNo >= gGameVar.raceInfo.numHumanPlayers) {
        targetSpeed = pBikeDetails->targetSpeed;

        if (!(XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_START)) {
            return targetSpeed * XAI_UpdateILTs(pCycle->cycleNo);
        }

        XAI_CalcDistanceToEndOfLap(pCycle->cycleNo);
    }

    return targetSpeed;
}

/*
================
XAI_PlayerJumpCheck

Follows a jump: state is 1 in front of the ramp, 2 in the air and 3 after the landing
================
*/
void XAI_PlayerJumpCheck(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (XAINodeGetFlags(pBikeDetails->pLastNode) & AINODE_JUMP) {
        pBikeDetails->jump.state = 1;
    }

    if (pBikeDetails->jump.state == 1) {
        if (!pCycle->physics.trackColType) {
            if (pCycle->pPlayer->inputType == PLAYER_HUMAN) {
                pBikeDetails->jump.startTime = gGameVar.gameTimeMS;
            }
            pBikeDetails->jump.state = 2;
        }
    }

    if (pBikeDetails->jump.state == 2) {
        if (pCycle->physics.trackColType) {
            pBikeDetails->jump.state = 3;

            XAI_SwerveRnd(pCycle->cycleNo, 2.0f, 100);

            pBikeDetails->jump.counter = 0;

            if (pCycle->pPlayer->inputType == PLAYER_HUMAN) {
                Criteria_Update(pCycle, CRITERIA_JUMP);
            }
        }
    }
}

u8 gBRAKE = 10;
f32 gFORWARD_BRAKE_VECTOR = 20.0f;
f32 gXAI_THRUST_MAX = 127.0f;
u8 XAI_SPEEDDROP = 75;
u32 XAI_JUMP_COUNTER_MAX = 200;

/*
================
XAI_JumpCheck

Holds the bike's nose for a jump and after it. Says whether it has taken over the thrust
================
*/
u8 XAI_JumpCheck(sCycle *pCycle, u8 target)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (pBikeDetails->jump.counter > XAI_JUMP_COUNTER_MAX) {
        pBikeDetails->jump.counter = 0;
        pBikeDetails->jump.state = 0;
    }

    if (pBikeDetails->jump.state == 0) {
        XAI_Pitch(pCycle, 0);
        return 0;
    }

    if (pBikeDetails->jump.state == 3) {
        pBikeDetails->jump.counter++;

        XAI_Pitch(pCycle, 127);
        return 0;
    }

    if (XAINodeGetFlags(pBikeDetails->plannedRoute[1]) & AINODE_JUMP_THRUST) {
        pCycle->input.thrust = 127;

        XAI_Pitch(pCycle, -127);
    } else {
        pCycle->input.thrust = XAI_SPEEDDROP;
        XAI_Pitch(pCycle, 127);
    }

    return 1;
}

u32 gDeathBowlLoopBrake = 0;
f32 gDeathBowlLoopBrakeMax = 127.0f;
f32 gDeathBowlLoopAngleScaler = 45.0f;
f32 gXAI_STEER_SCALER = 1.0f;

/*
================
XAI_SharpCornerBrake

Brakes in the curves of the death bowl, only for the second bike and only if gDeathBowlLoopBrake is set. Returns whether it does
================
*/
u8 XAI_SharpCornerBrake(sCycle *pCycle, f32 target)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (gDeathBowlLoopBrake && pCycle->cycleNo == 1) {
        f32 angle = 1.0f - target;

        angle *= pBikeDetails->RiderStyle_Steer1;
        angle *= gDeathBowlLoopAngleScaler;

        angle = MIN(angle, 127.0f);

        if (angle > gDeathBowlLoopBrakeMax) {
            pCycle->input.thrust = -angle;
            return 1;
        }
    }

    return 0;
}

/*
================
XAI_Thrust

Sets the thrust to target, which with boost isn't changed by the target speed
================
*/
void XAI_Thrust(sCycle *pCycle, f32 target, u8 boost)
{
    if (XAI_JumpCheck(pCycle, target)) {
        return;
    }

    if (!boost) {
        target *= XAI_UpdateTargetSpeed(pCycle);
    }

    if (pCycle->input.thrust != target) {
        if (target > 127.0f) {
            target = 127.0f;
        }
        if (target < -127.0f) {
            target = -127.0f;
        }
        pCycle->input.thrust = target;
    }
}

/*
================
XAI_Pitch

Moves the pitch of the bike towards target
================
*/
void XAI_Pitch(sCycle *pCycle, s8 target)
{
    if (pCycle->input.pitch != target) {
        if (target < 0) {
            pCycle->input.pitch = pCycle->input.pitch < target ? target : pCycle->input.pitch - 1;
        } else {
            pCycle->input.pitch = pCycle->input.pitch > target ? target : pCycle->input.pitch + 1;
        }
    }
}

/*
================
XAI_Steer

Sets the steering to target
================
*/
void XAI_Steer(sCycle *pCycle, f32 target)
{
    if (pCycle->input.steer == target) {
        return;
    }

    if (target > 127.0f) {
        target = 127.0f;
    }
    if (target < -127.0f) {
        target = -127.0f;
    }
    pCycle->input.steer = target;
}

/*
================
XAI_CancelSwerve

Ends a swerve
================
*/
void XAI_CancelSwerve(sCycle *pCycle, u32 start_time)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    pCycle->status.underAttack = -1;

    pBikeDetails->swerve.timer = start_time;
    pBikeDetails->AIFlags &= ~AI_FLAG_SWERVE;

    pBikeDetails->swerve.offset_target = 0.0f;
}

/*
================
XAI_CancelSpread

Lets a bike go back to the middle of its line
================
*/
void XAI_CancelSpread(s32 cycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    pBikeDetails->AIFlags &= ~AI_FLAG_SPREAD;

    pBikeDetails->spread.offset_target = 0.0f;
}

/*
================
XAI_SwerveRnd

Swerves up to swerve_value to one side or the other
================
*/
void XAI_SwerveRnd(s32 cycle, f32 swerve_value, s32 start_time)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    swerve_value = RandomGetRange2(0, (u32) swerve_value);
    if (!RandomGetRange2(0, 1)) {
        swerve_value = -swerve_value;
    }

    pBikeDetails->AIFlags |= AI_FLAG_SWERVE;

    pBikeDetails->swerve.timer = start_time;

    pBikeDetails->swerve.offset_target = swerve_value;
}

/*
================
XAI_Swerve

Swerves by swerve_value
================
*/
void XAI_Swerve(s32 cycle, f32 swerve_value, s32 start_time)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    pBikeDetails->AIFlags |= AI_FLAG_SWERVE;

    pBikeDetails->swerve.timer = start_time;

    pBikeDetails->swerve.offset_target = swerve_value;
}

/*
================
XAI_PanicSwerve

Swerves and brakes
================
*/
void XAI_PanicSwerve(sCycle *pCycle, f32 swerve, u32 endtime, s8 brakes)
{
    XAI_SwerveRnd(pCycle->cycleNo, swerve, endtime);

    XAI_Thrust(pCycle, brakes, 0);
}

u32 spread_max_start1 = 60;
u32 spread_max_start2 = 30;
u32 spread_min_start = 1;
u32 gXAI_SpreadableFlag = 0;

/*
================
XAI_Spread

Moves an AI bike a little off the spline, the even ones to one side and the odd ones to the other
================
*/
void XAI_Spread(s32 cycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];
    u32 max;

    if (gCycleVar.cycle[cycle].pPlayer->playerType == PLAYER_AI) {
        if (XAINodeGetFlags(pBikeDetails->pLastNode) & AINODE_JUMP) {
            pBikeDetails->spread.offset_target = 0.0f;
            XAI_CancelSpread(cycle);
            return;
        }

        if (XAINodeGetFlags(pBikeDetails->pLastNode) & AINODE_SPREAD) {
            max = RandomGetRange2(spread_min_start, spread_max_start1);
        } else {
            if (!(pBikeDetails->AIFlags & AI_FLAG_SPREAD)) {
                return;
            }
            max = RandomGetRange2(spread_min_start, spread_max_start2);
        }

        pBikeDetails->spread.offset_target = RandomGetRange2(1, max) * 0.1f;

        pBikeDetails->AIFlags |= AI_FLAG_SPREAD;

        if (cycle & 1) {
            pBikeDetails->spread.offset_target = -pBikeDetails->spread.offset_target;
        }
    }
}

f32 gMIN_SQ_OVERTAKE_DISTANCE = 400.0f;
f32 gXAI_OVERTAKE_ANGLE = 0.9995f;
f32 gXAI_UPSCALER = 0.05f;
f32 gXAI_LEFTRIGHT = 10.0f;
f32 gXAI_OVERTAKE_SHIFT = 3.0f;
u32 gXAI_OVERTAKE_SWERVETIME = 100;
u32 gXAI_OVERTAKE_LULLTIME = 125;

/*
================
XAI_OvertakeInit

Looks for the side of the bike in front that has more room, and begins to overtake there
================
*/
u8 XAI_OvertakeInit(sCycle *pCycle, sCycle *pTargetCycle)
{
    if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].AIFlags & AI_FLAG_OVERTAKE) {
        return 0;
    }

    if (pTargetCycle->physics.speed >= pCycle->physics.speed) {
        return 0;
    }

    if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].bike2bike[pTargetCycle->cycleNo].sqDist > gMIN_SQ_OVERTAKE_DISTANCE) {
        return 0;
    }

    if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].bike2bike[pTargetCycle->cycleNo].angle < gXAI_OVERTAKE_ANGLE) {
        return 0;
    }

    {
        sVec3 up;
        sVec3 poi;
        sVec3 rayEnd;
        sVec3 rayStart;
        sVec3 side;
        sVec3 upVect;
        sVec3 v;
        sVec3 bike2bike;    // unused in the original as well
        sVec3 vel;    // unused in the original as well
        f32 left = gXAI_LEFTRIGHT;
        f32 right = gXAI_LEFTRIGHT;
        sAIBikeDetails *pBikeDetails;
        sAIBikeDetails *pTargetBikeDetails;

        pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
        pTargetBikeDetails = &gAIVar.raceAIBikeDetails[pTargetCycle->cycleNo];

        Vec3_Copy(&upVect, &pTargetBikeDetails->track_normal);
        Vec3_Scale(&upVect, gXAI_UPSCALER);

        Vec3_Add(&rayStart, &pTargetBikeDetails->pos, &upVect);
        Vec3_Add(&rayEnd, &pTargetBikeDetails->pos, &upVect);

        if (Vec3_LenSquared(&pTargetBikeDetails->bike_side_vector) == 0.0f) {
            Vec3_Copy(&side, &pBikeDetails->bike_side_vector);
        } else {
            Vec3_Copy(&side, &pTargetBikeDetails->bike_side_vector);
        }

        Vec3_Scale(&side, right);
        Vec3_Add(&rayEnd, &rayEnd, &side);

        if (XAI_ColRayCast(pCycle->cycleNo, &rayStart, &rayEnd, &poi, &up, 0)) {
            Vec3_Sub(&v, &rayStart, &poi);
            right = Vec3_LenSquared(&v);
        }

        Vec3_Add(&rayEnd, &pTargetBikeDetails->pos, &upVect);
        Vec3_Sub(&rayEnd, &rayEnd, &side);

        if (XAI_ColRayCast(pCycle->cycleNo, &rayStart, &rayEnd, &poi, &up, 0)) {
            Vec3_Sub(&v, &rayStart, &poi);
            left = Vec3_LenSquared(&v);
        }

        if (left < 2.0f && right < 2.0f) {
            return 0;
        }

        pBikeDetails->overtake.timer = 0;

        pBikeDetails->AIFlags |= AI_FLAG_OVERTAKE;

        pBikeDetails->overtake.offset_target = gXAI_OVERTAKE_SHIFT;
        if (right <= left) {
            pBikeDetails->overtake.offset_target = -pBikeDetails->overtake.offset_target;
        }

        pBikeDetails->targetBike = pTargetCycle->cycleNo;
    }

    return 1;
}

/*
================
XAI_OvertakeUpdate

Says whether the bike is still on its way past the other
================
*/
u8 XAI_OvertakeUpdate(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (pBikeDetails->AIFlags & AI_FLAG_OVERTAKE) {
        pBikeDetails->overtake.timer++;

        if (pBikeDetails->overtake.timer >= gXAI_OVERTAKE_LULLTIME) {
            pBikeDetails->AIFlags &= ~AI_FLAG_OVERTAKE;
            pBikeDetails->overtake.timer = 0;
            return 0;
        }

        if (pBikeDetails->overtake.timer > gXAI_OVERTAKE_SWERVETIME) {
            return 0;
        }
    } else {
        return 0;
    }

    XAI_Thrust(pCycle, 127.0f, 1);

    return 1;
}

/*
================
XAI_PreventOvertake

Empty in this release
================
*/
void XAI_PreventOvertake(s32 cycle, s32 target)
{
}

/*
================
XAI_DEBUG_DrawBargeLines

Empty in this release
================
*/
void XAI_DEBUG_DrawBargeLines(sVec3 *targetPos, sVec3 *bikePos, sVec3 *sideVec, sVec3 *track_norm, u32 colour, u32 index)
{
}

f32 gBARGE_ANGLE = 0.0f;
f32 gBARGE_DISTANCE = 15.0f;
f32 gtargetOffsetScaler = 5.0f;
f32 gXAI_BARGE_VALUE = 50.0f;
f32 gXAI_BARGE_TIME = 20.0f;
u32 XAI_TAUNT_TIME = 10000;
u32 XAI_BARGE_LAST_TIME = 1000;

/*
================
XAI_BargeInitCounter

Notes when the bike last barged, and lets the rider say something now and then when it barges its grudge
================
*/
void XAI_BargeInitCounter(sCycle *pCycle, u32 target)
{
    pCycle->barge_info.barge_time = gGameVar.gameTimeMS;

    if (gGrudgeBike[target] == pCycle->cycleNo) {
        if (gGameVar.gameTimeMS - pCycle->barge_info.last_sfx > XAI_TAUNT_TIME) {
            pCycle->barge_info.last_sfx = gGameVar.gameTimeMS;

            if (pCycle->status.alive == CYCLE_ALIVE && RandomGetNDRange2(0, 10) >= 5) {
                PopupCharRequest(pCycle->pPlayer->rider, 0);
            }
        }
    }
}

/*
================
XAI_GetBargeValues

How far and how long a bike barges: more in the higher classes, with a grudge, and between teams that hate each other
================
*/
void XAI_GetBargeValues(u32 target, u32 cycle, f32 *barge_value, f32 *barge_time)
{
    u32 Class = 0;
    u32 cycle_team = CycleGetCycle(cycle)->team;
    u32 target_team = CycleGetCycle(target)->team;

    switch (gScriptVar.pGameVarStruct->GameMode) {
    case RACE_TYPE_CAREER:
        Class = gScriptVar.pGameVarStruct->CurrentClass;
        break;
    case RACE_TYPE_ARCADE:
        Class = gScriptVar.pGameVarStruct->ArcadeTier;
        break;
    }

    if (gGrudgeBike[target] == cycle) {
        sFrontEndClass *pG = &gFrontEndVar;

        *barge_value = XAI_BargeInfo[Class].value;
        *barge_time = XAI_BargeInfo[Class].time;
        *barge_time += 10.0f;

        if (pG->gameData.grudgeList[target][cycle] > 10) {
            *barge_time += 10.0f;
        }
    } else {
        *barge_value = XAI_BargeInfo[Class].value;
        *barge_time = XAI_BargeInfo[Class].time;
    }

    *barge_time += XAI_GetHate(cycle_team, target_team);

    *barge_time += XAI_GetAggression(cycle_team);
}

/*
================
XAI_DEBUG_UpdateBargeLineColours

Empty in this release
================
*/
void XAI_DEBUG_UpdateBargeLineColours(u32 start_index, u32 colour)
{
}

/*
================
XAI_UpdateDrawLinesCounter

Empty in this release
================
*/
void XAI_UpdateDrawLinesCounter(u32 count)
{
}

/*
================
XAI_Barge

Swerves into the target when it is beside the bike. Says whether it does
================
*/
u8 XAI_Barge(s32 cycle, s32 target)
{
    sCycle *pCycle = CycleGetCycle(cycle);

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        return 0;
    }

    if (gGameVar.gameTimeMS - pCycle->barge_info.barge_time < XAI_BARGE_LAST_TIME) {
        return 0;
    }

    {
        sCycle *pTargetCycle = CycleGetCycle(target);
        sVec3 bike2target;
        sVec3 targetOffset = { 0.0f, 0.0f, 1.0f };
        sVec3 targetPos;
        f32 dot;
        f32 barge_value;
        f32 barge_time;

        Vec3_Scale(&targetOffset, gtargetOffsetScaler);
        Vec3_MulMat(&targetOffset, &targetOffset, &pTargetCycle->weaponInfo.mat);

        Vec3_Copy(&targetPos, &pTargetCycle->pos);
        Vec3_Add(&targetPos, &targetPos, &targetOffset);

        Vec3_Sub(&bike2target, &targetPos, &pCycle->pos);

        if (Vec3_LenSquared(&bike2target) > gBARGE_DISTANCE) {
            XAI_UpdateDrawLinesCounter(2);
            return 0;
        }

        Vec3_Normalise(&bike2target);

        dot = Vec3_Dot(&bike2target, &gAIVar.raceAIBikeDetails[cycle].bike_side_vector);

        XAI_GetBargeValues(target, cycle, &barge_value, &barge_time);

        if (dot < 0.0f) {
            dot = -dot;

            if (dot > gBARGE_ANGLE) {
                XAI_Swerve(pCycle->cycleNo, -gXAI_BARGE_VALUE, gXAI_BARGE_TIME);
                XAI_UpdateDrawLinesCounter(2);
                XAI_BargeInitCounter(pCycle, target);
                return 1;
            }
        }

        if (dot > gBARGE_ANGLE) {
            XAI_Swerve(pCycle->cycleNo, gXAI_BARGE_VALUE, gXAI_BARGE_TIME);
            XAI_UpdateDrawLinesCounter(2);
            XAI_BargeInitCounter(pCycle, target);
            return 1;
        }

        XAI_UpdateDrawLinesCounter(2);

        return 0;
    }
}

/*
================
XAI_Jockey

Empty in this release
================
*/
void XAI_Jockey(s32 cycle, s32 target)
{
}

/*
================
XAI_CalcSideVectors

The vectors to the side of the spline and of the bike's way
================
*/
void XAI_CalcSideVectors(sCycle *pCycle, sVec3 *advancedSplinePos)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
    sVec3 dirVect;
    f32 splineFracShift;

    if (XAINodeGetNumLinks(pBikeDetails->pTargetNode) >= 2) {
        splineFracShift = pBikeDetails->SplineFracShift2 + 1.0f;
    } else {
        splineFracShift = pBikeDetails->SplineFracShift1 + 1.0f;
    }

    SplineAdvancePos(pBikeDetails->pCurrSpline, &dirVect, pBikeDetails->splineFrac, splineFracShift);

    Vec3_Sub(&dirVect, &dirVect, advancedSplinePos);
    Vec3_Cross(&pBikeDetails->spline_side_vector, &dirVect, &pBikeDetails->track_normal);
    Vec3_Normalise(&pBikeDetails->spline_side_vector);

    Vec3_NormCopy(&dirVect, &pCycle->physics.baseVel);
    Vec3_Cross(&pBikeDetails->bike_side_vector, &dirVect, &pBikeDetails->track_normal);
    Vec3_Normalise(&pBikeDetails->bike_side_vector);
}

f32 gOffsetTargetScaler = 0.025f;
f32 gDefaultOffset = 0.0f;

/*
================
XAI_UpdateOffsetTargets

Moves the offsets towards their targets: the spread bit by bit, the others at once
================
*/
void XAI_UpdateOffsetTargets(sAIBikeDetails *pBikeDetails)
{
    f32 diff;
    sAIManeuver *overtake = &pBikeDetails->overtake;
    sAIManeuver *swerve = &pBikeDetails->swerve;

    diff = pBikeDetails->spread.offset_target - pBikeDetails->spread.offset_current;
    if (diff != 0.0f) {
        pBikeDetails->spread.offset_current += diff * gOffsetTargetScaler;
    }

    overtake->offset_current = overtake->offset_target;

    swerve->offset_current = swerve->offset_target;
}

/*
================
XAI_BikeManeuver

Moves the point that the bike steers for to the side: to barge or get away, to overtake, or to spread the bikes over the track
================
*/
void XAI_BikeManeuver(sCycle *pCycle, sVec3 *advancedSplinePos)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
    f32 swerve = 0.0f;
    u8 grudge = 0;

    XAI_UpdateOffsetTargets(pBikeDetails);

    if (pCycle->nemesis != -1) {
        if (pCycle->nemesis < gGameVar.raceInfo.numHumanPlayers) {
            grudge = XAI_Barge(pCycle->cycleNo, pCycle->nemesis);
        }
    }

    if (!grudge && pCycle->cycleNo >= gGameVar.raceInfo.numHumanPlayers) {
        u32 player;

        for (player = 0; player < gGameVar.raceInfo.numHumanPlayers; player++) {
            if (XAI_Barge(pCycle->cycleNo, player)) {
                break;
            }
        }
    }

    if (pCycle->status.underAttack != -1 || (pBikeDetails->priority & 1)) {
        XAI_SwerveRnd(pCycle->cycleNo, gXAI_SWERVE_VALUE, gXAI_SWERVE_TIME);
        pBikeDetails->priority &= ~1;
    }

    if (pBikeDetails->AIFlags & AI_FLAG_SWERVE) {
        pBikeDetails->swerve.timer--;

        if (pBikeDetails->swerve.timer == 0) {
            XAI_CancelSwerve(pCycle, 20);
        } else {
            swerve += pBikeDetails->swerve.offset_current;
        }
    }

    if (swerve == 0.0f) {
        if (XAI_OvertakeUpdate(pCycle)) {
            swerve += pBikeDetails->overtake.offset_current;
        }
    }

    if (swerve == 0.0f) {
        if (pBikeDetails->AIFlags & AI_FLAG_SPREAD) {
            swerve += pBikeDetails->spread.offset_current;
        }
    }

    if (swerve != 0.0f) {
        sVec3 cross;
        f32 len;

        Vec3_Copy(&cross, &pBikeDetails->spline_side_vector);

        len = Vec3_Len(&cross);
        if (len > 1.5f) {
            printf("len = %f\n", len);
        }

        Vec3_Scale(&cross, swerve);
        Vec3_Add(advancedSplinePos, advancedSplinePos, &cross);
    }
}

f32 XAI_CORNER2 = 0.985f;
f32 XAI_CORNER1 = 0.99f;
f32 XAI_CORNER0 = 0.995f;
f32 XAI_BRAKE2 = 127.0f;
f32 XAI_BRAKE1 = 127.0f;
f32 XAI_BRAKE0 = 127.0f;
f32 XAI_CORNER5 = 0.9992f;
f32 XAI_CORNER4 = 0.9995f;
f32 XAI_CORNER3 = 0.9998f;
f32 XAI_BRAKE3 = -127.0f;
f32 XAI_BRAKE4 = -127.0f / 1.5f;
f32 XAI_BRAKE5 = -127.0f / 2.0f;
u32 gDeathBowlActive = 0;
f32 gDeathBowl_MIN_SPEED = 0.1f;

/*
================
XAI_Brake

The thrust for a curve: the sharper it is, the less
================
*/
f32 XAI_Brake(sCycle *pCycle, sAIBikeDetails *pBikeDetails, f32 angle)
{
    return angle * 127.0f;
}

/*
================
XAI_Check4OtherBikes

Always 1 in this release
================
*/
u8 XAI_Check4OtherBikes(sAIBikeDetails *pBikeDetails)
{
    return 1;
}

/*
================
XAIDebug_CheckSplineDistance2Track

Goes along the spline in steps of 3 metres and prints where it has no track under it
================
*/
void XAIDebug_CheckSplineDistance2Track(sSpline *pSpline, sVec3 *normal, f32 curr_frac, f32 prev_frac, f32 ray_length)
{
    sVec3 up;
    sVec3 poi;
    sVec3 rayEnd;
    sVec3 rayStart;
    int mtlId;
    sVec3 n1;
    sVec3 pos1;
    f32 new_frac;

    new_frac = SplineAdvancePos(pSpline, &pos1, curr_frac, 3.0f);

    Vec3_Copy(&rayStart, &pos1);
    Vec3_Copy(&rayEnd, &pos1);

    Vec3_Copy(&up, normal);

    Vec3_Scale(&up, ray_length);

    Vec3_Add(&rayStart, &rayStart, &up);
    Vec3_Sub(&rayEnd, &rayEnd, &up);

    if (XG4ColRayCast(&rayStart, &rayEnd, &poi, &n1, &mtlId)) {
        Vec3_Copy(normal, &n1);
    } else {
        if (pSpline->flags & 1) {
            printf("closed spline 0x%x is > %0.2fm from track at %f...... kill Chris Whiteside\n", pSpline, ray_length, new_frac);
        } else {
            printf("open spline 0x%x is > %0.2fm from track at %f...... kill Chris Whiteside\n", pSpline, ray_length, new_frac);
        }
    }

    if (new_frac < 1.0f) {
        XAIDebug_CheckSplineDistance2Track(pSpline, normal, new_frac, curr_frac, ray_length);
    }
}

f32 XAI_DEBUG_THRUST = 127.0f;
u8 gSplineCheck = 0;

f32 XA_POS1_OFFSET = 1.0f;
f32 XA_POS2_OFFSET = 2.0f;

/*
================
XAI_CalcTrackDeviation

Compares the direction of the spline with the one to the point the bike steers for, and gives thrust by how far they agree
================
*/
void XAI_CalcTrackDeviation(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sVec3 *pos3, sVec3 *pos4)
{
    if (pBikeDetails->overtake.timer <= gXAI_OVERTAKE_SWERVETIME) {
        sVec3 up;
        sVec3 poi;
        sVec3 rayEnd;
        sVec3 rayStart;
        sVec3 n1;
        sVec3 n2;
        sVec3 pos1;
        sVec3 pos2;
        sVec3 dir1;
        sVec3 dir2;
        f32 angle;
        f32 thrust;

        SplineAdvancePos(pBikeDetails->pCurrSpline, &pos1, pBikeDetails->splineFrac, XA_POS1_OFFSET);
        SplineAdvancePos(pBikeDetails->pCurrSpline, &pos2, pBikeDetails->splineFrac, XA_POS2_OFFSET);

        Vec3_Copy(&rayStart, &pos1);
        Vec3_Copy(&rayEnd, &pos1);

        Vec3_Copy(&up, &pBikeDetails->SplineTrackNormal);

        Vec3_Scale(&up, 5.0f);

        Vec3_Add(&rayStart, &rayStart, &up);
        Vec3_Sub(&rayEnd, &rayEnd, &up);

        if (XAI_ColRayCast(pCycle->cycleNo, &rayStart, &rayEnd, &poi, &n1, 0xFFFF00FF)) {
            Vec3_Copy(&pBikeDetails->SplineTrackNormal, &n1);
        }

        Vec3_Copy(&rayStart, pos3);
        Vec3_Copy(&rayEnd, pos3);

        Vec3_Copy(&up, &pBikeDetails->AdvancedSplineTrackNormal);

        Vec3_Scale(&up, 5.0f);

        Vec3_Add(&rayStart, &rayStart, &up);
        Vec3_Sub(&rayEnd, &rayEnd, &up);

        if (XAI_ColRayCast(pCycle->cycleNo, &rayStart, &rayEnd, &poi, &n2, 0xFFFF00FF)) {
            Vec3_Copy(&pBikeDetails->AdvancedSplineTrackNormal, &n2);
            Vec3_Copy(&pBikeDetails->AdvancedSplineTrackPos, &poi);
        }

        Vec3_Sub(&dir1, &pos2, &pos1);
        Vec3_Normalise(&dir1);
        Vec3_Sub(&dir2, pos3, pos4);
        Vec3_Normalise(&dir2);

        if (!Vec3_Eq(&n1, &n2)) {
            Vec3_Scale(&n1, Vec3_Dot(&n1, &dir2));
            Vec3_Sub(&dir2, &dir2, &n1);
            Vec3_Normalise(&dir2);
        }

        angle = Vec3_Dot(&dir1, &dir2);

        if (angle < 0.0f) {
            angle = -angle;
        }

        thrust = angle;
        if (pBikeDetails->jump.state == 0) {
            thrust = XAI_Brake(pCycle, pBikeDetails, angle);
        }

        XAI_Thrust(pCycle, thrust, 0);
    }
}

/*
================
XAI_CalcSteeringValue

Steers for the point on the spline: the more the further the bike's direction is from it
================
*/
void XAI_CalcSteeringValue(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sVec3 *bikepos, sVec3 *advancedSplinePos)
{
    sVec3 dir1 = { 0.0f, 0.0f, 1.0f };
    sVec3 dir2;
    sVec3 cross;
    f32 steerStyle;
    f32 angle;
    f32 sign = 1.0f;

    if ((XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_DEATHBOWL_OUT) || (XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_START)) {
        pBikeDetails->RiderStyle_Steer1 = gBIKE_RIDERSTYLE_NORMAL;
    }
    if (XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_DEATHBOWL_IN) {
        pBikeDetails->RiderStyle_Steer1 = gBIKE_RIDERSTYLE_CURBED;
    }

    steerStyle = pBikeDetails->RiderStyle_Steer1;

    if (XAINodeGetNumLinks(pBikeDetails->pTargetNode) >= 2) {
        steerStyle = pBikeDetails->RiderStyle_Steer2;
    }

    Vec3_MulMat(&dir1, &dir1, &pCycle->mat);

    Vec3_Sub(&dir2, bikepos, advancedSplinePos);
    Vec3_Normalise(&dir2);

    Vec3_Cross(&cross, &dir2, &pBikeDetails->track_normal);
    Vec3_Normalise(&cross);

    if (Vec3_Dot(&dir1, &cross) < 0.0f) {
        sign = -1.0f;
    }

    if (!Vec3_Eq(&pBikeDetails->track_normal, &pBikeDetails->AdvancedSplineTrackNormal)) {
        sVec3 n1;

        Vec3_Copy(&n1, &pBikeDetails->track_normal);

        Vec3_Scale(&n1, Vec3_Dot(&n1, &dir2));
        Vec3_Sub(&dir2, &dir2, &n1);
        Vec3_Normalise(&dir2);
    }

    angle = Vec3_Dot(&dir1, &dir2);

    if (angle < 0.0f) {
        angle = -angle;
    }
    angle = 1.0f - angle;

    angle *= steerStyle;

    XAI_Steer(pCycle, sign * angle);
}

f32 gXAI_MAX_ANGLE = 127.0f;
u8 gXAI_Testflag = 0;
f32 XAI_TestSwerveValue = 4.0f;
f32 gSPLINE_FRAC_SHIFT_STARTGRID = 30.0f;
u32 gSignChangeMax = 10;

/*
================
XAIGetLookAhead_t_Pos

Finds the point on the spline in front of the bike, over the fork into the next spline if need be, and steers for it
================
*/
void XAIGetLookAhead_t_Pos(sCycle *pCycle, u32 cycle, sAIBikeDetails *pBikeDetails, sVec3 *bikepos)
{
    sVec3 advancedSplinePos;
    sVec3 advancedSplinePos2;
    sVec3 bike2target;    // unused in the original as well
    f32 t;
    f32 splinefracShift;
    f32 aggression;

    if (gGameVar.gameState != GAME_STATE_RACE && gGameVar.gameState != GAME_STATE_ATTRACTMODE) {
        return;
    }
    if (gAIDEBUG_BreakPoint) {
        return;
    }

    if (!pCycle) {
        pCycle = CycleGetCycle(cycle);
    }

    if (!pBikeDetails->plannedRoute[2]) {
        XAIRoutePlan(pCycle->cycleNo);
    }

    if (XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_START) {
        pBikeDetails->SplineFracShift1 = gSPLINE_FRAC_SHIFT_STARTGRID;
        pBikeDetails->SplineFracShift2 = gSPLINE_FRAC_SHIFT_STARTGRID;
    } else {
        if (pCycle->physics.speed > 0.0f) {
            pBikeDetails->SplineFracShift1 = pCycle->physics.speed * gSPLINE_FRAC_SHIFT_NORMAL;
            pBikeDetails->SplineFracShift2 = pCycle->physics.speed * gSPLINE_FRAC_SHIFT_FORK;
        } else {
            pBikeDetails->SplineFracShift1 = gSPLINE_FRAC_SHIFT_NORMAL;
            pBikeDetails->SplineFracShift2 = gSPLINE_FRAC_SHIFT_FORK;
        }
    }

    aggression = XAI_GetAggression(pCycle->team);

    pBikeDetails->SplineFracShift1 += aggression;
    pBikeDetails->SplineFracShift2 += aggression;

    splinefracShift = pBikeDetails->SplineFracShift1;

    if (XAINodeGetNumLinks(pBikeDetails->pTargetNode) >= 2) {
        splinefracShift = pBikeDetails->SplineFracShift2;
    }

    t = SplineAdvancePos(pBikeDetails->pCurrSpline, &advancedSplinePos, pBikeDetails->splineFrac, splinefracShift);
    SplineAdvancePos(pBikeDetails->pCurrSpline, &advancedSplinePos2, t, 1.0f);

    XAI_CalcSideVectors(pCycle, &advancedSplinePos);

    XAI_BikeManeuver(pCycle, &advancedSplinePos);

    if (XAINodeGetNumLinks(pBikeDetails->pTargetNode) >= 2) {
        if (pBikeDetails->lookAhead.pSpline == pBikeDetails->pCurrSpline) {
            if (pBikeDetails->pSplineLastNode != pBikeDetails->pTargetNode && t >= pBikeDetails->splineFrac2) {
                sSpline *pSpline;
                sAINode *LastNode;
                sAINode *TargetNode;

                LastNode = pBikeDetails->pTargetNode;

                TargetNode = XAIGetNextTargetNode(cycle);

                pSpline = XAINodeGetCommonSpline(LastNode, TargetNode);

                if (pSpline) {
                    int knot1;
                    int knot2;
                    u32 numKnots;
                    f32 splineLength;

                    knot1 = XAIFindNearestSplineKnotToAINode(pSpline, LastNode);
                    knot2 = XAIFindNearestSplineKnotToAINode(pSpline, TargetNode);

                    numKnots = pSpline->numKnots;

                    splineLength = SplineGetLength(pSpline);

                    if (!(pSpline->flags & 1)) {
                        numKnots = pSpline->numKnots - 1;
                    }

                    SplineGetKnotLength(pSpline, knot1);    // the length isn't used

                    if (knot1 == 0) {
                        pBikeDetails->lookAhead.splineFrac1 = 0.0f;
                        pBikeDetails->lookAhead.splineFrac2 = knot2 * (splineLength / numKnots) / splineLength;
                    } else {
                        f32 dist1;
                        f32 dist2;

                        if (knot2 > knot1) {
                            dist1 = knot1 * (splineLength / numKnots);
                            dist2 = knot2 * (splineLength / numKnots);
                        } else {
                            f32 linkupDist;

                            linkupDist = SplineGetKnotLength(pSpline, knot1);
                            dist1 = splineLength - linkupDist;
                            dist2 = splineLength;
                        }

                        pBikeDetails->lookAhead.splineFrac1 = dist1 / splineLength;
                        pBikeDetails->lookAhead.splineFrac2 = dist2 / splineLength;
                    }
                }

                pBikeDetails->lookAhead.pSpline = pSpline;

                if (t > 1.0f) {
                    t -= 1.0f;
                }
            }
        } else {
            if (t >= pBikeDetails->splineFrac2) {
                f32 t1;
                f32 t2;
                f32 overshoot;

                t1 = t - pBikeDetails->splineFrac2;
                t2 = t - pBikeDetails->splineFrac;
                overshoot = t1 / t2 * splinefracShift;

                pBikeDetails->lookAhead.splineFrac = SplineAdvancePos(pBikeDetails->lookAhead.pSpline, &advancedSplinePos,
                        pBikeDetails->lookAhead.splineFrac2, overshoot);
                SplineAdvancePos(pBikeDetails->lookAhead.pSpline, &advancedSplinePos2, pBikeDetails->lookAhead.splineFrac2, overshoot + 1.0f);
            }
        }
    } else {
        pBikeDetails->lookAhead.pSpline = pBikeDetails->pCurrSpline;
    }

    if (pBikeDetails->AIFlags == 0) {
        XAI_CalcTrackDeviation(pCycle, pBikeDetails, &advancedSplinePos, &advancedSplinePos2);
    } else {
        XAI_Thrust(pCycle, 127.0f, 0);
    }

    XAI_CalcSteeringValue(pCycle, pBikeDetails, bikepos, &advancedSplinePos);

    Vec3_Copy(&pBikeDetails->pos, bikepos);

    if (gXAI_CYCLE_NUM > 8) {
        gXAI_CYCLE_NUM = 7;
    }

    if (gAIVar.dShowAIBikeInfo) {
        Vec3_Copy(&gAIDEBUG_LastNodePos[cycle], XAINodeGetPos(pBikeDetails->pLastNode));
        Vec3_Copy(&gAIDEBUG_TargetNodePos[cycle], XAINodeGetPos(pBikeDetails->pTargetNode));
        Vec3_Copy(&gAIDEBUG_BikePos[cycle], &pBikeDetails->pos);
        Vec3_Copy(&gAIDEBUG_AISplinePos[cycle], &pBikeDetails->lookAhead.pos);
        Vec3_Copy(&gAIDEBUG_AISplineLookAheadTargetPos[cycle], &advancedSplinePos);
    }
}

/*
================
XAISplineAdjustT

Finds the point of the spline next to the bike with Newton's method, beginning at oldT
================
*/
float XAISplineAdjustT(sSpline *pSpline, sVec3 *pBikePos, f32 oldT, sVec3 *pPosOnSpline)
{
    float errTolerance = 0.3f;
    sVec3 pos;
    sVec3 dir;
    sVec3 delta;
    sMat43 cp;
    float t;
    float dt;
    float dist;
    float splineT;
    int numSegs;
    int knotA;
    int knotB;
    int iterations;
    int direction;
    bool atEnd;
    f32 len;

    numSegs = pSpline->numKnots;
    if (!(pSpline->flags & 1)) {
        numSegs--;
    }

    splineT = oldT;

    if (splineT < 1.0f) {
        t = splineT * numSegs;
        knotA = t;
        t -= knotA;
        knotB = knotA + 1;

        if (knotB == pSpline->numKnots) {
            knotB = 0;
        }
    } else {
        if (pSpline->flags & 1) {
            knotA = pSpline->numKnots - 1;
            knotB = 0;
        } else {
            knotA = pSpline->numKnots - 2;
            knotB = pSpline->numKnots - 1;
        }
        t = 1.0f;
    }

    direction = 0;
    iterations = 0;

    while (1) {
        *(sVec3 *) &cp.Xx = pSpline->pKnot[knotA].pos;
        *(sVec3 *) &cp.Yx = pSpline->pKnot[knotA].out;
        *(sVec3 *) &cp.Zx = pSpline->pKnot[knotB].in;
        *(sVec3 *) &cp.Wx = pSpline->pKnot[knotB].pos;

        atEnd = false;

        for (;;) {
            iterations++;

            if (iterations >= 30) {
                t -= dt * 0.5f;

                splineT = (knotA + t) / numSegs;

                if (pPosOnSpline) {
                    *pPosOnSpline = pos;
                }
                return splineT;
            }

            BCGetVertex((sVec3 *) &cp, &pos, t);
            BCGetVertexVel((sVec3 *) &cp, &dir, t);

            len = Vec3_Norm(&dir);

            Vec3_Sub(&delta, pBikePos, &pos);

            dist = Vec3_Dot(&delta, &dir);

            if (Math_Fabs(dist) < errTolerance) {
                if (pPosOnSpline) {
                    *pPosOnSpline = pos;
                }

                splineT = (knotA + t) / numSegs;

                return splineT;
            }

            dt = dist / len;

            t += dt;

            if (t < 0.0f) {
                iterations--;

                if (atEnd) {
                    break;
                }

                t = 0.0f;
                atEnd = true;
            } else if (t > 1.0f) {
                iterations--;

                if (atEnd) {
                    break;
                }

                t = 1.0f;
                atEnd = true;
            }
        }

        if (t <= 0.0f) {
            if (knotA == 0 && !(pSpline->flags & 1)) {
                if (pPosOnSpline) {
                    *pPosOnSpline = pos;
                }
                return 0.0f;
            }

            if (direction > 0) {
                splineT = (float) knotA / numSegs;

                if (pPosOnSpline) {
                    *pPosOnSpline = pos;
                }
                return splineT;
            }

            direction = -1;
            t = 1.0f;

            knotA--;
            knotB--;

            if (knotA < 0) {
                knotA = pSpline->numKnots - 1;
            }
            if (knotB < 0) {
                knotB = pSpline->numKnots - 1;
            }
        } else {
            if (knotB == pSpline->numKnots - 1 && !(pSpline->flags & 1)) {
                if (pPosOnSpline) {
                    *pPosOnSpline = pos;
                }
                return 1.0f;
            }

            if (direction < 0) {
                splineT = (float) knotB / numSegs;

                if (pPosOnSpline) {
                    *pPosOnSpline = pos;
                }
                return splineT;
            }

            direction = 1;
            t = 0.0f;

            knotA++;
            if (knotA == pSpline->numKnots) {
                knotA = 0;
            }

            knotB++;
            if (knotB == pSpline->numKnots) {
                knotB = 0;
            }
        }
    }
}

/*
================
XAISplineGetUpVector

The track's normal at t, from those of the two knots beside it
================
*/
bool XAISplineGetUpVector(sSpline *pSpline, float t, sVec3 *pUPOut)
{
    sAISplineUpRes *pAISplineUpRes;
    int splineNo;
    int knotA;
    int knotB;
    sVec3 vecA;
    sVec3 vecB;
    float numSegs;

    numSegs = pSpline->numKnots - 1;
    if (pSpline->flags & 1) {
        numSegs += 1.0f;
        t -= floorf(t);
    }

    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0f) {
        t = 1.0f;
    }

    t *= numSegs;
    knotA = t;
    t -= knotA;
    knotB = knotA + 1;
    if (knotB == pSpline->numKnots) {
        knotB = 0;
    }

    for (splineNo = 0; splineNo < gNumberOfSplines; splineNo++) {
        if (pSpline == gSplineList[splineNo]) {
            break;
        }
    }

    pAISplineUpRes = gLevelVar.pLevelRes->pAISplineUpRes;

    Vec3_ScaleCopy(&vecA, &pAISplineUpRes->pSplineUpInfo[splineNo]->up[knotA], 1.0f - t);
    Vec3_ScaleCopy(&vecB, &pAISplineUpRes->pSplineUpInfo[splineNo]->up[knotB], t);
    Vec3_Add(pUPOut, &vecA, &vecB);
    Vec3_Norm(pUPOut);

    return true;
}

int gAB_counter = 0;
f32 gXAI_MIN_BIKE2SPLINE_DIST = 1.0f;

/*
================
XAI_GetNearest_tpos_New

Moves the bike's splineFrac to the point next to it, between the two nodes that it is on its way between
================
*/
void XAI_GetNearest_tpos_New(sAIBikeDetails *pBikeDetails, sSpline *pSpline, sVec3 *bikepos, u8 camera_distance_flag)
{
    sVec3 distVect;
    sVec3 splinePos;

    if (pBikeDetails->splineFrac < pBikeDetails->splineFrac1) {
        pBikeDetails->splineFrac = pBikeDetails->splineFrac1;
    }

    pBikeDetails->splineFrac = XAISplineAdjustT(pSpline, bikepos, pBikeDetails->splineFrac, &splinePos);

    if (pBikeDetails->splineFrac > pBikeDetails->splineFrac2) {
        pBikeDetails->splineFrac = pBikeDetails->splineFrac2;
    }

    if ((pBikeDetails->pCurrSpline->flags & 1) && pBikeDetails->splineFrac2 == 1.0f) {
        if (pBikeDetails->splineFrac < pBikeDetails->splineFrac1) {
            pBikeDetails->splineFrac += 1.0f;
        }
    } else {
        if (pBikeDetails->splineFrac < pBikeDetails->splineFrac1) {
            pBikeDetails->splineFrac = pBikeDetails->splineFrac1;
        }
    }

    pBikeDetails->splineFracLast = pBikeDetails->splineFrac;

    if (camera_distance_flag) {
        Vec3_Sub(&distVect, bikepos, &splinePos);

        pBikeDetails->spline2bike = Vec3_LenSquared(&distVect);
        if (pBikeDetails->spline2bike < gXAI_MIN_BIKE2SPLINE_DIST) {
            pBikeDetails->bikeFlags = BIKE_FLAG_SPLINE;
        }
    }
}

/*
================
XAI_GetNearest_tpos

The same by halves: drops the end of the piece of spline that is further from the bike, until the rest is short
================
*/
void XAI_GetNearest_tpos(sAIBikeDetails *pBikeDetails, sVec3 *bikepos, f32 start_t, f32 end_t, u8 camera_distance_flag)
{
    sVec3 pos1;
    sVec3 pos2;
    sVec3 pos3;
    sVec3 p1;    // unused in the original as well
    sVec3 p2;    // unused in the original as well
    sVec3 distVec;
    sVec3 v;
    f32 t2;
    f32 d1;
    f32 d2;
    f32 d3;

    if (start_t < end_t) {
        t2 = (end_t + start_t) / 2.0f;
    } else {
        t2 = start_t + (end_t + (1.0f - start_t)) / 2.0f;

        if (t2 >= 1.0f) {
            t2 -= 1.0f;
        }
    }

    gAB_counter++;

    SplineGetPos(pBikeDetails->pCurrSpline, &pos1, start_t);
    SplineGetPos(pBikeDetails->pCurrSpline, &pos2, t2);
    SplineGetPos(pBikeDetails->pCurrSpline, &pos3, end_t);

    Vec3_Sub(&distVec, bikepos, &pos1);
    d1 = Vec3_LenSquared(&distVec);

    Vec3_Sub(&distVec, bikepos, &pos2);
    d2 = Vec3_LenSquared(&distVec);

    Vec3_Sub(&distVec, bikepos, &pos3);
    d3 = Vec3_LenSquared(&distVec);

    if (d1 >= d2 && d1 >= d3) {
        Vec3_Sub(&v, &pos2, &pos3);
        start_t = t2;
    } else {
        Vec3_Sub(&v, &pos1, &pos2);
        end_t = t2;
    }

    if (Vec3_LenSquared(&v) < 1.0f || gAB_counter > 10) {
        sVec3 distVect;    // unused in the original as well
        sVec3 splinePos;

        pBikeDetails->splineFracLast = pBikeDetails->splineFrac;

        pBikeDetails->splineFrac = MIN(end_t, start_t);

        if (pBikeDetails->splineFrac < pBikeDetails->splineFracLast) {
            if (pBikeDetails->splineFracLast < start_t) {
                pBikeDetails->splineFrac = start_t;
            } else if (pBikeDetails->splineFracLast < end_t) {
                pBikeDetails->splineFrac = end_t;
            } else {
                pBikeDetails->splineFrac = pBikeDetails->splineFracLast;
            }
        }

        if (camera_distance_flag) {
            SplineGetPos(pBikeDetails->pCurrSpline, &splinePos, pBikeDetails->splineFrac);

            Vec3_Sub(&distVec, bikepos, &splinePos);

            pBikeDetails->spline2bike = Vec3_LenSquared(&distVec);
            if (pBikeDetails->spline2bike < gXAI_MIN_BIKE2SPLINE_DIST) {
                pBikeDetails->bikeFlags = BIKE_FLAG_SPLINE;
            }
        }

        gAB_counter = 0;
    } else {
        XAI_GetNearest_tpos(pBikeDetails, bikepos, start_t, end_t, camera_distance_flag);
    }
}

/*
================
XAI_GetNearest_tpos2

The same as XAI_GetNearest_tpos for any spline. splineFrac gets the result
================
*/
void XAI_GetNearest_tpos2(sSpline *pSpline, sVec3 *bikepos, f32 start_t, f32 end_t, f32 *splineFrac)
{
    sVec3 pos1;
    sVec3 pos2;
    sVec3 pos3;
    sVec3 p1;    // unused in the original as well
    sVec3 p2;    // unused in the original as well
    sVec3 distVec;
    sVec3 v;
    f32 t2;
    f32 d1;
    f32 d2;
    f32 d3;

    if (start_t < end_t) {
        t2 = (end_t + start_t) / 2.0f;
    } else {
        t2 = start_t + (end_t + (1.0f - start_t)) / 2.0f;

        if (t2 >= 1.0f) {
            t2 -= 1.0f;
        }
    }

    gAB_counter++;

    SplineGetPos(pSpline, &pos1, start_t);
    SplineGetPos(pSpline, &pos2, t2);
    SplineGetPos(pSpline, &pos3, end_t);

    Vec3_Sub(&distVec, bikepos, &pos1);
    d1 = Vec3_LenSquared(&distVec);

    Vec3_Sub(&distVec, bikepos, &pos2);
    d2 = Vec3_LenSquared(&distVec);

    Vec3_Sub(&distVec, bikepos, &pos3);
    d3 = Vec3_LenSquared(&distVec);

    if (d1 >= d2 && d1 >= d3) {
        Vec3_Sub(&v, &pos2, &pos3);
        start_t = t2;
    } else {
        Vec3_Sub(&v, &pos1, &pos2);
        end_t = t2;
    }

    if (Vec3_LenSquared(&v) < 1.0f || gAB_counter > 10) {
        *splineFrac = MIN(end_t, start_t);
    } else {
        XAI_GetNearest_tpos2(pSpline, bikepos, start_t, end_t, splineFrac);
    }
}

/*
================
XAIGetStartGrid_t_Pos

Finds a bike's place on the spline between the starting grid and the first node
================
*/
void XAIGetStartGrid_t_Pos(int cycle, sAIBikeDetails *pBikeDetails, sVec3 *bikepos, f32 start_t, f32 end_t)
{
    sVec3 bike2End;
    sVec3 start2End;
    f32 a;
    f32 b;
    f32 frac;

    frac = pBikeDetails->splineFrac2 - pBikeDetails->splineFrac1;

    Vec3_Sub(&bike2End, bikepos, XAINodeGetPos(pBikeDetails->pLastNode));
    Vec3_Sub(&start2End, XAINodeGetPos(pBikeDetails->pTargetNode), XAINodeGetPos(pBikeDetails->pLastNode));

    a = Vec3_Len(&bike2End);
    b = Vec3_Len(&start2End);

    if (a < b) {
        frac *= a / b;
        pBikeDetails->splineFrac = frac + start_t;
    } else {
        frac *= b / a;
        pBikeDetails->splineFrac = frac + start_t;
    }

    if (pBikeDetails->splineFrac > 1.0f) {
        pBikeDetails->splineFrac -= 1.0f;
    }

    pBikeDetails->bikeFlags = BIKE_FLAG_PHYSICS;

    XAIBike_CalcTrackNormal(pBikeDetails, bikepos);

    Vec3_Copy(&pBikeDetails->SplineTrackNormal, &pBikeDetails->track_normal);
    Vec3_Copy(&pBikeDetails->AdvancedSplineTrackNormal, &pBikeDetails->track_normal);

    XAIGetLookAhead_t_Pos(NULL, cycle, pBikeDetails, bikepos);

    if (cycle == gXAI_CYCLE_NUM) {
        Vec3_Copy(&gAIDEBUG_SplinePos[cycle], &pBikeDetails->lookAhead.pos);
    }
}

/*
================
XAI_InitDeadBike

Gives a bike that was destroyed on its spline to the physics. Says whether the bike is dead
================
*/
u8 XAI_InitDeadBike(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (pBikeDetails->bikeFlags == BIKE_FLAG_DEAD) {
        pCycle->physics.controlMode = PHYSICS_CONTROL_OFF;
        return 1;
    }

    if (pCycle->status.alive == CYCLE_DEAD) {
        sPhysics *pPhysics = &pCycle->physics;

        pCycle->physics.controlMode = PHYSICS_CONTROL_ON;
        pPhysics->basePos = pBikeDetails->pos;
        Mat33_IsUnit(&pBikeDetails->mat);    // the answer isn't used
        pPhysics->baseMat = pBikeDetails->mat;
        pPhysics->renderMat = pBikeDetails->mat;

        pPhysics->bFrontWheelContact = false;
        Vec3_Set(&pPhysics->frontWheelContactNorm, 0.0f, 0.0f, 0.0f);
        pPhysics->bFrontWheelContact = false;    // BUG: the front wheel twice; the rear wheel's stays
        Vec3_Set(&pPhysics->rearWheelContactNorm, 0.0f, 0.0f, 0.0f);

        pPhysics->trackColType = TRACK_ROAD;

        Vec3_Copy(&pBikeDetails->lastPos, &pBikeDetails->pos);
        Vec3_Sub(&pPhysics->baseVel, &pBikeDetails->pos, &pBikeDetails->lastPos);    // BUG: always 0, lastPos was set just now
        Vec3_Copy(&pPhysics->oldBasePos, &pBikeDetails->pos);
        pPhysics->speed = 0.0f;

        Vec3_MulMat(&pPhysics->frontWheelPos, &pPhysics->frontWheelOffset, &pPhysics->baseMat);
        Vec3_AddEq(&pPhysics->frontWheelPos, &pPhysics->basePos);
        Vec3_MulMat(&pPhysics->rearWheelPos, &pPhysics->rearWheelOffset, &pPhysics->baseMat);
        Vec3_AddEq(&pPhysics->rearWheelPos, &pPhysics->basePos);

        pBikeDetails->bikeFlags = BIKE_FLAG_DEAD;

        return 1;
    }

    return 0;
}

f32 gXAI_MIN_BIKE2CAMERA_DIST = 5000.0f;
f32 gXAI_MAX_BIKE2CAMERA_DIST = 40000.0f;

/*
================
XAI_CheckCamera2Cycle_InsideTargetDistance

Says whether an AI bike is near one of the cameras, and notes it for the replay
================
*/
u8 XAI_CheckCamera2Cycle_InsideTargetDistance(sCycle *pCycle, f32 targetDist)
{
    sVec3 v;
    f32 currentDist = FLT_MAX;
    f32 dist;
    int i;

    if (pCycle->cycleNo < gPlayerVar.numHumanPlayers) {
        return 0;
    }

    if (gGameVar.bIsReplay) {
        if (*gReplayVar.pBikeBitInnerCurr >> pCycle->cycleNo & 1) {
            return 0;
        } else {
            return 1;
        }
    }

    for (i = 0; i < 2; i++) {
        if (XG4CameraActive(i) == true) {
            Vec3_Sub(&v, &pCycle->pos, &gXG4CameraVar.XG4Camera[i].pos);

            dist = Vec3_LenSquared(&v);
            if (dist < currentDist) {
                currentDist = dist;
            }
        }
    }

    if (currentDist < targetDist) {
        gAIVar.bikePhysicsBitfieldInner &= ~(1 << pCycle->cycleNo);
        return 1;
    }

    gAIVar.bikePhysicsBitfieldInner |= 1 << pCycle->cycleNo;
    return 0;
}

/*
================
XAI_CheckCamera2Cycle_OutsideTargetDistance

Says whether an AI bike is far from one of the cameras, and notes it for the replay
================
*/
u8 XAI_CheckCamera2Cycle_OutsideTargetDistance(sCycle *pCycle, f32 targetDist)
{
    sVec3 v;
    f32 currentDist = 0.0f;
    f32 dist;
    int i;

    if (pCycle->cycleNo < gPlayerVar.numHumanPlayers) {
        return 0;
    }

    if (gGameVar.bIsReplay) {
        return *gReplayVar.pBikeBitOuterCurr >> pCycle->cycleNo & 1;
    }

    for (i = 0; i < 2; i++) {
        if (XG4CameraActive(i) == true) {
            Vec3_Sub(&v, &pCycle->pos, &gXG4CameraVar.XG4Camera[i].pos);

            dist = Vec3_LenSquared(&v);
            if (dist > currentDist) {
                currentDist = dist;
            }
        }
    }

    if (currentDist > targetDist) {
        gAIVar.bikePhysicsBitfieldOuter |= 1 << pCycle->cycleNo;
        return 1;
    }

    gAIVar.bikePhysicsBitfieldOuter &= ~(1 << pCycle->cycleNo);
    return 0;
}

/*
================
XAI_CheckFocusFlaggedNode

The same as XAI_CheckFocus for a fork whose branches run beside each other: compares them behind the flagged node
================
*/
void XAI_CheckFocusFlaggedNode(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sVec3 *bikepos)
{
    sAINode *pLastNode;
    sAINode *pLastNode2;
    sAINode *pNewLastNode = NULL;
    sAINode *pNewTargetNode = NULL;
    sAINode *pEddieTemp;
    sVec3 splinePos;
    sVec3 splineFrac2;    // unused in the original as well
    u32 i;
    u32 index;
    u32 node_count;
    f32 nearestSpline;
    f32 dist;

    node_count = 1;
    nearestSpline = FLT_MAX;

    for (i = 0; i < XAINodeGetNumLinks(pBikeDetails->pLastSplitNode); i++) {
        pEddieTemp = XAINodeGetLink(pBikeDetails->pLastSplitNode, i);

        if (XAINodeGetCommonSpline(pBikeDetails->pLastSplitNode, XAINodeGetLink(pEddieTemp, 0)) != pBikeDetails->pCurrSpline) {
            break;
        }
    }

    pEddieTemp = XAINodeGetLink(pBikeDetails->pLastSplitNode, i);
    pLastNode2 = XAINodeGetLink(pEddieTemp, 0);

    while (!(XAINodeGetFlags(pLastNode2) & AINODE_PARALLEL)) {
        pLastNode2 = XAINodeGetLink(pLastNode2, 0);
        node_count++;
    }

    index = 0;

    for (i = 0; i < XAINodeGetNumLinks(pBikeDetails->pLastSplitNode); i++) {
        sAINode *pTargetNode2;
        sSpline *pSpline;
        sVec3 distVec;
        f32 splineFrac;
        u32 j;

        pLastNode = XAINodeGetLink(pBikeDetails->pLastSplitNode, i);
        pLastNode2 = pLastNode;

        if (node_count > 0) {
            j = 0;
            do {
                pLastNode2 = XAINodeGetLink(pLastNode2, 0);
                j++;
            } while (j < node_count);
        }

        pTargetNode2 = XAINodeGetLink(pLastNode2, 0);

        pSpline = XAINodeGetCommonSpline(pLastNode2, pTargetNode2);

        if (pSpline) {
            f32 splineLength;
            f32 splineFrac1;
            f32 splineFrac2;
            u32 numKnots;
            int knot1;
            int knot2;

            numKnots = pSpline->numKnots;

            knot1 = XAIFindNearestSplineKnotToAINode(pSpline, pLastNode2);
            knot2 = XAIFindNearestSplineKnotToAINode(pSpline, pTargetNode2);

            SplineGetKnotLength(pSpline, knot1);    // the length isn't used

            splineLength = SplineGetLength(pSpline);

            if (!(pSpline->flags & 1)) {
                numKnots = pSpline->numKnots - 1;
            }

            if (knot1 == 0) {
                splineFrac1 = 0.0f;
                splineFrac2 = knot2 * (splineLength / numKnots) / splineLength;
            } else {
                f32 dist1;
                f32 dist2;

                if (knot2 > knot1) {
                    dist1 = knot1 * (splineLength / numKnots);
                    dist2 = knot2 * (splineLength / numKnots);
                } else {
                    f32 linkupDist;

                    linkupDist = SplineGetKnotLength(pSpline, knot1);
                    dist1 = splineLength - linkupDist;
                    dist2 = splineLength;
                }

                splineFrac1 = dist1 / splineLength;
                splineFrac2 = dist2 / splineLength;
            }

            splineFrac = XAISplineAdjustT(pSpline, bikepos, splineFrac1, NULL);

            if (splineFrac > splineFrac2) {
                splineFrac = splineFrac2;
            }
            if (splineFrac < splineFrac1) {
                splineFrac = splineFrac1;
            }

            SplineGetPos(pSpline, &splinePos, splineFrac);

            Vec3_Sub(&distVec, bikepos, &splinePos);

            dist = Vec3_LenSquared(&distVec);
            if (dist < nearestSpline) {
                nearestSpline = dist;
                index = i;

                pNewLastNode = pLastNode2;
                pNewTargetNode = pTargetNode2;
            }
        }
    }

    pLastNode = XAINodeGetLink(pBikeDetails->pLastSplitNode, index);

    if (pLastNode != pBikeDetails->pLastNode) {
        sSpline *pSpline;

        pBikeDetails->pLastNode = pNewLastNode;
        pBikeDetails->pTargetNode = pNewTargetNode;

        XAIRoutePlan(pCycle->cycleNo);

        pSpline = XAINodeGetCommonSplineInfo(pBikeDetails->pLastNode, pBikeDetails->pTargetNode, pBikeDetails);

        pBikeDetails->pCurrSpline = pSpline;

        pBikeDetails->splineFrac = XAISplineAdjustT(pSpline, bikepos, pBikeDetails->splineFrac1, NULL);

        if (pBikeDetails->splineFrac > pBikeDetails->splineFrac2) {
            pBikeDetails->splineFrac = pBikeDetails->splineFrac2;
        }
        if (pBikeDetails->splineFrac < pBikeDetails->splineFrac1) {
            pBikeDetails->splineFrac = pBikeDetails->splineFrac1;
        }

        pBikeDetails->lookAhead.splineFrac = pBikeDetails->splineFrac;

        XAI_GetNearest_tpos_New(pBikeDetails, pSpline, bikepos, 0);
    }

    pBikeDetails->pLastSplitNode = NULL;
}

/*
================
XAI_CheckFocus

Behind a fork: finds the branch whose spline is next to the bike, and puts the bike on it if it isn't the one that was planned
================
*/
void XAI_CheckFocus(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sVec3 *bikepos)
{
    sAINode *pEddieTemp;
    sAINode *pNewLastNode;

    if (!pBikeDetails->pLastSplitNode) {
        return;
    }

    if (pBikeDetails->pLastSplitNode != pBikeDetails->pLastNode && (XAINodeGetFlags(pBikeDetails->pLastNode) & AINODE_PARALLEL)) {
        XAI_CheckFocusFlaggedNode(pCycle, pBikeDetails, bikepos);
        return;
    }

    if (pBikeDetails->pLastSplitNode != pBikeDetails->pLastNode && !(XAINodeGetFlags(pBikeDetails->pLastSplitNode) & AINODE_PARALLEL)) {
        sVec3 splinePos;
        sVec3 splineFrac2;    // unused in the original as well
        u32 i;
        u32 index;
        f32 nearestSpline;
        f32 dist;

        nearestSpline = FLT_MAX;
        index = 0;

        for (i = 0; i < XAINodeGetNumLinks(pBikeDetails->pLastSplitNode); i++) {
            sAINode *pLastNode2;
            sAINode *pTargetNode2;
            sSpline *pSpline;
            sVec3 distVec;
            f32 splineFrac;

            pLastNode2 = pBikeDetails->pLastSplitNode;
            pTargetNode2 = XAINodeGetLink(XAINodeGetLink(pBikeDetails->pLastSplitNode, i), 0);

            pSpline = XAINodeGetCommonSpline(pLastNode2, pTargetNode2);

            if (pSpline) {
                f32 splineLength;
                f32 splineFrac1;
                f32 splineFrac2;
                u32 numKnots;
                int knot1;
                int knot2;

                numKnots = pSpline->numKnots;

                knot1 = XAIFindNearestSplineKnotToAINode(pSpline, pLastNode2);
                knot2 = XAIFindNearestSplineKnotToAINode(pSpline, pTargetNode2);

                SplineGetKnotLength(pSpline, knot1);    // the length isn't used

                splineLength = SplineGetLength(pSpline);

                if (!(pSpline->flags & 1)) {
                    numKnots = pSpline->numKnots - 1;
                }

                if (knot1 == 0) {
                    splineFrac1 = 0.0f;
                    splineFrac2 = knot2 * (splineLength / numKnots) / splineLength;
                } else {
                    f32 dist1;
                    f32 dist2;

                    if (knot2 > knot1) {
                        dist1 = knot1 * (splineLength / numKnots);
                        dist2 = knot2 * (splineLength / numKnots);
                    } else {
                        f32 linkupDist;

                        linkupDist = SplineGetKnotLength(pSpline, knot1);
                        dist1 = splineLength - linkupDist;
                        dist2 = splineLength;
                    }

                    splineFrac1 = dist1 / splineLength;
                    splineFrac2 = dist2 / splineLength;
                }

                splineFrac = XAISplineAdjustT(pSpline, bikepos, splineFrac1, NULL);

                if (splineFrac > splineFrac2) {
                    splineFrac = splineFrac2;
                }
                if (splineFrac < splineFrac1) {
                    splineFrac = splineFrac1;
                }

                SplineGetPos(pSpline, &splinePos, splineFrac);

                Vec3_Sub(&distVec, bikepos, &splinePos);

                dist = Vec3_LenSquared(&distVec);
                if (dist < nearestSpline) {
                    nearestSpline = dist;
                    index = i;
                }
            }
        }

        pNewLastNode = XAINodeGetLink(pBikeDetails->pLastSplitNode, index);
        pEddieTemp = pBikeDetails->pLastNode;

        if (pNewLastNode != pEddieTemp) {
            sSpline *pSpline;

            pBikeDetails->pLastNode = pNewLastNode;
            pBikeDetails->pTargetNode = XAINodeGetLink(pBikeDetails->pLastNode, 0);

            XAIRoutePlan(pCycle->cycleNo);

            pSpline = XAINodeGetCommonSplineInfo(pBikeDetails->pLastNode, pBikeDetails->pTargetNode, pBikeDetails);

            pBikeDetails->pCurrSpline = pSpline;

            pBikeDetails->splineFrac = XAISplineAdjustT(pSpline, bikepos, pBikeDetails->splineFrac1, NULL);

            if (pBikeDetails->splineFrac > pBikeDetails->splineFrac2) {
                pBikeDetails->splineFrac = pBikeDetails->splineFrac2;
            }
            if (pBikeDetails->splineFrac < pBikeDetails->splineFrac1) {
                pBikeDetails->splineFrac = pBikeDetails->splineFrac1;
            }

            pBikeDetails->lookAhead.splineFrac = pBikeDetails->splineFrac;

            XAI_GetNearest_tpos_New(pBikeDetails, pSpline, bikepos, 0);
        }

        pBikeDetails->pLastSplitNode = NULL;
    }
}

/*
================
XAI_TraverseTrackInfo

Makes room for a new entry in front
================
*/
void XAI_TraverseTrackInfo(u32 team)
{
    u32 i = 9;

    do {
        gTeamStatus[team].trackInfo[i] = gTeamStatus[team].trackInfo[i - 1];
        i--;
    } while (i);
}

/*
================
XAI_InitialiseTrackInfo

Notes for the bike's team the way that it takes now, with its place and speed
================
*/
void XAI_InitialiseTrackInfo(sCycle *pCycle, sAIBikeDetails *pBikeDetails)
{
    sTrackInfo *pInfo;

    XAI_TraverseTrackInfo(pCycle->team);

    pInfo = &gTeamStatus[pCycle->team].trackInfo[0];

    pInfo->pAINode = pBikeDetails->pLastNode;
    pInfo->misc->pMainSpline = pBikeDetails->pCurrSpline;
    pInfo->misc->racePos = pBikeDetails->racePos;
    pInfo->misc->speed = pCycle->physics.speed;
}

/*
================
XAI_UpdateTrackInfoEvent

Notes for the bike's team whether the way it took gained it a place
================
*/
void XAI_UpdateTrackInfoEvent(sCycle *pCycle, sAIBikeDetails *pBikeDetails, u32 event)
{
    sTrackInfo *pInfo;
    u32 i;

    if (event == 0) {
        for (i = 0; i < 10; i++) {
            pInfo = &gTeamStatus[pCycle->team].trackInfo[i];

            if (pBikeDetails->pCurrSpline == pInfo->misc->pMainSpline) {
                if (pBikeDetails->racePos > pInfo->misc->racePos) {
                    pInfo->infoType = TRACKINFO_SHORTCUT;
                } else if (pBikeDetails->racePos < pInfo->misc->racePos) {
                    pInfo->infoType = TRACKINFO_NOTSHORTCUT;
                }
            }
        }
    }
}

/*
================
XAI_CheckCurrentTrackInfo

At a fork: takes the way that the team knows as a short cut
================
*/
u8 XAI_CheckCurrentTrackInfo(sCycle *pCycle, sAIBikeDetails *pBikeDetails)
{
    u32 i;
    u32 link;
    sTrackInfo *pInfo;

    for (i = 0; i < 10; i++) {
        for (link = 0; link < XAINodeGetNumLinks(pBikeDetails->pLastNode); link++) {
            pInfo = &gTeamStatus[pCycle->team].trackInfo[i];

            if (pInfo->pAINode == XAINodeGetLink(pBikeDetails->pLastNode, link)) {
                if (pInfo->infoType == TRACKINFO_SHORTCUT) {
                    if (pInfo->pAINode != pBikeDetails->pTargetNode) {
                        pBikeDetails->pTargetNode = pInfo->pAINode;

                        XAIRoutePlan(pCycle->cycleNo);
                    }
                }
                return 1;
            }
        }
    }

    XAI_InitialiseTrackInfo(pCycle, pBikeDetails);

    return 0;
}

u32 gDeathBowl = 1;
u32 gDeathBowlLoop = 1;

/*
================
XAI_DeathBowlInit

Notes the node where the death bowl begins, to go round in it from there
================
*/
u8 XAI_DeathBowlInit(sCycle *pCycle, sAIBikeDetails *pBikeDetails)
{
    if (gDeathBowlLoop) {
        if (!pBikeDetails->pDBStartNode) {
            if (XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_DEATHBOWL_IN) {
                pBikeDetails->pDBStartNode = pBikeDetails->pTargetNode;

                pBikeDetails->plannedRoute[1] = NULL;
                pBikeDetails->plannedRoute[2] = NULL;
                pBikeDetails->plannedRoute[3] = NULL;

                gDeathBowlActive = 1;
            }
        }
    } else {
        if (pBikeDetails->pDBStartNode) {
            pBikeDetails->pDBStartNode = NULL;

            pBikeDetails->plannedRoute[1] = NULL;
            pBikeDetails->plannedRoute[2] = NULL;
            pBikeDetails->plannedRoute[3] = NULL;

            gDeathBowlActive = 0;
        }
    }

    return gDeathBowl;
}

/*
================
XAI_DehgffgfgathBowlLoop

At the end of the death bowl: back to where it begins
================
*/
void XAI_DehgffgfgathBowlLoop(sAIBikeDetails *pBikeDetails, u8 *db)
{
    if (!*db) {
        if (gDeathBowlLoop) {
            if (XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_DEATHBOWL_OUT) {
                pBikeDetails->pTargetNode = XAINodeGetLink(pBikeDetails->pDBStartNode, 1);
                pBikeDetails->pLastNode = pBikeDetails->pDBStartNode;

                pBikeDetails->plannedRoute[1] = NULL;
                pBikeDetails->plannedRoute[2] = NULL;
                pBikeDetails->plannedRoute[3] = NULL;

                *db = 1;
            }
        }
    }
}

/*
================
XAI_DeathBowlExit

Empty in this release
================
*/
void XAI_DeathBowlExit(sAIBikeDetails *pBikeDetails, u8 *db)
{
}

f32 gXAI_FOCUS_TIMER = 50.0f;
u32 gUpdateNearest_t_pos_Counter = 8;
f32 gSplineFraction = 2.0f;
sSpline *gSplineAddress = NULL;

/*
================
XAIGet_t_Pos

Finds the bike's place on its spline, goes on to the next spline at the node, and lets an AI bike steer
================
*/
void XAIGet_t_Pos(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sVec3 *bikepos)
{
    u8 camera_distance_flag;

    if (pCycle->physics.controlMode == PHYSICS_CONTROL_OFF) {
        return;
    }

    camera_distance_flag = XAI_CheckCamera2Cycle_OutsideTargetDistance(pCycle, gXAI_MAX_BIKE2CAMERA_DIST) != 0;

    XAI_GetNearest_tpos_New(pBikeDetails, pBikeDetails->pCurrSpline, bikepos, camera_distance_flag);

    XAI_CheckFocus(pCycle, pBikeDetails, bikepos);

    if (pBikeDetails->splineFrac >= pBikeDetails->splineFrac2) {
        sSpline *pSpline;

        pBikeDetails->pLastNode = pBikeDetails->pTargetNode;

        pBikeDetails->pTargetNode = XAIGetNextTargetNode(pCycle->cycleNo);

        if (XAINodeGetNumLinks(pBikeDetails->pLastNode) >= 2) {
            pBikeDetails->pLastSplitNode = pBikeDetails->pLastNode;
        }

        XAIRouteTraverse(pCycle->cycleNo);

        pSpline = XAINodeGetCommonSplineInfo(pBikeDetails->pLastNode, pBikeDetails->pTargetNode, pBikeDetails);

        pBikeDetails->pCurrSpline = pSpline;

        if (pBikeDetails->splineFrac > 1.0f) {
            pBikeDetails->splineFrac -= 1.0f;
        }

        if (pSpline != pBikeDetails->pLastSpline) {
            pBikeDetails->splineFrac = pBikeDetails->splineFrac1;

            SplineGetPos(pSpline, &pBikeDetails->lookAhead.pos, pBikeDetails->splineFrac1);

            pBikeDetails->pLastSpline = pSpline;
        }

        XAI_Spread(pCycle->cycleNo);

        XAINodeHandle(pCycle->cycleNo, pBikeDetails->pLastNode);
    } else {
        SplineGetPos(pBikeDetails->pCurrSpline, &pBikeDetails->lookAhead.pos, pBikeDetails->splineFrac);
    }

    XAI_PlayerJumpCheck(pCycle);

    XAIBike_CalcTrackNormal(pBikeDetails, bikepos);

    if (pCycle->pPlayer->playerType != PLAYER_HUMAN) {
        XAIGetLookAhead_t_Pos(pCycle, pCycle->cycleNo, pBikeDetails, bikepos);

        if (pCycle->cycleNo == gXAI_CYCLE_NUM) {
            Vec3_Copy(&gAIDEBUG_SplinePos[pCycle->cycleNo], &pBikeDetails->lookAhead.pos);
        }

        if (camera_distance_flag && (pBikeDetails->bikeFlags & BIKE_FLAG_SPLINE)) {
            Vec3_Copy(&pBikeDetails->pos, &pCycle->pos);
            Vec3_Sub(&pBikeDetails->lastPos, &pBikeDetails->pos, &pCycle->physics.baseVel);
            pBikeDetails->currentSpeed = pCycle->physics.speed;
        }
    }
}

/*
================
XAIGetGridMat

The direction of a place on the starting grid
================
*/
void XAIGetGridMat(int gridPos, sMat33 *pMat)
{
    sStartPos *pStartPos;
    sStartPosEntry *pStartPosEntry;

    pStartPos = gLevelVar.pLevelRes->pStartPos;

    if (pStartPos) {
        pStartPosEntry = &pStartPos->Entrys[0];

        Mat33_SetRotXYZFloat(pMat, pStartPosEntry[gridPos].rot.x, pStartPosEntry[gridPos].rot.y + 3.1415926f, pStartPosEntry[gridPos].rot.z);
    } else {
        *pMat = gAIVar.matI;
    }
}

/*
================
XAIBikeSplineRecalc

Finds the spline between the bike's two nodes, and where on it they are
================
*/
void XAIBikeSplineRecalc(int cycle, bool bLookAhead, bool GetCommonSpline)
{
    sAIBikeDetails *pBikeDetails;

    pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];
    {
        f32 frac1;
        f32 frac2;
        sAINode *pLastNode;
        sAINode *pTargetNode;
        sSpline *pSpline;

        // BUG: with bLookAhead the nodes have no value. No caller asks for it
        if (!bLookAhead) {
            pLastNode = pBikeDetails->pLastNode;
            pTargetNode = pBikeDetails->pTargetNode;
        }

        if (GetCommonSpline) {
            pSpline = XAINodeGetCommonSplineInfo(pLastNode, pTargetNode, pBikeDetails);
            pBikeDetails->pCurrSpline = pSpline;
        } else {
            pSpline = pBikeDetails->pCurrSpline;
        }

        if (pSpline != pBikeDetails->pLastSpline) {
            XAIGetSplineFractions(pSpline, pBikeDetails, &frac1, &frac2);
            pBikeDetails->pLastSpline = pSpline;
        }
    }
}

u16 gXAI_RANDOM_MINRANGE = 100;
u16 gXAI_RANDOM_MAXRANGE = 600;
f32 CYCLE_GLOBAL_SPEED_SCALER = 0.7f;
f32 gXAI_GROUP_0 = 0.8f;
f32 gXAI_GROUP_1 = 0.8f;
f32 gXAI_GROUP_2 = 0.8f;
f32 gXAI_GROUP_3 = 0.8f;
f32 gXAI_GROUP_4 = 0.8f;
f32 gXAI_GROUP_5 = 0.8f;

/*
================
XAISetBikeStartData

Puts a bike on the starting grid. The speed it aims for depends on its number
================
*/
void XAISetBikeStartData(int cycle)
{
    sAIBikeDetails *pBikeDetails;
    sVec3 *pPos;

    pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    pPos = XAIGetGridPos(cycle);

    if (pPos) {
        RandomGetRange2(900, 1000);    // the answer isn't used

        gAIVar.raceAIBikeDetails[cycle].currentSpeed = 0.0f;

        Vec3_Copy(&pBikeDetails->pos, pPos);
        Mat33_SetIdentity(&pBikeDetails->mat);
        Vec3_Copy(&pBikeDetails->lastPos, pPos);

        XAIBikeSplineRecalc(cycle, false, true);

        XAIBikeSpeedToSplineFrac(pBikeDetails);

        pBikeDetails->splineFrac = pBikeDetails->splineFrac1;

        pBikeDetails->lookAhead.pSpline = pBikeDetails->pCurrSpline;
        pBikeDetails->pSplineLastNode = pBikeDetails->pLastNode;
        pBikeDetails->pSplineTargetNode = pBikeDetails->pTargetNode;

        pBikeDetails->SplineFracShift1 = gSPLINE_FRAC_SHIFT_NORMAL;
        pBikeDetails->SplineFracShift2 = gSPLINE_FRAC_SHIFT_FORK;
        pBikeDetails->RiderStyle_Steer1 = gBIKE_RIDERSTYLE_NORMAL;
        pBikeDetails->RiderStyle_Steer2 = gBIKE_RIDERSTYLE_FORK;

        pBikeDetails->ILT_Modifier = 1.0f;

        pBikeDetails->jump.state = 0;

        pBikeDetails->AIFlags |= AI_FLAG_SPREAD;

        XAI_Spread(cycle);

        pBikeDetails->onStartGrid = 1;

        XAIGetStartGrid_t_Pos(cycle, pBikeDetails, &pBikeDetails->pos, pBikeDetails->splineFrac1, pBikeDetails->splineFrac2);

        pBikeDetails->AILoseControl = 0;
    }

    gAIDEBUG_BikeColour[gXAI_CYCLE_NUM] = RandomGetRange2(0, 255) | (RandomGetRange2(0, 255) << 8) | (RandomGetRange2(0, 255) << 16) | 0xFF000000;

    if (gGameVar.raceInfo.numTotalPlayers == 8) {
        switch (cycle) {
        case 0:
            pBikeDetails->targetSpeed = gXAI_GROUP_0;
            pBikeDetails->ILT_Modifier = 1.0f;
            break;
        case 1:
            pBikeDetails->targetSpeed = gXAI_GROUP_0;
            pBikeDetails->ILT_Modifier = 1.0f;
            break;
        case 2:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.02f;
            pBikeDetails->ILT_Modifier = 1.5f;
            break;
        case 3:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.015f;
            pBikeDetails->ILT_Modifier = 1.5f;
            break;
        case 4:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.01f;
            pBikeDetails->ILT_Modifier = 1.5f;
            break;
        case 5:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.02f;
            pBikeDetails->ILT_Modifier = 2.5f;
            break;
        case 6:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.015f;
            pBikeDetails->ILT_Modifier = 2.5f;
            break;
        case 7:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.01f;
            pBikeDetails->ILT_Modifier = 2.5f;
            break;
        }
    } else {
        switch (cycle) {
        case 0:
            pBikeDetails->targetSpeed = gXAI_GROUP_0;
            pBikeDetails->ILT_Modifier = 1.0f;
            break;
        case 1:
            pBikeDetails->targetSpeed = gXAI_GROUP_0;
            pBikeDetails->ILT_Modifier = 1.0f;
            break;
        case 2:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.02f;
            pBikeDetails->ILT_Modifier = 1.0f;
            break;
        case 3:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.015f;
            pBikeDetails->ILT_Modifier = 1.0f;
            break;
        case 4:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.01f;
            pBikeDetails->ILT_Modifier = 1.5f;
            break;
        case 5:
            pBikeDetails->targetSpeed = gXAI_GROUP_0;
            pBikeDetails->ILT_Modifier = 1.5f;
            break;
        case 6:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.025f;
            pBikeDetails->ILT_Modifier = 1.5f;
            break;
        case 7:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.02f;
            pBikeDetails->ILT_Modifier = 1.5f;
            break;
        case 8:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.01f;
            pBikeDetails->ILT_Modifier = 2.5f;
            break;
        case 9:
            pBikeDetails->targetSpeed = gXAI_GROUP_0;
            pBikeDetails->ILT_Modifier = 2.5f;
            break;
        case 10:
            pBikeDetails->targetSpeed = gXAI_GROUP_0 - 0.01f;
            pBikeDetails->ILT_Modifier = 2.5f;
            break;
        case 11:
            pBikeDetails->targetSpeed = gXAI_GROUP_0;
            pBikeDetails->ILT_Modifier = 2.5f;
            break;
        }
    }

    pBikeDetails->lookAhead.distance = 0.0f;
}

/*
================
XAIClearBikeDetail

Clears a bike's data and puts it between the end and the start of the track
================
*/
void XAIClearBikeDetail(sAIBikeDetails *pBikeDetails, int cycle)
{
    memset(pBikeDetails, 0, sizeof(*pBikeDetails));

    pBikeDetails->pLastNode = gAIVar.pEndNode;
    pBikeDetails->pTargetNode = gAIVar.pStartNode;

    pBikeDetails->targetSpeed = 0.6f;
    pBikeDetails->currentSpeed = 0.0f;
}

/*
================
XAIFindNearestSplineKnotToAINode

The number of the spline's knot that is nearest to a node
================
*/
s16 XAIFindNearestSplineKnotToAINode(sSpline *pSpline, sAINode *pNode)
{
    int i;
    f32 distance = FLT_MAX;
    s16 foundKnot = -1;

    for (i = 0; i < pSpline->numKnots; i++) {
        sVec3 posToKnotVec;
        f32 vecLenSq;

        Vec3_Sub(&posToKnotVec, &pSpline->pKnot[i].pos, XAINodeGetPos(pNode));

        vecLenSq = Vec3_LenSquared(&posToKnotVec);
        if (vecLenSq < distance) {
            distance = vecLenSq;
            foundKnot = i;
        }
    }

    return foundKnot;
}

/*
================
XAINodeGetCommonSpline

The spline that goes from one node to the other: the one that both have in their lists
================
*/
sSpline *XAINodeGetCommonSpline(sAINode *pNode1, sAINode *pNode2)
{
    sSpline *pSpline = NULL;
    int node1index = 0;
    int node2index = 0;
    sSpline **ppSplineList1;
    sSpline **ppSplineList2;
    bool bFound;

    bFound = false;

    ppSplineList1 = XAINodeGetSplineList(pNode1);
    ppSplineList2 = XAINodeGetSplineList(pNode2);

    while (ppSplineList1[node1index]) {
        node2index = 0;
        while (ppSplineList2[node2index]) {
            if (ppSplineList1[node1index] == ppSplineList2[node2index]) {
                pSpline = ppSplineList1[node1index];
                bFound = true;
                break;
            }
            node2index++;
        }
        if (bFound) {
            break;
        }
        node1index++;
    }

    return pSpline;
}

/*
================
XAINodeGetCommonSplineInfo

The same, and works out where on the spline the two nodes are
================
*/
sSpline *XAINodeGetCommonSplineInfo(sAINode *pNode1, sAINode *pNode2, sAIBikeDetails *pBikeDetails)
{
    sSpline *pSpline;

    pSpline = XAINodeGetCommonSpline(pNode1, pNode2);

    if (pSpline) {
        int knot1;
        int knot2;
        u32 numKnots;

        numKnots = pSpline->numKnots;
        if (!(pSpline->flags & 1)) {
            numKnots--;
        }

        pBikeDetails->LastKnotIndex = knot1 = XAIFindNearestSplineKnotToAINode(pSpline, pNode1);
        pBikeDetails->TargetKnotIndex = knot2 = XAIFindNearestSplineKnotToAINode(pSpline, pNode2);

        pBikeDetails->node2nodeDistance = SplineGetKnotLength(pSpline, knot1);

        pBikeDetails->splineLength = SplineGetLength(pSpline);

        if (knot1 == 0) {
            pBikeDetails->splineFrac1 = 0.0f;
            pBikeDetails->splineFrac2 = knot2 * (pBikeDetails->splineLength / numKnots) / pBikeDetails->splineLength;
        } else {
            f32 dist1;
            f32 dist2;

            if (knot2 > knot1) {
                dist1 = knot1 * (pBikeDetails->splineLength / numKnots);
                dist2 = knot2 * (pBikeDetails->splineLength / numKnots);
            } else {
                SplineGetKnotLength(pSpline, knot1);    // the length isn't used

                dist1 = knot1 * (pBikeDetails->splineLength / numKnots);
                dist2 = pBikeDetails->splineLength;
            }

            pBikeDetails->splineFrac1 = dist1 / pBikeDetails->splineLength;
            pBikeDetails->splineFrac2 = dist2 / pBikeDetails->splineLength;
        }
    }

    return pSpline;
}

/*
================
XAIGetSplineFractions

Where on the spline the last node and the next one are
================
*/
void XAIGetSplineFractions(sSpline *pSpline, sAIBikeDetails *pBikeDetails, f32 *pFrac1, f32 *pFrac2)
{
    f32 splineLength;
    int i;
    f32 firstKnot = 0.0f;
    f32 secondKnot;
    sAINode *pNode1;

    pNode1 = pBikeDetails->pLastNode;

    splineLength = SplineGetLength(pSpline);

    for (i = 0; i < pSpline->numKnots; i++) {
        sSplineKnot *pKnot;

        pKnot = &pSpline->pKnot[i];

        if (Vec3_AlmostEq(XAINodeGetPos(pNode1), &pKnot->pos, 0.9f)) {
            *pFrac1 = firstKnot / splineLength;

            secondKnot = firstKnot + pBikeDetails->node2nodeDistance;
            *pFrac2 = secondKnot / splineLength;
            break;
        } else {
            firstKnot += SplineGetKnotLength(pSpline, i);
        }
    }
}

/*
================
XAIGetNextTargetNode

The node after the one that the bike is on its way to
================
*/
sAINode *XAIGetNextTargetNode(int cycle)
{
    sAIBikeDetails *pBikeDetails;

    pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    if (!pBikeDetails->plannedRoute[2]) {
        XAIRoutePlan(cycle);
    }

    return pBikeDetails->plannedRoute[1];
}

/*
================
XAIBikeSpeedToSplineFrac

Moves a bike on along the spline by its speed, or if it hasn't moved yet by a little that depends on its number
================
*/
void XAIBikeSpeedToSplineFrac(sAIBikeDetails *pBikeDetails)
{
    sVec3 tempVec;
    f32 dist;

    Vec3_Sub(&tempVec, &pBikeDetails->lastPos, &pBikeDetails->pos);
    dist = Vec3_Len(&tempVec);

    if (dist > 0.0f) {
        f32 lastFrac;

        lastFrac = pBikeDetails->splineFrac;

        if (lastFrac <= 0.0f) {
            lastFrac = 0.001f;
        }
        pBikeDetails->splineFrac += lastFrac * pBikeDetails->targetSpeed / dist;
    } else {
        switch (pBikeDetails->cycleNo) {
        case 0:
        case 1:
        case 2:
        case 3:
            pBikeDetails->splineFrac += 0.001f;
            break;
        case 4:
        case 5:
        case 6:
        case 7:
            pBikeDetails->splineFrac += 0.003f;
            break;
        case 8:
        case 9:
        case 10:
        case 11:
            pBikeDetails->splineFrac += 0.006f;
            break;
        }
    }

    if (pBikeDetails->splineFrac < 0.001f) {
        pBikeDetails->splineFrac += 0.001f;
    }
}

u32 show = 0;

/*
================
XAI_Debug_PS2DrawCube

show picks the sides: 0 is all of them, 1 the front and the back, 2 to 5 one of the others
================
*/
void XAI_Debug_PS2DrawCube(sVec3 *pSplinePos, s32 color, f32 size, u8 flag)
{
    if (show == 0 || show == 1) {
        sVec3 v[4] = { { -size, -size, size }, { -size, size, size }, { size, -size, size }, { size, size, size } };

        Vec3_Add(&v[0], &v[0], pSplinePos);
        Vec3_Add(&v[1], &v[1], pSplinePos);
        Vec3_Add(&v[2], &v[2], pSplinePos);
        Vec3_Add(&v[3], &v[3], pSplinePos);

        XAIDebug_PS2DrawStrip(v, color, flag);
    }

    if (show == 0 || show == 1) {
        sVec3 v[4] = { { -size, -size, -size }, { -size, size, -size }, { size, -size, -size }, { size, size, -size } };

        Vec3_Add(&v[0], &v[0], pSplinePos);
        Vec3_Add(&v[1], &v[1], pSplinePos);
        Vec3_Add(&v[2], &v[2], pSplinePos);
        Vec3_Add(&v[3], &v[3], pSplinePos);

        XAIDebug_PS2DrawStrip(v, color, flag);
    }

    if (show == 0 || show == 2) {
        sVec3 v[4] = { { -size, -size, -size }, { -size, -size, size }, { size, -size, -size }, { size, -size, size } };

        Vec3_Add(&v[0], &v[0], pSplinePos);
        Vec3_Add(&v[1], &v[1], pSplinePos);
        Vec3_Add(&v[2], &v[2], pSplinePos);
        Vec3_Add(&v[3], &v[3], pSplinePos);

        XAIDebug_PS2DrawStrip(v, color, flag);
    }

    if (show == 0 || show == 3) {
        sVec3 v[4] = { { -size, size, -size }, { -size, size, size }, { size, size, -size }, { size, size, size } };

        Vec3_Add(&v[0], &v[0], pSplinePos);
        Vec3_Add(&v[1], &v[1], pSplinePos);
        Vec3_Add(&v[2], &v[2], pSplinePos);
        Vec3_Add(&v[3], &v[3], pSplinePos);

        XAIDebug_PS2DrawStrip(v, color, flag);
    }

    if (show == 0 || show == 4) {
        sVec3 v[4] = { { -size, -size, -size }, { -size, size, -size }, { -size, -size, size }, { -size, size, size } };

        Vec3_Add(&v[0], &v[0], pSplinePos);
        Vec3_Add(&v[1], &v[1], pSplinePos);
        Vec3_Add(&v[2], &v[2], pSplinePos);
        Vec3_Add(&v[3], &v[3], pSplinePos);

        XAIDebug_PS2DrawStrip(v, color, flag);
    }

    if (show == 0 || show == 5) {
        sVec3 v[4] = { { size, -size, -size }, { size, size, -size }, { size, -size, size }, { size, size, size } };

        Vec3_Add(&v[0], &v[0], pSplinePos);
        Vec3_Add(&v[1], &v[1], pSplinePos);
        Vec3_Add(&v[2], &v[2], pSplinePos);
        Vec3_Add(&v[3], &v[3], pSplinePos);

        XAIDebug_PS2DrawStrip(v, color, flag);
    }
}

/*
================
XAIBikeJustPassedNode

Moves the rider on to the next node once the bike has passed the target node on its spline
================
*/
void XAIBikeJustPassedNode(sCycle *pCycle, sAIBikeDetails *pBikeDetails, f32 *pSplineFrac)
{
    sSpline *pSpline = pBikeDetails->pCurrSpline;
    sVec3 *pos = &pBikeDetails->pos;
    f32 targetFraction;
    f32 numKnots = pSpline->numKnots;
    f32 splineFrac = pBikeDetails->splineFrac;
    u8 flag = 0;

    if (pBikeDetails->bikeFlags & BIKE_FLAG_PHYSICS) {
        pos = &pBikeDetails->lookAhead.pos;
    }

    if (pSpline->flags) {
        if (pBikeDetails->TargetKnotIndex < pBikeDetails->LastKnotIndex) {
            if (splineFrac < 1.0f / numKnots) {
                flag = 1;
            }
        } else {
            targetFraction = pBikeDetails->TargetKnotIndex / numKnots;
            if (splineFrac > targetFraction) {
                flag = 1;
            }
        }
    } else {
        targetFraction = (f32) pBikeDetails->TargetKnotIndex / (pSpline->numKnots - 1);
        if (targetFraction >= 1.0f) {
            if (splineFrac < 1.0f / numKnots) {
                flag = 1;
            }
        } else {
            if (splineFrac > targetFraction) {
                flag = 1;
            }
        }
    }

    if (flag) {
        pBikeDetails->pLastNode = pBikeDetails->pTargetNode;
        pBikeDetails->pTargetNode = XAIGetNextTargetNode(pCycle->cycleNo);
        XAIRouteTraverse(pCycle->cycleNo);

        pSpline = XAINodeGetCommonSplineInfo(pBikeDetails->pLastNode, pBikeDetails->pTargetNode, pBikeDetails);
        pBikeDetails->pCurrSpline = pSpline;

        if (pSpline != pBikeDetails->pLastSpline) {
            *pSplineFrac = pBikeDetails->splineFrac1;
            SplineGetPos(pSpline, pos, pBikeDetails->splineFrac1);
            pBikeDetails->pLastSpline = pSpline;
        }

        XAINodeHandle(pCycle->cycleNo, pBikeDetails->pLastNode);
    }
}

/*
================
SplineUpdateSplineFrac

Moves the place on the spline on by the bike's speed
================
*/
void SplineUpdateSplineFrac(sAIBikeDetails *pBikeDetails, f32 *splineFrac)
{
    f32 sectionFrac;
    f32 sectionSplineFrac;

    sectionFrac = pBikeDetails->currentSpeed / pBikeDetails->node2nodeDistance;

    sectionSplineFrac = pBikeDetails->splineFrac2 - pBikeDetails->splineFrac1;
    pBikeDetails->splineFracSpeed = sectionFrac * sectionSplineFrac;

    if (pBikeDetails->splineFracSpeed <= 0.0f) {
        pBikeDetails->splineFracSpeed = 0.0001f;
    }
    *splineFrac += pBikeDetails->splineFracSpeed;

    if (*splineFrac > 1.0f) {
        *splineFrac -= 1.0f;
    }
}

/*
================
XAIBikeUpdateBikeMatrix

Turns the bike to the way it moved since the last frame, upright on the track
================
*/
void XAIBikeUpdateBikeMatrix(sAIBikeDetails *pBikeDetails)
{
    sVec3 up;
    sVec3 forward;
    sVec3 side;
    f32 dotResult;

    if (Vec3_Eq(&pBikeDetails->pos, &pBikeDetails->lastPos)) {
        Mat33_SetIdentity(&pBikeDetails->mat);
    } else {
        if (Vec3_LenSquared(&pBikeDetails->track_normal) == 0.0f) {
            up.x = 0.0f;
            up.y = 1.0f;
            up.z = 0.0f;
        } else {
            up.x = pBikeDetails->track_normal.x;
            up.y = pBikeDetails->track_normal.y;
            up.z = pBikeDetails->track_normal.z;
            Vec3_Normalise(&pBikeDetails->track_normal);
        }

        Vec3_Sub(&forward, &pBikeDetails->pos, &pBikeDetails->lastPos);
        Vec3_Normalise(&forward);

        dotResult = Vec3_Dot(&forward, &up);
        if (ABS(dotResult) > 0.99f) {
            Vec3_Set(&forward, up.x, up.z, up.y);
        }

        Vec3_Cross(&side, &forward, &up);
        Vec3_Normalise(&side);
        Vec3_Cross(&forward, &up, &side);

        Mat33_SetFromVec3(&pBikeDetails->mat, &side, &up, &forward);
    }
}

/*
================
XAIBike_CalcTrackPos

Drops the bike on to the track under it and keeps the normal of the track there
================
*/
void XAIBike_CalcTrackPos(sAIBikeDetails *pBikeDetails)
{
    sVec3 up;
    sVec3 poi;
    sVec3 rayStart;
    sVec3 rayEnd;
    int mtlId;
    f32 normal_scaler = 10.0f;
    u8 normalflag = 1;

    Vec3_Copy(&rayStart, &pBikeDetails->pos);
    Vec3_Copy(&rayEnd, &pBikeDetails->pos);

    if (Vec3_Len(&pBikeDetails->track_normal) == 0.0f) {
        normalflag = 0;
    }

    if (normalflag) {
        Vec3_Copy(&up, &pBikeDetails->track_normal);
        Vec3_Scale(&up, normal_scaler);
        Vec3_Add(&rayStart, &rayStart, &up);
        Vec3_Sub(&rayEnd, &rayEnd, &up);
    } else {
        rayStart.y += normal_scaler;
        rayEnd.y -= normal_scaler;
    }

    if (XG4ColRayCast(&rayStart, &rayEnd, &poi, &up, &mtlId)) {
        Vec3_Copy(&pBikeDetails->track_normal, &up);
        Vec3_Copy(&pBikeDetails->pos, &poi);
    } else {
        testStart = rayStart;
        testEnd = rayEnd;
    }
}

/*
================
XAIBikeSplineUpdateCommonLookAhead

Moves the point that the rider looks at along the spline and pulls the bike behind it
================
*/
void XAIBikeSplineUpdateCommonLookAhead(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sAINode *pLastNode, sAINode *pTargetNode, f32 distance)
{
    sVec3 splinePos;
    sSpline *pSpline = pBikeDetails->pCurrSpline;
    sVec3 splineBikePos;    // unused in the original as well

    if (pBikeDetails->bikeFlags & BIKE_FLAG_SPLINE) {
        pBikeDetails->lookAhead.distance = 0.0f;
        pBikeDetails->bikeFlags &= ~BIKE_FLAG_SPLINE;
        pBikeDetails->bikeFlags |= BIKE_FLAG_PHYSICS;
    }

    if (pBikeDetails->lookAhead.distance != distance) {
        if (pBikeDetails->bikeFlags & BIKE_FLAG_LENGTHEN_VIEW) {
            pBikeDetails->lookAhead.distance += distance * 0.025f;
            if (pBikeDetails->lookAhead.distance >= distance) {
                pBikeDetails->lookAhead.distance = distance;
                pBikeDetails->bikeFlags &= ~BIKE_FLAG_LENGTHEN_VIEW;
            }
        } else {
            pBikeDetails->lookAhead.distance = distance;
        }
    }

    pBikeDetails->splineFrac = SplineAdvancePos(pSpline, &pBikeDetails->lookAhead.lastPos, pBikeDetails->splineFrac,
            pBikeDetails->currentSpeed / 120.0f);
    SplineUpdateSplineFrac(pBikeDetails, &pBikeDetails->splineFrac);
    SplineGetPos(pSpline, &splinePos, pBikeDetails->splineFrac);

    if (!Vec3_Eq(&pBikeDetails->lookAhead.pos, &splinePos)) {
        Vec3_Copy(&pBikeDetails->lookAhead.lastPos, &pBikeDetails->lookAhead.pos);
    }
    Vec3_Copy(&pBikeDetails->lookAhead.pos, &splinePos);

    if (pBikeDetails->bikeFlags == BIKE_FLAG_START_SPLINE) {
        Vec3_Copy(&pBikeDetails->lookAhead.lastPos, &pBikeDetails->lookAhead.pos);
        pBikeDetails->bikeFlags |= BIKE_FLAG_START_MOVED;
    } else {
        XAIBikeJustPassedNode(pCycle, pBikeDetails, &pBikeDetails->splineFrac);

        if (pBikeDetails->bikeFlags & BIKE_FLAG_START_MOVED) {
            sVec3 travelDist;

            Vec3_Sub(&travelDist, &pBikeDetails->lookAhead.pos, &pBikeDetails->lookAhead.lastPos);
            Vec3_Scale(&travelDist, pBikeDetails->start_dir_scaler);
            Vec3_Add(&pBikeDetails->pos, &pBikeDetails->pos, &travelDist);
        }
        {
            sVec3 lookVect;

            Vec3_Sub(&lookVect, &pBikeDetails->pos, &pBikeDetails->lookAhead.pos);
            Vec3_Normalise(&lookVect);
            Vec3_Scale(&lookVect, pBikeDetails->lookAhead.distance);
            Vec3_Copy(&pBikeDetails->lastPos, &pBikeDetails->pos);
            Vec3_Add(&pBikeDetails->pos, &pBikeDetails->lookAhead.pos, &lookVect);
        }

        XAIBikeUpdateBikeMatrix(pBikeDetails);
    }
}

/*
================
XAIBikeSplineUpdateCommon2

Moves the bike along its spline and drops it on to the track
================
*/
void XAIBikeSplineUpdateCommon2(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sAINode *pLastNode, sAINode *pTargetNode)
{
    sVec3 splinePos;
    sSpline *pSpline = pBikeDetails->pCurrSpline;
    f32 dist;

    pBikeDetails->bikeFlags = BIKE_FLAG_SPLINE;

    dist = pBikeDetails->currentSpeed / 120.0f;
    pBikeDetails->splineFrac = SplineAdvancePos(pSpline, &pBikeDetails->lastPos, pBikeDetails->splineFrac, dist);
    SplineUpdateSplineFrac(pBikeDetails, &pBikeDetails->splineFrac);
    SplineGetPos(pSpline, &splinePos, pBikeDetails->splineFrac);

    if (!Vec3_Eq(&pBikeDetails->pos, &splinePos)) {
        Vec3_Copy(&pBikeDetails->lastPos, &pBikeDetails->pos);
    }
    Vec3_Copy(&pBikeDetails->pos, &splinePos);

    XAIBikeJustPassedNode(pCycle, pBikeDetails, &pBikeDetails->splineFrac);
    XAIBike_CalcTrackPos(pBikeDetails);
    XAIBikeUpdateBikeMatrix(pBikeDetails);
}

/*
================
XAIBikeSplineUpdateCommon

Moves the bike along its spline, or the point ahead of it when a distance is given
================
*/
void XAIBikeSplineUpdateCommon(sCycle *pCycle, sAIBikeDetails *pBikeDetails, sAINode *pLastNode, sAINode *pTargetNode, f32 distance)
{
    sVec3 splinePos;
    sSpline *pSpline = pBikeDetails->pCurrSpline;
    f32 dist;

    if (gAIDEBUG_BreakPoint) {
        return;
    }

    if (distance > 0.0f) {
        XAIBikeSplineUpdateCommonLookAhead(pCycle, pBikeDetails, pLastNode, pTargetNode, distance);
        return;
    } else {
        pBikeDetails->bikeFlags = BIKE_FLAG_SPLINE;
    }

    dist = pBikeDetails->currentSpeed / 120.0f;
    pBikeDetails->splineFrac = SplineAdvancePos(pSpline, &pBikeDetails->lastPos, pBikeDetails->splineFrac, dist);
    SplineUpdateSplineFrac(pBikeDetails, &pBikeDetails->splineFrac);
    SplineGetPos(pSpline, &splinePos, pBikeDetails->splineFrac);

    if (!Vec3_Eq(&pBikeDetails->pos, &splinePos)) {
        Vec3_Copy(&pBikeDetails->lastPos, &pBikeDetails->pos);
    }
    Vec3_Copy(&pBikeDetails->pos, &splinePos);

    XAIBikeJustPassedNode(pCycle, pBikeDetails, &pBikeDetails->splineFrac);
    XAIBikeUpdateBikeMatrix(pBikeDetails);
}

/*
================
XAIBikePosSplineUpdate

Moves the bike along its spline, with or without a point to look at
================
*/
void XAIBikePosSplineUpdate(sCycle *pCycle, sAIBikeDetails *pBikeDetails)
{
    if (pBikeDetails->bikeFlags & BIKE_FLAG_LENGTHEN_VIEW) {
        XAIBikeLookAheadSplineUpdate(pCycle, pBikeDetails);
    } else {
        XAIBikeSplineUpdateCommon(pCycle, pBikeDetails, pBikeDetails->pLastNode, pBikeDetails->pTargetNode, 0.0f);
    }
}

/*
================
XAIBikeLookAheadSplineUpdate

Works out how far ahead the rider looks and moves the bike along its spline
================
*/
void XAIBikeLookAheadSplineUpdate(sCycle *pCycle, sAIBikeDetails *pBikeDetails)
{
    f32 distance;
    f32 minLookAhead = 1.0f;

    if (pBikeDetails->bikeFlags & BIKE_FLAG_SHORTEN_VIEW) {
        distance = pBikeDetails->lookAhead.distance * 0.95f;
        if (distance <= minLookAhead) {
            if (pBikeDetails->bikeFlags != BIKE_FLAG_SPLINE) {
                pBikeDetails->pos = pBikeDetails->lookAhead.pos;
                pBikeDetails->lastPos = pBikeDetails->lookAhead.lastPos;
            }
            distance = 0.0f;
        }
    } else {
        if (pBikeDetails->bikeFlags == BIKE_FLAG_START_SPLINE) {
            sVec3 vec;

            Vec3_Sub(&vec, &pBikeDetails->pos, XAINodeGetPos(gAIVar.pStartNode));
            pBikeDetails->lookAhead.distance = Vec3_Len(&vec);
            distance = pBikeDetails->lookAhead.distance;
        } else {
            if (pBikeDetails->bikeFlags & BIKE_FLAG_START_SPLINE) {
                pBikeDetails->start_spline_timer--;
                if (pBikeDetails->start_spline_timer == 0) {
                    pBikeDetails->bikeFlags = BIKE_FLAG_PHYSICS;
                    pBikeDetails->AILoseControl = 1;
                }
                distance = pBikeDetails->lookAhead.distance;
            } else {
                if (pBikeDetails->bikeFlags == BIKE_FLAG_SPLINE) {
                    distance = 0.0f;
                } else {
                    distance = minLookAhead + pBikeDetails->targetSpeed * 20.0f;
                }
            }
        }
    }

    XAIBikeSplineUpdateCommon(pCycle, pBikeDetails, pBikeDetails->pLastNode, pBikeDetails->pTargetNode, distance);
}

/*
================
XAIBikeSplineUpdate

Moves a bike in the way that its bikeFlags say
================
*/
void XAIBikeSplineUpdate(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (pBikeDetails->AILoseControl) {
        if (pBikeDetails->bikeFlags & BIKE_FLAG_PHYSICS) {
            pBikeDetails->bikeFlags |= BIKE_FLAG_SHORTEN_VIEW;
        }
    } else {
        if (pBikeDetails->bikeFlags & BIKE_FLAG_SPLINE) {
            pBikeDetails->bikeFlags |= BIKE_FLAG_LENGTHEN_VIEW;
        }
    }

    if (pBikeDetails->bikeFlags & BIKE_FLAG_START_SPLINE) {
        XAIBikeLookAheadSplineUpdate(pCycle, pBikeDetails);
    } else if (pBikeDetails->bikeFlags & BIKE_FLAG_SPLINE) {
        XAIBikePosSplineUpdate(pCycle, pBikeDetails);
    } else if (pBikeDetails->bikeFlags & BIKE_FLAG_PHYSICS) {
        XAIBikeLookAheadSplineUpdate(pCycle, pBikeDetails);
    }
}

f32 gXAI_DISTANCELEFT = 5.0f;

/*
================
XAICalcRacePosition

Works out how far a bike still has to ride to the end of the race
================
*/
void XAICalcRacePosition(u32 bike)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[bike];
    f32 lapDistanceLeft;
    f32 frac1 = pBikeDetails->splineFrac1;
    f32 frac2 = pBikeDetails->splineFrac2;
    u32 numLaps = gGameVar.raceInfo.numLaps;
    u32 lap = pBikeDetails->lapNo;
    f32 raceDistance = numLaps * gAIVar.trackLength;

    if (lap == 0) {
        pBikeDetails->lapNo = 1;
        lap = 1;
    }

    if (pBikeDetails->splineFrac > pBikeDetails->splineFrac2) {
        pBikeDetails->splineFrac = pBikeDetails->splineFrac1;
    }

    if (lap > numLaps) {
        pBikeDetails->distanceLeft = 0.0f;
        gCycleVar.cycle[bike].raceOver = 1;
    } else {
        if (pBikeDetails->onStartGrid) {
            lapDistanceLeft = (frac2 - pBikeDetails->splineFrac) * gAIVar.startGridDistance / (frac2 - frac1);
            pBikeDetails->distanceLeft = raceDistance + lapDistanceLeft;
        } else {
            f32 distanceFromTargetNode;
            f32 splineFrac = pBikeDetails->splineFrac;

            if (splineFrac == 1.0f) {
                splineFrac = 0.0f;
            }

            distanceFromTargetNode = (frac2 - splineFrac) * pBikeDetails->node2nodeDistance / (frac2 - frac1);

            if (lap == numLaps && (XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_START)) {
                pBikeDetails->distanceLeft = distanceFromTargetNode;
            } else if (XAINodeGetFlags(pBikeDetails->pTargetNode) & AINODE_START) {
                pBikeDetails->distanceLeft = distanceFromTargetNode + (numLaps - lap) * gAIVar.trackLength;
            } else {
                lapDistanceLeft = XAINodeGetDistanceToEnd(pBikeDetails->pTargetNode) + distanceFromTargetNode;
                pBikeDetails->distanceLeft = lapDistanceLeft + (numLaps - lap) * gAIVar.trackLength + gAIVar.startGridDistance;
            }
        }
    }

    pBikeDetails->racePosInternal = -1;
}

/*
================
XAIUpdateRacePos

Puts the bikes in the order of the distance that they still have to ride
================
*/
void XAIUpdateRacePos(u32 bike)
{
    int i;
    s32 racepos;
    s32 cycle;

    if (bike >= gGameVar.raceInfo.numHumanPlayers) {
        XAICalcRacePosition(bike);
    }

    for (i = 0; i < gGameVar.raceInfo.numHumanPlayers; i++) {
        XAICalcRacePosition(i);
    }

    racepos = 1;

    for (cycle = 0; cycle < CycleGetNumCycles(); cycle++) {
        if (!gCycleVar.cycle[cycle].raceOver) {
            gAIVar.raceAIBikeDetails[cycle].racePos = -1;
        } else {
            racepos++;
        }
    }

    while (racepos <= CycleGetNumCycles()) {
        f32 smallest = FLT_MAX;
        s32 next = -1;

        for (cycle = 0; cycle < CycleGetNumCycles(); cycle++) {
            if (gCycleVar.cycle[cycle].status.alive == CYCLE_DEAD) {
                gAIVar.raceAIBikeDetails[cycle].racePos = CycleGetNumCycles();
            }

            if (gCycleVar.cycle[cycle].status.alive != CYCLE_DEAD) {
                if (gAIVar.raceAIBikeDetails[cycle].distanceLeft < smallest && gAIVar.raceAIBikeDetails[cycle].racePos == -1) {
                    smallest = gAIVar.raceAIBikeDetails[cycle].distanceLeft;
                    next = cycle;
                }
            }
        }

        if (next >= 0) {
            gAIVar.raceAIBikeDetails[next].racePos = racepos;
        }
        racepos++;
    }

    for (cycle = 0; cycle < CycleGetNumCycles(); cycle++) {
        gAIVar.raceOrder[gAIVar.raceAIBikeDetails[cycle].racePos - 1] = cycle;
    }
}

/*
================
XAICountBikesAheadOfBike

Finds the nearest bike in front of a bike, and how far ahead it is
================
*/
int XAICountBikesAheadOfBike(int cycle, f32 *pDistance)
{
    int nextCycle;
    u8 *nearestBikeFront = &gAIVar.raceAIBikeDetails[cycle].nearestBikeFront;

    *pDistance = FLT_MAX;
    *nearestBikeFront = cycle;

    for (nextCycle = 0; nextCycle < gCycleVar.numCycles; nextCycle++) {
        if (cycle != nextCycle) {
            if (gAIVar.raceAIBikeDetails[nextCycle].distanceLeft < gAIVar.raceAIBikeDetails[cycle].distanceLeft) {
                f32 dist = gAIVar.raceAIBikeDetails[cycle].distanceLeft - gAIVar.raceAIBikeDetails[nextCycle].distanceLeft;

                if (dist < *pDistance) {
                    *pDistance = dist;
                    *nearestBikeFront = nextCycle;
                }
            }
        }
    }

    return *nearestBikeFront != cycle;
}

/*
================
XAI_PlayerDistanceChecks

Makes the bike a target when a player is near enough
================
*/
void XAI_PlayerDistanceChecks(s32 cycle, f32 maxDist)
{
    s32 player;

    gAIVar.raceAIBikeDetails[cycle].AITarget = 0;

    for (player = 0; player < gPlayerVar.numHumanPlayers; player++) {
        if (gAIVar.raceAIBikeDetails[cycle].bike2bike[player].sqDist < maxDist) {
            gAIVar.raceAIBikeDetails[cycle].AITarget = 1;
        }
    }
}

/*
================
XAICalcBike2BikeInfo

Works out the distance and the angle from one bike to each of the others, and back
================
*/
void XAICalcBike2BikeInfo(s32 i)
{
    sCycle *pCyclei = CycleGetCycle(i);

    if (pCyclei->status.alive == CYCLE_ALIVE) {
        sVec3 delta;
        sVec3 bike2bikeVect;
        sVec3 veli;
        sVec3 velj;
        sVec3 bikepos1;
        sVec3 vi = { 0.0f, 0.0f, 1.0f };
        s32 j;

        Vec3_MulMat(&veli, &vi, &pCyclei->mat);

        if (i < gPlayerVar.numHumanPlayers) {
            Vec3_Copy(&bikepos1, &gCycleVar.cycle[i].pos);
        } else {
            Vec3_Copy(&bikepos1, &gAIVar.raceAIBikeDetails[i].pos);
        }

        for (j = 0; j < gGameVar.raceInfo.numTotalPlayers; j++) {
            if (i != j) {
                sVec3 bikepos2;
                sVec3 vj = { 0.0f, 0.0f, 1.0f };
                sCycle *pCyclej = gAIVar.raceAIBikeDetails[i].bike2bike[j].pTargetCycle;

                if (pCyclej == NULL) {
                    pCyclej = CycleGetCycle(j);
                    gAIVar.raceAIBikeDetails[i].bike2bike[j].pTargetCycle = pCyclej;
                }

                Vec3_MulMat(&velj, &vj, &pCyclej->mat);

                if (j < gPlayerVar.numHumanPlayers) {
                    Vec3_Copy(&bikepos2, &gCycleVar.cycle[j].pos);
                } else {
                    Vec3_Copy(&bikepos2, &gAIVar.raceAIBikeDetails[j].pos);
                }

                Vec3_Sub(&delta, &bikepos1, &bikepos2);
                gAIVar.raceAIBikeDetails[j].bike2bike[i].sqDist = gAIVar.raceAIBikeDetails[i].bike2bike[j].sqDist = Vec3_LenSquared(&delta);

                Vec3_Sub(&bike2bikeVect, &bikepos2, &bikepos1);
                Vec3_Normalise(&bike2bikeVect);
                gAIVar.raceAIBikeDetails[i].bike2bike[j].angle = Vec3_Dot(&veli, &bike2bikeVect);

                Vec3_Sub(&bike2bikeVect, &bikepos1, &bikepos2);
                Vec3_Normalise(&bike2bikeVect);
                gAIVar.raceAIBikeDetails[j].bike2bike[i].angle = Vec3_Dot(&velj, &bike2bikeVect);
            }
        }
    }
}

/*
================
XAIWeaponCalcClosestPotentialTarget

Returns the nearest bike in the list that this rider may fire at, or -1
================
*/
int XAIWeaponCalcClosestPotentialTarget(int cycle, f32 *TargetList)
{
    sCycle *pCycle = CycleGetCycle(cycle);
    f32 closestBike = FLT_MAX;
    int i;
    int index = -1;
    s32 nemesis = pCycle->nemesis;
    u32 player = 0;

    for (i = 0; i < gCycleVar.numCycles; i++) {
        if (i == cycle) {
            continue;
        }

        if (i == nemesis) {
            continue;
        }

        if (i == player && cycle == gGrudgeBike[i]) {
            continue;
        }

        if (gAIVar.raceAIBikeDetails[i].AITarget == 0) {
            continue;
        }

        if (TargetList[i] < closestBike) {
            closestBike = TargetList[i];
            index = i;
        }
    }

    return index;
}

f32 gAI_LookaheadSCALER = 0.1f;

/*
================
XAIWeaponAlignBikeToTarget

Moves the bike across the track until it is in line with the bike that it aims at
================
*/
void XAIWeaponAlignBikeToTarget(sCycle *pCycle, sCycle *pTargetCycle)
{
    sAIBikeDetails *player = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
    sAIBikeDetails *target = &gAIVar.raceAIBikeDetails[pTargetCycle->cycleNo];
    sAINode *node = target->pTargetNode;
    int i;
    bool route = false;

    if (pTargetCycle->physics.speed < pCycle->physics.speed) {
        return;
    }

    for (i = 0; i < 4; i++) {
        if (node == player->plannedRoute[i]) {
            route = true;
        }
    }

    if (route) {
        if (XAINodeGetNumLinks(player->pTargetNode) == 1) {
            if (!(player->AIFlags & AI_FLAG_SWERVE)) {
                sVec3 a;
                sVec3 b;
                sVec3 c;
                sVec3 p;
                sVec3 q;
                sVec3 n;
                sVec3 dir1;
                sVec3 dir2;
                sVec3 cross;
                sVec3 offset;
                f32 dot;
                f32 sign = 1.0f;

                player->AIFlags |= AI_FLAG_SWERVE;

                Vec3_Copy(&a, &player->pos);
                Vec3_Copy(&b, &player->AdvancedSplineTrackPos);
                Vec3_Copy(&c, &target->pos);

                Vec3_Sub(&n, &c, &a);
                Vec3_Norm(&n);
                Vec3_Sub(&p, &b, &a);
                Vec3_Norm(&p);

                dot = Vec3_Dot(&n, &p);
                Vec3_Scale(&n, dot);
                Vec3_Add(&q, &a, &n);
                Vec3_Sub(&offset, &q, &b);
                player->swerve.offset_target = Vec3_Len(&offset);

                Vec3_NormCopy(&dir1, &pCycle->physics.baseVel);
                Vec3_Sub(&dir2, &c, &a);
                Vec3_Normalise(&dir2);
                Vec3_Cross(&cross, &dir2, &player->track_normal);
                Vec3_Normalise(&cross);

                dot = Vec3_Dot(&dir1, &cross);
                if (dot > 0.0f) {
                    sign = -1.0f;
                }

                player->swerve.offset_target *= gAI_LookaheadSCALER;
                player->swerve.offset_target *= sign;
            }
        } else {
            player->swerve.timer = 0;
        }
    } else {
        player->swerve.timer = 0;
    }
}

/*
================
XAI_UpdatePrimaryWeapons

Returns the primary weapon that the rider holds; the bursts of some of them are timed
================
*/
s32 XAI_UpdatePrimaryWeapons(sCycle *pCycle)
{
    switch (pCycle->items.primaryHeld) {
    case WEAPON_CANNON1:
    case WEAPON_CANNON2:
    case WEAPON_CANNON3:
    case WEAPON_ENERGY1:
    case WEAPON_ENERGY2:
    case WEAPON_ENERGY3: {
        sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
        u32 time = gGameVar.gameTimeMS;

        if (time - pBikeDetails->AIbuttonPress.start_time > pBikeDetails->AIbuttonPress.duration) {
            pBikeDetails->AIbuttonPress.start_time = time;
            pBikeDetails->AIbuttonPress.duration = RandomGetRange2(500, 2000);
        }
        break;
    }
    }

    return pCycle->items.primaryHeld;
}

f32 XAI_MINES_DISTANCE = 2500.0f;
f32 gXAI_RADIUS = 0.999f;
f32 gXAI_CONE_REAR = -0.95f;
f32 gXAI_LOCKON_RADIUS = 0.95f;
f32 gMAX_TARGETABLE_DIST = 2500.0f;

/*
================
XAIWeaponAim

Aims a weapon at a bike. Returns the weapon to fire, or -1 when the bike can't be hit
================
*/
s32 XAIWeaponAim(sCycle *pCycle, int target, s32 weapon, s32 primSec)
{
    sAIBikeDetails *player = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];
    sCycle *pTargetCycle = player->bike2bike[target].pTargetCycle;

    if (target == pCycle->cycleNo) {
        return -1;
    }

    // BUG: the pointer is used before it is tested for NULL
    if (pTargetCycle->status.alive) {
        return -1;
    }

    if (pTargetCycle == NULL) {
        pTargetCycle = CycleGetCycle(target);
        player->bike2bike[target].pTargetCycle = pTargetCycle;
    }

    if (pCycle->physics.controlMode == PHYSICS_CONTROL_OFF) {
        return -1;
    }

    if (pTargetCycle->team) {
        if (pCycle->team == pTargetCycle->team) {
            return -1;
        }
    }

    // mines go to a bike behind
    if (weapon == 20 && player->bike2bike[target].angle < gXAI_CONE_REAR) {
        if (player->bike2bike[target].sqDist > XAI_MINES_DISTANCE) {
            return primSec ? weapon : XAI_UpdatePrimaryWeapons(pCycle);
        }
    } else {
        if (XAI_OvertakeInit(pCycle, pTargetCycle)) {
            return -1;
        }

        if (player->bike2bike[target].sqDist > gMAX_TARGETABLE_DIST) {
            return -1;
        }

        if (player->bike2bike[target].angle < gXAI_RADIUS) {
            return -1;
        }
    }

    XAI_CancelSwerve(pCycle, 20);
    player->targetBike = target;

    return primSec ? weapon : XAI_UpdatePrimaryWeapons(pCycle);
}

u32 gXAI_ENERGY_CRITICAL = 10;

/*
================
XAI_WeaponForceSecondarySwap

Gives the bike another secondary weapon and selects it
================
*/
void XAI_WeaponForceSecondarySwap(sCycle *pCycle)
{
    ItemsAdd(&pCycle->items, pCycle->cycleNo, 1, gGameVar.gameTimeMS);
    pCycle->input.fireSecondary |= 2;
    ItemsSecondarySelect(&pCycle->items, pCycle->cycleNo, &pCycle->input, gGameVar.gameTimeMS);
}

/*
================
XAIWeaponBikePriorities

Notes whether the bike is under attack
================
*/
void XAIWeaponBikePriorities(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    pBikeDetails->priority = 0;

    if (pCycle->status.underAttack >= 0) {
        pBikeDetails->priority |= 1;
    }
}

f32 XAI_WEAPONSFIRE_COUNTER_START_MAX = 255.0f;
f32 XAI_WEAPONSFIRE_COUNTER_START_MIN = 128.0f;

/*
================
XAI_WeaponsFireCheck

Returns 1 while the rider still has to wait before the next shot
================
*/
u8 XAI_WeaponsFireCheck(u32 cycle)
{
    if (gAIVar.WeaponsFireTimer[cycle]) {
        gAIVar.WeaponsFireTimer[cycle]--;
        return 1;
    }

    return 0;
}

static sXAI_FireFrequency XAI_FireFrequency[5] = {
    { 625.0f, 1250.0f },
    { 256.0f, 512.0f },
    { 81.0f, 162.0f },
    { 16.0f, 32.0f },
    { 1.0f, 2.0f }
};

/*
================
XAI_WeaponsFireTimerSet

Sets the time to the rider's next shot: the higher the class, the shorter
================
*/
void XAI_WeaponsFireTimerSet(u32 cycle)
{
    u32 Class = 0;

    switch (gScriptVar.pGameVarStruct->GameMode) {
    case RACE_TYPE_CAREER:
        Class = gScriptVar.pGameVarStruct->CurrentClass;
        break;
    case RACE_TYPE_ARCADE:
        Class = gScriptVar.pGameVarStruct->ArcadeTier;
        break;
    }

    gAIVar.WeaponsFireTimer[cycle] = RandomGetRange2(XAI_FireFrequency[Class].min, XAI_FireFrequency[Class].max);
}

/*
================
XAI_Check4BigWeapons

Keeps the rider from firing a big weapon where there is no room for it
================
*/
s32 XAI_Check4BigWeapons(sCycle *pCycle, s32 weapon_type)
{
    if (pCycle->bBigWeaponsDisabled) {
        if (weapon_type == WEAPON_NUKE || weapon_type == WEAPON_DEATHSTRIKE) {
            weapon_type = ITEM_NONE;
        }
    }

    return weapon_type;
}

/*
================
XAI_Look4NemesisBike

Aims at one bike, first with the secondary weapon and then with the primary. Returns the weapon to fire, or -1
================
*/
s32 XAI_Look4NemesisBike(sCycle *pCycle, u32 target)
{
    s32 weapon_type;

    if (pCycle->cycleNo == target) {
        return -1;
    }

    weapon_type = XAIWeaponAim(pCycle, target, pCycle->items.curr, 1);
    if (weapon_type == ITEM_NONE) {
        weapon_type = XAIWeaponAim(pCycle, target, pCycle->items.primaryHeld, 0);
        if (weapon_type == ITEM_NONE) {
            return -1;
        }
    }

    return XAI_Check4BigWeapons(pCycle, weapon_type);
}

/*
================
XAI_FireSecondaryWeapons

Loads the rider's secondary weapon and asks for it to be fired
================
*/
void XAI_FireSecondaryWeapons(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (pCycle->items.curr != ITEM_NONE) {
        if (pCycle->cycleNo >= gGameVar.raceInfo.numHumanPlayers) {
            if (pBikeDetails->fireRequest == 0) {
                ItemsAdd(&pCycle->items, pCycle->cycleNo, 1, gGameVar.gameTimeMS);
                pCycle->items.secondarySelected = 1;
                pCycle->items.points = 0;
                pCycle->items.curr = ITEM_NONE;
                pCycle->items.next = gItemsVar.secondaryList[0];
                pCycle->items.secondaryHeldNext = ITEM_NONE;
                pCycle->items.oldSecondary = pCycle->input.fireSecondary;

                pBikeDetails->fireRequest = 1;
            }
        }
    }
}

/*
================
XAI_UpdateSecondaryWeapons

Presses the fire button and lets it go for a rider that asked to fire
================
*/
void XAI_UpdateSecondaryWeapons(u32 cycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];
    sCycle *pCycle = CycleGetCycle(cycle);

    if (pCycle->items.secondaryHeld != ITEM_NONE) {
        if (pBikeDetails->fireRequest == 1) {
            pBikeDetails->fireRequest = 3;
            pCycle->input.fireSecondary = 1;
            return;
        }

        if (pBikeDetails->fireRequest == 2) {
            pBikeDetails->fireRequest = 3;
            pCycle->input.fireSecondary = 1;
            return;
        }

        if (pBikeDetails->fireRequest == 3) {
            pBikeDetails->fireRequest = 0;
            pCycle->input.fireSecondary = 2;
        }
    }
}

/*
================
XAI_FireFactor

Lets chance decide whether a weapon is fired
================
*/
u8 XAI_FireFactor(u32 weapon_type)
{
    return RandomGetRange2(0, fireFactor[weapon_type]) == 0;
}

/*
================
XAI_SelectSecondaryWeaponOthers

Fires the secondary weapons that help the rider's own bike
================
*/
void XAI_SelectSecondaryWeaponOthers(sCycle *pCycle)
{
    u32 fire;

    // BUG: `fire` has no value when the test for a weapon fails
    switch (pCycle->items.curr) {
    case ITEM_DOUBLEHIT:
    case ITEM_QUAD: {
        u32 pHeld = pCycle->items.primaryHeld;

        if (pHeld < WEAPON_ELECTRICAL1 || pHeld > WEAPON_ELECTRICAL3) {
            fire = 1;
        }
        break;
    }
    case ITEM_FULLWEAPON:
        if (pCycle->status.weaponEnergy < pCycle->status.weaponMax * 0.2f) {
            fire = 1;
        }
        break;
    default:
        fire = 0;
        break;
    }

    if (fire) {
        XAI_FireSecondaryWeapons(pCycle);
    }
}

/*
================
XAI_ScrambleDefence

Fires a secondary weapon in defence
================
*/
void XAI_ScrambleDefence(sCycle *pCycle)
{
    u8 fire;

    // BUG: `fire` has no value when the test for a weapon fails
    switch (pCycle->items.curr) {
    case ITEM_FULLSHIELD:
        if (pCycle->status.shieldEnergy < pCycle->status.shieldMax * 0.2f) {
            fire = 1;
        }
        break;
    case WEAPON_MINES:
    case ITEM_SPEEDINCREASE:
    case ITEM_INVINCIBLE:
        if (XAI_FireFactor(pCycle->items.curr)) {
            fire = 1;
        }
        break;
    default:
        fire = 0;
        break;
    }

    if (fire) {
        XAI_FireSecondaryWeapons(pCycle);
    }
}

/*
================
XAIWeaponBikeTargets

Picks a bike to fire at. Returns the weapon to fire, or -1
================
*/
s32 XAIWeaponBikeTargets(int cycle, s32 primSec)
{
    sCycle *pCycle = CycleGetCycle(cycle);
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];
    f32 TargetList[8];
    int i;
    int target = 0;
    s32 weapon_type = ITEM_NONE;
    u32 time = gGameVar.gameTimeMS;

    if (pBikeDetails->fireRequest == 3) {
        return pCycle->items.secondaryHeld;
    }

    if (primSec == 0) {
        // a burst goes on until its time is over
        if (time - pBikeDetails->AIbuttonPress.start_time < pBikeDetails->AIbuttonPress.duration) {
            return pCycle->items.primaryHeld;
        }

        if (time < 2000 || RandomGetRange2(0, 5)) {
            return -1;
        }
    }

    if (XAI_WeaponsFireCheck(cycle)) {
        return -1;
    }

    if (pCycle->items.active == 0) {
        return -1;
    }

    if (gCycleVar.cycle[cycle].pPlayer->playerType == PLAYER_HUMAN) {
        return -1;
    }

    XAIWeaponBikePriorities(pCycle);

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_CAREER) {
        if (gGrudgeBike[0] == cycle) {
            sFrontEndClass *pG = &gFrontEndVar;

            if (pG->gameData.grudgeList[0][cycle] >= 6) {
                weapon_type = XAI_Look4NemesisBike(pCycle, 0);
                if (weapon_type != ITEM_NONE) {
                    return weapon_type;
                }
            }
        }
    }

    if (pCycle->nemesis >= 0) {
        weapon_type = XAI_Look4NemesisBike(pCycle, pCycle->nemesis);
        if (weapon_type != ITEM_NONE) {
            return weapon_type;
        }
    }

    for (i = 0; i < gCycleVar.numCycles; i++) {
        TargetList[i] = pBikeDetails->bike2bike[i].sqDist;
    }

    while (target != -1) {
        target = XAIWeaponCalcClosestPotentialTarget(cycle, TargetList);
        if (target != -1) {
            sCycle *pTargetCycle = pBikeDetails->bike2bike[target].pTargetCycle;
            s32 weapon_type;

            if (pTargetCycle == NULL) {
                pTargetCycle = CycleGetCycle(target);
                pBikeDetails->bike2bike[target].pTargetCycle = pTargetCycle;
            }

            if (primSec) {
                weapon_type = XAIWeaponAim(pCycle, target, pCycle->items.curr, primSec);
                if (weapon_type != ITEM_NONE) {
                    if (XAI_Check4BigWeapons(pCycle, weapon_type) == -1) {
                        return -1;
                    }

                    pTargetCycle->status.underAttack = pCycle->cycleNo;

                    if (pCycle->items.curr != ITEM_INVINCIBLE) {
                        if (XAI_FireFactor(pCycle->items.curr)) {
                            XAI_FireSecondaryWeapons(pCycle);
                        }
                    }
                    return weapon_type;
                }
                TargetList[target] = FLT_MAX;
            } else {
                weapon_type = XAIWeaponAim(pCycle, target, pCycle->items.primaryHeld, 0);
                if (weapon_type != ITEM_NONE && XAI_FireFactor(weapon_type)) {
                    pTargetCycle->status.underAttack = pCycle->cycleNo;
                    return weapon_type;
                }
                TargetList[target] = FLT_MAX;
            }
        }
    }

    return weapon_type;
}

/*
================
XAINodeCountBranches

Returns how many ways lead on from a node, or with a direction of 0 how many lead to it
================
*/
int XAINodeCountBranches(sAINode *pThisNode, int direction)
{
    int i;
    int count = 0;

    if (!(XAINodeGetFlags(pThisNode) & AINODE_START_GRID)) {
        if (direction > 0) {
            count = XAINodeGetNumLinks(pThisNode);
        } else {
            sAINodes *pAINodes = gAIVar.pAINodes;

            if (pAINodes) {
                for (i = 0; i < pAINodes->numberOfNodes; i++) {
                    sAINode *pAINode;
                    u32 j;

                    pAINode = pAINodes->pAINodeList[i];
                    for (j = 0; j < XAINodeGetNumLinks(pAINode); j++) {
                        if (XAINodeGetLink(pAINode, j) == pThisNode) {
                            count++;
                            break;
                        }
                    }
                }
            }
        }
    } else {
        printf("Start grid detected\n");
    }

    return count;
}

/*
================
XAIRouteDecideBranchRandom

Picks a branch by chance, unless one of them must be taken
================
*/
sAINode *XAIRouteDecideBranchRandom(int cycle, sAINode *pBranchNode, int branchCount)
{
    s16 index;
    s16 i;

    index = RandomGetRange2(0, branchCount - 1);

    for (i = 0; i < branchCount; i++) {
        if (gDeathBowlLoop && (XAINodeGetFlags(XAINodeGetLink(pBranchNode, i)) & AINODE_DEATHBOWL_IN)) {
            index = i;
            break;
        }

        if (XAINodeGetFlags(XAINodeGetLink(pBranchNode, i)) & AINODE_ALWAYS_TAKE) {
            index = i;
            break;
        }
    }

    return XAINodeGetLink(pBranchNode, index);
}

/*
================
XAIRouteDecideBranchIQLow

Takes a branch that must be taken, by a chance that is always 100 percent
================
*/
sAINode *XAIRouteDecideBranchIQLow(int cycle, sAINode *pBranchNode, int branchCount)
{
    f32 branchDecide[AI_MAX_AINODE_BRANCHES];
    sAINode *pTargetNode = NULL;
    int i;

    for (i = 0; i < branchCount; i++) {
        branchDecide[i] = 1.0f;

        if (XAINodeGetFlags(XAINodeGetLink(pBranchNode, i)) & AINODE_ALWAYS_TAKE) {
            int alwaysTakeRanges[] = { 100, 99, 98, 97, 80, 79, 78, 77, 60, 59, 58, 57, 40, 39, 38, 37 };

            if (RandomGetRange2(0, 99) < alwaysTakeRanges[0]) {
                pTargetNode = XAINodeGetLink(pBranchNode, i);
                break;
            }
        }
    }

    return pTargetNode;
}

/*
================
XAIRouteDecideBranchIQMedium

Decides nothing in this release
================
*/
sAINode *XAIRouteDecideBranchIQMedium(int cycle, sAINode *pBranchNode, int branchCount)
{
    sAINode *pTargetNode = NULL;

    return pTargetNode;
}

/*
================
XAIRouteDecideBranch

Decides which way a bike takes at a node
================
*/
sAINode *XAIRouteDecideBranch(int cycle, sAINode *pBranchNode, int branchCount)
{
    sAINode *pTargetNode;

    if (branchCount == 1) {
        pTargetNode = XAINodeGetLink(pBranchNode, 0);
    } else {
        pTargetNode = XAIRouteDecideBranchRandom(cycle, pBranchNode, branchCount);
    }

    return pTargetNode;
}

/*
================
XAIRouteTraverse

Takes the node that the bike has passed out of its planned route
================
*/
void XAIRouteTraverse(int cycle)
{
    int i;

    for (i = 0; i < 9; i++) {
        gAIVar.raceAIBikeDetails[cycle].plannedRoute[i] = gAIVar.raceAIBikeDetails[cycle].plannedRoute[i + 1];
    }
}

/*
================
XAIRoutePlan

Decides which nodes the rider passes next
================
*/
void XAIRoutePlan(int cycle)
{
    sAINode *pTargetNode;
    int branchCount;
    int i;

    pTargetNode = gAIVar.raceAIBikeDetails[cycle].pTargetNode;

    for (i = 0; i < 9; i++) {
        gAIVar.raceAIBikeDetails[cycle].plannedRoute[i] = pTargetNode;

        branchCount = XAINodeCountBranches(pTargetNode, 1);
        if (branchCount == 1) {
            pTargetNode = XAINodeGetLink(pTargetNode, 0);
        } else {
            pTargetNode = XAIRouteDecideBranch(cycle, pTargetNode, branchCount);
        }
    }

    gAIVar.raceAIBikeDetails[cycle].plannedRoute[9] = NULL;
}

/*
================
XAINodeDetect

Always false in this release
================
*/
bool XAINodeDetect(int cycle)
{
    bool bRetVal = false;

    return bRetVal;
}

/*
================
XAI_Look4FinishingLine

Looks for the finishing line on the route that is planned for a player's bike
================
*/
void XAI_Look4FinishingLine(sAIBikeDetails *pBikeDetails, int cycle)
{
    u32 i = 0;

    if (cycle < gGameVar.raceInfo.numHumanPlayers) {
        for (; i < 10; i++) {
            if (pBikeDetails->plannedRoute[i] && (XAINodeGetFlags(pBikeDetails->plannedRoute[i]) & AINODE_END)) {
                CriteriaGetTask(CycleGetCycle(cycle), CRITERIA_BEST_LAP);    // the task isn't used
                return;
            }
        }
    }
}

f32 gSPLINE_ANGLE1 = 0.707f;
f32 gSPLINE_ANGLE2 = 0.995f;

/*
================
XAINodeHandle

Counts the lap and keeps its time when a bike passes the node on the finishing line
================
*/
void XAINodeHandle(int cycle, sAINode *pNode)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    if (XAINodeGetFlags(pNode) & AINODE_START) {
        if (pBikeDetails->onStartGrid) {
            pBikeDetails->onStartGrid = 0;
        } else {
            sCycle *pCycle = CycleGetCycle(cycle);

            Criteria_Update(pCycle, CRITERIA_BEST_LAP);

            pBikeDetails->lapLastTime = gGameVar.gameTimeMS - pBikeDetails->lapStartTime;

            if (pBikeDetails->lapBestTime == 0) {
                pBikeDetails->lapBestTime = pBikeDetails->lapLastTime;
                pBikeDetails->lapBestLap = pBikeDetails->lapNo;
                XAI_UpdateBestLapTime(cycle);
            } else if (pBikeDetails->lapLastTime < pBikeDetails->lapBestTime) {
                pBikeDetails->lapBestTime = pBikeDetails->lapLastTime;
                pBikeDetails->lapBestLap = pBikeDetails->lapNo;
                XAI_UpdateBestLapTime(cycle);
            }

            pBikeDetails->lapNo++;

            if (cycle < gGameVar.raceInfo.numHumanPlayers) {
                if (pBikeDetails->lapNo == gGameVar.raceInfo.numLaps) {
                    SoundBikeComputerSay(5, 1, 1);
                }
            }

            pBikeDetails->lapStartTime = gGameVar.gameTimeMS;

            if (pCycle->pPlayer->playerType == PLAYER_HUMAN && gGameVar.raceInfo.numHumanPlayers < 2
                    && (gGameVar.raceInfo.numLaps == 0 || pBikeDetails->lapNo <= gGameVar.raceInfo.numLaps)
                    && gGameVar.raceInfo.raceType != RACE_TYPE_TIMETRIAL) {
                switch (pCycle->pAIBike->racePos) {
                case 1:
                    PopupCharRequest(RIDER_WHOCARES, 4);
                    break;
                case 2:
                case 3:
                case 4:
                    PopupCharRequest(RIDER_WHOCARES, 3);
                    break;
                case 5:
                case 6:
                case 7:
                    PopupCharRequest(RIDER_WHOCARES, 2);
                    break;
                case 8:
                    PopupCharRequest(RIDER_WHOCARES, 1);
                    break;
                }
            }
        }
    }
}

/*
================
XAIGetCycleAngleToTarget

Empty in this release
================
*/
void XAIGetCycleAngleToTarget(int cycle, f32 checkDistance)
{
}

f32 XAI_SPEED_UP = 1.25f;
f32 XAI_SLOW_DOWN = 0.25f;
u32 ILTclass = 0;

/*
================
XAI_InitILTs

Gives each rider the lap time of the level for the class of the race
================
*/
void XAI_InitILTs(void)
{
    sAILapTime *pIdealLapTimes;
    int playerClass;
    u32 num_bikes = gGameVar.raceInfo.numTotalPlayers;
    u32 speedResricted = 0;

    if (gGameVar.raceInfo.raceSubType == CAREER_RACE_NOTURBO) {
        speedResricted = num_bikes * 5;
    }

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_ARCADE || gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        playerClass = gScriptVar.pGameVarStruct->ArcadeTier;
    } else {
        playerClass = gScriptVar.pGameVarStruct->CurrentClass;
    }

    pIdealLapTimes = &gLevelVar.pLevelRes->pIdealLapTimes[playerClass * num_bikes + speedResricted];

    if (pIdealLapTimes) {
        int i;

        for (i = 0; i < gCycleVar.numCycles; i++) {
            sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[i];
            u32 idealLapTime = (pIdealLapTimes[i].minutes * 60 + pIdealLapTimes[i].seconds) * 1000;

            pBikeDetails->idealLapTime = idealLapTime;
        }
    }
}

u8 test_respawn = 0;

/*
================
XAI_UpdateILTs

Returns how much faster the rider goes to keep to the lap time
================
*/
f32 XAI_UpdateILTs(u32 cycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];
    f32 distTravelled;
    f32 timeFrac;
    f32 trackFrac;
    u32 timeLapsed;
    u32 player;

    XAI_CalcDistanceToEndOfLap(cycle);

    for (player = 0; player < gGameVar.raceInfo.numHumanPlayers; player++) {
        if (CycleGetCycle(player)->status.alive == CYCLE_ALIVE) {
            if (gGrudgeBike[player] == cycle) {
                return pBikeDetails->ILT_Modifier;
            }
        }
    }

    distTravelled = gAIVar.trackLength - pBikeDetails->lapDistanceLeft;
    trackFrac = distTravelled / gAIVar.trackLength;

    if (trackFrac == 1.0f) {
        return 1.0f;
    }

    timeLapsed = gGameVar.gameTimeMS - pBikeDetails->lapStartTime;
    timeFrac = (f32) timeLapsed / pBikeDetails->idealLapTime;

    if (pBikeDetails->ILT_Modifier == 1.0f) {
        if (timeFrac < trackFrac) {
            return XAI_SLOW_DOWN;
        } else {
            return XAI_SPEED_UP;
        }
    }

    return pBikeDetails->ILT_Modifier;
}

f32 gLastDistance = 0.34f;

/*
================
XAI_RespawnBike

Puts a bike back on the last node that it passed
================
*/
void XAI_RespawnBike(sCycle *pCycle)
{
    sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[pCycle->cycleNo];

    if (pCycle->pPlayer->playerType == PLAYER_HUMAN) {
        BikeReSpawnFxStart(pCycle->pPlayer->playerNo);
    }

    pCycle->physics.speed = pBikeDetails->currentSpeed = 0.0f;

    pBikeDetails->track_normal.x = 0.0f;
    pBikeDetails->track_normal.y = 0.0f;
    pBikeDetails->track_normal.z = 0.0f;

    Vec3_Copy(&pBikeDetails->pos, XAINodeGetPos(pBikeDetails->pLastNode));
    Mat33_SetIdentity(&pBikeDetails->mat);
    Vec3_Copy(&pBikeDetails->lastPos, XAINodeGetPos(pBikeDetails->pLastNode));

    XAIBikeSplineRecalc(pCycle->cycleNo, false, true);

    pBikeDetails->splineFrac = pBikeDetails->splineFrac1;

    SplineAdvancePos(pBikeDetails->pCurrSpline, &pBikeDetails->lastPos, pBikeDetails->splineFrac, -gLastDistance);

    XAIBike_CalcTrackNormal(pBikeDetails, &pBikeDetails->pos);

    XAIBikeUpdateBikeMatrix(pBikeDetails);

    pBikeDetails->lookAhead.pSpline = pBikeDetails->pCurrSpline;
    pBikeDetails->pSplineLastNode = pBikeDetails->pLastNode;
    pBikeDetails->pSplineTargetNode = pBikeDetails->pTargetNode;

    pBikeDetails->SplineFracShift1 = gSPLINE_FRAC_SHIFT_NORMAL;
    pBikeDetails->SplineFracShift2 = gSPLINE_FRAC_SHIFT_FORK;
    pBikeDetails->RiderStyle_Steer1 = gBIKE_RIDERSTYLE_NORMAL;
    pBikeDetails->RiderStyle_Steer2 = gBIKE_RIDERSTYLE_FORK;

    pBikeDetails->ILT_Modifier = 1.0f;

    pBikeDetails->jump.state = 0;

    pBikeDetails->AIFlags &= ~AI_FLAG_SPREAD;

    {
        sPhysics *pPhysics = &pCycle->physics;

        pCycle->physics.controlMode = PHYSICS_CONTROL_ON;
        pCycle->physics.basePos = pBikeDetails->pos;
        Mat33_IsUnit(&pBikeDetails->mat);    // the answer isn't used
        pPhysics->baseMat = pBikeDetails->mat;

        PhysicsUpdateMatrix(pPhysics);

        pPhysics->renderMat = pPhysics->baseMat;

        pPhysics->bFrontWheelContact = false;
        Vec3_Set(&pPhysics->frontWheelContactNorm, 0.0f, 0.0f, 0.0f);
        pPhysics->bFrontWheelContact = false;    // BUG: the front wheel twice; the rear wheel's stays
        Vec3_Set(&pPhysics->rearWheelContactNorm, 0.0f, 0.0f, 0.0f);

        pPhysics->trackColType = TRACK_ROAD;

        Vec3_Sub(&pPhysics->baseVel, &pBikeDetails->pos, &pBikeDetails->lastPos);
        Vec3_Sub(&pPhysics->oldBasePos, &pPhysics->basePos, &pPhysics->baseVel);
        pPhysics->speed = Vec3_Len(&pPhysics->baseVel);

        Vec3_MulMat(&pPhysics->frontWheelPos, &pPhysics->frontWheelOffset, &pPhysics->baseMat);
        Vec3_AddEq(&pPhysics->frontWheelPos, &pPhysics->basePos);
        Vec3_MulMat(&pPhysics->rearWheelPos, &pPhysics->rearWheelOffset, &pPhysics->baseMat);
        Vec3_AddEq(&pPhysics->rearWheelPos, &pPhysics->basePos);
    }

    XAIBike_CalcTrackNormal(pBikeDetails, &pBikeDetails->pos);

    Vec3_Copy(&pBikeDetails->SplineTrackNormal, &pBikeDetails->track_normal);
    Vec3_Copy(&pBikeDetails->AdvancedSplineTrackNormal, &pBikeDetails->track_normal);

    XAIGetLookAhead_t_Pos(NULL, pCycle->cycleNo, pBikeDetails, &pBikeDetails->pos);

    pBikeDetails->AILoseControl = 0;

    pBikeDetails->lookAhead.distance = 0.0f;
}

/*
================
XAIDebugDisplay

Draws the splines and nodes, for debugging
================
*/
void XAIDebugDisplay(void)
{
    XAIDebugNodeRenderAll();
}

f32 gAIDEBUG_Y_Adjust = 0.0f;

/*
================
XAIDebug_PS2DrawStrip

Draws four points as a strip in one colour
================
*/
void XAIDebug_PS2DrawStrip(sVec3 *vertsList, s32 color, u8 flag)
{
    s32 RGBA[4];

    RGBA[0] = color;
    RGBA[1] = color;
    RGBA[2] = color;
    RGBA[3] = color;

    XDisable(X_BLEND);
    XEnable(X_DEPTH_TEST);

    XBegin(X_TRIANGLE_STRIP);

    XEnable(X_CLIPPING);

    XSetTexture(0, NULL);
    XSetTexture(1, NULL);
    XSetTexture(2, NULL);
    XSetTexture(3, NULL);

    XVertexPointer((f32 *) vertsList, sizeof(vertsList[0]));
    XColorPointer((u8 *) RGBA, sizeof(RGBA[0]));

    XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

    XVertexPointer(NULL, 0);
    XColorPointer(NULL, 0);

    if (flag) {
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);
    }

    XDisable(X_CLIPPING);

    XEnd();
}

/*
================
XAIDebug_PS2DrawLine

Draws a line with a thickness
================
*/
void XAIDebug_PS2DrawLine(sVec3 *startpos, sVec3 *endpos, sVec3 *line_thickness, u32 color)
{
    sVec3 vlist[4];

    vlist[0].x = startpos->x - line_thickness->x;
    vlist[0].y = startpos->y - line_thickness->y;
    vlist[0].z = startpos->z - line_thickness->z;

    vlist[1].x = startpos->x + line_thickness->x;
    vlist[1].y = startpos->y + line_thickness->y;
    vlist[1].z = startpos->z + line_thickness->z;

    vlist[2].x = endpos->x - line_thickness->x;
    vlist[2].y = endpos->y - line_thickness->y;
    vlist[2].z = endpos->z - line_thickness->z;

    vlist[3].x = endpos->x + line_thickness->x;
    vlist[3].y = endpos->y + line_thickness->y;
    vlist[3].z = endpos->z + line_thickness->z;

    XAIDebug_PS2DrawStrip(vlist, color, 0);
}

/*
================
XAIDebug_PS2DrawLineRob

Draws a thin line
================
*/
void XAIDebug_PS2DrawLineRob(sVec3 *startpos, sVec3 *endpos, u32 color)
{
    XBegin(X_LINES);

    XColor(color, color >> 8, color >> 16, 255);
    XVertexv(startpos);
    XVertexv(endpos);

    XEnd();
}

f32 AIDEBUG_SIZE = 1.0f;
f32 AIDEBUG_THICK = 0.05f;
f32 targetSpeed = 20.0f;
f32 gSplineFrac = 0.0f;
f32 gBlobFrac = 0.0f;
f32 AB_SPLINE_SCALER = 1.0f;

/*
================
XAIDebugNodeRender

Draws a node as six flat bars
================
*/
void XAIDebugNodeRender(sVec3 *pPos, sMat33 *pOrientation, int flag)
{
    int i;
    sVec3 nodeShape[] = {
        { 0.0f, 0.0f, AIDEBUG_THICK },
        { 0.0f, AIDEBUG_SIZE * 2.0f, -AIDEBUG_THICK },
        { AIDEBUG_THICK, 0.0f, 0.0f },
        { -AIDEBUG_THICK, AIDEBUG_SIZE * 2.0f, 0.0f },
        { -AIDEBUG_SIZE, AIDEBUG_SIZE, AIDEBUG_THICK },
        { AIDEBUG_SIZE, AIDEBUG_SIZE, -AIDEBUG_THICK },
        { -AIDEBUG_SIZE, AIDEBUG_SIZE + AIDEBUG_THICK, 0.0f },
        { AIDEBUG_SIZE, AIDEBUG_SIZE - AIDEBUG_THICK, 0.0f },
        { AIDEBUG_THICK, AIDEBUG_SIZE, -AIDEBUG_SIZE },
        { -AIDEBUG_THICK, AIDEBUG_SIZE, AIDEBUG_SIZE },
        { 0.0f, AIDEBUG_SIZE + AIDEBUG_THICK, -AIDEBUG_SIZE },
        { 0.0f, AIDEBUG_SIZE - AIDEBUG_THICK, AIDEBUG_SIZE }
    };
    s32 colour;

    for (i = 0; i < 6; i++) {
        sVec3 vlist[4];
        s32 RGBA[4];    // unused in the original as well

        vlist[0].x = nodeShape[i * 2].x;
        vlist[0].y = nodeShape[i * 2].y;
        vlist[0].z = nodeShape[i * 2].z;
        Vec3_Add(&vlist[0], &vlist[0], pPos);

        vlist[1].x = nodeShape[i * 2].x;
        vlist[1].y = nodeShape[i * 2 + 1].y;
        vlist[1].z = nodeShape[i * 2].z;
        Vec3_Add(&vlist[1], &vlist[1], pPos);

        vlist[2].x = nodeShape[i * 2 + 1].x;
        vlist[2].y = nodeShape[i * 2].y;
        vlist[2].z = nodeShape[i * 2 + 1].z;
        Vec3_Add(&vlist[2], &vlist[2], pPos);

        vlist[3].x = nodeShape[i * 2 + 1].x;
        vlist[3].y = nodeShape[i * 2 + 1].y;
        vlist[3].z = nodeShape[i * 2 + 1].z;
        Vec3_Add(&vlist[3], &vlist[3], pPos);

        // BUG: another flag leaves the colour without a value
        switch (flag) {
        case 0:
            colour = 0xFFFFFFFF;
            break;
        case 1:
            colour = 0xFF0000FF;
            break;
        }

        XAIDebug_PS2DrawStrip(vlist, colour, 0);
    }
}

f32 gTrackNormalScaler = 0.2f;

/*
================
XAI_RenderTrackSplits

Draws the splines that lead on from the target node, the planned one in another colour
================
*/
void XAI_RenderTrackSplits(s8 cycle)
{
    sAIBikeDetails *pBikeDetails = CycleGetCycle(cycle)->pAIBike;
    sSpline *pSpline;
    sVec3 *pEddieTemp = NULL;
    sVec3 line_thickness2 = { pBikeDetails->track_normal.x, pBikeDetails->track_normal.y, pBikeDetails->track_normal.z };
    u32 i;
    sAINode *pNode1;

    pNode1 = pBikeDetails->pTargetNode;

    Vec3_Scale(&line_thickness2, gTrackNormalScaler);

    for (i = 0; i < XAINodeGetNumLinks(pBikeDetails->pTargetNode); i++) {
        sAINode *pNode2;
        f32 node2nodeDistance;
        f32 splineLength;
        f32 splineFrac1;
        f32 splineFrac2;

        pNode2 = XAINodeGetLink(pBikeDetails->pTargetNode, i);

        pSpline = XAINodeGetCommonSpline(pNode1, pNode2);

        if (pSpline) {
            int knot1;
            int knot2;
            u32 numKnots;

            numKnots = pSpline->numKnots;

            if (!(pSpline->flags & 1)) {
                numKnots = pSpline->numKnots - 1;
            }

            knot1 = XAIFindNearestSplineKnotToAINode(pSpline, pNode1);
            knot2 = XAIFindNearestSplineKnotToAINode(pSpline, pNode2);

            node2nodeDistance = SplineGetKnotLength(pSpline, knot1);
            splineLength = SplineGetLength(pSpline);

            if (knot1 == 0) {
                splineFrac1 = 0.0f;
                splineFrac2 = knot2 * (splineLength / numKnots) / splineLength;
            } else {
                f32 dist1;
                f32 dist2;

                if (knot1 < knot2) {
                    dist1 = knot1 * (splineLength / numKnots);
                    dist2 = knot2 * (splineLength / numKnots);
                } else {
                    SplineGetKnotLength(pSpline, knot1);    // the length isn't used
                    dist1 = knot1 * (splineLength / numKnots);
                    dist2 = splineLength;
                }

                splineFrac1 = dist1 / splineLength;
                splineFrac2 = dist2 / splineLength;
            }
        }

        if (pSpline) {
            sVec3 SplineStartPos;
            sVec3 splinePos;
            u32 colour;
            f32 splineFrac;

            pEddieTemp = XAINodeGetPos(pBikeDetails->pTargetNode);

            colour = 0xFFFF5555;
            splineFrac = 0.1f / node2nodeDistance;

            if (pBikeDetails->plannedRoute[i] == pNode2) {
                colour = 0xFF0000FF;
            }

            gSplineFrac = splineFrac1;

            SplineStartPos.x = pEddieTemp->x;
            SplineStartPos.y = pEddieTemp->y;
            SplineStartPos.z = pEddieTemp->z;

            while (gSplineFrac < splineFrac2) {
                gSplineFrac += splineFrac;
                if (gSplineFrac > splineFrac2) {
                    gSplineFrac = splineFrac2;
                }

                SplineGetPos(pSpline, &splinePos, gSplineFrac);
                XAIDebug_PS2DrawLine(&SplineStartPos, &splinePos, &line_thickness2, colour);
                Vec3_Copy(&SplineStartPos, &splinePos);
            }

            XAI_Debug_PS2DrawCube(XAINodeGetPos(pNode2), colour, AIDEBUG_PLANNEDNODE_SIZE, 0);
        }

        gSplineFrac = 0.0f;
    }
}

f32 gFrac = 0.0005f;
u32 gNumSegments = 200;
s8 gCycleNum = 0;
f32 scaler = 0.25f;

/*
================
XAI_RenderNodesInfo

Draws the two nodes that a bike rides between
================
*/
void XAI_RenderNodesInfo(void)
{
    s8 cycle = gCycleNum;
    sCycle *pCycle = CycleGetCycle(cycle);
    sAIBikeDetails *pBikeDetails = pCycle->pAIBike;
    sVec3 line_thickness = { pBikeDetails->track_normal.x * scaler, pBikeDetails->track_normal.y * scaler, pBikeDetails->track_normal.z * scaler };

    gXClass.dirtyRenderStates = XDIRTY_ALL;

    if (cycle == 0) {
        sAIBikeDetails *pBikeDetails = CycleGetCycle(cycle)->pAIBike;

        Vec3_Copy(&gAIDEBUG_TargetNodePos[cycle], XAINodeGetPos(pBikeDetails->pTargetNode));
        Vec3_Copy(&gAIDEBUG_LastNodePos[cycle], XAINodeGetPos(pBikeDetails->pLastNode));
    }

    pCycle = CycleGetCycle(cycle);

    if (XAINodeGetFlags(pCycle->pAIBike->pTargetNode) & AINODE_START) {
        XAI_Debug_PS2DrawCube(&gAIDEBUG_TargetNodePos[cycle], 0xFF0000FF, AIDEBUG_NODE_SIZE, 0);
    } else {
        XAI_Debug_PS2DrawCube(&gAIDEBUG_TargetNodePos[cycle], 0xFFFF0000, AIDEBUG_NODE_SIZE, 0);
    }

    if (XAINodeGetFlags(pCycle->pAIBike->pLastNode) & AINODE_END) {
        XAI_Debug_PS2DrawCube(&gAIDEBUG_LastNodePos[cycle], 0xFFFFFFFF, AIDEBUG_NODE_SIZE, 0);
    } else {
        XAI_Debug_PS2DrawCube(&gAIDEBUG_LastNodePos[cycle], 0xFF00FFFF, AIDEBUG_NODE_SIZE, 0);
    }

    XAIDebug_PS2DrawLine(&gAIDEBUG_BikePos[cycle], &gAIDEBUG_AISplinePos[cycle], &line_thickness, 0xFFFFFFFF);
}

/*
================
XAI_RenderSplineAIInfo

Draws what the rider looks at, and the piece of spline that it follows
================
*/
void XAI_RenderSplineAIInfo(void)
{
    sVec3 splinePos;
    sVec3 splineOldPos;    // unused in the original as well
    sVec3 dir;    // unused in the original as well
    sVec3 SplineStartPos;
    f32 splineFrac;
    s8 cycle = gXAI_CYCLE_NUM;
    sCycle *pCycle = CycleGetCycle(cycle);
    sAIBikeDetails *pBikeDetails = pCycle->pAIBike;
    sVec3 line_thickness = { pBikeDetails->track_normal.x, pBikeDetails->track_normal.y, pBikeDetails->track_normal.z };
    sVec3 line_thickness2 = { pBikeDetails->track_normal.x, pBikeDetails->track_normal.y, pBikeDetails->track_normal.z };

    if (gGameVar.raceInfo.numHumanPlayers < 2) {
        Vec3_Scale(&line_thickness, 0.2f);
        Vec3_Scale(&line_thickness2, 0.4f);

        if (cycle == 0) {
            sAIBikeDetails *pBikeDetails = CycleGetCycle(cycle)->pAIBike;

            Vec3_Copy(&gAIDEBUG_TargetNodePos[cycle], XAINodeGetPos(pBikeDetails->pTargetNode));
            Vec3_Copy(&gAIDEBUG_LastNodePos[cycle], XAINodeGetPos(pBikeDetails->pLastNode));
        }

        pCycle = CycleGetCycle(cycle);

        if (XAINodeGetNumLinks(pBikeDetails->pTargetNode) > 1) {
            if (XAINodeGetFlags(pCycle->pAIBike->pTargetNode) & AINODE_PARALLEL) {
                XAI_Debug_PS2DrawCube(&gAIDEBUG_TargetNodePos[cycle], 0xFF5500FF, AIDEBUG_NODE_SIZE, 0);
            } else {
                XAI_Debug_PS2DrawCube(&gAIDEBUG_TargetNodePos[cycle], 0xFF00FF00, AIDEBUG_NODE_SIZE, 0);
            }

            XAI_Debug_PS2DrawCube(&gAIDEBUG_LastNodePos[cycle], 0xFF00FF00, AIDEBUG_NODE_SIZE, 0);

            XAI_Debug_PS2DrawCube(&gAIDEBUG_AISplineLookAheadTargetPos[cycle], 0xFF00FF00, AIDEBUG_LOOKAT_SIZE, 0);
            XAI_Debug_PS2DrawCube(&gAIDEBUG_AISplinePos[cycle], 0xFF00FF00, AIDEBUG_LOOKAT_SIZE, 0);

            XAIDebug_PS2DrawLine(&gAIDEBUG_AISplineLookAheadTargetPos[cycle], &gAIDEBUG_BikePos[cycle], &line_thickness, 0xFF00FF00);
            XAIDebug_PS2DrawLine(&gAIDEBUG_BikePos[cycle], &gAIDEBUG_AISplinePos[cycle], &line_thickness, 0xFF00FF00);
            XAIDebug_PS2DrawLine(&gAIDEBUG_AISplinePos[cycle], &gAIDEBUG_AISplineLookAheadTargetPos[cycle], &line_thickness, 0xFF00FF00);
        } else {
            if (XAINodeGetFlags(pCycle->pAIBike->pTargetNode) & AINODE_PARALLEL) {
                XAI_Debug_PS2DrawCube(&gAIDEBUG_TargetNodePos[cycle], 0xFF5500FF, AIDEBUG_NODE_SIZE, 0);
            } else if (XAINodeGetFlags(pCycle->pAIBike->pTargetNode) & AINODE_START) {
                XAI_Debug_PS2DrawCube(&gAIDEBUG_TargetNodePos[cycle], 0xFF0000FF, AIDEBUG_NODE_SIZE, 0);
            } else {
                XAI_Debug_PS2DrawCube(&gAIDEBUG_TargetNodePos[cycle], 0xFFFF0000, AIDEBUG_NODE_SIZE, 0);
            }

            if (XAINodeGetFlags(pCycle->pAIBike->pLastNode) & AINODE_END) {
                XAI_Debug_PS2DrawCube(&gAIDEBUG_LastNodePos[cycle], 0xFFFFFFFF, AIDEBUG_NODE_SIZE, 0);
            } else {
                XAI_Debug_PS2DrawCube(&gAIDEBUG_LastNodePos[cycle], 0xFF00FFFF, AIDEBUG_NODE_SIZE, 0);
            }

            XAI_Debug_PS2DrawCube(&gAIDEBUG_AISplineLookAheadTargetPos[cycle], 0xFF00FFFF, AIDEBUG_LOOKAT_SIZE, 0);
            XAI_Debug_PS2DrawCube(&gAIDEBUG_AISplinePos[cycle], 0xFFFFFFFF, AIDEBUG_LOOKAT_SIZE, 0);

            XAIDebug_PS2DrawLine(&gAIDEBUG_AISplineLookAheadTargetPos[cycle], &gAIDEBUG_BikePos[cycle], &line_thickness, 0xFF0000FF);
            XAIDebug_PS2DrawLine(&gAIDEBUG_BikePos[cycle], &gAIDEBUG_AISplinePos[cycle], &line_thickness, 0xFFFFFFFF);
            XAIDebug_PS2DrawLine(&gAIDEBUG_AISplinePos[cycle], &gAIDEBUG_AISplineLookAheadTargetPos[cycle], &line_thickness, 0xFF00FFFF);
        }

        splineFrac = 0.1f / gAIVar.raceAIBikeDetails[cycle].node2nodeDistance;
        gSplineFrac = gAIVar.raceAIBikeDetails[cycle].splineFrac1;

        SplineStartPos.x = gAIDEBUG_LastNodePos[cycle].x;
        SplineStartPos.y = gAIDEBUG_LastNodePos[cycle].y;
        SplineStartPos.z = gAIDEBUG_LastNodePos[cycle].z;

        while (gSplineFrac < gAIVar.raceAIBikeDetails[cycle].splineFrac2) {
            gSplineFrac += splineFrac;
            if (gSplineFrac > gAIVar.raceAIBikeDetails[cycle].splineFrac2) {
                gSplineFrac = gAIVar.raceAIBikeDetails[cycle].splineFrac2;
            }

            SplineGetPos(gAIVar.raceAIBikeDetails[cycle].pCurrSpline, &splinePos, gSplineFrac);
            XAIDebug_PS2DrawLine(&SplineStartPos, &splinePos, &line_thickness2, 0xFFFF5555);
            Vec3_Copy(&SplineStartPos, &splinePos);
        }

        gSplineFrac = 0.0f;
    }
}

/*
================
XAIDebug_PS2SplineRender

Goes through all splines, and draws what the bike that is watched does
================
*/
void XAIDebug_PS2SplineRender(void)
{
    int i;
    int j;
    sVec3 splinePos;    // unused in the original as well
    sVec3 dir;    // unused in the original as well
    sVec3 pos;
    float t;

    if (gAIVar.dShowSplines) {
        XBlendFunc(0, X_BLEND_NONE);

        GetTimeMS();    // the time isn't used

        for (i = 0; i < gNumberOfSplines; i++) {
            sVec3 line_thickness = { 0.0f, 0.1f, 0.0f };
            sVec3 splineOldPos;    // unused in the original as well
            sVec3 dir;
            sVec3 SplineStartPos;    // unused in the original as well

            for (j = 0; j < gSplineList[i]->numKnots; j++) {
                if (gSplineList[i]->flags & 1) {
                    t = (float) j / gSplineList[i]->numKnots;
                } else {
                    t = (float) j / (gSplineList[i]->numKnots - 1);
                }

                // nothing draws the points in the release
                SplineGetPos(gSplineList[i], &pos, t);
                XAISplineGetUpVector(gSplineList[i], t, &dir);
                Vec3_AddEq(&dir, &pos);
            }
        }
    }

    gSplineFrac = 0.0f;

    if (gAIVar.dShowAIBikeInfo) {
        XAI_RenderSplineAIInfo();
    }
}

/*
================
XAIDebugNodeRenderAll

Draws the splines if the level has nodes
================
*/
void XAIDebugNodeRenderAll(void)
{
    sAINodes *pAINodes = gAIVar.pAINodes;

    if (pAINodes) {
        XAINodeGetFlaggedNode(AINODE_START);    // the node isn't used

        XAIDebug_PS2SplineRender();
    }
}

/*
================
XAIDebugBikeRender

Does nothing in the release
================
*/
void XAIDebugBikeRender(sVec3 *pPos, sMat33 *pOrientation)
{
}

/*
================
XAINearestPlayerDistance

Always 0 in this release
================
*/
f32 XAINearestPlayerDistance(int cycle)
{
    return 0.0f;
}

/*
================
XAIPhysicsSplineHandover

Makes a bike find its spline again
================
*/
void XAIPhysicsSplineHandover(int cycle)
{
    sAIBikeDetails *pBikeDetails;

    pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    pBikeDetails->pLastSpline = NULL;
}

/*
================
XAIPhysicsCheckSplineHandover

The same as XAIPhysicsSplineHandover
================
*/
void XAIPhysicsCheckSplineHandover(int cycle)
{
    sAIBikeDetails *pBikeDetails;

    pBikeDetails = &gAIVar.raceAIBikeDetails[cycle];

    pBikeDetails->pLastSpline = NULL;
}

/*
================
ScriptFnChangeBikeILT

Does nothing in this release
================
*/
s32 ScriptFnChangeBikeILT(sScriptParameters *pParams)
{
    return 1;
}
