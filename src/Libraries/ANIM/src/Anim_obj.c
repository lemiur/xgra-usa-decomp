// Anim_obj.c -- animated objects: loads one, builds its parts and draws them

#include "common.h"
#include "maths/inc/vecmat.h"
#include "anim_internal_ps2.h"

sAnimObjClass gAnimObjVar;

/*
================
AnimObjInit

Puts the pose into the scratchpad, the processor's own fast memory
================
*/
void AnimObjInit(void)
{
    sAnimObjClass *pAnimObjVar = &gAnimObjVar;

    pAnimObjVar->pAnimOutput = (sAnimOutput *) 0x70000000;
    memset(pAnimObjVar->pAnimOutput, 0, sizeof(*pAnimObjVar->pAnimOutput));

    pAnimObjVar->dbgFlags.bBaseSkel = 0;
    pAnimObjVar->dbgFlags.bBaseSkin = 0;
    pAnimObjVar->dbgFlags.bSkel = 0;
    pAnimObjVar->dbgFlags.bSkin = 1;
}

/*
================
AnimObjTerm

Does nothing
================
*/
void AnimObjTerm(void)
{
}

s32 animsRendered = 0;

/*
================
AnimObjRender

Finds the pose of an object, and draws it: as a skin, or as a model for each node. With pAABB, nothing is drawn if that box can't be seen at the place of the object
================
*/
void AnimObjRender(sAnimData *pAnimData, sAnimCtrl *pAnimCtrl, sVec3 *pPos, sMat33 *pMat, tTime t, sAnimMod *pAnimMod,
        sAABB *pAABB)
{
    sAnimObjClass *pAnimObjVar = &gAnimObjVar;
    s32 sk;
    s32 frame;
    sSkinC *pSkinC;

    XMatrixMode(X_MODEL);
    XLoadIdentity();
    frame = XGetInteger(X_INTEGER_FRAME_NUMBER);

    LOST_MACRO();    // something stood here that left no code

    AnimOutputFrame(pAnimObjVar->pAnimOutput, pAnimCtrl, t, pPos, pMat, pAnimMod, 0);

    if (pAABB) {
        sAABB copyAABB;

        copyAABB = *pAABB;
        AABB_Move(&copyAABB, (sVec3 *) &pAnimObjVar->pAnimOutput->aMat[0].Wx);
        if (!WorldCullVisibilityAABB(&copyAABB.min, &copyAABB.max)) {
            return;
        }
        XEnable(X_CLIPPING);
    }
    animsRendered++;

    AnimStorePosMat(pAnimCtrl, &pAnimObjVar->pAnimOutput->aMat[pAnimCtrl->bone]);

    if (pAnimData->type == ANIM_OBJ_SKIN) {
        if (pAnimObjVar->dbgFlags.bSkin) {
            pAnimData->pSkins->frame = frame;
            for (sk = 0; sk < pAnimData->pSkins->numSkins; sk++) {
                pSkinC = &pAnimData->pSkins->aSkinC[sk];
                AnimRender(pSkinC->pSkin, pAnimObjVar->pAnimOutput, pSkinC->pXMD);
            }
        }
        return;
    }
    if (pAnimData->type == ANIM_OBJ_RIGID) {
        s32 nodeIdx;
        sMat44 *pMat;

        XMatrixMode(X_MODEL);
        XPushMatrix();

        for (nodeIdx = 0; nodeIdx < pAnimObjVar->pAnimOutput->numNodes; nodeIdx++) {
            pMat = &pAnimObjVar->pAnimOutput->aMat[nodeIdx];

            XLoadIdentity();
            XMultMatrix44(pMat);
            XRenderObject(pAnimData->pXMDs->apXMD[nodeIdx].pXMD);
        }

        XPopMatrix();
    }
}

/*
================
AnimObjRenderXG

Finds the pose of an object, and draws it: as a skin, or as a model for each node
================
*/
void AnimObjRenderXG(sAnimData *pAnimData, sAnimCtrl *pAnimCtrl, sVec3 *pPos, sMat33 *pMat, tTime t, sAnimMod *pAnimMod)
{
    sAnimObjClass *pAnimObjVar = &gAnimObjVar;
    s32 sk;

    AnimOutputFrame(pAnimObjVar->pAnimOutput, pAnimCtrl, t, pPos, pMat, pAnimMod, 0);

    if (pAnimData->type == ANIM_OBJ_SKIN) {
        if (pAnimObjVar->dbgFlags.bSkin) {
            for (sk = 0; sk < pAnimData->pSkins->numSkins; sk++) {
                AnimRender(pAnimData->pSkins->aSkinC[sk].pSkin, pAnimObjVar->pAnimOutput, NULL);
            }
        }
    } else if (pAnimData->type == ANIM_OBJ_RIGID) {
        s32 nodeIdx;
        sMat44 *pMat;

        XMatrixMode(X_MODEL);

        for (nodeIdx = 0; nodeIdx < pAnimObjVar->pAnimOutput->numNodes; nodeIdx++) {
            XPushMatrix();

            pMat = &pAnimObjVar->pAnimOutput->aMat[nodeIdx];

            XMultMatrix44(pMat);
            XRenderObject(pAnimData->pXMDs->apXMD[nodeIdx].pXMD);

            XPopMatrix();
        }
    }
}

/*
================
AnimObjUpdate

Finds the frames of an object for a time
================
*/
void AnimObjUpdate(sAnimData *pAnimData, sAnimCtrl *pAnimCtrl, tTime t)
{
    sAnimObjClass *pAnimObjVar = &gAnimObjVar;

    AnimOutputSimpleFrame(pAnimObjVar->pAnimOutput, pAnimCtrl, t);
}

/*
================
AnimStorePosMat

Keeps a matrix in the control
================
*/
void AnimStorePosMat(sAnimCtrl *pCtrl, sMat44 *pPosMat)
{
    pCtrl->pos.x = pPosMat->Wx;
    pCtrl->pos.y = pPosMat->Wy;
    pCtrl->pos.z = pPosMat->Wz;

    pCtrl->mat.Xx = pPosMat->Xx;
    pCtrl->mat.Xy = pPosMat->Xy;
    pCtrl->mat.Xz = pPosMat->Xz;
    pCtrl->mat.Yx = pPosMat->Yx;
    pCtrl->mat.Yy = pPosMat->Yy;
    pCtrl->mat.Yz = pPosMat->Yz;
    pCtrl->mat.Zx = pPosMat->Zx;
    pCtrl->mat.Zy = pPosMat->Zy;
    pCtrl->mat.Zz = pPosMat->Zz;
}
