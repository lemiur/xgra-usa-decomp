// StringTable.c -- the texts of each language, by number

#include "common.h"

sStringTableData gStringTableVar;
static char gErrorNotFound[32];

/*
================
StringTableFixUpCharacters

Puts plain apostrophes into the English texts
================
*/
void StringTableFixUpCharacters(sStringTable *pStringTable)
{
    char *pString;
    int language;
    int firstId;
    int lastId;
    int ids;
    int index;

    language = pStringTable->language;
    firstId = pStringTable->firstId;
    lastId = pStringTable->lastId;

    if (language == LANGUAGE_ENGLISH) {
        for (ids = firstId; ids <= lastId; ids++) {
            index = ids - firstId;
            pString = pStringTable->pStringTable[index];
            while (*pString) {
                // the curved apostrophe of Windows
                if (*pString == '\x92') {
                    *pString = '\'';
                }
                pString++;
            }
        }
    }
}

/*
================
StringTableAdd

Adds a table with texts of a language. False if it is damaged, or has numbers that are there already
================
*/
bool StringTableAdd(sStringTable *pNewStringTable)
{
    sStringTable *pST;
    sStringTable **ppST;
    char *pString;
    int language;
    int firstId;
    int lastId;
    int ids;
    int index;

    language = pNewStringTable->language;
    firstId = pNewStringTable->firstId;
    lastId = pNewStringTable->lastId;

    for (ids = firstId; ids <= lastId; ids++) {
        index = ids - firstId;
        pString = pNewStringTable->pStringTable[index];
        // the table's own texts stand between it and its list of pointers
        if ((int) pString < (int) (pNewStringTable + 1) || (int) pString > (int) pNewStringTable->pStringTable) {
            return false;
        }
    }

    ppST = &gStringTableVar.pLang[language];
    pST = *ppST;
    while (pST) {
        if (pST == pNewStringTable) {
            return false;
        }

        // no number may be in two tables
        if ((firstId <= pST->firstId && lastId >= pST->firstId) || (firstId >= pST->firstId && lastId <= pST->lastId)
                || (firstId <= pST->lastId && lastId >= pST->lastId) || (firstId <= pST->firstId && lastId >= pST->lastId)) {
            return false;
        }

        ppST = &pST->pNext;
        pST = *ppST;
    }

    *ppST = pNewStringTable;
    pNewStringTable->pNext = NULL;

    StringTableFixUpCharacters(pNewStringTable);

    return true;
}

/*
================
StringTableRemove

Takes a table out again. False if it isn't there
================
*/
bool StringTableRemove(sStringTable *pToFreeStringTable)
{
    sStringTable *pST;
    sStringTable **ppST;
    int language;

    language = pToFreeStringTable->language;

    ppST = &gStringTableVar.pLang[language];
    pST = *ppST;
    while (pST) {
        if (pST == pToFreeStringTable) {
            *ppST = pST->pNext;
            pST->pNext = NULL;
            return true;
        }

        ppST = &pST->pNext;
        pST = *ppST;
    }

    return false;
}

/*
================
StringTableSetLanguage

Sets the language, and returns the old one
================
*/
int StringTableSetLanguage(int language)
{
    int oldLang;

    oldLang = gStringTableVar.activeLanguage;
    gStringTableVar.activeLanguage = language;

    return oldLang;
}

/*
================
StringTableGetStringEx

The text of a number in a language, or one that says it wasn't found
================
*/
char *StringTableGetStringEx(int ids, int language)
{
    sStringTable *pST;
    char *pString;
    int index;

    pST = gStringTableVar.pLang[language];
    while (pST) {
        if (pST->firstId <= ids && pST->lastId >= ids) {
            index = ids - pST->firstId;
            pString = pST->pStringTable[index];
            return pString;
        }

        pST = pST->pNext;
    }

    sprintf(gErrorNotFound, "Txt %d Not Found", ids);

    return gErrorNotFound;
}

/*
================
StringTableGetString

The text of a number
================
*/
char *StringTableGetString(int ids)
{
    return StringTableGetStringEx(ids, gStringTableVar.activeLanguage);
}

/*
================
StringTableGetUnicodeString

The text of a number in Unicode. Returns its length with the 0 at the end, or 0 if there was no room
================
*/
int StringTableGetUnicodeString(int ids, unsigned short *pUnicodeStringOut, int unicodeLen)
{
    char *pstr;

    pstr = StringTableGetStringEx(ids, gStringTableVar.activeLanguage);
    if (!pstr) {
        *pUnicodeStringOut = 0;
        return 0;
    }
    return MBSToUnicode(pstr, pUnicodeStringOut, unicodeLen);
}
