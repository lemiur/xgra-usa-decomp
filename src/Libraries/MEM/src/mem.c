// mem.c -- the memory manager: contexts with a heap each, and allocation from either end

#include "common.h"

static bool MemOutOfMemory(void);

s32 overflowReport = 0;

/*
================
MemEnterCriticalSection

Nothing guards the heap in this version
================
*/
inline void MemEnterCriticalSection(void)
{
}

/*
================
MemLeaveCriticalSection

The same
================
*/
inline void MemLeaveCriticalSection(void)
{
}

/*
================
MemInitCriticalSection

The same
================
*/
inline void MemInitCriticalSection(void)
{
}

/*
================
MemBlockInit

Makes the context for all the memory of the game
================
*/
void MemBlockInit(u32 addr, u32 size)
{
    sMemClass *pMemVar = &gMemVar;

    MemInitCriticalSection();

    pMemVar->pContext = MemBlockContextCreate(addr, size);
}

/*
================
MemBlockContextCreate

Makes a context in size bytes at addr, with one free block
================
*/
sMemContext *MemBlockContextCreate(u32 addr, u32 size)
{
    sMemContext *pContext;
    sMemFreeBlock *pSentinel;

    MemEnterCriticalSection();

    pContext = (sMemContext *) addr;
    pSentinel = (sMemFreeBlock *) (addr + MEM_SIZE_CONTEXT);

    // the context, and 32 bytes for the sentinel
    addr += MEM_SIZE_CONTEXT + 32;
    size -= MEM_SIZE_CONTEXT + 32;

    pContext->pPool = (void *) addr;
    pContext->size = size;
    pContext->numFree = 1;
    pContext->numUsed = 0;
    pContext->memUsed = 0;
    pContext->memFree = size;

    pContext->pHeader = pSentinel;
    pContext->pCurrent = pContext->pPool;

    // the heap is a ring: the sentinel in front of it is also its end
    pContext->pHeader->type = MEM_BLOCK_TYPE_SENTINEL;
    pContext->pHeader->pPrev = (struct _sMemBlock *) pContext->pCurrent;
    pContext->pHeader->pNext = (struct _sMemBlock *) pContext->pCurrent;
    pContext->pHeader->size = 0;
    pContext->pHeader->pPrevFree = pContext->pCurrent;
    pContext->pHeader->pNextFree = pContext->pCurrent;

    pContext->pCurrent->type = MEM_BLOCK_TYPE_FREE;
    pContext->pCurrent->pPrev = (struct _sMemBlock *) pContext->pHeader;
    pContext->pCurrent->pNext = (struct _sMemBlock *) pContext->pHeader;
    pContext->pCurrent->size = pContext->size;
    pContext->pCurrent->pPrevFree = pContext->pHeader;
    pContext->pCurrent->pNextFree = pContext->pHeader;

    pContext->pCurrent = pContext->pHeader;

    MemLeaveCriticalSection();

    return pContext;
}

/*
================
MemBlockContextDelete

Forgets a context if it is the current one
================
*/
void MemBlockContextDelete(sMemContext *pMemContext)
{
    sMemClass *pMemVar = &gMemVar;

    MemEnterCriticalSection();

    if (pMemVar->pContext == pMemContext) {
        pMemVar->pContext = NULL;
    }

    MemLeaveCriticalSection();
}

/*
================
MemBlockContextSet

Sets the context for all that follows. Returns the old one
================
*/
sMemContext *MemBlockContextSet(sMemContext *pMemContext)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pOldContext;

    MemEnterCriticalSection();

    pOldContext = MemBlockContextGet();
    pMemVar->pContext = pMemContext;

    MemLeaveCriticalSection();

    return pOldContext;
}

/*
================
MemBlockContextGet

The context that is set
================
*/
sMemContext *MemBlockContextGet(void)
{
    sMemClass *pMemVar = &gMemVar;

    return pMemVar->pContext;
}

