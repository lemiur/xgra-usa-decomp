// xai.h -- the AI's nodes on the track, and which bikes the physics move

#ifndef XAI_H
#define XAI_H

/*
================
XAINodeGetDistanceToEnd

our name
================
*/
static inline f32 XAINodeGetDistanceToEnd(sAINode *pNode)
{
    return pNode->EddieDistanceToEnd;
}

/*
================
XAINodeGetNumLinks

our name
================
*/
static inline u32 XAINodeGetNumLinks(sAINode *pNode)
{
    return pNode->EddieNumberOfLinks;
}

/*
================
XAINodeDropLastLink

our name
================
*/
static inline void XAINodeDropLastLink(sAINode *pNode)
{
    pNode->EddieNumberOfLinks--;
}

/*
================
XAINodeGetFlags

our name
================
*/
static inline u32 XAINodeGetFlags(sAINode *pNode)
{
    return pNode->EddieFlags;
}

/*
================
XAINodeSetFlags

our name
================
*/
static inline void XAINodeSetFlags(sAINode *pNode, u32 flags)
{
    pNode->EddieFlags |= flags;
}

/*
================
XAINodeGetLink

our name
================
*/
static inline sAINode *XAINodeGetLink(sAINode *pNode, u32 num)
{
    return pNode->pEddieLinkList[num];
}

/*
================
XAINodeSetLink

our name
================
*/
static inline void XAINodeSetLink(sAINode *pNode, u32 num, sAINode *pLink)
{
    pNode->pEddieLinkList[num] = pLink;
}

/*
================
XAINodeGetSplineList

The node's splines stand behind its links, with a NULL at the end. Our name
================
*/
static inline sSpline **XAINodeGetSplineList(sAINode *pNode)
{
    return (sSpline **) &pNode->pEddieLinkList[XAINodeGetNumLinks(pNode)];
}

/*
================
XAINodeGetPos

our name
================
*/
static inline sVec3 *XAINodeGetPos(sAINode *pNode)
{
    return &pNode->EddiePos;
}

/*
================
XAINodeGetFlaggedNode

The first node that has one of the flags, or NULL
================
*/
static inline sAINode *XAINodeGetFlaggedNode(int flags)
{
    sAINode *pAINodeFound = NULL;
    sAINodes *pAINodes;
    int i;

    pAINodes = gAIVar.pAINodes;

    for (i = 0; i < pAINodes->numberOfNodes; i++) {
        sAINode *pAINode;

        pAINode = pAINodes->pAINodeList[i];

        if (XAINodeGetFlags(pAINode) & flags) {
            pAINodeFound = pAINode;
            break;
        }
    }

    return pAINodeFound;
}

/*
================
XAIBikeIsDead

our name
================
*/
static inline bool XAIBikeIsDead(sCycle *pCycle)
{
    if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].bikeFlags == BIKE_FLAG_DEAD) {
        return true;
    }
    return pCycle->status.alive == CYCLE_DEAD;
}

/*
================
XAIBikeUsesPhysics

Players always do, and in a replay the recorded bit says it. The AI's bikes that follow their spline are noted in bikePhysicsBitfield. Our name
================
*/
static inline bool XAIBikeUsesPhysics(sCycle *pCycle)
{
    if (pCycle->cycleNo < gPlayerVar.numHumanPlayers) {
        return true;
    }

    if (gGameVar.bIsReplay) {
        if (*gReplayVar.pBikeBitCurr >> pCycle->cycleNo & 1) {
            return false;
        } else {
            return true;
        }
    }

    if (gAIVar.raceAIBikeDetails[pCycle->cycleNo].bikeFlags & BIKE_FLAG_PHYSICS) {
        gAIVar.bikePhysicsBitfield &= ~(1 << pCycle->cycleNo);
        return true;
    } else {
        gAIVar.bikePhysicsBitfield |= 1 << pCycle->cycleNo;
        return false;
    }
}

#endif
