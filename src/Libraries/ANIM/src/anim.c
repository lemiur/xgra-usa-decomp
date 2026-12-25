// anim.c -- skeletal animation: finds the pose of every node for a time, blends two animations and mixes in a third

#include "common.h"
#include "maths/inc/Maths.h"
#include "maths/inc/qtn.h"
#include "maths/inc/vecmat.h"

static void recurseNode(s32 node, s32 parent);
static void blendRecurseNode(s32 node, s32 parent);
static void mixRecurseNode(s32 node, s32 parent);

static u64 gCycles;
static sAnimOutput *gpOutput;
static sAnimSkel *gpSkel;
static sAnimCtrl *gpCtrl;
static sAnimCtrl *gpCtrl2;
static sAnim *gpAnim;
static sAnim *gpAnim2;
static float gTween;
static sAnimMod *gpMod;

/*
================
AnimGetQtn

The rotation of a node in a frame
================
*/
static inline void AnimGetQtn(sQtn *pQtn, sAnimFrame *pFrame, s32 node, sAnim *pAnim) // our name
{
    if (pAnim->flags & ANIM_COMPRESSED) {
        Qtn_Decompress(pQtn, pFrame->pCompRot[node]);
    } else {
        *pQtn = *(sQtn *) &pFrame->pRot[node];
    }
}

/*
================
AnimConstruct

Sets up the control of an animation
================
*/
void AnimConstruct(sAnimCtrl *pCtrl, sAnim *pAnim, sAnimSkel *pSkel)
{
    memset(pCtrl, 0, sizeof(*pCtrl));

    pCtrl->pAnim = pAnim;
    pCtrl->pFrame = pAnim->pFrames[0];
    pCtrl->pSkel = pSkel;
    pCtrl->loop = 0;
    pCtrl->numFrames = pAnim->numFrames;
    pCtrl->numNodes = pAnim->numNodes;
    pCtrl->bone = 0;
}

/*
================
AnimSetRate

Sets how many frames are shown in a second, and when the animation ends
================
*/
void AnimSetRate(sAnimCtrl *pCtrl, float rate)
{
    pCtrl->frameRate = rate;
    pCtrl->frameLen = 1000.0f / rate;

    pCtrl->endTime = pCtrl->startTime + (int) ((pCtrl->pAnim->numFrames - 1) * pCtrl->frameLen);
}

/*
================
AnimOutputFrameNonHier

AnimOutputFrame for an animation in which each node has its own position
================
*/
void AnimOutputFrameNonHier(sAnimOutput *pOutput, sAnimCtrl *pCtrl, s32 time, sVec3 *pPos, sMat33 *pRotn, sAnimMod *pMod)
{
    float frame;
    sAnimSkel *pSkel = pCtrl->pSkel;
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    f32 alpha;
    f32 beta;
    s32 node;
    sAnim *pAnim;
    sMat44 *pMatOut;
    sVec3 temppos;
    sQtn temp_q;
    sQtn q1;
    sQtn q2;
    sMat33 tmpm;
    sMat33 tmpm2;

    pAnim = pCtrl->pAnim;

    pOutput->timeStamp = time;
    pOutput->numNodes = pSkel->numNodes;

    if (pCtrl->pAnim->flags & ANIM_FRAMES_SET) {
        pFrame = pCtrl->pCurrFrame;
        pNextFrame = pCtrl->pNextFrame;
    } else {
        frame = time - pCtrl->startTime;
        frame /= pCtrl->frameLen;

        pCtrl->currFrame = (s32) frame;
        pCtrl->tween = frame - pCtrl->currFrame;

        pCtrl->nextFrame = pCtrl->currFrame + 1;

        if (!pCtrl->loop) {
            pCtrl->currFrame %= pAnim->numFrames;
            pCtrl->nextFrame %= pAnim->numFrames;
        } else {
            if (pCtrl->currFrame >= pAnim->numFrames) {
                pCtrl->currFrame = pAnim->numFrames - 2;
                pCtrl->tween = 0.0f;
            }
            if (pCtrl->nextFrame >= pAnim->numFrames) {
                pCtrl->nextFrame = pAnim->numFrames - 1;
            }
        }

        pFrame = pCtrl->pAnim->pFrames[pCtrl->currFrame];
        pNextFrame = pCtrl->pAnim->pFrames[pCtrl->nextFrame];

        pCtrl->pCurrFrame = pFrame;
        pCtrl->pNextFrame = pNextFrame;
    }

    beta = pCtrl->tween;
    alpha = 1.0f - beta;

    for (node = 0; node < pAnim->numNodes; node++) {
        pMatOut = &pOutput->aMat[node];

        AnimGetQtn(&q1, pFrame, node, pAnim);
        AnimGetQtn(&q2, pNextFrame, node, pAnim);
        Qtn_Slerp(&temp_q, &q1, &q2, pCtrl->tween);

        pOutput->aQtn[node] = temp_q;

        Qtn_ToMat(&tmpm, &temp_q);
        Mat33_Mul(&tmpm2, &tmpm, pRotn);
        Mat44_SetFromMat33(pMatOut, &tmpm2);

        temppos.x = alpha * pFrame->pPos[node].x + beta * pNextFrame->pPos[node].x;
        temppos.y = alpha * pFrame->pPos[node].y + beta * pNextFrame->pPos[node].y;
        temppos.z = alpha * pFrame->pPos[node].z + beta * pNextFrame->pPos[node].z;

        Vec3_MulMat(&temppos, &temppos, pRotn);
        Vec3_AddEq(&temppos, pPos);

        Vec3_Copy((sVec3 *) &pMatOut->Wx, &temppos);

        pMatOut->Xw = 0.0f;
        pMatOut->Yw = 0.0f;
        pMatOut->Zw = 0.0f;
        pMatOut->Ww = 1.0f;
    }
}

