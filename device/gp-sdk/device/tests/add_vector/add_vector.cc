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
#include "entryPoint.h"

// Empty kernel parameters (not used)
struct KernelParams {
  // No parameters needed - using hardcoded address
};

// GP-SDK kernel entry point
int entryPoint_0(KernelParams* params);

// Register kernel entry point with GP-SDK
DECLARE_KERNEL_ENTRY_POINTS(entryPoint_0, nullptr);

// MINIMAL KERNEL - validate and increment buffer values at hardcoded address
int entryPoint_0(KernelParams* params) {
  // Only run on relative thread 0 (main thread)
  if (get_relative_thread_id() != 0) {
    return 0;
  }
  
  // Test if kernel runs at all
  et_abort();  // This should trigger error detection if kernel executes
  
  // Hardcoded device buffer address
  int* buffer = (int*)0x8005bbe000;
  
  // Validate buffer against expected hardcoded values
  int expected_values[4] = {10, 20, 30, 40};
  for (int i = 0; i < 4; i++) {
    if (buffer[i] != expected_values[i]) {
      et_abort();  // This will cause KernelAbortError
    }
  }
  
  // Increment all 4 integers in the 16-byte buffer
  for (int i = 0; i < 4; i++) {
    buffer[i] += 1;
  }
  
  return 0;
}

/* COMMENTED OUT - PARALLEL VERSION FOR LATER USE
int entryPoint_0(MyVectors* vectors) {
  auto minionId = get_relative_thread_id();
  size_t numWorkers = SOC_MINIONS_PER_SHIRE;
  
  size_t elemsPerWorker = (vectors->numElements + numWorkers - 1) / numWorkers;
  if (elemsPerWorker % 16) {
    elemsPerWorker += 16 - (elemsPerWorker % 16);
  }
  
  size_t begin = elemsPerWorker * minionId;
  size_t end = std::min(elemsPerWorker * (minionId + 1), (size_t)vectors->numElements);
  
  // Check if this minion has work to do
  if (begin > (size_t)(vectors->numElements - 1)) {
    return 0;
  }

  // Perform vector addition for this worker's portion
  for (size_t i = begin; i < end; ++i) {
    vectors->result[i] = vectors->a[i] + vectors->b[i];
  }
  
  return 0;
}
*/
