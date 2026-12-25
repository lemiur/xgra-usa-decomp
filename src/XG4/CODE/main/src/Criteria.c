// Criteria.c -- the task that a player has in a race, and the points of the championships

#include "common.h"
#include "cycle.h"

f32 PRIORITY_HIGH_SPEED = 0.75f;
u32 PRIORITY_BEST_LAP = 1000;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
Criteria_NemesisInit

Makes a player whose task is to destroy a rider the nemesis of that rider
================
*/
void Criteria_NemesisInit(void)
{
    u32 i;

    for (i = 0; i < gPlayerVar.numHumanPlayers; i++) {
        sCycle *pCycle = CycleGetCycle(i);

        if (pCycle->nemesis >= 0) {
            CycleGetCycle(pCycle->criteria.info.value.target.U32)->nemesis = pCycle->cycleNo;
        }
    }
}

/*
================
Criteria_Init

Starts the task of a bike anew
================
*/
void Criteria_Init(sCycle *pCycle)
{
    sCriteria *criteria = &pCycle->criteria;

    pCycle->nemesis = -1;

    if (show_all_hud_componants) {
        criteria->info.task = CRITERIA_SPEED;
        pCycle->criteria.info.value.target.U32 = 0;
    }

    if (pCycle->criteria.info.task & CRITERIA_DESTROY_RIDER) {
        pCycle->nemesis = pCycle->criteria.info.value.target.U32;
    }

    criteria->objectives = criteria->info.task;
    criteria->info.value.current.U32 = 0;
    pCycle->criteria.inRangeTimer = 0.0f;
    pCycle->criteria.inRange = 0;
    pCycle->criteria.status = CRIT_STATUS_NOT_COMPLETE;
    pCycle->criteria.nearest = -1;
}

/*
================
Criteria_DecrementInRangeTimer

Counts the timer of the task's display down
================
*/
void Criteria_DecrementInRangeTimer(sCycle *pCycle)
{
    if (pCycle->criteria.inRangeTimer > 0.0f) {
        pCycle->criteria.inRangeTimer -= 1.0f;
    }
}

f32 CRIT_INRANGE_DISTANCE = 36000.0f;
f32 CRIT_INRANGETIMER = 20.0f;
f32 CRIT_COMPLETETIMER = 50.0f;
f32 CRIT_COMPLETE_FADETIME = 10.0f;
f32 CRIT_COMPLETETIMER_FADEIN = 40.0f;
f32 CRIT_COMPLETETIMER_FADEOUT = 10.0f;
f32 CRIT_BESTLAP_TIMER = 100.0f;

/*
================
CriteriaCheckStatus

Whether the task is completed. It is shown as completed until the timer has run out
================
*/
u8 CriteriaCheckStatus(sCycle *pCycle)
{
    if (pCycle->criteria.status == CRIT_STATUS_COMPLETE) {
        if (pCycle->criteria.inRangeTimer <= 0.0f) {
            pCycle->criteria.status = CRIT_STATUS_NOT_COMPLETE;
            pCycle->criteria.info.inRangeFlag = 0;
        }
        return 1;
    }
    return 0;
}

u32 PRIORITY_LOW = 100;

