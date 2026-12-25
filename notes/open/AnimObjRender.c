// AnimObjRender (Libraries/ANIM/src/Anim_obj.c)
//
// OPEN: 17 of 163 instructions differ, only in registers and order. Some statement is missing between the original's lines 157 and 180: a test that left
// no instruction. With a test on t, pAnimMod, pPos and pMat there, which is a guess, 3 instructions differ. No form was found that matches, so the
// function isn't in src/. Below is the version without the guess.
//
// What differs: pAnimCtrl and pAABB have each other's register (s6, s5), and in the call of AnimOutputFrame `move a6,zero` comes first and `move a1` last.
// What the compiler's dumps say: in the original a basic block ends between `frame = XGetInteger()` (line 156) and the call (line 181): `sq fp` stands
// before `move s0,a4` and `move fp,v0` before `lw a0`, which needs it. So a test on something that is in a register stood in lines 157-180, and nothing
// of its body is left. With `if (pAABB) { dis = pAABB->min.x < pAABB->max.x; }` in front of the call those two places are right, but the
// registers of the parameters aren't.
// Tried: memcpy for the copy of the box, two copies, `else if`, a declaration with a value, an empty `if`, the call in both arms, a local for the
// last argument.
//
// Second round (about 60 forms): 3 of 163 with a vanished test on each of t, pAnimMod, pPos and pMat in front of the call, in a row, joined by && or by ||:
// `if (t && pAnimMod && pPos && pMat) { sk = pAnimData->type; }`. All registers are right then, and the places of `sq fp` and `move fp,v0`. What is left:
// `move a6,zero` stands first in the original and last here, `move a1` the other way round. So the vanished code used exactly these four parameters once more,
// not pAABB, pAnimData or pAnimCtrl (with those 14 to 29 differ). The four are the ones whose last use is the call. What stood there isn't known, so this form is only a clue.
// No help for `move a6,zero`: a local or sk = 0 before, behind, or in both arms of the tests; `x ? x : NULL` for the four arguments; pAnimOutput read into a local first.
// Calls that are the same in both arms are not merged by this compiler here (167 to 177 instructions), only assignments are. An empty `if`, also with ||, vanishes without a trace.

/*
================
AnimObjRender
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

