//******************************************************************************
// Copyright (C) 2019, Esperanto Technologies Inc.
// The copyright to the computer program(s) herein is the
// property of Esperanto Technologies, Inc. All Rights Reserved.
// The program(s) may be used and/or copied only with
// the written permission of Esperanto Technologies and
// in accordance with the terms and conditions stipulated in the
// agreement/contract under which the program(s) have been supplied.
//------------------------------------------------------------------------------

#include <etsoc/isa/hart.h>
#include <etsoc/common/utils.h>
#include <stdint.h>
#include <gp-sdk/entryPoint.h>

#define INPUT_DATA 0x4000 /* 16 KB */

// Echo kernel parameters - matches original echo.c structure
struct EchoParams {
    char input[INPUT_DATA];  // 16KB input buffer embedded in params
    char* output;            // Pointer to output buffer on device
};

static inline int min(int a, int b) {
    return a < b ? a : b;
}

// GP-SDK kernel entry points
int entryPoint_0(EchoParams* params);

// Register kernel entry points with GP-SDK
DECLARE_KERNEL_ENTRY_POINTS(entryPoint_0, nullptr);

// Now using normal GP-SDK startup with patched deviceGpSdkEntry for debugging

// Echo kernel implementation - copies input data to output buffer
int entryPoint_0(EchoParams* params) {
    // Validate parameters
    if (params == nullptr || params->output == nullptr) {
        return -1;  // Invalid parameters
    }
    
    // Copy input data to output buffer (echo functionality)
    // Simple for loop - easy to parallelize later
    for (int i = 0; i < INPUT_DATA; i++) {
        params->output[i] = params->input[i];
    }
    
    return 0;  // Success
}
