#include <iostream>
#include <cstdint>

// Include the types we need to check
#include "deps/et-common-libs/include/system/abi.h"

// Echo parameters from launcher
#define INPUT_DATA 0x4000
struct EchoParams {
    char input[INPUT_DATA];  // 16KB input buffer  
    char* output;            // Pointer to output buffer on device
};

int main() {
    std::cout << "=== Type Size Analysis ===" << std::endl;
    std::cout << "EchoParams size: " << sizeof(EchoParams) << " bytes" << std::endl;
    std::cout << "  - input[INPUT_DATA]: " << sizeof(((EchoParams*)0)->input) << " bytes" << std::endl;
    std::cout << "  - output pointer: " << sizeof(((EchoParams*)0)->output) << " bytes" << std::endl;
    std::cout << "INPUT_DATA value: " << INPUT_DATA << " (0x" << std::hex << INPUT_DATA << std::dec << ")" << std::endl;
    
    std::cout << std::endl;
    std::cout << "kernel_environment_t size: " << sizeof(kernel_environment_t) << " bytes" << std::endl;
    std::cout << "  - version: " << sizeof(((kernel_environment_t*)0)->version) << " bytes" << std::endl;
    std::cout << "  - shire_mask: " << sizeof(((kernel_environment_t*)0)->shire_mask) << " bytes" << std::endl;
    std::cout << "  - frequency: " << sizeof(((kernel_environment_t*)0)->frequency) << " bytes" << std::endl;
    
    std::cout << std::endl;
    std::cout << "abi_version_t size: " << sizeof(abi_version_t) << " bytes" << std::endl;
    std::cout << "  - major: " << sizeof(((abi_version_t*)0)->major) << " bytes" << std::endl;
    std::cout << "  - minor: " << sizeof(((abi_version_t*)0)->minor) << " bytes" << std::endl;
    std::cout << "  - patch: " << sizeof(((abi_version_t*)0)->patch) << " bytes" << std::endl;
    std::cout << "  - reserved: " << sizeof(((abi_version_t*)0)->reserved) << " bytes" << std::endl;
    
    std::cout << std::endl;
    std::cout << "Pointer sizes:" << std::endl;
    std::cout << "  - void*: " << sizeof(void*) << " bytes" << std::endl;
    std::cout << "  - char*: " << sizeof(char*) << " bytes" << std::endl;
    std::cout << "  - kernel_environment_t*: " << sizeof(kernel_environment_t*) << " bytes" << std::endl;
    
    std::cout << std::endl;
    std::cout << "=== Memory Layout Analysis ===" << std::endl;
    std::cout << "EchoParams memory layout:" << std::endl;
    std::cout << "  - input offset: " << offsetof(EchoParams, input) << std::endl;
    std::cout << "  - output offset: " << offsetof(EchoParams, output) << std::endl;
    
    std::cout << std::endl;
    std::cout << "kernel_environment_t memory layout:" << std::endl;
    std::cout << "  - version offset: " << offsetof(kernel_environment_t, version) << std::endl;
    std::cout << "  - shire_mask offset: " << offsetof(kernel_environment_t, shire_mask) << std::endl;
    std::cout << "  - frequency offset: " << offsetof(kernel_environment_t, frequency) << std::endl;
    
    return 0;
}