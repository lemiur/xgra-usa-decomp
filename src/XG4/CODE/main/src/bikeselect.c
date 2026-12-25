// bikeselect.c -- the screen on which up to four players choose their bikes

#include "common.h"
#include "input/inc/input.h"

sBikeSelectClass gBikeSelectVar;

/*
================
BikeSelectInitAndLoad

Loads the models of the bikes, and registers the script functions
================
*/
void BikeSelectInitAndLoad(void)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;
    s32 *pTemp;
    s32 model;
    s32 evo;

    ScriptRegisterFn(SCRIPT_FUNCTION_RES_BIKESELECTSTART, ScriptFnBikeSelectStart);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_BIKESELECTRENDER, ScriptFnBikeSelectRender);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_BIKESELECTUPDATE, ScriptFnBikeSelectUpdate);
    ScriptRegisterFn(SCRIPT_FUNCTION_RES_BIKESELECTRENDERSINGLEBIKE, ScriptFnBikeSelectRenderSingleBike);

    ResLoad("FEBikes.ECB", (void **) &pVar->pResourceFile, -1);

    pTemp = pVar->pResourceFile;

    for (model = 0; model < 3; model++) {
        for (evo = 0; evo < 4; evo++) {
            pVar->pModels[model][evo] = (sXMD *) *pTemp++;
        }
    }
}

/*
================
BikeSelectTerm

Frees the models
================
*/
void BikeSelectTerm(void)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;

    if (pVar->pResourceFile) {
        ResFree((void **) &pVar->pResourceFile);
        pVar->pResourceFile = NULL;
    }
}

/*
================
BikeSelectRenderSingleBike

Prepares a single bike that turns by itself, without a choice
================
*/
void BikeSelectRenderSingleBike(u8 bikeClass, u8 team)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;

    pVar->numPlayers = 0;
    pVar->bikeClass = bikeClass;
    pVar->teamAvail = 0xFFFF;
    pVar->numAvailableBikes = 0;

    pVar->teamSelected[0] = team;
    pVar->minimumState = BIKESELECT_ACTIVE;
    pVar->playerState[0] = BIKESELECT_ACTIVE;
    pVar->bikeRotation[0] = 135.0f;
    pVar->switchTime[0] = 0;

    pVar->zNear = 0.3f;
    pVar->zFar = 500.0f;
    pVar->fov = 55.0f;
    pVar->mainOffsetX = pVar->mainOffsetY = 0;
}

/*
================
BikeSelectStart

Opens the choice for some players. teamAvail has a bit for each team that can be chosen
================
*/
void BikeSelectStart(u8 numPlayers, u8 bikeClass, u16 teamAvail)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;
    s32 player;
    u8 availableBikes[5] = { 1, 5, 6, 8, 8 };

    pVar->minimumState = BIKESELECT_ACTIVE;
    pVar->numPlayers = numPlayers;
    pVar->bikeClass = bikeClass;
    pVar->teamAvail = teamAvail;

    pVar->numAvailableBikes = availableBikes[pVar->bikeClass];

    for (player = 0; player < 4; player++) {
        pVar->teamSelected[player] = 0;
        pVar->playerState[player] = pVar->minimumState;
        pVar->controllerPort[player] = -1;
        pVar->bikeRotation[player] = 135.0f;
        pVar->switchTime[player] = GetTimeMS();
    }

    pVar->zNear = 0.3f;
    pVar->zFar = 500.0f;
    pVar->fov = 55.0f;
    pVar->mainOffsetX = pVar->mainOffsetY = 0;
}

/*
================
BikeSelectChangeBike

Goes to another bike
================
*/
void BikeSelectChangeBike(s32 player, s32 changeValueAmount)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;
    s8 oldTeam = pVar->teamSelected[player];

    pVar->teamSelected[player] = (oldTeam + changeValueAmount + pVar->numAvailableBikes) % pVar->numAvailableBikes;

    if (pVar->teamSelected[player] != oldTeam) {
        pVar->switchTime[player] = GetTimeMS();
        SoundFeckSound(0);
    } else {
        SoundFeckSound(4);
    }
}

