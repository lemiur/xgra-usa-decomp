// PadEffects.c -- force feedback: how strong each effect is on each pad

#include "common.h"
#include "utility/inc/Utility.h"
#include "input.h"

/*
================
InputPadEffectSettings

Sets how strong the effects of a pad are, 0 for none, and how strong the spring of a wheel
================
*/
bool InputPadEffectSettings(int padNo, u8 scale, u8 centering)
{
    gInputPadEx[gInputPadMapping[padNo]].bRumble = scale != 0;
    gInputPadEx[gInputPadMapping[padNo]].scaleForce = scale;
    gInputPadEx[gInputPadMapping[padNo]].centeringForce = centering * 204 / 255;

    return false;
}

/*
================
InputPadPlayEffect

Starts an effect. One that began a short time ago is mixed in, the less the older it is
================
*/
bool InputPadPlayEffect(int padNo, eInputPadEffect effect, u8 intensity, s8 direction)
{
    sInputPadEffectInfo *pEffect;
    int x;
    int newintensity;
    int playtime = 1;

    if (padNo == -1) {
        return false;
    }

    pEffect = &gInputPadEx[gInputPadMapping[padNo]].effectState[effect];

    if (pEffect->playtime && pEffect->playtime < 200) {
        x = (200 - pEffect->playtime) * 256 / 400;
        if (x < 0) {
            x = 0;
        }
        direction = (direction * (256 - x) + pEffect->direction * x) / 256;
        newintensity = (intensity * (256 - x) + pEffect->intensity * x) / 256;
        if (intensity < newintensity) {
            intensity = newintensity;
        }
        playtime = 2;
    }

    pEffect->playtime = playtime;
    pEffect->intensity = intensity;
    pEffect->direction = direction;

    return true;
}

/*
================
InputPadUpdateEffects

Goes on with all effects. They end after two seconds
================
*/
bool InputPadUpdateEffects(int deltaTimeMS)
{
    sInputPadEffectInfo *pEffect;
    eInputPadEffect effect;
    int padNo;

    for (padNo = 0; padNo < PAD_MAX_PADS; padNo++) {
        for (effect = PAD_EFFECT_ABRASION; effect < PAD_MAX_EFFECTS; effect++) {
            pEffect = &gInputPadEx[gInputPadMapping[padNo]].effectState[effect];
            if (pEffect->playtime) {
                pEffect->playtime += deltaTimeMS;
                if (pEffect->playtime >= 2000) {
                    pEffect->playtime = 0;
                }
            }
            if (pEffect->playtime == 0) {
                pEffect->intensity = 0;
                pEffect->direction = 0;
            }
        }
    }

    return true;
}

/*
================
InputPadStopAllEffects

Stops all effects
================
*/
bool InputPadStopAllEffects(void)
{
    int padNo;

    for (padNo = 0; padNo < PAD_MAX_PADS; padNo++) {
        memset(gInputPadEx[gInputPadMapping[padNo]].effectState, 0, sizeof(gInputPadEx[0].effectState));
    }

    InputPadStopAllEffects2();

    return false;
}
