// veffect.h -- random numbers for the visual effects

#ifndef VEFFECT_H
#define VEFFECT_H

/*
================
VeffectRandom

A number from min to max. It comes from the series of the particles, which replays don't depend on
================
*/
static inline f32 VeffectRandom(f32 min, f32 max)
{
    u32 number;

    gPSysClass.seed = gPSysClass.seed * 1664525 + 1013904223;
    number = gPSysClass.seed ^ (gPSysClass.seed >> 10);
    number &= 0xFFFF;

    return min + (max - min) * (number / 65535.0f);
}

#endif