/*
================
AnimOutputSimpleFrameNonHier

AnimOutputSimpleFrame for such an animation
================
*/
void AnimOutputSimpleFrameNonHier(sAnimOutput *pOutput, sAnimCtrl *pCtrl, s32 time)
{
    float frame;
    sAnimSkel *pSkel = pCtrl->pSkel;
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    sAnim *pAnim;

    pAnim = pCtrl->pAnim;

    pOutput->timeStamp = time;
    pOutput->numNodes = pSkel->numNodes;

    frame = time - pCtrl->startTime;
    frame /= pCtrl->frameLen;

    pCtrl->currFrame = (s32) frame;
    pCtrl->tween = frame - pCtrl->currFrame;

    pCtrl->nextFrame = pCtrl->currFrame + 1;

    if (!pCtrl->loop) {
        pCtrl->currFrame %= pAnim->numFrames;
        pCtrl->nextFrame %= pAnim->numFrames;
    } else {
        if (pCtrl->currFrame >= pAnim->numFrames) {
            pCtrl->currFrame = pAnim->numFrames - 2;
            pCtrl->tween = 0.0f;
        }
        if (pCtrl->nextFrame >= pAnim->numFrames) {
            pCtrl->nextFrame = pAnim->numFrames - 1;
        }
    }

    pFrame = pCtrl->pAnim->pFrames[pCtrl->currFrame];
    pNextFrame = pCtrl->pAnim->pFrames[pCtrl->nextFrame];

    pCtrl->pCurrFrame = pFrame;
    pCtrl->pNextFrame = pNextFrame;
}

/*
================
AnimOutputFrame

Finds the pose at a time: a matrix and a rotation for each node, between two frames. pMod turns the nodes further. With disable_root
the root keeps the position and the rotation of the object
================
*/
void AnimOutputFrame(sAnimOutput *pOutput, sAnimCtrl *pCtrl, s32 time, sVec3 *pPos, sMat33 *pRotn, sAnimMod *pMod,
        s32 disable_root)
{
    float frame;
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    sQtn q1;
    sQtn q2;
    s32 lp;
    float alpha;
    float beta;
    sQtn orient_q;
    sQtn temp_q;
    sVec3 temppos;
    sVec3 rootdelta;
    sMat33 mtmp;

    gCycles = GetCPUTicks();

    if (time < 0) {
        if (!pCtrl->loop) {
            time = pCtrl->numFrames + time % pCtrl->numFrames;
        } else {
            time = 0;
        }
    }

    pOutput->colourMod = 0xFFFFFFFF;

    if (!(pCtrl->pAnim->flags & ANIM_HIERARCHICAL) || pCtrl->numNodes == 1) {
        AnimOutputFrameNonHier(pOutput, pCtrl, time, pPos, pRotn, pMod);
    } else {
        gpOutput = pOutput;
        gpCtrl = pCtrl;
        gpSkel = pCtrl->pSkel;
        gpAnim = pCtrl->pAnim;
        gpMod = pMod;

        pOutput->timeStamp = time;
        pOutput->numNodes = gpSkel->numNodes;

        Qtn_FromMat(&orient_q, pRotn);

        if (pCtrl->pAnim->flags & ANIM_FRAMES_SET) {
            pFrame = pCtrl->pCurrFrame;
            pNextFrame = pCtrl->pNextFrame;
        } else {
            frame = time - pCtrl->startTime;
            frame /= pCtrl->frameLen;

            pCtrl->currFrame = (s32) frame;
            pCtrl->tween = frame - pCtrl->currFrame;

            pCtrl->nextFrame = pCtrl->currFrame + 1;

            if (!pCtrl->loop) {
                pCtrl->currFrame %= gpAnim->numFrames;
                pCtrl->nextFrame %= gpAnim->numFrames;
            } else {
                if (pCtrl->currFrame >= gpAnim->numFrames) {
                    pCtrl->currFrame = gpAnim->numFrames - 2;
                    pCtrl->tween = 0.0f;
                }
                if (pCtrl->nextFrame >= gpAnim->numFrames) {
                    pCtrl->nextFrame = gpAnim->numFrames - 1;
                }
            }

            pFrame = pCtrl->pAnim->pFrames[pCtrl->currFrame];
            pNextFrame = pCtrl->pAnim->pFrames[pCtrl->nextFrame];

            pCtrl->pCurrFrame = pFrame;
            pCtrl->pNextFrame = pNextFrame;
        }

        if (!disable_root) {
            AnimGetQtn(&q1, pFrame, 0, pCtrl->pAnim);
            AnimGetQtn(&q2, pNextFrame, 0, pCtrl->pAnim);
            Qtn_Slerp(&temp_q, &q1, &q2, pCtrl->tween);

            if (pMod) {
                Qtn_Mult(&temp_q, pMod->aQtn, &temp_q);
            }

            beta = pCtrl->tween;
            alpha = 1.0f - beta;

            temppos.x = alpha * pFrame->pPos->x + beta * pNextFrame->pPos->x;
            temppos.y = alpha * pFrame->pPos->y + beta * pNextFrame->pPos->y;
            temppos.z = alpha * pFrame->pPos->z + beta * pNextFrame->pPos->z;

            Qtn_Mult(pOutput->aQtn, &orient_q, &temp_q);

            Vec3_Sub(&rootdelta, &temppos, pCtrl->pFrame->pPos);

            Qtn_RotPoint((sVec3 *) &pOutput->aMat[0].Wx, &rootdelta, &orient_q);

            pOutput->aMat[0].Wx += pCtrl->pFrame->pPos->x + pPos->x;
            pOutput->aMat[0].Wy += pCtrl->pFrame->pPos->y + pPos->y;
            pOutput->aMat[0].Wz += pCtrl->pFrame->pPos->z + pPos->z;
        } else {
            Qtn_FromMat(pOutput->aQtn, pRotn);
            Vec3_Copy((sVec3 *) &pOutput->aMat[0].Wx, pPos);
        }

        if (gpSkel->aNode[0].child == -1) {
            return;
        }
        recurseNode(gpSkel->aNode[0].child, 0);

        for (lp = 0; lp < pOutput->numNodes; lp++) {
            Qtn_ToMat(&mtmp, &pOutput->aQtn[lp]);
            Mat44_SetFromMat33(&pOutput->aMat[lp], &mtmp);

            pOutput->aMat[lp].Xw = 0.0f;
            pOutput->aMat[lp].Yw = 0.0f;
            pOutput->aMat[lp].Zw = 0.0f;
            pOutput->aMat[lp].Ww = 1.0f;
        }
        gCycles = GetCPUTicks() - gCycles;
    }
}

