// cardslot.c -- saved games and settings in the slots of a memory card

#include "common.h"
#include "maths/inc/maths.h"

sCardSlotClass gCardSlotVar;

/*
================
CardSlotInit

Gets the memory for all that a save has: the settings, and the slots with a game in each
================
*/
void CardSlotInit(u32 configSize, u32 slotSize, u32 numSlots)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    u32 card;

    pCardSlotVar->configSize = configSize;
    pCardSlotVar->slotSize = slotSize;
    pCardSlotVar->numSlots = numSlots;
    pCardSlotVar->cardSlotSize = slotSize * numSlots + configSize;

    for (card = 0; card < MEMCARD_MAX_CARDS; card++) {
        pCardSlotVar->cardState[card] = MEMCARD_RESULT_NOT_READY;
    }

    pCardSlotVar->bCheckingCard = false;
    pCardSlotVar->cardToCheck = 0;
    pCardSlotVar->pSlotData = NULL;

    // four bytes more, for the checksum that MemCardResultDoSaveFile puts behind the data
    MemBlockAllocLo((memHandle *) &pCardSlotVar->pSlotData, pCardSlotVar->cardSlotSize + 4);
    MemBlockSet32(pCardSlotVar->pSlotData, 0, pCardSlotVar->cardSlotSize + 4);
}

/*
================
CardSlotTerm

Frees that memory
================
*/
void CardSlotTerm(void)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;

    MemBlockFree((memHandle *) &pCardSlotVar->pSlotData);
}

/*
================
CardSlotDeleteFile

Starts to delete the save. CardSlotGetResult says when it is done, as for the others here
================
*/
eMemCardResult CardSlotDeleteFile(s32 cardId)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    sMemCardFileData *pFileData;

    CardSlotWaitTillReady();

    pFileData = &pCardSlotVar->fileData;

    pFileData->slotNo = cardId;
    pFileData->pGameData = NULL;
    pFileData->dataSize = 0;

    pFileData->filename[0] = '\0';
    pFileData->dirname[0] = '\0';

    strcat(pFileData->filename, gpMemCardSaveIconRes->productCode);
    strcat(pFileData->dirname, gpMemCardSaveIconRes->productCode);

    return MemCardFileDelete((s32) pFileData, NULL);
}

/*
================
ScriptFnCardSlotDeleteFile

Script function: CardSlotDeleteFile
================
*/
eMemCardResult ScriptFnCardSlotDeleteFile(sScriptParameters *pParams)
{
    return CardSlotDeleteFile(0);
}

/*
================
ScriptFnCardSlotReset

Script function: CardSlotReset
================
*/
void ScriptFnCardSlotReset(sScriptParameters *pParams)
{
    CardSlotReset();
}

/*
================
CardSlotReset

Clears the settings and all slots in the memory
================
*/
void CardSlotReset(void)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;

    MemBlockSet32(pCardSlotVar->pSlotData, 0, pCardSlotVar->cardSlotSize);
}

/*
================
ScriptFnCardSlotGetResult

Script function: CardSlotGetResult
================
*/
eMemCardResult ScriptFnCardSlotGetResult(sScriptParameters *pParams)
{
    return CardSlotGetResult();
}

/*
================
CardSlotGetResult

The result of what was started, or MEMCARD_RESULT_NOT_READY
================
*/
eMemCardResult CardSlotGetResult(void)
{
    eMemCardResult result;

    if (!MemCardGetResult(&result)) {
        result = MEMCARD_RESULT_NOT_READY;
    }

    return result;
}

/*
================
ScriptFnCardSlotGetState

Script function: CardSlotGetState
================
*/
eMemCardResult ScriptFnCardSlotGetState(sScriptParameters *pParams)
{
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];

    return CardSlotGetState(cardId);
}

/*
================
CardSlotGetState

Looks at a card without waiting, and gives the state that is known now
================
*/
eMemCardResult CardSlotGetState(u32 cardId)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    eMemCardResult result;

    if (pCardSlotVar->bCheckingCard) {
        if (MemCardGetResult(&result)) {
            pCardSlotVar->cardState[pCardSlotVar->cardToCheck] = result;
            pCardSlotVar->bCheckingCard = false;
        }
    } else {
        pCardSlotVar->cardToCheck = cardId;

        if (MemCardGetState(cardId, NULL)) {
            pCardSlotVar->bCheckingCard = true;
            pCardSlotVar->cardState[pCardSlotVar->cardToCheck] = MEMCARD_RESULT_NOT_READY;
        }
    }

    return pCardSlotVar->cardState[cardId];
}

