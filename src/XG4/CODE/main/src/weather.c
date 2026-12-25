// weather.c -- the weather of each screen: rain on the lens, clouds and dust, and how it starts, stops and fades

#include "common.h"
#include "maths/inc/vecmat.h"
#include "cycle.h"
#include "maths/inc/maths.h"

sVec3 gWHPMin = { 0.0f, 0.0f, 0.5f };
sVec3 gWHPMax = { 0.0f, 0.0f, 0.5f };
u32 gWhiteOut = 0x80000000;
f32 gClipScale = 1.5f;
f32 uwScaleX = 1.7f;
f32 gUVStop = 1.0f;
f32 gFovDivisorX = 1.0f;
f32 gFovDivisorY = 1.0f;
f32 gCentreX = 0.5f;
f32 gCentreY = 0.5f;
f32 gSpawnCentre = 1.0f;
f32 gDustLeftBias = 0.1f;
f32 gDustRightBias = 0.1f;
sWeatherClass gWeatherVar;

/*
================
WeatherInit

Sets up the table for WeatherGetFOVValue, and the rain
================
*/
void WeatherInit(void)
{
    gWeatherVar.fovTable[0] = 1.56f;
    gWeatherVar.fovTable[1] = 1.4f;
    gWeatherVar.fovTable[2] = 1.26f;
    gWeatherVar.fovTable[3] = 1.12f;
    gWeatherVar.fovTable[4] = 1.0f;
    gWeatherVar.fovTable[5] = 0.905f;
    gWeatherVar.fovTable[6] = 0.82f;
    gWeatherVar.fovTable[7] = 0.74f;
    gWeatherVar.fovTable[8] = 0.68f;
    gWeatherVar.fovTable[9] = 0.62f;
    gWeatherVar.fovTable[10] = 0.57f;
    gWeatherVar.fovTable[11] = 0.52f;
    gWeatherVar.fovTableMin = 35.0f;
    gWeatherVar.fovTableMax = 90.0f;

    DaveWeatherRainInit();
}

/*
================
WeatherGetFOVValue

How large the picture is at a field of view, from a table with a value for every 5 degrees
================
*/
f32 WeatherGetFOVValue(f32 fov)
{
    s32 integer;
    f32 rem;
    f32 fovVal;

    if (fov <= gWeatherVar.fovTableMin) {
        return gWeatherVar.fovTable[0];
    }
    if (fov >= gWeatherVar.fovTableMax) {
        return gWeatherVar.fovTable[11];
    }

    integer = fov;
    integer -= gWeatherVar.fovTableMin;
    integer /= 5;
    rem = fov - gWeatherVar.fovTableMin;
    rem -= integer * 5;

    fovVal = gWeatherVar.fovTable[integer];
    rem /= 5.0f;
    fovVal += (gWeatherVar.fovTable[integer + 1] - fovVal) * rem;

    return fovVal;
}

/*
================
WeatherTerm

Ends the weather of all screens
================
*/
void WeatherTerm(void)
{
    u32 ct;

    for (ct = 0; ct < gWeatherVar.numScreens; ct++) {
        if (gWeatherVar.weatherActive[ct]) {
            WeatherRemove(&gWeatherVar.weather[ct]);
            gWeatherVar.weatherActive[ct] = 0;
        }
    }
}

/*
================
WeatherInitClip

Sets how much a camera sees
================
*/
void WeatherInitClip(u32 cameraNum, u32 cameraMax, sVec3 *pClipMin, sVec3 *pClipMax)
{
    Vec3_Copy(&gWeatherVar.clipMin[cameraNum], pClipMin);
    Vec3_Copy(&gWeatherVar.clipMax[cameraNum], pClipMax);
    Vec3_Copy(&gWeatherVar.clipOuterMin[cameraNum], pClipMin);
    Vec3_Copy(&gWeatherVar.clipOuterMax[cameraNum], pClipMax);
    Vec3_Scale(&gWeatherVar.clipOuterMin[cameraNum], gClipScale);
    Vec2_Scale((sVec2 *) &gWeatherVar.clipOuterMax[cameraNum], gClipScale);
    Vec3_ScaleCopy(&gWeatherVar.clipBlob[cameraNum], pClipMin, 0.95f);
}

/*
================
WeatherAdd

Sets up the weather of a screen: 0 rain, 1 snow, 2 dust
================
*/
void WeatherAdd(s32 type, u32 screen, u32 rate, u32 mode, u32 time)
{
    sWeather *pWeather;
    u32 ct;

    pWeather = &gWeatherVar.weather[screen];

    pWeather->type = type;
    pWeather->rate = rate;
    pWeather->screen = screen;
    pWeather->whiteOut = 0;
    pWeather->mode = mode;
    pWeather->whiteOutStep = 0;
    pWeather->whiteOutFade = 0;

    gWeatherVar.snowClipScX = 1.0f;
    gWeatherVar.snowClipScY = 1.0f;
    gWeatherVar.snowClipScOuterX = 1.0f;
    gWeatherVar.snowClipScOuterY = 1.0f;
    gWeatherVar.snowClipScRespX = 1.0f;
    gWeatherVar.snowClipScRespY = 1.0f;
    gWeatherVar.intros = 0;

    WeatherAllocateFunctions(pWeather);

    pWeather->pRes = gWeatherVar.pWeatherRes;

    pWeather->pSetupFn(pWeather, time);

    for (ct = 0; ct < gWeatherVar.pWeatherRes->numTextures; ct++) {
        sXTexture *pTexture = gWeatherVar.pWeatherRes->ppTextures[ct];

        pWeather->pTexture[ct] = pTexture;
    }
}

/*
================
WeatherRemove

Ends the weather of a screen
================
*/
void WeatherRemove(sWeather *pWeather)
{
    if (pWeather->pTerminateFn) {
        pWeather->pTerminateFn(pWeather);
    }
}

/*
================
WeatherUpdate

Moves the weather of all screens
================
*/
void WeatherUpdate(u32 time)
{
    u32 ct;

    gWeatherVar.timeDeltaScale = (time - gWeatherVar.timePrev) / 17.0f;
    gWeatherVar.timePrev = time;

    for (ct = 0; ct < gWeatherVar.numScreens; ct++) {
        if (gWeatherVar.weatherActive[ct] > 1) {
            if (gWeatherVar.weather[ct].pControlFn) {
                gWeatherVar.weather[ct].pControlFn(&gWeatherVar.weather[ct], time);
            }
        }
    }
}

/*
================
WeatherRender

Draws the weather of a screen
================
*/
void WeatherRender(u32 screen)
{
    if (gWeatherVar.weatherActive[screen] > 1) {
        if (gWeatherVar.weather[screen].pRenderFn) {
            gWeatherVar.weather[screen].pRenderFn(&gWeatherVar.weather[screen]);
        }
    }
}

/*
================
WeatherToggle

Turns the weather of a screen on or off. With flag it starts anew if it is on already
================
*/
void WeatherToggle(u32 onoff, u32 screen, u32 flag)
{
    if (gWeatherVar.pWeatherRes) {
        if (onoff) {
            if (flag) {
                if (gWeatherVar.weatherActive[screen] == 3) {
                    WeatherStop(1, screen, 0);
                    gDaveWeatherVar.rain[screen].raining = 0;
                    WeatherStart(gWeatherVar.flags, screen, gWeatherVar.rate, gWeatherVar.startMode, 0);
                    gDaveWeatherVar.rain[screen].raining = 200;
                } else {
                    WeatherStart(gWeatherVar.flags, screen, gWeatherVar.rate, gWeatherVar.startMode, 0);
                    gDaveWeatherVar.rain[screen].raining = 200;
                }
            } else {
                WeatherStart(gWeatherVar.flags, screen, gWeatherVar.rate, gWeatherVar.startMode, 0);
            }
            gDaveWeatherVar.snow[screen].snowing = 200;
        } else {
            if (gWeatherVar.weatherActive[screen] == 3) {
                WeatherStop(1, screen, 0);
            }
        }
    }
}

/*
================
WeatherReplayHandle

Turns the weather of a screen on or off in a replay: with mode 0 as it is at the bike, with mode 1 as onoff says
================
*/
void WeatherReplayHandle(u32 mode, u32 screen, u32 onoff)
{
    if (gWeatherVar.pWeatherRes) {
        if (mode == 0) {
            gWeatherVar.weatherReplay[screen] = 0;

            if (CycleGetCycle(screen)->bBikeWeather) {
                if (gWeatherVar.weatherActive[screen] != 3) {
                    WeatherStart(gWeatherVar.flags, screen, gWeatherVar.rate, gWeatherVar.startMode, 0);
                }
            } else {
                if (gWeatherVar.weatherActive[screen] == 3) {
                    WeatherStop(1, screen, 0);
                }
            }
        }

        if (mode == 1) {
            if (onoff) {
                if (gWeatherVar.weatherActive[screen] != 3) {
                    WeatherStart(gWeatherVar.flags, screen, gWeatherVar.rate, gWeatherVar.startMode, 0);
                }
            } else {
                if (gWeatherVar.weatherActive[screen] == 3) {
                    WeatherStop(1, screen, 0);
                }
            }
        }
    }
}

/*
================
WeatherStart

Turns the weather of a screen on. weatherActive is 0 before it is set up, 1 while it is off, 3 while it is on and 2 until the last drops
are gone
================
*/
void WeatherStart(u32 mode, u32 screen, u32 rate, u32 flags, u32 time)
{
    if (gWeatherVar.pWeatherRes) {
        gDaveWeatherVar.rain[screen].raining = 200;
        gDaveWeatherVar.snow[screen].snowing = 2;

        if (gWeatherVar.weatherActive[screen] == 0) {
            WeatherAdd(gWeatherVar.pWeatherRes->type, screen, rate, mode, time);
            gWeatherVar.weatherActive[screen] = 3;
            WeatherInitValues(&gWeatherVar.weather[screen], rate, flags, time);
        } else {
            WeatherInitValues(&gWeatherVar.weather[screen], rate, flags, time);
            gWeatherVar.weatherActive[screen] = 3;
        }
    }
}

/*
================
WeatherStop

Turns the weather of a screen off, with mode 1 at once
================
*/
void WeatherStop(u32 mode, u32 screen, u32 time)
{
    if (mode == 1) {
        if (gWeatherVar.weatherActive[screen] == 3) {
            gWeatherVar.weatherActive[screen] = 1;
        }

        gDaveWeatherVar.rain[screen].raining = 0;
        gDaveWeatherVar.snow[screen].snowing = 1;
    } else {
        if (gWeatherVar.weatherActive[screen] == 3) {
            if (gWeatherVar.weather[screen].type == 1 || gWeatherVar.weather[screen].type == 4) {
                gWeatherVar.weatherActive[screen] = 1;
                gDaveWeatherVar.snow[screen].snowing = 1;
            } else {
                gWeatherVar.weatherActive[screen] = 2;
                gDaveWeatherVar.rain[screen].raining = 0;
                gDaveWeatherVar.snow[screen].snowing = 1;
            }
        }
    }
}

