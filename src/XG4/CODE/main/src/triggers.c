// triggers.c -- spheres in a level that start an animation, a sound or another fog

#include "common.h"
#include "maths/inc/vecmat.h"
#include "cycle.h"
#include "xg4camera.h"
#include "maths/inc/maths.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "utility.h"
#include "xai.h"

sStartRobot *pStartRobot;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
distPtSphereSquared

The square of the distance to the centre of a sphere, less the square of its radius: negative inside the sphere
================
*/
f32 distPtSphereSquared(sVec3 *pPt, sColSphereWithSquaredRadius *pSphere)
{
    sVec3 v;

    Vec3_Sub(&v, pPt, &pSphere->pos);

    return Vec3_LenSquared(&v) - pSphere->r_2;
}

/*
================
TriggerUpdate

Checks all triggers of the level
================
*/
void TriggerUpdate(void)
{
    s32 n;
    sTriggerData *pTrigData;

    pTrigData = gLevelVar.pLevelRes->pTriggerData;

    if (pTrigData) {
        SoundPreTriggerUpdate();

        for (n = 0; n < pTrigData->numTriggers; n++) {
            sTrigger *pTrig;

            pTrig = pTrigData->ppTriggers[n];

            if (pTrig->triggerType == AUDIO) {
                SoundProcessTrigger(pTrig);
            } else if (pTrig->triggerType == ANIMATION) {
                TriggerProcessAnimTrigger(pTrig, n);
            } else if (pTrig->triggerType == TRIGGER_FOG) {
                TriggerProcessFogTrigger(pTrig, n);
            }
        }

        SoundPostTriggerUpdate();
    }
}

/*
================
TriggerLevelTerm

Ends the triggers with sounds
================
*/
void TriggerLevelTerm(void)
{
    s32 n;
    sTriggerData *pTrigData;

    pTrigData = gLevelVar.pLevelRes->pTriggerData;

    if (pTrigData) {
        for (n = 0; n < pTrigData->numTriggers; n++) {
            sTrigger *pTrig;

            pTrig = pTrigData->ppTriggers[n];

            if (pTrig->triggerType == AUDIO) {
                SoundTriggerTerm(pTrig);
            }
        }
    }
}

