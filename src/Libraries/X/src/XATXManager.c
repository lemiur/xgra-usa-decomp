// XATXManager.c -- animated textures: which picture of one is shown now

#include "common.h"
#include "maths/inc/vecmat.h"

/*
================
ATXManager_CheckXTX

The texture that is shown now, if this is an animated one, or the texture itself. The first word tells them apart
================
*/
sXTexture *ATXManager_CheckXTX(sXTexture *pTex)
{
    u32 *pTemp = NULL;

    if (!pTex) {
        return NULL;
    }

    pTemp = (u32 *) pTex;
    if (*pTemp == 0xF1D06110) {
        pTex = ATXManager_UpdateATX((sATX *) pTex);
    } else {
        if (*pTemp == 0x7A9ACD10) {
            pTex = ATXManager_UpdateDTX((sDTX *) pTex);
        }
    }

    return pTex;
}

/*
================
ATXManager_UpdateDTX

Nothing yet
================
*/
sXTexture *ATXManager_UpdateDTX(sDTX *pDTX)
{
    return NULL;
}

/*
================
ATXManager_UpdateATX

Goes on with an animated texture, and returns its picture. One with a UID shows the picture of X_ATXSetToFrame
================
*/
sXTexture *ATXManager_UpdateATX(sATX *pATX)
{
    u32 currtime = 1;
    sATXManagerClass *pATXMan = &gATXManagerClass;

    if (pATXMan->pCurrTime) {
        currtime = *pATXMan->pCurrTime;
    }

    if (pATX->UID == 0) {
        if (currtime > pATX->LastTime + pATX->pFrameSeq[pATX->CurrentFrame].Delay) {
            pATX->LastTime = currtime;
            pATX->CurrentFrame++;
            if (pATX->NumFrames) {
                pATX->CurrentFrame %= pATX->NumFrames;
            } else {
                pATX->CurrentFrame = 0;
            }
        } else if (*pATXMan->pCurrTime < pATXMan->OldTime && pATX->LastTime > *pATXMan->pCurrTime) {
            // the timer was set back
            pATX->LastTime = *pATXMan->pCurrTime;
        }

        return pATX->ppFrames[pATX->pFrameSeq[pATX->CurrentFrame].FrameIndex];
    } else {
        if (pATXMan->NumFrames[pATX->UID] == 0) {
            pATXMan->NumFrames[pATX->UID] = pATX->NumFrames;
        }

        return pATX->ppFrames[pATX->pFrameSeq[pATXMan->CurrentFrame[pATX->UID]].FrameIndex];
    }
}

/*
================
ATXSetUpTimer

Sets the clock for the animated textures
================
*/
void ATXSetUpTimer(u32 *pTimer)
{
    gATXManagerClass.pCurrTime = pTimer;
}

/*
================
X_ATXInit

Prepares all UIDs
================
*/
void X_ATXInit(void)
{
    s32 i;
    sATXManagerClass *pATXMan = &gATXManagerClass;

    pATXMan->pCurrTime = NULL;
    pATXMan->OldTime = 0;

    for (i = 0; i < MAX_CONTROL_ATXS; i++) {
        pATXMan->CurrentFrame[i] = 0;
        pATXMan->flags[i] = 0;
        pATXMan->LastTime[i] = 0;
        pATXMan->NumFrames[i] = 0;
    }
}

/*
================
X_ATXPlay

Does nothing
================
*/
void X_ATXPlay(s32 UID)
{
}

/*
================
X_ATXStop

Does nothing
================
*/
void X_ATXStop(s32 UID)
{
}

/*
================
X_ATXSetup

Does nothing
================
*/
void X_ATXSetup(s32 UID, u32 flags)
{
}

/*
================
X_ATXSetToFrame

Sets the picture for a UID
================
*/
void X_ATXSetToFrame(s32 UID, u32 framenum)
{
    sATXManagerClass *pATXMan = &gATXManagerClass;

    pATXMan->CurrentFrame[UID] = framenum;
}

/*
================
X_ATXProcess

Does nothing
================
*/
void X_ATXProcess(u64 time)
{
}

/*
================
X_ATXReset

Starts all UIDs again
================
*/
void X_ATXReset(void)
{
    s32 i;
    sATXManagerClass *pATXMan = &gATXManagerClass;

    pATXMan->OldTime = *pATXMan->pCurrTime;

    for (i = 0; i < MAX_CONTROL_ATXS; i++) {
        pATXMan->CurrentFrame[i] = 0;
        pATXMan->flags[i] = 0;
        pATXMan->LastTime[i] = 0;
        pATXMan->NumFrames[i] = 0;
    }
}
