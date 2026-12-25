// fecharanim.c -- the riders' films on the character select screen

#include "common.h"
#include "res/inc/res.h"

char filename[] = { };
sFeAnimClass gFeAnimClass;

/*
================
FeAnimInit

Loads the pictures and films
================
*/
void FeAnimInit(void)
{
    sFeAnimClass *pFeAnimClass = &gFeAnimClass;

    pFeAnimClass->pRes = NULL;

    ResLoad(filename, (void **) &pFeAnimClass->pRes, 10);

    pFeAnimClass->animShowing = -1;

    pFeAnimClass->pCurrFrame = NULL;
    XCreateTexture(&pFeAnimClass->pCurrFrame, 256, 256, X_TEXTURE_HARDWARE_TARGET);

    pFeAnimClass->loaded = true;
    pFeAnimClass->playing = -1;

    MpegLvlInit();
}

/*
================
FeAnimTerm

Frees them
================
*/
void FeAnimTerm(void)
{
    sFeAnimClass *pFeAnimClass = &gFeAnimClass;

    FeAnimStop();

    ResFree((void **) &pFeAnimClass->pRes);

    pFeAnimClass->playing = -1;
    pFeAnimClass->animShowing = -1;
    pFeAnimClass->loaded = false;

    XDeleteTexture(&pFeAnimClass->pCurrFrame);
    MpegLvlTerm();
}

/*
================
FeAnimRenderFrontEnd

Gives a sprite of the menu the film, or the still picture until it runs
================
*/
void FeAnimRenderFrontEnd(sFeckObjectSprite *pSprite)
{
    sFeAnimClass *pFeAnimClass = &gFeAnimClass;

    pSprite->state[0].pTexture = NULL;

    if (pFeAnimClass->playing >= 2) {
        pSprite->state[0].pTexture = (sFeckTexture *) pFeAnimClass->pCurrFrame;
    } else if (pFeAnimClass->animShowing != -1) {
        pSprite->state[0].pTexture = (sFeckTexture *) pFeAnimClass->pRes->pStills[pFeAnimClass->animShowing];
    } else {
        pSprite->state[0].pTexture = (sFeckTexture *) pFeAnimClass->pRes->pStills[0];
    }
}

/*
================
FeAnimSetAnim

Chooses a rider, or -1 for none. State says whether the rider has been chosen for the race
================
*/
void FeAnimSetAnim(int Anim, int State)
{
    sFeAnimClass *pFeAnimClass = &gFeAnimClass;

    if (pFeAnimClass->animShowing != Anim) {
        FeAnimStop();
    }

    pFeAnimClass->animShowing = Anim;
    pFeAnimClass->isSelected = State;
}