/*
================
ScriptFnCardSlotFindSavedGame

Script function: CardSlotFindSavedGame
================
*/
eMemCardResult ScriptFnCardSlotFindSavedGame(sScriptParameters *pParams)
{
    u32 cardId = pParams->uParameters.scInt[0];

    return CardSlotFindSavedGame(cardId);
}

/*
================
CardSlotFindSavedGame

Starts to look for a save
================
*/
eMemCardResult CardSlotFindSavedGame(u32 cardId)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    sMemCardFileData *pFileData;

    CardSlotWaitTillReady();

    pFileData = &pCardSlotVar->fileData;

    pFileData->slotNo = cardId;
    pFileData->pGameData = pCardSlotVar->pSlotData;
    pFileData->dataSize = pCardSlotVar->cardSlotSize;

    strcpy(pFileData->dirname, gpMemCardSaveIconRes->productCode);
    strcpy(pFileData->filename, gpMemCardSaveIconRes->productCode);

    if (MemCardSaveExists((s32) pFileData, NULL)) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_FAILED;
}

/*
================
ScriptFnCardSlotCheckFreeSpace

Script function: CardSlotCheckFreeSpace
================
*/
eMemCardResult ScriptFnCardSlotCheckFreeSpace(sScriptParameters *pParams)
{
    u32 cardId = pParams->uParameters.scInt[0];

    return CardSlotCheckFreeSpace(cardId);
}

/*
================
CardSlotCheckFreeSpace

Whether a save fits on the card
================
*/
eMemCardResult CardSlotCheckFreeSpace(u32 cardId)
{
    if (gpMemCardSaveIconRes->pSaveIcons[0]->saveSize <= gMemCardVar.card[cardId].free) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_NOT_READY;
}

/*
================
ScriptFnCardSlotFormatCard

Script function: CardSlotFormatCard
================
*/
eMemCardResult ScriptFnCardSlotFormatCard(sScriptParameters *pParams)
{
    u32 cardId = pParams->uParameters.scInt[0];

    return CardSlotFormatCard(cardId);
}

/*
================
CardSlotFormatCard

Starts to format a card
================
*/
eMemCardResult CardSlotFormatCard(u32 cardId)
{
    CardSlotWaitTillReady();

    if (MemCardFormat(cardId, NULL)) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_FAILED;
}

/*
================
CardSlotUnFormatCard

Starts to take the format from a card
================
*/
eMemCardResult CardSlotUnFormatCard(u32 cardId)
{
    CardSlotWaitTillReady();

    if (MemCardUnFormat(cardId, NULL)) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_FAILED;
}

/*
================
ScriptFnCardSlotGetSaveInfo

Script function: CardSlotGetSaveInfo
================
*/
eMemCardResult ScriptFnCardSlotGetSaveInfo(sScriptParameters *pParams)
{
    char *pSaveInfo;
    u32 slotNum;
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];
    slotNum = pParams->uParameters.scInt[1];
    pSaveInfo = (char *) pParams->uParameters.scInt[2];

    return CardSlotGetSaveInfo(cardId, slotNum, pSaveInfo);
}

/*
================
CardSlotGetSaveInfo

Copies the game of a slot from the memory
================
*/
eMemCardResult CardSlotGetSaveInfo(u32 cardId, u32 slotNum, char *pSaveInfo)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    char *pSlotAddr;
    u32 slotOffset;

    slotOffset = slotNum * pCardSlotVar->slotSize + pCardSlotVar->configSize;

    pSlotAddr = pCardSlotVar->pSlotData + slotOffset;

    memcpy(pSaveInfo, pSlotAddr, pCardSlotVar->slotSize);

    return MEMCARD_RESULT_READY;
}

/*
================
CardSlotGetSaveInfoPtr

Where the game of a slot is in the memory
================
*/
void *CardSlotGetSaveInfoPtr(u32 cardId, u32 slotNum, char *pUnused)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    void *pSlotAddr;
    u32 slotOffset;

    slotOffset = slotNum * pCardSlotVar->slotSize + pCardSlotVar->configSize;

    pSlotAddr = pCardSlotVar->pSlotData + slotOffset;

    return pSlotAddr;
}

/*
================
ScriptFnCardSlotSaveGame

Script function: CardSlotSaveGame
================
*/
eMemCardResult ScriptFnCardSlotSaveGame(sScriptParameters *pParams)
{
    char *pGameData;
    u32 slotNum;
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];
    slotNum = pParams->uParameters.scInt[1];
    pGameData = (char *) pParams->uParameters.scInt[2];

    return CardSlotSaveGame(cardId, slotNum, pGameData);
}

