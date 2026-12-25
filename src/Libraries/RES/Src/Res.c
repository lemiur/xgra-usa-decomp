// Res.c -- resource blocks: loads and checks them, hands each resource to its constructor, and streams the large ones

#include "common.h"

static void ResMakeFullName(char *output, char *input);

sResClass gResVar;

/*
================
ResInit

Sets the platform and the folder that all resources are loaded from
================
*/
void ResInit(eResPlatform platform, char *pResDirectory)
{
    sResClass *pResVar = &gResVar;

    pResVar->platform = platform;

    switch (platform) {
    case RES_PLATFORM_GB:
        pResVar->pPlatformName = "GB";
        break;
    case RES_PLATFORM_PC:
        pResVar->pPlatformName = "PC";
        break;
    case RES_PLATFORM_AGB:
        pResVar->pPlatformName = "AGB";
        break;
    case RES_PLATFORM_GBC:
        pResVar->pPlatformName = "GBC";
        break;
    case RES_PLATFORM_PS2:
        pResVar->pPlatformName = "PS2";
        break;
    case RES_PLATFORM_PSX:
        pResVar->pPlatformName = "PSX";
        break;
    case RES_PLATFORM_XBOX:
        pResVar->pPlatformName = "XBox";
        break;
    case RES_PLATFORM_GAMECUBE:
        pResVar->pPlatformName = "GameCube";
        break;
    default:
        break;
    }

    strcpy(pResVar->resDirectory, pResDirectory);
}

/*
================
ResTerm

Does nothing
================
*/
void ResTerm(void)
{
}

/*
================
ResRegisterConstructDaemons

Sets the table of the functions that make resources ready, by their types
================
*/
void ResRegisterConstructDaemons(sResConstructor *constructorTable, u32 numConstructors)
{
    sResClass *pResVar = &gResVar;

    pResVar->pConstructors = constructorTable;
    pResVar->numConstructors = numConstructors;
}

/*
================
ResDispatchConstructDaemon

Makes a resource ready with the function for its type. Bit 1 of its address says that this is still to do
================
*/
void ResDispatchConstructDaemon(sResIndex *pIndex)
{
    sResClass *pResVar = &gResVar;
    u32 i;

    if (pResVar->numConstructors == 0) {
        pIndex->pResource = (u32 *) ((u32) pIndex->pResource & ~RES_INDEX_NOT_CONSTRUCTED);
    } else {
        for (i = 0; i < pResVar->numConstructors; i++) {
            if (*(int *) pIndex->type == *(int *) pResVar->pConstructors[i].type) {
                if (pResVar->pConstructors[i].pFnConstructDaemon) {
                    pIndex->pResource = pResVar->pConstructors[i].pFnConstructDaemon((u32 *) ((u32) pIndex->pResource
                            & ~(RES_INDEX_NOT_LOADED | RES_INDEX_NOT_CONSTRUCTED)));
                }

                return;
            }
        }

        pIndex->pResource = (u32 *) ((u32) pIndex->pResource & ~RES_INDEX_NOT_CONSTRUCTED);
        return;
    }
}

/*
================
ResProcessSection

Makes the pointers of a section out of its offsets, and its resources ready. False if the section is damaged
================
*/
bool ResProcessSection(sResIndex *pIndex, sResSection *pSection, u32 resId)
{
    sResClass *pResVar = &gResVar;
    sResFixup *pResFixups;
    sResFixup *pParentFixups;
    sResFixup *pIntFixups;
    u32 i;
    u32 *pFixup;
    u32 resource;
    u32 checksum;
    u8 *pResource;

    pResource = pSection->pDataStart;

    checksum = ResCalcChecksum(0, (u32 *) pResource, pSection->length);
    if (checksum != pSection->checksum) {
        return false;
    }

    pResFixups = (sResFixup *) pResource;
    pParentFixups = &pResFixups[pSection->numResFixups];
    pIntFixups = &pParentFixups[pSection->numParentFixups];
    pResource = &pResource[pSection->headerLength];

    pResVar->pIndex = pIndex;

    for (i = 0; i < pSection->numIntFixups; i++) {
        pFixup = (u32 *) &pResource[pIntFixups[i].offset];

        *pFixup = (int) pFixup + *pFixup;
    }

    if (pSection->flags & RES_FLAGS_DISCARDABLE) {
        for (i = resId + pSection->numResources; i > resId; i--) {
            ResDispatchConstructDaemon(&pIndex[i - 1]);
        }
    }

    if (!(pSection->flags & RES_FLAGS_DISCARDABLE)) {
        for (i = resId + pSection->numResources; i > resId; i--) {
            if ((u32) pIndex[i - 1].pResource & RES_INDEX_NOT_CONSTRUCTED) {
                ResDispatchConstructDaemon(&pIndex[i - 1]);
            }
        }
    }

    for (i = 0; i < pSection->numResFixups; i++) {
        pFixup = (u32 *) &pResource[pResFixups[i].offset];

        resource = *pFixup;

        *pFixup = (u32) pIndex[resource].pResource;
    }

    return true;
}