/*
================
Criteria_CheckInRange

Looks whether what the task is about is near the bike, so that the screen shows the task
================
*/
void Criteria_CheckInRange(sCycle *pCycle)
{
    if (CriteriaCheckStatus(pCycle)) {
        return;
    }

    if (pCycle->criteria.objectives) {
        pCycle->criteria.info.inRangeFlag = 0;

        if (pCycle->criteria.info.task & pCycle->criteria.objectives) {
            switch (pCycle->criteria.info.task) {
            case CRITERIA_DESTROY_TEAM: {
                u32 target;

                if (pCycle->team == pCycle->criteria.info.value.target.U32) {
                    pCycle->criteria.objectives &= ~CRITERIA_DESTROY_TEAM;
                }
                for (target = 0; target < CycleGetNumCycles(); target++) {
                    sCycle *pTarget = CycleGetCycle(target);

                    if (pTarget->team != pCycle->team) {
                        if (pTarget->team == pCycle->criteria.info.value.target.U32) {
                            if (!pCycle->status.alive) {
                                if (pCycle->pAIBike->bike2bike[target].sqDist < CRIT_INRANGE_DISTANCE) {
                                    if (!pCycle->criteria.inRange) {
                                        pCycle->criteria.inRangeTimer = CRIT_INRANGETIMER;
                                    }
                                    pCycle->criteria.inRange = 1;
                                    pCycle->criteria.info.inRangeFlag = 1;
                                }
                            }
                        }
                    }
                }
                break;
            }
            case CRITERIA_DESTROY_RIDER:
                if (pCycle->pAIBike->bike2bike[pCycle->criteria.info.value.target.U32].sqDist < CRIT_INRANGE_DISTANCE) {
                    if (!pCycle->criteria.inRange) {
                        pCycle->criteria.inRangeTimer = CRIT_INRANGETIMER;
                    }
                    pCycle->criteria.inRange = 1;
                    pCycle->criteria.info.inRangeFlag = 1;
                }
                break;
            case CRITERIA_DESTROY_RIDERS: {
                u32 inRange = 0;
                u32 i;

                for (i = 0; i < gGameVar.raceInfo.numTotalPlayers; i++) {
                    if (i != pCycle->cycleNo) {
                        if (pCycle->pAIBike->bike2bike[i].sqDist < CRIT_INRANGE_DISTANCE) {
                            inRange = 1;
                            break;
                        }
                    }
                }
                if (inRange) {
                    if (!pCycle->criteria.inRange) {
                        pCycle->criteria.inRangeTimer = CRIT_INRANGETIMER;
                    }
                    pCycle->criteria.inRange = 1;
                    pCycle->criteria.info.inRangeFlag = 1;
                }
                break;
            }
            case CRITERIA_BEST_LAP:
            case CRITERIA_BEST_RACE:
                pCycle->criteria.inRange = 1;
                pCycle->criteria.info.inRangeFlag = 1;
                break;
            case CRITERIA_BEAT_TEAM:
            case CRITERIA_BEAT_RIDER:
            case CRITERIA_DESTROY_OBJECTS:
            case CRITERIA_DESTROY_ADVERTS:
            case CRITERIA_UNUSED:
            case CRITERIA_PLACE:
                pCycle->criteria.inRange = 1;
                pCycle->criteria.info.inRangeFlag = 1;
                break;
            case CRITERIA_SPEED:
                if (!pCycle->criteria.inRange) {
                    pCycle->criteria.inRangeTimer = CRIT_INRANGETIMER;
                }
                pCycle->criteria.inRange = 1;
                pCycle->criteria.info.inRangeFlag = 1;
                break;
            }
        }
    }

    if (pCycle->criteria.info.inRangeFlag) {
        return;
    }
    if (pCycle->criteria.inRange) {
        pCycle->criteria.inRangeTimer = CRIT_INRANGETIMER;
    }
    pCycle->criteria.inRange = 0;
}

/*
================
CriteriaComplete

The task is done, and the bike's computer says so
================
*/
void CriteriaComplete(sCycle *pCycle, u32 task, u32 flag)
{
    if (pCycle->criteria.objectives) {
        pCycle->criteria.objectives = 0;
        pCycle->criteria.status = CRIT_STATUS_COMPLETE;
        pCycle->criteria.inRange = 1;
        pCycle->criteria.inRangeTimer = CRIT_COMPLETETIMER;
        pCycle->criteria.info.task = 0;
        pCycle->criteria.info.FEcomplete = 1;

        SoundBikeComputerSay(0, true, false);
    }
}

/*
================
Criteria_UpdateKills

Counts a kill of this bike for its task. CycleKill passes the bike's own number as who, so the bike has nobody to attack for now
================
*/
void Criteria_UpdateKills(sCycle *pCycle, u32 who)
{
    pCycle->status.kills++;

    switch (pCycle->criteria.info.task) {
    case CRITERIA_KILLS:
        Criteria_Update(pCycle, CRITERIA_KILLS);
        break;
    case CRITERIA_DESTROY_TEAM:
        Criteria_Update(pCycle, CRITERIA_DESTROY_TEAM);
        break;
    case CRITERIA_DESTROY_RIDER:
        Criteria_Update(pCycle, CRITERIA_DESTROY_RIDER);
        break;
    case CRITERIA_DESTROY_RIDERS:
        Criteria_Update(pCycle, CRITERIA_DESTROY_RIDERS);
        break;
    }

    if (who < gGameVar.raceInfo.numTotalPlayers) {
        CycleGetCycle(who)->status.currentlyAttacking = -1;
    }

    if (pCycle->items.whichPrimary != ITEM_NONE) {
        if (pCycle->cycleNo < gGameVar.raceInfo.numHumanPlayers) {
            if (pCycle->items.level < 2) {
                gAIVar.raceAIBikeDetails[pCycle->cycleNo].weaponUpdgradeTimer = gGameVar.gameTimeMS;
            }
        }
    }
}

