// dynlighting.c -- dynamic lights: chooses those that count most at a position

#include "common.h"
#include "maths/inc/vecmat.h"
#include "maths/inc/maths.h"
#include "maths/inc/plane.h"
#include "input/inc/input.h"
#include "xg4camera.h"
#include "utility.h"
#include "xai.h"

s32 gLightingFirstAvail = 0;
s32 gLightingDynLightsSort = 1;
sDynLightClass gDynLightVar;
sTeamStatus gTeamStatus[10];
u8 gAIDEBUG_BreakPoint;

/*
================
DynLightingSortFunc

Compares two lights for qsort, the strongest first. Nothing calls it
================
*/
static int DynLightingSortFunc(void *arg1, void *arg2)
{
    sLightingSortLight *p1 = arg1;
    sLightingSortLight *p2 = arg2;

    return (p2->sortVal - p1->sortVal);
}

/*
================
DynLightingSelectLights

The strongest lights at a position, at most three with the sun. Returns their number
================
*/
s32 DynLightingSelectLights(sVec3 *pPos, sLightingData *pData)
{
    sLightingOctreeNode *pNode;
    sLightingOctree *pOctree;
    sVec3 min;
    sVec3 max;
    sVec3 mid;
    sLightingLight *pLight;
    s32 i;
    s32 numLightsFound;
    s32 maxLights = 3;
    s32 chosenFew[3] = { -1, -1, -1 };
    f32 chosenSortVal[3];
    f32 chosenIntensity[3];
    f32 smallestFound = 0.0f;

    pData->numLights = 0;

    if (gDynLightVar.bSkipLights) {
        return 0;
    }

    pOctree = gLevelVar.pLevelRes->pLights;
    if (!pOctree) {
        return 0;
    }

    // the sun takes one of the places
    if (pOctree->pSunLight) {
        maxLights = 2;
    }

    if (pPos->x < pOctree->min.x || pPos->x > pOctree->max.x) {
        pData->numLights = 0;
        i = 0;
        goto sunLight;
    }
    if (pPos->y < pOctree->min.y || pPos->y > pOctree->max.y) {
        pData->numLights = 0;
        i = 0;
        goto sunLight;
    }
    if (pPos->z < pOctree->min.z || pPos->z > pOctree->max.z) {
        pData->numLights = 0;
        i = 0;
        goto sunLight;
    }

    Vec3_Copy(&min, &pOctree->min);
    Vec3_Copy(&max, &pOctree->max);

    pNode = pOctree->pRoot;

    while (pNode->numlights == -1) {
        s32 child = 0;

        mid.x = (min.x + max.x) * 0.5f;
        mid.y = (min.y + max.y) * 0.5f;
        mid.z = (min.z + max.z) * 0.5f;

        if (pPos->x <= mid.x) {
            max.x = mid.x;
        } else {
            min.x = mid.x;
            child |= 1;
        }
        if (pPos->y <= mid.y) {
            max.y = mid.y;
        } else {
            min.y = mid.y;
            child |= 2;
        }
        if (pPos->z <= mid.z) {
            max.z = mid.z;
        } else {
            min.z = mid.z;
            child |= 4;
        }

        pNode = pNode->pChildren[child];
    }

    if (pNode->numlights == 0 && !pOctree->pSunLight) {
        return 0;
    }
    if (pNode->numlights == 0) {
        pData->numLights = 0;
        i = 0;
        goto sunLight;
    }

    numLightsFound = 0;
    for (i = 0; i < pNode->numlights; i++) {
        f32 intensity;
        f32 sortVal;

        pLight = &pOctree->pLightList[pNode->lightIndices[i]];
        intensity = Vec3_Distance(pPos, &pLight->position);
        intensity *= 0.5f;
        if (intensity > pLight->radius) {
            intensity = 0.0f;
            continue;
        }

        intensity = (pLight->radius - intensity) / pLight->radius;
        sortVal = intensity * (pLight->color.r + pLight->color.g + pLight->color.b);

        if (sortVal < smallestFound) {
            continue;
        }

        {
            s32 j;
            s32 k = i;
            s32 tempK;
            f32 tempS;

            // a stronger light moves the others down by one place
            for (j = 0; j < maxLights; j++) {
                if (chosenFew[j] == -1) {
                    chosenFew[j] = k;
                    chosenSortVal[j] = sortVal;
                    chosenIntensity[j] = intensity;
                    numLightsFound++;
                    break;
                }
                if (sortVal < chosenSortVal[j]) {
                    continue;
                }

                tempK = chosenFew[j];
                chosenFew[j] = k;
                k = tempK;

                tempS = chosenSortVal[j];
                chosenSortVal[j] = sortVal;
                sortVal = tempS;

                tempS = chosenIntensity[j];
                chosenIntensity[j] = intensity;
                intensity = tempS;

                // BUG: the light that moves down is counted here and again in its new place, so the number can be too high
                numLightsFound++;
            }
            if (j == maxLights - 1) {
                smallestFound = chosenSortVal[j];
            }
        }
    }

    if (numLightsFound == 0 && !pOctree->pSunLight) {
        return 0;
    }

    if (numLightsFound == 0) {
        pData->numLights = 0;
        i = 0;
    } else {
        pData->numLights = MIN(numLightsFound, maxLights);
        for (i = 0; i < pData->numLights; i++) {
            pLight = &pOctree->pLightList[pNode->lightIndices[chosenFew[i]]];
            Vec3_Sub(&pData->lights[i].direction, pPos, &pLight->position);
            pData->lights[i].intensity = chosenIntensity[i];

            pData->lights[i].position.x = pLight->position.x;
            pData->lights[i].position.y = pLight->position.y;
            pData->lights[i].position.z = pLight->position.z;

            pData->lights[i].color.r = MIN(pLight->color.r * chosenIntensity[i], 1.0f);
            pData->lights[i].color.g = MIN(pLight->color.g * chosenIntensity[i], 1.0f);
            pData->lights[i].color.b = MIN(pLight->color.b * chosenIntensity[i], 1.0f);
        }
    }

sunLight:
    if (pOctree->pSunLight) {
        pOctree->pSunLight->radius = FLT_MAX;
        pData->lights[i].intensity = 1.0f;

        pData->lights[i].position.x = pOctree->pSunLight->position.x;
        pData->lights[i].position.y = pOctree->pSunLight->position.y;
        pData->lights[i].position.z = pOctree->pSunLight->position.z;

        pData->lights[i].direction.x = -pOctree->pSunLight->direction.x;
        pData->lights[i].direction.y = -pOctree->pSunLight->direction.y;
        pData->lights[i].direction.z = -pOctree->pSunLight->direction.z;

        pData->lights[i].color.r = MIN(gWorldRender.SunR * gWorldRender.SunPower / 255.0f, 1.0f);
        pData->lights[i].color.g = MIN(gWorldRender.SunG * gWorldRender.SunPower / 255.0f, 1.0f);
        pData->lights[i].color.b = MIN(gWorldRender.SunB * gWorldRender.SunPower / 255.0f, 1.0f);

        pData->numLights++;
    }

    return pData->numLights;
}