/*
================
MemBlockAllocLo

Gets a block from the lowest free place that is large enough. False if there is none
================
*/
bool MemBlockAllocLo(memHandle *pHandle, u32 size)
{
    u32 headerSize = sizeof(sMemBlock);
    u32 wantedSize;
    memHandle handle;
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    size = (size + 15) & 0xFFFFFFF0;

    wantedSize = (size + headerSize + 15) & 0xFFFFFFF0;
    wantedSize = MAX(MEM_POOL_MIN_SIZE, wantedSize);

    {
        sMemBlock *pUsed;
        sMemFreeBlock *pFree;
        sMemFreeBlock *pFooter;

        pFree = pContext->pHeader->pNextFree;
        pFooter = pContext->pHeader;

        while (pFree->size < wantedSize) {
            pFree = pFree->pNextFree;

            if (pFree == pFooter) {
                MemLeaveCriticalSection();
                return MemOutOfMemory();
            }
        }

        if (wantedSize + MEM_POOL_MIN_SIZE > pFree->size) {
            // what would remain is too small for a block of its own
            pUsed = (sMemBlock *) pFree;

            pUsed->type = MEM_BLOCK_TYPE_USED;

            pFree->pPrevFree->pNextFree = pFree->pNextFree;
            pFree->pNextFree->pPrevFree = pFree->pPrevFree;

            pContext->pCurrent = pFree->pNextFree;

            pContext->numFree--;
        } else {
            sMemFreeBlock *pNewFree = (sMemFreeBlock *) ((int) pFree + wantedSize);

            pUsed = (sMemBlock *) pFree;

            pNewFree->pPrevFree = pFree->pPrevFree;
            pNewFree->pNextFree = pFree->pNextFree;

            pFree->pNextFree->pPrevFree = pNewFree;
            pFree->pPrevFree->pNextFree = pNewFree;

            pNewFree->pPrev = pUsed;
            pNewFree->pNext = pUsed->pNext;

            pUsed->pNext->pPrev = (struct _sMemBlock *) pNewFree;
            pUsed->pNext = (struct _sMemBlock *) pNewFree;

            pNewFree->size = pFree->size - wantedSize;
            pUsed->size = wantedSize;

            pUsed->type = MEM_BLOCK_TYPE_USED;
            pNewFree->type = MEM_BLOCK_TYPE_FREE;

            pContext->pCurrent = pNewFree;
        }

        handle = (memHandle) ((int) pUsed + headerSize);

        pContext->numUsed++;

        pContext->memUsed += pUsed->size;
        pContext->memFree -= pUsed->size;
    }

    *pHandle = handle;

    MemLeaveCriticalSection();

    return true;
}

/*
================
MemBlockAllocLoAlign

MemBlockAllocLo for an address that is a multiple of alignment. What is in front of it goes back
================
*/
bool MemBlockAllocLoAlign(memHandle *pHandle, u32 size, u32 alignment)
{
    memHandle handle;
    memHandle alignedHandle;

    MemEnterCriticalSection();

    size = (size + (alignment - 1)) & ~(alignment - 1);
    size += alignment;

    if (!MemBlockAllocLo(pHandle, size)) {
        MemLeaveCriticalSection();
        return false;
    }

    handle = *pHandle;
    alignedHandle = (memHandle) (((int) handle + (alignment - 1)) & ~(alignment - 1));

    if (alignedHandle != handle) {
        MemBlockCompress(pHandle, (int) alignedHandle - (int) handle);
    }

    MemLeaveCriticalSection();

    return true;
}

