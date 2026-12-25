// memfrag.c -- pools of small memory blocks of one size, cut from blocks of the heap

#include "common.h"

static sMemFragBlock *MemFragBlockCreate(sMemFragPool *pPool);
static void MemFragBlockDelete(sMemFragPool *pPool, sMemFragBlock *pBlock);

/*
================
MemFragPoolCreate

Makes a pool for pieces of fragSize bytes. With bit 0 of flags one block is there from the start and stays
================
*/
bool MemFragPoolCreate(sMemFragPool **ppPool, u32 fragsPerBlock, u32 maxFrags, u32 fragSize, u32 flags)
{
    sMemFragPool *pPool;

    fragSize = (fragSize + 15) & 0xFFFFFFF0;

    if (!MemBlockAllocLo((memHandle *) ppPool, sizeof(sMemFragPool))) {
        return false;
    }

    pPool = *ppPool;

    pPool->flags = flags;
    pPool->maxFrags = maxFrags;
    pPool->fragSize = fragSize;
    pPool->fragsUsed = 0;
    pPool->fragsPerBlock = fragsPerBlock;
    pPool->pFirstBlock = NULL;

    if (flags & 1) {
        if (!MemFragBlockCreate(pPool)) {
            return false;
        }
    }

    return true;
}

/*
================
MemFragPoolDelete

Frees a pool with all its blocks
================
*/
void MemFragPoolDelete(sMemFragPool **ppPool)
{
    sMemFragPool *pPool;

    pPool = *ppPool;

    while (pPool->pFirstBlock) {
        MemFragBlockDelete(pPool, pPool->pFirstBlock);
    }

    MemBlockFree((memHandle *) ppPool);
}

/*
================
MemFragBlockCreate

Adds a block to a pool
================
*/
static sMemFragBlock *MemFragBlockCreate(sMemFragPool *pPool)
{
    sMemFragBlock *pBlock = NULL;

    // BUG: nothing counts fragsUsed of the pool, so maxFrags is no limit
    if (pPool->maxFrags && pPool->fragsUsed >= pPool->maxFrags) {
        return NULL;
    }

    if (!MemBlockAllocLo((memHandle *) &pBlock, pPool->fragsPerBlock * pPool->fragSize + sizeof(sMemFragBlock))) {
        return NULL;
    }

    pBlock->fragsUsed = 0;
    pBlock->insertPoint = 0;
    pBlock->pFreeFrag = NULL;
    pBlock->pNextBlock = pPool->pFirstBlock;

    pPool->pFirstBlock = pBlock;

    return pBlock;
}

/*
================
MemFragBlockDelete

Frees a block of a pool
================
*/
static void MemFragBlockDelete(sMemFragPool *pPool, sMemFragBlock *pBlock)
{
    sMemFragBlock **ppBlock;

    ppBlock = &pPool->pFirstBlock;

    while (*ppBlock) {
        if (*ppBlock == pBlock) {
            *ppBlock = pBlock->pNextBlock;
            break;
        }

        ppBlock = &(*ppBlock)->pNextBlock;
    }

    MemBlockFree((memHandle *) &pBlock);
}

/*
================
MemFragCreate

Gets a piece: one that was freed, the next of a block, or the first of a new block
================
*/
memFragHandle MemFragCreate(sMemFragPool *pPool)
{
    sMemFragBlock *pBlock;

    pBlock = pPool->pFirstBlock;

    while (pBlock) {
        if (!pBlock->pFreeFrag) {
            if (pBlock->fragsUsed < pPool->fragsPerBlock) {
                sMemFragFree *pFrag = (sMemFragFree *) ((int) pBlock + sizeof(sMemFragBlock) + pBlock->insertPoint * pPool->fragSize);

                pBlock->fragsUsed++;
                pBlock->insertPoint++;

                return pFrag;
            }
        } else {
            sMemFragFree *pFrag = pBlock->pFreeFrag;

            pBlock->pFreeFrag = pBlock->pFreeFrag->pNextFrag;

            pBlock->fragsUsed++;

            return pFrag;
        }

        pBlock = pBlock->pNextBlock;
    }

    pBlock = MemFragBlockCreate(pPool);

    if (pBlock) {
        sMemFragFree *pFrag = (sMemFragFree *) ((int) pBlock + sizeof(sMemFragBlock));

        pBlock->fragsUsed++;
        pBlock->insertPoint++;

        return pFrag;
    }

    return NULL;
}

/*
================
MemFragDelete

Frees a piece, and its block if it was the last one there
================
*/
void MemFragDelete(sMemFragPool *pPool, memFragHandle fragHandle)
{
    sMemFragFree *pFrag;

    pFrag = fragHandle;

    {
        u32 fragAddress;
        u32 blockSize;
        sMemFragBlock *pBlock;

        fragAddress = (u32) pFrag;

        blockSize = pPool->fragsPerBlock * pPool->fragSize + sizeof(sMemFragBlock);

        pBlock = pPool->pFirstBlock;

        while (pBlock) {
            if (fragAddress >= (u32) pBlock && (u32) pBlock + blockSize > fragAddress) {
                pBlock->fragsUsed--;

                if (pBlock->fragsUsed) {
                    pFrag->pNextFrag = pBlock->pFreeFrag;
                    pBlock->pFreeFrag = pFrag;
                } else {
                    // the last one of the block is free: keep the block only if the pool must have one
                    if (!(pPool->flags & 1) || pPool->pFirstBlock->pNextBlock) {
                        MemFragBlockDelete(pPool, pBlock);
                    } else {
                        pBlock->pFreeFrag = NULL;
                        pBlock->insertPoint = 0;
                    }
                }
                break;
            }

            pBlock = pBlock->pNextBlock;
        }
    }
}

/*
================
MemFragDEBUGValidate

Walks through the lists. The checks are gone
================
*/
void MemFragDEBUGValidate(sMemFragPool *pPool)
{
    sMemFragBlock *pBlock;

    pBlock = pPool->pFirstBlock;

    while (pBlock) {
        sMemFragFree *pFreeFrag;

        pFreeFrag = pBlock->pFreeFrag;

        while (pFreeFrag) {
            pFreeFrag = pFreeFrag->pNextFrag;
        }

        pBlock = pBlock->pNextBlock;
    }
}
