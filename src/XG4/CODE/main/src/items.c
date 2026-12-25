// items.c -- the weapons and power-ups that each bike carries

#include "common.h"
#include "cycle.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "input/inc/input.h"

sItemsClass gItemsVar;

/*
================
ItemsInit

Reads the lists of the weapons and the power-ups
================
*/
void ItemsInit(void *pRes)
{
    sItemsClass *pItemsVars = &gItemsVar;
    s32 ct;
    s32 *pCur;

    gItemsVar.pItems = pRes;

    pCur = &pItemsVars->pItems->pPrimary->weapon;

    for (ct = 0; ct < pItemsVars->pItems->pPrimary->num; ct++) {
        pItemsVars->primaryList[ct] = *pCur;
        pCur++;
    }

    pCur = &pItemsVars->pItems->pSecondary->weapon;

    for (ct = 0; ct < pItemsVars->pItems->pSecondary->num; ct++) {
        pItemsVars->secondaryList[ct] = *pCur;
        pCur++;
    }

    gItemsVar.activateTime = 9500;
}

/*
================
ItemsTerm

Does nothing
================
*/
void ItemsTerm(void)
{
}

/*
================
ItemsAdd

Gives a bike the next level of its weapon with type 0, and the power-up that its points have reached with type 1
================
*/
void ItemsAdd(sItems *pItems, s32 cycleNum, s32 type, u32 time)
{
    if (type == 0) {
        ItemsUpdateLevel(pItems, cycleNum);
    }

    if (type == 1) {
        if (pItems->which == 1) {
            if (pItems->curr != ITEM_NONE) {
                pItems->secondaryHeld = pItems->curr;
                pItems->secondaryHeldNext = pItems->curr;

                pItems->which = -1;

                pItems->secondarySelected = 1;
            }
        }
    }
}