/*
================
WeatherLevelStop

Does nothing
================
*/
void WeatherLevelStop(u32 level)
{
}

/*
================
WeatherReset

Starts the weather over, without drops
================
*/
void WeatherReset(void)
{
    u32 ct;
    u32 ct2;
    u32 ct3;
    sWeather *pWeather;
    sWeatherPart *pPart;

    for (ct = 0; ct < gWeatherVar.numScreens; ct++) {
        if (gWeatherVar.weatherActive[ct]) {
            pWeather = &gWeatherVar.weather[ct];

            for (ct2 = 0; ct2 < 3; ct2++) {
                pWeather->partList[ct2].curPartsActive = 0;
                pWeather->partList[ct2].timeLastSpawned = 0;
                pWeather->partList[ct2].active = 3;

                pPart = pWeather->partList[ct2].pPartStart;
                for (ct3 = 0; ct3 < pWeather->partList[ct2].numParts; ct3++, pPart = pPart->pNext) {
                    pPart->active = 0;
                    pPart->timeStarted = 0;
                }
            }

            if (pWeather->flags & 2) {
                pWeather->startstop = 1;
            } else {
                pWeather->startstop = 0;
            }
        }
    }
}

/*
================
WeatherTypeStartGrid

Turns the weather on for the start of a race, or prepares it only. That depends on the level
================
*/
void WeatherTypeStartGrid(u32 level)
{
    switch (level) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 9:
    case 10:
    case 25:
    case 26:
    case 27:
    case 28:
        WeatherTypeStart(1);
        break;
    default:
        WeatherTypeStart(0);
        break;
    }
}

/*
================
WeatherTypeStart

Turns the weather of all screens on with mode 1, otherwise it is only prepared
================
*/
void WeatherTypeStart(u32 mode)
{
    u32 ct;

    if (gWeatherVar.rate) {
        if (mode == 1) {
            for (ct = 0; ct < gWeatherVar.numScreens; ct++) {
                WeatherStart(gWeatherVar.flags, ct, gWeatherVar.rate, gWeatherVar.startMode, 0);
            }
        } else {
            for (ct = 0; ct < gWeatherVar.numScreens; ct++) {
                WeatherStart(gWeatherVar.flags, ct, gWeatherVar.rate, gWeatherVar.startMode, 0);
                WeatherStop(1, ct, 0);
            }
        }
    }
}

/*
================
WeatherTypeSetup

Chooses the weather, and how much of it there is
================
*/
void WeatherTypeSetup(u32 numScreens, eWeather weather)
{
    gWeatherVar.numScreens = numScreens;
    gWeatherVar.flags = 0;
    gWeatherVar.startMode = 2;

    switch (weather) {
    case WEATHER_RAIN:
        gWeatherVar.flags = 1;
        gWeatherVar.rate = 120;
        gWeatherVar.pWeatherRes = gGameVar.pCoreRes->pWeather->ppRes[0];
        break;
    case WEATHER_RAIN_LIGHT:
        gWeatherVar.flags = 0;
        gWeatherVar.rate = 240;
        gWeatherVar.pWeatherRes = gGameVar.pCoreRes->pWeather->ppRes[0];
        break;
    case WEATHER_SNOW:
        gWeatherVar.flags = 1;
        gWeatherVar.rate = 40;
        gWeatherVar.pWeatherRes = gGameVar.pCoreRes->pWeather->ppRes[1];
        break;
    case WEATHER_SNOW_LIGHT:
        gWeatherVar.flags = 0;
        gWeatherVar.rate = 40;
        gWeatherVar.pWeatherRes = gGameVar.pCoreRes->pWeather->ppRes[1];
        break;
    case WEATHER_DUST:
        gWeatherVar.flags = 1;
        gWeatherVar.rate = 120;
        gWeatherVar.pWeatherRes = gGameVar.pCoreRes->pWeather->ppRes[2];
        break;
    case WEATHER_DUST_LIGHT:
        gWeatherVar.flags = 0;
        gWeatherVar.rate = 120;
        gWeatherVar.pWeatherRes = gGameVar.pCoreRes->pWeather->ppRes[2];
        break;
    default:
        gWeatherVar.rate = 0;
        gWeatherVar.pWeatherRes = NULL;
        break;
    }
}

/*
================
WeatherInitValues

Starts the weather of a screen over, without drops
================
*/
void WeatherInitValues(sWeather *pWeather, u32 rate, u32 flags, u32 time)
{
    u32 ct;
    u32 ct2;
    sWeatherPart *pPart;

    for (ct = 0; ct < 3; ct++) {
        pWeather->partList[ct].curPartsActive = 0;
        pWeather->partList[ct].timeLastSpawned = 0;
        pWeather->partList[ct].active = 3;

        pPart = pWeather->partList[ct].pPartStart;
        for (ct2 = 0; ct2 < pWeather->partList[ct].numParts; ct2++, pPart = pPart->pNext) {
            pPart->active = 0;
            pPart->timeStarted = 0;
        }
    }

    pWeather->rate = rate;
    pWeather->flags = flags;

    if (flags & 2) {
        pWeather->startstop = 1;
    } else {
        pWeather->startstop = 0;
    }

    if (pWeather->type == 1) {
        WeatherSnowIntrocams(pWeather);
    }
}

/*
================
WeatherAllocateFunctions

Sets the functions for the type of a weather
================
*/
void WeatherAllocateFunctions(sWeather *pWeather)
{
    switch (pWeather->type) {
    case 0:
        pWeather->pSetupFn = WeatherRainSetup;
        pWeather->pControlFn = WeatherRainControl;
        pWeather->pTerminateFn = WeatherRainTerminate;
        pWeather->pRenderFn = WeatherRainRender;
        break;
    case 1:
        pWeather->pSetupFn = WeatherSnowSetup;
        pWeather->pControlFn = WeatherSnowControl;
        pWeather->pTerminateFn = WeatherSnowTerminate;
        pWeather->pRenderFn = WeatherSnowRender;
        break;
    case 2:
        pWeather->pSetupFn = WeatherDustSetup;
        pWeather->pControlFn = WeatherDustControl;
        pWeather->pTerminateFn = WeatherDustTerminate;
        pWeather->pRenderFn = WeatherDustRender;
        break;
    }
}

/*
================
WeatherAllocateRenderMem

Gets the memory for the vertices of a list, and fills in what never changes
================
*/
void WeatherAllocateRenderMem(sWeather *pWeather, u32 numQuads, u32 type)
{
    u32 ct;
    u8 *pEdges;
    sVec2 *pUVs;

    pWeather->partList[type].pQuadEdges = NULL;

    if (numQuads) {
        MemBlockAllocLo((memHandle *) &pWeather->partList[type].pQuadEdges,
                numQuads * 4 * (sizeof(u8) + sizeof(sVec2) + sizeof(u32) + sizeof(sVec3)));

        pWeather->partList[type].pQuadUVs = (sVec2 *) (pWeather->partList[type].pQuadEdges + numQuads * 4);
        pWeather->partList[type].pQuadRGBAs = (u32 *) (pWeather->partList[type].pQuadUVs + numQuads * 4);
        pWeather->partList[type].pQuadXYZs = (sVec3 *) (pWeather->partList[type].pQuadRGBAs + numQuads * 4);

        pEdges = pWeather->partList[type].pQuadEdges;
        pUVs = pWeather->partList[type].pQuadUVs;

        for (ct = 0; ct < numQuads; ct++) {
            *pEdges++ = 1;
            *pEdges++ = 0;
            *pEdges++ = 0;
            *pEdges++ = 0;

            pUVs->x = 0.0f; pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 1.0f; pUVs->y = 0.0f;
            pUVs++;
            pUVs->x = 0.0f; pUVs->y = 1.0f;
            pUVs++;
            pUVs->x = 1.0f; pUVs->y = 1.0f;
            pUVs++;
        }

        pWeather->partList[type].numQuadsMax = numQuads;
        pWeather->partList[type].numQuads = numQuads;
    }
}

/*
================
WeatherAllocatePart

Fills a list with drops or clouds that aren't in use
================
*/
void WeatherAllocatePart(sWeather *pWeather, u32 numParts, u32 type, u32 time)
{
    u32 ct;

    pWeather->partList[type].pPartStart = NULL;
    pWeather->partList[type].pPartEnd = NULL;

    for (ct = 0; ct < numParts; ct++) {
        sWeatherPart *pPart = WeatherPartListAdd(pWeather, type);
        pPart->active = 0;
    }
}

/*
================
WeatherFreeRenderMem

Frees the memory for the vertices of a list
================
*/
void WeatherFreeRenderMem(sWeather *pWeather, u32 type)
{
    if (pWeather->partList[type].numQuadsMax) {
        MemBlockFree((memHandle *) &pWeather->partList[type].pQuadEdges);
        pWeather->partList[type].pQuadEdges = NULL;
    }
}

/*
================
WeatherFreePart

Frees the drops or clouds of a list
================
*/
void WeatherFreePart(sWeather *pWeather, u32 type)
{
    u32 ct;
    sWeatherPart *pPart;
    sWeatherPart *pNext;

    pPart = pWeather->partList[type].pPartStart;

    for (ct = 0; ct < pWeather->partList[type].numParts; ct++) {
        pNext = pPart->pNext;
        WeatherPartListRemove(pWeather, pPart, type);
        pPart = pNext;
    }

    pWeather->partList[type].pPartStart = NULL;
    pWeather->partList[type].pPartEnd = NULL;
    pWeather->partList[type].numParts = 0;
}

/*
================
WeatherPartListAdd

Adds a drop or a cloud at the end of a list
================
*/
sWeatherPart *WeatherPartListAdd(sWeather *pWeather, u32 type)
{
    sWeatherPart *pPartTemp;
    sWeatherPart *pPart = NULL;

    MemBlockAllocLo((memHandle *) &pPart, sizeof(sWeatherPart));

    if (pWeather->partList[type].pPartStart == NULL) {
        pWeather->partList[type].pPartStart = pPart;
        pWeather->partList[type].pPartEnd = pPart;
        pPart->pNext = NULL;
        pPart->pPrev = NULL;
    } else {
        pPartTemp = pWeather->partList[type].pPartEnd;
        pWeather->partList[type].pPartEnd = pPart;
        pPartTemp->pNext = pPart;
        pPart->pPrev = pPartTemp;
        pPart->pNext = NULL;
    }
    pWeather->partList[type].numParts++;

    pPart->active = 0;
    return pPart;
}