/*
================
ResCheckHeaders

Whether a block begins as it should
================
*/
static bool ResCheckHeaders(sResBlock *pResBlock)
{
    u32 checksum;

    if (pResBlock->magic != 0x42425200) {    // "\0RBB"
        return false;
    }

    checksum = ResCalcChecksum(0, (u32 *) pResBlock, 8);
    if (checksum != pResBlock->checksum) {
        return false;
    }

    return true;
}

/*
================
ResDecompressBlock

Unpacks the block at pRBB, which has length bytes, behind the header at pResBlock
================
*/
static sResBlock *ResDecompressBlock(sResBlock *pResBlock, u8 *pRBB, u32 length)
{
    s32 error;
    u32 uncompSize;
    u32 checksum;

    checksum = ResCalcChecksum(0, (u32 *) (pRBB + sizeof(sResBlock)), length - sizeof(sResBlock));
    if (checksum != pResBlock->resChecksum) {
        return NULL;
    }

    uncompSize = pResBlock->size;

    error = uncompress((Bytef *) (pResBlock + 1), &uncompSize, pRBB + sizeof(sResBlock), length - sizeof(sResBlock));

    if (error || uncompSize != pResBlock->size - sizeof(sResBlock)) {
        return NULL;
    }

    return pResBlock;
}

/*
================
ResProcessResources

Makes all sections of a block ready. Returns how many bytes in front aren't needed any more, or 0 for a damaged one
================
*/
static u32 ResProcessResources(sResHeader *pResHeader, sResSection *pResSection, sResIndex *pResIndex, bool *pbStream)
{
    sResBlock *pResBlock = (sResBlock *) pResHeader - 1;
    u32 resProcessed = 0;
    u32 compress;
    u32 i;
    u32 resource;

    for (i = 0; i < pResHeader->numSections; i++) {
        if (pResSection[i].flags & RES_FLAGS_STREAMABLE) {
            *pbStream = true;
        }

        for (resource = resProcessed; resource < resProcessed + pResSection[i].numResources; resource++) {
            pResIndex[resource].pResource = (u32 *) ((int) pResBlock
                    + (((u32) pResIndex[resource].pResource & ~(RES_INDEX_NOT_LOADED | RES_INDEX_NOT_CONSTRUCTED)) | RES_INDEX_NOT_CONSTRUCTED));
        }

        compress = (u32) &pResSection[i].pDataStart[pResSection[i].headerLength];
        pResSection[i].pDataStart = (u8 *) ((int) pResBlock + (int) pResSection[i].pDataStart);

        if (!ResProcessSection(pResIndex, &pResSection[i], resProcessed)) {
            return 0;
        }

        resProcessed += pResSection[i].numResources;
    }

    if (pResSection[i - 1].flags & RES_FLAGS_DISCARDABLE) {
        compress = pResBlock->size;
    }

    return compress;
}

/*
================
ResPrepareStreamedData

Prepares the header in front of a loaded resource, and opens the file with its streamed parts if it has any
================
*/
static void ResPrepareStreamedData(u8 *pRBB, bool bStream, char *pResName, u32 streamId, sStreamedRes *pStreamData)
{
    sResStreamHeader *pStreamHeader;

    pStreamHeader = (sResStreamHeader *) pRBB;

    pStreamHeader->pLastFileRequested = NULL;
    pStreamHeader->lastRequestAddress = 0;

    if (bStream) {
        char streamName[128];

        pStreamHeader->pStreamData = pStreamData;
        pStreamHeader->streamNumber = streamId;

        // the streamed resources are in the file with an S in place of the R: NAME.SBB
        strcpy(streamName, pResName);
        streamName[strlen(streamName) - 3] = 'S';

        StreamCreateStream(streamId, streamId, 0x20000, STREAM_DATA);
        StreamOpenSource(streamId, streamName);

        while (pStreamData->dataOffset != 0xFFFFFFFF) {
            pStreamData->dataOffset += (u32) pRBB + sizeof(sResStreamHeader);
            pStreamData++;
        }

        pStreamHeader->busy = 0;
    } else {
        pStreamHeader->pStreamData = NULL;
        pStreamHeader->streamNumber = -1;
    }
}