/*
================
ItemsSecondarySelect

Handles the two buttons for the power-ups. One takes the power-up that is on offer, and uses it when it is pressed again. The other
gives a point back, or the power-up that the bike has taken
================
*/
void ItemsSecondarySelect(sItems *pItems, s32 cycleNum, void *pInput, u32 time)
{
    sCycleInput *pCycleInput = pInput;
    sCycle *pOwner = CycleGetCycle(cycleNum);

    if (pCycleInput->dump && !pCycleInput->oldDump) {
        if (pItems->secondarySelected == -1) {
            if (pItems->points >= 2) {
                pItems->points--;

                if (gGameVar.raceInfo.raceSubType == CAREER_RACE_NOTURBO) {
                    if (gItemsVar.secondaryList[pItems->points - 1] == ITEM_SPEEDINCREASE) {
                        pItems->points--;
                    }
                }

                if (pItems->points) {
                    pItems->curr = gItemsVar.secondaryList[pItems->points - 1];
                    pItems->next = gItemsVar.secondaryList[pItems->points];
                }
            }
        }

        if (pItems->secondarySelected != -1) {
            if (pItems->secondaryHeld == WEAPON_DEATHSTRIKE) {
                if (pItems->pSecondary->pWeapon) {
                    WeaponRemove(pItems->pSecondary, time, 0);
                    pItems->pSecondary->pWeapon = NULL;
                }
            }

            pItems->secondarySelected = -1;
            pItems->secondaryHeld = ITEM_NONE;
            pItems->points = pItems->pointsOld;
            pItems->curr = gItemsVar.secondaryList[pItems->points - 1];
            pItems->next = gItemsVar.secondaryList[pItems->points];
            pItems->which = 1;
        }
    }

    pCycleInput->oldDump = pCycleInput->dump;

    if (!pItems->secondaryActive) {
        if (pCycleInput->fireSecondary && pItems->secondarySelected == -1 && pItems->curr != ITEM_NONE) {
            ItemsAdd(pItems, cycleNum, 1, time);
            pItems->secondarySelected = 1;
            pItems->pointsOld = pItems->points;
            pItems->points = 0;
            pItems->curr = ITEM_NONE;
            pItems->next = gItemsVar.secondaryList[0];
            pItems->secondaryHeldNext = ITEM_NONE;
            pItems->oldSecondary = pCycleInput->fireSecondary;

            if (pOwner->pPlayer->playerType == PLAYER_HUMAN) {
                s32 bikeComputerPhrase;

                switch (pItems->secondaryHeld) {
                case WEAPON_DEATHSTRIKE:
                    bikeComputerPhrase = 29;
                    break;
                case WEAPON_LEECH:
                    bikeComputerPhrase = 39;
                    break;
                case WEAPON_RAPIER:
                    bikeComputerPhrase = 36;
                    break;
                case WEAPON_MINES:
                    bikeComputerPhrase = 32;
                    break;
                case WEAPON_NUKE:
                    bikeComputerPhrase = 24;
                    break;
                case ITEM_FULLSHIELD:
                    bikeComputerPhrase = 105;
                    break;
                case ITEM_SPEEDINCREASE:
                    bikeComputerPhrase = 35;
                    break;
                case ITEM_DOUBLEHIT:
                    bikeComputerPhrase = 40;
                    break;
                case ITEM_QUAD:
                    bikeComputerPhrase = 34;
                    break;
                case ITEM_INVINCIBLE:
                    bikeComputerPhrase = 37;
                    break;
                case ITEM_FULLWEAPON:
                    bikeComputerPhrase = 104;
                    break;
                default:
                    bikeComputerPhrase = -1;
                    break;
                }

                if (bikeComputerPhrase != -1) {
                    SoundBikeComputerSay(bikeComputerPhrase, false, true);
                }
            }

            if (pItems->secondaryHeld == WEAPON_DEATHSTRIKE) {
                pItems->secondaryActive = 1;
                pItems->secondarySelected = 1;

                WeaponHeldAdd(pItems->pSecondary, WEAPON_DEATHSTRIKE, cycleNum);
            }
        } else {
            if (pItems->secondaryHeld != ITEM_NONE && pCycleInput->fireSecondary && !pItems->oldSecondary) {
                if (!(pOwner->bBigWeaponsDisabled && (pItems->secondaryHeld == WEAPON_NUKE || pItems->secondaryHeld == WEAPON_DEATHSTRIKE))) {
                    pItems->secondaryActive = 1;
                    pItems->secondarySelected = -1;

                    if (pItems->secondaryHeld >= ITEM_FULLSHIELD) {
                        if (pItems->secondaryHeld == ITEM_DOUBLEHIT) {
                            sCycle *pCycle = CycleGetCycle(cycleNum);

                            pItems->doubleHit = 1;

                            if (pItems->pPrimary->pWeapon) {
                                pItems->pPrimary->pWeapon->doubleHit = 1;
                                pItems->pPrimary->pWeapon->doubleHitTime = time + 10000;
                            }

                            pItems->pPrimary->doubleHit = 1;
                            pItems->pPrimary->doubleHitTime = time + 10000;

                            SoundItemDoubleForceActivate(pCycle);
                        }

                        if (pItems->secondaryHeld == ITEM_QUAD) {
                            sCycle *pCycle = CycleGetCycle(cycleNum);

                            pItems->quad = 1;

                            if (pItems->pPrimary->pWeapon) {
                                pItems->pPrimary->pWeapon->quad = 1;
                                pItems->pPrimary->pWeapon->quadTime = time + 10000;
                            }

                            pItems->pPrimary->quad = 1;
                            pItems->pPrimary->quadTime = time + 10000;

                            SoundItemQuadForceActivate(pCycle);
                        }

                        if (pItems->secondaryHeld == ITEM_FULLSHIELD) {
                            sCycle *pCycle = CycleGetCycle(cycleNum);

                            pItems->fullShield = 1;
                            pItems->fullShieldTimeStep = time + 200;
                            SoundItemFullShield(pCycle);
                        }

                        if (pItems->secondaryHeld == ITEM_FULLWEAPON) {
                            sCycle *pCycle = CycleGetCycle(cycleNum);

                            pItems->fullWeapon = 1;
                            pItems->fullWeaponTimeStep = time + 200;
                            SoundItemFullWeapon(pCycle);
                        }

                        if (pItems->secondaryHeld == ITEM_SPEEDINCREASE) {
                            sCycle *pCycle = CycleGetCycle(cycleNum);

                            SoundItemSpeedUp(pCycle);

                            pItems->speedIncrease = 1;
                            pItems->speedIncreaseTime = time + 8000;
                            pItems->speedIncreaseTimeRamp = time + 1000;
                        }

                        if (pItems->secondaryHeld == ITEM_INVINCIBLE) {
                            sCycle *pCycle = CycleGetCycle(cycleNum);

                            SoundItemInvincibilityActivate(pCycle);
                            pItems->invincible = 1.0f;
                            pItems->invincibleTime = time + 10000;
                        }
                    } else {
                        WeaponHeldAdd(pItems->pSecondary, pItems->secondaryHeld, cycleNum);
                    }

                    if (pOwner->pPlayer->playerType == PLAYER_HUMAN) {
                        SoundHudSecondaryActivateBeep();
                    }
                }
            }

            pItems->oldSecondary = pCycleInput->fireSecondary;
        }
    }
}