/*
================
WeatherPartListRemove

Takes a drop or a cloud out of a list, and frees it
================
*/
void WeatherPartListRemove(sWeather *pWeather, sWeatherPart *pPart, u32 type)
{
    if (pWeather->partList[type].pPartStart->pNext == NULL && pWeather->partList[type].pPartStart->pPrev == NULL) {
        pWeather->partList[type].pPartStart = NULL;
    } else {
        if (pPart->pNext) {
            if (pPart->pPrev) {
                pPart->pPrev->pNext = pPart->pNext;
                pPart->pNext->pPrev = pPart->pPrev;
            } else {
                pPart->pNext->pPrev = NULL;
                pWeather->partList[type].pPartStart = pPart->pNext;
            }
        } else {
            pPart->pPrev->pNext = NULL;
            pWeather->partList[type].pPartEnd = pPart->pPrev;
        }
    }

    MemBlockFree((memHandle *) &pPart);
    pWeather->partList[type].numParts--;
}

/*
================
WeatherRainSetup

Sets up the rain of a screen. List 0 has the drops on the lens, list 1 the clouds
================
*/
void WeatherRainSetup(sWeather *pWeather, u32 time)
{
    u32 numBlobs;
    u32 numClouds;
    sWeatherPartList *pListBlob;
    sWeatherPartList *pListCloud;

    numBlobs = 12000 / pWeather->rate;
    numClouds = 1200 / pWeather->rate;

    switch (gWeatherVar.numScreens) {
    case 2:
        numBlobs /= 2;
        numClouds /= 2;
        pWeather->rate /= 2;
        break;
    case 3:
    case 4:
        numBlobs /= 4;
        numClouds /= 4;
        pWeather->rate /= 4;
        break;
    }

    WeatherAllocateRenderMem(pWeather, numBlobs * 3, 0);
    WeatherAllocateRenderMem(pWeather, numClouds, 1);
    WeatherAllocatePart(pWeather, numBlobs, 0, time);
    WeatherAllocatePart(pWeather, numClouds, 1, time);

    pListBlob = &pWeather->partList[0];
    pListCloud = &pWeather->partList[1];

    pListBlob->control.partSizeMax = 45.0f;
    pListBlob->control.partSizeMin = 20.0f;

    if (pWeather->type == 6) {
        pListBlob->control.velMin.x = -5.0f;
        pListBlob->control.velMin.y = 50.0f;
        pListBlob->control.velMax.x = 10.0f;
        pListBlob->control.velMax.y = 100.0f;
    } else {
        pListBlob->control.velMin.x = -15.0f;
        pListBlob->control.velMin.y = 150.0f;
        pListBlob->control.velMax.x = 30.0f;
        pListBlob->control.velMax.y = 300.0f;
    }

    pListBlob->control.velChangeMin = 100;
    pListBlob->control.velChangeMax = 1000;

    pListBlob->control.lifetimeMin = 4000;
    pListBlob->control.lifetimeMax = 8000;

    // the colour of a drop, and the alpha from which it fades
    pListBlob->control.colourMax = 0xFFFFFFFF;
    pListBlob->control.colourMin = 0xFF;

    pListCloud->control.partSizeMax = 14000.0f;
    pListCloud->control.partSizeMin = 11000.0f;

    pListCloud->control.velMin.x = -300.0f;
    pListCloud->control.velMin.y = 0.0f;
    pListCloud->control.velMin.z = -300.0f;

    pListCloud->control.velMax.x = 300.0f;
    pListCloud->control.velMax.y = 450.0f;
    pListCloud->control.velMax.z = 400.0f;

    pListCloud->control.velChangeMin = 200;
    pListCloud->control.velChangeMax = 400;

    pListCloud->control.lifetimeMin = 1000;
    pListCloud->control.lifetimeMax = 1600;

    pListCloud->control.rotationMin = -30.0f;
    pListCloud->control.rotationMax = 30.0f;

    pWeather->limitMin.x = gWeatherVar.clipMin[pWeather->screen].x * 20.0f;
    pWeather->limitMin.y = gWeatherVar.clipMin[pWeather->screen].y * 20.0f;
    pWeather->limitMax.x = gWeatherVar.clipMax[pWeather->screen].x * 20.0f;
    pWeather->limitMax.y = gWeatherVar.clipMax[pWeather->screen].y * 20.0f;

    pWeather->blobUV.x = gWeatherVar.clipBlob[pWeather->screen].x * 20.0f;
    pWeather->blobUV.y = gWeatherVar.clipBlob[pWeather->screen].y * 20.0f;

    pWeather->screenCentre.x = 0.0f;
    pWeather->screenCentre.y = 0.0f;

    // the colour of a cloud, and the brightness from which it fades
    switch (gWeatherVar.numScreens) {
    case 1:
        pListCloud->control.colourMin = 0xFF0C0C0C;
        pListCloud->control.colourMax = 0xC;
        break;
    case 2:
        pListCloud->control.colourMin = 0xFF101010;
        pListCloud->control.colourMax = 0x10;
        break;
    case 3:
        pListCloud->control.colourMin = 0xFF141414;
        pListCloud->control.colourMax = 0x14;
        break;
    case 4:
        pListCloud->control.colourMin = 0xFF141414;
        pListCloud->control.colourMax = 0x14;
        break;
    }
}

/*
================
WeatherRainControl

Moves the drops on the lens, and darkens the picture
================
*/
void WeatherRainControl(sWeather *pWeather, u32 time)
{
    if (pWeather->type == 6) {
        WeatherRainBlobControl(pWeather, time);
    } else {
        WeatherRainBlobControl(pWeather, time);
        WeatherRainWhiteoutControl(pWeather, time);
    }
}

/*
================
WeatherRainRender

Draws the rain, the drops on the lens and the dark picture
================
*/
void WeatherRainRender(sWeather *pWeather)
{
    if (pWeather->type == 6) {
        WeatherRainBlobRender(pWeather);
    } else {
        DaveWeatherSetupCameraMatrix(pWeather->screen);
        DaveWeatherRainRender(pWeather);

        WeatherRainBlobRender(pWeather);
        WeatherWhiteoutRender(pWeather);
    }
}

/*
================
WeatherRainTerminate

Frees what the rain needs
================
*/
void WeatherRainTerminate(sWeather *pWeather)
{
    WeatherFreeRenderMem(pWeather, 1);
    WeatherFreePart(pWeather, 1);

    WeatherFreeRenderMem(pWeather, 0);
    WeatherFreePart(pWeather, 0);
}

/*
================
WeatherRainBlobSetup

A new drop on the lens. How large it is differs on its four sides
================
*/
void WeatherRainBlobSetup(sWeatherPart *pPart, sWeather *pWeather, u32 time)
{
    f32 randValue;
    sWeatherControl *pControl = &pWeather->partList[0].control;
    u32 range;

    randValue = RandomGetNDRange2(40, 60) * 0.01f;
    pPart->widthLeft = randValue;
    pPart->timeStarted = time;
    randValue = RandomGetNDRange2(40, 60) * 0.01f;
    pPart->heightUp = randValue;
    randValue = RandomGetNDRange2(40, 60) * 0.01f;
    pPart->widthRight = randValue;
    randValue = RandomGetNDRange2(40, 60) * 0.01f;
    pPart->heightDown = randValue;

    randValue = RandomGetNDRange2(pControl->partSizeMin, pControl->partSizeMax) * 0.0125f;

    pPart->widthLeft *= randValue;
    pPart->widthRight *= randValue;
    pPart->heightUp *= randValue;
    pPart->heightDown *= randValue;

    pPart->hasVel = 1;
    pPart->vel.x = (pControl->velMin.x + RandomGetNDRange2(0, (s16) pControl->velMax.x * 2)) * 0.001f;
    pPart->vel.y = -(f32) RandomGetNDRange2(pControl->velMin.y, (s16) pControl->velMax.y / 2) * 0.001f;
    pPart->vel.z = 0.0f;

    pPart->velChangeTime = time + RandomGetNDRange2(pControl->velChangeMin, (s16) pControl->velChangeMax * 3);

    pPart->pos.z = 20.0f;
    pWeather->limitMin.x = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].x;
    pWeather->limitMin.y = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].y;
    pWeather->limitMax.x = pPart->pos.z * gWeatherVar.clipMax[pWeather->screen].x;
    pWeather->limitMax.y = pPart->pos.z * gWeatherVar.clipOuterMax[pWeather->screen].y;

    pWeather->blobUV.x = pPart->pos.z * gWeatherVar.clipBlob[pWeather->screen].x;
    pWeather->blobUV.y = pPart->pos.z * gWeatherVar.clipBlob[pWeather->screen].y;

    pWeather->screenCentre.x = 0.0f;
    pWeather->screenCentre.y = 0.0f;

    if (gXG4CameraVar.numActive == 2) {
        pWeather->blobCentre.y = pWeather->screen * 0.5f + 0.25f;
        pWeather->blobCentre.x = 0.5f;
        pWeather->blobClamp.x = 1.0f;
        if (pWeather->screen == 0) {
            pWeather->blobClamp.y = 0.49f;
        } else {
            pWeather->blobClamp.y = 1.0f;
        }
    } else if (gXG4CameraVar.numActive >= 3) {
        if (pWeather->screen & 1) {
            pWeather->blobCentre.x = 0.75f;
            pWeather->blobClamp.x = 1.0f;
        } else {
            pWeather->blobCentre.x = 0.25f;
            pWeather->blobClamp.x = 0.49f;
        }
        if (pWeather->screen < 2) {
            pWeather->blobCentre.y = 0.25f;
            pWeather->blobClamp.y = 0.49f;
        } else {
            pWeather->blobCentre.y = 0.75f;
            pWeather->blobClamp.y = 1.0f;
        }
    } else {
        pWeather->blobCentre.x = 0.5f;
        pWeather->blobCentre.y = 0.5f;
        pWeather->blobClamp.x = 1.0f;
        pWeather->blobClamp.y = 1.0f;
    }

    range = (pWeather->limitMax.x - pWeather->limitMin.x) * 200.0f;
    pPart->pos.x = pWeather->limitMin.x + RandomGetNDRange2(0, range) * 0.01f;
    range = (pWeather->limitMax.y - pWeather->limitMin.y) * 200.0f;
    pPart->pos.y = pWeather->limitMin.y + RandomGetNDRange2(0, range) * 0.01f;

    pPart->colour = pControl->colourMax;

    pPart->rot = RandomGetNDRange2(0, 120) - 60;
    if (pPart->rot < 0) {
        pPart->rot += 1024;
    }

    pPart->lifetime = time + RandomGetNDRange2(pControl->lifetimeMin, pControl->lifetimeMax);

    pPart->active = 1;
}

