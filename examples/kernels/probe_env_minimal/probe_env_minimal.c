//******************************************************************************
// Minimal Probe Environment Parameter Kernel - Pure C, no GP-SDK
// Echo-style kernel that copies env parameter to output instead of input
//******************************************************************************

#include <stdint.h>

// Define kernel_environment_t structure (from system/abi.h)
typedef struct {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
    uint16_t reserved;
} __attribute__((packed)) abi_version_t;

typedef struct {
    abi_version_t version;      /* Version of the ABI */
    uint64_t shire_mask;        /* Representing all the Compute Shires assigned to the current Kernel */
    uint32_t frequency;         /* Frequency of Minion cores in MHz */
} __attribute__((packed, aligned(64))) kernel_environment_t;

// Echo-style parameters structure (matches echo.cc)
#define INPUT_DATA 0x4000 /* 16 KB */
struct EchoParams {
    char input[INPUT_DATA];  // 16KB input buffer
    char* output;            // Pointer to output buffer on device
};

// Get hart ID using inline assembly  
static inline uint64_t get_hart_id(void) {
    uint64_t hart_id;
    __asm__ volatile("csrr %0, hartid" : "=r"(hart_id));
    return hart_id;
}

// Assembly startup trampoline (like test-compute-kernels crt.S)
__asm__(
    ".section .text.init, \"ax\", @progbits\n"
    ".global _start\n"
    "_start:\n"
    "    # initialize global pointer\n"
    ".option push\n"
    ".option norelax\n"
    "    la    gp, __global_pointer$\n"
    ".option pop\n"
    "    # Firmware sets stack pointer before launch\n"
    "    # bss not allowed, no init\n"
    "    call  entry_point\n"
    "    li    a2, 0\n"  // KERNEL_RETURN_SUCCESS (0)
    "    mv    a1, a0\n"
    "    li    a0, 8\n"  // SYSCALL_RETURN_FROM_KERNEL (8)
    "    ecall\n"
);

// Main entry point - echo-style but copy env to output instead of input  
int entry_point(struct EchoParams* params, kernel_environment_t* env) {
    // Get thread info
    int tid = (int)get_hart_id();
    
    // Skip thread 0 (same as original echo)
    if (tid == 0) {
        return 0;
    }
    
    // Basic safety check on params
    if (params == 0 || ((uint64_t)params & 0x7) != 0) {
        return -1; // Invalid pointer
    }
    
    // Basic safety check on output pointer  
    if (params->output == 0 || ((uint64_t)params->output & 0x7) != 0) {
        return -1; // Invalid output pointer
    }
    
    // Copy env structure to output (or pattern if env is null)
    if (env == 0) {
        // env is NULL - write NULL indicator pattern
        const char* null_pattern = "ENV_IS_NULL_FROM_FIRMWARE";
        for (int i = 0; i < 24 && i < INPUT_DATA; i++) {
            params->output[i] = null_pattern[i];
        }
    } else {
        // Copy env structure contents to output buffer
        char* env_bytes = (char*)env;
        int env_size = sizeof(kernel_environment_t);
        
        // Copy the env structure
        for (int i = 0; i < env_size && i < INPUT_DATA; i++) {
            params->output[i] = env_bytes[i];
        }
        
        // Fill remaining space with pattern showing this came from env
        const char* env_pattern = "ENV_COPIED_";
        for (int i = env_size; i < INPUT_DATA; i++) {
            params->output[i] = env_pattern[(i - env_size) % 11];
        }
    }
    
    return 0;
}