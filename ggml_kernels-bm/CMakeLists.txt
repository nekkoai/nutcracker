#------------------------------------------------------------------------------
# GGML Bare Metal Kernels - Pure C, no GP-SDK dependencies  
#------------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.16)
project(ggml-kernels-bare-metal C)

# Ensure we have the address parameter
if(NOT DEFINED ADDRESS)
    set(ADDRESS "0x8005801000")
    message(STATUS "ADDRESS not specified, using default: ${ADDRESS}")
endif()

# Set debug address  
set(DEBUG_ADDRESS "0x8005802000")

# Define kernel list
set(KERNELS
    mul_f32
    mul_mat_q8_0_f32
    rope_f32
)

# Function to create bare metal kernel
function(create_bare_metal_kernel KERNEL_NAME)
    # Release version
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
            -I${CMAKE_CURRENT_SOURCE_DIR}/src
            -T ${CMAKE_CURRENT_SOURCE_DIR}/src/linker.ld
            -Wl,--defsym=BASE_ADDRESS=${ADDRESS}
            -Wl,--entry=_start
            -Wl,--gc-sections
            -o ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf
            ${CMAKE_CURRENT_SOURCE_DIR}/src/${KERNEL_NAME}.c
            ${CMAKE_CURRENT_SOURCE_DIR}/src/math.c
        COMMAND ${CMAKE_STRIP} --strip-debug ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_unimplemented_instructions.sh ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Building bare metal kernel: ${KERNEL_NAME}"
        VERBATIM
    )

    # Debug version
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
            -I${CMAKE_CURRENT_SOURCE_DIR}/src
            -T ${CMAKE_CURRENT_SOURCE_DIR}/src/linker.ld
            -Wl,--defsym=BASE_ADDRESS=${DEBUG_ADDRESS}
            -Wl,--entry=_start
            -Wl,--gc-sections
            -o ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf_dbg
            ${CMAKE_CURRENT_SOURCE_DIR}/src/${KERNEL_NAME}.c
            ${CMAKE_CURRENT_SOURCE_DIR}/src/math.c
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_unimplemented_instructions.sh ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf_dbg
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Building bare metal kernel debug: ${KERNEL_NAME}"
        VERBATIM
    )

    # Install the kernels
    install(FILES 
        ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf
        ${CMAKE_CURRENT_BINARY_DIR}/${KERNEL_NAME}.elf_dbg
        DESTINATION kernels
    )
endfunction()

# Create all kernels
foreach(KERNEL ${KERNELS})
    create_bare_metal_kernel(${KERNEL})
endforeach()

# Print summary
message(STATUS "GGML Bare Metal Kernels configured:")
foreach(KERNEL ${KERNELS})
    message(STATUS "  - ${KERNEL}")
endforeach()
message(STATUS "Base address: ${ADDRESS}")
message(STATUS "Debug address: ${DEBUG_ADDRESS}")
