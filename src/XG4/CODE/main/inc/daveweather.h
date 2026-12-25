// daveweather.h -- sine and cosine from the weather's table, for angles of 4096 units a turn

#ifndef DAVEWEATHER_H
#define DAVEWEATHER_H

/*
================
DaveWeatherSin

our name
================
*/
static inline f32 DaveWeatherSin(s32 angle)
{
    return gDaveWeatherVar.sineTable[angle & 4095];
}

/*
================
DaveWeatherCos

our name
================
*/
static inline f32 DaveWeatherCos(s32 angle)
{
    return gDaveWeatherVar.sineTable[(angle + 1024) & 4095];
}

#endif