/*
================
CardSlotSaveGame

Puts a game into a slot, and starts to write the save
================
*/
eMemCardResult CardSlotSaveGame(u32 cardId, u32 slotNum, char *pGameData)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    sMemCardFileData *pFileData;
    char *pSlotAddr;
    u32 slotOffset;

    pFileData = &pCardSlotVar->fileData;

    CardSlotWaitTillReady();

    slotOffset = slotNum * pCardSlotVar->slotSize + pCardSlotVar->configSize;

    pSlotAddr = pCardSlotVar->pSlotData + slotOffset;

    memcpy(pSlotAddr, pGameData, pCardSlotVar->slotSize);

    pFileData->slotNo = cardId;
    pFileData->pGameData = pCardSlotVar->pSlotData;
    pFileData->dataSize = pCardSlotVar->cardSlotSize;

    if (CardSlotFindSavedGame(cardId) == MEMCARD_RESULT_FAILED) {
        pFileData->overwriteExistingSave = false;
        return MEMCARD_RESULT_FAILED;
    }

    {
        eMemCardResult result;

        do {
            result = CardSlotGetResult();
        } while (result == MEMCARD_RESULT_NOT_READY);

        if (result == MEMCARD_RESULT_READY) {
            pFileData->overwriteExistingSave = true;
        } else {
            pFileData->overwriteExistingSave = false;
        }
    }

    strcpy(pFileData->dirname, gpMemCardSaveIconRes->productCode);
    strcpy(pFileData->filename, gpMemCardSaveIconRes->productCode);

    if (MemCardFileSave((s32) pFileData, NULL)) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_FAILED;
}

/*
================
ScriptFnCardSlotSaveGameAndConfig

Script function: CardSlotSaveGameAndConfig
================
*/
eMemCardResult ScriptFnCardSlotSaveGameAndConfig(sScriptParameters *pParams)
{
    char *pConfigData;
    char *pGameData;
    u32 slotNum;
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];
    slotNum = pParams->uParameters.scInt[1];
    pGameData = (char *) pParams->uParameters.scInt[2];
    pConfigData = (char *) pParams->uParameters.scInt[3];

    return CardSlotSaveGameAndConfig(cardId, slotNum, pGameData, pConfigData, false);
}

/*
================
CardSlotSaveGameAndConfig

Puts a game into a slot and the settings in front, and starts to write the save. Either of the two may be NULL
================
*/
eMemCardResult CardSlotSaveGameAndConfig(u32 cardId, u32 slotNum, char *pGameData, char *pConfigData, BOOL fileExists)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    sMemCardFileData *pFileData;
    char *pSlotAddr;
    u32 slotOffset;

    CardSlotWaitTillReady();

    if (pConfigData) {
        memcpy(pCardSlotVar->pSlotData, pConfigData, pCardSlotVar->configSize);
    }

    slotOffset = slotNum * pCardSlotVar->slotSize + pCardSlotVar->configSize;

    pSlotAddr = pCardSlotVar->pSlotData + slotOffset;

    if (pGameData) {
        memcpy(pSlotAddr, pGameData, pCardSlotVar->slotSize);
    }

    pFileData = &pCardSlotVar->fileData;

    pFileData->slotNo = cardId;
    pFileData->pGameData = pCardSlotVar->pSlotData;
    pFileData->dataSize = pCardSlotVar->cardSlotSize;
    pFileData->overwriteExistingSave = fileExists;

    strcpy(pFileData->dirname, gpMemCardSaveIconRes->productCode);
    strcpy(pFileData->filename, gpMemCardSaveIconRes->productCode);

    if (MemCardFileSave((s32) pFileData, NULL)) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_FAILED;
}

/*
================
CardSlotGameLoaded

Whether there is a game in a slot: its first word is not 0 then
================
*/
BOOL CardSlotGameLoaded(u32 cardId, u32 slotNum)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    u32 *pSlotData;
    u32 slotOffset;

    slotOffset = slotNum * pCardSlotVar->slotSize + pCardSlotVar->configSize;

    pSlotData = (u32 *) (pCardSlotVar->pSlotData + slotOffset);

    return *pSlotData;
}

/*
================
ScriptFnCardSlotLoad

Script function: CardSlotLoad
================
*/
eMemCardResult ScriptFnCardSlotLoad(sScriptParameters *pParams)
{
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];

    return CardSlotLoad(cardId);
}