/*
================
WeatherRainWhiteoutControl

Darkens the picture of a rainy day, more in strong rain
================
*/
void WeatherRainWhiteoutControl(sWeather *pWeather, u32 time)
{
    WeatherGetFOVValue(gXG4CameraVar.XG4Camera[pWeather->screen].fov);    // the result isn't used

    if (pWeather->whiteOutFade != 3) {
        if (gGameVar.raceInfo.levelNo & 1) {
            if (gWeatherVar.rate == 120) {
                if (pWeather->whiteOutFade) {
                    WeatherWhiteoutFade(pWeather, 0x80);
                } else {
                    pWeather->whiteOut = 0x80000000;
                }
            } else {
                pWeather->whiteOut = 0x40000000;
            }

            pWeather->whiteOutParamMin.z = 0.5f;
            pWeather->whiteOutParamMax.z = 0.5f;

            pWeather->whiteOutParamMin.x = gWeatherVar.clipMin[pWeather->screen].x * 0.5f;
            pWeather->whiteOutParamMin.y = gWeatherVar.clipMin[pWeather->screen].y * 0.5f;
            pWeather->whiteOutParamMax.x = gWeatherVar.clipMax[pWeather->screen].x * 0.5f;
            pWeather->whiteOutParamMax.y = gWeatherVar.clipMax[pWeather->screen].y * 0.5f;
        }
    }
}

/*
================
WeatherRainBlobControl

Moves the drops on the lens. Now and then they jump a little, and outwards. In their last two seconds they fade
================
*/
void WeatherRainBlobControl(sWeather *pWeather, u32 time)
{
    u32 spawnNew = 0;
    u32 ct;
    sWeatherPart *pPart;
    sWeatherControl *pControl = &pWeather->partList[0].control;
    sVec3 wn = { 1.0f, 1.0f, 0.0f };
    sVec3 wnOld = { 1.0f, 1.0f, 0.0f };
    f32 camSpeed;

    if (gWeatherVar.weatherActive[pWeather->screen] == 1) {
        return;
    }

    Vec3_MulMat(&wn, &wn, &gXG4CameraVar.XG4Camera[pWeather->screen].mat);
    Vec3_MulMat(&wnOld, &wnOld, &gXG4CameraVar.XG4Camera[pWeather->screen].oldMat);
    Vec3_Sub(&wn, &wn, &wnOld);

    camSpeed = Vec3_Len(&gXG4CameraVar.XG4Camera[pWeather->screen].velocity);

    if (gWeatherVar.weatherActive[pWeather->screen] == 2) {
        if (pWeather->partList[0].active == 2 && pWeather->partList[0].curPartsActive == 0) {
            pWeather->partList[0].active = 1;
            gWeatherVar.weatherActive[pWeather->screen] = 1;
            return;
        }
    }

    pPart = pWeather->partList[0].pPartStart;

    if (pWeather->partList[0].timeLastSpawned + pWeather->rate < time && gWeatherVar.weatherActive[pWeather->screen] == 3) {
        spawnNew = 1;
    }

    for (ct = 0; ct < pWeather->partList[0].numParts; ct++, pPart = pPart->pNext) {
        if (!pPart->active && spawnNew) {
            WeatherRainBlobSetup(pPart, pWeather, time);
            pWeather->partList[0].curPartsActive++;
            pWeather->partList[0].timeLastSpawned = time;
        }

        if (pPart->active) {
            sVec3 vel;    // unused in the original as well
            f32 camScale = 15000.0f;

            vel.x = pPart->vel.x + wn.x * (camSpeed * camScale) * (pPart->vel.x / pControl->velMax.x);
            vel.z = 0.0f;

            if (pPart->pos.y < pWeather->limitMin.y || pPart->pos.y > pWeather->limitMax.y
                    || pPart->pos.x > pWeather->limitMax.x || pPart->pos.x < pWeather->limitMin.x) {
                pPart->colour = 0xFFFFFF;
                pPart->active = 0;
                pWeather->partList[0].curPartsActive--;
            }

            if (pPart->hasVel) {
                if (!(RandomGetND2() & 7)) {
                    pPart->pos.x += (RandomGetND2() & 0x7FFF) / 32768.0f * 0.8f - 0.4f;
                    pPart->pos.y += (RandomGetND2() & 0x7FFF) / 32768.0f * 0.8f - 0.4f;
                }

                if (!(RandomGetND2() & 3)) {
                    pPart->pos.x += pPart->pos.x * 0.1f;
                    pPart->pos.y += pPart->pos.y * 0.1f;
                }

                if (pPart->velChangeTime < time) {
                    sWeatherControl *pControl = &pWeather->partList[0].control;

                    pPart->vel.x = (pControl->velMin.x + RandomGetNDRange2(0, (s16) pControl->velMax.x * 2)) * 0.001f;
                    pPart->velChangeTime = time + RandomGetNDRange2(pControl->velChangeMin, pControl->velChangeMax);
                }
            }

            if (pPart->lifetime < time) {
                pPart->colour = 0xFFFFFF;
                pPart->active = 0;
                pWeather->partList[0].curPartsActive--;
            } else if (pPart->lifetime - 2000 < time) {
                u32 alpha;

                alpha = time - (pPart->lifetime - 2000);
                alpha = alpha * pControl->colourMin / 2000;
                alpha = pControl->colourMin - alpha;
                pPart->colour = (alpha << 24) + 0xFFFFFF;

                pPart->active = 2;
            }
        }
    }
}

/*
================
WeatherRainBlobRender

Draws the drops on the lens, each as three squares with the picture behind it upside down
================
*/
void WeatherRainBlobRender(sWeather *pWeather)
{
    u32 ct;
    sVec3 *pXYZs = pWeather->partList[0].pQuadXYZs;
    sVec2 *pUVs = pWeather->partList[0].pQuadUVs;
    u32 *pRGBAs = pWeather->partList[0].pQuadRGBAs;
    sWeatherPart *pPart;
    u32 done = 0;
    f32 centreX = pWeather->blobCentre.x;
    f32 centreY = pWeather->blobCentre.y;
    f32 uvStopX = pWeather->blobClamp.x;
    f32 uvStopY = pWeather->blobClamp.y;
    f32 fovFixZ;
    f32 fovDivisorX;
    f32 fovDivisorY;

    fovDivisorX = WeatherGetFOVValue(gXG4CameraVar.XG4Camera[pWeather->screen].fov);
    fovDivisorY = fovDivisorX * 1.3333333333;

    XMatrixMode(X_VIEW);
    XPushMatrix();
    XLoadIdentity();

    pPart = pWeather->partList[0].pPartStart;

    for (ct = 0; ct < pWeather->partList[0].numParts; ct++, pPart = pPart->pNext) {
        if (pPart->active) {
            f32 optValue1;
            f32 optValue2;
            f32 optValue3;
            f32 optValue4;
            f32 optValue5;
            f32 optValue6;
            f32 widthLeft;
            f32 widthRight;

            fovFixZ = pPart->pos.z * fovDivisorX;

            widthLeft = pPart->widthLeft;
            optValue1 = widthLeft / 3.0f;
            widthRight = pPart->widthRight;
            optValue2 = widthRight / 3.0f;
            optValue3 = pPart->heightUp;
            optValue4 = pPart->heightDown;
            optValue5 = pPart->heightUp / 3.0f;
            optValue6 = pPart->heightDown / 3.0f;

            done += 3;

            pXYZs->x = pPart->pos.x - optValue1;
            pXYZs->y = pPart->pos.y + optValue3;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x + optValue1;
            pXYZs->y = pPart->pos.y + optValue3;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x + widthRight;
            pXYZs->y = pPart->pos.y - optValue6;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x + widthRight;
            pXYZs->y = pPart->pos.y + optValue5;
            pXYZs->z = fovFixZ;
            pXYZs++;

            pUVs->x = centreX + (pPart->pos.x - optValue1) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y - optValue3) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x + optValue1) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y - optValue3) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x + widthRight) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y + optValue6) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x + widthRight) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y - optValue5) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;

            *pRGBAs++ = pPart->colour & 0xFFFFFF;
            *pRGBAs++ = pPart->colour & 0xFFFFFF;
            *pRGBAs++ = pPart->colour;
            *pRGBAs++ = pPart->colour;

            pXYZs->x = pPart->pos.x - optValue1;
            pXYZs->y = pPart->pos.y + optValue3;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x + widthRight;
            pXYZs->y = pPart->pos.y - optValue6;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x - optValue1;
            pXYZs->y = pPart->pos.y - optValue4;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x + optValue2;
            pXYZs->y = pPart->pos.y - optValue4;
            pXYZs->z = fovFixZ;
            pXYZs++;

            pUVs->x = centreX + (pPart->pos.x - optValue1) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y - optValue3) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x + widthRight) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y + optValue6) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x - optValue1) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y + optValue4) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x + optValue2) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y + optValue4) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;

            *pRGBAs++ = pPart->colour & 0xFFFFFF;
            *pRGBAs++ = pPart->colour;
            *pRGBAs++ = pPart->colour;
            *pRGBAs++ = pPart->colour;

            pXYZs->x = pPart->pos.x - optValue1;
            pXYZs->y = pPart->pos.y - optValue4;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x - widthLeft;
            pXYZs->y = pPart->pos.y - optValue6;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x - optValue1;
            pXYZs->y = pPart->pos.y + optValue3;
            pXYZs->z = fovFixZ;
            pXYZs++;
            pXYZs->x = pPart->pos.x - widthLeft;
            pXYZs->y = pPart->pos.y + optValue5;
            pXYZs->z = fovFixZ;
            pXYZs++;

            pUVs->x = centreX + (pPart->pos.x - optValue1) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y + optValue4) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x - widthLeft) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y + optValue6) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x - optValue1) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y - optValue3) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;
            pUVs->x = centreX + (pPart->pos.x - widthLeft) / fovFixZ * fovDivisorX;
            pUVs->y = centreY - (pPart->pos.y - optValue5) / fovFixZ * fovDivisorY;
            if (pUVs->y > uvStopY) { pUVs->y = uvStopY; }
            if (pUVs->x > uvStopX) { pUVs->x = uvStopX; }
            pUVs++;

            *pRGBAs++ = pPart->colour;
            *pRGBAs++ = pPart->colour;
            *pRGBAs++ = pPart->colour & 0xFFFFFF;
            *pRGBAs++ = pPart->colour;
        }
    }

    if (done) {
        XDisable(X_LIGHTING);
        XEnable(X_BLEND);
        XDepthMask(false);
        XDisable(X_CULL_FACE);
        XDisable(X_DEPTH_TEST);

        XBlendFunc(0, X_BLEND_ALPHACHANNEL);
        XSetTexture(0, (sXTexture *) -1);

        XScissor(gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.x,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.y,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.width,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.height);

        XVertexPointer((f32 *) pWeather->partList[0].pQuadXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pWeather->partList[0].pQuadRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pWeather->partList[0].pQuadUVs, sizeof(sVec2));
        XEdgeFlagPointer(pWeather->partList[0].pQuadEdges, sizeof(s8));

        XTexClamp(X_CLAMP_CLAMP);

        XDrawArrays(X_TRIANGLE_STRIP, 0, done * 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XEnable(X_CULL_FACE);
        XScissor(0, 0, gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.width,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.height);
        XDepthMask(true);
        XEnable(X_DEPTH_TEST);
    }

    XMatrixMode(X_VIEW);
    XPopMatrix();
}

