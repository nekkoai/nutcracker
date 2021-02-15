#------------------------------------------------------------------------------
# Minimal Probe Environment Parameter Kernel - Pure C, no GP-SDK dependencies
#------------------------------------------------------------------------------

# This kernel is built manually without GP-SDK to avoid dependencies
# It follows the test-compute-kernels pattern

set(KERNEL_NAME probe_env_minimal)

# Create a custom target that builds the kernel manually with minimal dependencies
add_custom_target(${KERNEL_NAME}.elf ALL
    COMMAND ${CMAKE_C_COMPILER}
        -march=rv64imf
        -mabi=lp64f  
        -mcmodel=medany
        -fno-zero-initialized-in-bss
        -ffunction-sections
        -fdata-sections
        -O3
        -g0
        -nostdlib
        -nostartfiles
        -ffreestanding
        -std=c99
        -T ${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/lib/linker.ld
        -Wl,--defsym=BASE_ADDRESS=${ADDRESS}
        -Wl,--entry=_start
        -Wl,--gc-sections
        -o ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf
        ${CMAKE_CURRENT_SOURCE_DIR}/${KERNEL_NAME}.c
    COMMAND ${CMAKE_STRIP} --strip-debug ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Building minimal probe kernel without GP-SDK dependencies"
    VERBATIM
)

# Create debug version too
add_custom_target(${KERNEL_NAME}.elf_dbg ALL
    COMMAND ${CMAKE_C_COMPILER}
        -march=rv64imf
        -mabi=lp64f  
        -mcmodel=medany
        -fno-zero-initialized-in-bss
        -ffunction-sections
        -fdata-sections
        -O3
        -g3
        -nostdlib
        -nostartfiles
        -ffreestanding
        -std=c99
        -T ${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/lib/linker.ld
        -Wl,--defsym=BASE_ADDRESS=0x8005802000
        -Wl,--entry=_start
        -Wl,--gc-sections
        -o ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf_dbg
        ${CMAKE_CURRENT_SOURCE_DIR}/${KERNEL_NAME}.c
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Building minimal probe kernel debug version"
    VERBATIM
)

# Install the kernels
install(FILES 
    ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf
    ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf_dbg
    DESTINATION kernels
)