#include <etsoc/isa/hart.h>
#include <etsoc/common/utils.h>
#include <stdint.h>
#include <gp-sdk/entryPoint.h>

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
