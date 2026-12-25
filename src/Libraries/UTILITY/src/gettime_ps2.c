// gettime_ps2.c -- the time since the start, from the processor's cycle counter

#include "common.h"
#include "utility.h"

static int cycleAlarmID = -1;
sGameTimer gGameTimers[64];
static volatile u32 cycleCountLo;    // volatile: CycleAlarmCallback, an interrupt handler, changes it
static volatile u32 cycleCountHi;    // volatile: the same

/*
================
CycleAlarmCallback

Comes often enough to notice each overflow of the cycle counter
================
*/
static void CycleAlarmCallback(int id, u_short time, void *arg)
{
    u32 count32;

    GET_CYCLE_COUNT(count32);

    if ((cycleCountLo & 0x80000000) && !(count32 & 0x80000000)) {
        cycleCountHi++;
    }

    cycleCountLo = count32;

    cycleAlarmID = iSetAlarm(63000, CycleAlarmCallback, NULL);

    ExitHandler();
}

/*
================
GetCPUTicks

How many cycles the processor has run since the start
================
*/
u64 GetCPUTicks(void)
{
    u32 cycleCountLoCopy;
    u32 cycleCountHiCopy;
    u32 count32;
    u64 count64;

    if (cycleAlarmID == -1) {
        cycleAlarmID = SetAlarm(63000, CycleAlarmCallback, NULL);
    }

    do {
        cycleCountLoCopy = cycleCountLo;
        cycleCountHiCopy = cycleCountHi;
        GET_CYCLE_COUNT(count32);
    } while (cycleCountLoCopy != cycleCountLo);

    if ((cycleCountLoCopy & 0x80000000) && !(count32 & 0x80000000)) {
        cycleCountHiCopy++;
    }

    count64 = ((long) cycleCountHiCopy << 32) | count32;

    return count64;
}

/*
================
GetTimeUS

The same in microseconds
================
*/
u64 GetTimeUS(void)
{
    return GetCPUTicks() * 1000 / 0x48000;
}

/*
================
GetTimeMS

The same in milliseconds
================
*/
u32 GetTimeMS(void)
{
    return GetCPUTicks() / 0x48000;
}

/*
================
PauseMS

Waits
================
*/
void PauseMS(u32 ms)
{
    u32 endTime;

    endTime = GetTimeMS();
    endTime += ms;

    while (1) {
        if (endTime < GetTimeMS()) {
            break;
        }
    }
}
