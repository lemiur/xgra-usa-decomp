// snd.c -- the part of the sound library that every platform has

#include "common.h"
#include "maths/inc/vecmat.h"

/*
================
SndOneShotPlay

Plays a sound once. Its source is freed at its end
================
*/
s32 SndOneShotPlay(s32 bank, s32 sound)
{
    s32 sourceNum;

    sourceNum = SndCreateSource(bank, sound);
    if (sourceNum != -1) {
        SndPlay(sourceNum, 0);
        SndDestroySource(sourceNum, SND_DESTROY_AT_END);
    }
    return sourceNum;
}