/*
================
recurseNode

Finds the pose of a node, and then of its children and its neighbours
================
*/
static void recurseNode(s32 node, s32 parent)
{
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    sQtn q1;
    sQtn q2;
    sQtn rot;
    sVec3 skelPos;
    sVec3 pos;

    pFrame = gpCtrl->pCurrFrame;
    pNextFrame = gpCtrl->pNextFrame;

    AnimGetQtn(&q1, pFrame, node, gpAnim);
    AnimGetQtn(&q2, pNextFrame, node, gpAnim);
    Qtn_Slerp(&rot, &q1, &q2, gpCtrl->tween);

    if (gpMod) {
        Qtn_Mult(&rot, &gpMod->aQtn[node], &rot);
    }

    Qtn_Mult(&gpOutput->aQtn[node], &gpOutput->aQtn[parent], &rot);

    skelPos.x = gpSkel->aNode[node].pos.x - gpSkel->aNode[parent].pos.x;
    skelPos.y = gpSkel->aNode[node].pos.y - gpSkel->aNode[parent].pos.y;
    skelPos.z = gpSkel->aNode[node].pos.z - gpSkel->aNode[parent].pos.z;

    Qtn_RotPoint(&pos, &skelPos, &gpOutput->aQtn[parent]);

    gpOutput->aMat[node].Wx = pos.x + gpOutput->aMat[parent].Wx;
    gpOutput->aMat[node].Wy = pos.y + gpOutput->aMat[parent].Wy;
    gpOutput->aMat[node].Wz = pos.z + gpOutput->aMat[parent].Wz;

    if (gpSkel->aNode[node].child != -1) {
        recurseNode(gpSkel->aNode[node].child, node);
    }

    if (gpSkel->aNode[node].peer != -1) {
        recurseNode(gpSkel->aNode[node].peer, parent);
    }
}

/*
================
AnimOutputSimpleFrame

Finds only the frames for a time, and no pose.
BUG: gpSkel and gpAnim aren't set here, so they are those of the animation before
================
*/
void AnimOutputSimpleFrame(sAnimOutput *pOutput, sAnimCtrl *pCtrl, s32 time)
{
    float frame;
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;

    gCycles = GetCPUTicks();

    if (time < 0) {
        if (!pCtrl->loop) {
            time = pCtrl->numFrames + time % pCtrl->numFrames;
        } else {
            time = 0;
        }
    }

    pOutput->colourMod = 0xFFFFFFFF;

    if (!(pCtrl->pAnim->flags & ANIM_HIERARCHICAL)) {
        AnimOutputSimpleFrameNonHier(pOutput, pCtrl, time);
        return;
    }

    pOutput->timeStamp = time;
    pOutput->numNodes = gpSkel->numNodes;

    frame = time - pCtrl->startTime;
    frame /= pCtrl->frameLen;

    pCtrl->currFrame = (s32) frame;
    pCtrl->tween = frame - pCtrl->currFrame;

    pCtrl->nextFrame = pCtrl->currFrame + 1;

    if (!pCtrl->loop) {
        pCtrl->currFrame %= gpAnim->numFrames;
        pCtrl->nextFrame %= gpAnim->numFrames;
    } else {
        if (pCtrl->currFrame >= gpAnim->numFrames) {
            pCtrl->currFrame = gpAnim->numFrames - 2;
            pCtrl->tween = 0.0f;
        }
        if (pCtrl->nextFrame >= gpAnim->numFrames) {
            pCtrl->nextFrame = gpAnim->numFrames - 1;
        }
    }

    pFrame = pCtrl->pAnim->pFrames[pCtrl->currFrame];
    pNextFrame = pCtrl->pAnim->pFrames[pCtrl->nextFrame];

    pCtrl->pCurrFrame = pFrame;
    pCtrl->pNextFrame = pNextFrame;
}