/*
================
FeAnimUpdate

A rider's two films, one for waiting and one for being chosen, are streamed in one after the other. playing says how far that is:
-3 and -2 free what a stopped load has left, -1 to 1 load, and from 2 on a film runs
================
*/
void FeAnimUpdate(void)
{
    sFeAnimClass *pFeAnimClass = &gFeAnimClass;
    sFeAnimMainRes *pRes = pFeAnimClass->pRes;

    switch (pFeAnimClass->playing) {
    case -3:
        if (ResIsStreamLoaded((void *) pFeAnimClass->resIdle)) {
            ResStreamFree(pRes, (void **) pFeAnimClass->resIdle);
            pFeAnimClass->resIdle = 0;
            pFeAnimClass->playing = -1;
        } else {
            ResStreamLoad(pRes, (void **) pFeAnimClass->resIdle, NULL);
        }
        break;

    case -2:
        if (ResIsStreamLoaded((void *) pFeAnimClass->resReact)) {
            ResStreamFree(pRes, (void **) pFeAnimClass->resReact);
            pFeAnimClass->resReact = 0;
            pFeAnimClass->playing = -1;
        } else {
            ResStreamLoad(pRes, (void **) pFeAnimClass->resReact, NULL);
        }
        break;

    case -1:
        if (pFeAnimClass->animShowing != -1) {
            pFeAnimClass->resIdle = (s32) &pRes->pAnimations[pFeAnimClass->animShowing];
            pFeAnimClass->mpegSizeIdle = ResStreamGetSize(pRes, (void **) pFeAnimClass->resIdle);
            ResStreamLoad(pRes, (void **) pFeAnimClass->resIdle, NULL);
            pFeAnimClass->playing = 0;
        }
        break;

    case 0:
        if (ResIsStreamLoaded((void *) pFeAnimClass->resIdle)) {
            pFeAnimClass->resReact = (s32) &pRes->pAnimations[pFeAnimClass->animShowing + 8];
            pFeAnimClass->mpegSizeReact = ResStreamGetSize(pRes, (void **) pFeAnimClass->resReact);
            ResStreamLoad(pRes, (void **) pFeAnimClass->resReact, NULL);
            pFeAnimClass->playing = 1;
        } else {
            ResStreamLoad(pRes, (void **) pFeAnimClass->resIdle, NULL);
        }
        break;

    case 1:
        if (ResIsStreamLoaded((void *) pFeAnimClass->resReact)) {
            if (!pFeAnimClass->isSelected) {
                pFeAnimClass->mpegID =
                        MpegAddTextureMovie(*(u8 **) pFeAnimClass->resIdle, pFeAnimClass->mpegSizeIdle, pFeAnimClass->pCurrFrame, 0);
                MpegMovieStatus(pFeAnimClass->mpegID, 5);
                pFeAnimClass->playing = 2;
                pFeAnimClass->skipFrame = 0;
            } else {
                pFeAnimClass->mpegID =
                        MpegAddTextureMovie(*(u8 **) pFeAnimClass->resReact, pFeAnimClass->mpegSizeReact, pFeAnimClass->pCurrFrame, 0);
                MpegMovieStatus(pFeAnimClass->mpegID, 1);
                pFeAnimClass->playing = 3;
                pFeAnimClass->skipFrame = 0;
            }
        } else {
            ResStreamLoad(pRes, (void **) pFeAnimClass->resReact, NULL);
        }
        break;

    case 2:
        if (pFeAnimClass->isSelected) {
            MpegFreeMovie(pFeAnimClass->mpegID);
            pFeAnimClass->mpegID = 0;
            pFeAnimClass->mpegID =
                    MpegAddTextureMovie(*(u8 **) pFeAnimClass->resReact, pFeAnimClass->mpegSizeReact, pFeAnimClass->pCurrFrame, 0);
            MpegMovieStatus(pFeAnimClass->mpegID, 1);
            pFeAnimClass->playing = 3;
            pFeAnimClass->skipFrame = 0;
        }
        // fall through

    case 3:
        if (MpegMovieGetStatus(pFeAnimClass->mpegID) & 2) {
            pFeAnimClass->playing = 4;
        }
        break;

    case 4:
        break;
    }

    if (!pFeAnimClass->skipFrame) {
        MpegPlayAllTextures();
        MpegUploadAllTextures();
    }

    pFeAnimClass->skipFrame = !pFeAnimClass->skipFrame;
}

/*
================
FeAnimStop

Stops the film, and frees both
================
*/
void FeAnimStop(void)
{
    sFeAnimClass *pFeAnimClass = &gFeAnimClass;
    sFeAnimMainRes *pRes = pFeAnimClass->pRes;

    if (pFeAnimClass->playing >= 2) {
        MpegFreeMovie(pFeAnimClass->mpegID);
        pFeAnimClass->mpegID = 0;
    }

    switch (pFeAnimClass->playing) {
    case -3:
    case -2:
    case -1:
        break;

    case 0:
        pFeAnimClass->playing = -3;
        break;

    case 1:
        ResStreamFree(pRes, (void **) pFeAnimClass->resIdle);
        pFeAnimClass->resIdle = 0;
        pFeAnimClass->playing = -2;
        break;

    default:
        ResStreamFree(pRes, (void **) pFeAnimClass->resReact);
        pFeAnimClass->resReact = 0;
        ResStreamFree(pRes, (void **) pFeAnimClass->resIdle);
        pFeAnimClass->resIdle = 0;
        pFeAnimClass->playing = -1;
        break;
    }

    pFeAnimClass->animShowing = -1;
}

/*
================
FeAnimGetState

playing, see FeAnimUpdate
================
*/
s32 FeAnimGetState(void)
{
    sFeAnimClass *pFeAnimClass = &gFeAnimClass;

    return pFeAnimClass->playing;
}
