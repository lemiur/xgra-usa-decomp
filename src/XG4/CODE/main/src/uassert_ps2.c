// uassert_ps2.c -- prints failed asserts and warnings

#include "common.h"

sUAssertClass gUAssertVar;

/*
================
UAssert

Prints an expression that isn't true, with its place in the source
================
*/
int UAssert(char *pExpression, char *pFilename, unsigned int lineNum)
{
    printf("\n\nASSERT failed\n\nExpression: %s\n\nFile: %s, Line: %u\n\n", pExpression, pFilename, lineNum);

    return 1;
}

/*
================
UAssertText

The same with a text
================
*/
int UAssertText(char *pExpression, char *pText, char *pFilename, unsigned int lineNum)
{
    printf("\n\n%s\n\nExpression: %s\n\nFile: %s, Line: %u\n\n", pText, pExpression, pFilename, lineNum);

    return 1;
}

/*
================
UWarningMsg

Prints a warning with its place in the source
================
*/
void UWarningMsg(char *pMessage, char *pFilename, unsigned int lineNum)
{
    printf("WARNING - %s, File: %s, Line: %u\n", pMessage, pFilename, lineNum);
}