/*
================
ResFindStreamEntry

The entry for the streamed part whose pointer is at pRes, or NULL
================
*/
static sStreamedRes *ResFindStreamEntry(u32 pRes, sResStreamHeader *pStreamHeader)
{
    sStreamedRes *pStreamData;

    pStreamData = pStreamHeader->pStreamData;
    while (pStreamData->dataOffset != 0xFFFFFFFF) {
        if (pStreamData->dataOffset == pRes) {
            return pStreamData;
        }

        pStreamData++;
    }
    return NULL;
}

/*
================
ResExists

Whether there is a resource of this name
================
*/
bool ResExists(char *pResName)
{
    char resPath[RES_MAX_PATH];

    ResMakeFullName(resPath, pResName);

    return FMExists(resPath);
}

/*
================
ResOpenFile

Opens a file, and gives its length. False if it is empty
================
*/
bool ResOpenFile(sFMFile **ppFile, char *pResName, u32 streamId, u32 *pLength)
{
    if (!FMOpen(ppFile, pResName, FM_PERMISSION_READ_ONLY)) {
        return false;
    }

    *pLength = FMLength(*ppFile);
    if (*pLength == 0) {
        FMClose(ppFile);
        return false;
    }

    return true;
}

/*
================
ResLoadBlockAsync

Does nothing in this version
================
*/
bool ResLoadBlockAsync(char *pResName, void **ppResLoaded, u32 streamId)
{
    return false;
}

/*
================
ResLoadBlock

Loads a file, and makes it ready. It tries again until there is no error
================
*/
static bool ResLoadBlock(char *pResName, void **ppResLoaded, u32 streamId)
{
    sResClass *pResVar = &gResVar;
    sResBlock *pResBlock;
    sResHeader *pResHeader;
    sResSection *pResSection;
    sResIndex *pResIndex;
    sStreamedRes *pStreamData;
    sFMFile *pFile;
    bool bCompressed;
    bool bStream;
    u32 length;
    u32 memLength;
    u32 checksum;
    u32 compress;
    u32 error;
    u32 retryCount;
    u8 *pRBB;

    pFile = NULL;
    bCompressed = false;
    bStream = false;
    compress = 0;
    error = false;
    retryCount = 0;
    pRBB = NULL;

    *ppResLoaded = NULL;

    if (!ResOpenFile(&pFile, pResName, streamId, &length)) {
        return false;
    }

    do {
        if (error) {
            error = false;
            MemBlockFree((memHandle *) &pRBB);
            retryCount++;
            if (retryCount % 6 == 0) {
                if (pResVar->pFnRetryCallback) {
                    pResVar->pFnRetryCallback();
                }
            }
        }

        // a packed file goes to the end of the block, and is unpacked to its start
        memLength = FMUncLength(pFile);
        if (memLength > length) {
            memLength += 2048;
            memLength -= length;
            memLength &= 0x0FFFFFF0;
            memLength += length;
        }

        if (!MemBlockAllocHiAlign((memHandle *) &pRBB, memLength, 128)) {
            FMClose(&pFile);
            return false;
        }

        if (!FMSeek(pFile, 0, FM_SEEK_MODE_FROM_START)) {
            error = true;
            continue;
        }

        if (!FMReadDirect(pFile, pRBB + memLength - length, length)) {
            error = true;
            continue;
        }

        pResBlock = (sResBlock *) (pRBB + memLength - length);

        if (!ResCheckHeaders(pResBlock)) {
            error = true;
            continue;
        }

        if (pResBlock->size != length) {
            bCompressed = true;
        }

        if (bCompressed) {
            *(sResBlock *) pRBB = *pResBlock;

            pResBlock = ResDecompressBlock((sResBlock *) pRBB, (u8 *) pResBlock, length);
            if (!((int) pResBlock & 0xFFFFFFFE)) {
                if (!pResBlock) {
                    error = true;
                    continue;
                } else {
                    MemBlockFree((memHandle *) &pRBB);
                    return false;
                }
            }
        }

        pResHeader = (sResHeader *) (pResBlock + 1);
        pResSection = (sResSection *) (pResHeader + 1);
        pResIndex = (sResIndex *) &pResSection[pResHeader->numSections];

        if (bCompressed == false) {
            checksum = ResCalcChecksum(0, (u32 *) pResHeader, (u32) (pResSection->pDataStart - 16));
            if (checksum != pResBlock->resChecksum) {
                error = true;
                continue;
            }
        }

        checksum = ResCalcChecksum(0, (u32 *) pResHeader, 16);
        if (checksum != pResHeader->checksum) {
            error = true;
            continue;
        }

        compress = ResProcessResources(pResHeader, pResSection, pResIndex, &bStream);
        if (compress == 0) {
            error = true;
            continue;
        }

        FMClose(&pFile);
    } while (error);

    if (pResBlock->size == compress) {
        // nothing of it stays
        MemBlockFree((memHandle *) &pRBB);
        *ppResLoaded = NULL;
    } else {
        pStreamData = (sStreamedRes *) &pResSection[pResHeader->numSections - 1].pDataStart[pResSection[pResHeader->numSections - 1].length];

        compress -= sizeof(sResStreamHeader);
        MemBlockCompress((memHandle *) &pRBB, compress);

        *ppResLoaded = pRBB + sizeof(sResStreamHeader);

        ResPrepareStreamedData(pRBB, bStream, pResName, streamId, pStreamData);
    }

    return true;
}

