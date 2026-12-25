// pedit.c -- particle editor, which is empty in this build

#include "common.h"
#include "maths/inc/vecmat.h"

f32 gpSCAL = 0.019f;
f32 gpSCALz = 0.1f;
s32 gEditing = 0;
s32 gColOverride = 0;
sPeditFontRes *gpPeditFontRes = NULL;
sPeditClass gPeditVars;
sPeditConsoleClass gPeditConVar;

/*
================
PeditInit

Does nothing
================
*/
void PeditInit(void)
{
}

/*
================
PeditControl

Does nothing
================
*/
void PeditControl(void)
{
}

/*
================
PeditDisplay

Does nothing
================
*/
void PeditDisplay(void)
{
}
