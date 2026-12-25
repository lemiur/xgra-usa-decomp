// VptInstancesAdd (XG4/CODE/main/src/vpt.c)
//
// OPEN: 9 of 482 instructions differ, all of them stack slots. It matches when it has five to ten more statements that leave no code, for example `= NULL`
// at the declarations of the pointers, but nothing shows which statements stood there. So they would be guesses, and the function isn't in src/.
//
// The spilled addresses &selSets and &pXTXCurrent[0][1] have each other's slot (796(sp), 800(sp)); everything else is the original's.
// What decides it is the number of instructions in the whole function before the compiler removes dead ones: with 7 to 10 (or 15 to 18) more, wherever they stand, it matches; with 0-6 and 11-14 it doesn't.
// So the original had some statements more that left no code. Which ones, nothing shows: a removed statement leaves no record here. One set that matches is
// `= NULL` at the declarations of all seven pointers (pInstance, pEdges, pUVs, pTime, pState, pColour, ppVptInstance); others would match too.
// For it: the prototype's function has `sVpt *pVpt = NULL;`, and in this release's line numbers one declaration per line gives 111 pVptVar ... 125 selSetCt = 1 ... 127 only if one more local (pVpt) stands among them.
// Against it: it is dead code that only a stack slot asks for (R17).
// Tried without effect: the order of texturesTotal and currentList; `!= 0`, `> 0`; `continue` for an empty set; for/do/while in the counting loop; selSets[selSetIndex] and selSets[ct] in the first
// loop; the four comparisons turned round; currentList = 0 and texturesTotal = 0 at the top; pVpt = NULL.
//
// Second round. The first test is two `if`s with the same body: the original has pRes on line 129 and pRes->num on line 135, six lines apart, and the compiler merged the bodies.
// That gives 2 instructions more before the clean-up, so 5 to 8 are still missing: with it, `= NULL` at five, six or all seven of the pointers matches.
// The x and y of pUVs stand on one line each (365, 367, 369, 371), as in weather.c. Both are in the version below; it still has the 9 stack slots.
// Only dead statements on variables that are used elsewhere count. No effect: `pVpt = &pVptVar->sets[selSetIndex].vptList[ct];` never read, at five places (lines 329 to 331 have room for it),
// with and without pVpt = NULL; a vanished test with || at 12 places; do/while(0) around the pairs of pUVs (13 to 31 differ); *ppVptInstance++. pVpt read for pUVs is out (48 differ).