/*
================
PlayerHit

Whether a player has just pressed a button, and notes who did
================
*/
bool PlayerHit(s32 player, s32 button)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;

    if (InputPadIsButtonHit(player, button)) {
        pVar->portOfLastAction = player;
        return true;
    }

    return false;
}

int g_ambient = 50;
int g_power1 = 66;
int g_power2 = 33;
int g_power3 = 100;

/*
================
BikeSelectRender

Draws each player's bike in a part of the screen of its own
================
*/
void BikeSelectRender(void)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;
    s32 player;
    s32 model;
    s32 evo;
    s32 team;
    s32 xmd;
    f32 fov;
    f32 aspect;
    f32 zPositionsPerNumPlayer[4] = { 120.0f, 220.0f, 120.0f, 120.0f };
    s32 offsetX = XGetInteger(X_INTEGER_WIDTH) / 4;
    s32 offsetY = XGetInteger(X_INTEGER_HEIGHT) / 4;
    s32 numBikes = pVar->numPlayers;
    u8 power1;
    u8 power2;
    u8 power3;
    u8 ambientBrightness;
    s32 actualOffsetX;
    s32 actualOffsetY;

    if (!gFrontEndVar.pFeckDataDat) {
        return;
    }

    // without players a single bike turns by itself
    if (numBikes == 0) {
        numBikes = 1;
        pVar->bikeRotation[0] += 0.5f;
        if (pVar->bikeRotation[0] > 360.0f) {
            pVar->bikeRotation[0] -= 360.0f;
        }
    }

    for (player = 0; player < numBikes; player++) {
        switch (numBikes) {
        case 2:
            actualOffsetX = player == 0 ? pVar->mainOffsetX - offsetX : pVar->mainOffsetX + offsetX;
            actualOffsetY = 0;
            break;

        case 3:
        case 4:
            if (player < 2) {
                actualOffsetX = player == 0 ? pVar->mainOffsetX - offsetX : pVar->mainOffsetX + offsetX;
                actualOffsetY = pVar->mainOffsetY - offsetY;
            } else {
                actualOffsetX = player == 2 ? pVar->mainOffsetX - offsetX : pVar->mainOffsetX + offsetX;
                actualOffsetY = pVar->mainOffsetY + offsetY;
            }
            break;

        default:
            actualOffsetX = pVar->mainOffsetX;
            actualOffsetY = pVar->mainOffsetY;
            break;
        }

        if (pVar->playerState[player] == BIKESELECT_IDLE) {
            f32 fontYpos;

            FontSetDefaults();
            FontSetResidentFont(0);
            FontSetZoom(0.68f);
            XDrawOffset(0, 0);
            if (actualOffsetY > 0) {
                fontYpos = actualOffsetY - 50;
            } else {
                fontYpos = actualOffsetY;
            }
            FontPrintf(actualOffsetX, fontYpos, true, StringTableGetString(1358));
            continue;
        }

        // a bike that can't be chosen stays dark
        if ((pVar->teamAvail >> pVar->teamSelected[player]) & 1) {
            power1 = g_power1;
            power2 = g_power2;
            power3 = g_power3;
            ambientBrightness = g_ambient;
        } else {
            power1 = power2 = power3 = 0;
            ambientBrightness = 20;
        }

        // for 150 ms after a change the field of view narrows from 150 degrees to its normal value
        if (GetTimeMS() - pVar->switchTime[player] < 150) {
            fov = pVar->fov + (150 - (GetTimeMS() - pVar->switchTime[player])) / 150.0f * (150.0f - pVar->fov);
        } else {
            fov = pVar->fov;
        }

        XDrawOffset(actualOffsetX, actualOffsetY);

        XEnable(X_DEPTH_TEST);
        XDepthMask(true);
        aspect = (f32) XGetInteger(X_INTEGER_WIDTH) / (f32) XGetInteger(X_INTEGER_HEIGHT);
        XProjection(fov, aspect, pVar->zNear, pVar->zFar);

        XMatrixMode(X_VIEW);
        XLoadIdentity();

        XEnable(X_LIGHTING);
        XLightingMode(X_LIGHT_DIRECTIONAL);
        XCullFace(X_CULL_DONTCARE);
        XDisable(X_CULL_FACE);

        XLight(X_LIGHT_AMBIENT, 0.0f, 0.0f, 0.0f, 0.0f, ambientBrightness, ambientBrightness, ambientBrightness);
        XLight(X_LIGHT0, 100000.0f, 10.7f, -50.0f, -10.0f, power1 * 255 / 100, power1 * 245 / 100, power1 * 243 / 100);
        XEnable(X_LIGHT_1);
        XLight(X_LIGHT1, 100000.0f, 19.3f, -2.3f, -5.2f, power2 * 250 / 100, power2 * 229 / 100, power2 * 87 / 100);
        XEnable(X_LIGHT_2);
        XLight(X_LIGHT2, 100000.0f, -1.9f, -5.4f, 23.0f, power3 * 255 / 100, power3 * 244 / 100, power3 * 240 / 100);

        XDisable(X_LIGHT_3);
        XDisable(X_LIGHT_4);
        XDisable(X_LIGHT_5);
        XDisable(X_LIGHT_6);
        XDisable(X_LIGHT_7);

        XMatrixMode(X_MODEL);
        XLoadIdentity();

        XDisable(X_FOG);
        XDisable(X_BLEND);
        XBlendFunc(0, X_BLEND_NONE);
        XBlendFunc(1, X_BLEND_NONE);
        XBlendFunc(2, X_BLEND_NONE);
        XBlendFunc(3, X_BLEND_NONE);

        XEnable(X_ALPHA_TEST);
        XAlphaFunc(X_COMP_ALWAYS, 0);

        XPushMatrix();
        XTranslate(0.0f, 0.0f, zPositionsPerNumPlayer[numBikes - 1]);

        XRotate(pVar->bikeRotation[player], 0.0f, 1.0f, 0.0f);

        team = pVar->teamSelected[player];
        if (pVar->bikeClass) {
            team++;
        }

        model = gFrontEndVar.pFeckDataDat->pBikeEvoNFO->bikeModel[pVar->bikeClass][team];
        evo = gFrontEndVar.pFeckDataDat->pBikeEvoNFO->bikeEvo[pVar->bikeClass][team];

        X_ATXSetToFrame(1, team);

        for (xmd = 0; xmd <= evo; xmd++) {
            XRenderObject(pVar->pModels[model][xmd]);
        }

        XRenderObject(pVar->pModels[model][3]);

        XPopMatrix();
    }

    XDisable(X_LIGHTING);

    XDrawOffset(0, 0);

    XDepthMask(false);
    XDisable(X_DEPTH_TEST);
    XBlendFunc(0, X_BLEND_ALPHACHANNEL);
    XEnable(X_BLEND);
}

