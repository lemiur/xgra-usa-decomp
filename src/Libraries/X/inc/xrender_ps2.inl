// xrender_ps2.inl -- packets of registers, and copies for the data that goes to vector unit 1

#ifndef XRENDER_PS2_INL
#define XRENDER_PS2_INL

#include "xlibvu0_ps2.inl"
#include "xdma_ps2.inl"
#include "xmem_ps2.inl"

/*
================
XRenderCopyMatrix

Copies a matrix, whatever the types of the pointers are
================
*/
// our name
static inline void XRenderCopyMatrix(void *m0, void *m1)
{
    XVu0CopyMatrix(m0, m1);
}

#endif