/*
================
MemBlockAllocHi

Gets a block from the end of the highest free place that is large enough
================
*/
bool MemBlockAllocHi(memHandle *pHandle, u32 size)
{
    u32 headerSize = sizeof(sMemBlock);
    u32 wantedSize;
    memHandle handle;
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    size = (size + 15) & 0xFFFFFFF0;

    wantedSize = (size + headerSize + 15) & 0xFFFFFFF0;
    wantedSize = MAX(MEM_POOL_MIN_SIZE, wantedSize);

    {
        sMemBlock *pUsed;
        sMemFreeBlock *pFree;
        sMemFreeBlock *pFooter;

        pFree = pContext->pHeader->pPrevFree;
        pFooter = pContext->pHeader;

        while (pFree->size < wantedSize) {
            pFree = pFree->pPrevFree;

            if (pFree == pFooter) {
                MemLeaveCriticalSection();
                return MemOutOfMemory();
            }
        }

        if (wantedSize + MEM_POOL_MIN_SIZE > pFree->size) {
            // what would remain is too small for a block of its own
            pUsed = (sMemBlock *) pFree;

            pUsed->type = MEM_BLOCK_TYPE_USED;

            pFree->pPrevFree->pNextFree = pFree->pNextFree;
            pFree->pNextFree->pPrevFree = pFree->pPrevFree;

            pContext->pCurrent = pFree->pNextFree;

            pContext->numFree--;
        } else {
            sMemFreeBlock *pNewFree = pFree;

            // the used block is the upper end of the free one
            pFree = (sMemFreeBlock *) ((int) pFree + pFree->size - wantedSize);
            pUsed = (sMemBlock *) pFree;

            pUsed->size = wantedSize;
            pNewFree->size -= wantedSize;

            pUsed->type = MEM_BLOCK_TYPE_USED;
            pNewFree->type = MEM_BLOCK_TYPE_FREE;

            pUsed->pNext = pNewFree->pNext;
            pUsed->pPrev = (struct _sMemBlock *) pNewFree;
            pNewFree->pNext->pPrev = pUsed;
            pNewFree->pNext = pUsed;

            pContext->pCurrent = pNewFree;
        }

        handle = (memHandle) ((int) pUsed + headerSize);

        pContext->numUsed++;

        pContext->memUsed += pUsed->size;
        pContext->memFree -= pUsed->size;
    }

    *pHandle = handle;

    MemLeaveCriticalSection();

    return true;
}

/*
================
MemBlockAllocHiAlign

The same for an address that is a multiple of alignment
================
*/
bool MemBlockAllocHiAlign(memHandle *pHandle, u32 size, u32 alignment)
{
    memHandle handle;
    memHandle alignedHandle;

    MemEnterCriticalSection();

    size = (size + (alignment - 1)) & ~(alignment - 1);
    size += alignment;

    if (!MemBlockAllocHi(pHandle, size)) {
        MemLeaveCriticalSection();
        return false;
    }

    handle = *pHandle;
    alignedHandle = (memHandle) (((int) handle + (alignment - 1)) & ~(alignment - 1));

    if (alignedHandle != handle) {
        MemBlockCompress(pHandle, (int) alignedHandle - (int) handle);
    }

    MemLeaveCriticalSection();

    return true;
}

/*
================
MemBlockFree

Frees a block, and joins it with free ones next to it
================
*/
void MemBlockFree(memHandle *pHandle)
{
    memHandle handle;
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    handle = *pHandle;

    {
        sMemBlock *pUsed;
        sMemFreeBlock *pFree;

        pUsed = (sMemBlock *) (((int) handle & 0xFFFFFFF0) - sizeof(sMemBlock));

        pContext->memUsed -= pUsed->size;
        pContext->memFree += pUsed->size;

        if (pUsed->pPrev->type == MEM_BLOCK_TYPE_FREE) {
            if (pUsed->pNext->type == MEM_BLOCK_TYPE_FREE) {
                // both neighbours are free: join all three
                sMemFreeBlock *pNext = (sMemFreeBlock *) pUsed->pNext;

                pFree = (sMemFreeBlock *) pUsed->pPrev;

                pFree->pNext = pNext->pNext;
                pNext->pNext->pPrev = (struct _sMemBlock *) pFree;

                pFree->pNextFree = pNext->pNextFree;
                pNext->pNextFree->pPrevFree = pFree;

                pFree->size = pFree->size + pUsed->size + pNext->size;

                pContext->numFree--;

                pContext->pCurrent = pFree;
            } else {
                sMemBlock *pNext = pUsed->pNext;

                pFree = (sMemFreeBlock *) pUsed->pPrev;

                pFree->pNext = pNext;
                pNext->pPrev = (struct _sMemBlock *) pFree;

                pFree->size += pUsed->size;
            }
        } else {
            if (pUsed->pNext->type == MEM_BLOCK_TYPE_FREE) {
                sMemFreeBlock *pNext = (sMemFreeBlock *) pUsed->pNext;

                pFree = (sMemFreeBlock *) pUsed;

                pFree->pNext = pNext->pNext;
                pNext->pNext->pPrev = (struct _sMemBlock *) pFree;

                if (pNext->type != MEM_BLOCK_TYPE_FREE) {
                    printf("bugger\n");
                }

                pFree->pNextFree = pNext->pNextFree;
                pFree->pPrevFree = pNext->pPrevFree;

                pNext->pPrevFree->pNextFree = pFree;
                pNext->pNextFree->pPrevFree = pFree;

                pFree->size += pNext->size;

                pContext->pCurrent = pFree;
            } else {
                sMemFreeBlock *pPrev = (sMemFreeBlock *) pUsed->pPrev;
                sMemFreeBlock *pNext = (sMemFreeBlock *) pUsed->pNext;

                pFree = (sMemFreeBlock *) pUsed;

                while (pPrev->type == MEM_BLOCK_TYPE_USED) {
                    pPrev = (sMemFreeBlock *) pPrev->pPrev;
                }

                while (pNext->type == MEM_BLOCK_TYPE_USED) {
                    pNext = (sMemFreeBlock *) pNext->pNext;
                }

                pFree->pNextFree = pNext;
                pFree->pPrevFree = pPrev;
                pPrev->pNextFree = pFree;
                pNext->pPrevFree = pFree;

                pContext->numFree++;
            }
        }

        pFree->type = MEM_BLOCK_TYPE_FREE;

        pContext->numUsed--;
    }

    *pHandle = NULL;

    MemLeaveCriticalSection();
}

