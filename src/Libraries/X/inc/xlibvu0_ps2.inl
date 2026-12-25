// xlibvu0_ps2.inl -- vectors and matrices with vector unit 0, after Sony's libvu0

#ifndef XLIBVU0_PS2_INL
#define XLIBVU0_PS2_INL

/*
================
XVu0ApplyMatrix

v0 = m0 * v1
================
*/
static inline void XVu0ApplyMatrix(float *v0, float (*m0)[4], float *v1)
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "lqc2         vf5, 0x10(%1)\n"
        "lqc2         vf6, 0x20(%1)\n"
        "lqc2         vf7, 0x30(%1)\n"
        "lqc2         vf8, 0x00(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x00(%0)\n"
        : : "r"(v0), "r"(m0), "r"(v1));
}

/*
================
XVu0MulMatrix

m0 = m1 * m2
================
*/
static inline void XVu0MulMatrix(float (*m0)[4], float (*m1)[4], float (*m2)[4])
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "lqc2         vf5, 0x10(%1)\n"
        "lqc2         vf6, 0x20(%1)\n"
        "lqc2         vf7, 0x30(%1)\n"
        "lqc2         vf8, 0x00(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x00(%0)\n"
        "lqc2         vf8, 0x10(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x10(%0)\n"
        "lqc2         vf8, 0x20(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x20(%0)\n"
        "lqc2         vf8, 0x30(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x30(%0)\n"
        : : "r"(m0), "r"(m1), "r"(m2));
}

/*
================
XVu0TranslateMatrix

Moves a matrix by v0
================
*/
static inline void XVu0TranslateMatrix(float (*m0)[4], float *v0)
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%0)\n"
        "lqc2         vf5, 0x10(%0)\n"
        "lqc2         vf6, 0x20(%0)\n"
        "lqc2         vf7, 0x30(%0)\n"
        "lqc2         vf8, 0x00(%1)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "sqc2         vf9, 0x30(%0)\n"
        : : "r"(m0), "r"(v0));
}

/*
================
XVu0MulMatrixNegY

m0 = m1 * m2, with y upside down
================
*/
static inline void XVu0MulMatrixNegY(float (*m0)[4], float (*m1)[4], float (*m2)[4])
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "lqc2         vf8, 0x00(%2)\n"
        "lqc2         vf5, 0x10(%1)\n"
        "lqc2         vf6, 0x20(%1)\n"
        "lqc2         vf7, 0x30(%1)\n"
        "sqc2         vf0, 0x00(%0)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "lqc2         vf8, 0x10(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vsub.y       vf9, vf0, vf9\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "sqc2         vf9, 0x00(%0)\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "lqc2         vf8, 0x20(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vsub.y       vf9, vf0, vf9\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "sqc2         vf9, 0x10(%0)\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "lqc2         vf8, 0x30(%2)\n"
        "vmulax.xyzw  ACC, vf4, vf8x\n"
        "vmadday.xyzw ACC, vf5, vf8y\n"
        "vsub.y       vf9, vf0, vf9\n"
        "vmaddaz.xyzw ACC, vf6, vf8z\n"
        "sqc2         vf9, 0x20(%0)\n"
        "vmaddw.xyzw  vf9, vf7, vf8w\n"
        "vsub.y       vf9, vf0, vf9\n"
        "sqc2         vf9, 0x30(%0)\n"
        : : "r"(m0), "r"(m1), "r"(m2));
}

/*
================
XVu0SubVector

v0 = v1 - v2
================
*/
static inline void XVu0SubVector(float *v0, float *v1, float *v2)
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "lqc2         vf5, 0x00(%2)\n"
        "vsub.xyzw    vf6, vf4, vf5\n"
        "sqc2         vf6, 0x00(%0)\n"
        : : "r"(v0), "r"(v1), "r"(v2));
}

/*
================
XVu0ScaleVector

v0 = v1 * t
================
*/
static inline void XVu0ScaleVector(float *v0, float *v1, float t)
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "mfc1         $8, %2\n"
        "qmtc2        $8, vf5\n"
        "vmulx.xyzw   vf6, vf4, vf5x\n"
        "sqc2         vf6, 0x00(%0)\n"
        : : "r"(v0), "r"(v1), "f"(t) : "$8");
}

/*
================
XVu0CopyVector

Copies a vector
================
*/
static inline void XVu0CopyVector(float *v0, float *v1)
{
    __asm__ __volatile__(
        "lq           $6, 0x00(%1)\n"
        "sq           $6, 0x00(%0)\n"
        : : "r"(v0), "r"(v1) : "$6");
}

/*
================
XVu0CopyMatrix

Copies a matrix
================
*/
static inline void XVu0CopyMatrix(float (*m0)[4], float (*m1)[4])
{
    __asm__ __volatile__(
        "lq           $6, 0x00(%1)\n"
        "lq           $7, 0x10(%1)\n"
        "lq           $8, 0x20(%1)\n"
        "lq           $9, 0x30(%1)\n"
        "sq           $6, 0x00(%0)\n"
        "sq           $7, 0x10(%0)\n"
        "sq           $8, 0x20(%0)\n"
        "sq           $9, 0x30(%0)\n"
        : : "r"(m0), "r"(m1) : "$6", "$7", "$8", "$9");
}

/*
================
XVu0FTOI4Vector

Whole numbers with 4 bits for the fraction, as the GS wants them
================
*/
static inline void XVu0FTOI4Vector(int *v0, float *v1)
{
    __asm__ __volatile__(
        "lqc2         vf4, 0x00(%1)\n"
        "vftoi4.xyzw  vf5, vf4\n"
        "sqc2         vf5, 0x00(%0)\n"
        : : "r"(v0), "r"(v1));
}

/*
================
XVu0UnitMatrix

Sets a matrix to the identity
================
*/
static inline void XVu0UnitMatrix(float (*m0)[4])
{
    __asm__ __volatile__(
        "vmr32.xyzw   vf5, vf0\n"
        "vmr32.xyzw   vf6, vf5\n"
        "vmr32.xyzw   vf7, vf6\n"
        "sqc2         vf0, 0x30(%0)\n"
        "sqc2         vf5, 0x20(%0)\n"
        "sqc2         vf6, 0x10(%0)\n"
        "sqc2         vf7, 0x00(%0)\n"
        : : "r"(m0));
}

/*
================
XVu0LightColorMatrix

Puts the colours of three lights and the ambient light into a matrix
================
*/
static inline void XVu0LightColorMatrix(float (*m)[4], float *c0, float *c1, float *c2, float *a)
{
    XVu0CopyVector((float *) m, c0);
    XVu0CopyVector(m[1], c1);
    XVu0CopyVector(m[2], c2);
    XVu0CopyVector(m[3], a);
}

#endif
