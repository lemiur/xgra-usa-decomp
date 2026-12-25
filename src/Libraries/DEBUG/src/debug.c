// debug.c -- debug output, and checks of pointers and of the FPU's state

#include "common.h"

sDebugClass gDebugClass;

/*
================
DebugInit

Prepares the output for the debugger
================
*/
void DebugInit(void)
{
    sDebugClass *pDebugClass = &gDebugClass;

    pDebugClass->userMask = 0xDFFFFFFF;

    snDebugInit();
}

/*
================
DebugPrintf

Prints a text if the mask has one of the bits of user
================
*/
void DebugPrintf(u32 user, char *fmt, ...)
{
    sDebugClass *pDebugClass = &gDebugClass;
    va_list marker;
    char output[4096];

    if (!(pDebugClass->userMask & user)) {
        return;
    }

    va_start(marker, fmt);
    vsprintf(output, fmt, marker);

    printf(output);
}

/*
================
DebugPuts

The same without a format
================
*/
void DebugPuts(u32 user, char *string)
{
    sDebugClass *pDebugClass = &gDebugClass;

    if (!(pDebugClass->userMask & user)) {
        return;
    }

    printf(string);
}

/*
================
DebugSetVisibleUsers

Sets the mask, always to the same in the release. The parameter isn't used
================
*/
void DebugSetVisibleUsers(u32 userMask)
{
    sDebugClass *pDebugClass = &gDebugClass;

    pDebugClass->userMask = 0xDFFFFFFF;
}

/*
================
DebugIsValidPtr

Whether an address can be in the memory of the game
================
*/
bool DebugIsValidPtr(void *ptr)
{
    return ptr > (void *) 0xFFFFF && ptr <= (void *) 0x80FFFFF;
}

/*
================
DebugIsDebuggerPresent

Whether a debugger is connected
================
*/
bool DebugIsDebuggerPresent(void)
{
    return snIsDebuggerRunning();
}

/*
================
DebugCheckFPUState

Prints what went wrong in the floating point unit. False if anything did
================
*/
bool DebugCheckFPUState(void)
{
    static const unsigned int SI = 0x40;
    static const unsigned int SD = 0x20;
    static const unsigned int SO = 0x10;
    static const unsigned int SU = 0x08;
    register unsigned int fpuState;

    GET_FPU_STATE(fpuState);

    if (fpuState & (SI | SD | SO | SU)) {
        if (fpuState & SI) {
            printf("FPU Status : SI flag detected - Invalid Operation\n");
        }
        if (fpuState & SD) {
            printf("FPU Status : SD flag detected - Division by Zero\n");
        }
        if (fpuState & SO) {
            printf("FPU Status : SO flag detected - Overflow\n");
        }
        if (fpuState & SU) {
            printf("FPU Status : SU flag detected - Underflow\n");
        }

        // BUG: writes the flags back as they are; the prototype cleared them first
        SET_FPU_STATE(fpuState);

        return false;
    }

    return true;
}

/*
================
DebugGetCmdLine

Does nothing
================
*/
void DebugGetCmdLine(int *pargc, char ***pargv)
{
}
