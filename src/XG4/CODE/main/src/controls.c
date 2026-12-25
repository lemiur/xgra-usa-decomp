// controls.c -- turns the pads' sticks and buttons into steering, and records it

#include "common.h"
#include "input/inc/input.h"
#include "player.h"
#include "maths/inc/vecmat.h"

static sControlsRes _temp_ControlsRes = {
    { 2, 2, 40, 20 }, { 0, 97, 10, 10 },
    {
        {
            0, PAD_R1, PAD_L1, PAD_CROSS, PAD_CIRCLE, PAD_SQUARE, PAD_SELECT, PAD_DPAD_LEFT, PAD_DPAD_RIGHT,
            PAD_DPAD_UP, PAD_DPAD_DOWN
        },
        {
            0, PAD_R1, PAD_L1, PAD_CROSS, PAD_CIRCLE, PAD_SQUARE, PAD_SELECT, PAD_DPAD_LEFT, PAD_DPAD_RIGHT,
            PAD_DPAD_UP, PAD_DPAD_DOWN
        },
        {
            0, PAD_R1, PAD_L1, PAD_CROSS, PAD_CIRCLE, PAD_SQUARE, PAD_SELECT, PAD_DPAD_LEFT, PAD_DPAD_RIGHT,
            PAD_DPAD_UP, PAD_DPAD_DOWN
        }
    }
};
sControlsClass gControlsVar;

/*
================
ControlsClear

Nothing pressed
================
*/
void ControlsClear(sControlsPacket *pInput)
{
    pInput->fire1 = 0;
    pInput->fire2 = 0;
    pInput->changeview = 0;
    pInput->dump = 0;
    pInput->pitch = 0;
    pInput->steer = 0;
    pInput->thrust = 0;
}

/*
================
ControlsInit

Makes the two tables that turn a stick and a trigger into what the bike gets. The parameter isn't used
================
*/
void ControlsInit(sControlsRes *pRes)
{
    pRes = &_temp_ControlsRes;

    gControlsVar.pControlsRes = pRes;

    ControlsCalcInputCurve(&pRes->stickCurve, gControlsVar.stickXLate);
    ControlsCalcInputCurve(&pRes->triggerCurve, gControlsVar.triggerXLate);

    gControlsVar.resumed = false;
}

/*
================
ControlsGetControls

Copies one of the three layouts of the buttons
================
*/
void ControlsGetControls(int config, sControlsConfig *pControlsConfig)
{
    sControlsRes *pControlsRes = gControlsVar.pControlsRes;

    memcpy(pControlsConfig, &pControlsRes->config[config], sizeof(*pControlsConfig));
}

/*
================
ControlsApplyCurve

Looks up a value, from -127 to 127, in a table
================
*/
s8 ControlsApplyCurve(s8 x, char *pCurveData)
{
    if (x > 0) {
        return pCurveData[x];
    } else {
        return -pCurveData[-x];
    }
}

/*
================
ControlsApplyDeadZone

ControlsApplyCurve for both directions of a stick
================
*/
void ControlsApplyDeadZone(int *pX, int *pY)
{
    *pX = ControlsApplyCurve(*pX, gControlsVar.stickXLate);
    *pY = ControlsApplyCurve(*pY, gControlsVar.stickXLate);
}

/*
================
ControlsCalcInputCurve

Makes the table of a curve: 0 up to deadzone, 127 from fullzone before the end, and a Bezier curve in between. Each x is searched for by halving
================
*/
void ControlsCalcInputCurve(sControlsCurve *pCurve, char *pTable)
{
    sVec3 curve[4];
    sVec3 pos;
    float t;
    float dt;
    int x;

    if (pCurve->deadzone > 127) {
        pCurve->deadzone = 127;
    }
    if (pCurve->fullzone > 127) {
        pCurve->fullzone = 127;
    }
    if (pCurve->ramp1 > 127) {
        pCurve->ramp1 = 127;
    }
    if (pCurve->ramp2 > 127) {
        pCurve->ramp2 = 127;
    }

    memset(curve, 0, sizeof(curve));
    curve[0].x = pCurve->deadzone;
    curve[1].x = (float) pCurve->deadzone + pCurve->ramp1;
    curve[2].x = 127.0f - pCurve->fullzone - pCurve->ramp2;
    curve[2].y = 127.0f;
    curve[3].x = 127.0f - pCurve->fullzone;
    curve[3].y = 127.0f;

    memset(pTable, 0, 128);

    t = 0.0f;
    for (x = pCurve->deadzone; x <= 127 - pCurve->fullzone; x++) {
        dt = 1.0f - t;

        for (;;) {
            dt /= 2.0f;
            BCGetVertex(curve, &pos, t + dt);
            if (x - pos.x > 0.1f) {
                t += dt;
            } else if (x - pos.x < -0.1f) {
                continue;
            }
            pTable[x] = pos.y;
            break;
        }
    }

    for (x = 127 - pCurve->fullzone; x < 128; x++) {
        pTable[x] = 127;
    }
}