/*
================
AnimInitBlend

Prepares two animations to follow each other. delta is the number of frames between them, or less than 0 if they overlap
================
*/
void AnimInitBlend(sAnimCtrl *pCtrl1, sAnimCtrl *pCtrl2, s32 delta)
{
    pCtrl1->delta = delta;
    pCtrl2->delta = delta;

    pCtrl1->endTime = pCtrl1->startTime + (int) ((pCtrl1->pAnim->numFrames - 1) * pCtrl1->frameLen);

    pCtrl2->startTime = pCtrl1->endTime + (int) ((delta + 1) * pCtrl1->frameLen);

    pCtrl2->endTime = pCtrl2->startTime + (int) ((pCtrl2->pAnim->numFrames - 1) * pCtrl2->frameLen);
}

/*
================
AnimOutputBlend

Finds the pose at a time from two animations that follow each other
================
*/
void AnimOutputBlend(sAnimOutput *pOutput, sAnimCtrl *pCtrl1, sAnimCtrl *pCtrl2, s32 time, sVec3 *pPos, sMat33 *pRotn,
        sAnimMod *pMod)
{
    float frame;
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    sAnimRot *pRot;    // unused in the original as well
    sQtn q1;
    sQtn q2;
    sQtn q3;
    sQtn q4;
    sVec3 pos1;
    sVec3 pos2;
    s32 lp;
    float alpha;
    float beta;
    int blend;
    sQtn orient_q;
    sQtn temp_q;
    sVec3 temppos;
    sVec3 rootdelta;
    sMat33 mtmp;

    gpOutput = pOutput;
    gpSkel = pCtrl1->pSkel;
    gpMod = pMod;

    pOutput->timeStamp = time;
    pOutput->numNodes = gpSkel->numNodes;

    Qtn_FromMat(&orient_q, pRotn);

    blend = 0;

    if (pCtrl1->delta >= 0) {
        if (time > pCtrl1->endTime && time < pCtrl2->startTime) {
            blend = 1;
        }
    } else {
        if (time > pCtrl2->startTime && pCtrl2->startTime - (int) (pCtrl1->delta * pCtrl1->frameLen) > time) {
            blend = 1;
        }
    }

    if (blend == 0) {
        sAnimCtrl *pCtrl;

        if (time > pCtrl2->startTime) {
            pCtrl = pCtrl2;
        } else {
            pCtrl = pCtrl1;
        }
        gpCtrl = pCtrl;
        gpAnim = pCtrl->pAnim;

        frame = time - pCtrl->startTime;
        frame /= pCtrl->frameLen;

        pCtrl->currFrame = (s32) frame;
        pCtrl->tween = frame - pCtrl->currFrame;

        pCtrl->nextFrame = pCtrl->currFrame + 1;

        pCtrl->currFrame %= gpAnim->numFrames;
        pCtrl->nextFrame %= gpAnim->numFrames;

        pFrame = pCtrl->pAnim->pFrames[pCtrl->currFrame];
        pNextFrame = pCtrl->pAnim->pFrames[pCtrl->nextFrame];

        pCtrl->pCurrFrame = pFrame;
        pCtrl->pNextFrame = pNextFrame;

        pRot = pFrame->pRot;

        AnimGetQtn(&q1, pFrame, 0, gpAnim);
        AnimGetQtn(&q2, pNextFrame, 0, gpAnim);
        Qtn_Slerp(&temp_q, &q1, &q2, pCtrl->tween);

        if (pMod) {
            Qtn_Mult(&temp_q, pMod->aQtn, &temp_q);
        }

        beta = pCtrl->tween;
        alpha = 1.0f - beta;

        temppos.x = alpha * pFrame->pPos->x + beta * pNextFrame->pPos->x;
        temppos.y = alpha * pFrame->pPos->y + beta * pNextFrame->pPos->y;
        temppos.z = alpha * pFrame->pPos->z + beta * pNextFrame->pPos->z;

        Qtn_Mult(pOutput->aQtn, &orient_q, &temp_q);

        Vec3_Sub(&rootdelta, &temppos, pCtrl->pFrame->pPos);

        Qtn_RotPoint((sVec3 *) &pOutput->aMat[0].Wx, &rootdelta, &orient_q);

        pOutput->aMat[0].Wx += pCtrl->pFrame->pPos->x + pPos->x;
        pOutput->aMat[0].Wy += pCtrl->pFrame->pPos->y + pPos->y;
        pOutput->aMat[0].Wz += pCtrl->pFrame->pPos->z + pPos->z;

        if (gpSkel->aNode[0].child == -1) {
            return;
        }
        recurseNode(gpSkel->aNode[0].child, 0);

        for (lp = 0; lp < pOutput->numNodes; lp++) {
            Qtn_ToMat(&mtmp, &pOutput->aQtn[lp]);
            Mat44_SetFromMat33(&pOutput->aMat[lp], &mtmp);
        }
        return;
    }

    gpCtrl = pCtrl1;
    gpAnim = pCtrl1->pAnim;

    if (pCtrl1->delta >= 0) {
        pCtrl1->currFrame = pCtrl1->pAnim->numFrames - 1;
        pCtrl2->currFrame = 0;

        pCtrl1->tween = (float) (time - pCtrl1->endTime) / (pCtrl2->startTime - pCtrl1->endTime);

        pFrame = pCtrl1->pAnim->pFrames[pCtrl1->currFrame];
        pNextFrame = pCtrl2->pFrame;

        pCtrl1->pCurrFrame = pFrame;
        pCtrl1->pNextFrame = pNextFrame;

        pRot = pFrame->pRot;

        AnimGetQtn(&q1, pFrame, 0, pCtrl1->pAnim);
        AnimGetQtn(&q2, pNextFrame, 0, pCtrl1->pAnim);
        Qtn_Slerp(&temp_q, &q1, &q2, pCtrl1->tween);

        if (pMod) {
            Qtn_Mult(&temp_q, pMod->aQtn, &temp_q);
        }

        beta = pCtrl1->tween;
        alpha = 1.0f - beta;

        temppos.x = alpha * pFrame->pPos->x + beta * pNextFrame->pPos->x;
        temppos.y = alpha * pFrame->pPos->y + beta * pNextFrame->pPos->y;
        temppos.z = alpha * pFrame->pPos->z + beta * pNextFrame->pPos->z;

        Qtn_Mult(pOutput->aQtn, &orient_q, &temp_q);

        Vec3_Sub(&rootdelta, &temppos, pCtrl1->pFrame->pPos);

        Qtn_RotPoint((sVec3 *) &pOutput->aMat[0].Wx, &rootdelta, &orient_q);

        pOutput->aMat[0].Wx += pCtrl1->pFrame->pPos->x + pPos->x;
        pOutput->aMat[0].Wy += pCtrl1->pFrame->pPos->y + pPos->y;
        pOutput->aMat[0].Wz += pCtrl1->pFrame->pPos->z + pPos->z;

        if (gpSkel->aNode[0].child == -1) {
            return;
        }
        recurseNode(gpSkel->aNode[0].child, 0);

        for (lp = 0; lp < pOutput->numNodes; lp++) {
            Qtn_ToMat(&mtmp, &pOutput->aQtn[lp]);
            Mat44_SetFromMat33(&pOutput->aMat[lp], &mtmp);
        }
        return;
    }

    gpOutput = pOutput;

    gpCtrl = pCtrl1;
    gpSkel = pCtrl1->pSkel;
    gpAnim = pCtrl1->pAnim;
    gpCtrl2 = pCtrl2;
    gpAnim2 = pCtrl2->pAnim;

    frame = time - pCtrl1->startTime;
    frame /= pCtrl1->frameLen;

    pCtrl1->currFrame = (s32) frame;
    pCtrl1->tween = frame - pCtrl1->currFrame;

    pCtrl1->nextFrame = pCtrl1->currFrame + 1;

    if (!pCtrl1->loop) {
        pCtrl1->currFrame %= gpAnim->numFrames;
        pCtrl1->nextFrame %= gpAnim->numFrames;
    } else {
        if (pCtrl1->currFrame >= gpAnim->numFrames) {
            pCtrl1->currFrame = gpAnim->numFrames - 2;
            pCtrl1->tween = 0.0f;
        }
        if (pCtrl1->nextFrame >= gpAnim->numFrames) {
            pCtrl1->nextFrame = gpAnim->numFrames - 1;
        }
    }

    frame = time - pCtrl2->startTime;
    frame /= pCtrl2->frameLen;

    pCtrl2->currFrame = (s32) frame;
    pCtrl2->tween = frame - pCtrl2->currFrame;

    pCtrl2->nextFrame = pCtrl2->currFrame + 1;

    pCtrl2->currFrame %= gpAnim2->numFrames;
    pCtrl2->nextFrame %= gpAnim2->numFrames;

    pFrame = pCtrl1->pAnim->pFrames[pCtrl1->currFrame];
    pNextFrame = pCtrl1->pAnim->pFrames[pCtrl1->nextFrame];

    pCtrl1->pCurrFrame = pFrame;
    pCtrl1->pNextFrame = pNextFrame;

    pRot = pFrame->pRot;

    AnimGetQtn(&q1, pFrame, 0, pCtrl1->pAnim);
    AnimGetQtn(&q2, pNextFrame, 0, pCtrl1->pAnim);
    Qtn_Slerp(&temp_q, &q1, &q2, pCtrl1->tween);

    beta = pCtrl1->tween;
    alpha = 1.0f - beta;

    temppos.x = alpha * pFrame->pPos->x + beta * pNextFrame->pPos->x;
    temppos.y = alpha * pFrame->pPos->y + beta * pNextFrame->pPos->y;
    temppos.z = alpha * pFrame->pPos->z + beta * pNextFrame->pPos->z;

    Qtn_Mult(&q3, &orient_q, &temp_q);

    Vec3_Sub(&rootdelta, &temppos, pCtrl1->pFrame->pPos);

    Qtn_RotPoint(&pos1, &rootdelta, &orient_q);

    pos1.x += pCtrl1->pFrame->pPos->x + pPos->x;
    pos1.y += pCtrl1->pFrame->pPos->y + pPos->y;
    pos1.z += pCtrl1->pFrame->pPos->z + pPos->z;

    pFrame = pCtrl2->pAnim->pFrames[pCtrl2->currFrame];
    pNextFrame = pCtrl2->pAnim->pFrames[pCtrl2->nextFrame];

    pCtrl2->pCurrFrame = pFrame;
    pCtrl2->pNextFrame = pNextFrame;

    pRot = pFrame->pRot;

    AnimGetQtn(&q1, pFrame, 0, pCtrl2->pAnim);
    AnimGetQtn(&q2, pNextFrame, 0, pCtrl2->pAnim);
    Qtn_Slerp(&temp_q, &q1, &q2, pCtrl2->tween);

    beta = pCtrl2->tween;
    alpha = 1.0f - beta;

    temppos.x = alpha * pFrame->pPos->x + beta * pNextFrame->pPos->x;
    temppos.y = alpha * pFrame->pPos->y + beta * pNextFrame->pPos->y;
    temppos.z = alpha * pFrame->pPos->z + beta * pNextFrame->pPos->z;

    Qtn_Mult(&q4, &orient_q, &temp_q);

    Vec3_Sub(&rootdelta, &temppos, pCtrl2->pFrame->pPos);

    Qtn_RotPoint(&pos2, &rootdelta, &orient_q);

    pos2.x += pCtrl2->pFrame->pPos->x + pPos->x;
    pos2.y += pCtrl2->pFrame->pPos->y + pPos->y;
    pos2.z += pCtrl2->pFrame->pPos->z + pPos->z;

    gTween = (time - pCtrl2->startTime) / (pCtrl1->endTime - pCtrl2->startTime + pCtrl1->frameLen);

    Qtn_Slerp(pOutput->aQtn, &q3, &q4, gTween);

    beta = gTween;
    alpha = 1.0f - beta;

    pOutput->aMat[0].Wx = alpha * pos1.x + beta * pos2.x;
    pOutput->aMat[0].Wy = alpha * pos1.y + beta * pos2.y;
    pOutput->aMat[0].Wz = alpha * pos1.z + beta * pos2.z;

    if (gpSkel->aNode[0].child == -1) {
        return;
    }
    blendRecurseNode(gpSkel->aNode[0].child, 0);

    for (lp = 0; lp < pOutput->numNodes; lp++) {
        Qtn_ToMat(&mtmp, &pOutput->aQtn[lp]);
        Mat44_SetFromMat33(&pOutput->aMat[lp], &mtmp);
    }
}