/*
================
ItemsExtendList

Makes the list of the power-ups on offer longer by one
================
*/
void ItemsExtendList(sItems *pItems)
{
    pItems->secondaryListCt++;
}

/*
================
ItemsUpdateLevel

Gives a bike the next level of its weapon
================
*/
void ItemsUpdateLevel(sItems *pItems, s32 cycleNum)
{
    if (pItems->level < 2) {
        pItems->level++;

        if (pItems->level > 2) {
            pItems->level = 2;
        } else {
            if (pItems->pPrimary->pWeapon) {
                pItems->justUpgraded = 1;
                WeaponRemove(pItems->pPrimary, gGameVar.gameTimeMS, 1);
            } else {
                pItems->justUpgraded = 0;
            }

            WeaponHeldAdd(pItems->pPrimary, pItems->whichPrimary + pItems->level, cycleNum);

            pItems->primaryHeld = pItems->whichPrimary + pItems->level;
        }
    }
}

/*
================
ItemsCycleInit

Takes all items from a bike, and gives it the weapon that its team begins with
================
*/
void ItemsCycleInit(sItems *pItems, s32 cycleNum, s32 team)
{
    u32 unlockList;

    pItems->points = 0;
    pItems->pointsOld = 0;
    pItems->curr = ITEM_NONE;
    pItems->next = gItemsVar.secondaryList[0];

    pItems->primaryHeld = ITEM_NONE;
    pItems->secondaryHeld = ITEM_NONE;
    pItems->secondaryHeldNext = ITEM_NONE;
    pItems->secondaryActive = 0;

    pItems->level = 0;
    pItems->levelSecondary = 0;

    pItems->quad = 0;
    pItems->doubleHit = 0;
    pItems->which = -1;

    pItems->fullShield = 0;
    pItems->fullShieldTimeStep = 0;
    pItems->speedIncrease = 0;
    pItems->speedIncreaseTime = 0;
    pItems->speedIncreaseTimeRamp = 0;
    pItems->speedIncreaseValue = 0.0f;
    pItems->invincible = 0.0f;
    pItems->invincibleTime = 0;
    pItems->active = 0;
    pItems->justUpgraded = 0;

    pItems->secondarySelected = -1;
    pItems->target = -1;
    pItems->targetOld = -1;

    pItems->targetMode = 0;
    pItems->targetSnap = 0.0f;

    unlockList = gFrontEndVar.gameData.OpenedSecondryWeapon[0] + 4;
    if (unlockList > 11) {
        unlockList = 11;
    }
    pItems->secondaryListCt = unlockList;

    pItems->pPrimary->active = 0;
    pItems->pSecondary->active = 0;

    pItems->pPrimary->pWeapon = NULL;
    pItems->pSecondary->pWeapon = NULL;

    switch (team) {
    case XG_TEAM_PALUS:
        pItems->whichPrimary = WEAPON_BOMB1;
        break;
    case XG_TEAM_STARCOM:
        pItems->whichPrimary = WEAPON_ELECTRICAL1;
        break;
    case XG_TEAM_TERRANOVA:
    case XG_TEAM_TALON:
        pItems->whichPrimary = WEAPON_CANNON1;
        break;
    case XG_TEAM_VIXEN:
    case XG_TEAM_MANTA:
        pItems->whichPrimary = WEAPON_ENERGY1;
        break;
    case XG_TEAM_SCARECROW:
    case XG_TEAM_TEMPLAR:
        pItems->whichPrimary = WEAPON_ROCKET1;
        break;
    default:
        pItems->whichPrimary = ITEM_NONE;
        break;
    }

    if ((gGameVar.raceInfo.raceType == RACE_TYPE_CAREER && gGameVar.raceInfo.raceNo < 2
            && gGameVar.raceInfo.classNo == 0)
            || gGameVar.raceInfo.raceSubType == CAREER_RACE_NO_WEAPON
            || gGameVar.raceInfo.raceType == RACE_TYPE_TIMETRIAL) {
        pItems->whichPrimary = ITEM_NONE;
    } else if (gGameVar.raceInfo.raceType == RACE_TYPE_ARCADE && gScriptVar.pGameVarStruct->ArcadeTier == 0) {
        pItems->whichPrimary = WEAPON_CANNON1;
        team = XG_TEAM_TERRANOVA;
    }

    if (gGameVar.raceInfo.raceType == RACE_TYPE_DEMO && cycleNum == 0) {
        pItems->whichPrimary = gAttractmodeVar.pReplay[gAttractmodeVar.which]->primWeapon;
        team = gAttractmodeVar.pReplay[gAttractmodeVar.which]->team;
    }

    if (team != XG_TEAM_INDEPENDENT && gGameVar.raceInfo.raceType != RACE_TYPE_TIMETRIAL
            && pItems->whichPrimary != ITEM_NONE) {
        WeaponHeldAdd(pItems->pPrimary, pItems->whichPrimary + pItems->level, cycleNum);

        pItems->primaryHeld = pItems->whichPrimary + pItems->level;
    } else {
        pItems->pPrimary->active = 0;

        pItems->primaryHeld = ITEM_NONE;
    }
}

