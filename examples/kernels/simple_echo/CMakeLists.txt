#------------------------------------------------------------------------------
# Simple echo kernel without GP-SDK - test-compute-kernels style
#------------------------------------------------------------------------------

set(KERNEL_NAME simple_echo)

# Use test-compute-kernels style build (not GP-SDK)
add_etsoc_test_kernel(${KERNEL_NAME}.elf simple_echo.cc)