/*
================
Criteria_UpdateDestructableObjects

Counts a part of the scenery that a player has destroyed for the player's task
================
*/
void Criteria_UpdateDestructableObjects(s32 who, sDestructEntry *pEntry)
{
    sCycle *pCycle;

    if (who < (s32) gGameVar.raceInfo.numHumanPlayers) {
        if (pEntry->criteria) {
            pCycle = CycleGetCycle(who);
            switch (pEntry->type) {
            case 1:
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                if (pCycle->criteria.info.task == CRITERIA_DESTROY_OBJECTS) {
                    Criteria_Update(pCycle, CRITERIA_DESTROY_OBJECTS);
                }
                break;
            case 0:
                if (pCycle->criteria.info.task == CRITERIA_DESTROY_ADVERTS) {
                    Criteria_Update(pCycle, CRITERIA_DESTROY_ADVERTS);
                }
                break;
            }
        }
    }
}

/*
================
CriteriaGetTask

The task of a bike if it is this one, otherwise NULL
================
*/
sCriteriaInfo *CriteriaGetTask(sCycle *pCycle, u32 flag)
{
    sCriteriaInfo *info = NULL;

    if (pCycle->criteria.info.task == flag) {
        info = &pCycle->criteria.info;
    }
    return info;
}

/*
================
Criteria_InitTargetValues

Sets what the task asks for: a time of minutes and seconds, or a number
================
*/
void Criteria_InitTargetValues(sCycle *pCycle, u8 param1, u8 param2)
{
    switch (pCycle->criteria.objectives) {
    case CRITERIA_BEST_LAP:
    case CRITERIA_BEST_RACE:
        pCycle->criteria.info.value.target.U32 = (param1 * 60 + param2) * 1000;
        break;
    default:
        pCycle->criteria.info.value.target.U32 = param1;
        break;
    }
    pCycle->criteria.info.value.current.U32 = 0;
}

/*
================
CriteriaGetHighSpeedTarget

The speed that a task asks for
================
*/
u32 CriteriaGetHighSpeedTarget(u32 index)
{
    switch (index) {
    case 0: return 690;
    case 1: return 800;
    case 2: return 780;
    default: return 800;
    }
}