/*
================
ScriptFnBikeSelectStart

Script function: BikeSelectStart, with the bikes that were chosen last
================
*/
void ScriptFnBikeSelectStart(sScriptParameters *pParams)
{
    sBikeSelectClass *pVar = &gBikeSelectVar;
    s32 numPlayers = pParams->uParameters.scInt[0];
    s32 bikeClass = pParams->uParameters.scInt[1];
    s32 teamAvail = pParams->uParameters.scInt[2];

    pVar->teamSelected[0] = gMultiPlayerBikes[0] - 1;
    pVar->teamSelected[1] = gMultiPlayerBikes[1] - 1;
    pVar->teamSelected[2] = gMultiPlayerBikes[2] - 1;
    pVar->teamSelected[3] = gMultiPlayerBikes[3] - 1;

    BikeSelectStart(numPlayers, bikeClass, teamAvail);
}

/*
================
ScriptFnBikeSelectRenderSingleBike

Script function: BikeSelectRenderSingleBike
================
*/
void ScriptFnBikeSelectRenderSingleBike(sScriptParameters *pParams)
{
    u8 bikeClass = pParams->uParameters.scInt[0];
    u8 team = pParams->uParameters.scInt[1];

    BikeSelectRenderSingleBike(bikeClass, team);
}

/*
================
ScriptFnBikeSelectRender

Script function: BikeSelectRender
================
*/
void ScriptFnBikeSelectRender(sScriptParameters *pParams)
{
    BikeSelectRender();
}

/*
================
ScriptFnBikeSelectUpdate

Script function: BikeSelectUpdate
================
*/
void ScriptFnBikeSelectUpdate(sScriptParameters *pParams)
{
    BikeSelectUpdate();
}