/*
================
TriggerProcessAnimTrigger

Starts or stops the trigger's animations when a player's bike enters the sphere in one of the listed laps
================
*/
void TriggerProcessAnimTrigger(sTrigger *pTrigger, s32 iD)
{
    u32 n;
    u32 delay;
    u32 k;
    sVec3 v;
    sVec3 checkPos;
    sCycle *pCycle;
    u32 lap;
    bool gogogo;

    for (n = 0; n < CycleGetNumCycles(); n++) {
        pCycle = CycleGetCycle(n);

        if (pCycle->pPlayer->playerType == PLAYER_HUMAN && pCycle->status.alive != CYCLE_DEAD) {
            checkPos = pCycle->pos;
            lap = gAIVar.raceAIBikeDetails[n].lapNo;

            if (pTrigger->shape == SPHERE) {
                Vec3_Sub(&v, &checkPos, &pTrigger->sphere.pos);

                if (distPtSphereSquared(&checkPos, &pTrigger->sphere) < 0.0f) {
                    if (!pTrigger->anm.status) {
                        DebugPrintf(0x40000, "TRIGGER: hit, (cycle %d)\n", n);
                        pTrigger->anm.status = (u32) pCycle;

                        gogogo = false;

                        if (lap < 6) {
                            if (pTrigger->anm.Laps[lap - 1]) {
                                if (!pTrigger->anm.RandomLap) {
                                    gogogo = true;
                                    DebugPrintf(0x40000, "TRIGGER %d: This Lap is legit, trigger activated\n", iD);
                                } else if (lap == pTrigger->anm.TheChosenOne) {
                                    gogogo = true;
                                    DebugPrintf(0x40000, "TRIGGER %d: This Lap is the chosen one, trigger activated\n", iD);
                                } else {
                                    DebugPrintf(0x40000, "TRIGGER %d: This Lap is not the chosen one, trigger not activated\n", iD);
                                }
                            } else {
                                DebugPrintf(0x40000, "TRIGGER %d: This is not a listed lap, trigger not activated\n", iD);
                            }
                        }

                        if (gogogo) {
                            sTRIGGERANIMDATA *pTData;
                            sAnimCtrl *pAnimCtrl;

                            pTData = pTrigger->anm.pTAnim;
                            delay = RandomGetNDRange2(0, pTrigger->anm.RandomDelay);

                            for (k = 0; k < pTrigger->anm.numberOfAffs; k++) {
                                pAnimCtrl = pTData[k].pAnimCtrl;

                                if (pAnimCtrl) {
                                    switch (pTrigger->anm.Type) {
                                    case TriggerStop:
                                        pAnimCtrl->triggerStatus = triggerStop;
                                        DebugPrintf(0x40000, "TRIGGER %d %d: changing anim status to STOP\n", iD, k);
                                        break;
                                    case TriggerStartThenLoopForever:
                                        if (pAnimCtrl->triggerStatus) {
                                            pAnimCtrl->triggerStatus = triggerNone;
                                            pAnimCtrl->frameStartTime = gGameVar.gameTimeMS + delay;
                                            pAnimCtrl->loop = 0;
                                            DebugPrintf(0x40000,
                                                    "TRIGGER %d %d: changing anim status to START then loop forever, delay set to %d MS\n",
                                                    iD, k, delay);
                                        }
                                        break;
                                    case TriggerStartThenStopOnceOnly:
                                        if (pAnimCtrl->triggerStatus) {
                                            pAnimCtrl->triggerStatus = triggerNone;
                                            pAnimCtrl->frameStartTime = gGameVar.gameTimeMS + delay;
                                            pAnimCtrl->loop = 1;
                                            DebugPrintf(0x40000,
                                                    "TRIGGER %d %d: changing anim status to START then stop once only, delay set to %d MS\n",
                                                    iD, k, delay);
                                        }
                                        break;
                                    }
                                }
                            }
                        }
                    }
                } else {
                    if (pTrigger->anm.status == (u32) pCycle) {
                        pTrigger->anm.status = 0;
                        DebugPrintf(0x40000, "TRIGGER %d: exit, (cycle %d)\n", iD, n);
                    }
                }
            }
        }
    }
}

