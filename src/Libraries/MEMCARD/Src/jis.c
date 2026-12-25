// jis.c -- converts text between ASCII and the Japanese code of the memory card's browser

#include "common.h"

static u16 gAsciiToJISTable[] = {
    0x8140, 0x8149, 0x8168, 0x8194, 0x8190, 0x8193, 0x8195, 0x8166, 0x8169, 0x816A, 0x8196, 0x817B, 0x8143, 0x817C,
    0x8144, 0x815E, 0x824F, 0x8250, 0x8251, 0x8252, 0x8253, 0x8254, 0x8255, 0x8256, 0x8257, 0x8258, 0x8146, 0x8147,
    0x8171, 0x8181, 0x8172, 0x8148, 0x8197, 0x8260, 0x8261, 0x8262, 0x8263, 0x8264, 0x8265, 0x8266, 0x8267, 0x8268,
    0x8269, 0x826A, 0x826B, 0x826C, 0x826D, 0x826E, 0x826F, 0x8270, 0x8271, 0x8272, 0x8273, 0x8274, 0x8275, 0x8276,
    0x8277, 0x8278, 0x8279, 0x816D, 0x818F, 0x816E, 0x814F, 0x8151, 0x8165, 0x8281, 0x8282, 0x8283, 0x8284, 0x8285,
    0x8286, 0x8287, 0x8288, 0x8289, 0x828A, 0x828B, 0x828C, 0x828D, 0x828E, 0x828F, 0x8290, 0x8291, 0x8292, 0x8293,
    0x8294, 0x8295, 0x8296, 0x8297, 0x8298, 0x8299, 0x829A, 0x816F, 0x8162, 0x8170, 0x8150, 0x0000
};

/*
================
JISStringToASCII

Converts a text to ASCII. The length is that of the output, with the 0 at the end
================
*/
void JISStringToASCII(u16 *pJIS, char *pASCII, s32 asciiLength)
{
    u8 *pString = (u8 *) pJIS;
    u8 character;
    u16 jis;
    s32 space;

    space = asciiLength;

    do {
        if (space-- >= 2) {
            character = *pString;
        } else {
            character = 0;
        }

        if (character > 0x80) {
            jis = (character << 8) | pString[1];

            *pASCII++ = JISToASCII(jis);

            pString += 2;
        } else {
            *pASCII++ = character;

            pString++;
        }
    } while (character);

    if (space > 0) {
        *pASCII = '\0';
    }
}

/*
================
ASCIIStringToJISPadded

Converts a text to Shift-JIS, and fills it up with spaces to its length. There is no 0 at the end
================
*/
void ASCIIStringToJISPadded(char *pASCII, u16 *pJIS, s32 jisLength)
{
    s32 space;
    u16 jis;

    space = jisLength;

    while (*pASCII && space) {
        jis = ASCIIToJIS(*pASCII++);
        jis = ((jis & 0xFF) << 8) | ((jis & 0xFF00) >> 8);
        *pJIS++ = jis;
        space--;
    }

    jis = ASCIIToJIS(' ');
    jis = ((jis & 0xFF) << 8) | ((jis & 0xFF00) >> 8);
    while (space) {
        *pJIS++ = jis;
        space--;
    }
}

/*
================
ASCIIStringToJIS

Converts a text to Shift-JIS. There is no 0 at the end if it has just this length
================
*/
void ASCIIStringToJIS(char *pASCII, u16 *pJIS, s32 jisLength)
{
    u16 jis;
    s32 space;

    space = jisLength;

    while (*pASCII && space) {
        jis = ASCIIToJIS(*pASCII++);
        jis = ((jis & 0xFF) << 8) | ((jis & 0xFF00) >> 8);
        *pJIS++ = jis;
        space--;
    }

    if (space > 0) {
        *pJIS = 0;
    }
}

/*
================
JISToASCII

The ASCII character of one in Shift-JIS, or a question mark
================
*/
char JISToASCII(u16 jis)
{
    u16 *p;
    char ascii;

    p = gAsciiToJISTable;
    ascii = ' ';

    while (*p) {
        if (*p == jis) {
            return ascii;
        }
        ascii++;
        p++;
    }

    return '?';
}

/*
================
ASCIIToJIS

The Shift-JIS character of one in ASCII, or 0
================
*/
u16 ASCIIToJIS(u8 asciiCode)
{
    if (asciiCode >= ' ' && asciiCode < 0x80) {
        return gAsciiToJISTable[asciiCode - ' '];
    } else {
        return 0;
    }
}