/*
================
MemBlockGrow

Makes a block larger. It moves if there is no room behind it
================
*/
bool MemBlockGrow(memHandle *pHandle, u32 size)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    {
        u32 wantedSize;
        u32 headerSize;
        memHandle handle;
        sMemBlock *pBlock;

        headerSize = sizeof(sMemBlock);

        handle = *pHandle;
        pBlock = (sMemBlock *) (((int) handle & 0xFFFFFFF0) - sizeof(sMemBlock));

        size = (size + 15) & 0xFFFFFFF0;
        wantedSize = (size + headerSize + 15) & 0xFFFFFFF0;

        if (wantedSize <= pBlock->size) {
            MemLeaveCriticalSection();
            return true;
        }

        {
            u32 growth;

            growth = wantedSize - pBlock->size;

            {
                sMemFreeBlock *pFree;

                pFree = (sMemFreeBlock *) pBlock->pNext;

                if (pFree->type == MEM_BLOCK_TYPE_FREE) {
                    u32 overflow = wantedSize - pBlock->size;

                    if (overflow <= pFree->size) {
                        if (overflow + MEM_POOL_MIN_SIZE <= pFree->size) {
                            u32 freeSize = pFree->size - overflow;
                            sMemBlock *pBlockNN;
                            sMemFreeBlock *pNewFree;
                            sMemFreeBlock *pNextFree;
                            sMemFreeBlock *pPrevFree;

                            pBlockNN = pBlock->pNext->pNext;

                            pNextFree = pFree->pNextFree;
                            pPrevFree = pFree->pPrevFree;

                            pNewFree = (sMemFreeBlock *) ((int) pBlock + wantedSize);

                            pNewFree->pNext = pBlockNN;
                            pNewFree->pPrev = pBlock;
                            pNewFree->type = MEM_BLOCK_TYPE_FREE;
                            pNewFree->size = freeSize;

                            pNewFree->pNext->pPrev = (struct _sMemBlock *) pNewFree;
                            pNewFree->pPrev->pNext = (struct _sMemBlock *) pNewFree;

                            pNewFree->pPrevFree = pPrevFree;
                            pNewFree->pNextFree = pNextFree;

                            pPrevFree->pNextFree = pNewFree;
                            pNextFree->pPrevFree = pNewFree;

                            pBlock->size = wantedSize;

                            if (pContext->pCurrent == pFree) {
                                pContext->pCurrent = pNewFree;
                            }

                            pContext->memUsed += growth;
                            pContext->memFree -= growth;
                        } else {
                            // take all of it
                            sMemFreeBlock *pNextFree = pFree->pNextFree;

                            pFree->pPrevFree->pNextFree = pFree->pNextFree;
                            pFree->pNextFree->pPrevFree = pFree->pPrevFree;

                            pBlock->size = wantedSize + (pFree->size - overflow);

                            pBlock->pNext = pFree->pNext;
                            pBlock->pNext->pPrev = pBlock;

                            if (pContext->pCurrent == pFree) {
                                pContext->pCurrent = pNextFree;
                            }

                            pContext->numFree--;

                            pContext->memUsed += pFree->size;
                            pContext->memFree -= pFree->size;
                        }

                        MemLeaveCriticalSection();
                        return true;
                    }
                }
            }

            // no room behind the block: move it
            {
                memHandle newHandle;
                bool retVal;

                newHandle = NULL;

                retVal = MemBlockAllocLo(&newHandle, size);
                if (retVal != true) {
                    MemLeaveCriticalSection();
                    return retVal;
                }

                MemBlockCopy32(newHandle, handle, pBlock->size - headerSize);

                MemBlockFree(&handle);

                *pHandle = newHandle;

                MemLeaveCriticalSection();
                return true;
            }
        }
    }
}

