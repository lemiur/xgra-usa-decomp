// xmem_ps2.inl -- memory for one frame

#ifndef XMEM_PS2_INL
#define XMEM_PS2_INL

/*
================
XMemAlloc

Memory that is good until the frame is drawn. Nothing checks here whether there is enough
================
*/
static inline void *XMemAlloc(s32 size)
{
    sXClass *pXClass = &gXClass;
    void *pData;

    __asm__("pref 0, 0(%0)" : : "r"(pXClass->pNextSpace));
    size += 15;
    size &= ~0xF;
    pData = pXClass->pNextSpace;
    pXClass->pNextSpace = (u8 *) ((int) pData + size);
    return pData;
}

#endif