/*
================
blendRecurseNode

recurseNode for the time in which two animations overlap
================
*/
static void blendRecurseNode(s32 node, s32 parent)
{
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    sAnimRot *pRot;    // unused in the original as well
    sQtn q1;
    sQtn q2;
    sQtn q3;
    sQtn q4;
    sQtn rot;
    sVec3 skelPos;
    sVec3 pos;

    pFrame = gpCtrl->pCurrFrame;
    pRot = pFrame->pRot;
    pNextFrame = gpCtrl->pNextFrame;

    AnimGetQtn(&q1, pFrame, node, gpAnim);
    AnimGetQtn(&q2, pNextFrame, node, gpAnim);
    Qtn_Slerp(&q3, &q1, &q2, gpCtrl->tween);

    pFrame = gpCtrl2->pCurrFrame;
    pRot = pFrame->pRot;
    pNextFrame = gpCtrl2->pNextFrame;

    // BUG: gpAnim2 is meant. It matters when only one of the two animations is compressed
    AnimGetQtn(&q1, pFrame, node, gpAnim);
    AnimGetQtn(&q2, pNextFrame, node, gpAnim);
    Qtn_Slerp(&q4, &q1, &q2, gpCtrl2->tween);

    Qtn_Slerp(&rot, &q3, &q4, gTween);

    if (gpMod) {
        Qtn_Mult(&rot, &gpMod->aQtn[node], &rot);
    }

    Qtn_Mult(&gpOutput->aQtn[node], &gpOutput->aQtn[parent], &rot);

    skelPos.x = gpSkel->aNode[node].pos.x - gpSkel->aNode[parent].pos.x;
    skelPos.y = gpSkel->aNode[node].pos.y - gpSkel->aNode[parent].pos.y;
    skelPos.z = gpSkel->aNode[node].pos.z - gpSkel->aNode[parent].pos.z;

    Qtn_RotPoint(&pos, &skelPos, &gpOutput->aQtn[parent]);

    gpOutput->aMat[node].Wx = pos.x + gpOutput->aMat[parent].Wx;
    gpOutput->aMat[node].Wy = pos.y + gpOutput->aMat[parent].Wy;
    gpOutput->aMat[node].Wz = pos.z + gpOutput->aMat[parent].Wz;

    if (gpSkel->aNode[node].child != -1) {
        blendRecurseNode(gpSkel->aNode[node].child, node);
    }

    if (gpSkel->aNode[node].peer != -1) {
        blendRecurseNode(gpSkel->aNode[node].peer, parent);
    }
}