/*
================
CardSlotLoad

Starts to read the save into the memory
================
*/
eMemCardResult CardSlotLoad(u32 cardId)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    sMemCardFileData *pFileData;

    CardSlotWaitTillReady();

    pFileData = &pCardSlotVar->fileData;

    pFileData->slotNo = cardId;
    pFileData->pGameData = pCardSlotVar->pSlotData;
    pFileData->dataSize = pCardSlotVar->cardSlotSize;

    strcpy(pFileData->dirname, gpMemCardSaveIconRes->productCode);
    strcpy(pFileData->filename, gpMemCardSaveIconRes->productCode);

    if (MemCardFileLoad((s32) pFileData, NULL)) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_FAILED;
}

/*
================
ScriptFnCardSlotLoadGame

Script function: CardSlotLoadGame
================
*/
eMemCardResult ScriptFnCardSlotLoadGame(sScriptParameters *pParams)
{
    char *pGameData;
    u32 slotNum;
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];
    slotNum = pParams->uParameters.scInt[1];
    pGameData = (char *) pParams->uParameters.scInt[2];

    return CardSlotLoadGame(cardId, slotNum, pGameData);
}

/*
================
CardSlotLoadGame

Copies the game of a slot from the memory, after CardSlotLoad
================
*/
eMemCardResult CardSlotLoadGame(u32 cardId, u32 slotNum, char *pGameData)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    char *pSlotAddr;
    u32 slotOffset;

    slotOffset = slotNum * pCardSlotVar->slotSize + pCardSlotVar->configSize;

    pSlotAddr = pCardSlotVar->pSlotData + slotOffset;

    memcpy(pGameData, pSlotAddr, pCardSlotVar->slotSize);

    return MEMCARD_RESULT_READY;
}

/*
================
ScriptFnCardSlotSaveConfig

Script function: CardSlotSaveConfig
================
*/
eMemCardResult ScriptFnCardSlotSaveConfig(sScriptParameters *pParams)
{
    char *pConfigData;
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];
    pConfigData = (char *) pParams->uParameters.scInt[1];

    return CardSlotSaveConfig(cardId, pConfigData);
}

/*
================
CardSlotSaveConfig

Takes over the settings, and starts to write the save
================
*/
eMemCardResult CardSlotSaveConfig(u32 cardId, char *pConfigData)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    sMemCardFileData *pFileData;
    char *pConfigAddr;

    CardSlotWaitTillReady();

    pConfigAddr = pCardSlotVar->pSlotData;

    memcpy(pConfigAddr, pConfigData, pCardSlotVar->configSize);

    pFileData = &pCardSlotVar->fileData;

    pFileData->slotNo = cardId;
    pFileData->pGameData = pCardSlotVar->pSlotData;
    pFileData->dataSize = pCardSlotVar->cardSlotSize;

    strcpy(pFileData->dirname, gpMemCardSaveIconRes->productCode);
    strcpy(pFileData->filename, gpMemCardSaveIconRes->productCode);

    if (MemCardFileSave((s32) pFileData, NULL)) {
        return MEMCARD_RESULT_READY;
    }

    return MEMCARD_RESULT_FAILED;
}

/*
================
ScriptFnCardSlotLoadConfig

Script function: CardSlotLoadConfig
================
*/
eMemCardResult ScriptFnCardSlotLoadConfig(sScriptParameters *pParams)
{
    char *pConfigData;
    u32 cardId;

    cardId = pParams->uParameters.scInt[0];
    pConfigData = (char *) pParams->uParameters.scInt[1];

    return CardSlotLoadConfig(cardId, pConfigData);
}

/*
================
CardSlotLoadConfig

Copies the settings from the memory, after CardSlotLoad
================
*/
eMemCardResult CardSlotLoadConfig(u32 cardId, char *pConfigData)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    char *pConfigAddr;

    pConfigAddr = pCardSlotVar->pSlotData;

    memcpy(pConfigData, pConfigAddr, pCardSlotVar->configSize);

    return MEMCARD_RESULT_READY;
}

/*
================
CardSlotWaitTillReady

Waits until CardSlotGetState has its answer
================
*/
void CardSlotWaitTillReady(void)
{
    sCardSlotClass *pCardSlotVar = &gCardSlotVar;
    eMemCardResult result;

    if (pCardSlotVar->bCheckingCard) {
        while (!MemCardGetResult(&result)) {
        }
        pCardSlotVar->bCheckingCard = false;
    }
}