/*
================
MemBlockShrink

Makes a block smaller, and frees its end
================
*/
void MemBlockShrink(memHandle *pHandle, u32 size)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    {
        u32 shrinkage;
        u32 headerSize;
        u32 wantedSize;
        memHandle handle;
        sMemBlock *pBlock;

        headerSize = sizeof(sMemBlock);

        handle = *pHandle;
        pBlock = (sMemBlock *) (((int) handle & 0xFFFFFFF0) - sizeof(sMemBlock));

        size = (size + 15) & 0xFFFFFFF0;
        wantedSize = (size + headerSize + 15) & 0xFFFFFFF0;

        shrinkage = pBlock->size - wantedSize;

        pContext->memUsed -= shrinkage;
        pContext->memFree += shrinkage;

        {
            sMemFreeBlock *pNext;

            pNext = (sMemFreeBlock *) pBlock->pNext;

            if (pNext->type == MEM_BLOCK_TYPE_FREE) {
                // the free block behind it grows downwards
                sMemFreeBlock *pNewFree = (sMemFreeBlock *) ((int) pBlock + wantedSize);

                pNewFree->type = MEM_BLOCK_TYPE_FREE;
                pNewFree->size = pNext->size + pBlock->size - wantedSize;
                pNewFree->pPrev = pNext->pPrev;
                pNewFree->pNext = pNext->pNext;
                pNewFree->pPrevFree = pNext->pPrevFree;
                pNewFree->pNextFree = pNext->pNextFree;

                pNewFree->pNext->pPrev = (struct _sMemBlock *) pNewFree;
                pNewFree->pPrev->pNext = (struct _sMemBlock *) pNewFree;
                pNewFree->pNextFree->pPrevFree = pNewFree;
                pNewFree->pPrevFree->pNextFree = pNewFree;

                pBlock->size = wantedSize;

                if (pContext->pCurrent == pNext) {
                    pContext->pCurrent = pNext->pNextFree;
                }

                MemLeaveCriticalSection();
                return;
            }
        }

        if (MEM_POOL_MIN_SIZE > shrinkage) {
            // BUG: the block keeps its size, but memUsed and memFree have changed already
            MemLeaveCriticalSection();
            return;
        }

        {
            sMemFreeBlock *pPrev;
            sMemFreeBlock *pNext;
            sMemFreeBlock *pNewFree;

            pPrev = (sMemFreeBlock *) pBlock->pPrev;
            pNext = (sMemFreeBlock *) pBlock->pNext;

            pNewFree = (sMemFreeBlock *) ((int) pBlock + wantedSize);

            pNewFree->size = pBlock->size - wantedSize;
            pBlock->size = wantedSize;

            pNewFree->pPrev = pBlock;
            pNewFree->pNext = pBlock->pNext;
            pBlock->pNext = (struct _sMemBlock *) pNewFree;
            pNewFree->pNext->pPrev = (struct _sMemBlock *) pNewFree;

            while (pPrev->type == MEM_BLOCK_TYPE_USED) {
                pPrev = (sMemFreeBlock *) pPrev->pPrev;
            }

            while (pNext->type == MEM_BLOCK_TYPE_USED) {
                pNext = (sMemFreeBlock *) pNext->pNext;
            }

            pNewFree->pNextFree = pNext;
            pNewFree->pPrevFree = pPrev;
            pPrev->pNextFree = pNewFree;
            pNext->pPrevFree = pNewFree;

            pContext->numFree++;

            pNewFree->type = MEM_BLOCK_TYPE_FREE;

            MemLeaveCriticalSection();
            return;
        }
    }
}