/*
================
Criteria_Update

Something has happened that counts for the task flag. Returns whether the task of the bike is done
================
*/
u8 Criteria_Update(sCycle *pCycle, u32 flag)
{
    sCriteriaInfo *info;

    if (pCycle->cycleNo >= gGameVar.raceInfo.numHumanPlayers) {
        return 0;
    }
    if (!pCycle->criteria.objectives) {
        return 1;
    }
    if (!(pCycle->criteria.objectives & flag)) {
        return 0;
    }

    info = CriteriaGetTask(pCycle, flag);

    switch (flag) {
    case CRITERIA_BEST_LAP:
        if (Criteria_BestLap(pCycle->cycleNo, info)) {
            CriteriaComplete(pCycle, 0, CRITERIA_BEST_LAP);
        }
        break;
    case CRITERIA_BEST_RACE:
        if (Criteria_BestRace(pCycle->cycleNo, info)) {
            CriteriaComplete(pCycle, 0, CRITERIA_BEST_RACE);
        }
        break;
    case CRITERIA_PLACE:
        if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].racePos < (s32) info->value.target.U32) {
            CriteriaComplete(pCycle, 0, CRITERIA_PLACE);
        }
        break;
    case CRITERIA_JUMP: {
        u32 airbornTime = gGameVar.gameTimeMS - gAIVar.raceAIBikeDetails[pCycle->cycleNo].jump.startTime;

        if (airbornTime > info->value.target.U32) {
            CriteriaComplete(pCycle, 0, CRITERIA_JUMP);
        }
        break;
    }
    case CRITERIA_KILLS:
        info->value.current.U32++;
        if (info->value.current.U32 == info->value.target.U32) {
            CriteriaComplete(pCycle, 0, CRITERIA_KILLS);
        }
        break;
    case CRITERIA_SPEED: {
        f32 speed;

        speed = pCycle->physics.speed * 225.0f;
        info->value.current.U32 = speed * gPhysicsVar.physicsMPHScale;
        if (info->value.current.U32 > CriteriaGetHighSpeedTarget(info->value.target.U32)) {
            CriteriaComplete(pCycle, 0, CRITERIA_SPEED);
        }
        break;
    }
    case CRITERIA_FINISH:
        CriteriaComplete(pCycle, 0, CRITERIA_FINISH);
        break;
    case CRITERIA_BEAT_TEAM:
        if (CriteriaBeatTeam(pCycle)) {
            CriteriaComplete(pCycle, 0, CRITERIA_BEAT_TEAM);
        }
        break;
    case CRITERIA_BEAT_RIDER:
        if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].racePos
                < gAIVar.raceAIBikeDetails[info->value.target.U32].racePos) {
            CriteriaComplete(pCycle, 0, CRITERIA_BEAT_RIDER);
        }
        break;
    case CRITERIA_DESTROY_TEAM:
        if (CriteriaDestroyTeam(pCycle)) {
            CriteriaComplete(pCycle, 0, CRITERIA_DESTROY_TEAM);
        }
        break;
    case CRITERIA_DESTROY_RIDER:
        if (CycleGetCycle(info->value.target.U32)->status.whoKilledMe == pCycle->cycleNo) {
            CriteriaComplete(pCycle, 0, CRITERIA_DESTROY_RIDER);
        }
        break;
    case CRITERIA_DESTROY_RIDERS:
        info->value.current.U32++;
        if (info->value.current.U32 == info->value.target.U32) {
            CriteriaComplete(pCycle, 0, CRITERIA_DESTROY_RIDERS);
        }
        break;
    case CRITERIA_DESTROY_OBJECTS:
        info->value.current.U32++;
        if (info->value.current.U32 >= info->value.target.U32) {
            CriteriaComplete(pCycle, 0, CRITERIA_DESTROY_OBJECTS);
        }
        break;
    case CRITERIA_DESTROY_ADVERTS:
        info->value.current.U32++;
        if (info->value.current.U32 >= info->value.target.U32) {
            CriteriaComplete(pCycle, 0, CRITERIA_DESTROY_ADVERTS);
        }
        break;
    case CRITERIA_UNUSED:
        info->value.current.U32++;
        if (info->value.current.U32 >= info->value.target.U32) {
            CriteriaComplete(pCycle, 0, CRITERIA_UNUSED);
        }
        break;
    }

    return pCycle->criteria.objectives == 0;
}

/*
================
Criteria_CheckTasks

Looks at the end of the race whether the task is done
================
*/
u8 Criteria_CheckTasks(u32 cycle)
{
    sCycle *pCycle = CycleGetCycle(cycle);

    if (pCycle->criteria.objectives) {
        if (Criteria_Update(pCycle, CRITERIA_BEST_LAP)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_BEST_RACE)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_PLACE)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_FINISH)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_BEAT_TEAM)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_BEAT_RIDER)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_DESTROY_TEAM)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_DESTROY_RIDER)) {
            return 1;
        }
        if (Criteria_Update(pCycle, CRITERIA_DESTROY_RIDERS)) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/*
================
Criteria_BestLap

Whether the last lap was quick enough
================
*/
u8 Criteria_BestLap(u32 cycle, sCriteriaInfo *info)
{
    sCycle *pCycle = CycleGetCycle(cycle);

    if (pCycle->criteria.objectives & CRITERIA_BEST_LAP) {
        u32 currtime = gGameVar.gameTimeMS;
        u32 laptime = currtime - gAIVar.raceAIBikeDetails[cycle].lapStartTime;

        if (laptime < info->value.target.U32 * 1000) {
            Criteria_DebugRestartClock(pCycle, 0);
            return 1;
        }
        info->value.current.U32 = laptime;
        gAIVar.raceAIBikeDetails[cycle].lapStartTime = currtime;
    }
    Criteria_DebugRestartClock(pCycle, 0);
    return 0;
}