/*
================
ControlsDampedInput

Moves current towards input. The step changes by at most accelLimit, is never larger than speedLimit, and gets smaller in time to stop at input
================
*/
float ControlsDampedInput(float input, float current, float *pLastChange, float speedLimit, float accelLimit)
{
    f32 steps;
    s32 isteps;
    f32 delta;
    f32 absChange;
    f32 change;
    f32 minMove;
    f32 sign;
    s32 triSteps;

    change = *pLastChange;
    absChange = fabsf(change);
    delta = input - current;
    steps = absChange / accelLimit;
    sign = change < 0.0f ? -1.0f : 1.0f;
    isteps = (int) steps;
    triSteps = ((isteps + 1) * isteps) >> 1;

    minMove = isteps * change;
    minMove += sign * accelLimit * (steps - triSteps);

    if (change > 0.0f && minMove > delta) {
        change = MAXF(0.0f, change - accelLimit);
    }

    if (change < 0.0f && minMove < delta) {
        change = MINF(0.0f, change + accelLimit);
    }

    if (delta > 0.0f && minMove < delta) {
        change += accelLimit;
        if (change > delta) {
            change = delta;
        }
    }
    if (delta < 0.0f && minMove > delta) {
        change -= accelLimit;
        if (change < delta) {
            change = delta;
        }
    }
    if (delta == 0.0f) {
        change = 0.0f;
    }
    change = MAXF(-speedLimit, MINF(change, speedLimit));

    current += change;
    current = MAXF(-1.0f, MINF(1.0f, current));

    *pLastChange = change;

    return current;
}

/*
================
GetInputPadInput

What a player presses, by the layout of the buttons. dump counts only when it is pressed, the others as long as they are held
================
*/
static bool GetInputPadInput(u32 playerNo, sControlsPacket *pInput)
{
    sControlsConfig *pConfig;
    int steer;
    int pitch;
    int thrust;
    int newthrust;
    int brake;
    int newbrake;
    int combo;
    int thrustRange;    // the full travel of the button counts as 95 / 200 of its 255 steps

    pConfig = &PlayerGetHumanPlayer(playerNo)->controlsConfig;

    steer = InputPadGetStick(playerNo, pConfig->steering, 0);
    if (InputPadIsButtonHeld(playerNo, pConfig->left)) {
        steer = -127;
    }
    if (InputPadIsButtonHeld(playerNo, pConfig->right)) {
        steer = 127;
    }
    pInput->steer = ControlsApplyCurve(steer, gControlsVar.stickXLate);

    pitch = InputPadGetStick(playerNo, pConfig->steering, 1);
    if (InputPadIsButtonHeld(playerNo, pConfig->up)) {
        pitch = 127;
    }
    if (InputPadIsButtonHeld(playerNo, pConfig->down)) {
        pitch = -127;
    }
    pInput->pitch = ControlsApplyCurve(pitch, gControlsVar.stickXLate);

    thrustRange = 200;
    thrust = InputPadGetButtonAnalogue(playerNo, pConfig->thrust) * 95 / thrustRange;
    newthrust = ControlsApplyCurve(thrust, gControlsVar.triggerXLate);

    brake = InputPadGetButtonAnalogue(playerNo, pConfig->brake) >> 1;
    newbrake = ControlsApplyCurve(brake, gControlsVar.triggerXLate);

    combo = newthrust - newbrake - newthrust * newbrake / 512;
    pInput->thrust = MIN(127, MAX(-127, combo));

    pInput->fire1 = InputPadIsButtonHeld(playerNo, pConfig->fire1);

    // after a pause the button must be let go before it fires again
    if (gControlsVar.resumed) {
        if (pInput->fire1) {
            pInput->fire1 = 0;
        } else {
            gControlsVar.resumed = false;
        }
    }

    pInput->fire2 = InputPadIsButtonHeld(playerNo, pConfig->fire2);
    pInput->dump = InputPadIsButtonHit(playerNo, pConfig->dump);
    pInput->changeview = InputPadIsButtonHeld(playerNo, pConfig->changeview);

    return true;
}