/*
================
ItemsCycleTerm

Removes the weapons of a bike
================
*/
void ItemsCycleTerm(sItems *pItems)
{
    if (pItems->pPrimary->pWeapon) {
        WeaponRemove(pItems->pPrimary, 0, 0);
    }

    if (pItems->pSecondary->pWeapon) {
        WeaponRemove(pItems->pSecondary, 0, 0);
    }

    MemBlockFree((memHandle *) &pItems->pPrimary);
    MemBlockFree((memHandle *) &pItems->pSecondary);
}

/*
================
ItemsCycleUpdate

The bike has picked something up: a level for its weapon with type 0, a point for its power-ups with type 1
================
*/
void ItemsCycleUpdate(sItems *pItems, s32 cycleNum, s32 type, u32 time)
{
    if (type == 0) {
        ItemsAdd(pItems, cycleNum, 0, time);
    }

    if (type == 1) {
        if (pItems->points < pItems->secondaryListCt) {
            if (gGameVar.raceInfo.raceSubType == CAREER_RACE_NOTURBO
                    && gItemsVar.secondaryList[pItems->points] == ITEM_SPEEDINCREASE) {
                pItems->points++;
            }

            pItems->points++;
        }

        pItems->curr = gItemsVar.secondaryList[pItems->points - 1];

        if (pItems->points != pItems->secondaryListCt) {
            pItems->next = gItemsVar.secondaryList[pItems->points];
        }

        pItems->which = 1;
    }
}

