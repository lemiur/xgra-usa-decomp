// RaceLogicProgress (XG4/CODE/main/src/racelogic.c)
//
// OPEN: matches in this form, 107 of 107 instructions, but only with the local currentRace, which is set and never read, and whose member is a guess: with
// GameMode in the place of CurrentRace it matches too. Without the statement 16 instructions differ. So the function stays open.
//
// The local currentRace is set and never read, and the records don't list it. A local whose only assignment is dead never gets a record from this compiler, so its absence proves nothing.
// For it: the original has an instruction of its own on line 1384, between the else arm (1383) and `if (raceType == ...)` (1389): `142034: addiu a3,t2,lo(gScriptVar) |1384`, and
// `lw t0,0x18(a3)` (pGameVarStruct) in the slot of the branch at 142040, in front of the arm that uses it. So a statement stood there that read a member of gScriptVar.pGameVarStruct.
// Against it: which member, nothing shows. CurrentRace and GameMode both match. CurrentRace is a guess from the functions around it, which read class, event and race together (RaceLogicGetFEWeather, ScriptFnRaceInfoUpdate).
// Without the statement 16 of 107 instructions differ. Reading only the pointer: 13. Reading pRaceInfo->raceNo there: 16. A local pointer for all uses is out: 1395 and 1397 load it anew.
// In src/ it goes between RaceLogicSetReturnMenu and RaceLogicGetPoints, behind gPointsRequirements.

/*
================
RaceLogicProgress
================
*/
void RaceLogicProgress(void)
{
    sRaceInfo *pRaceInfo = &gGameVar.raceInfo;
    int currentClass;
    int currentEvent = gScriptVar.pGameVarStruct->CurrentEvent;
    int currentRace;

    if (gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_ARCADE || gScriptVar.pGameVarStruct->GameMode == RACE_TYPE_TIMETRIAL) {
        currentClass = gScriptVar.pGameVarStruct->ArcadeTier;
    } else {
        currentClass = gScriptVar.pGameVarStruct->CurrentClass;
    }
    currentRace = gScriptVar.pGameVarStruct->CurrentRace;

    if (pRaceInfo->raceType == RACE_TYPE_CAREER) {
        if (pRaceInfo->raceNo < gFrontEndVar.pFeckDataDat->pTracksNFO->pEvents[pRaceInfo->classNo]->numRaces - 1) {
            gScriptVar.pGameVarStruct->CurrentRace++;
            gScriptVar.pGameVarStruct->UnlockedRace = gScriptVar.pGameVarStruct->CurrentRace;

            GetContract(&gScriptVar.pGameVarStruct->RaceCriteria, (u32 *) &CycleGetCycle(0)->criteria.info.value,
                    &CycleGetCycle(0)->criteria.info.task);
        } else {
            int i;

            for (i = 0; i < 8; i++) {
                // nothing in this loop in the release
            }

            if (gScriptVar.pGameVarStruct->EventPoints > gFrontEndVar.gameData.HighestEventScores[currentClass][currentEvent]) {
                gFrontEndVar.gameData.HighestEventScores[currentClass][currentEvent] = gScriptVar.pGameVarStruct->EventPoints;
                gFrontEndVar.gameData.HighestEventCredits[currentClass][currentEvent] = gScriptVar.pGameVarStruct->EventCredits;

                RaceLogic_CalculateCurrentPoints();
            }

            gScriptVar.pGameVarStruct->CurrentRace++;

            if (gScriptVar.pGameVarStruct->PlayerPoints > gPointsRequirements[currentEvent]) {
                gScriptVar.pGameVarStruct->UnlockedClass = currentClass + 1;
                UnlockEventsInClass(gScriptVar.pGameVarStruct->UnlockedClass);
            }
        }
    }
}