/*
================
AnimOutputMix

Finds the pose from two animations at once. mix is the share of the second one
================
*/
void AnimOutputMix(sAnimOutput *pOutput, sAnimCtrl *pCtrl1, sAnimCtrl *pCtrl2, s32 time1, s32 time2, float mix, sVec3 *pPos,
        sMat33 *pRotn, sAnimMod *pMod)
{
    float frame;
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    sAnimRot *pRot;    // unused in the original as well
    sQtn q1;
    sQtn q2;
    sQtn q3;
    sQtn q4;
    sVec3 pos1;
    sVec3 pos2;
    s32 lp;
    float alpha;
    float beta;
    sQtn orient_q;
    sQtn temp_q;
    sVec3 temppos;
    sVec3 rootdelta;
    sMat33 mtmp;

    gpOutput = pOutput;
    gpSkel = pCtrl1->pSkel;
    gpCtrl = pCtrl1;
    gpAnim = pCtrl1->pAnim;
    gpCtrl2 = pCtrl2;
    gpAnim2 = pCtrl2->pAnim;
    gpMod = pMod;

    pOutput->timeStamp = time1;
    pOutput->numNodes = gpSkel->numNodes;

    Qtn_FromMat(&orient_q, pRotn);

    frame = time1 - pCtrl1->startTime;
    frame /= pCtrl1->frameLen;

    pCtrl1->currFrame = (s32) frame;
    pCtrl1->tween = frame - pCtrl1->currFrame;

    pCtrl1->nextFrame = pCtrl1->currFrame + 1;

    pCtrl1->currFrame %= gpAnim->numFrames;
    pCtrl1->nextFrame %= gpAnim->numFrames;

    frame = time2 - pCtrl2->startTime;
    frame /= pCtrl2->frameLen;

    pCtrl2->currFrame = (s32) frame;
    pCtrl2->tween = frame - pCtrl2->currFrame;

    pCtrl2->nextFrame = pCtrl2->currFrame + 1;

    pCtrl2->currFrame %= gpAnim2->numFrames;
    pCtrl2->nextFrame %= gpAnim2->numFrames;

    pFrame = pCtrl1->pAnim->pFrames[pCtrl1->currFrame];
    pNextFrame = pCtrl1->pAnim->pFrames[pCtrl1->nextFrame];

    pCtrl1->pCurrFrame = pFrame;
    pCtrl1->pNextFrame = pNextFrame;

    pRot = pFrame->pRot;

    AnimGetQtn(&q1, pFrame, 0, gpAnim);
    AnimGetQtn(&q2, pNextFrame, 0, gpAnim);
    Qtn_Slerp(&temp_q, &q1, &q2, pCtrl1->tween);

    beta = pCtrl1->tween;
    alpha = 1.0f - beta;

    temppos.x = alpha * pFrame->pPos->x + beta * pNextFrame->pPos->x;
    temppos.y = alpha * pFrame->pPos->y + beta * pNextFrame->pPos->y;
    temppos.z = alpha * pFrame->pPos->z + beta * pNextFrame->pPos->z;

    Qtn_Mult(&q3, &orient_q, &temp_q);

    Vec3_Sub(&rootdelta, &temppos, pCtrl1->pFrame->pPos);

    Qtn_RotPoint(&pos1, &rootdelta, &orient_q);

    pos1.x += pCtrl1->pFrame->pPos->x + pPos->x;
    pos1.y += pCtrl1->pFrame->pPos->y + pPos->y;
    pos1.z += pCtrl1->pFrame->pPos->z + pPos->z;

    pFrame = pCtrl2->pAnim->pFrames[pCtrl2->currFrame];
    pNextFrame = pCtrl2->pAnim->pFrames[pCtrl2->nextFrame];

    pCtrl2->pCurrFrame = pFrame;
    pCtrl2->pNextFrame = pNextFrame;

    pRot = pFrame->pRot;

    // BUG: gpAnim2 is meant. It matters when only one of the two animations is compressed
    AnimGetQtn(&q1, pFrame, 0, gpAnim);
    AnimGetQtn(&q2, pNextFrame, 0, gpAnim);
    Qtn_Slerp(&temp_q, &q1, &q2, pCtrl2->tween);

    beta = pCtrl2->tween;
    alpha = 1.0f - beta;

    temppos.x = alpha * pFrame->pPos->x + beta * pNextFrame->pPos->x;
    temppos.y = alpha * pFrame->pPos->y + beta * pNextFrame->pPos->y;
    temppos.z = alpha * pFrame->pPos->z + beta * pNextFrame->pPos->z;

    Qtn_Mult(&q4, &orient_q, &temp_q);

    Vec3_Sub(&rootdelta, &temppos, pCtrl2->pFrame->pPos);

    Qtn_RotPoint(&pos2, &rootdelta, &orient_q);

    pos2.x += pCtrl2->pFrame->pPos->x + pPos->x;
    pos2.y += pCtrl2->pFrame->pPos->y + pPos->y;
    pos2.z += pCtrl2->pFrame->pPos->z + pPos->z;

    gTween = mix;

    Qtn_Slerp(pOutput->aQtn, &q3, &q4, gTween);

    if (pMod) {
        Qtn_Mult(pOutput->aQtn, pMod->aQtn, pOutput->aQtn);
    }

    beta = gTween;
    alpha = 1.0f - beta;

    pOutput->aMat[0].Wx = alpha * pos1.x + beta * pos2.x;
    pOutput->aMat[0].Wy = alpha * pos1.y + beta * pos2.y;
    pOutput->aMat[0].Wz = alpha * pos1.z + beta * pos2.z;

    if (gpSkel->aNode[0].child == -1) {
        return;
    }
    mixRecurseNode(gpSkel->aNode[0].child, 0);

    for (lp = 0; lp < pOutput->numNodes; lp++) {
        Qtn_ToMat(&mtmp, &pOutput->aQtn[lp]);
        Mat44_SetFromMat33(&pOutput->aMat[lp], &mtmp);
    }
}

