// cycle.h -- the bikes by the number of their player

#ifndef CYCLE_H
#define CYCLE_H

/*
================
CycleGetNumCycles

How many bikes there are
================
*/
static inline u32 CycleGetNumCycles(void)
{
    return gCycleVar.numCycles;
}

/*
================
CycleGetCycle

A bike by its number
================
*/
static inline sCycle *CycleGetCycle(u32 playerNo)
{
    return &gCycleVar.cycle[playerNo];
}

/*
================
CycleGetInput

What a bike is told to do
================
*/
static inline sCycleInput *CycleGetInput(u32 playerNo)
{
    sCycle *pCycle = CycleGetCycle(playerNo);

    if (!pCycle) {
        return NULL;
    }
    return &pCycle->input;
}

#endif