/*
================
MemBlockCompress

Frees the first bytes of a block, and moves its header up
================
*/
void MemBlockCompress(memHandle *pHandle, u32 compression)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    {
        u32 size;
        memHandle handle;
        sMemBlock *pBlock;

        handle = *pHandle;
        pBlock = (sMemBlock *) (((int) handle & 0xFFFFFFF0) - sizeof(sMemBlock));

        size = (pBlock->size - compression + 15) & 0xFFFFFFF0;

        if (pBlock->pPrev->type == MEM_BLOCK_TYPE_FREE) {
            sMemBlock *pNewBlock = (sMemBlock *) ((int) pBlock + compression);
            sMemFreeBlock *pFree;

            pFree = (sMemFreeBlock *) pBlock->pPrev;

            MemBlockMove32(pNewBlock, pBlock, sizeof(sMemBlock));

            pFree->pNext = pNewBlock;
            pNewBlock->pNext->pPrev = pNewBlock;

            pFree->size += compression;
            pNewBlock->size -= compression;

            pContext->memUsed -= compression;
            pContext->memFree += compression;

            *pHandle = (memHandle) ((int) handle + compression);

            MemLeaveCriticalSection();
            return;
        }

        if (MEM_POOL_MIN_SIZE <= compression) {
            sMemBlock *pNewBlock = (sMemBlock *) ((int) pBlock + compression);
            sMemFreeBlock *pPrev;
            sMemFreeBlock *pNext;
            sMemFreeBlock *pFree;

            pPrev = (sMemFreeBlock *) pBlock->pPrev;
            pNext = (sMemFreeBlock *) pBlock->pNext;
            pFree = (sMemFreeBlock *) pBlock;

            MemBlockMove32(pNewBlock, pBlock, sizeof(sMemBlock));

            pFree->type = MEM_BLOCK_TYPE_FREE;

            pFree->size -= size;
            pNewBlock->size = size;

            pNewBlock->pPrev = (struct _sMemBlock *) pFree;
            pNewBlock->pNext->pPrev = pNewBlock;
            pFree->pNext = pNewBlock;

            while (pPrev->type == MEM_BLOCK_TYPE_USED) {
                pPrev = (sMemFreeBlock *) pPrev->pPrev;
            }

            while (pNext->type == MEM_BLOCK_TYPE_USED) {
                pNext = (sMemFreeBlock *) pNext->pNext;
            }

            pFree->pNextFree = pNext;
            pFree->pPrevFree = pPrev;
            pNext->pPrevFree = pFree;
            pPrev->pNextFree = pFree;

            pContext->memUsed -= compression;
            pContext->memFree += compression;

            pContext->numFree++;

            *pHandle = (memHandle) ((int) handle + compression);
        } else {
            // too small for a free block: the block in front takes it
            sMemBlock *pNewBlock = (sMemBlock *) ((int) pBlock + compression);
            sMemBlock *pPrev;

            pPrev = pBlock->pPrev;

            MemBlockMove32(pNewBlock, pBlock, sizeof(sMemBlock));

            pNewBlock->size -= compression;
            pPrev->size += compression;

            pNewBlock->pNext->pPrev = pNewBlock;
            pPrev->pNext = pNewBlock;

            *pHandle = (memHandle) ((int) handle + compression);
        }
    }

    MemLeaveCriticalSection();
}