/*
================
ResMakeFullName

DIRECTORY + NAME.EXT gives DIRECTORY + NAME.EXT\RBB\PLATFORM\NAME.RBB
================
*/
static void ResMakeFullName(char *output, char *input)
{
    sResClass *pResVar = &gResVar;
    s32 pos;
    s32 length;
    s32 len2;
    char slash;

    // compares the addresses, as the string is there only once in this file
    if (pResVar->pPlatformName == "GameCube") {
        slash = '/';
    } else {
        slash = '\\';
    }

    pos = strlen(pResVar->resDirectory);
    strcpy(output, pResVar->resDirectory);

    length = strlen(input);

    strcpy(&output[pos], input);
    pos += length;

    output[pos++] = slash;
    strcpy(&output[pos], "RBB");
    pos += 3;
    output[pos++] = slash;

    len2 = strlen(pResVar->pPlatformName);

    strcpy(&output[pos], pResVar->pPlatformName);
    pos += len2;

    output[pos++] = slash;

    strcpy(&output[pos], input);
    pos += length;

    strcpy(&output[pos - 3], "RBB");
}

/*
================
ResLoad

Loads a resource by its name. streamId is the stream for its streamed parts
================
*/
bool ResLoad(char *pResName, void **ppResLoaded, u32 streamId)
{
    char resPath[RES_MAX_PATH];

    ResMakeFullName(resPath, pResName);

    return ResLoadBlock(resPath, ppResLoaded, streamId);
}

/*
================
ResChainInsertTop

Puts a resource with a part on its way in front of the chain of these
================
*/
static inline void ResChainInsertTop(sResStreamHeader *pStreamHeader)
{
    sResClass *pResVar = &gResVar;

    if (pResVar->pPendingChain) {
        pResVar->pPendingChain->pPrev = pStreamHeader;
    }

    pStreamHeader->pNext = pResVar->pPendingChain;
    pStreamHeader->pPrev = NULL;
    pResVar->pPendingChain = pStreamHeader;
    pStreamHeader->inChain = 1;
}

/*
================
ResChainRemove

Takes it out of the chain
================
*/
static inline void ResChainRemove(sResStreamHeader *pStreamHeader)
{
    sResClass *pResVar = &gResVar;
    sResStreamHeader *pNext = pStreamHeader->pNext;
    sResStreamHeader *pPrev = pStreamHeader->pPrev;

    if (pStreamHeader->inChain == 0) {
        return;
    }

    if (pNext) {
        pNext->pPrev = pPrev;
    }

    if (pPrev) {
        pPrev->pNext = pNext;
    } else {
        pResVar->pPendingChain = pNext;
    }

    pStreamHeader->inChain = 0;
}