/*
================
Criteria_BestRace

Whether the race was quick enough. The target is what it may take beyond 100 seconds
================
*/
u8 Criteria_BestRace(u32 cycle, sCriteriaInfo *info)
{
    sCycle *pCycle = CycleGetCycle(cycle);

    if (pCycle->criteria.objectives & CRITERIA_BEST_RACE) {
        u32 currtime = gGameVar.gameTimeMS;
        u32 racetime = currtime - gAIVar.raceAIBikeDetails[cycle].raceStartTime;

        if (racetime < (info->value.target.U32 + 100) * 1000) {
            Criteria_DebugRestartClock(pCycle, 0);
            return 1;
        }
    }
    Criteria_DebugRestartClock(pCycle, 0);
    return 0;
}

/*
================
CriteriaBeatTeam

Whether the player is ahead of all riders of the team
================
*/
u8 CriteriaBeatTeam(sCycle *pPlayer)
{
    u32 i;

    if (pPlayer->criteria.info.task != CRITERIA_BEAT_TEAM) {
        return 0;
    }

    for (i = 0; i < CycleGetNumCycles(); i++) {
        sCycle *pCycle = CycleGetCycle(i);

        if (pCycle->team == pPlayer->criteria.info.value.target.U32) {
            sAIBikeDetails *pBikeDetails = &gAIVar.raceAIBikeDetails[i];

            if (pBikeDetails->racePos < gAIVar.raceAIBikeDetails[pPlayer->cycleNo].racePos) {
                return 0;
            }
        }
    }
    return 1;
}

/*
================
CriteriaDestroyTeam

Whether all riders of the team are destroyed at this moment
================
*/
u8 CriteriaDestroyTeam(sCycle *pPlayer)
{
    u32 i;

    if (pPlayer->criteria.info.task != CRITERIA_DESTROY_TEAM) {
        return 0;
    }

    for (i = 0; i < CycleGetNumCycles(); i++) {
        sCycle *pCycle = CycleGetCycle(i);

        if (pCycle->team == pPlayer->criteria.info.value.target.U32) {
            if (!pCycle->status.alive) {
                return 0;
            }
        }
    }
    return 1;
}

/*
================
Criteria_DebugRestartClock

Does nothing in the release
================
*/
void Criteria_DebugRestartClock(sCycle *pCycle, u32 stopClock)
{
}

/*
================
Ranking_UpdateChampionshipPoints

Adds the points for the place of a bike to its championship
================
*/
void Ranking_UpdateChampionshipPoints(u32 cycle, u32 c_ship, eRaceSubType race_type)
{
    sCycle *pCycle = CycleGetCycle(cycle);
    u32 racePos = gAIVar.raceAIBikeDetails[pCycle->cycleNo].racePos;

    pCycle->rankingPoints.currChampionship[c_ship]
            += gGameVar.pCoreRes->pTierInfo->pRaceType[race_type]->point_tables[racePos - 1];

    if (pCycle->rankingPoints.lastChampionship[c_ship] < pCycle->rankingPoints.currChampionship[c_ship]) {
        pCycle->rankingPoints.lastChampionship[c_ship] = pCycle->rankingPoints.currChampionship[c_ship];
    }
}

/*
================
Ranking_InitPointsNewTier

Clears the points of all championships
================
*/
void Ranking_InitPointsNewTier(sCycle *pCycle, u32 tier)
{
    u32 i;

    pCycle->rankingPoints.tier_total = 0;

    for (i = 0; i < 6; i++) {
        pCycle->rankingPoints.currChampionship[i] = 0;
        pCycle->rankingPoints.lastChampionship[i] = 0;
    }
}

/*
================
Ranking_GetTierTotal

Adds up the points of the championships of a tier
================
*/
u32 Ranking_GetTierTotal(sCycle *pCycle, u32 tier)
{
    u32 i;

    pCycle->rankingPoints.tier_total = 0;

    for (i = 0; i < gGameVar.pCoreRes->pTierInfo->tier[tier]->numChampionships; i++) {
        pCycle->rankingPoints.tier_total += pCycle->rankingPoints.currChampionship[i];
    }
    return pCycle->rankingPoints.tier_total;
}