/*
================
WeatherRainCloudSetup

A new cloud. widthRight is how fast it turns
================
*/
void WeatherRainCloudSetup(sWeatherPart *pPart, sWeather *pWeather, u32 time)
{
    sWeatherControl *pControl = &pWeather->partList[1].control;
    u32 range;

    pPart->pos.z = 22.0f;
    pWeather->limitMin.x = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].x;
    pWeather->limitMin.y = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].y;
    pWeather->limitMax.x = pPart->pos.z * gWeatherVar.clipMax[pWeather->screen].x;
    pWeather->limitMax.y = pPart->pos.z * gWeatherVar.clipMax[pWeather->screen].y;

    range = (pWeather->limitMax.x - pWeather->limitMin.x) * 100.0f;
    pPart->pos.x = pWeather->limitMin.x + RandomGetNDRange2(0, range) * 0.01f;
    range = (pWeather->limitMax.y - pWeather->limitMin.y) * 100.0f;
    pPart->pos.y = pWeather->limitMin.y + RandomGetNDRange2(0, range) * 0.01f;

    pPart->colour = pControl->colourMin;

    pPart->lifetime = time + RandomGetNDRange2(pControl->lifetimeMin, pControl->lifetimeMax);

    pPart->active = 1;

    pPart->rot = RandomGetNDRange2(0, 1023);
    pPart->widthRight = (pControl->rotationMin + RandomGetNDRange2(0, pControl->rotationMax)) * 0.001f;

    pPart->widthLeft = RandomGetNDRange2(pControl->partSizeMin, pControl->partSizeMax) * 0.001f;
    pPart->heightUp = pPart->widthLeft;

    pPart->velChangeTime = time + RandomGetNDRange2(pControl->velChangeMin, pControl->velChangeMax);
    pPart->vel.x = (pControl->velMin.x + RandomGetNDRange2(0, pControl->velMax.x * 2.0f)) * 0.001f;
    pPart->vel.y = -(f32) RandomGetNDRange2(pControl->velMin.y, pControl->velMax.y) * 0.001f;
    pPart->vel.z = (pControl->velMin.z + RandomGetNDRange2(0, pControl->velMax.z * 2.0f)) * 0.001f;
}

/*
================
WeatherRainCloudControl

Moves the clouds
================
*/
void WeatherRainCloudControl(sWeather *pWeather, u32 time)
{
    u32 ct;
    sWeatherPart *pPart = pWeather->partList[1].pPartStart;
    sWeatherControl *pControl = &pWeather->partList[1].control;

    if (gWeatherVar.weatherActive[pWeather->screen] == 2) {
        pWeather->partList[1].active = 1;
        pWeather->partList[1].curPartsActive = 0;
    } else {
        for (ct = 0; ct < pWeather->partList[1].numParts; ct++, pPart = pPart->pNext) {
            if (!pPart->active) {
                WeatherRainCloudSetup(pPart, pWeather, time);
                pWeather->partList[1].curPartsActive++;
                pWeather->partList[1].timeLastSpawned = time;
            }

            if (pPart->active) {
                Vec3_Add(&pPart->pos, &pPart->pos, &pPart->vel);

                if (pPart->pos.z < 0.0f) {
                    pPart->lifetime = 0;
                }

                pPart->rot += (s16) pPart->widthRight;
                if (pPart->rot >= 1024) {
                    pPart->rot -= 1024;
                }
                if (pPart->rot < 0) {
                    pPart->rot += 1024;
                }

                if (pPart->velChangeTime < time) {
                    sWeatherControl *pControl = &pWeather->partList[1].control;

                    pPart->velChangeTime = time + RandomGetNDRange2(pControl->velChangeMin, pControl->velChangeMax);
                    pPart->vel.x = (pControl->velMin.x + RandomGetNDRange2(0, pControl->velMax.x * 2.0f)) * 0.001f;
                    pPart->vel.y = -(f32) RandomGetNDRange2(pControl->velMin.y, pControl->velMax.y) * 0.001f;
                    pPart->vel.z = (pControl->velMin.z + RandomGetNDRange2(0, pControl->velMax.z * 2.0f)) * 0.001f;
                }

                if (pPart->lifetime < time) {
                    pPart->colour = 0;
                    pPart->active = 0;

                    pWeather->partList[1].curPartsActive--;
                } else if (pPart->lifetime - 400 < time) {
                    u32 alpha;

                    alpha = time - (pPart->lifetime - 400);
                    alpha = alpha * pControl->colourMax / 400;
                    alpha = pControl->colourMax - alpha;
                    pPart->colour = 0x80000000 + (alpha << 16) + (alpha << 8) + alpha;
                }
            }
        }
    }
}

/*
================
WeatherRainCloudRender

Draws the clouds
================
*/
void WeatherRainCloudRender(sWeather *pWeather)
{
    u32 ct;
    u32 done = 0;
    sVec3 *pXYZs = pWeather->partList[1].pQuadXYZs;
    u32 *pRGBAs = pWeather->partList[1].pQuadRGBAs;
    sWeatherPart *pPart;
    f32 sd;
    f32 cd;

    if (pWeather->partList[1].curPartsActive) {
        XMatrixMode(X_VIEW);
        XPushMatrix();
        XLoadIdentity();

        pPart = pWeather->partList[1].pPartStart;

        for (ct = 0; ct < pWeather->partList[1].numParts; ct++, pPart = pPart->pNext) {
            if (pPart->active) {
                f32 optValue1;
                f32 optValue2;
                f32 optValue3;
                f32 optValue4;

                sd = gPSysClass.rotateTable[pPart->rot].x;
                cd = gPSysClass.rotateTable[pPart->rot].y;

                optValue1 = pPart->widthLeft * cd;
                optValue2 = pPart->heightUp * sd;
                optValue3 = pPart->widthLeft * sd;
                optValue4 = pPart->heightUp * cd;

                pXYZs->x = pPart->pos.x + optValue1 + optValue2;
                pXYZs->y = pPart->pos.y + optValue3 - optValue4;
                pXYZs->z = pPart->pos.z;
                pXYZs++;
                pXYZs->x = pPart->pos.x - optValue1 + optValue2;
                pXYZs->y = pPart->pos.y - optValue3 - optValue4;
                pXYZs->z = pPart->pos.z;
                pXYZs++;
                pXYZs->x = pPart->pos.x + optValue1 - optValue2;
                pXYZs->y = pPart->pos.y + optValue3 + optValue4;
                pXYZs->z = pPart->pos.z;
                pXYZs++;
                pXYZs->x = pPart->pos.x - optValue1 - optValue2;
                pXYZs->y = pPart->pos.y - optValue3 + optValue4;
                pXYZs->z = pPart->pos.z;
                pXYZs++;

                *pRGBAs++ = pPart->colour;
                *pRGBAs++ = pPart->colour;
                *pRGBAs++ = pPart->colour;
                *pRGBAs++ = pPart->colour;

                done++;
            }
        }

        if (done) {
            XSetTexture(0, pWeather->pTexture[0]);
            XDisable(X_LIGHTING);
            XDepthMask(false);
            XDisable(X_CULL_FACE);

            XEnable(X_BLEND);
            XEnable(X_CLIPPING);
            XBlendFunc(0, X_BLEND_ADDITIVE);
            XDisable(X_DEPTH_TEST);

            XScissor(gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.x,
                    gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.y,
                    gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.width,
                    gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.height);

            XVertexPointer((f32 *) pWeather->partList[1].pQuadXYZs, sizeof(sVec3));
            XColorPointer((u8 *) pWeather->partList[1].pQuadRGBAs, sizeof(u32));
            XTexCoordPointer(0, (f32 *) pWeather->partList[1].pQuadUVs, sizeof(sVec2));
            XEdgeFlagPointer(pWeather->partList[1].pQuadEdges, sizeof(s8));

            XDrawArrays(X_TRIANGLE_STRIP, 0, done * 4);

            XVertexPointer(NULL, 0);
            XColorPointer(NULL, 0);
            XTexCoordPointer(0, NULL, 0);
            XEdgeFlagPointer(NULL, 0);

            XEnable(X_CULL_FACE);
            XDisable(X_CLIPPING);
            XScissor(0, 0, gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.width,
                    gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.height);
            XDepthMask(true);
            XEnable(X_DEPTH_TEST);
        }

        XMatrixMode(X_VIEW);
        XPopMatrix();
    }
}

/*
================
WeatherSnowSetup

Does nothing, DaveWeather.c has the snow
================
*/
void WeatherSnowSetup(sWeather *pWeather, u32 time)
{
}

/*
================
WeatherSnowControl

Does nothing
================
*/
void WeatherSnowControl(sWeather *pWeather, u32 time)
{
}

/*
================
WeatherSnowRender

Draws the snow
================
*/
void WeatherSnowRender(sWeather *pWeather)
{
    DaveWeatherSetupCameraMatrix(pWeather->screen);
    DaveWeatherSnowRender(pWeather);
}

/*
================
WeatherSnowTerminate

Does nothing
================
*/
void WeatherSnowTerminate(sWeather *pWeather)
{
}

