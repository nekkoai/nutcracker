//******************************************************************************
// Baremetal math functions for RISC-V ET hardware
// Based on newlib/fdlibm implementations
//******************************************************************************

#ifndef MATH_H
#define MATH_H

#include <stdint.h>

// ET hardware division function (uses FRCP.PS instruction)
float et_fdiv(float a, float b);

// Power function using ET hardware instructions
float powf(float base, float exp);

// Square root function (implemented as powf(x, 0.5))
float sqrtf(float x);

#endif // MATH_H