/*
================
MemBlockExpand

Takes bytes from the free block in front of a block, and moves its header down
================
*/
bool MemBlockExpand(memHandle *pHandle, u32 expansion)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    {
        memHandle handle;
        sMemBlock *pBlock;

        handle = *pHandle;
        pBlock = (sMemBlock *) (((int) handle & 0xFFFFFFF0) - sizeof(sMemBlock));

        if (pBlock->pPrev->type == MEM_BLOCK_TYPE_FREE) {
            sMemFreeBlock *pFree = (sMemFreeBlock *) pBlock->pPrev;

            if (pFree->size >= expansion) {
                if (pFree->size > expansion + MEM_POOL_MIN_SIZE) {
                    sMemBlock *pNewBlock = (sMemBlock *) ((int) pBlock - expansion);

                    MemBlockMove32(pNewBlock, pBlock, sizeof(sMemBlock));

                    pFree->pNext = pNewBlock;
                    pNewBlock->pNext->pPrev = pNewBlock;

                    pFree->size -= expansion;
                    pNewBlock->size += expansion;

                    pContext->memUsed += expansion;
                    pContext->memFree -= expansion;

                    *pHandle = (memHandle) ((int) handle - expansion);

                    MemLeaveCriticalSection();
                    return true;
                }

                {
                    // BUG: right only if the free block is used up exactly. The rest, up to 48 bytes, is lost, and the block in front
                    // still points to it
                    sMemBlock *pNewBlock;

                    pNewBlock = (sMemBlock *) ((int) pBlock - expansion);

                    pFree->pPrevFree->pNextFree = pFree->pNextFree;
                    pFree->pNextFree->pPrevFree = pFree->pPrevFree;

                    pBlock->pPrev = pFree->pPrev;

                    MemBlockMove32(pNewBlock, pBlock, sizeof(sMemBlock));

                    pNewBlock->size += expansion;
                    pNewBlock->pNext->pPrev = pNewBlock;

                    pContext->memUsed += expansion;
                    pContext->memFree -= expansion;

                    pContext->numFree--;

                    *pHandle = (memHandle) ((int) handle - expansion);

                    MemLeaveCriticalSection();
                    return true;
                }
            }
        }
    }

    MemLeaveCriticalSection();

    return false;
}

/*
================
MemBlockResize

Gets, frees, grows or shrinks a block, whichever leads to the size
================
*/
bool MemBlockResize(memHandle *pHandle, u32 size)
{
    MemEnterCriticalSection();

    if (!*pHandle) {
        MemLeaveCriticalSection();
        return MemBlockAllocLo(pHandle, size);
    } else {
        if (size == 0) {
            MemBlockFree(pHandle);

            MemLeaveCriticalSection();
            return true;
        } else {
            memHandle handle;
            sMemBlock *pBlock;

            handle = *pHandle;
            pBlock = (sMemBlock *) (((int) handle & 0xFFFFFFF0) - sizeof(sMemBlock));

            size = (size + 15) & 0xFFFFFFF0;

            {
                u32 memUsed;

                memUsed = pBlock->size - sizeof(sMemBlock);

                if (memUsed < size) {
                    bool retVal = MemBlockGrow(pHandle, size);

                    if (retVal != true) {
                        MemLeaveCriticalSection();
                        return retVal;
                    }
                } else {
                    MemBlockShrink(pHandle, size);
                }
            }
        }
    }

    MemLeaveCriticalSection();

    return true;
}

/*
================
MemBlockFreeAll

Frees all blocks of the context
================
*/
void MemBlockFreeAll(void)
{
    sMemBlock *pBlock;
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    for (;;) {
        pBlock = (sMemBlock *) pContext->pHeader;

        while (pBlock->type == MEM_BLOCK_TYPE_FREE) {
            pBlock = pBlock->pNext;
        }

        if (pBlock->type == MEM_BLOCK_TYPE_USED) {
            memHandle handle = (memHandle) ((int) pBlock + sizeof(sMemBlock));

            MemBlockFree(&handle);
        } else {
            break;
        }
    }

    MemLeaveCriticalSection();
}

/*
================
MemBlockTerm

Ends the context
================
*/
void MemBlockTerm(void)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    if (pContext->pPool) {
        pContext->pPool = NULL;
        pContext->pHeader = NULL;
        pContext->pCurrent = NULL;

        pContext->numFree = 0;
        pContext->numUsed = 0;
        pContext->size = 0;

        MemBlockContextDelete(pContext);
    }

    MemLeaveCriticalSection();
}

