//******************************************************************************
// Simple echo kernel - minimal GP-SDK style for debugging
//******************************************************************************

#include <etsoc/common/utils.h>
#include <etsoc/isa/hart.h>
#include <gp-sdk/entryPoint.h>

// Minimal kernel arguments 
class KernelArguments;

// GP-SDK entry point declaration
int entryPoint_0(KernelArguments* args);
DECLARE_KERNEL_ENTRY_POINTS(entryPoint_0, nullptr);

// Minimal kernel that just returns success
int entryPoint_0([[maybe_unused]] KernelArguments* args) {
    if (get_relative_thread_id() == 0) {
        et_printf("Simple echo kernel executed successfully!\n");
    }
    return 0;
}