/*
================
ResStreamLoad

Loads a streamed part of pParent: starts it, and makes it ready when it is called again after it has arrived. The low bits of
*ppResLoaded say how far it is. pRBB is the memory for it, or NULL
================
*/
bool ResStreamLoad(void *pParent, void **ppResLoaded, u8 *pRBB)
{
    sResBlock *pResBlock;
    sResHeader *pResHeader;
    sResSection *pResSection;
    sResIndex *pResIndex;
    sResStreamHeader *pStreamHeader;
    eStreamState eState;
    bool bStream;
    bool bAlloc;
    u32 length;
    u32 checksum;
    u32 compress;
    u32 streamEntry;

    bStream = false;
    bAlloc = false;

    streamEntry = (u32) *ppResLoaded;
    pStreamHeader = (sResStreamHeader *) ((int) pParent - sizeof(sResStreamHeader));

    eState = StreamGetState(pStreamHeader->streamNumber, 0, NULL);

    // 0: it is there; 1: an entry of the file, not asked for yet; 2: on its way
    switch (streamEntry & 3) {
    case 0:
        return true;
    case 1:
        if (eState < STREAM_IDLE) {
            StreamReset(pStreamHeader->streamNumber);
            pStreamHeader->busy = 0;
            return false;
        }

        if (pStreamHeader->busy) {
            return false;
        }

        if (eState) {
            return false;
        }

        *ppResLoaded = (void *) ((streamEntry & 0xFFFFFFFC) | 2);

        streamEntry >>= 2;

        if (!pRBB) {
            length = StreamGetEntrySize(pStreamHeader->streamNumber, streamEntry);

            if (!MemBlockAllocHiAlign((memHandle *) &pRBB, length, 128)) {
                *ppResLoaded = (void *) ((streamEntry << 2) | 1);
                return false;
            }

            bAlloc = true;
        }

        // BUG: length is only set above, not when the caller brings the memory
        pStreamHeader->length = length;

        if (StreamReadEntrySource(pStreamHeader->streamNumber, streamEntry, pRBB) == -1) {
            *ppResLoaded = (void *) ((streamEntry << 2) | 1);
            goto failed;
        }

        pStreamHeader->pLastFileRequested = ResFindStreamEntry((u32) ppResLoaded, pStreamHeader);
        pStreamHeader->lastRequestAddress = (s32) pRBB;
        pStreamHeader->allocated = bAlloc;

        ResChainInsertTop(pStreamHeader);

        pStreamHeader->busy = 1;
        break;
    case 2:
        bAlloc = pStreamHeader->allocated != 0;

        if (eState < STREAM_IDLE) {
            StreamReset(pStreamHeader->streamNumber);
            goto failed;
        }

        if (eState == STREAM_IDLE) {
            if (pStreamHeader->pLastFileRequested->dataOffset != (u32) ppResLoaded) {
                if (!pRBB) {
                    pRBB = (u8 *) pStreamHeader->lastRequestAddress;
                }
                goto failed;
            }

            if (pRBB) {
                if (pRBB != (u8 *) pStreamHeader->lastRequestAddress) {
                    pRBB = (u8 *) pStreamHeader->lastRequestAddress;
                    goto failed;
                }
            } else {
                pRBB = (u8 *) pStreamHeader->lastRequestAddress;
            }

            pResBlock = (sResBlock *) pRBB;

            if (!ResCheckHeaders(pResBlock)) {
                goto failed;
            }

            pResHeader = (sResHeader *) (pResBlock + 1);
            pResSection = (sResSection *) (pResHeader + 1);
            pResIndex = (sResIndex *) &pResSection[pResHeader->numSections];

            checksum = ResCalcChecksum(0, (u32 *) pResHeader, (u32) (pResSection->pDataStart - 16));
            if (checksum != pResBlock->resChecksum) {
                goto failed;
            }

            checksum = ResCalcChecksum(0, (u32 *) pResHeader, 16);
            if (checksum != pResHeader->checksum) {
                goto failed;
            }

            compress = ResProcessResources(pResHeader, pResSection, pResIndex, &bStream);
            if (compress == 0) {
                goto failed;
            }

            if (pResSection[pResHeader->numSections - 1].numParentFixups) {
                u32 numParentFixups;
                sResFixup *pFixup;
                u32 *pPtr;

                pResSection = &pResSection[pResHeader->numSections - 1];
                numParentFixups = pResSection->numParentFixups;
                pFixup = (sResFixup *) pResSection->pDataStart;
                pFixup = &pFixup[pResSection->numResFixups];

                while (numParentFixups--) {
                    pPtr = (u32 *) (pResSection->pDataStart + pFixup->offset + pResSection->headerLength);
                    *pPtr += (u32) pParent;
                    pFixup++;
                }
            }

            compress -= sizeof(sResStreamHeader);

            if (bAlloc) {
                MemBlockCompress((memHandle *) &pRBB, compress);
                *ppResLoaded = pRBB + sizeof(sResStreamHeader);
            } else {
                *ppResLoaded = pRBB + compress + sizeof(sResStreamHeader);
            }

            ResChainRemove(pStreamHeader);

            pStreamHeader->busy = 0;

            pStreamHeader = (sResStreamHeader *) pRBB;
            pStreamHeader->allocated = bAlloc;
            pStreamHeader->lastRequestAddress = 0;
        }
        break;
    }

    return true;

failed:
    if (bAlloc) {
        MemBlockFree((memHandle *) &pRBB);
    }
    *ppResLoaded = (void *) ((streamEntry & 0xFFFFFFFC) | 1);
    pStreamHeader->busy = 0;
    return false;
}

/*
================
ResStreamGetSize

The size of a streamed part that isn't loaded, or 0 while its size can't be read
================
*/
s32 ResStreamGetSize(void *pParent, void **ppResLoaded)
{
    sResStreamHeader *pStreamHeader;
    eStreamState eState;
    u32 streamEntry;

    streamEntry = (u32) *ppResLoaded;
    pStreamHeader = (sResStreamHeader *) ((int) pParent - sizeof(sResStreamHeader));

    eState = StreamGetState(pStreamHeader->streamNumber, 0, NULL);

    switch (streamEntry & 3) {
    case 1:
        if (eState < STREAM_IDLE) {
            StreamReset(pStreamHeader->streamNumber);
            pStreamHeader->busy = 0;
            return 0;
        }

        if (pStreamHeader->busy) {
            return 0;
        }

        if (eState) {
            return 0;
        }

        return StreamGetEntrySize(pStreamHeader->streamNumber, streamEntry >> 2);
    }

    return 0;
}