/*
================
WeatherSnowIntrocams

Adjusts the snow to the scenes that show the track before the race, on the tracks of Vostok
================
*/
void WeatherSnowIntrocams(sWeather *pWeather)
{
    sXG4Camera *pCamera = &gXG4CameraVar.XG4Camera[pWeather->screen];

    if (pCamera->cameraMode == XG4CAMERA_MODE_INTRO) {
        gWeatherVar.intros = 1;

        if (gGameVar.raceInfo.levelNo == 5 || gGameVar.raceInfo.levelNo == 6) {
            switch (gWorldRender.introCam.camCurrScene) {
            case 6:
                gWeatherVar.snowClipScX = 1.4f;
                gWeatherVar.snowClipScY = 1.4f;
                gWeatherVar.snowClipScOuterX = 1.4f;
                gWeatherVar.snowClipScOuterY = 1.4f;
                gWeatherVar.snowClipScRespX = 3.0f;
                gWeatherVar.snowClipScRespY = 3.0f;
                pWeather->partList[0].control.zMinLo = 5.0f;
                pWeather->partList[0].control.zMinHi = 10.0f;
                pWeather->partList[0].control.zMin = 10.0f;
                pWeather->partList[0].control.zMax = 20.0f;
                break;
            case 7:
                gWeatherVar.snowClipScX = 1.0f;
                gWeatherVar.snowClipScY = 0.5f;
                gWeatherVar.snowClipScOuterX = 1.0f;
                gWeatherVar.snowClipScOuterY = 0.5f;
                gWeatherVar.snowClipScRespX = 2.0f;
                gWeatherVar.snowClipScRespY = 2.0f;
                pWeather->partList[0].control.zMinLo = 5.0f;
                pWeather->partList[0].control.zMinHi = 15.0f;
                pWeather->partList[0].control.zMin = 15.0f;
                pWeather->partList[0].control.zMax = 30.0f;
                break;
            case 9:
                gWeatherVar.snowClipScX = 0.2f;
                gWeatherVar.snowClipScY = 3.0f;
                gWeatherVar.snowClipScOuterX = 0.2f;
                gWeatherVar.snowClipScOuterY = 3.0f;
                gWeatherVar.snowClipScRespX = 4.0f;
                gWeatherVar.snowClipScRespY = 4.0f;
                pWeather->partList[0].control.zMinLo = 0.0f;
                pWeather->partList[0].control.zMinHi = 2.0f;
                pWeather->partList[0].control.zMin = 2.0f;
                pWeather->partList[0].control.zMax = 15.0f;
                break;
            default:
                gWeatherVar.snowClipScX = 1.0f;
                gWeatherVar.snowClipScY = 1.0f;
                gWeatherVar.snowClipScOuterX = 1.0f;
                gWeatherVar.snowClipScOuterY = 1.0f;
                gWeatherVar.snowClipScRespX = 1.0f;
                gWeatherVar.snowClipScRespY = 1.0f;
                pWeather->partList[0].control.zMinLo = 5.0f;
                pWeather->partList[0].control.zMinHi = 25.0f;
                pWeather->partList[0].control.zMin = 25.0f;
                pWeather->partList[0].control.zMax = 40.0f;
                break;
            }
        }

        if (gGameVar.raceInfo.levelNo == 7 || gGameVar.raceInfo.levelNo == 8) {
            switch (gWorldRender.introCam.camCurrScene) {
            case 0:
                gWeatherVar.snowClipScX = 1.2f;
                gWeatherVar.snowClipScY = 1.0f;
                gWeatherVar.snowClipScOuterX = 1.2f;
                gWeatherVar.snowClipScOuterY = 1.0f;
                gWeatherVar.snowClipScRespX = 2.0f;
                gWeatherVar.snowClipScRespY = 1.0f;
                pWeather->partList[0].control.zMinLo = 10.0f;
                pWeather->partList[0].control.zMinHi = 15.0f;
                pWeather->partList[0].control.zMin = 15.0f;
                pWeather->partList[0].control.zMax = 20.0f;
                break;
            case 1:
                gWeatherVar.snowClipScX = 1.0f;
                gWeatherVar.snowClipScY = 2.0f;
                gWeatherVar.snowClipScOuterX = 1.0f;
                gWeatherVar.snowClipScOuterY = 2.0f;
                gWeatherVar.snowClipScRespX = 1.0f;
                gWeatherVar.snowClipScRespY = 3.0f;
                pWeather->partList[0].control.zMinLo = 10.0f;
                pWeather->partList[0].control.zMinHi = 25.0f;
                pWeather->partList[0].control.zMin = 25.0f;
                pWeather->partList[0].control.zMax = 35.0f;
                break;
            case 2:
                gWeatherVar.snowClipScX = 1.0f;
                gWeatherVar.snowClipScY = 2.0f;
                gWeatherVar.snowClipScOuterX = 1.0f;
                gWeatherVar.snowClipScOuterY = 2.0f;
                gWeatherVar.snowClipScRespX = 1.0f;
                gWeatherVar.snowClipScRespY = 2.0f;
                pWeather->partList[0].control.zMinLo = 10.0f;
                pWeather->partList[0].control.zMinHi = 25.0f;
                pWeather->partList[0].control.zMin = 25.0f;
                pWeather->partList[0].control.zMax = 35.0f;
                break;
            case 3:
                gWeatherVar.snowClipScX = 1.0f;
                gWeatherVar.snowClipScY = 1.0f;
                gWeatherVar.snowClipScOuterX = 1.4f;
                gWeatherVar.snowClipScOuterY = 1.4f;
                gWeatherVar.snowClipScRespX = 2.5f;
                gWeatherVar.snowClipScRespY = 2.5f;
                pWeather->partList[0].control.zMinLo = 5.0f;
                pWeather->partList[0].control.zMinHi = 20.0f;
                pWeather->partList[0].control.zMin = 20.0f;
                pWeather->partList[0].control.zMax = 30.0f;
                break;
            case 4:
                gWeatherVar.snowClipScX = 1.3f;
                gWeatherVar.snowClipScY = 1.3f;
                gWeatherVar.snowClipScOuterX = 1.8f;
                gWeatherVar.snowClipScOuterY = 1.8f;
                gWeatherVar.snowClipScRespX = 2.5f;
                gWeatherVar.snowClipScRespY = 2.5f;
                pWeather->partList[0].control.zMinLo = 5.0f;
                pWeather->partList[0].control.zMinHi = 25.0f;
                pWeather->partList[0].control.zMin = 25.0f;
                pWeather->partList[0].control.zMax = 35.0f;
                break;
            default:
                gWeatherVar.snowClipScX = 1.0f;
                gWeatherVar.snowClipScY = 1.0f;
                gWeatherVar.snowClipScOuterX = 1.0f;
                gWeatherVar.snowClipScOuterY = 1.0f;
                gWeatherVar.snowClipScRespX = 1.0f;
                gWeatherVar.snowClipScRespY = 1.0f;
                pWeather->partList[0].control.zMinLo = 5.0f;
                pWeather->partList[0].control.zMinHi = 25.0f;
                pWeather->partList[0].control.zMin = 25.0f;
                pWeather->partList[0].control.zMax = 40.0f;
                break;
            }
        }
    } else {
        gWeatherVar.snowClipScX = 1.0f;
        gWeatherVar.snowClipScY = 1.0f;
        gWeatherVar.snowClipScOuterX = 1.0f;
        gWeatherVar.snowClipScOuterY = 1.0f;
        gWeatherVar.snowClipScRespX = 1.0f;
        gWeatherVar.snowClipScRespY = 1.0f;
        pWeather->partList[0].control.zMinLo = 5.0f;
        pWeather->partList[0].control.zMinHi = 25.0f;
        pWeather->partList[0].control.zMin = 25.0f;
        pWeather->partList[0].control.zMax = 40.0f;
        gWeatherVar.intros = 0;
    }
}

/*
================
WeatherSnowFlakeSetup

Does nothing
================
*/
void WeatherSnowFlakeSetup(sWeatherPart *pPart, sWeather *pWeather, sMat33 *pInvCamMat, u32 time)
{
}

/*
================
WeatherSnowFlakeControl

Does nothing
================
*/
void WeatherSnowFlakeControl(sWeather *pWeather, u32 time)
{
}

/*
================
WeatherSnowFlakeRender

Does nothing
================
*/
void WeatherSnowFlakeRender(sWeather *pWeather)
{
}

/*
================
WeatherDustSetup

Sets up the dust of a screen
================
*/
void WeatherDustSetup(sWeather *pWeather, u32 time)
{
    u32 numClouds;
    sWeatherPartList *pListCloud;

    switch (gWeatherVar.numScreens) {
    case 1:
        numClouds = 10;
        break;
    case 2:
        numClouds = 5;
        pWeather->rate /= 2;
        break;
    case 3:
    case 4:
        numClouds = 5;
        pWeather->rate /= 4;
        break;
    }

    pWeather->fadeOut = 1.0f;

    WeatherAllocateRenderMem(pWeather, numClouds, 0);
    WeatherAllocatePart(pWeather, numClouds, 0, time);

    pListCloud = &pWeather->partList[0];
    pListCloud->control.textureNum = 0;

    pListCloud->control.partSizeMax = 32000.0f;
    pListCloud->control.partSizeMin = 28000.0f;
    pListCloud->control.velMin.x = -1400.0f;
    pListCloud->control.velMax.x = 750.0f;
    pListCloud->control.velMin.y = -220.0f;
    pListCloud->control.velMax.y = 400.0f;

    if (pWeather->mode) {
        pListCloud->control.colourMin = 0xA0607090;
        pListCloud->control.colourMax = 0xA0;
    } else {
        pListCloud->control.colourMin = 0x408010A0;
        pListCloud->control.colourMax = 0x40;
    }

    pListCloud->control.zMin = 45.0f;
    pListCloud->control.zMax = 65.0f;
    pListCloud->control.blendMode = 1;

    pListCloud->control.velMin.z = -50.0f;
    pListCloud->control.velMax.z = 50.0f;

    pListCloud->control.velChangeMin = 1000;
    pListCloud->control.velChangeMax = 2000;

    pListCloud->control.lifetimeMin = 4200;
    pListCloud->control.lifetimeMax = 5000;

    pListCloud->control.rotationMin = 0.0f;
    pListCloud->control.rotationMax = 1023.0f;

    pWeather->whiteOut = 0xFF282828;
}

/*
================
WeatherDustControl

Moves the dust
================
*/
void WeatherDustControl(sWeather *pWeather, u32 time)
{
    pWeather->camSpeedScale = uwScaleX;

    WeatherDustCloudControl(pWeather, 0, time);
}

/*
================
WeatherDustRender

Draws the dust
================
*/
void WeatherDustRender(sWeather *pWeather)
{
    WeatherDustCloudRender(pWeather, 0);
}