/*
================
DynLightingReset

Turns off all lights that DynLightingSetDynamicLight has set
================
*/
void DynLightingReset(void)
{
    if (!gDynLightVar.bSkipLights) {
        memset(gDynLightVar.LightingDynamicLights, 0, sizeof(gDynLightVar.LightingDynamicLights));

        gLightingFirstAvail = 0;
    }
}

/*
================
DynLightingFrameUpdate

These lights get weaker, and go out after five frames
================
*/
void DynLightingFrameUpdate(void)
{
    s32 i;

    if (!gDynLightVar.bSkipLights) {
        gLightingFirstAvail = LIGHTING_MAX_DYNAMIC_LIGHTS;
        for (i = 0; i < LIGHTING_MAX_DYNAMIC_LIGHTS; i++) {
            if (gDynLightVar.LightingDynamicLights[i].energy > 0.0f) {
                gDynLightVar.LightingDynamicLights[i].energy -= 0.2f;
                if (gDynLightVar.LightingDynamicLights[i].energy < 0.0f) {
                    gDynLightVar.LightingDynamicLights[i].energy = 0.0f;
                }
            }

            if (gDynLightVar.LightingDynamicLights[i].energy == 0.0f && i < gLightingFirstAvail) {
                gLightingFirstAvail = i;
            }
        }

        gLightingDynLightsSort = 1;
    }
}

