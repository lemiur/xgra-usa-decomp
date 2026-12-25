// utility.h -- performance monitor

#ifndef UTILITY_H
#define UTILITY_H

/*
================
PerfMonInit

Starts to measure
================
*/
static inline void PerfMonInit(sPerfMon *pPerfMon)
{
    memset(pPerfMon, 0, sizeof(*pPerfMon));
    pPerfMon->count = 0;
    pPerfMon->startTime = GetTimeUS();
}

#endif
