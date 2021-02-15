# Custom _start that bypasses GP-SDK deviceGpSdkEntry
# This should override the default _start in .text.init

.section .text.init, "ax", @progbits
.global _start
.type _start, @function

_start:
    # Initialize global pointer
    .option push
    .option norelax
    la    gp, __global_pointer$
    .option pop
    
    # Call our entryPoint_0 directly with null params to test
    li    a0, 0                              # NULL params
    call  _Z12entryPoint_0P10EchoParams      # Call mangled entryPoint_0
    
    # Exit with kernel return syscall
    li    a2, 0                              # KERNEL_RETURN_SUCCESS
    mv    a1, a0                             # Move return value to a1 
    li    a0, 8                              # SYSCALL_RETURN_FROM_KERNEL
    ecall
    
    # Should never reach here
    li    a0, -1
    li    a2, -1  
    li    a0, 8
    ecall