/*
================
ControlsLevelInit

Starts a level, and a replay from its beginning
================
*/
void ControlsLevelInit(bool bReplay)
{
    if (bReplay) {
        ReplayReset(0);
    }

    gControlsVar.resumed = false;
}

/*
================
ControlsGetInput

What a player does: from the pad, which is recorded, or from the replay. False if the game drives the bike
================
*/
bool ControlsGetInput(u32 playerNo, sControlsPacket *pInput)
{
    sPlayer *pPlayer;

    pPlayer = PlayerGetPlayer(playerNo);

    if (pPlayer->inputType == PLAYER_HUMAN) {
        GetInputPadInput(playerNo, pInput);
        ReplayDataCapture(playerNo, pInput);
    } else if (pPlayer->inputType == PLAYER_REPLAY) {
        ReplayDataSend(playerNo, pInput);
    } else {
        memset(pInput, 0, sizeof(*pInput));
        return false;
    }
    return true;
}

/*
================
ControlsDebugInfo

Prints what the first pad sends, and what becomes of it
================
*/
void ControlsDebugInfo(void)
{
    s8 raws;
    s8 rawp;
    s8 rawt;
    s8 rawb;
    s8 s;
    s8 p;
    s8 t;
    s8 b;
    s8 combo;
    int i;

    if (gControlsVar.bDebugInfo == false) {
        return;
    }

    ControlsCalcInputCurve(&gControlsVar.pControlsRes->stickCurve, gControlsVar.stickXLate);
    ControlsCalcInputCurve(&gControlsVar.pControlsRes->triggerCurve, gControlsVar.triggerXLate);

    raws = InputPadGetStick1X(0);
    s = ControlsApplyCurve(raws, gControlsVar.stickXLate);

    rawp = InputPadGetStick1Y(0);
    p = ControlsApplyCurve(rawp, gControlsVar.stickXLate);

    rawt = InputPadGetButtonAnalogue(0, PAD_R1) >> 1;
    t = ControlsApplyCurve(rawt, gControlsVar.triggerXLate);

    rawb = InputPadGetButtonAnalogue(0, PAD_L1) >> 1;
    b = ControlsApplyCurve(rawb, gControlsVar.triggerXLate);

    combo = t - b - t * b / 512;

    ConSetFont(gFontVar.pResidentFonts->ppFontList[0]);
    FontSetWidthScale(0.5f);
    FontSetZoom(1.0f);
    FontSetColour(0xFF80FFFF);
    FontSetHorizSpacing(-4);
    XSetTexture(0, NULL);

    ConPrintf(2, 24, false, "RawSteer=% 4d  RawPitch=% 4d  RawThrust=% 4d  RawBrake=% 4d", raws, rawp, rawt, rawb);
    ConPrintf(2, 25, false, "Steer   =% 4d  Pitch   =% 4d  Thrust   =% 4d  Brake   =% 4d", s, p, t, b);
    ConPrintf(2, 26, false, "                                              Combo   =%-4d", combo);

    for (i = 0; i < 127; i++) {
        // nothing in this loop in the release
    }

    // the line that the prototype draws at raws, and below at rawt, isn't in the release. The tests leave no code, but the registers show them
    if (raws < 0) {
        raws = -raws;
    }

    for (i = 0; i < 127; i++) {
        // nothing in this loop in the release
    }

    if (rawt < 0) {
        rawt = -rawt;
    }
}
