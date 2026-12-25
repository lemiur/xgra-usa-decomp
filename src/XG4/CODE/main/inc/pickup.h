// pickup.h -- in which races there are no pickups

#ifndef PICKUP_H
#define PICKUP_H

/*
================
PickupIsDisabled

our name
================
*/
static inline bool PickupIsDisabled(void)
{
    if (gGameVar.raceInfo.raceType == RACE_TYPE_TIMETRIAL || gGameVar.raceInfo.classNo == 0
            || gGameVar.raceInfo.raceSubType == CAREER_RACE_NO_WEAPON
            || gScriptVar.pGameVarStruct->ArcadeEnvironment == 2) {
        return true;
    }

    return false;
}

#endif
