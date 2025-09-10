//******************************************************************************
// Baremetal math functions for RISC-V ET hardware
// Based on newlib/fdlibm implementations
//******************************************************************************

#include <stdint.h>
#include "math.h"

// ET hardware division function (uses FRCP.PS instruction)
float et_fdiv(float a, float b) {
    float d;
    unsigned long temp;
    
    __asm__ volatile (
        "mova.x.m  %[temp]              \n\t"
        "mov.m.x   m0, x0, 1            \n\t"
        "frcp.ps   %[d], %[b]           \n\t"
        "fmul.s    %[d], %[d], %[a]     \n\t"
        "mova.m.x  %[temp]              \n\t"
        : [temp] "=&r"(temp), [d] "=&f"(d)
        : [a] "f"(a), [b] "f"(b)
    );
    
    return d;
}

// Power function using ET hardware vector instructions
// Implements pow(base, exp) = exp(exp * ln(base)) using FLOG.PS and FEXP.PS
float powf(float base, float exp) {
    // Handle special cases
    if (base <= 0.0f) {
        if (base == 0.0f) {
            if (exp > 0.0f) return 0.0f;
            // For exp <= 0, return +infinity (IEEE 754: sign=0, exp=0xFF, mantissa=0)
            union { float f; uint32_t i; } inf = { .i = 0x7F800000 };
            return inf.f;
        }
        // For negative base, return NaN (IEEE 754: exp=0xFF, mantissa!=0)
        union { float f; uint32_t i; } nan = { .i = 0x7FC00000 };
        return nan.f;
    }
    if (base == 1.0f) return 1.0f;
    if (exp == 0.0f) return 1.0f;
    if (exp == 1.0f) return base;
    
    // Use ET hardware instructions following DNN library pattern:
    // pow(base, exp) = exp(exp * ln(base))
    float result;
    unsigned long temp;
    
    __asm__ volatile (
        "mova.x.m  %[temp]              \n\t"  // Save current mask state
        "mov.m.x   m0, x0, 1            \n\t"  // Set mask register m0 to enable element 0
        "flog.ps %[result], %[base]     \n\t"  // result = ln(base)
        "fmul.s %[result], %[result], %[exp]\n\t"  // result = ln(base) * exp
        "fexp.ps %[result], %[result]   \n\t"  // result = exp(ln(base) * exp) = base^exp
        "mova.m.x  %[temp]              \n\t"  // Restore mask state
        : [temp] "=&r"(temp), [result] "=&f"(result)
        : [base] "f"(base), [exp] "f"(exp)
    );
    
    return result;
}

// Square root function implemented as powf(x, 0.5)
float sqrtf(float x) {
    // Handle special cases
    if (x < 0.0f) {
        // Return NaN for negative input (IEEE 754: exp=0xFF, mantissa!=0)
        union { float f; uint32_t i; } nan = { .i = 0x7FC00000 };
        return nan.f;
    }
    if (x == 0.0f) return 0.0f;
    
    return powf(x, 0.5f);
}