/*
================
WeatherDustTerminate

Frees what the dust needs
================
*/
void WeatherDustTerminate(sWeather *pWeather)
{
    WeatherFreeRenderMem(pWeather, 0);
    WeatherFreePart(pWeather, 0);
}

/*
================
WeatherDustCloudSetup

A new cloud of dust. widthRight is how fast it turns, and heightDown how far away it may be
================
*/
void WeatherDustCloudSetup(sWeatherPart *pPart, sWeather *pWeather, u32 which, u32 time)
{
    sWeatherPartList *pList = &pWeather->partList[which];
    sWeatherControl *pControl = &pList->control;
    sMat33 invCamMat;
    u32 range;

    if (Vec3_Len((sVec3 *) &gXG4CameraVar.XG4Camera[pWeather->screen].mat) != 0.0f) {
        Mat33_CopyInverse(&invCamMat, &gXG4CameraVar.XG4Camera[pWeather->screen].mat);
    }

    pPart->pos.z = RandomGetNDRange2(pControl->zMin, pControl->zMax);
    pWeather->limitMin.x = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].x;
    pWeather->limitMin.y = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].y;
    pWeather->limitMax.x = pPart->pos.z * gWeatherVar.clipMax[pWeather->screen].x;
    pWeather->limitMax.y = pPart->pos.z * gWeatherVar.clipMax[pWeather->screen].y;

    range = (pWeather->limitMax.x - pWeather->limitMin.x) * 100.0f;
    pPart->pos.x = pWeather->limitMin.x + RandomGetNDRange2(0, range) * 0.01f;

    if (pWeather->startstop) {
        range = (pWeather->limitMax.y - pWeather->limitMin.y) * 100.0f;
        pPart->pos.y = pWeather->limitMin.y + RandomGetNDRange2(0, range) * 0.01f;
    } else {
        pPart->pos.y = pWeather->limitMax.y + 1.0f;
    }

    Vec3_MulMat(&pPart->pos, &pPart->pos, &invCamMat);
    Vec3_Add(&pPart->pos, &gXG4CameraVar.XG4Camera[pWeather->screen].pos, &pPart->pos);

    pPart->colour = pControl->colourMin;

    pPart->lifetime = time + RandomGetNDRange2(pControl->lifetimeMin, pControl->lifetimeMax);

    pPart->active = 1;

    pPart->rot = RandomGetNDRange2(0, pControl->rotationMax);
    pPart->widthRight = 0.0f;

    pPart->widthLeft = RandomGetNDRange2(pControl->partSizeMin, pControl->partSizeMax) * 0.001f;
    pPart->heightUp = pPart->widthLeft;

    pPart->velChangeTime = time + RandomGetNDRange2(pControl->velChangeMin, pControl->velChangeMax);
    pPart->vel.x = (pControl->velMin.x + RandomGetNDRange2(0, pControl->velMax.x * 2.0f)) * 0.001f;
    pPart->vel.y = (pControl->velMin.y + RandomGetNDRange2(0, pControl->velMax.y * 2.0f)) * 0.001f;
    pPart->vel.z = (pControl->velMin.z + RandomGetNDRange2(0, pControl->velMax.z * 2.0f)) * 0.001f;

    pPart->textureNum = which;

    pPart->canClip = 1;
    pPart->clipTime = time + 1000;
    pPart->colourTime = 0;

    pPart->heightDown = 80.0f;

    if (which == 0) {
        pPart->widthRight = RandomGetNDRange2(0, 18) - 9;
    } else {
        pPart->widthRight = RandomGetNDRange2(0, 8) - 4;
    }
}

/*
================
WeatherDustCloudControl

Moves the clouds of dust. A new one fades in, and all fade out when the dust stops
================
*/
void WeatherDustCloudControl(sWeather *pWeather, u32 which, u32 time)
{
    u32 ct;
    u32 spawnNew = 0;
    u32 numberToEmit = 0;
    u32 numberSpawned = 0;
    sWeatherPartList *pList = &pWeather->partList[which];
    sWeatherPart *pPart = pList->pPartStart;

    if (pWeather->startstop) {
        for (ct = 0; ct < pList->numParts; ct++, pPart = pPart->pNext) {
            WeatherDustCloudSetup(pPart, pWeather, which, time);
            pList->curPartsActive++;
            pList->timeLastSpawned = time;
        }

        pWeather->startstop = 0;
        return;
    }

    if (gWeatherVar.weatherActive[pWeather->screen] == 2) {
        pWeather->fadeOut -= 0.1f;
        if (pWeather->fadeOut <= 0.0f) {
            gWeatherVar.weatherActive[pWeather->screen] = 1;
            pWeather->fadeOut = 1.0f;
            return;
        }
    }

    if (pList->timeLastSpawned + pWeather->rate < time) {
        u32 diff = time - pList->timeLastSpawned;
        numberToEmit = diff / pWeather->rate;
        spawnNew = 1;
    }

    for (ct = 0; ct < pList->numParts; ct++, pPart = pPart->pNext) {
        if (!pPart->active && spawnNew == 1) {
            WeatherDustCloudSetup(pPart, pWeather, which, time);
            pList->curPartsActive++;
            pList->timeLastSpawned = time;

            numberSpawned++;
            if (numberSpawned >= numberToEmit) {
                spawnNew = 2;
            }
        }

        if (pPart->active) {
            sVec3 scaleVel;
            f32 scaleRot;

            pPart->textureNum = 0;

            Vec3_ScaleCopy(&scaleVel, &pPart->vel, gWeatherVar.timeDeltaScale);
            Vec3_Add(&pPart->pos, &pPart->pos, &scaleVel);

            scaleRot = pPart->widthRight * gWeatherVar.timeDeltaScale;
            pPart->rot += (s16) scaleRot;
            if (pPart->rot >= 1024) {
                pPart->rot -= 1024;
            }
            if (pPart->rot < 0) {
                pPart->rot += 1024;
            }

            if (pPart->velChangeTime < time) {
                sWeatherControl *pControl = &pList->control;

                pPart->velChangeTime = time + RandomGetNDRange2(pControl->velChangeMin, pControl->velChangeMax);
                pPart->vel.x = (pControl->velMin.x + RandomGetNDRange2(0, pControl->velMax.x * 2.0f)) * 0.001f;
                pPart->vel.y = (pControl->velMin.y + RandomGetNDRange2(0, pControl->velMax.y * 2.0f)) * 0.001f;
                pPart->vel.z = (pControl->velMin.z + RandomGetNDRange2(0, pControl->velMax.z * 2.0f)) * 0.001f;
            }

            if (pPart->canClip == 0) {
                if (pPart->clipTime < time) {
                    pPart->canClip = 1;
                }
            }

            if (pPart->canClip == 2 || pPart->canClip == 3) {
                // both ways end the same
                if (pPart->canClip == 3) {
                    pPart->colourTime = 0;
                } else {
                    pPart->colourTime = time + 120;
                }
                pPart->colourTime = time + 120;

                pPart->clipTime = time + 1000;
                pPart->canClip = 0;
            }

            pPart->colour = pList->control.colourMin;

            if (pPart->colourTime < time) {
                u8 alpha;

                pPart->colour = pList->control.colourMin;

                if (pWeather->fadeOut != 1.0f) {
                    alpha = ((pList->control.colourMin & 0xFF000000) >> 24) * pWeather->fadeOut;
                    pPart->colour = (alpha << 24) + (pPart->colour & 0xFFFFFF);
                }
            } else {
                u8 colourComp;
                f32 colour;
                u8 alpha;

                colour = ((f32) pPart->colourTime - (f32) time) / 120.0f;
                if (pWeather->fadeOut != 1.0f) {
                    colour *= pWeather->fadeOut;
                }

                colourComp = pList->control.colourMax * (1.0f - colour);
                alpha = ((pList->control.colourMin & 0xFF000000) >> 24) * (1.0f - colour);

                pPart->colour = (alpha << 24) + (colourComp << 16) + (colourComp << 8) + colourComp;
            }
        }
    }
}