/*
================
ResStreamFree

Frees a streamed part. False if it can't be stopped yet
================
*/
bool ResStreamFree(void *pParent, void **ppResLoaded)
{
    sResStreamHeader *pStreamHeader;
    sResStreamHeader *pStreamHeader2;
    sStreamedRes *pStreamData;
    eStreamState eState;
    bool bAlloc;
    u32 streamEntry;

    streamEntry = (u32) *ppResLoaded;

    pStreamHeader = (sResStreamHeader *) ((int) pParent - sizeof(sResStreamHeader));
    pStreamHeader2 = (sResStreamHeader *) ((int) *ppResLoaded - sizeof(sResStreamHeader));

    pStreamData = ResFindStreamEntry((u32) ppResLoaded, pStreamHeader);

    eState = StreamGetState(pStreamHeader->streamNumber, 0, NULL);

    switch (streamEntry & 3) {
    case 2:
        if (eState > STREAM_IDLE) {
            return false;
        }

        if (eState) {
            // reading it failed
            if (pStreamHeader->allocated && pStreamHeader->lastRequestAddress) {
                MemBlockFree((memHandle *) &pStreamHeader->lastRequestAddress);
            }

            pStreamHeader->busy = 0;
            ResChainRemove(pStreamHeader);

            *ppResLoaded = (void *) pStreamData->original;
            return true;
        }

        pStreamHeader->busy = 0;
        ResChainRemove(pStreamHeader);
        // fall through
    case 0:
        // BUG: for a resource that is still on its way, *ppResLoaded isn't an address yet, and pStreamHeader2 points nowhere
        bAlloc = pStreamHeader2->allocated != 0;

        if (bAlloc) {
            MemBlockFree((memHandle *) &pStreamHeader2);
        }

        *ppResLoaded = (void *) pStreamData->original;
        return true;
    case 1:
        return true;
    }

    return true;
}

/*
================
ResLoadRBF

Loads a file of the simpler kind RBF
================
*/
bool ResLoadRBF(char *pResName, void **ppResLoaded)
{
    sFMFile *pFile = NULL;
    u32 length;
    sResBlock *pResBlock;

    pResBlock = NULL;

    if (!FMOpen(&pFile, pResName, FM_PERMISSION_READ_ONLY)) {
        return false;
    }

    length = FMLength(pFile);
    if (length == 0) {
        FMClose(&pFile);
        return false;
    }

    if (!MemBlockAllocHi((memHandle *) &pResBlock, length)) {
        FMClose(&pFile);
        return false;
    }

    if (!FMRead(pFile, pResBlock, length)) {
        FMClose(&pFile);
        MemBlockFree((memHandle *) pResBlock);    // BUG: the block, not the handle &pResBlock; again below
        return false;
    }

    FMClose(&pFile);

    if (!ResFixupRBF(&pResBlock, ppResLoaded, length)) {
        MemBlockFree((memHandle *) pResBlock);
        return false;
    }

    return true;
}

/*
================
ResFixupRBF

Returns the size of the resource, 0 if the block is damaged
================
*/
int ResFixupRBF(sResBlock **ppResBlock, void **ppResLoaded, u32 length)
{
    sRBFHeader *pHeader;
    sResBlock *pResBlock;
    u32 i;
    u32 checksum;
    u32 compress;

    pResBlock = *ppResBlock;

    if (pResBlock->magic != 0x46425200) {    // "\0RBF"
        return 0;
    }

    checksum = ResCalcChecksum(0, (u32 *) pResBlock, 8);
    if (checksum != pResBlock->checksum) {
        return 0;
    }

    pHeader = (sRBFHeader *) (pResBlock + 1);

    checksum = ResCalcChecksum(0, (u32 *) pHeader, 32);
    if (checksum != pHeader->checksum) {
        return 0;
    }

    checksum = ResCalcChecksum(0, (u32 *) pHeader, length - 16);
    if (checksum != pResBlock->resChecksum) {
        return 0;
    }

    {
        sResFixup *pResFixups;
        sResFixup *pParentFixups;
        sResFixup *pIntFixups;
        char *pString;
        char *pStringTable;
        u32 *pFixup;
        u32 numStrings;
        u8 *pResource;

        pResFixups = (sResFixup *) (pHeader + 1);
        pParentFixups = &pResFixups[pHeader->numResFixups];
        pIntFixups = &pParentFixups[pHeader->numParentFixups];
        pStringTable = (char *) &pIntFixups[pHeader->numIntFixups];
        pResource = (u8 *) ((int) pResBlock + pHeader->offsetToResource);

        for (i = 0; i < pHeader->numIntFixups; i++) {
            pFixup = (u32 *) &pResource[pIntFixups[i].offset];

            *pFixup = (int) pFixup + *pFixup;
        }

        // these have the number of a string, and get its address
        for (i = 0; i < pHeader->numResFixups; i++) {
            pFixup = (u32 *) &pResource[pResFixups[i].offset];

            pString = pStringTable;

            numStrings = 0;

            while (numStrings != *pFixup && pResource > (u8 *) pString + 3) {
                pString = &pString[strlen(pString) + 1];

                numStrings++;
            }
            *pFixup = (u32) pString;
        }
    }

    compress = pHeader->offsetToResource;

    MemBlockCompress((memHandle *) ppResBlock, compress);

    *ppResLoaded = *ppResBlock;

    return length - compress;
}