/*
================
TriggerProcessFogTrigger

Changes the fog of a camera that enters the sphere: the further it gets from the child's sphere, the more
================
*/
void TriggerProcessFogTrigger(sTrigger *pTrigger, s32 iD)
{
    sFOGCONTROL *pFogControl;
    sVec3 *checkPos;
    sVec3 v;
    u32 n;
    f32 dist;
    bool setDist;
    sWorldRenderClass *pWorldRender;

    pWorldRender = &gWorldRender;

    for (n = 0; n < 2; n++) {
        if (XG4CameraActive(n) == true) {
            checkPos = XG4CameraGetPos(n);

            if (pTrigger->shape == SPHERE) {
                setDist = false;
                pFogControl = &pWorldRender->FogControl[n];

                if (pFogControl->activeTrigger == (u32) pTrigger) {
                    Vec3_Sub(&v, checkPos, &pTrigger->childSphere.pos);
                    dist = distPtSphereSquared(checkPos, &pTrigger->childSphere);

                    if (dist < 0.0f) {
                        pFogControl->activeTrigger = 0;
                    } else {
                        setDist = true;
                    }
                } else {
                    Vec3_Sub(&v, checkPos, &pTrigger->sphere.pos);
                    dist = distPtSphereSquared(checkPos, &pTrigger->sphere);

                    if (dist < 0.0f) {
                        if (!pFogControl->activeTrigger) {
                            setDist = true;
                            DebugPrintf(0x40000, "FOG TRIGGER: hit, (camera %d)\n", n);

                            switch (pTrigger->fog.Type) {
                            case FogTriggerSet:
                                pFogControl->trigger.red = pTrigger->fog.Red;
                                pFogControl->trigger.green = pTrigger->fog.Green;
                                pFogControl->trigger.blue = pTrigger->fog.Blue;
                                pFogControl->trigger.start = pTrigger->fog.StartDistance;
                                pFogControl->trigger.end = pTrigger->fog.EndDistance;
                                pFogControl->trigger.density = pTrigger->fog.Density;

                                pFogControl->from = pFogControl->current;

                                pFogControl->delta.density = pFogControl->current.density - pFogControl->trigger.density;
                                pFogControl->delta.start = pFogControl->current.start - pFogControl->trigger.start;
                                pFogControl->delta.end = pFogControl->current.end - pFogControl->trigger.end;
                                pFogControl->delta.red = pFogControl->current.red - pFogControl->trigger.red;
                                pFogControl->delta.green = pFogControl->current.green - pFogControl->trigger.green;
                                pFogControl->delta.blue = pFogControl->current.blue - pFogControl->trigger.blue;

                                pFogControl->stylee = 1;
                                DebugPrintf(0x40000, "FOG TRIGGER: setting fog\n");
                                break;
                            case FogTriggerReset:
                                pFogControl->from = pFogControl->current;

                                pFogControl->delta.density = pFogControl->current.density - pFogControl->def.density;
                                pFogControl->delta.start = pFogControl->current.start - pFogControl->def.start;
                                pFogControl->delta.end = pFogControl->current.end - pFogControl->def.end;
                                pFogControl->delta.red = pFogControl->current.red - pFogControl->def.red;
                                pFogControl->delta.green = pFogControl->current.green - pFogControl->def.green;
                                pFogControl->delta.blue = pFogControl->current.blue - pFogControl->def.blue;

                                pFogControl->stylee = 0;
                                DebugPrintf(0x40000, "FOG TRIGGER: resetting fog to default\n");
                                break;
                            }
                        }
                        pFogControl->activeTrigger = (u32) pTrigger;
                    }
                }

                if (setDist) {
                    Vec3_Sub(&v, checkPos, &pTrigger->childSphere.pos);
                    dist = Vec3_Len(&v) - pTrigger->childSphere.r;

                    if (dist > pTrigger->fog.distTrigger2Trigger) {
                        dist = pTrigger->fog.distTrigger2Trigger;
                    } else if (dist < 0.0f) {
                        dist = 0.0f;
                    }

                    if (pTrigger->fog.distTrigger2Trigger != 0.0f) {
                        pWorldRender->FogControl[n].dist = dist / pTrigger->fog.distTrigger2Trigger;
                    }
                }
            }
        }
    }
}

/*
================
TriggerAttachThisAnim

Tells the triggers that belong to an animation which control it has. The animation waits for them from then on
================
*/
void TriggerAttachThisAnim(sAnimCtrl *pAnimCtrl, sAnimData *pAnimData)
{
    s32 n;
    s32 j;
    sTriggerData *pTrigData;

    pTrigData = gLevelVar.pLevelRes->pTriggerData;

    if (pTrigData) {
        for (n = 0; n < pTrigData->numTriggers; n++) {
            sTrigger *pTrig;

            pTrig = pTrigData->ppTriggers[n];

            if (pTrig->triggerType == ANIMATION) {
                sTRIGGERANIMDATA *pTData;

                pTData = pTrig->anm.pTAnim;

                for (j = 0; j < pTrig->anm.numberOfAffs; j++) {
                    if (pTData[j].pAnimData == pAnimData) {
                        pTData[j].pAnimCtrl = pAnimCtrl;
                        pAnimCtrl->triggerStatus = triggerHolding;
                    }
                }
            }
        }
    }
}