/*
================
mixRecurseNode

recurseNode for AnimOutputMix
================
*/
static void mixRecurseNode(s32 node, s32 parent)
{
    sAnimFrame *pFrame;
    sAnimFrame *pNextFrame;
    sAnimRot *pRot;    // unused in the original as well
    sQtn q1;
    sQtn q2;
    sQtn q3;
    sQtn q4;
    sQtn rot;
    sVec3 skelPos;
    sVec3 pos;

    pFrame = gpCtrl->pCurrFrame;
    pRot = pFrame->pRot;
    pNextFrame = gpCtrl->pNextFrame;

    AnimGetQtn(&q1, pFrame, node, gpCtrl->pAnim);
    AnimGetQtn(&q2, pNextFrame, node, gpCtrl->pAnim);
    Qtn_Slerp(&q3, &q1, &q2, gpCtrl->tween);

    pFrame = gpCtrl2->pCurrFrame;
    pRot = pFrame->pRot;
    pNextFrame = gpCtrl2->pNextFrame;

    AnimGetQtn(&q1, pFrame, node, gpCtrl2->pAnim);
    AnimGetQtn(&q2, pNextFrame, node, gpCtrl2->pAnim);
    Qtn_Slerp(&q4, &q1, &q2, gpCtrl2->tween);

    Qtn_Slerp(&rot, &q3, &q4, gTween);

    if (gpMod) {
        Qtn_Mult(&rot, &gpMod->aQtn[node], &rot);
    }

    Qtn_Mult(&gpOutput->aQtn[node], &gpOutput->aQtn[parent], &rot);

    skelPos.x = gpSkel->aNode[node].pos.x - gpSkel->aNode[parent].pos.x;
    skelPos.y = gpSkel->aNode[node].pos.y - gpSkel->aNode[parent].pos.y;
    skelPos.z = gpSkel->aNode[node].pos.z - gpSkel->aNode[parent].pos.z;

    Qtn_RotPoint(&pos, &skelPos, &gpOutput->aQtn[parent]);

    gpOutput->aMat[node].Wx = pos.x + gpOutput->aMat[parent].Wx;
    gpOutput->aMat[node].Wy = pos.y + gpOutput->aMat[parent].Wy;
    gpOutput->aMat[node].Wz = pos.z + gpOutput->aMat[parent].Wz;

    if (gpSkel->aNode[node].child != -1) {
        blendRecurseNode(gpSkel->aNode[node].child, node);
    }

    if (gpSkel->aNode[node].peer != -1) {
        blendRecurseNode(gpSkel->aNode[node].peer, parent);
    }
}