/*
================
ItemsNewTarget

Finds the bike that a player aims at, and moves the crosshair. targetMode is 0 without a target, 1 while the crosshair moves to it, 3
when it is there and 2 while it moves back
================
*/
void ItemsNewTarget(sItems *pItems, u32 owner)
{
    sCycle *pCycle = CycleGetCycle(owner);
    sCycle *pTarget;
    sVec3 delta;
    sVec3 deltaRelative;
    u32 ct;
    f32 offset;
    s32 bestTarget = -1;
    f32 bestTargetDist = 1000.0f;
    f32 bestTargetRelY = 0.0f;
    sVec3 bestDelta;

    if (pCycle->pPlayer->playerType == PLAYER_AI) {
        return;
    }

    for (ct = 0; ct < gCycleVar.numCycles; ct++) {
        if (ct == pCycle->cycleNo) {
            continue;
        }

        pTarget = CycleGetCycle(ct);
        if (pTarget->status.alive) {
            continue;
        }

        Vec3_Sub(&delta, &pTarget->pos, &pCycle->pos);
        Vec3_MulMatTransp(&deltaRelative, &delta, &pCycle->weaponInfo.matTarget);

        if (deltaRelative.z < 0.0f) {
            continue;
        }
        if (deltaRelative.z > 150.0f) {
            continue;
        }

        offset = (fabsf(deltaRelative.x) + fabsf(deltaRelative.y)) / deltaRelative.z;

        if (offset < 0.06f) {
            if (deltaRelative.z < bestTargetDist) {
                bestTargetDist = deltaRelative.z;
                Vec3_Normalise(&deltaRelative);
                bestTargetRelY = deltaRelative.y;
                bestTarget = ct;
                Vec3_Copy(&bestDelta, &delta);
            }
        }
    }

    if (bestTarget != -1) {
        if (pItems->targetMode == 0) {
            f32 relYStep;

            pItems->target = bestTarget;
            pItems->targetOld = bestTarget;
            pItems->targetDist = bestTargetDist;
            pItems->targetRelY = bestTargetRelY;
            pItems->targetMode = 1;
            pItems->targetSnap = 1.0f;

            gHudVar.bike[pCycle->cycleNo].targetStep = 0.95f;

            Vec3_Copy(&pItems->targetDelta, &bestDelta);
            Vec3_MulMatTransp(&pItems->targetLocalStep, &bestDelta, &pCycle->physics.baseMat);
            Vec3_Normalise(&pItems->targetLocalStep);

            Vec3_ScaleCopy(&pItems->targetLocalOffset, &pItems->targetLocalStep, pItems->targetSnap / 20.0f);
            relYStep = bestTargetRelY / 20.0f;
            pItems->targetLocalOffset.y -= relYStep * (20.0f - pItems->targetSnap);
        } else if (pItems->targetMode == 1) {
            f32 relYStep;

            gHudVar.bike[pCycle->cycleNo].targetStep -= 0.05f;
            if (gHudVar.bike[pCycle->cycleNo].targetStep < 0.0f) {
                gHudVar.bike[pCycle->cycleNo].targetStep = 0.0f;
            }

            pItems->targetSnap += 1.0f;
            if (pItems->targetSnap == 20.0f) {
                pItems->targetMode = 3;
            }

            pTarget = CycleGetCycle(pItems->target);
            Vec3_Sub(&pItems->targetDelta, &pTarget->pos, &pCycle->pos);
            Vec3_MulMatTransp(&pItems->targetLocalStep, &pItems->targetDelta, &pCycle->physics.baseMat);
            Vec3_Normalise(&pItems->targetLocalStep);
            Vec3_ScaleCopy(&pItems->targetLocalOffset, &pItems->targetLocalStep, pItems->targetSnap / 20.0f);
            relYStep = pItems->targetRelY / 20.0f;
            pItems->targetLocalOffset.y -= relYStep * (20.0f - pItems->targetSnap);
        } else if (pItems->targetMode == 3) {
            if (pItems->target != bestTarget) {
                pTarget = CycleGetCycle(pItems->target);
                Vec3_Sub(&pItems->targetDelta, &pTarget->pos, &pCycle->pos);

                pItems->targetOld = pItems->target;
                pItems->targetMode = 2;
                pItems->target = bestTarget;
                pItems->targetSnap = 1.0f;

                Vec3_MulMatTransp(&pItems->targetLocalStep, &pItems->targetDelta, &pCycle->physics.baseMat);
                Vec3_Normalise(&pItems->targetLocalStep);
                Vec3_ScaleCopy(&pItems->targetLocalOffset, &pItems->targetLocalStep,
                        1.0f - pItems->targetSnap / 20.0f);
            } else {
                pTarget = CycleGetCycle(bestTarget);
                Vec3_Sub(&pItems->targetDelta, &pTarget->pos, &pCycle->pos);
                Vec3_MulMatTransp(&pItems->targetLocalOffset, &pItems->targetDelta, &pCycle->physics.baseMat);
                Vec3_Normalise(&pItems->targetLocalOffset);
            }
        } else {
            pTarget = CycleGetCycle(pItems->targetOld);

            pItems->targetSnap += 1.0f;
            if (pItems->targetSnap == 20.0f) {
                pItems->targetMode = 0;
                pItems->target = -1;
                pItems->targetOld = -1;
            }

            Vec3_Sub(&pItems->targetDelta, &pTarget->pos, &pCycle->pos);
            Vec3_MulMatTransp(&pItems->targetLocalStep, &pItems->targetDelta, &pCycle->weaponInfo.matTarget);
            Vec3_Normalise(&pItems->targetLocalStep);
            Vec3_ScaleCopy(&pItems->targetLocalOffset, &pItems->targetLocalStep, 1.0f - pItems->targetSnap / 20.0f);
        }
    } else {
        if (pItems->targetMode == 3) {
            pTarget = CycleGetCycle(pItems->target);
            Vec3_Sub(&pItems->targetDelta, &pTarget->pos, &pCycle->pos);

            pItems->targetOld = pItems->target;
            pItems->targetMode = 2;
            pItems->target = -1;
            pItems->targetSnap = 1.0f;

            gHudVar.bike[pCycle->cycleNo].targetStep = 0.05f;
            gHudVar.bike[pCycle->cycleNo].targetOffset = Vec3_Len(&pItems->targetDelta);
            gHudVar.bike[pCycle->cycleNo].targetOffsetStep = 200.0f - gHudVar.bike[pCycle->cycleNo].targetOffset;

            Vec3_MulMatTransp(&pItems->targetLocalStep, &pItems->targetDelta, &pCycle->weaponInfo.matTarget);
            Vec3_Normalise(&pItems->targetLocalStep);
            Vec3_ScaleCopy(&pItems->targetLocalOffset, &pItems->targetLocalStep, 1.0f - pItems->targetSnap / 20.0f);
        } else if (pItems->targetMode == 2) {
            pTarget = CycleGetCycle(pItems->targetOld);

            gHudVar.bike[pCycle->cycleNo].targetStep += 0.05f;

            pItems->targetSnap += 1.0f;
            if (pItems->targetSnap == 20.0f) {
                pItems->targetMode = 0;
                pItems->target = -1;
                pItems->targetOld = -1;
            }

            Vec3_Sub(&pItems->targetDelta, &pTarget->pos, &pCycle->pos);
            Vec3_MulMatTransp(&pItems->targetLocalStep, &pItems->targetDelta, &pCycle->weaponInfo.matTarget);
            Vec3_Normalise(&pItems->targetLocalStep);
            Vec3_ScaleCopy(&pItems->targetLocalOffset, &pItems->targetLocalStep, 1.0f - pItems->targetSnap / 20.0f);
        } else if (pItems->targetMode == 1) {
            pItems->targetMode = 2;
        }
    }
}