/*
================
VptInstancesAdd
================
*/
void VptInstancesAdd(sVptInstanceHeader *pRes)
{
    sVptClass *pVptVar = &gVptVar;
    sVptInstance *pInstance;
    sXTexture *pXTXCurrent[32][5];
    s32 currentList;
    s32 texturesTotal;
    s32 ct;
    s32 ct2;
    u8 *pEdges;
    sVec2 *pUVs;
    f32 *pTime;
    s32 *pState;
    s32 *pColour;
    sVptInstance **ppVptInstance;
    u32 selSetCt = 1;    // the bit of the selection set
    u32 selSets[32];     // instances in each selection set
    u32 selSetIndex;

    if (!pRes) {
        pVptVar->numSets = 0;
        return;
    }

    if (pRes->num == 0) {
        pVptVar->numSets = 0;
        return;
    }

    VptDepthOffset(gGameVar.raceInfo.levelNo);

    for (ct2 = 0; ct2 < 12; ct2++) {
        pVptVar->sequenceNumber[ct2] = 0;
        pVptVar->sequenceCurrent[ct2] = 0;
    }
    pVptVar->sequenceTime = 200.0f;
    pVptVar->numSequences = 0;

    pInstance = &pRes->instances;
    selSets[0] = 0;
    for (ct2 = 0; ct2 < pRes->num; ct2++) {
        if (pInstance->selection == 0) {
            selSets[0]++;
        }
        pInstance++;
    }

    // BUG: the first pass sets selSets[0] to 0 again, so the instances without a selection set aren't counted
    selSetIndex = 0;
    do {
        pInstance = &pRes->instances;
        selSets[selSetIndex] = 0;
        for (ct2 = 0; ct2 < pRes->num; ct2++) {
            if (pInstance->selection & selSetCt) {
                selSets[selSetIndex]++;
            }
            pInstance++;
        }
        selSetIndex++;
        selSetCt <<= 1;
    } while (selSetIndex < 32);

    for (ct = 0; ct < 32; ct++) {
        if (selSets[ct]) {
            pVptVar->sets[ct].selSetEntries = selSets[ct];
            if (ct == 0) {
                pVptVar->sets[0].selSet = 0;
            } else {
                pVptVar->sets[ct].selSet = 1 << ct;
            }
            pVptVar->sets[ct].numLists = 0;
            pVptVar->numSets++;
        }
    }

    for (selSetIndex = 0; selSetIndex < 32; selSetIndex++) {
        texturesTotal = 0;
        currentList = 0;
        pInstance = &pRes->instances;

        selSetCt = 1 << selSetIndex;

        pXTXCurrent[selSetIndex][0] = NULL;
        pXTXCurrent[selSetIndex][1] = NULL;
        pXTXCurrent[selSetIndex][2] = NULL;
        pXTXCurrent[selSetIndex][3] = NULL;
        pXTXCurrent[selSetIndex][4] = NULL;

        if (selSets[selSetIndex]) {
            for (ct2 = 0; ct2 < 4; ct2++) {
                for (ct = 0; ct < pRes->num; ct++) {
                    if (!(selSetCt & pInstance->selection)) {
                        pInstance++;
                        continue;
                    }

                    if (!pXTXCurrent[selSetIndex][0]) {
                        pXTXCurrent[selSetIndex][0] = pInstance->pXTX;
                        pVptVar->sets[selSetIndex].numLists = 1;
                    }

                    if (pXTXCurrent[selSetIndex][currentList] == pInstance->pXTX) {
                        pVptVar->sets[selSetIndex].numTextures[currentList]++;
                        texturesTotal++;
                    } else {
                        if (!pXTXCurrent[selSetIndex][currentList + 1]) {
                            if (pInstance->pXTX != pXTXCurrent[selSetIndex][0] && pInstance->pXTX != pXTXCurrent[selSetIndex][1]
                                    && pInstance->pXTX != pXTXCurrent[selSetIndex][2]
                                    && pInstance->pXTX != pXTXCurrent[selSetIndex][3]) {
                                pXTXCurrent[selSetIndex][currentList + 1] = pInstance->pXTX;
                                pVptVar->sets[selSetIndex].numLists++;
                            }
                        }
                    }

                    if (pInstance->type == 2) {
                        if (pInstance->sequenceElement >= pVptVar->sequenceNumber[pInstance->sequenceNumber]) {
                            pVptVar->sequenceNumber[pInstance->sequenceNumber] = pInstance->sequenceElement + 1;
                        }

                        if (pInstance->sequenceNumber >= pVptVar->numSequences) {
                            pVptVar->numSequences++;
                        }
                    }

                    pInstance++;
                }
                currentList++;
                pInstance = &pRes->instances;

                if (texturesTotal == pRes->num) {
                    break;
                }
            }
        }
    }

    for (selSetIndex = 0; selSetIndex < 32; selSetIndex++) {
        selSetCt = 1 << selSetIndex;

        if (pVptVar->sets[selSetIndex].selSetEntries) {
            for (ct = 0; ct < pVptVar->sets[selSetIndex].numLists; ct++) {
                MemBlockAllocLo((memHandle *) &pVptVar->sets[selSetIndex].vptList[ct], pVptVar->sets[selSetIndex].numTextures[ct] * 116);

                pVptVar->sets[selSetIndex].vptList[ct].pUVs =
                        (sVec2 *) &pVptVar->sets[selSetIndex].vptList[ct].pEdges[pVptVar->sets[selSetIndex].numTextures[ct] * 4];
                pVptVar->sets[selSetIndex].vptList[ct].pRGBAs =
                        (u32 *) &pVptVar->sets[selSetIndex].vptList[ct].pUVs[pVptVar->sets[selSetIndex].numTextures[ct] * 4];
                pVptVar->sets[selSetIndex].vptList[ct].pXYZs =
                        (sVec3 *) &pVptVar->sets[selSetIndex].vptList[ct].pRGBAs[pVptVar->sets[selSetIndex].numTextures[ct] * 4];
                pVptVar->sets[selSetIndex].vptList[ct].ppInstances =
                        (sVptInstance **) &pVptVar->sets[selSetIndex].vptList[ct].pXYZs[pVptVar->sets[selSetIndex].numTextures[ct] * 4];
                pVptVar->sets[selSetIndex].vptList[ct].pTime =
                        (f32 *) &pVptVar->sets[selSetIndex].vptList[ct].ppInstances[pVptVar->sets[selSetIndex].numTextures[ct]];
                pVptVar->sets[selSetIndex].vptList[ct].pState =
                        (s32 *) &pVptVar->sets[selSetIndex].vptList[ct].pTime[pVptVar->sets[selSetIndex].numTextures[ct]];
                pVptVar->sets[selSetIndex].vptList[ct].pColour =
                        (u32 *) &pVptVar->sets[selSetIndex].vptList[ct].pState[pVptVar->sets[selSetIndex].numTextures[ct]];

                MemBlockSet32(pVptVar->sets[selSetIndex].vptList[ct].pXYZs, 0, pVptVar->sets[selSetIndex].numTextures[ct] * 48);

                pEdges = (u8 *) pVptVar->sets[selSetIndex].vptList[ct].pEdges;
                pUVs = pVptVar->sets[selSetIndex].vptList[ct].pUVs;
                pTime = pVptVar->sets[selSetIndex].vptList[ct].pTime;
                pState = pVptVar->sets[selSetIndex].vptList[ct].pState;
                pColour = (s32 *) pVptVar->sets[selSetIndex].vptList[ct].pColour;
                ppVptInstance = pVptVar->sets[selSetIndex].vptList[ct].ppInstances;
                for (ct2 = 0; ct2 < pVptVar->sets[selSetIndex].numTextures[ct]; ct2++) {
                    *pEdges++ = 1;
                    *pEdges++ = 0;
                    *pEdges++ = 0;
                    *pEdges++ = 0;

                    pUVs->x = 0.0f; pUVs->y = 0.0f;
                    pUVs++;
                    pUVs->x = 1.0f; pUVs->y = 0.0f;
                    pUVs++;
                    pUVs->x = 0.0f; pUVs->y = 1.0f;
                    pUVs++;
                    pUVs->x = 1.0f; pUVs->y = 1.0f;
                    pUVs++;
                }

                pInstance = &pRes->instances;

                for (ct2 = 0; ct2 < pRes->num; ct2++) {
                    if (pInstance->selection & selSetCt) {
                        if (pXTXCurrent[selSetIndex][ct] == pInstance->pXTX) {
                            *ppVptInstance = pInstance;
                            ppVptInstance++;

                            *pColour = pInstance->r + (pInstance->g << 8) + (pInstance->b << 16) - 0x1000000;
                            pColour++;
                            *pState = 0;
                            *pTime = 0.0f;
                            if (pInstance->type == 0) {
                                *pState = 1;
                            }
                            if (pInstance->type == 3) {
                                *pState = 2;
                                *pTime = 750.0f;
                            }
                            pState++;
                            pTime++;
                        }
                    }

                    pInstance++;
                }
            }
        }
    }
}
