// Fmv.c -- plays movies, on the whole screen or behind the menus

#include "common.h"
#include "input/inc/Input.h"
#include "maths/inc/vecmat.h"

sFMVClass gFMVVar;

/*
================
FMVInitSprite

The rectangle for a movie: the whole screen
================
*/
void FMVInitSprite(void)
{
    sFMVClass *pG = &gFMVVar;

    Vec3_Set(&pG->spr.pos[0], 0.0f, 0.0f, 0.5f);
    Vec3_Set(&pG->spr.pos[1], pG->renderWidth, 0.0f, 0.5f);
    Vec3_Set(&pG->spr.pos[2], pG->renderWidth, pG->renderHeight, 0.5f);
    Vec3_Set(&pG->spr.pos[3], 0.0f, pG->renderHeight, 0.5f);

    pG->spr.texture[0].x = 0.0f;
    pG->spr.texture[0].y = 0.05f;

    pG->spr.texture[1].x = 1.0f;
    pG->spr.texture[1].y = 0.05f;

    pG->spr.texture[2].x = 1.0f;
    pG->spr.texture[2].y = 1.0f;

    pG->spr.texture[3].x = 0.0f;
    pG->spr.texture[3].y = 1.0f;

    pG->spr.r = 255;
    pG->spr.g = 255;
    pG->spr.b = 255;
    pG->spr.a = 240;
}

/*
================
FMVInit

Prepares the movies
================
*/
void FMVInit(bool bCDMode)
{
    sFMVClass *pG = &gFMVVar;

    pG->bInitialised = true;

    pG->renderWidth = XGetInteger(X_INTEGER_WIDTH);
    pG->renderHeight = XGetInteger(X_INTEGER_HEIGHT);

    pG->movieWidth = XGetInteger(X_INTEGER_WIDTH);
    pG->movieHeight = XGetInteger(X_INTEGER_HEIGHT);
    pG->bHasBackground = false;
    pG->bEnded = true;
    pG->bCDMode = bCDMode;
    FMVInitSprite();
}

/*
================
FMVZoom

Cuts off the edges of a movie, each by a part of its size
================
*/
void FMVZoom(f32 vertical, f32 horizontal)
{
    sFMVClass *pG = &gFMVVar;

    pG->spr.texture[0].x = horizontal;
    pG->spr.texture[0].y = vertical;

    pG->spr.texture[1].x = 1.0f - horizontal;
    pG->spr.texture[1].y = vertical;

    pG->spr.texture[2].x = 1.0f - horizontal;
    pG->spr.texture[2].y = 1.0f - vertical;

    pG->spr.texture[3].x = horizontal;
    pG->spr.texture[3].y = 1.0f - vertical;
}

/*
================
FMVTerm

Ends the movie behind the menus
================
*/
void FMVTerm(void)
{
    sFMVClass *pG = &gFMVVar;

    if (pG->bInitialised) {
        if (pG->bHasBackground) {
            FMVPlatformTerm();
        }
        pG->bHasBackground = false;
    }
}

/*
================
FMVPlay

Plays a movie. After allowExitAfterMS a button ends it. Returns true if it was played to its end, or skipped before it began
================
*/
bool FMVPlay(char *filename, s32 allowExitAfterMS)
{
    sFMVClass *pG = &gFMVVar;
    bool bMovieEnded = false;
    bool bPlayedToEnd = false;
    s32 targetAlpha = pG->spr.a;

    strcpy(pG->fullName, pG->pathName);
    strcat(pG->fullName, filename);
    pG->allowExitAfterMS = allowExitAfterMS;

    if (allowExitAfterMS <= 0) {
        bool bAborted = true;

        // a button that is held for 15 frames skips the movie
        InputPadUpdateState();
        if (InputPadIsButtonHeld(0, PAD_CROSS) || InputPadIsButtonHeld(0, PAD_START)) {
            s32 frames = 15;

            while (frames-- > 0) {
                InputPadUpdateState();
                XSwapBuffers();
                if (!InputPadIsButtonHeld(0, PAD_CROSS) && !InputPadIsButtonHeld(0, PAD_START)) {
                    bAborted = false;
                }
            }

            if (bAborted) {
                return true;
            }
        }
    }

    FMVPlatformInit();
    pG->bEnded = false;
    pG->bFrame = false;

    // the picture fades in
    pG->spr.a = 0;

    while (bMovieEnded == false) {
        if (pG->spr.a < targetAlpha) {
            pG->spr.a += 2;
        }

        InputPadUpdateState();
        if (allowExitAfterMS <= 0 && (InputPadIsButtonHit(0, PAD_CROSS) || InputPadIsButtonHit(0, PAD_START)
                || InputPadIsButtonHit(1, PAD_CROSS) || InputPadIsButtonHit(1, PAD_START))) {
            bMovieEnded = true;
            DebugPrintf(4, "Movie Aborted\n");
        } else {
            bMovieEnded = FMVPlatformProcess();
            if (bMovieEnded) {
                bPlayedToEnd = true;
            }
        }

        allowExitAfterMS -= 16;
    }

    FMVInitSprite();

    XScissor(0, 0, 640, 576);
    XClearColor(0, 0, 0, 0);
    XClear(3);
    XSwapBuffers();
    XClear(3);
    XSwapBuffers();

    FMVPlatformTerm();

    return bPlayedToEnd;
}

/*
================
FMVPlayBackground

Starts a movie behind the menus
================
*/
bool FMVPlayBackground(char *filename)
{
    sFMVClass *pG = &gFMVVar;

    strcpy(pG->fullName, pG->pathName);
    strcat(pG->fullName, filename);

    FMVPlatformInit();
    pG->bEnded = false;
    pG->bFrame = false;
    pG->bHasBackground = true;

    return true;
}

/*
================
FMVChangeBackground

Changes to another movie there, or to none with an empty name. False if there is nothing to change
================
*/
bool FMVChangeBackground(char *filename)
{
    sFMVClass *pG = &gFMVVar;
    char buffer[256];

    if (*filename) {
        if (pG->fullName[0] == '\0') {
            return FMVPlayBackground(filename);
        }

        strcpy(buffer, pG->pathName);
        strcat(buffer, filename);

        if (strcasecmp(pG->fullName, buffer)) {
            strcpy(pG->fullName, buffer);

            // FMVPlayBackgroundUpdate starts the new movie
            pG->bEnded = 2;
            pG->bFrame = false;

            return true;
        }
    } else {
        if (pG->fullName[0]) {
            FMVTerm();
            pG->bHasBackground = false;
            pG->bEnded = 2;
            pG->fullName[0] = '\0';

            return true;
        }
    }

    return false;
}

/*
================
FMVPlayBackgroundUpdate

Goes on with the movie, and starts it again at its end
================
*/
bool FMVPlayBackgroundUpdate(void)
{
    sFMVClass *pG = &gFMVVar;

    if (pG->bHasBackground) {
        if (pG->bEnded == false) {
            pG->bEnded = FMVPlatformBackgroundProcess();
        }

        if (pG->bEnded) {
            FMVPlatformLoop();
        }

        return pG->bEnded;
    } else {
        return true;
    }
}

/*
================
FMVPlayBackgroundDraw

Draws its picture
================
*/
void FMVPlayBackgroundDraw(void)
{
    FMVPlatformBlit();
}

/*
================
FMVChDir

Sets the folder that the movies are in
================
*/
void FMVChDir(char *pathName)
{
    sFMVClass *pG = &gFMVVar;

    strcpy(pG->pathName, pathName);
}