/*
================
MemBlockSet32

Fills memory with a word. The size is in bytes, as in the next two
================
*/
void MemBlockSet32(memHandle handle, u32 value, u32 size)
{
    {
        u32 *pHandle;

        pHandle = handle;

        size >>= 2;

        while (size) {
            *pHandle = value;

            pHandle++;
            size--;
        }
    }
}

/*
================
MemBlockCopy32

Copies memory word by word
================
*/
void MemBlockCopy32(memHandle dstHandle, memHandle srcHandle, u32 size)
{
    {
        u32 *pSrc;
        u32 *pDst;

        pSrc = srcHandle;
        pDst = dstHandle;

        size >>= 2;

        while (size) {
            *pDst = *pSrc;

            pDst++;
            pSrc++;
            size--;
        }
    }
}

/*
================
MemBlockMove32

The same for places that overlap
================
*/
void MemBlockMove32(memHandle dstHandle, memHandle srcHandle, u32 size)
{
    if (dstHandle < srcHandle) {
        u32 *pSrc = srcHandle;
        u32 *pDst = dstHandle;

        size >>= 2;

        while (size) {
            *pDst = *pSrc;

            pDst++;
            pSrc++;
            size--;
        }
        return;
    }
    {
        u32 *pSrc;
        u32 *pDst;

        pSrc = (u32 *) ((int) srcHandle + size - 4);
        pDst = (u32 *) ((int) dstHandle + size - 4);

        size >>= 2;

        while (size) {
            *pDst = *pSrc;

            pDst--;
            pSrc--;
            size--;
        }
    }
}

/*
================
MemGetUsed

How many bytes are used
================
*/
u32 MemGetUsed(void)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    pContext = pMemVar->pContext;

    return pContext->memUsed;
}

/*
================
MemGetFree

How many bytes are free
================
*/
u32 MemGetFree(void)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    pContext = pMemVar->pContext;

    return pContext->memFree - pContext->numFree * sizeof(sMemBlock);
}

/*
================
MemGetLargestFree

How many bytes the largest free block has
================
*/
u32 MemGetLargestFree(void)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    pContext = pMemVar->pContext;

    {
        u32 largest;
        sMemFreeBlock *pFree;
        sMemFreeBlock *pFooter;

        largest = 0;

        pFooter = pContext->pHeader;
        pFree = pFooter->pNextFree;

        do {
            if (pFree->size > largest) {
                largest = pFree->size;
            }

            pFree = pFree->pNextFree;
        } while (pFree != pFooter);

        return largest - sizeof(sMemBlock);
    }
}

/*
================
MemOutOfMemory

What to do when there is no memory left: nothing in the release
================
*/
static bool MemOutOfMemory(void)
{
    return false;
}

/*
================
MemListUsed

Prints a list of all blocks
================
*/
void MemListUsed(void)
{
    sMemClass *pMemVar = &gMemVar;
    sMemContext *pContext;

    MemEnterCriticalSection();

    pContext = pMemVar->pContext;

    {
        sMemBlock *pBlock;
        sMemBlock *pFooter;
        u32 used;
        u32 free;

        pBlock = pContext->pHeader->pNext;
        pFooter = (sMemBlock *) pContext->pHeader;

        used = 0;
        free = 0;

        do {
            if (pBlock->type == MEM_BLOCK_TYPE_USED) {
                printf("Block %9d bytes\n", pBlock->size - sizeof(sMemBlock));

                used += pBlock->size;
            } else {
                if (pBlock->type == MEM_BLOCK_TYPE_FREE) {
                    printf("Free %10d bytes\n", pBlock->size);

                    free += pBlock->size;
                }
            }

            pBlock = pBlock->pNext;
        } while (pBlock != pFooter);

        printf("\nUsed  %9d bytes (%.1f percent)\n", used, (float) used / pContext->size * 100.0f);
        printf("Free  %9d bytes (%.1f percent)\n", free, (float) free / pContext->size * 100.0f);
        printf("Total %9d bytes\n", pContext->size);
    }

    MemLeaveCriticalSection();
}