/*
================
ResFree

Frees a resource with its streamed parts
================
*/
void ResFree(void **ppResBlock)
{
    void **trouble = NULL;
    sResStreamHeader *pStreamHeader;

    pStreamHeader = *ppResBlock;
    pStreamHeader--;

    if (pStreamHeader->streamNumber != -1) {
        sStreamedRes *pStreamData = pStreamHeader->pStreamData;

        while (pStreamData->dataOffset != 0xFFFFFFFF) {
            u32 pStreamedItem = *(u32 *) pStreamData->dataOffset;

            if (!(pStreamedItem & 3)) {
                if (!ResStreamFree(*ppResBlock, (void **) pStreamData->dataOffset)) {
                    trouble = (void **) pStreamData->dataOffset;
                }
            }

            pStreamData++;
        }
    }

    if (trouble) {
        StreamGetState(pStreamHeader->streamNumber, 1, NULL);
        ResStreamFree(*ppResBlock, trouble);
        trouble = NULL;
    }

    if (pStreamHeader->streamNumber != -1) {
        sStreamedRes *pStreamData = pStreamHeader->pStreamData;

        StreamCloseSource(pStreamHeader->streamNumber);
        StreamDestroyStream(pStreamHeader->streamNumber);

        while (pStreamData->dataOffset != 0xFFFFFFFF) {
            u32 pStreamedItem = *(u32 *) pStreamData->dataOffset;

            if ((pStreamedItem & 3) != 1) {
                if (!ResStreamFree(*ppResBlock, (void **) pStreamData->dataOffset)) {
                    trouble = (void **) pStreamData->dataOffset;
                }
            }

            pStreamData++;
        }
    }

    if (trouble) {
        StreamGetState(pStreamHeader->streamNumber, 1, NULL);
        ResStreamFree(*ppResBlock, trouble);
    }

    MemBlockFree((memHandle *) &pStreamHeader);
    *ppResBlock = NULL;
}

/*
================
ResFixup

The address of a resource by its number. It is made ready first if need be
================
*/
void *ResFixup(u32 indexNum)
{
    sResClass *pResVar = &gResVar;
    sResIndex *pIndex;

    pIndex = &pResVar->pIndex[indexNum];

    if ((u32) pIndex->pResource & RES_INDEX_NOT_CONSTRUCTED) {
        ResDispatchConstructDaemon(pIndex);
    }

    return pIndex->pResource;
}

/*
================
ResCalcChecksum

The exclusive or of all words
================
*/
u32 ResCalcChecksum(u32 currentCheckSum, u32 *pData, u32 size)
{
    u32 i;
    u32 loop;

    loop = size >> 2;

    for (i = 0; i < loop; i++) {
        currentCheckSum ^= *pData;

        pData++;
    }

    return currentCheckSum;
}