/*
================
DynLightingSetDynamicLight

Sets a light, for example of an explosion. The one with the same unique number is replaced, else a free one is taken
================
*/
void DynLightingSetDynamicLight(u32 unique, sVec3 *pPos, f32 radius, f32 r, f32 g, f32 b)
{
    sLightingDynamicLight *pLight;
    s32 i;

    if (gDynLightVar.bSkipLights) {
        return;
    }

    pLight = NULL;
    for (i = 0; i < LIGHTING_MAX_DYNAMIC_LIGHTS; i++) {
        if (gDynLightVar.LightingDynamicLights[i].uniqueVal == unique) {
            pLight = &gDynLightVar.LightingDynamicLights[i];
            break;
        }
    }

    if (!pLight) {
        pLight = &gDynLightVar.LightingDynamicLights[gLightingFirstAvail];

        pLight->uniqueVal = unique;

        for (i = gLightingFirstAvail + 1; i < LIGHTING_MAX_DYNAMIC_LIGHTS; i++) {
            if (gDynLightVar.LightingDynamicLights[i].energy == 0.0f) {
                gLightingFirstAvail = i;
                break;
            }
        }
    }

    pLight->energy = 1.0f;
    Vec3_Copy(&pLight->pos, pPos);
    pLight->color.r = r;
    pLight->color.g = g;
    pLight->color.b = b;
    pLight->radius = radius;
}

/*
================
DynLightingSortDynFunc

Compares two of these lights for qsort.
BUG: the energies are from 0 to 1, so the difference is 0 as an int unless one of them is 1 and the other 0
================
*/
static int DynLightingSortDynFunc(void *arg1, void *arg2)
{
    sLightingDynamicLight *p1 = arg1;
    sLightingDynamicLight *p2 = arg2;

    return (p2->energy - p1->energy);
}

/*
================
DynLightingSelectDynLights

The lights that reach into a box, at most four. Returns their number
================
*/
s32 DynLightingSelectDynLights(sVec3 *pMin, sVec3 *pMax, sLightingDynData *pData)
{
    sLightingDynamicLight *pLight;
    s32 i;

    pData->numLights = 0;

    if (gDynLightVar.bSkipLights) {
        return 0;
    }

    if (gLightingDynLightsSort == 1) {
        qsort(gDynLightVar.LightingDynamicLights, LIGHTING_MAX_DYNAMIC_LIGHTS, sizeof(sLightingDynamicLight), DynLightingSortDynFunc);
        gLightingDynLightsSort = 0;
    }

    pLight = gDynLightVar.LightingDynamicLights;
    for (i = 0; i < LIGHTING_MAX_DYNAMIC_LIGHTS; i++, pLight++) {
        if (pLight->energy == 0.0f) {
            break;
        }
        if (pLight->pos.x < pMin->x - pLight->radius || pLight->pos.x > pMax->x + pLight->radius) {
            continue;
        }
        if (pLight->pos.y < pMin->y - pLight->radius || pLight->pos.y > pMax->y + pLight->radius) {
            continue;
        }
        if (pLight->pos.z < pMin->z - pLight->radius || pLight->pos.z > pMax->z + pLight->radius) {
            continue;
        }

        Vec3_Copy(&pData->lights[pData->numLights].position, &pLight->pos);
        pData->lights[pData->numLights].color.r = pLight->color.r;
        pData->lights[pData->numLights].color.g = pLight->color.g;
        pData->lights[pData->numLights].color.b = pLight->color.b;
        pData->lights[pData->numLights].radius = pLight->radius;

        pData->numLights++;
        if (pData->numLights >= 4) {
            return pData->numLights;
        }
    }
    return pData->numLights;
}

/*
================
DynLightingSetupSpecular

Sets the light of the sun for surfaces that shine
================
*/
void DynLightingSetupSpecular(sVec3 *pCamPos)
{
    sLightingOctree *pOctree;
    sVec3 lightDir;

    pOctree = gLevelVar.pLevelRes->pLights;
    if (pOctree && pOctree->pSunLight) {
        Vec3_Sub(&lightDir, &pOctree->pSunLight->position, pCamPos);

        XSpecular(pCamPos->x, pCamPos->y, pCamPos->z, lightDir.x, lightDir.y, lightDir.z,
                pOctree->pSunLight->color.r * 255.0f, pOctree->pSunLight->color.g * 255.0f,
                pOctree->pSunLight->color.b * 255.0f);
    }
}