/*
================
ItemsDebug

Sets the font for a list of the items, but prints none
================
*/
void ItemsDebug(s32 cycleNum, s32 emulate)
{
    char buffer[80];    // unused in the original as well

    ConSetFont(gFontVar.pResidentFonts->ppFontList[0]);
    FontSetWidthScale(0.5f);
    FontSetColour(0xFF80FFFF);
    FontSetHorizSpacing(-4);
}

/*
================
ItemsDebugName

The name of an item
================
*/
void ItemsDebugName(s32 itemNum, char *buffer)
{
    switch (itemNum) {
    case WEAPON_CANNON1:
        strcpy(buffer, "CANNON1");
        break;
    case WEAPON_CANNON2:
        strcpy(buffer, "CANNON2");
        break;
    case WEAPON_CANNON3:
        strcpy(buffer, "CANNON3");
        break;
    case WEAPON_ROCKET1:
        strcpy(buffer, "ROCKET1");
        break;
    case WEAPON_ROCKET2:
        strcpy(buffer, "ROCKET2");
        break;
    case WEAPON_ROCKET3:
        strcpy(buffer, "ROCKET3");
        break;
    case WEAPON_BOMB1:
        strcpy(buffer, "BOMB1");
        break;
    case WEAPON_BOMB2:
        strcpy(buffer, "BOMB2");
        break;
    case WEAPON_BOMB3:
        strcpy(buffer, "BOMB3");
        break;
    case WEAPON_ELECTRICAL1:
        strcpy(buffer, "ELECTRICAL1");
        break;
    case WEAPON_ELECTRICAL2:
        strcpy(buffer, "ELECTRICAL2");
        break;
    case WEAPON_ELECTRICAL3:
        strcpy(buffer, "ELECTRICAL3");
        break;
    case WEAPON_ENERGY1:
        strcpy(buffer, "ENERGY1");
        break;
    case WEAPON_ENERGY2:
        strcpy(buffer, "ENERGY2");
        break;
    case WEAPON_ENERGY3:
        strcpy(buffer, "ENERGY3");
        break;
    case WEAPON_DEATHSTRIKE:
        strcpy(buffer, "DEATHSTRIKE");
        break;
    case WEAPON_ROBOHUNTER:
        strcpy(buffer, "ROBOHUNTER");
        break;
    case WEAPON_LEECH:
        strcpy(buffer, "LEECH");
        break;
    case WEAPON_RAPIER:
        strcpy(buffer, "RAPIER");
        break;
    case WEAPON_SMOKEBURST:
        strcpy(buffer, "SMOKEBURST");
        break;
    case WEAPON_MINES:
        strcpy(buffer, "MINES");
        break;
    case WEAPON_NUKE:
        strcpy(buffer, "NUKE");
        break;
    case ITEM_FULLSHIELD:
        strcpy(buffer, "FULLSHIELD");
        break;
    case ITEM_FULLWEAPON:
        strcpy(buffer, "FULLWEAPON");
        break;
    case ITEM_SPEEDINCREASE:
        strcpy(buffer, "SPEEDINCREASE");
        break;
    case ITEM_DOUBLEHIT:
        strcpy(buffer, "DOUBLEHIT");
        break;
    case ITEM_QUAD:
        strcpy(buffer, "QUAD");
        break;
    case ITEM_PREDATOR:
        strcpy(buffer, "PREDATOR");
        break;
    case ITEM_INVINCIBLE:
        strcpy(buffer, "INVINCIBLE");
        break;
    case ITEM_NONE:
        strcpy(buffer, "NONE");
        break;
    default:
        break;
    }
}

/*
================
ItemsDebugAdd

Does nothing
================
*/
void ItemsDebugAdd(s32 cycleNum)
{
}