/*
================
TriggersFogDefault

Takes the fog of the level as the default
================
*/
void TriggersFogDefault(void)
{
    s32 n;
    sWorldRenderClass *pWorldRender;
    sFOGCONTROL *pFogControl;

    pWorldRender = &gWorldRender;

    for (n = 0; n < 2; n++) {
        pFogControl = &pWorldRender->FogControl[n];
        pFogControl->def.density = pWorldRender->fogDensity;
        pFogControl->def.start = pWorldRender->fogStart;
        pFogControl->def.end = pWorldRender->fogEnd;
        pFogControl->def.red = pWorldRender->fogRed;
        pFogControl->def.green = pWorldRender->fogGreen;
        pFogControl->def.blue = pWorldRender->fogBlue;
        pFogControl->def.type = pWorldRender->fogType;
    }
}

/*
================
TriggersInit

Puts back all triggers. With mode set, those that work in one lap only choose a new one
================
*/
void TriggersInit(bool mode)
{
    s32 n;
    s32 j;
    sTriggerData *pTrigData;
    sWorldRenderClass *pWorldRender;
    sFOGCONTROL *pFogControl;

    pTrigData = gLevelVar.pLevelRes->pTriggerData;
    pWorldRender = &gWorldRender;

    TriggersFogDefault();
    IntroTextStart();

    for (n = 0; n < 2; n++) {
        pFogControl = &pWorldRender->FogControl[n];
        pFogControl->current = pFogControl->def;
        pFogControl->activeTrigger = 0;
        pFogControl->stylee = 0;
        pFogControl->dist = 0.0f;
    }

    if (pTrigData) {
        for (n = 0; n < pTrigData->numTriggers; n++) {
            sTrigger *pTrig;

            pTrig = pTrigData->ppTriggers[n];

            if (pTrig->triggerType == ANIMATION) {
                sTRIGGERANIMDATA *pTData;

                pTData = pTrig->anm.pTAnim;

                for (j = 0; j < pTrig->anm.numberOfAffs; j++) {
                    if (pTData[j].pAnimCtrl) {
                        pTData[j].pAnimCtrl->triggerStatus = triggerHolding;
                        DebugPrintf(0x40000, "TRIGGER %d %d: Trigger control anim reset...\n", n, j);
                    }
                }

                pTrig->anm.status = 0;

                if (pTrig->anm.RandomLap && mode) {
                    u32 lapCount;
                    u32 lapChoice[5];
                    u32 i;

                    DebugPrintf(0x40000, "TRIGGER: Random Trigger found, choosing a lap from...");
                    lapCount = 0;

                    for (i = 0; i < 5; i++) {
                        if (pTrig->anm.Laps[i]) {
                            DebugPrintf(0x40000, " %d ", i + 1);
                            lapChoice[lapCount] = i + 1;
                            lapCount++;
                        }
                    }

                    if (lapCount) {
                        DebugPrintf(0x40000, "\nTRIGGER: we have %d choices, ", lapCount);
                        pTrig->anm.TheChosenOne = lapChoice[RandomGetNDRange2(0, lapCount - 1)];
                        DebugPrintf(0x40000, "we chose %d\n", pTrig->anm.TheChosenOne);
                    } else {
                        DebugPrintf(0x40000, "\nERROR: we found no lap choices\n");
                    }
                }
            } else if (pTrig->triggerType == TRIGGER_FOG) {
                sVec3 v;

                Vec3_Sub(&v, &pTrig->sphere.pos, &pTrig->childSphere.pos);
                pTrig->fog.distTrigger2Trigger = Vec3_Len(&v) - pTrig->childSphere.r;
            }
        }
    }
}

/*
================
StartRobotInit

Loads the robot of the start
================
*/
void StartRobotInit(void)
{
    pStartRobot = NULL;
    ResLoad("STARTROB.SGA", (void **) &pStartRobot, 0xFFFFFFFF);
}

/*
================
StartRobotTerm

Frees it
================
*/
void StartRobotTerm(void)
{
    ResFree((void **) &pStartRobot);
    pStartRobot = NULL;
}