/*
================
WeatherDustCloudRender

Draws the clouds of dust. One that has left the picture comes back on the other side
================
*/
void WeatherDustCloudRender(sWeather *pWeather, u32 which)
{
    u32 ct;
    u32 done = 0;
    sWeatherPartList *pList = &pWeather->partList[which];
    sVec3 *pXYZs = pList->pQuadXYZs;
    u32 *pRGBAs = pList->pQuadRGBAs;
    sWeatherPart *pPart = pList->pPartStart;
    sWeatherControl *pControl = &pList->control;
    f32 sd;
    f32 cd;
    sVec2 clipMin;
    sVec2 clipMax;
    sVec3 pos;
    sMat43 viewMat;
    sMat33 invCamMat;

    if (pPart) {
        XSetTexture(0, pWeather->pTexture[pPart->textureNum]);

        XDisable(X_LIGHTING);
        XDepthMask(false);
        XDisable(X_CULL_FACE);

        XEnable(X_BLEND);
        XEnable(X_CLIPPING);
        XDisable(X_DEPTH_TEST);
        XBlendFunc(0, pControl->blendMode);

        XScissor(gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.x,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.y,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.width,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.height);

        XMatrixMode(X_VIEW);
        XGetMatrix43(&viewMat);
        XPushMatrix();
        XLoadIdentity();

        XMatrixMode(X_MODEL);
        XPushMatrix();
        XLoadIdentity();

        Mat33_CopyInverse(&invCamMat, &gXG4CameraVar.XG4Camera[pWeather->screen].mat);

        pPart = pList->pPartStart;

        for (ct = 0; ct < pList->numParts; ct++, pPart = pPart->pNext) {
            if (pPart->active) {
                f32 optValue1;
                f32 optValue2;
                f32 optValue3;
                f32 optValue4;

                Vec3_MulMat43(&pos, &pPart->pos, &viewMat);

                clipMin.x = pos.z * gWeatherVar.clipOuterMin[pWeather->screen].x;
                clipMin.y = pos.z * gWeatherVar.clipOuterMin[pWeather->screen].y;
                clipMax.x = pos.z * gWeatherVar.clipOuterMax[pWeather->screen].x;
                clipMax.y = pos.z * gWeatherVar.clipOuterMax[pWeather->screen].y;

                if (pos.z < 0.0f || pos.x < clipMin.x || pos.x > clipMax.x || pos.y > clipMax.y || pos.y < clipMin.y
                        || pos.z > pPart->heightDown) {
                    u32 range;

                    pWeather->screenCentre.x = 0.0f;
                    pWeather->screenCentre.y = 0.0f;

                    pPart->pos.z = RandomGetNDRange2(pControl->zMin, pControl->zMax);

                    clipMin.x = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].x;
                    clipMin.y = pPart->pos.z * gWeatherVar.clipMin[pWeather->screen].y;
                    clipMax.x = pPart->pos.z * gWeatherVar.clipMax[pWeather->screen].x;
                    clipMax.y = pPart->pos.z * gWeatherVar.clipMax[pWeather->screen].y;

                    if (pos.x > clipMax.x) {
                        range = (clipMax.x - clipMin.x) * 100.0f;
                        pPart->pos.x = clipMin.x + RandomGetNDRange2(0, range) * 0.01f * gDustLeftBias;
                    } else if (pos.x < clipMin.x) {
                        range = (clipMax.x - clipMin.x) * 100.0f;
                        pPart->pos.x = clipMax.x - RandomGetNDRange2(0, range) * 0.01f * gDustRightBias;
                    } else {
                        range = (clipMax.x - clipMin.x) * 100.0f;
                        pPart->pos.x = clipMin.x + RandomGetNDRange2(0, range) * 0.01f;
                    }

                    range = (clipMax.y - clipMin.y) * 100.0f;
                    pPart->pos.y = clipMin.y + RandomGetNDRange2(0, range) * 0.01f;

                    Vec3_MulMat(&pPart->pos, &pPart->pos, &invCamMat);
                    Vec3_Add(&pPart->pos, &gXG4CameraVar.XG4Camera[pWeather->screen].pos, &pPart->pos);
                    Vec3_MulMat43(&pos, &pPart->pos, &viewMat);

                    pPart->canClip = 2;

                    pPart->colour = 0;

                    pPart->widthLeft = RandomGetNDRange2(pControl->partSizeMin, pControl->partSizeMax) * 0.001f;
                    pPart->heightUp = pPart->widthLeft;

                    pPart->vel.x = (pControl->velMin.x + RandomGetNDRange2(0, pControl->velMax.x * 2.0f)) * 0.001f;
                    pPart->vel.y = (pControl->velMin.y + RandomGetNDRange2(0, pControl->velMax.y * 2.0f)) * 0.001f;
                    pPart->vel.z = (pControl->velMin.z + RandomGetNDRange2(0, pControl->velMax.z * 2.0f)) * 0.001f;
                }

                sd = gPSysClass.rotateTable[pPart->rot].x;
                cd = gPSysClass.rotateTable[pPart->rot].y;

                optValue1 = pPart->widthLeft * cd;
                optValue2 = pPart->heightUp * sd;
                optValue3 = pPart->widthLeft * sd;
                optValue4 = pPart->heightUp * cd;

                pXYZs->x = pos.x + optValue1 + optValue2;
                pXYZs->y = pos.y + optValue3 - optValue4;
                pXYZs->z = pos.z;
                pXYZs++;
                pXYZs->x = pos.x - optValue1 + optValue2;
                pXYZs->y = pos.y - optValue3 - optValue4;
                pXYZs->z = pos.z;
                pXYZs++;
                pXYZs->x = pos.x + optValue1 - optValue2;
                pXYZs->y = pos.y + optValue3 + optValue4;
                pXYZs->z = pos.z;
                pXYZs++;
                pXYZs->x = pos.x - optValue1 - optValue2;
                pXYZs->y = pos.y - optValue3 + optValue4;
                pXYZs->z = pos.z;
                pXYZs++;

                *pRGBAs++ = pPart->colour;
                *pRGBAs++ = pPart->colour;
                *pRGBAs++ = pPart->colour;
                *pRGBAs++ = pPart->colour;

                done++;
            }
        }

        XVertexPointer((f32 *) pList->pQuadXYZs, sizeof(sVec3));
        XColorPointer((u8 *) pList->pQuadRGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) pList->pQuadUVs, sizeof(sVec2));
        XEdgeFlagPointer(pList->pQuadEdges, sizeof(s8));

        XDrawArrays(X_TRIANGLE_STRIP, 0, done * 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XEnable(X_CULL_FACE);
        XDisable(X_CLIPPING);
        XEnable(X_DEPTH_TEST);
        XDepthMask(true);

        XMatrixMode(X_VIEW);
        XPopMatrix();
        XMatrixMode(X_MODEL);
        XPopMatrix();
    }
}

/*
================
WeatherWhiteoutFade

Fades the dark picture in ten steps: in with whiteOutFade 1, out with 2. After that it is 0 or 3
================
*/
void WeatherWhiteoutFade(sWeather *pWeather, u32 whiteOut)
{
    if (pWeather->whiteOutFade == 1) {
        pWeather->whiteOut = whiteOut * pWeather->whiteOutStep / 10;
        pWeather->whiteOutStep++;
        if (pWeather->whiteOutStep >= 10) {
            pWeather->whiteOutStep = 0;
            pWeather->whiteOutFade = 0;
        }
        pWeather->whiteOut <<= 24;
    }
    if (pWeather->whiteOutFade == 2) {
        pWeather->whiteOut = whiteOut * (10 - pWeather->whiteOutStep) / 10;
        pWeather->whiteOutStep++;
        if (pWeather->whiteOutStep >= 10) {
            pWeather->whiteOutStep = 0;
            pWeather->whiteOutFade = 3;
        }
        pWeather->whiteOut <<= 24;
    }
}

/*
================
WeatherWhiteoutRender

Draws a dark square over the picture
================
*/
void WeatherWhiteoutRender(sWeather *pWeather)
{
    sVec3 XYZs[4];
    sVec2 UVs[4];
    u32 RGBAs[4];
    u8 edges[4];

    if (pWeather->whiteOut && pWeather->whiteOutFade != 3) {
        XSetTexture(0, NULL);

        XDisable(X_LIGHTING);
        XDepthMask(false);
        XDisable(X_CULL_FACE);

        XEnable(X_BLEND);
        XEnable(X_CLIPPING);
        XBlendFunc(0, X_BLEND_ALPHACHANNEL);

        XMatrixMode(X_VIEW);
        XPushMatrix();
        XLoadIdentity();

        edges[0] = 1;
        edges[1] = 0;
        edges[2] = 0;
        edges[3] = 0;

        UVs[0].x = 0.0f; UVs[0].y = 0.0f;
        UVs[1].x = 1.0f; UVs[1].y = 0.0f;
        UVs[2].x = 0.0f; UVs[2].y = 1.0f;
        UVs[3].x = 1.0f; UVs[3].y = 1.0f;

        XYZs[0].x = pWeather->whiteOutParamMax.x;
        XYZs[0].y = pWeather->whiteOutParamMin.y;
        XYZs[0].z = pWeather->whiteOutParamMin.z;

        XYZs[1].x = pWeather->whiteOutParamMax.x;
        XYZs[1].y = pWeather->whiteOutParamMax.y;
        XYZs[1].z = pWeather->whiteOutParamMin.z;

        XYZs[2].x = pWeather->whiteOutParamMin.x;
        XYZs[2].y = pWeather->whiteOutParamMin.y;
        XYZs[2].z = pWeather->whiteOutParamMin.z;

        XYZs[3].x = pWeather->whiteOutParamMin.x;
        XYZs[3].y = pWeather->whiteOutParamMax.y;
        XYZs[3].z = pWeather->whiteOutParamMin.z;

        RGBAs[0] = pWeather->whiteOut;
        RGBAs[1] = pWeather->whiteOut;
        RGBAs[2] = pWeather->whiteOut;
        RGBAs[3] = pWeather->whiteOut;

        XScissor(gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.x,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.y,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.width,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.height);
        XVertexPointer((f32 *) XYZs, sizeof(sVec3));
        XColorPointer((u8 *) RGBAs, sizeof(u32));
        XTexCoordPointer(0, (f32 *) UVs, sizeof(sVec2));
        XEdgeFlagPointer((s8 *) edges, sizeof(u8));

        XDrawArrays(X_TRIANGLE_STRIP, 0, 4);

        XVertexPointer(NULL, 0);
        XColorPointer(NULL, 0);
        XTexCoordPointer(0, NULL, 0);
        XEdgeFlagPointer(NULL, 0);

        XScissor(0, 0, gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.width,
                gXG4CameraVar.XG4Camera[pWeather->screen].XScissorRect.height);
        XEnable(X_CULL_FACE);
        XDisable(X_CLIPPING);
        XDepthMask(true);

        XMatrixMode(X_VIEW);
        XPopMatrix();
    }
}

/*
================
WeatherUVScroll

Moves the texture coordinates of four corners with polyNum 0, otherwise of two
================
*/
void WeatherUVScroll(sVec2 *pUVs, sVec2 *pScroll, s32 polyNum)
{
    sVec2 *pTempUVs = pUVs;

    if (polyNum == 0) {
        if (pScroll->y != 0.0f) {
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
            pTempUVs->y += pScroll->y;
            if (pTempUVs->y < 0.0f) {
                pTempUVs->y = 1.0f;
            }
            if (pTempUVs->y > 1.0f) {
                pTempUVs->y = 0.0f;
            }
            pTempUVs++;
        }
        if (pScroll->x != 0.0f) {
            pTempUVs = pUVs;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
            pTempUVs->x += pScroll->x;
            if (pTempUVs->x < 0.0f) {
                pTempUVs->x = 1.0f;
            }
            if (pTempUVs->x > 1.0f) {
                pTempUVs->x = 0.0f;
            }
            pTempUVs++;
        }
        return;
    }

    if (pScroll->y != 0.0f) {
        pTempUVs->y += pScroll->y;
        if (pTempUVs->y < 0.0f) {
            pTempUVs->y = 1.0f;
        }
        if (pTempUVs->y > 1.0f) {
            pTempUVs->y = 0.0f;
        }
        pTempUVs++;
        pTempUVs->y += pScroll->y;
        if (pTempUVs->y < 0.0f) {
            pTempUVs->y = 1.0f;
        }
        if (pTempUVs->y > 1.0f) {
            pTempUVs->y = 0.0f;
        }
        pTempUVs++;
    }
    if (pScroll->x != 0.0f) {
        pTempUVs = pUVs;
        pTempUVs->x += pScroll->x;
        if (pTempUVs->x < 0.0f) {
            pTempUVs->x = 1.0f;
        }
        if (pTempUVs->x > 1.0f) {
            pTempUVs->x = 0.0f;
        }
        pTempUVs++;
        pTempUVs->x += pScroll->x;
        if (pTempUVs->x < 0.0f) {
            pTempUVs->x = 1.0f;
        }
        if (pTempUVs->x > 1.0f) {
            pTempUVs->x = 0.0f;
        }
        pTempUVs++;
    }
}