/*
================
ResInstallBlock

Like ResLoadBlock, for a block that is in memory already
================
*/
bool ResInstallBlock(u8 *pRes, u32 length, void **ppResLoaded)
{
    sResClass *pResVar = &gResVar;
    sResBlock *pResBlock;
    sResHeader *pResHeader;
    sResSection *pResSection;
    sResIndex *pResIndex;
    bool bCompressed;
    bool bStream;
    u32 memLength;
    u32 checksum;
    u32 compress;
    u32 retryCount;
    u8 *pRBB;

    retryCount = 0;
    pRBB = NULL;

    *ppResLoaded = NULL;

retry:
    pResBlock = (sResBlock *) pRes;

    memLength = pResBlock->size;
    if (memLength > length) {
        memLength += 2048;
    }

    if (!MemBlockAllocHiAlign((memHandle *) &pRBB, memLength, 128)) {
        return false;
    }

    if (pResBlock->size == length) {
        memcpy(pRBB, pResBlock, length);
    } else {
        // BUG: ResDecompressBlock looks for the packed bytes 16 bytes further on
        *(sResBlock *) pRBB = *pResBlock;
        memcpy(pRBB + memLength - length, pResBlock + 1, length - sizeof(sResBlock));
    }

    pResBlock = (sResBlock *) pRBB;

    if (!ResCheckHeaders(pResBlock)) {
        goto failed;
    }

    if (pResBlock->size != length) {
        bCompressed = true;
    } else {
        bCompressed = false;
    }

    if (bCompressed) {
        pResBlock = ResDecompressBlock(pResBlock, pRBB + memLength - length, length);
        if (!((int) pResBlock & 0xFFFFFFFE)) {
            if (!pResBlock) {
                goto failed;
            } else {
                MemBlockFree((memHandle *) &pRBB);
                return false;
            }
        }
    }

    pResHeader = (sResHeader *) (pResBlock + 1);
    pResSection = (sResSection *) (pResHeader + 1);
    pResIndex = (sResIndex *) &pResSection[pResHeader->numSections];

    if (bCompressed == false) {
        checksum = ResCalcChecksum(0, (u32 *) pResHeader, (u32) (pResSection->pDataStart - 16));
        if (checksum != pResBlock->resChecksum) {
            MemBlockFree((memHandle *) &pRBB);    // BUG: freed once more at failed, then with a handle that is NULL; also below
            goto failed;
        }
    }

    checksum = ResCalcChecksum(0, (u32 *) pResHeader, 16);
    if (checksum != pResHeader->checksum) {
        MemBlockFree((memHandle *) &pRBB);
        goto failed;
    }

    compress = ResProcessResources(pResHeader, pResSection, pResIndex, &bStream);
    if (compress == 0) {
        goto failed;
    }
    goto loaded;

failed:
    MemBlockFree((memHandle *) &pRBB);
    retryCount++;
    if (retryCount % 6 == 0) {
        if (pResVar->pFnRetryCallback) {
            pResVar->pFnRetryCallback();
        }
    }
    goto retry;

loaded:
    if (pResBlock->size == compress) {
        MemBlockFree((memHandle *) &pRBB);
    } else {
        compress -= sizeof(sResStreamHeader);
        MemBlockCompress((memHandle *) &pRBB, compress);
    }

    *ppResLoaded = pRBB + sizeof(sResStreamHeader);

    {
        sResStreamHeader *pStreamHeader;

        pStreamHeader = (sResStreamHeader *) pRBB;

        pStreamHeader->pLastFileRequested = NULL;
        pStreamHeader->lastRequestAddress = 0;
        pStreamHeader->pStreamData = NULL;
        pStreamHeader->streamNumber = -1;
    }

    return true;
}

/*
================
ResInstallBlockStatic

Makes a block ready where it stands. The header for streams takes the end of the part that isn't needed any more
================
*/
bool ResInstallBlockStatic(u8 *pRes, void **ppResLoaded)
{
    sResBlock *pResBlock;
    sResHeader *pResHeader;
    sResSection *pResSection;
    sResIndex *pResIndex;
    bool bStream;
    u32 checksum;
    u32 compress;
    u8 *pRBB;

    pRBB = pRes;

    *ppResLoaded = NULL;

    pResBlock = (sResBlock *) pRBB;

    ResCheckHeaders(pResBlock);

    pResHeader = (sResHeader *) (pResBlock + 1);
    pResSection = (sResSection *) (pResHeader + 1);
    pResIndex = (sResIndex *) &pResSection[pResHeader->numSections];

    // BUG: goes on with a damaged block, and frees memory that may not be the heap's
    checksum = ResCalcChecksum(0, (u32 *) pResHeader, (u32) (pResSection->pDataStart - 16));
    if (checksum != pResBlock->resChecksum) {
        MemBlockFree((memHandle *) &pRBB);
    }

    checksum = ResCalcChecksum(0, (u32 *) pResHeader, 16);
    if (checksum != pResHeader->checksum) {
        MemBlockFree((memHandle *) &pRBB);
    }

    compress = ResProcessResources(pResHeader, pResSection, pResIndex, &bStream);

    *ppResLoaded = pRBB + compress;

    {
        sResStreamHeader *pStreamHeader;

        pStreamHeader = (sResStreamHeader *) (pRBB + (compress - sizeof(sResStreamHeader)));

        pStreamHeader->pLastFileRequested = NULL;
        pStreamHeader->lastRequestAddress = 0;
        pStreamHeader->pStreamData = NULL;
        pStreamHeader->streamNumber = -1;
    }

    return true;
}
