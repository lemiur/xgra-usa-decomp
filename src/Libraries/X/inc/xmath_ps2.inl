// xmath_ps2.inl -- the matrices on top of the stacks

#ifndef XMATH_PS2_INL
#define XMATH_PS2_INL

/*
================
XGetModel

The matrix from the model to the world
================
*/
static inline sceVu0FMATRIX *XGetModel(void)
{
    sXMathClass *pXMath = &gXMathClass;

    return &pXMath->stack[X_MODEL][pXMath->currDepth[X_MODEL]];
}

/*
================
XGetView

The matrix from the world to the camera
================
*/
static inline sceVu0FMATRIX *XGetView(void)
{
    sXMathClass *pXMath = &gXMathClass;

    return &pXMath->stack[X_VIEW][pXMath->currDepth[X_VIEW]];
}

/*
================
XGetTexture

The matrix for the texture coordinates of a pass
================
*/
static inline sceVu0FMATRIX *XGetTexture(s32 pass)
{
    sXMathClass *pXMath = &gXMathClass;

    return &pXMath->stack[X_TEXTURE0 + pass][pXMath->currDepth[X_TEXTURE0 + pass]];
}

#endif
