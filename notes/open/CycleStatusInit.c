// CycleStatusInit (XG4/CODE/main/src/cycle.c)
//
// OPEN: 4 of 158 instructions differ: shieldMaxMod is in $f3 here and in $f2 in the original. About 150 forms were tried and none matches. Nothing is known
// to be missing, the statements are the original's.
//
// What differs: shieldMaxMod is in $f3 instead of $f2 (4 instructions).
// In the original the sum shieldMaxMod + 500.0f has a register of its own ($f3), and shieldMaxMod is in $f2 (so says its record too).
// Written as `status.shieldMax = shieldMaxMod + 500.0f;` the registers of the sum are right, but shieldMaxMod is then in $f1, and the load of
// 300.0f and three stores change their places (12 instructions). Of the forms tried, only those in which the
// addition's result goes into a variable that is set more than once give the original's order.
// Tried without success: a local for the sum (set once, or first copied and then added to), chained assignments, the sum written two or three
// times, constants written twice, the order of all pairs of assignments, regenMaxMod set to 0 first, calculated in two steps, or behind the sum,
// shieldMaxMod set to 0 in the else, `shieldLevel = shieldMaxMod` in the else: about 90 forms.
//
// Second round (about 60 forms). The nearest in kind: `pCycle->status.shieldMax = shieldMaxMod + 500.0f;` together with
//     shieldMaxMod = pTeamMod->shielding - 1;
//     shieldMaxMod *= 1000.0f / 7.0f;
//     pCycle->status.shieldLevel = pTeamMod->shielding - 1;
// Every register is right then, and everything behind the `else`; only `mul.s f2,f0,f1` is `mov.s f2,f0; mul.s f2,f2,f1` (5 of 159 instructions, one too many).
// So the direct sum is the right form, and the one question is what keeps shieldMaxMod out of $f1, the register of 1000/7 (and later of 300.0f):
// its old value must still count as used when the constant is loaded, or 300.0f must be loaded before the sum in the first scheduling.
// No help: `+=` and `x = x + ...` in the first arm (folded, the compiler knows the 0), the sum by `+=` on status.shieldMax or shieldEnergy, chained forms, the direct sum
// crossed with 36 forms of the assignments behind it, shieldMaxMod = 1000/7 first and then times the number, shieldLevel first, `? :`, the 0 only in the else arm.

/*
================
CycleStatusInit
================
*/
void CycleStatusInit(sCycle *pCycle)
{
    u32 classNo;
    u32 teamNo;
    sPhysMods *pPhysMods;
    sTeamMod *pTeamMod;
    f32 shieldMaxMod;
    f32 regenMaxMod;

    classNo = gGameVar.raceInfo.classNo;
    teamNo = pCycle->pPlayer->team;
    pPhysMods = gGameVar.pCoreRes->pPhysMods;
    pTeamMod = &pPhysMods->pTeamMod[classNo][teamNo];

    // the values of a team run from 1 to 8, 0 means that it has none
    shieldMaxMod = 0.0f;
    if (pTeamMod->shielding) {
        shieldMaxMod = (pTeamMod->shielding - 1) * (1000.0f / 7.0f);
        pCycle->status.shieldLevel = pTeamMod->shielding - 1;
    } else {
        pCycle->status.shieldLevel = 0.0f;
    }

    regenMaxMod = (pTeamMod->regeneration - 1) * 0.00005f;

    shieldMaxMod += 500.0f;
    pCycle->status.shieldMax = shieldMaxMod;
    pCycle->status.shieldEnergy = pCycle->status.shieldMax;

    pCycle->status.bodyMax = 300.0f;
    pCycle->status.bodyEnergy = pCycle->status.bodyMax;

    pCycle->status.weaponEnergy = 1000.0f;
    pCycle->status.weaponMax = 1000.0f;

    pCycle->status.underAttack = -1;
    pCycle->status.currentlyAttacking = -1;

    if (pTeamMod->regeneration) {
        pCycle->status.shieldRegen = (regenMaxMod + 0.0002f) * pCycle->status.shieldMax;
    } else {
        pCycle->status.shieldRegen = 0.0f;
    }

    pCycle->status.weaponRegen = pCycle->status.weaponMax * 0.0002f;

    pCycle->status.dyingState = 0;
    pCycle->status.dyingTime = 0;

    pCycle->status.alive = CYCLE_ALIVE;
    pCycle->status.whoKilledMe = -1;
    pCycle->status.weaponHitMe = -1;

    pCycle->status.kills = 0;
    pCycle->status.lastAttackTime = 0;

    pCycle->physics.boostAccel = 0.0f;
    pCycle->physics.boostTopSpeed = 0.0f;
    pCycle->physics.boostGrip = 0.0f;

    pCycle->status.soundbarrier = 0;
    pCycle->status.soundbarrierShutdown = 10;
    pCycle->status.speedstrip = 0;
    pCycle->status.boostpickup = 0;
    pCycle->status.soundbarrierLocal = 0;
    pCycle->status.soundbarrierLocalPre = 0;

    pCycle->delayedRespawn = 0;
    pCycle->goingWrongWay = 0;
    pCycle->visible = 0;

    pCycle->status.explosion.active = 0;
    pCycle->status.explosion.bikeTime = 0.0f;

    CycleInitConditions(pCycle);

    pCycle->startBonusBoost = -100;

    pCycle->barge_info.barge_time = 0;

    pCycle->sgBoost[0] = pCycle->sgBoost[1] = pCycle->sgBoost[2] = pCycle->sgBoost[3] = true;
    pCycle->sgBoost[4] = pCycle->sgBoost[5] = pCycle->sgBoost[6] = pCycle->sgBoost[7] = true;

    pCycle->slerpAim.slerp = 0.0f;
    pCycle->slerpAim.updateMats = 0;
    pCycle->slerpAim.slerpRateMod = 1.0f;
    Mat33_Copy(&pCycle->slerpAim.sourceMat, &pCycle->physics.baseMat);
    Mat33_Copy(&pCycle->slerpAim.targetMat, &pCycle->physics.baseMat);
}