/*
================
AnimMoveToOrigin

Moves all frames of an animation, so that the first begins at 0 in x and z
================
*/
void AnimMoveToOrigin(sAnim *pAnim)
{
    sAnimCtrl ctrl;
    sVec3 posAdjust;
    sAnimFrame *pFrame;
    s32 lp;

    AnimConstruct(&ctrl, pAnim, NULL);

    pFrame = ctrl.pFrame;

    Vec3_Copy(&posAdjust, pFrame->pPos);
    Vec3_Scale(&posAdjust, -1.0f);
    posAdjust.y = 0.0f;

    for (lp = 0; lp < pAnim->numFrames; lp++) {
        pFrame = pAnim->pFrames[lp];

        Vec3_AddEq(pFrame->pPos, &posAdjust);
    }
}

/*
================
AnimGetNumFrames

How many frames an animation has
================
*/
s32 AnimGetNumFrames(sAnimCtrl *pAnimCtrl)
{
    return pAnimCtrl->numFrames;
}

/*
================
AnimGetCurrentFrame

The frame that is shown now
================
*/
s32 AnimGetCurrentFrame(sAnimCtrl *pAnimCtrl)
{
    return pAnimCtrl->currFrame;
}

/*
================
AnimSetLoop

Sets whether an animation repeats (0) or stops at its end
================
*/
void AnimSetLoop(sAnimCtrl *pAnimCtrl, u32 looptype)
{
    pAnimCtrl->loop = looptype;
}
