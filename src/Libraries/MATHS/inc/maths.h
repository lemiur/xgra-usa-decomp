// maths.h -- float functions

#ifndef MATHS_H
#define MATHS_H

/*
================
Math_FToLTrunc

A whole number from a float, without its fraction
================
*/
static inline u32 Math_FToLTrunc(f32 f)
{
    return (unsigned int) f;
}

/*
================
Math_Fabs

The value without its sign
================
*/
static inline f32 Math_Fabs(f32 param)
{
    return fabsf(param);
}

/*
================
Math_Sqrt

The square root, or 0 for a number less than 0
================
*/
static inline f32 Math_Sqrt(f32 f)
{
    if (f <= 0.0f) {
        return 0.0f;
    }
    return sqrtf(f);
}

/*
================
Math_Inv

1 divided by the number
================
*/
static inline f32 Math_Inv(f32 f)
{
    return 1.0f / f;
}

/*
================
Math_Sqr

The square
================
*/
static inline f32 Math_Sqr(f32 f)
{
    return f * f;
}

#endif
