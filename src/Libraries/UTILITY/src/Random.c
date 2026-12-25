// Random.c -- two series of random numbers: one that replays depend on, and one (ND) that they don't

#include "common.h"

sRandomClass gRandomVar;

/*
================
RandomSetSeed2

Sets where the series for replays begins
================
*/
void RandomSetSeed2(u32 seed)
{
    gRandomVar.seed = seed;
}

/*
================
RandomGet2

The next number of it
================
*/
u32 RandomGet2(void)
{
    gRandomVar.seed = gRandomVar.seed * 1664525 + 1013904223;

    return gRandomVar.seed ^ (gRandomVar.seed >> 10);
}

/*
================
RandomGetRange2

From lower up to and with upper
================
*/
u16 RandomGetRange2(u16 lower, u16 upper)
{
    u32 randomNum = RandomGet2();

    randomNum = (((randomNum >> 16) * (upper - lower + 1)) >> 16) + lower;

    return randomNum;
}

/*
================
RandomSetNDSeed2

Sets where the other series begins
================
*/
void RandomSetNDSeed2(u32 seedND)
{
    gRandomVar.seedND = seedND;
}

/*
================
RandomGetND2

The next number of it
================
*/
u32 RandomGetND2(void)
{
    sRandomClass *pRandomVars = &gRandomVar;

    pRandomVars->seedND = pRandomVars->seedND * 1664525 + 1013904223;

    return pRandomVars->seedND ^ (pRandomVars->seedND >> 10);
}

/*
================
RandomGetNDRange2

From lower up to and with upper
================
*/
u16 RandomGetNDRange2(u16 lower, u16 upper)
{
    u32 randomNum = RandomGetND2();

    randomNum = (((randomNum >> 16) * (upper - lower + 1)) >> 16) + lower;

    return randomNum;
}
